// SF64 DualSense - logica ESPECIFICA do Star Fox 64.
// Le o estado do jogo, decide os efeitos e chama a DLL generica (include/dualsense.h).

#include "modding.h"
#include "recomputils.h"
#include "recompconfig.h"
#include "dualsense.h"

#include "context.h"
#include "functions.h"

#define SFX_ROLLING_REFLECT 0x09007011
// Sons usados como gatilho de vibracao (nomes NA_SE_* da decomp, include/sfx.h).
// Descobertos com o gravador de eventos (analysis/analisar-eventos.ps1).
#define SFX_LOCK_ON         0x49008027 // mira do tiro carregado travou num alvo
#define SFX_LOCK_ON_LASER   0x09007029 // tiro carregado disparado
#define SFX_GOLD_RING       0x49003013 // aureola dourada
#define SFX_SHIELD_UPGRADE  0x49008015 // 3a aureola dourada: escudo maior
#define SFX_SHIELD_RING     0x4900200E // aureola prateada
#define SFX_SHIELD_RING_M   0x4900200D
#define SFX_BOMB_GET        0x49002005
#define SFX_ONE_UP          0x4900C024
#define SFX_WING_OPEN       0x09000007 // asas abrindo: inicio da entrada no All-Range Mode (o _END vem ~1,7 s depois)
#define SFX_EN_STAR_EXPL    0x2940F026 // chefe destruido
#define SFX_EN_EXPLOSION_L  0x2940C00A // explosao grande
#define SFX_PASS            0x19000001 // passou por dentro de um arco
#define SFX_WARP_RING_1     0x19404038 // aneis do warp: _1.._7 = 0x19404038..0x1940463E
#define SFX_WARP_RING_7     0x1940463E
#define SFX_WARP_HOLE       0x1900602A // entrada no warp
#define SFX_OB_ROCK_CRASH   0x19032056 // asteroide/rocha quebrando

#define SIDE_LEFT  1
#define SIDE_RIGHT 2
#define SIDE_BOTH  3

// Estado acumulado durante o frame, resolvido em dualsense_on_frame.
static s32 sPendingDamage = 0;
static s32 sPendingSide = 0;
static s32 sReflectStep = 0;
static s32 sHitFlash = 0;
static s32 sLastBombs = -1;
static u32 sFrame = 0;

// ---------------- Opcoes do menu ----------------
static s32 sTriggerLayout = 0; // 0 = R2 boost/L2 freio, 1 = invertido, 2 = desligado
static s32 sLightbarOn = 1;
static s32 sHD = 0;            // vibracao HD ativa e funcionando neste frame
static s32 sEventLog = 0;      // gravador de eventos ligado

static void ReadConfig(void) {
    sEventLog = (recomp_get_config_u32("event_log") == 1);
    sTriggerLayout = (s32) recomp_get_config_u32("trigger_layout");
    sLightbarOn = (recomp_get_config_u32("lightbar") == 0);
    ds_set_intensity((s32) recomp_get_config_double("intensity"));
    ds_haptics_enable(recomp_get_config_u32("vibration_mode") == 0);
    sHD = ds_haptics_available(); // 0 se o modo for Simples ou o audio do controle nao abriu
}

static s32 ShieldPct(Player* player) {
    s32 maxShields = Play_GetMaxShields();
    s32 pct = (maxShields > 0) ? (player->shields * 100) / maxShields : 0;
    return (pct < 0) ? 0 : (pct > 100) ? 100 : pct;
}

// ---------------- Lightbar ----------------
static void Lerp3(s32 pct, s32 r0, s32 g0, s32 b0, s32 r1, s32 g1, s32 b1, s32* r, s32* g, s32* b) {
    *r = r0 + (r1 - r0) * pct / 100;
    *g = g0 + (g1 - g0) * pct / 100;
    *b = b0 + (b1 - b0) * pct / 100;
}

static void UpdateLightbar(s32 inPlay, Player* player) {
    s32 r, g, b;

    if (!sLightbarOn) {
        ds_set_lightbar(0, 0, 0, 0);
        return;
    }
    if (!inPlay) {
        r = 0; g = 60; b = 255;                                   // menus: azul Arwing
    } else if (player->state == PLAYERSTATE_DOWN) {
        r = ((sFrame / 8) & 1) ? 255 : 30; g = 0; b = 0;          // abatido: vermelho piscando
    } else if (sHitFlash > 0) {
        r = 255; g = 255; b = 255;                                // levou dano
    } else if (gHasShield[0]) {
        r = 0; g = 200; b = 255;                                  // escudo/invencivel
    } else {
        s32 pct = ShieldPct(player);
        if (pct < 50) Lerp3(pct * 2, 255, 0, 0, 255, 180, 0, &r, &g, &b);
        else Lerp3((pct - 50) * 2, 255, 180, 0, 0, 255, 40, &r, &g, &b);
        if ((pct < 25) && ((sFrame / 15) & 1)) {                  // critico: pulsa
            r /= 4; g /= 4; b /= 4;
        }
    }
    ds_set_lightbar(r, g, b, 1);
}

// ---------------- Gatilhos ----------------
static void UpdateTriggers(s32 playing, Player* player) {
    s32 boostTrig = (sTriggerLayout == 1) ? DS_L2 : DS_R2;
    s32 brakeTrig = (sTriggerLayout == 1) ? DS_R2 : DS_L2;

    if ((sTriggerLayout == 2) || !playing) {
        ds_trigger_off(DS_R2);
        ds_trigger_off(DS_L2);
    } else if (player->boostCooldown) {
        // Medidor esgotado: parede dura = sem boost/freio disponivel.
        ds_trigger_wall(boostTrig, 0x10, 0x60, 255);
        ds_trigger_wall(brakeTrig, 0x10, 0x60, 255);
    } else {
        if (gInputHold->button & gBoostButton[0]) ds_trigger_vibrate(boostTrig, 0x22, 200, 0x30); // turbina
        else ds_trigger_resist(boostTrig, 0x40, 110);
        if (gInputHold->button & gBrakeButton[0]) ds_trigger_resist(brakeTrig, 0x20, 230);
        else ds_trigger_resist(brakeTrig, 0x50, 160);
    }
}

// ---------------- Vibracao HD (atuadores) ----------------
// Frequencias: 30-80 Hz = grave/"soco", 150-300 Hz = "tic" seco, 300+ = zumbido fino.

static void HdDamage(s32 dmg, s32 side) {
    s32 amp = 35 + dmg * 2;
    s32 ms = 110 + dmg * 5;
    s32 other = (side == SIDE_LEFT) ? DS_RIGHT : DS_LEFT;
    if (amp > 100) amp = 100;
    if (side == SIDE_BOTH) {
        ds_haptic(DS_BOTH, 55, DS_AMP(amp, DS_HAP_DECAY), ms);          // soco grave
        ds_haptic(DS_BOTH, 120, DS_AMP(amp * 2 / 3, DS_HAP_NOISE), ms); // aspereza do impacto
    } else {
        s32 hit = (side == SIDE_LEFT) ? DS_LEFT : DS_RIGHT;
        ds_haptic(hit, 55, DS_AMP(amp, DS_HAP_DECAY), ms);
        ds_haptic(hit, 140, DS_AMP(amp * 3 / 4, DS_HAP_NOISE), ms);     // metal raspando
        ds_haptic(other, 50, DS_AMP(amp / 6, DS_HAP_DECAY), ms / 2);     // eco fraco do outro lado
    }
}

static void UpdateHdLoops(s32 playing, Player* player) {
    s32 boosting = playing && !player->boostCooldown && (gInputHold->button & gBoostButton[0]);
    s32 braking = playing && !player->boostCooldown && (gInputHold->button & gBrakeButton[0]);

    // Turbina: zumbido grave continuo enquanto acelera; freio: ronco mais baixo.
    ds_haptic_loop(0, DS_BOTH, 70, boosting ? 22 : 0);
    ds_haptic_loop(1, DS_BOTH, 38, braking ? 18 : 0);

    // Escudo critico: batimento cardiaco "tum-tum".
    if (playing && (player->form == FORM_ARWING || player->form == FORM_LANDMASTER) && (ShieldPct(player) < 25)) {
        u32 beat = sFrame % 70;
        if (beat == 0) ds_haptic(DS_BOTH, 45, DS_AMP(45, DS_HAP_DECAY), 90);
        else if (beat == 12) ds_haptic(DS_BOTH, 45, DS_AMP(28, DS_HAP_DECAY), 80);
    }
}

// ---------------- Pulsos agendados (sequencias como "tum-tum-tum") ----------------
#define MAX_SCHED 8
typedef struct { s32 frames, sides, freq, ampShape, ms; } SchedPulse;
static SchedPulse sSched[MAX_SCHED];

static void HdLater(s32 frames, s32 sides, s32 freq, s32 ampShape, s32 ms) {
    s32 i;
    if (frames <= 0) { ds_haptic(sides, freq, ampShape, ms); return; }
    for (i = 0; i < MAX_SCHED; i++) {
        if (sSched[i].frames == 0) {
            sSched[i].frames = frames; sSched[i].sides = sides; sSched[i].freq = freq;
            sSched[i].ampShape = ampShape; sSched[i].ms = ms;
            return;
        }
    }
}

static void TickSched(void) {
    s32 i;
    for (i = 0; i < MAX_SCHED; i++) {
        if ((sSched[i].frames > 0) && (--sSched[i].frames == 0)) {
            if (sHD) ds_haptic(sSched[i].sides, sSched[i].freq, sSched[i].ampShape, sSched[i].ms);
        }
    }
}

// Notas subindo: n pulsos, cada um mais agudo (itens e recompensas).
static void HdRising(s32 n, s32 amp) {
    s32 i;
    for (i = 0; i < n; i++) HdLater(i * 5, DS_BOTH, 160 + i * 70, DS_AMP(amp, DS_HAP_DECAY), 70);
}

// Vibracao por som (eventos descobertos com o gravador).
static void SfxVibration(u32 sfxId, s32 dist) {
    // Aneis do warp (Meteo e outros): 7 sons seguidos, cada um um pulso mais agudo e mais forte.
    if ((sfxId >= SFX_WARP_RING_1) && (sfxId <= SFX_WARP_RING_7) &&
        (sfxId == SFX_WARP_RING_1 + ((sfxId & 0xFF) - 0x38) * 0x101)) {
        s32 n = (s32) (sfxId & 0xFF) - 0x38; // 0..6
        if (sHD) {
            ds_haptic(DS_BOTH, 140 + n * 30, DS_AMP(32 + n * 6, DS_HAP_DECAY), 110);
            ds_haptic(DS_BOTH, 60, DS_AMP(20 + n * 4, DS_HAP_DECAY), 140);
        } else ds_rumble(8000 + n * 3000, 10000 + n * 3000, 110);
        return;
    }
    switch (sfxId) {
        case SFX_WARP_HOLE: // entrada no warp: puxao grave que cresce e explode
            if (sHD) {
                ds_haptic(DS_BOTH, 35, DS_AMP(55, DS_HAP_FLAT), 500);
                HdLater(10, DS_BOTH, 45, DS_AMP(80, DS_HAP_FLAT), 450);
                HdLater(22, DS_BOTH, 30, DS_AMP(100, DS_HAP_DECAY), 800);
                HdLater(22, DS_BOTH, 90, DS_AMP(70, DS_HAP_NOISE), 600);
            } else ds_rumble(50000, 40000, 1200);
            break;
        case SFX_OB_ROCK_CRASH: { // asteroide quebrando: forte se perto, leve se longe
            s32 amp = (dist > 0 && dist < 1500) ? 70 : 30;
            if (sHD) {
                ds_haptic(DS_BOTH, 50, DS_AMP(amp, DS_HAP_DECAY), 220);
                ds_haptic(DS_BOTH, 110, DS_AMP(amp * 3 / 4, DS_HAP_NOISE), 200);
            } else ds_rumble(amp * 500, amp * 300, 180);
            break;
        }
        case SFX_LOCK_ON: // "clique" de mira travada
            if (sHD) ds_haptic(DS_BOTH, 260, DS_AMP(30, DS_HAP_DECAY), 40); else ds_rumble(0, 14000, 40);
            break;
        case SFX_LOCK_ON_LASER: // tiro carregado: coice grave + estalo
            if (sHD) {
                ds_haptic(DS_BOTH, 80, DS_AMP(60, DS_HAP_DECAY), 150);
                ds_haptic(DS_BOTH, 210, DS_AMP(30, DS_HAP_DECAY), 60);
            } else ds_rumble(30000, 24000, 120);
            break;
        case SFX_GOLD_RING:
            if (sHD) HdRising(2, 35); else ds_rumble(0, 20000, 90);
            break;
        case SFX_SHIELD_UPGRADE: case SFX_ONE_UP:
            if (sHD) HdRising(3, 45); else ds_rumble(16000, 26000, 220);
            break;
        case SFX_SHIELD_RING: case SFX_SHIELD_RING_M: case SFX_BOMB_GET:
            if (sHD) HdRising(2, 28); else ds_rumble(0, 16000, 80);
            break;
        case SFX_WING_OPEN: // All-Range Mode: onda que passa da esquerda para a direita
            if (sHD) {
                ds_haptic(DS_LEFT, 55, DS_AMP(40, DS_HAP_FLAT), 160);
                HdLater(6, DS_RIGHT, 55, DS_AMP(40, DS_HAP_FLAT), 160);
                HdLater(12, DS_BOTH, 45, DS_AMP(50, DS_HAP_DECAY), 250);
            } else ds_rumble(26000, 20000, 300);
            break;
        case SFX_EN_STAR_EXPL: // chefe destruido: estrondo longo com segunda onda
            if (sHD) {
                ds_haptic(DS_BOTH, 32, DS_AMP(100, DS_HAP_DECAY), 900);
                ds_haptic(DS_BOTH, 80, DS_AMP(85, DS_HAP_NOISE), 700);
                HdLater(20, DS_BOTH, 40, DS_AMP(70, DS_HAP_DECAY), 600);
            } else ds_rumble(65535, 50000, 900);
            break;
        case SFX_EN_EXPLOSION_L:
            if (sHD) {
                ds_haptic(DS_BOTH, 40, DS_AMP(65, DS_HAP_DECAY), 400);
                ds_haptic(DS_BOTH, 100, DS_AMP(45, DS_HAP_NOISE), 300);
            } else ds_rumble(40000, 25000, 300);
            break;
        case SFX_PASS: // arco: "whoosh" de vento
            if (sHD) {
                ds_haptic(DS_BOTH, 85, DS_AMP(50, DS_HAP_FLAT), 140);   // pressao do ar
                ds_haptic(DS_BOTH, 160, DS_AMP(55, DS_HAP_NOISE), 260); // vento
            } else ds_rumble(24000, 20000, 180);
            break;
    }
}

// ---------------- Vibracao ----------------
static void UpdateRumble(void) {
    if (sHD) {
        if (sPendingDamage > 0) {
            HdDamage(sPendingDamage, sPendingSide ? sPendingSide : SIDE_BOTH);
            sPendingDamage = 0;
            sPendingSide = 0;
            sReflectStep = 0;
        } else if (sReflectStep > 0) {
            // Reflexo: "ting" metalico que passa da esquerda para a direita.
            if (sReflectStep == 6) ds_haptic(DS_LEFT, 320, DS_AMP(40, DS_HAP_DECAY), 60);
            if (sReflectStep == 3) ds_haptic(DS_RIGHT, 380, DS_AMP(45, DS_HAP_DECAY), 60);
            sReflectStep--;
        }
        return;
    }

    if (sPendingDamage > 0) {
        s32 strength = 12000 + sPendingDamage * 1300;
        s32 side = sPendingSide ? sPendingSide : SIDE_BOTH;
        s32 left, right;

        if (strength > 65535) strength = 65535;
        if (side == SIDE_BOTH) {
            left = strength;
            right = strength / 2;
        } else if (side == SIDE_LEFT) {
            left = strength;
            right = strength / 8;
        } else {
            right = strength * 5 / 4; // motor direito e mais fraco
            left = strength / 8;
        }
        ds_rumble(left, right, 120 + sPendingDamage * 6);
        sPendingDamage = 0;
        sPendingSide = 0;
        sReflectStep = 0;
    } else if (sReflectStep > 0) {
        // Reflexo no giro: toque leve que passa da esquerda para a direita.
        ds_rumble((sReflectStep > 3) ? 14000 : 0, (sReflectStep <= 3) ? 16000 : 0, 40);
        sReflectStep--;
    }
}

// ---------------- Gravador de eventos ----------------
// Linha no CSV: kind, id, a, b. "a" e sempre o contexto: fase | forma<<8 | estado do jogador<<16.
// Tipos (o script analysis\analisar-eventos.ps1 conhece estes numeros):
#define EVT_SFX    1 // id = som (NA_SE_*), b = escudo% | distancia aproximada<<8
#define EVT_DAMAGE 2 // id = dano, b = direcao (1 dir, 2 esq, 0/3/4 frente/cima/baixo)
#define EVT_WING   3 // id = dano, b = lado (1 dir, 2 esq)
#define EVT_BOMB   4 // b = bombas restantes
#define EVT_MARKER 5 // jogador apertou Start: "senti falta de vibracao aqui"
#define EVT_SCENE  6 // id = gGameState, b = gPlayState (troca de tela/fase)

static s32 EventCtx(void) {
    Player* p = &gPlayer[0];
    return (gCurrentLevel & 0xFF) | ((p->form & 0xFF) << 8) | ((p->state & 0xFF) << 16);
}

static void LogEvent(s32 kind, s32 id, s32 b) {
    if (sEventLog) ds_event(kind, id, EventCtx(), b);
}

static f32 AbsF(f32 v) {
    return (v < 0.0f) ? -v : v;
}

// ---------------- Ganchos ----------------

// Uma vez por frame, depois que o jogo atualizou tudo.
RECOMP_HOOK_RETURN("Display_Update") void dualsense_on_frame(void) {
    Player* player = &gPlayer[0];
    s32 inPlay = (gGameState == GSTATE_PLAY) && (gPlayState > PLAY_INIT);
    s32 playing = inPlay && (player->state != PLAYERSTATE_DOWN);

    sFrame++;
    ReadConfig();

    if (sEventLog) {
        static s32 sLastScene = -1;
        s32 scene = (gGameState & 0xFF) | ((gPlayState & 0xFF) << 8) | ((gCurrentLevel & 0xFF) << 16);
        if (scene != sLastScene) {
            LogEvent(EVT_SCENE, gGameState, gPlayState);
            sLastScene = scene;
        }
        // Start para pausar vira marcador; o Start que tira da pausa nao.
        if (inPlay && (gPlayState != PLAY_PAUSE) && (gInputPress->button & START_BUTTON)) LogEvent(EVT_MARKER, 0, ShieldPct(player));
    }

    if (inPlay) {
        // Bomba: o contador diminuiu.
        if ((sLastBombs >= 0) && (gBombCount[0] < sLastBombs)) {
            LogEvent(EVT_BOMB, 0, gBombCount[0]);
            if (sHD) {
                ds_haptic(DS_BOTH, 35, DS_AMP(100, DS_HAP_DECAY), 650); // onda de choque grave
                ds_haptic(DS_BOTH, 90, DS_AMP(80, DS_HAP_NOISE), 500);  // estrondo
            } else {
                ds_rumble(65535, 40000, 450);
            }
        }
        sLastBombs = gBombCount[0];
    } else {
        sLastBombs = -1;
    }

    UpdateTriggers(playing, player);
    UpdateLightbar(inPlay, player);
    if (sHD) UpdateHdLoops(playing, player);
    TickSched();
    UpdateRumble();
    if (sHitFlash > 0) sHitFlash--;

    ds_commit();
}

// Dano recebido. direction: 1 = direita, 2 = esquerda, 0/3/4 = frente/cima/baixo.
RECOMP_HOOK("Player_ApplyDamage") void dualsense_on_damage(Player* player, s32 direction, s32 damage) {
    if (player->num != 0) return;
    LogEvent(EVT_DAMAGE, damage, direction);
    if (damage < 10) damage = 10; // batidas leves ainda devem ser sentidas
    if (damage > sPendingDamage) sPendingDamage = damage;
    if (direction == 1) sPendingSide |= SIDE_RIGHT;
    else if (direction == 2) sPendingSide |= SIDE_LEFT;
    sHitFlash = 6;
}

// Asa atingida (inclui raspar no chao). side 1 = direita, 2 = esquerda.
RECOMP_HOOK("Player_DamageWings") void dualsense_on_wing(Player* player, s32 side, s32 damage) {
    if ((player->num != 0) || (player->form != FORM_ARWING)) return;
    LogEvent(EVT_WING, damage, side);
    sPendingSide = (side == 1) ? SIDE_RIGHT : SIDE_LEFT; // a asa e a informacao mais precisa
    if (damage > sPendingDamage) sPendingDamage = damage;
}

// Todo reflexo de tiro durante o giro toca este som.
RECOMP_HOOK("Audio_PlaySfx") void dualsense_on_sfx(u32 sfxId, f32* sfxSource, u8 token, f32* freqMod, f32* volMod,
                                                  s8* reverbAdd) {
    // sfxSource = posicao do som relativa a camera; maior eixo serve de "distancia" aproximada.
    // 0 = som sem posicao no mundo.
    s32 dist = 0;
    if (sfxSource != NULL) {
        f32 m = AbsF(sfxSource[0]);
        if (AbsF(sfxSource[1]) > m) m = AbsF(sfxSource[1]);
        if (AbsF(sfxSource[2]) > m) m = AbsF(sfxSource[2]);
        dist = (m > 99999.0f) ? 99999 : (s32) m;
    }
    LogEvent(EVT_SFX, (s32) sfxId, ShieldPct(&gPlayer[0]) | (dist << 8));
    if ((gGameState == GSTATE_PLAY) && (gPlayState > PLAY_INIT)) SfxVibration(sfxId, dist);
    if ((sfxId == SFX_ROLLING_REFLECT) && (sPendingDamage == 0)) {
        sReflectStep = 6;
    }
}

// Tiro de laser da Arwing: "tic" curto no motor fino.
RECOMP_HOOK("Player_ArwingLaser") void dualsense_on_laser(Player* player) {
    if (player->num != 0) return;
    if (sHD) {
        // "Tic" seco nos dois lados; laser duplo/hiper um pouco mais encorpado.
        ds_haptic(DS_BOTH, 230, DS_AMP((gLaserStrength[0] >= 1) ? 30 : 22, DS_HAP_DECAY), 35);
    } else {
        ds_rumble(0, (gLaserStrength[0] >= 1) ? 22000 : 15000, 35);
    }
}

// ---------------- Exportacoes para outros mods (ex.: "Radio no DualSense") ----------------
// Outros mods nao podem carregar a mesma DLL de novo; eles chamam estas funcoes via
// RECOMP_IMPORT("sf64_dualsense", ...), e elas repassam para a DLL.
RECOMP_EXPORT void dsx_speaker_config(int enabled, int volume, int output) {
    ds_speaker_config(enabled, volume, output);
}

RECOMP_EXPORT int dsx_speaker_available(void) {
    return ds_speaker_available();
}

RECOMP_EXPORT void dsx_speaker_push(void* stereoS16, int frames, int sampleRate) {
    ds_speaker_push(stereoS16, frames, sampleRate);
}
