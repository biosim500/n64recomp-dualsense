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
// Katina: nave-mae (Saucerer). Ver overlays/ovl_i4/fox_ka.c na decomp.
#define SFX_EARTHQUAKE      0x11000011 // nave-mae chegando (o chao treme)
#define SFX_KA_HATCH_OPEN   0x1903203F // escotilhas abrindo/fechando
#define SFX_KA_HATCH_CLOSE  0x19032040
#define SFX_KA_CORE_OPEN    0x19032041 // nucleo exposto
#define SFX_KA_LAST_CHARGE  0x19406044 // carga final do canhao (cerca de 10 s antes do disparo)
#define SFX_KA_BEAM         0x1140B045 // canhao disparou contra a base: derrota
#define SFX_EXPLOSION_DEMO3 0x11038046 // base explodindo
#define SFX_KA_UFO_FALLING  0x11404016 // nave-mae derrotada, caindo
#define SFX_KA_UFO_BOUND    0x19408047 // nave-mae batendo no chao
// Solar: lava e o chefe (Vulkain). Ver overlays/ovl_i3/fox_so.c e o calor em engine/fox_play.c.
#define SFX_SO_OUT_PROMINENCE 0x19035053 // coluna de fogo saindo da lava
#define SFX_SO_IN_PROMINENCE  0x19035054 // fogo caindo de volta na lava
#define SFX_SO_MAGMA_WAVE     0x11002052 // onda de magma
#define SFX_SO_OUT_MAGMA      0x19036053 // chefe emergindo da lava
#define SFX_SO_BOSS_CRY       0x29432073 // rugido do chefe
#define SFX_SO_BOSS_SWING     0x29432077 // golpe com o braco
#define SFX_SO_BOSS_DAMAGE    0x29433074 // chefe atingido
#define SFX_SO_BOSS_BROKEN    0x29434075 // parte do chefe destruida
#define SFX_SO_BOSS_DOWN      0x39439076 // chefe derrotado
#define SFX_DOWN_IMPACT       0x2940D09A // chefe caindo/batendo
// Sector Y: robos gigantes (Shogun). Ver overlays/ovl_i6/fox_sy.c.
#define SFX_MS_DASH           0x2902306C // robo dando impulso
#define SFX_MS_PUNCH          0x2903401C // soco
#define SFX_MS_KICK           0x2902306D // chute
#define SFX_MS_LAND           0x19031003 // robo aterrissando
#define SFX_HEAVY_WALK        0x29022019 // passos pesados
#define SFX_MS_SHIELD_BROKEN  0x2903A06F // escudo do robo quebrado
#define SFX_MS_SHOT_L         0x2901306E // tiro grande do robo
#define SFX_MS_EXPLOSION_S    0x2903A060 // explosao no robo
#define SFX_BURNER_L          0x3102505A // propulsor do robo
#define SFX_BROKEN_SPARK_L    0x1900404F // nave destruida soltando faiscas
#define SFX_KNOCK_DOWN        0x2943500F // robo derrubado
// Landmaster (tanque). Ver engine/fox_tank.c.
#define SFX_TANK_SHOT         0x09000014 // canhao do tanque
#define SFX_TANK_BOUND        0x09008015 // tanque aterrissando ou batendo na parede
#define SFX_TANK_GO_UP        0x01008016 // propulsores ligados (pairar)
#define SFX_TANK_DASH         0x0900402F // arrancada
#define SFX_TANK_SLIDE        0x1100000A // derrapagem lateral
// Titania: Goras (chefe), Desert Crawler e bombas. Ver overlays/ovl_i5/fox_ti.c.
#define SFX_TI_APPEAR_SAND    0x2900502A // chefe saindo da areia
#define SFX_TI_AT_CRY         0x2940702B // rugido de ataque
#define SFX_TI_DM_CRY         0x2940802C // chefe gritando de dor
#define SFX_TI_DW_CRY         0x2940902D // grito final
#define SFX_BOSS_ATTACK       0x29403031 // golpe do chefe
#define SFX_BOSS_CHARGE       0x39435830 // carregando o raio
#define SFX_BOSS_BEAM0        0x3143102F // raio disparado
#define SFX_HEART_OPEN        0x2900803F // coracao exposto
#define SFX_HEARTBEAT         0x11003023 // batimento do coracao (som em loop, parado por Audio_KillSfx...)
#define SFX_GATHER_PARTS      0x11033022 // ossos se juntando
#define SFX_HEAVY_WALK1       0x2902201F // passos do Desert Crawler
#define SFX_HEAVY_WALK2       0x29406029 // passos do chefe
#define SFX_HEAVY_JUMP        0x29023020 // Desert Crawler pulando
#define SFX_HEAVY_BOUND       0x29034021 // Desert Crawler caindo
#define SFX_BOMB_ALARM        0x19000029 // bomba no chao apitando
#define SFX_BOMB_ALARM_LAST   0x19000032 // ultimo apito antes de explodir
// Area 6: Gorgon (chefe). Ver overlays/ovl_i3/fox_a6.c.
#define SFX_A6_WARP_OUT       0x39408092 // chefe se teletransportando (saindo)
#define SFX_A6_WARP_IN        0x39408091 // chefe reaparecendo
#define SFX_A6_SHIELD_STOP    0x19004051 // escudos giratorios travando
#define SFX_A6_COVER_OPEN     0x31404066 // tampa do nucleo abrindo
#define SFX_A6_COVER_CLOSE    0x31404067 // tampa do nucleo fechando
#define SFX_A6_COVER_STOP     0x39404068 // tampa travando
#define SFX_A6_ENERGY_BALL    0x31008069 // bola de energia do nucleo
#define SFX_A6_BOSS_CHARGE    0x39033093 // carga do ataque grande
#define SFX_A6_ARM_SWING      0x29034065 // bracos golpeando
#define SFX_A6_SPARK_DAMAGE   0x29033064 // braco atingido soltando faiscas
#define SFX_EXPLOSION_DEMO5   0x3143402E // explosao final do chefe
// Venom 1: Golemech (chefe), pilares e estatuas. Ver overlays/ovl_i1/fox_ve1.c.
#define SFX_VE_WALK           0x29032080 // passos do Golemech
#define SFX_VE_JUMP           0x29033081
#define SFX_VE_LAND           0x29034082 // aterrissagem
#define SFX_VE_BOUND          0x29405084 // pancada no chao
#define SFX_VE_ATTACK         0x31030083
#define SFX_VE_DAMAGE         0x31034064 // Golemech atingido
#define SFX_VE_BROKEN         0x19030059 // pedaco da armadura arrancado
#define SFX_POLE_MOVE         0x1903205B // pilar subindo
#define SFX_POLE_BOUND        0x1903205C // pilar caindo
#define SFX_OB_ARM_SWING      0x1903005A // estatua girando o braco
// Andross (final das duas rotas) e o final verdadeiro. Ver overlays/ovl_i6/fox_andross.c.
#define SFX_AND_LAUGH         0x1940306E // risada
#define SFX_AND_BREATH        0x31022087 // sugando a nave
#define SFX_AND_CHOKE         0x1940306D // nave presa na boca
#define SFX_AND_BITE0         0x29022088 // mastigando
#define SFX_AND_BITE1         0x29022089
#define SFX_AND_VOMIT         0x3140208A // cuspindo a nave
#define SFX_AND_PUNCH         0x1940306A // golpes das maos
#define SFX_AND_SLAP          0x1940306B
#define SFX_AND_WHAND         0x1940306C
#define SFX_AND_GROAN         0x1940306F // gemido de dor
#define SFX_AND_EXPLOSION     0x31009063 // rosto destruido
#define SFX_AND_DEATH         0x19403070 // grito de morte
#define SFX_AND_ROBOT         0x11030073 // revelado como robo (final normal)
#define SFX_AND_BRAIN         0x11034074 // cerebro (final verdadeiro): som em loop
#define SFX_AND_SPARK         0x3103108B // cerebro soltando descargas
#define SFX_AND_WARP          0x2940B096 // cerebro se teletransportando
#define SFX_AND_CATCH         0x31408097 // cerebro atingido/agarrando
#define SFX_ROUTE_EXPLOSION1  0x11403076 // fuga pelo tunel desabando (som em loop)
#define SFX_ROUTE_EXPLOSION0  0x11403071 // explosao final da base na fuga
#define SFX_SPARK_BEAM        0x11000028 // lasers do tunel
// Sector X: Spyborg (chefe). Ver overlays/ovl_i2/fox_sx.c.
#define SFX_SX_THROW          0x2902401C // arremessando o braco
#define SFX_SX_COMBINE        0x29433022 // pecas se encaixando
#define SFX_SX_UNIT_COMBINE   0x29402024 // montagem completa
#define SFX_SX_MOTOR_ROLL     0x29400023 // girando
#define SFX_SLIPPY_HIT        0x09000004 // Slippy atingido
// Fortuna (e Katina): contagem regressiva do All-Range e a base explodindo. Ver overlays/ovl_i4/fox_fo.c
// e AllRange_DrawCountdown em engine/fox_360.c (apita a cada segundo nos ultimos 15 s).
#define SFX_COUNTDOWN         0x4900C02A
extern s32 gAllRangeCountdown[3]; // [0] minutos, [1] segundos, [2] centesimos (include/variables.h)
#define SFX_EXPLOSION_DEMO2   0x11030016 // base de Fortuna explodindo
// Aquas: Blue Marine (submarino), inimigos e o chefe Bacoon. Ver overlays/ovl_i3/fox_aq.c.
#define SFX_MAR_SHOT          0x09400021 // laser do submarino
#define SFX_MAR_TWIN_LASER    0x09400027
#define SFX_MAR_BOMB_SHOT     0x01000025 // torpedo
#define SFX_MAR_BOUND         0x09404028 // submarino batendo
#define SFX_MARINE_BOOST      0x09004030
#define SFX_MARINE_BRAKE      0x09004031
#define SFX_MAR_LOCKON        0x4900001B // mira do torpedo travou
#define SFX_SEA_EXPLOSION_S   0x29018049 // explosao abafada debaixo d'agua
#define SFX_AQ_ROCK_BOUND     0x19400007 // pedra rolando/batendo
#define SFX_AQ_PILLAR_BROKE   0x19021078 // coluna de pedra quebrando
#define SFX_OB_MINI_BOMB      0x1903001D // bomba do peixe-lanterna
#define SFX_JELLY_SPARK       0x3100208E // agua-viva eletrica
#define SFX_WT_SPARK_CHARGE   0x2900208D
#define SFX_WT_THROW          0x2900308C
#define SFX_WT_BROKEN         0x1902102F // craca do chefe destruida
#define SFX_WT_BOUND_M        0x19402031
#define SFX_SANADA_DAMAGE     0x29034045 // serpente marinha atingida
#define SFX_SANADA_DOWN       0x2902A046
#define SFX_SHELL_BEAT        0x3140904D // batimento do chefe (comeca na entrada, dura a luta toda)
#define SFX_SHELL_OPEN        0x29408055 // concha abrindo
#define SFX_SHELL_CLOSE       0x29408054 // concha fechando
#define SFX_SHELL_DAMAGE      0x2940804E
#define SFX_SHELL_DOWN        0x2940A04F // chefe derrotado
#define SFX_EYEFILM_DAMAGE    0x2940604C // olho atingido
#define SFX_EYEFILM_REVIVAL   0x29409051 // olho se regenerando
#define SFX_KAIBASHIRA_DAMAGE 0x29036050 // musculo da concha atingido
#define SFX_P_BALL_SHOT       0x2903404B // bolas disparadas pelo chefe
#define SFX_WATER_PRESSURE    0x1900002D // onda de pressao (a camera treme)
// Zoness: mar toxico, guindastes e o chefe Sarumarine. Ver overlays/ovl_i3/fox_zo.c.
#define SFX_OUT_SPLASH_L      0x1983201A // monstro saltando da agua
#define SFX_IN_SPLASH_L       0x19832019 // monstro mergulhando
#define SFX_ON_SPLASH_S       0x19000020 // mina caindo na agua
#define SFX_BIRD_DAMAGE       0x29033037
#define SFX_BIRD_DOWN         0x29018036
#define SFX_ZO_SINK_PARTS     0x2940983C // pecas do chefe afundando
#define SFX_ZO_BOSS_BEAM      0x31034025 // raio do chefe
#define SFX_ZO_MISSILE_SHOT   0x2903101B // misseis do chefe
#define SFX_ZO_S_BALL_SHOT    0x2903203B
#define SFX_PULL_CHAIN0       0x19003021 // bola de espinhos puxando a corrente
#define SFX_PULL_CHAIN1       0x3100503E // ima do guindaste puxando a corrente
#define SFX_M_BALL_SHOT       0x2900403D // bola de espinhos arremessada
#define SFX_WT_WHEEL_ROLL     0x1903001E // barreira se movendo
#define SFX_WALL_UP           0x1903001F // barreira subindo
#define SFX_BROKEN_BOX        0x1903901C // conteiner destruido
#define SFX_WT_EXPLOSION_S    0x29038033 // boia de radar explodindo
// Macbeth: o trem blindado, os desvios de trilho e o chefe Mechbeth. Ver overlays/ovl_i5/fox_ma.c.
#define SFX_MA_SWITCH_ON      0x1903205F // alvo de desvio atingido
#define SFX_MA_SWITCH_UP      0x19033008
#define SFX_MA_SWITCH_GRN     0x19020060 // sinal verde
#define SFX_MA_SWITCH_RED     0x19020061 // sinal vermelho
#define SFX_POINT_SWITCH      0x1940807B // trilho sendo desviado
#define SFX_HEAVY_SWITCH      0x1940405D // sinaleiro pesado
#define SFX_CONNECT_CUT       0x1940205E // vagao desacoplado
#define SFX_GATE_OPEN         0x1900000D // portoes
#define SFX_GATE_CLOSE        0x1900000E
#define SFX_SIDE_GATE_CLOSE   0x11001063 // barras de bloqueio
#define SFX_POST_UP           0x19001062
#define SFX_SPEAR_STICK       0x19032064 // lanca cravando
#define SFX_MA_ROCK_BOUND     0x19030006 // pedregulho quicando
#define SFX_EN_DAMAGE_M       0x29024003
#define SFX_MA_CHARGE0        0x19022067 // Mechbeth carregando
#define SFX_MA_PLATECHARGE    0x19022069 // placas carregando
#define SFX_MA_SHOT0          0x19023068
#define SFX_RNG_BEAM_SHOT     0x19006035
#define SFX_MA_RAGE           0x29036099 // Mechbeth furioso
#define SFX_EN_CATCH          0x2902405E
#define SFX_MA_HATCH          0x19034066 // escotilha do vagao
#define SFX_TRAIN_BREAK       0x31408095 // final secreto: o trem batendo no fim da linha
// Bolse: reatores do escudo, nucleo e a base explodindo. Ver overlays/ovl_i4/fox_bo.c.
#define SFX_BARRIER_RELEASE   0x19401048 // escudo da base desligou (todos os reatores destruidos)
#define SFX_BO_CORE_APPEAR    0x19034041 // nucleo emergindo
#define SFX_LONG_BEAM         0x31000013 // raio longo do nucleo
#define SFX_BOSS_EXPLOSION    0x2902F026 // a base inteira explodindo
// Sector Z: misseis contra a Great Fox. Ver overlays/ovl_i4/fox_sz.c.
// (A Great Fox atingida usa SFX_BROKEN_SPARK_L, tratado de forma especial nesta fase.)
#define SFX_PUNCH_ENGINE      0x3103A061 // missil lancado
#define SFX_DEMO_SIREN        0x49000014 // sirene de alerta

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
    s32 pct;
    if (player == NULL) return 0; // gPlayer so existe durante a partida
    pct = (maxShields > 0) ? (player->shields * 100) / maxShields : 0;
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

// Carga do canhao da nave-mae: zumbido grave que cresce ate o disparo (loop 2).
#define CHARGE_FRAMES 300
static s32 sChargeLeft = 0;

// Solar: calor da lava (loop 3). O jogo drena o escudo mais rapido quanto mais baixo voce voa;
// aqui o "bafo" quente fica mais forte perto da lava, com uma ondulacao lenta.
static void UpdateHeatLoop(s32 playing, Player* player) {
    s32 amp = 0;
    if (sHD && playing && (gCurrentLevel == LEVEL_SOLAR) && (player->state == PLAYERSTATE_ACTIVE)) {
        f32 y = player->pos.y;
        amp = (y > 600.0f) ? 4 : (y > 500.0f) ? 7 : (y > 400.0f) ? 10 : (y > 300.0f) ? 14 : (y > 200.0f) ? 18 : 24;
        amp = amp * (12 + (s32) ((sFrame / 3) % 8)) / 19; // ondula entre ~65% e 100%
    }
    ds_haptic_loop(3, DS_BOTH, 95, amp);
}

// Coracao do chefe de Titania: "tum-tum" enquanto o som de batimento toca (no maximo ~30 s).
static s32 sBossHeart = 0;

static void UpdateBossHeart(void) {
    u32 beat;
    if (sBossHeart <= 0) return;
    beat = (u32) sBossHeart % 36;
    sBossHeart--;
    if (!sHD) return;
    if (beat == 0) ds_haptic(DS_BOTH, 42, DS_AMP(55, DS_HAP_DECAY), 110);
    else if (beat == 26) ds_haptic(DS_BOTH, 42, DS_AMP(35, DS_HAP_DECAY), 90);
}

// Final verdadeiro (Venom/Andross): fuga pelo tunel desabando e o cerebro pulsando.
// Os dois comecam com um som em loop e param quando o jogo desliga esse som (ganchos no fim do arquivo).
static s32 sEscape = 0;     // frames restantes da fuga (limite de seguranca)
static s32 sBrain = 0;      // frames restantes do cerebro pulsando (limite de seguranca)

static void UpdateChargeLoop(void) {
    s32 amp = 0;
    if (sChargeLeft > 0) {
        s32 done = CHARGE_FRAMES - sChargeLeft;
        amp = 8 + done * 50 / CHARGE_FRAMES; // 8% -> 58%
        sChargeLeft--;
    }
    if (sEscape > 0) {
        // Tunel desabando: ronco grave constante + explosoes aleatorias dos dois lados.
        sEscape--;
        amp = 30 + (s32) ((sFrame * 7) % 11);
        if (sHD && ((sFrame % 17) == 0)) {
            s32 side = ((sFrame / 17) & 1) ? DS_LEFT : DS_RIGHT;
            ds_haptic(side, 45, DS_AMP(55, DS_HAP_DECAY), 250);
            ds_haptic(side, 110, DS_AMP(45, DS_HAP_NOISE), 200);
        }
    }
    if ((sBrain > 0) && sHD) {
        // Cerebro: pulsacao lenta e pesada.
        u32 beat = (u32) sBrain % 50;
        sBrain--;
        if (beat == 0) ds_haptic(DS_BOTH, 38, DS_AMP(45, DS_HAP_DECAY), 300);
    }
    ds_haptic_loop(2, DS_BOTH, 40, sHD ? amp : 0);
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
        case SFX_EARTHQUAKE: // chao tremendo
            if (sHD) {
                ds_haptic(DS_BOTH, 30, DS_AMP(45, DS_HAP_FLAT), 2000);
                ds_haptic(DS_BOTH, 60, DS_AMP(50, DS_HAP_NOISE), 1800);
            } else ds_rumble(30000, 20000, 1800);
            break;
        case SFX_KA_HATCH_OPEN: case SFX_KA_HATCH_CLOSE: // "clunk" mecanico
            if (sHD) ds_haptic(DS_BOTH, 70, DS_AMP(35, DS_HAP_DECAY), 160); else ds_rumble(14000, 8000, 120);
            break;
        case SFX_KA_CORE_OPEN: // nucleo exposto: clunk pesado em dois tempos
            if (sHD) {
                ds_haptic(DS_BOTH, 50, DS_AMP(55, DS_HAP_DECAY), 220);
                HdLater(8, DS_BOTH, 45, DS_AMP(60, DS_HAP_DECAY), 300);
            } else ds_rumble(30000, 18000, 400);
            break;
        case SFX_KA_LAST_CHARGE:
            sChargeLeft = CHARGE_FRAMES;
            break;
        case SFX_KA_BEAM: // disparo do canhao: tudo no maximo
            sChargeLeft = 0;
            if (sHD) {
                ds_haptic(DS_BOTH, 28, DS_AMP(100, DS_HAP_FLAT), 1500);
                ds_haptic(DS_BOTH, 120, DS_AMP(70, DS_HAP_NOISE), 1500);
            } else ds_rumble(65535, 65535, 1500);
            break;
        case SFX_EXPLOSION_DEMO3: // base explodindo
            if (sHD) {
                ds_haptic(DS_BOTH, 32, DS_AMP(100, DS_HAP_DECAY), 1500);
                ds_haptic(DS_BOTH, 80, DS_AMP(90, DS_HAP_NOISE), 1200);
            } else ds_rumble(65535, 50000, 1500);
            break;
        case SFX_KA_UFO_FALLING: // vitoria: a nave-mae despenca
            sChargeLeft = 0;
            if (sHD) {
                ds_haptic(DS_BOTH, 35, DS_AMP(40, DS_HAP_FLAT), 1200);
                ds_haptic(DS_BOTH, 90, DS_AMP(35, DS_HAP_NOISE), 1200);
            } else ds_rumble(25000, 15000, 1200);
            break;
        case SFX_KA_UFO_BOUND: // impacto no chao
            if (sHD) {
                ds_haptic(DS_BOTH, 30, DS_AMP(100, DS_HAP_DECAY), 1200);
                ds_haptic(DS_BOTH, 70, DS_AMP(90, DS_HAP_NOISE), 900);
            } else ds_rumble(65535, 60000, 1100);
            break;
        case SFX_SO_OUT_PROMINENCE: { // erupcao: forte se perto
            s32 amp = (dist > 0 && dist < 2000) ? 60 : 25;
            if (sHD) {
                ds_haptic(DS_BOTH, 40, DS_AMP(amp, DS_HAP_DECAY), 500);
                ds_haptic(DS_BOTH, 120, DS_AMP(amp * 3 / 4, DS_HAP_NOISE), 450);
            } else ds_rumble(amp * 600, amp * 400, 400);
            break;
        }
        case SFX_SO_IN_PROMINENCE: // fogo caindo: chiado curto
            if (sHD) ds_haptic(DS_BOTH, 150, DS_AMP(25, DS_HAP_NOISE), 250);
            break;
        case SFX_SO_MAGMA_WAVE: // onda de magma: ronco que vem e vai
            if (sHD) {
                ds_haptic(DS_BOTH, 35, DS_AMP(45, DS_HAP_FLAT), 700);
                ds_haptic(DS_BOTH, 70, DS_AMP(35, DS_HAP_NOISE), 700);
            } else ds_rumble(24000, 14000, 600);
            break;
        case SFX_SO_OUT_MAGMA: // chefe emergindo da lava
            if (sHD) {
                ds_haptic(DS_BOTH, 30, DS_AMP(70, DS_HAP_FLAT), 1200);
                ds_haptic(DS_BOTH, 80, DS_AMP(60, DS_HAP_NOISE), 1200);
            } else ds_rumble(45000, 30000, 1100);
            break;
        case SFX_SO_BOSS_CRY: // rugido
            if (sHD) {
                ds_haptic(DS_BOTH, 45, DS_AMP(55, DS_HAP_FLAT), 900);
                ds_haptic(DS_BOTH, 100, DS_AMP(45, DS_HAP_NOISE), 900);
            } else ds_rumble(30000, 25000, 800);
            break;
        case SFX_SO_BOSS_SWING: // golpe passando: lufada
            if (sHD) ds_haptic(DS_BOTH, 60, DS_AMP(45, DS_HAP_NOISE), 300); else ds_rumble(20000, 15000, 250);
            break;
        case SFX_SO_BOSS_DAMAGE: // acertou o chefe: baque seco
            if (sHD) ds_haptic(DS_BOTH, 90, DS_AMP(35, DS_HAP_DECAY), 90); else ds_rumble(0, 16000, 70);
            break;
        case SFX_SO_BOSS_BROKEN: // parte arrancada
            if (sHD) {
                ds_haptic(DS_BOTH, 40, DS_AMP(80, DS_HAP_DECAY), 500);
                ds_haptic(DS_BOTH, 110, DS_AMP(65, DS_HAP_NOISE), 400);
            } else ds_rumble(50000, 35000, 450);
            break;
        case SFX_SO_BOSS_DOWN: // chefe derrotado: estrondo longo
            if (sHD) {
                ds_haptic(DS_BOTH, 32, DS_AMP(90, DS_HAP_DECAY), 1400);
                ds_haptic(DS_BOTH, 85, DS_AMP(70, DS_HAP_NOISE), 1100);
            } else ds_rumble(60000, 45000, 1300);
            break;
        case SFX_DOWN_IMPACT: // impacto pesado no chao/lava
            if (sHD) {
                ds_haptic(DS_BOTH, 30, DS_AMP(100, DS_HAP_DECAY), 900);
                ds_haptic(DS_BOTH, 70, DS_AMP(80, DS_HAP_NOISE), 700);
            } else ds_rumble(65535, 55000, 900);
            break;
        case SFX_MS_DASH: // impulso do robo: lufada leve
            if (sHD) ds_haptic(DS_BOTH, 120, DS_AMP(22, DS_HAP_NOISE), 180);
            break;
        case SFX_MS_PUNCH: case SFX_MS_KICK: { // golpe: baque pesado, mais forte se perto
            s32 amp = (dist > 0 && dist < 2000) ? 75 : 40;
            if (sHD) {
                ds_haptic(DS_BOTH, 45, DS_AMP(amp, DS_HAP_DECAY), 250);
                ds_haptic(DS_BOTH, 130, DS_AMP(amp / 2, DS_HAP_NOISE), 150);
            } else ds_rumble(amp * 600, amp * 400, 220);
            break;
        }
        case SFX_MS_LAND: // aterrissagem: tum grave
            if (sHD) ds_haptic(DS_BOTH, 35, DS_AMP(60, DS_HAP_DECAY), 350); else ds_rumble(36000, 20000, 300);
            break;
        case SFX_HEAVY_WALK: { // passo: so sente se o robo estiver perto
            s32 amp = (dist > 0 && dist < 2500) ? 35 : 12;
            if (sHD) ds_haptic(DS_BOTH, 38, DS_AMP(amp, DS_HAP_DECAY), 200); else if (amp > 20) ds_rumble(16000, 6000, 150);
            break;
        }
        case SFX_MS_SHIELD_BROKEN: // escudo quebrou: estalo + ruido
            if (sHD) {
                ds_haptic(DS_BOTH, 240, DS_AMP(50, DS_HAP_DECAY), 120);
                ds_haptic(DS_BOTH, 90, DS_AMP(60, DS_HAP_NOISE), 350);
            } else ds_rumble(30000, 30000, 350);
            break;
        case SFX_MS_SHOT_L: // tiro grande: coice grave
            if (sHD) ds_haptic(DS_BOTH, 55, DS_AMP(45, DS_HAP_DECAY), 200); else ds_rumble(20000, 12000, 160);
            break;
        case SFX_MS_EXPLOSION_S:
            if (sHD) {
                ds_haptic(DS_BOTH, 45, DS_AMP(55, DS_HAP_DECAY), 300);
                ds_haptic(DS_BOTH, 110, DS_AMP(45, DS_HAP_NOISE), 250);
            } else ds_rumble(32000, 22000, 260);
            break;
        case SFX_BURNER_L: // propulsor: ronco crescente
            if (sHD) {
                ds_haptic(DS_BOTH, 50, DS_AMP(35, DS_HAP_FLAT), 700);
                ds_haptic(DS_BOTH, 140, DS_AMP(30, DS_HAP_NOISE), 700);
            } else ds_rumble(20000, 16000, 600);
            break;
        case SFX_BROKEN_SPARK_L:
            if (gCurrentLevel == LEVEL_SECTOR_Z) {
                // Sector Z: um missil atingiu a Great Fox. Impacto pesado + faiscas.
                if (sHD) {
                    ds_haptic(DS_BOTH, 30, DS_AMP(90, DS_HAP_DECAY), 900);
                    ds_haptic(DS_BOTH, 90, DS_AMP(70, DS_HAP_NOISE), 700);
                    HdLater(10, DS_BOTH, 260, DS_AMP(35, DS_HAP_NOISE), 500);
                } else ds_rumble(60000, 50000, 900);
            } else if (sHD) {
                ds_haptic(DS_BOTH, 260, DS_AMP(22, DS_HAP_NOISE), 300); // faiscas: crepitar fino
            }
            break;
        case SFX_KNOCK_DOWN: // robo derrubado
            if (sHD) {
                ds_haptic(DS_BOTH, 32, DS_AMP(85, DS_HAP_DECAY), 700);
                ds_haptic(DS_BOTH, 80, DS_AMP(65, DS_HAP_NOISE), 500);
            } else ds_rumble(55000, 40000, 650);
            break;
        // ---- Landmaster ----
        case SFX_TANK_SHOT: // canhao: coice curto
            if (sHD) {
                ds_haptic(DS_BOTH, 65, DS_AMP(40, DS_HAP_DECAY), 90);
                ds_haptic(DS_BOTH, 200, DS_AMP(20, DS_HAP_DECAY), 40);
            } else ds_rumble(18000, 14000, 70);
            break;
        case SFX_TANK_BOUND: // aterrissagem ou parede: pancada no chassi
            if (sHD) {
                ds_haptic(DS_BOTH, 40, DS_AMP(60, DS_HAP_DECAY), 260);
                ds_haptic(DS_BOTH, 120, DS_AMP(40, DS_HAP_NOISE), 150);
            } else ds_rumble(36000, 22000, 220);
            break;
        case SFX_TANK_GO_UP: // propulsores ligando
            if (sHD) ds_haptic(DS_BOTH, 75, DS_AMP(30, DS_HAP_NOISE), 400); else ds_rumble(14000, 12000, 300);
            break;
        case SFX_TANK_DASH: // arrancada: empurrao
            if (sHD) ds_haptic(DS_BOTH, 50, DS_AMP(45, DS_HAP_DECAY), 300); else ds_rumble(24000, 16000, 250);
            break;
        case SFX_TANK_SLIDE: // derrapagem: esteiras raspando
            if (sHD) ds_haptic(DS_BOTH, 140, DS_AMP(35, DS_HAP_NOISE), 350); else ds_rumble(12000, 18000, 300);
            break;
        // ---- Titania ----
        case SFX_TI_APPEAR_SAND: // chefe saindo da areia
            if (sHD) {
                ds_haptic(DS_BOTH, 30, DS_AMP(65, DS_HAP_FLAT), 1200);
                ds_haptic(DS_BOTH, 90, DS_AMP(55, DS_HAP_NOISE), 1200);
            } else ds_rumble(42000, 30000, 1100);
            break;
        case SFX_TI_AT_CRY: case SFX_TI_DM_CRY: // rugidos
            if (sHD) {
                ds_haptic(DS_BOTH, 45, DS_AMP(50, DS_HAP_FLAT), 700);
                ds_haptic(DS_BOTH, 100, DS_AMP(40, DS_HAP_NOISE), 700);
            } else ds_rumble(28000, 22000, 600);
            break;
        case SFX_TI_DW_CRY: // grito final
            sBossHeart = 0;
            if (sHD) {
                ds_haptic(DS_BOTH, 35, DS_AMP(80, DS_HAP_FLAT), 1500);
                ds_haptic(DS_BOTH, 90, DS_AMP(60, DS_HAP_NOISE), 1500);
            } else ds_rumble(50000, 40000, 1400);
            break;
        case SFX_BOSS_ATTACK: // golpe do chefe
            if (sHD) {
                ds_haptic(DS_BOTH, 40, DS_AMP(70, DS_HAP_DECAY), 350);
                ds_haptic(DS_BOTH, 110, DS_AMP(50, DS_HAP_NOISE), 250);
            } else ds_rumble(42000, 30000, 300);
            break;
        case SFX_BOSS_CHARGE: // carregando o raio: zumbido que sobe
            if (sHD) {
                ds_haptic(DS_BOTH, 60, DS_AMP(20, DS_HAP_FLAT), 400);
                HdLater(12, DS_BOTH, 80, DS_AMP(35, DS_HAP_FLAT), 400);
                HdLater(24, DS_BOTH, 100, DS_AMP(50, DS_HAP_FLAT), 400);
            } else ds_rumble(16000, 20000, 1000);
            break;
        case SFX_BOSS_BEAM0: // raio
            if (sHD) {
                ds_haptic(DS_BOTH, 50, DS_AMP(70, DS_HAP_FLAT), 900);
                ds_haptic(DS_BOTH, 160, DS_AMP(45, DS_HAP_NOISE), 900);
            } else ds_rumble(45000, 45000, 800);
            break;
        case SFX_HEART_OPEN: // peito abrindo
            if (sHD) ds_haptic(DS_BOTH, 55, DS_AMP(50, DS_HAP_DECAY), 400); else ds_rumble(26000, 16000, 350);
            break;
        case SFX_HEARTBEAT: // coracao exposto: "tum-tum" ate o jogo parar o som
            sBossHeart = 900;
            break;
        case SFX_GATHER_PARTS: // ossos se juntando: chacoalhar
            if (sHD) ds_haptic(DS_BOTH, 180, DS_AMP(30, DS_HAP_NOISE), 900); else ds_rumble(10000, 16000, 800);
            break;
        case SFX_HEAVY_WALK1: case SFX_HEAVY_WALK2: { // passos gigantes
            s32 amp = (dist > 0 && dist < 2500) ? 45 : 15;
            if (sHD) ds_haptic(DS_BOTH, 35, DS_AMP(amp, DS_HAP_DECAY), 220); else if (amp > 20) ds_rumble(20000, 8000, 160);
            break;
        }
        case SFX_HEAVY_JUMP:
            if (sHD) ds_haptic(DS_BOTH, 50, DS_AMP(40, DS_HAP_DECAY), 250); else ds_rumble(20000, 12000, 200);
            break;
        case SFX_HEAVY_BOUND: // caiu perto: pancada forte
            if (sHD) {
                ds_haptic(DS_BOTH, 30, DS_AMP(80, DS_HAP_DECAY), 500);
                ds_haptic(DS_BOTH, 90, DS_AMP(55, DS_HAP_NOISE), 350);
            } else ds_rumble(50000, 30000, 450);
            break;
        case SFX_BOMB_ALARM: // bomba apitando: tic agudo
            if (sHD) ds_haptic(DS_BOTH, 320, DS_AMP(20, DS_HAP_DECAY), 30);
            break;
        case SFX_BOMB_ALARM_LAST:
            if (sHD) ds_haptic(DS_BOTH, 320, DS_AMP(40, DS_HAP_DECAY), 60); else ds_rumble(0, 14000, 60);
            break;
        // ---- Area 6 (Gorgon) ----
        case SFX_A6_WARP_OUT: // some: onda que vai da direita para a esquerda e some
            if (sHD) {
                ds_haptic(DS_RIGHT, 70, DS_AMP(50, DS_HAP_DECAY), 300);
                HdLater(6, DS_LEFT, 90, DS_AMP(35, DS_HAP_DECAY), 300);
            } else ds_rumble(20000, 26000, 400);
            break;
        case SFX_A6_WARP_IN: // reaparece: onda que vem da esquerda e cresce
            if (sHD) {
                ds_haptic(DS_LEFT, 90, DS_AMP(35, DS_HAP_DECAY), 300);
                HdLater(6, DS_BOTH, 50, DS_AMP(60, DS_HAP_DECAY), 400);
            } else ds_rumble(30000, 22000, 450);
            break;
        case SFX_A6_SHIELD_STOP: case SFX_A6_COVER_STOP: // travas mecanicas: clunk
            if (sHD) ds_haptic(DS_BOTH, 60, DS_AMP(45, DS_HAP_DECAY), 180); else ds_rumble(20000, 12000, 150);
            break;
        case SFX_A6_COVER_OPEN: case SFX_A6_COVER_CLOSE: // tampa deslizando: ronco mecanico
            if (sHD) {
                ds_haptic(DS_BOTH, 55, DS_AMP(35, DS_HAP_FLAT), 600);
                ds_haptic(DS_BOTH, 150, DS_AMP(20, DS_HAP_NOISE), 600);
            } else ds_rumble(16000, 12000, 500);
            break;
        case SFX_A6_ENERGY_BALL: // disparo do nucleo
            if (sHD) {
                ds_haptic(DS_BOTH, 70, DS_AMP(55, DS_HAP_DECAY), 350);
                ds_haptic(DS_BOTH, 220, DS_AMP(30, DS_HAP_DECAY), 150);
            } else ds_rumble(30000, 26000, 300);
            break;
        case SFX_A6_BOSS_CHARGE: // carga do ataque grande: zumbido em degraus
            if (sHD) {
                ds_haptic(DS_BOTH, 60, DS_AMP(20, DS_HAP_FLAT), 500);
                HdLater(15, DS_BOTH, 80, DS_AMP(35, DS_HAP_FLAT), 500);
                HdLater(30, DS_BOTH, 100, DS_AMP(55, DS_HAP_FLAT), 500);
            } else ds_rumble(16000, 22000, 1300);
            break;
        case SFX_A6_ARM_SWING: // bracos: lufada pesada
            if (sHD) {
                ds_haptic(DS_BOTH, 45, DS_AMP(50, DS_HAP_DECAY), 300);
                ds_haptic(DS_BOTH, 90, DS_AMP(40, DS_HAP_NOISE), 300);
            } else ds_rumble(28000, 20000, 280);
            break;
        case SFX_A6_SPARK_DAMAGE: // braco atingido: baque + faiscas
            if (sHD) {
                ds_haptic(DS_BOTH, 80, DS_AMP(40, DS_HAP_DECAY), 120);
                ds_haptic(DS_BOTH, 260, DS_AMP(30, DS_HAP_NOISE), 250);
            } else ds_rumble(16000, 20000, 200);
            break;
        case SFX_EXPLOSION_DEMO5: // chefe explodindo: estrondo longo
            if (sHD) {
                ds_haptic(DS_BOTH, 30, DS_AMP(100, DS_HAP_DECAY), 1600);
                ds_haptic(DS_BOTH, 80, DS_AMP(85, DS_HAP_NOISE), 1300);
                HdLater(25, DS_BOTH, 40, DS_AMP(70, DS_HAP_DECAY), 800);
            } else ds_rumble(65535, 55000, 1600);
            break;
        // ---- Venom 1 (Golemech) ----
        case SFX_VE_WALK: { // passos de pedra
            s32 amp = (dist > 0 && dist < 3000) ? 45 : 18;
            if (sHD) ds_haptic(DS_BOTH, 32, DS_AMP(amp, DS_HAP_DECAY), 240); else if (amp > 20) ds_rumble(22000, 8000, 180);
            break;
        }
        case SFX_VE_JUMP:
            if (sHD) ds_haptic(DS_BOTH, 50, DS_AMP(40, DS_HAP_DECAY), 250); else ds_rumble(20000, 12000, 200);
            break;
        case SFX_VE_LAND: case SFX_VE_BOUND: case SFX_POLE_BOUND: // pancadas pesadas no chao
            if (sHD) {
                ds_haptic(DS_BOTH, 30, DS_AMP(85, DS_HAP_DECAY), 600);
                ds_haptic(DS_BOTH, 85, DS_AMP(60, DS_HAP_NOISE), 400);
            } else ds_rumble(55000, 35000, 500);
            break;
        case SFX_VE_ATTACK: case SFX_OB_ARM_SWING:
            if (sHD) {
                ds_haptic(DS_BOTH, 45, DS_AMP(55, DS_HAP_DECAY), 300);
                ds_haptic(DS_BOTH, 100, DS_AMP(40, DS_HAP_NOISE), 250);
            } else ds_rumble(30000, 20000, 260);
            break;
        case SFX_VE_DAMAGE: // acertou a pedra: baque seco
            if (sHD) ds_haptic(DS_BOTH, 90, DS_AMP(35, DS_HAP_DECAY), 90); else ds_rumble(0, 16000, 70);
            break;
        case SFX_VE_BROKEN: // pedaco arrancado
            if (sHD) {
                ds_haptic(DS_BOTH, 40, DS_AMP(75, DS_HAP_DECAY), 450);
                ds_haptic(DS_BOTH, 120, DS_AMP(60, DS_HAP_NOISE), 350);
            } else ds_rumble(45000, 35000, 400);
            break;
        case SFX_POLE_MOVE: // pilar subindo: ronco de pedra
            if (sHD) ds_haptic(DS_BOTH, 40, DS_AMP(35, DS_HAP_NOISE), 700); else ds_rumble(16000, 10000, 600);
            break;
        // ---- Andross ----
        case SFX_AND_LAUGH: // risada: tremor grave
            if (sHD) ds_haptic(DS_BOTH, 35, DS_AMP(40, DS_HAP_FLAT), 1500); else ds_rumble(20000, 12000, 1400);
            break;
        case SFX_AND_BREATH: // sugando: puxao que cresce
            if (sHD) {
                ds_haptic(DS_BOTH, 50, DS_AMP(25, DS_HAP_NOISE), 500);
                HdLater(15, DS_BOTH, 50, DS_AMP(45, DS_HAP_NOISE), 500);
                HdLater(30, DS_BOTH, 50, DS_AMP(65, DS_HAP_NOISE), 600);
            } else ds_rumble(25000, 25000, 1500);
            break;
        case SFX_AND_CHOKE: // engolido
            if (sHD) ds_haptic(DS_BOTH, 40, DS_AMP(60, DS_HAP_DECAY), 400); else ds_rumble(36000, 24000, 350);
            break;
        case SFX_AND_BITE0: case SFX_AND_BITE1: // mastigado: esmagamento
            if (sHD) {
                ds_haptic(DS_BOTH, 35, DS_AMP(80, DS_HAP_DECAY), 250);
                ds_haptic(DS_BOTH, 140, DS_AMP(60, DS_HAP_NOISE), 200);
            } else ds_rumble(50000, 40000, 220);
            break;
        case SFX_AND_VOMIT: // cuspido: empurrao forte
            if (sHD) {
                ds_haptic(DS_BOTH, 45, DS_AMP(75, DS_HAP_DECAY), 450);
                ds_haptic(DS_BOTH, 100, DS_AMP(55, DS_HAP_NOISE), 400);
            } else ds_rumble(48000, 36000, 400);
            break;
        case SFX_AND_PUNCH: case SFX_AND_SLAP: case SFX_AND_WHAND: // maos gigantes
            if (sHD) {
                ds_haptic(DS_BOTH, 38, DS_AMP(70, DS_HAP_DECAY), 380);
                ds_haptic(DS_BOTH, 100, DS_AMP(50, DS_HAP_NOISE), 280);
            } else ds_rumble(44000, 30000, 330);
            break;
        case SFX_AND_GROAN:
            if (sHD) ds_haptic(DS_BOTH, 45, DS_AMP(40, DS_HAP_FLAT), 600); else ds_rumble(18000, 14000, 500);
            break;
        case SFX_AND_EXPLOSION: case SFX_ROUTE_EXPLOSION0: // destruicao final
            if (sHD) {
                ds_haptic(DS_BOTH, 28, DS_AMP(100, DS_HAP_DECAY), 1800);
                ds_haptic(DS_BOTH, 75, DS_AMP(90, DS_HAP_NOISE), 1500);
                HdLater(25, DS_BOTH, 35, DS_AMP(80, DS_HAP_DECAY), 1000);
            } else ds_rumble(65535, 60000, 1800);
            break;
        case SFX_AND_DEATH: // grito de morte
            if (sHD) {
                ds_haptic(DS_BOTH, 35, DS_AMP(65, DS_HAP_FLAT), 1800);
                ds_haptic(DS_BOTH, 90, DS_AMP(45, DS_HAP_NOISE), 1800);
            } else ds_rumble(40000, 30000, 1700);
            break;
        case SFX_AND_ROBOT: // era um robo: estalos mecanicos
            if (sHD) {
                ds_haptic(DS_BOTH, 250, DS_AMP(40, DS_HAP_DECAY), 80);
                HdLater(5, DS_BOTH, 250, DS_AMP(40, DS_HAP_DECAY), 80);
                HdLater(10, DS_BOTH, 60, DS_AMP(55, DS_HAP_DECAY), 300);
            } else ds_rumble(20000, 26000, 500);
            break;
        case SFX_AND_BRAIN: // cerebro do final verdadeiro: comeca a pulsar
            sBrain = 3600;
            break;
        case SFX_AND_SPARK: // descarga eletrica
            if (sHD) ds_haptic(DS_BOTH, 280, DS_AMP(40, DS_HAP_NOISE), 300); else ds_rumble(10000, 22000, 250);
            break;
        case SFX_AND_WARP: // teletransporte do cerebro
            if (sHD) {
                ds_haptic(DS_RIGHT, 70, DS_AMP(45, DS_HAP_DECAY), 250);
                HdLater(6, DS_LEFT, 70, DS_AMP(45, DS_HAP_DECAY), 250);
            } else ds_rumble(20000, 24000, 350);
            break;
        case SFX_AND_CATCH:
            if (sHD) ds_haptic(DS_BOTH, 60, DS_AMP(50, DS_HAP_DECAY), 300); else ds_rumble(28000, 20000, 250);
            break;
        case SFX_ROUTE_EXPLOSION1: // fuga pelo tunel comecou
            sBrain = 0;
            sEscape = 3600;
            break;
        case SFX_SPARK_BEAM: // lasers do tunel
            if (sHD) ds_haptic(DS_BOTH, 240, DS_AMP(30, DS_HAP_NOISE), 250);
            break;
        // ---- Sector X (Spyborg) ----
        case SFX_SX_THROW: // braco arremessado: lufada pesada
            if (sHD) {
                ds_haptic(DS_BOTH, 50, DS_AMP(50, DS_HAP_DECAY), 300);
                ds_haptic(DS_BOTH, 120, DS_AMP(35, DS_HAP_NOISE), 300);
            } else ds_rumble(26000, 18000, 260);
            break;
        case SFX_SX_COMBINE: // pecas encaixando: clunk metalico duplo
            if (sHD) {
                ds_haptic(DS_BOTH, 70, DS_AMP(50, DS_HAP_DECAY), 150);
                HdLater(5, DS_BOTH, 200, DS_AMP(30, DS_HAP_DECAY), 80);
            } else ds_rumble(24000, 18000, 200);
            break;
        case SFX_SX_UNIT_COMBINE: // montagem completa: clunk pesado
            if (sHD) {
                ds_haptic(DS_BOTH, 45, DS_AMP(70, DS_HAP_DECAY), 400);
                ds_haptic(DS_BOTH, 180, DS_AMP(35, DS_HAP_DECAY), 120);
            } else ds_rumble(40000, 26000, 350);
            break;
        case SFX_SX_MOTOR_ROLL: // girando: motor zumbindo
            if (sHD) ds_haptic(DS_BOTH, 90, DS_AMP(35, DS_HAP_FLAT), 800); else ds_rumble(14000, 16000, 700);
            break;
        case SFX_SLIPPY_HIT: // Slippy atingido: pancada distante
            if (sHD) ds_haptic(DS_BOTH, 60, DS_AMP(45, DS_HAP_DECAY), 300); else ds_rumble(22000, 14000, 250);
            break;
        // ---- Fortuna / contagem regressiva ----
        case SFX_COUNTDOWN: { // tique a cada segundo, cada vez mais forte ate o zero
            s32 left = gAllRangeCountdown[1];
            s32 amp;
            if (left < 0) left = 0;
            if (left > 15) left = 15;
            amp = 20 + (15 - left) * 4; // 20% com 15 s -> 80% no fim
            if (sHD) {
                ds_haptic(DS_BOTH, 55, DS_AMP(amp, DS_HAP_DECAY), 120);
                ds_haptic(DS_BOTH, 240, DS_AMP(amp / 2, DS_HAP_DECAY), 40);
            } else ds_rumble(amp * 400, amp * 300, 100);
            break;
        }
        case SFX_EXPLOSION_DEMO2: // base explodindo
            if (sHD) {
                ds_haptic(DS_BOTH, 28, DS_AMP(100, DS_HAP_DECAY), 1800);
                ds_haptic(DS_BOTH, 75, DS_AMP(85, DS_HAP_NOISE), 1500);
                HdLater(25, DS_BOTH, 35, DS_AMP(75, DS_HAP_DECAY), 1000);
            } else ds_rumble(65535, 60000, 1800);
            break;
        // ---- Aquas: Blue Marine ----
        case SFX_MAR_SHOT: case SFX_MAR_TWIN_LASER: // laser: tic abafado (debaixo d'agua)
            if (sHD) ds_haptic(DS_BOTH, 160, DS_AMP(22, DS_HAP_DECAY), 40); else ds_rumble(0, 13000, 35);
            break;
        case SFX_MAR_BOMB_SHOT: // torpedo saindo: empurrao + bolhas
            if (sHD) {
                ds_haptic(DS_BOTH, 55, DS_AMP(45, DS_HAP_DECAY), 200);
                ds_haptic(DS_BOTH, 200, DS_AMP(20, DS_HAP_NOISE), 300);
            } else ds_rumble(22000, 14000, 180);
            break;
        case SFX_MAR_BOUND: // casco batendo
            if (sHD) {
                ds_haptic(DS_BOTH, 45, DS_AMP(60, DS_HAP_DECAY), 300);
                ds_haptic(DS_BOTH, 130, DS_AMP(40, DS_HAP_NOISE), 200);
            } else ds_rumble(36000, 22000, 250);
            break;
        case SFX_MARINE_BOOST: // helice acelerando
            if (sHD) ds_haptic(DS_BOTH, 60, DS_AMP(35, DS_HAP_DECAY), 300); else ds_rumble(18000, 12000, 250);
            break;
        case SFX_MARINE_BRAKE:
            if (sHD) ds_haptic(DS_BOTH, 40, DS_AMP(30, DS_HAP_DECAY), 300); else ds_rumble(14000, 8000, 250);
            break;
        case SFX_MAR_LOCKON: // mira travou: clique
            if (sHD) ds_haptic(DS_BOTH, 260, DS_AMP(30, DS_HAP_DECAY), 40); else ds_rumble(0, 14000, 40);
            break;
        // ---- Aquas: cenario e inimigos ----
        case SFX_SEA_EXPLOSION_S: case SFX_OB_MINI_BOMB: // explosao abafada
            if (sHD) {
                ds_haptic(DS_BOTH, 40, DS_AMP(50, DS_HAP_DECAY), 350);
                ds_haptic(DS_BOTH, 80, DS_AMP(30, DS_HAP_NOISE), 300);
            } else ds_rumble(28000, 16000, 300);
            break;
        case SFX_AQ_ROCK_BOUND: { // pedras: so forte se perto
            s32 amp = (dist > 0 && dist < 2000) ? 50 : 18;
            if (sHD) ds_haptic(DS_BOTH, 35, DS_AMP(amp, DS_HAP_DECAY), 300); else if (amp > 20) ds_rumble(24000, 12000, 220);
            break;
        }
        case SFX_AQ_PILLAR_BROKE: case SFX_WT_BROKEN: // pedra/casca quebrando
            if (sHD) {
                ds_haptic(DS_BOTH, 40, DS_AMP(65, DS_HAP_DECAY), 450);
                ds_haptic(DS_BOTH, 110, DS_AMP(50, DS_HAP_NOISE), 350);
            } else ds_rumble(40000, 28000, 400);
            break;
        case SFX_JELLY_SPARK: case SFX_WT_SPARK_CHARGE: // choque eletrico
            if (sHD) ds_haptic(DS_BOTH, 280, DS_AMP(35, DS_HAP_NOISE), 300); else ds_rumble(8000, 20000, 250);
            break;
        case SFX_WT_THROW: case SFX_WT_BOUND_M:
            if (sHD) ds_haptic(DS_BOTH, 50, DS_AMP(40, DS_HAP_DECAY), 250); else ds_rumble(20000, 12000, 200);
            break;
        case SFX_SANADA_DAMAGE: case SFX_KAIBASHIRA_DAMAGE: case SFX_SHELL_DAMAGE: case SFX_EYEFILM_DAMAGE:
            // acertou um inimigo grande: baque seco
            if (sHD) ds_haptic(DS_BOTH, 85, DS_AMP(38, DS_HAP_DECAY), 100); else ds_rumble(0, 17000, 80);
            break;
        case SFX_SANADA_DOWN:
            if (sHD) {
                ds_haptic(DS_BOTH, 40, DS_AMP(60, DS_HAP_DECAY), 500);
                ds_haptic(DS_BOTH, 90, DS_AMP(40, DS_HAP_NOISE), 400);
            } else ds_rumble(36000, 26000, 450);
            break;
        // ---- Aquas: chefe (Bacoon) ----
        case SFX_SHELL_BEAT: // batimento durante a luta toda (ate o chefe cair)
            sBossHeart = 5400;
            break;
        case SFX_SHELL_OPEN: case SFX_SHELL_CLOSE: // concha gigante: ranger pesado
            if (sHD) {
                ds_haptic(DS_BOTH, 35, DS_AMP(55, DS_HAP_FLAT), 700);
                ds_haptic(DS_BOTH, 90, DS_AMP(35, DS_HAP_NOISE), 700);
            } else ds_rumble(30000, 20000, 600);
            break;
        case SFX_EYEFILM_REVIVAL:
            if (sHD) ds_haptic(DS_BOTH, 60, DS_AMP(30, DS_HAP_FLAT), 500); else ds_rumble(12000, 10000, 400);
            break;
        case SFX_P_BALL_SHOT:
            if (sHD) ds_haptic(DS_BOTH, 60, DS_AMP(40, DS_HAP_DECAY), 200); else ds_rumble(20000, 14000, 180);
            break;
        case SFX_WATER_PRESSURE: // onda de pressao: empurrao forte e longo
            if (sHD) {
                ds_haptic(DS_BOTH, 30, DS_AMP(85, DS_HAP_FLAT), 900);
                ds_haptic(DS_BOTH, 70, DS_AMP(55, DS_HAP_NOISE), 900);
            } else ds_rumble(55000, 45000, 900);
            break;
        case SFX_SHELL_DOWN: // chefe derrotado
            sBossHeart = 0;
            if (sHD) {
                ds_haptic(DS_BOTH, 30, DS_AMP(100, DS_HAP_DECAY), 1500);
                ds_haptic(DS_BOTH, 80, DS_AMP(75, DS_HAP_NOISE), 1200);
            } else ds_rumble(65535, 50000, 1500);
            break;
        // ---- Zoness ----
        case SFX_OUT_SPLASH_L: case SFX_IN_SPLASH_L: { // monstro saltando/mergulhando: tchibum
            s32 amp = (dist > 0 && dist < 2500) ? 50 : 20;
            if (sHD) {
                ds_haptic(DS_BOTH, 45, DS_AMP(amp, DS_HAP_DECAY), 300);
                ds_haptic(DS_BOTH, 170, DS_AMP(amp * 3 / 4, DS_HAP_NOISE), 400);
            } else if (amp > 20) ds_rumble(24000, 18000, 300);
            break;
        }
        case SFX_ON_SPLASH_S: // respingo pequeno
            if (sHD) ds_haptic(DS_BOTH, 180, DS_AMP(20, DS_HAP_NOISE), 200);
            break;
        case SFX_BIRD_DAMAGE:
            if (sHD) ds_haptic(DS_BOTH, 85, DS_AMP(30, DS_HAP_DECAY), 90); else ds_rumble(0, 14000, 70);
            break;
        case SFX_BIRD_DOWN: case SFX_WT_EXPLOSION_S:
            if (sHD) {
                ds_haptic(DS_BOTH, 45, DS_AMP(45, DS_HAP_DECAY), 300);
                ds_haptic(DS_BOTH, 110, DS_AMP(35, DS_HAP_NOISE), 250);
            } else ds_rumble(26000, 18000, 260);
            break;
        case SFX_ZO_SINK_PARTS: // pecas do chefe afundando: ronco e borbulhar
            if (sHD) {
                ds_haptic(DS_BOTH, 35, DS_AMP(55, DS_HAP_FLAT), 900);
                ds_haptic(DS_BOTH, 160, DS_AMP(30, DS_HAP_NOISE), 900);
            } else ds_rumble(30000, 18000, 800);
            break;
        case SFX_ZO_BOSS_BEAM:
            if (sHD) {
                ds_haptic(DS_BOTH, 50, DS_AMP(65, DS_HAP_FLAT), 800);
                ds_haptic(DS_BOTH, 170, DS_AMP(40, DS_HAP_NOISE), 800);
            } else ds_rumble(42000, 42000, 700);
            break;
        case SFX_ZO_MISSILE_SHOT: case SFX_ZO_S_BALL_SHOT: case SFX_M_BALL_SHOT: // disparos pesados
            if (sHD) ds_haptic(DS_BOTH, 55, DS_AMP(40, DS_HAP_DECAY), 220); else ds_rumble(20000, 14000, 180);
            break;
        case SFX_PULL_CHAIN0: case SFX_PULL_CHAIN1: // corrente: chacoalhar metalico
            if (sHD) ds_haptic(DS_BOTH, 210, DS_AMP(28, DS_HAP_NOISE), 400); else ds_rumble(8000, 16000, 300);
            break;
        case SFX_WT_WHEEL_ROLL: case SFX_WALL_UP: // barreira: ronco mecanico
            if (sHD) {
                ds_haptic(DS_BOTH, 50, DS_AMP(40, DS_HAP_FLAT), 600);
                ds_haptic(DS_BOTH, 130, DS_AMP(22, DS_HAP_NOISE), 600);
            } else ds_rumble(18000, 12000, 500);
            break;
        case SFX_BROKEN_BOX: // conteiner: estrondo metalico
            if (sHD) {
                ds_haptic(DS_BOTH, 50, DS_AMP(55, DS_HAP_DECAY), 350);
                ds_haptic(DS_BOTH, 190, DS_AMP(40, DS_HAP_NOISE), 300);
            } else ds_rumble(32000, 26000, 300);
            break;
        // ---- Macbeth ----
        case SFX_MA_SWITCH_ON: case SFX_MA_SWITCH_UP: // acertou o alvo do desvio: clique satisfatorio
            if (sHD) {
                ds_haptic(DS_BOTH, 230, DS_AMP(40, DS_HAP_DECAY), 60);
                HdLater(4, DS_BOTH, 60, DS_AMP(40, DS_HAP_DECAY), 150);
            } else ds_rumble(16000, 22000, 150);
            break;
        case SFX_MA_SWITCH_GRN: // sinal verde: duas notas subindo
            if (sHD) HdRising(2, 30); else ds_rumble(0, 16000, 100);
            break;
        case SFX_MA_SWITCH_RED: // sinal vermelho: zumbido grave curto
            if (sHD) ds_haptic(DS_BOTH, 40, DS_AMP(30, DS_HAP_FLAT), 250); else ds_rumble(14000, 0, 200);
            break;
        case SFX_POINT_SWITCH: case SFX_HEAVY_SWITCH: // trilho/sinaleiro: clunk pesado de ferro
            if (sHD) {
                ds_haptic(DS_BOTH, 50, DS_AMP(60, DS_HAP_DECAY), 300);
                ds_haptic(DS_BOTH, 200, DS_AMP(35, DS_HAP_DECAY), 100);
            } else ds_rumble(34000, 24000, 280);
            break;
        case SFX_CONNECT_CUT: // vagao solto: estalo metalico
            if (sHD) {
                ds_haptic(DS_BOTH, 260, DS_AMP(45, DS_HAP_DECAY), 80);
                ds_haptic(DS_BOTH, 55, DS_AMP(50, DS_HAP_DECAY), 300);
            } else ds_rumble(28000, 26000, 260);
            break;
        case SFX_GATE_OPEN: case SFX_GATE_CLOSE: case SFX_SIDE_GATE_CLOSE: case SFX_POST_UP: // portoes e barras
            if (sHD) ds_haptic(DS_BOTH, 55, DS_AMP(45, DS_HAP_DECAY), 250); else ds_rumble(22000, 14000, 220);
            break;
        case SFX_SPEAR_STICK:
            if (sHD) ds_haptic(DS_BOTH, 70, DS_AMP(45, DS_HAP_DECAY), 200); else ds_rumble(22000, 16000, 180);
            break;
        case SFX_MA_ROCK_BOUND: { // pedregulho: forte se perto
            s32 amp = (dist > 0 && dist < 2000) ? 55 : 18;
            if (sHD) ds_haptic(DS_BOTH, 35, DS_AMP(amp, DS_HAP_DECAY), 300); else if (amp > 20) ds_rumble(26000, 12000, 240);
            break;
        }
        case SFX_EN_DAMAGE_M:
            if (sHD) ds_haptic(DS_BOTH, 85, DS_AMP(35, DS_HAP_DECAY), 100); else ds_rumble(0, 16000, 80);
            break;
        case SFX_MA_CHARGE0: case SFX_MA_PLATECHARGE: // Mechbeth carregando: zumbido em degraus
            if (sHD) {
                ds_haptic(DS_BOTH, 60, DS_AMP(20, DS_HAP_FLAT), 350);
                HdLater(10, DS_BOTH, 80, DS_AMP(35, DS_HAP_FLAT), 350);
                HdLater(20, DS_BOTH, 100, DS_AMP(50, DS_HAP_FLAT), 350);
            } else ds_rumble(16000, 20000, 900);
            break;
        case SFX_MA_SHOT0: case SFX_RNG_BEAM_SHOT: // disparos do chefe
            if (sHD) {
                ds_haptic(DS_BOTH, 50, DS_AMP(55, DS_HAP_DECAY), 300);
                ds_haptic(DS_BOTH, 160, DS_AMP(35, DS_HAP_NOISE), 250);
            } else ds_rumble(32000, 28000, 260);
            break;
        case SFX_MA_RAGE: // furia: tremor
            if (sHD) {
                ds_haptic(DS_BOTH, 40, DS_AMP(55, DS_HAP_FLAT), 800);
                ds_haptic(DS_BOTH, 100, DS_AMP(40, DS_HAP_NOISE), 800);
            } else ds_rumble(30000, 26000, 700);
            break;
        case SFX_EN_CATCH: case SFX_MA_HATCH:
            if (sHD) ds_haptic(DS_BOTH, 55, DS_AMP(45, DS_HAP_DECAY), 250); else ds_rumble(22000, 14000, 220);
            break;
        case SFX_TRAIN_BREAK: // final secreto: o trem inteiro batendo no fim da linha
            if (sHD) {
                ds_haptic(DS_BOTH, 28, DS_AMP(100, DS_HAP_DECAY), 1800);
                ds_haptic(DS_BOTH, 120, DS_AMP(90, DS_HAP_NOISE), 1200);
                HdLater(12, DS_BOTH, 40, DS_AMP(85, DS_HAP_DECAY), 1200);
                HdLater(30, DS_BOTH, 35, DS_AMP(70, DS_HAP_DECAY), 1000);
            } else ds_rumble(65535, 65535, 2000);
            break;
        // ---- Bolse ----
        case SFX_BARRIER_RELEASE: // escudo caiu: descarga que se espalha e some
            if (sHD) {
                ds_haptic(DS_BOTH, 220, DS_AMP(50, DS_HAP_NOISE), 400);
                ds_haptic(DS_BOTH, 50, DS_AMP(60, DS_HAP_DECAY), 900);
            } else ds_rumble(36000, 30000, 800);
            break;
        case SFX_BO_CORE_APPEAR: // nucleo subindo: ronco mecanico pesado
            if (sHD) {
                ds_haptic(DS_BOTH, 35, DS_AMP(60, DS_HAP_FLAT), 1000);
                ds_haptic(DS_BOTH, 120, DS_AMP(30, DS_HAP_NOISE), 1000);
            } else ds_rumble(32000, 20000, 900);
            break;
        case SFX_LONG_BEAM: // raio do nucleo
            if (sHD) {
                ds_haptic(DS_BOTH, 55, DS_AMP(55, DS_HAP_FLAT), 700);
                ds_haptic(DS_BOTH, 180, DS_AMP(35, DS_HAP_NOISE), 700);
            } else ds_rumble(34000, 34000, 600);
            break;
        case SFX_BOSS_EXPLOSION: // a base explodindo: estrondo maximo em ondas
            if (sHD) {
                ds_haptic(DS_BOTH, 28, DS_AMP(100, DS_HAP_DECAY), 1800);
                ds_haptic(DS_BOTH, 75, DS_AMP(90, DS_HAP_NOISE), 1500);
                HdLater(20, DS_BOTH, 35, DS_AMP(80, DS_HAP_DECAY), 1200);
                HdLater(40, DS_BOTH, 30, DS_AMP(65, DS_HAP_DECAY), 1000);
            } else ds_rumble(65535, 60000, 2000);
            break;
        // ---- Sector Z ----
        case SFX_PUNCH_ENGINE: // missil lancado: alerta em dois pulsos
            if (sHD) {
                ds_haptic(DS_BOTH, 120, DS_AMP(40, DS_HAP_FLAT), 90);
                HdLater(5, DS_BOTH, 120, DS_AMP(40, DS_HAP_FLAT), 90);
            } else ds_rumble(16000, 20000, 250);
            break;
        case SFX_DEMO_SIREN: // sirene: tres pulsos de alarme
            if (sHD) {
                ds_haptic(DS_BOTH, 90, DS_AMP(40, DS_HAP_FLAT), 200);
                HdLater(12, DS_BOTH, 90, DS_AMP(40, DS_HAP_FLAT), 200);
                HdLater(24, DS_BOTH, 90, DS_AMP(40, DS_HAP_FLAT), 200);
            } else ds_rumble(18000, 18000, 700);
            break;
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
    if (p == NULL) return gCurrentLevel & 0xFF; // menus: ainda nao ha jogador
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
    s32 inPlay = (gGameState == GSTATE_PLAY) && (gPlayState > PLAY_INIT) && (gPlayer != NULL);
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
    if (!inPlay) { sChargeLeft = 0; sBossHeart = 0; sEscape = 0; sBrain = 0; }
    if (inPlay && (player->state == PLAYERSTATE_LEVEL_COMPLETE)) sEscape = 0;
    UpdateBossHeart();
    UpdateChargeLoop();
    UpdateHeatLoop(playing, player);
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
    if (sEventLog) LogEvent(EVT_SFX, (s32) sfxId, ShieldPct(gPlayer) | (dist << 8));
    if ((gGameState == GSTATE_PLAY) && (gPlayState > PLAY_INIT) && (gPlayer != NULL)) SfxVibration(sfxId, dist);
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

// O jogo para sons em loop (ex.: batimento do coracao do chefe de Titania) com esta funcao.
RECOMP_HOOK("Audio_KillSfxBySourceAndId") void dualsense_on_kill_sfx(f32* sfxSource, u32 sfxId) {
    if (sfxId == SFX_HEARTBEAT) sBossHeart = 0;
    if (sfxId == SFX_AND_BRAIN) sBrain = 0;
}

RECOMP_HOOK("Audio_KillSfxById") void dualsense_on_kill_sfx_id(u32 sfxId) {
    if (sfxId == SFX_ROUTE_EXPLOSION1) sEscape = 0; // saiu do tunel (alcancou o James) ou morreu
}
