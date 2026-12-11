// n64recomp_dualsense - DLL GENERICA de DualSense para mods de qualquer recomp N64.
//
// Nao sabe nada do jogo: o mod.c de cada jogo decide os efeitos e chama estas funcoes.
// Usa o SDL2.dll que o proprio recomp ja carregou (sem disputar o controle via HID).
//
// API (todas com argumentos inteiros; max. 4 por chamada):
//   ds_set_intensity(pct)                       0-100, escala gatilhos e vibracao
//   ds_set_trigger(which, mode, params)         which: 0 = R2, 1 = L2
//                                               mode: DS_TRIG_OFF/RESIST/WALL/VIBRATE
//                                               params: p1 | p2 << 8 | p3 << 16
//                                                 RESIST:  p1 = inicio, p2 = forca
//                                                 WALL:    p1 = inicio, p2 = fim, p3 = forca
//                                                 VIBRATE: p1 = frequencia, p2 = forca, p3 = inicio
//   ds_set_lightbar(r, g, b, enabled)
//   ds_rumble(left, right, ms)                  0-65535 por motor (esq = forte/grave, dir = fino)
//   ds_commit()                                 envia gatilhos/lightbar se mudaram (1x por frame)
//   ds_is_connected() -> int                    1 se ha um DualSense
//
// Vibracao HD (atuadores voice-coil via audio USB de 4 canais; so funciona por cabo):
//   ds_haptics_enable(on)                       liga/desliga o modo HD (abre o audio do controle)
//   ds_haptics_available() -> int               1 se o stream HD esta tocando
//   ds_haptic(sides, freq_hz, amp | shape << 8, ms)
//                                               sides: 1 = esq, 2 = dir, 3 = ambos; amp 0-100
//                                               shape: DS_HAP_DECAY / FLAT / NOISE
//   ds_haptic_loop(slot, sides, freq_hz, amp)   tom continuo (slot 0-3); amp 0 = para (com fade)

#include <math.h>
#include <stdint.h>
#include <string.h>
#include <windows.h>

#define DLLEXPORT __declspec(dllexport)

// ---------- Interface do Recomp (do mod_recomp.h do template) ----------
typedef uint64_t gpr;
typedef union { double d; struct { float fl, fh; }; struct { uint32_t u32l, u32h; }; uint64_t u64; } fpr;
typedef struct {
    gpr r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12, r13, r14, r15,
        r16, r17, r18, r19, r20, r21, r22, r23, r24, r25, r26, r27, r28, r29, r30, r31;
    fpr f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15,
        f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29, f30, f31;
    uint64_t hi, lo;
    uint32_t* f_odd;
    uint32_t status_reg;
    uint8_t mips3_float_mode;
} recomp_context;

DLLEXPORT uint32_t recomp_api_version = 1;

#define ARG(n) ((int32_t)ctx->r##n)
#define RET(v) (ctx->r2 = (gpr)(int64_t)(int32_t)(v))

// ---------- SDL2 carregado dinamicamente ----------
typedef void SDL_GameController;
typedef int32_t SDL_JoystickID;
enum { SDL_CONTROLLER_TYPE_PS5 = 7 };

static struct {
    int loaded;
    int (*NumJoysticks)(void);
    int (*IsGameController)(int);
    int (*GameControllerTypeForIndex)(int);
    SDL_JoystickID (*JoystickGetDeviceInstanceID)(int);
    SDL_GameController* (*GameControllerFromInstanceID)(SDL_JoystickID);
    SDL_GameController* (*GameControllerOpen)(int);
    int (*GameControllerGetAttached)(SDL_GameController*);
    int (*GameControllerSendEffect)(SDL_GameController*, const void*, int);
    int (*GameControllerRumble)(SDL_GameController*, uint16_t, uint16_t, uint32_t);
    void (*AddEventWatch)(int (*)(void*, void*), void*);
    uint32_t (*WasInitCtl)(uint32_t);
} sdl;

static int LoadSDL(void) {
    if (sdl.loaded) return sdl.loaded > 0;
    HMODULE h = GetModuleHandleA("SDL2.dll");
    sdl.loaded = -1;
    if (h == NULL) return 0;
#define LOAD(name) if (!(*(FARPROC*)&sdl.name = GetProcAddress(h, "SDL_" #name))) return 0
    LOAD(NumJoysticks);
    LOAD(IsGameController);
    LOAD(GameControllerTypeForIndex);
    LOAD(JoystickGetDeviceInstanceID);
    LOAD(GameControllerFromInstanceID);
    LOAD(GameControllerOpen);
    LOAD(GameControllerGetAttached);
    LOAD(GameControllerSendEffect);
    LOAD(GameControllerRumble);
    LOAD(AddEventWatch);
    if (!(*(FARPROC*)&sdl.WasInitCtl = GetProcAddress(h, "SDL_WasInit"))) return 0;
#undef LOAD
    sdl.loaded = 1;
    return 1;
}

static SDL_GameController* sPad = NULL;
static int sSearchDelay = 0;
static volatile int sShuttingDown = 0;
static void RegisterShutdownWatch(void);

static SDL_GameController* GetPad(void) {
    if (sShuttingDown || !LoadSDL()) return NULL;
    RegisterShutdownWatch();
    if (sPad && sdl.GameControllerGetAttached(sPad)) return sPad;
    if (sPad) sSearchDelay = 0; // acabou de desconectar: procura ja
    sPad = NULL;
    if (sSearchDelay > 0) { sSearchDelay--; return NULL; }
    sSearchDelay = 60;
    for (int i = 0; i < sdl.NumJoysticks(); i++) {
        if (sdl.IsGameController(i) && sdl.GameControllerTypeForIndex(i) == SDL_CONTROLLER_TYPE_PS5) {
            sPad = sdl.GameControllerFromInstanceID(sdl.JoystickGetDeviceInstanceID(i));
            if (!sPad) sPad = sdl.GameControllerOpen(i);
            return sPad;
        }
    }
    return NULL;
}

// ---------- Bloco de efeitos do DualSense (47 bytes, layout do SDL2 hidapi_ps5) ----------
typedef struct {
    uint8_t enableBits1;      // 0x04 = gatilho direito, 0x08 = gatilho esquerdo
    uint8_t enableBits2;      // 0x04 = cor da lightbar
    uint8_t rumbleRight, rumbleLeft;
    uint8_t headphoneVol, speakerVol, micVol, audioEnable, micLight, audioMute;
    uint8_t rightTrigger[11];
    uint8_t leftTrigger[11];
    uint8_t unknown1[6];
    uint8_t enableBits3;
    uint8_t unknown2[2];
    uint8_t ledAnim, ledBrightness, padLights;
    uint8_t red, green, blue;
} DS5Effects;

enum { DS_TRIG_OFF = 0, DS_TRIG_RESIST = 1, DS_TRIG_WALL = 2, DS_TRIG_VIBRATE = 3 };

static int sIntensity = 100;
static DS5Effects sFx;          // estado montado pelo mod neste frame
static DS5Effects sLastSent;
static int sHaveLast = 0;
static SDL_GameController* sLastPad = NULL;

static int Scale(int v) { return v * sIntensity / 100; }
static uint8_t U8(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
static uint16_t U16(int v) { return (uint16_t)(v < 0 ? 0 : v > 65535 ? 65535 : v); }

static void InitFx(void) {
    static int done = 0;
    if (done) return;
    done = 1;
    memset(&sFx, 0, sizeof(sFx));
    sFx.enableBits1 = 0x04 | 0x08;
    sFx.rightTrigger[0] = 0x05;
    sFx.leftTrigger[0] = 0x05;
}

DLLEXPORT void ds_set_intensity(uint8_t* rdram, recomp_context* ctx) {
    int pct = ARG(4);
    (void)rdram;
    sIntensity = pct < 0 ? 0 : pct > 100 ? 100 : pct;
}

DLLEXPORT void ds_set_trigger(uint8_t* rdram, recomp_context* ctx) {
    int which = ARG(4), mode = ARG(5), params = ARG(6);
    int p1 = params & 0xFF, p2 = (params >> 8) & 0xFF, p3 = (params >> 16) & 0xFF;
    uint8_t* t;
    (void)rdram;
    InitFx();
    t = (which == 1) ? sFx.leftTrigger : sFx.rightTrigger;
    memset(t, 0, 11);
    if (sIntensity == 0) mode = DS_TRIG_OFF;
    switch (mode) {
        case DS_TRIG_RESIST:  t[0] = 0x01; t[1] = U8(p1); t[2] = U8(Scale(p2)); break;
        case DS_TRIG_WALL:    t[0] = 0x02; t[1] = U8(p1); t[2] = U8(p2); t[3] = U8(Scale(p3)); break;
        case DS_TRIG_VIBRATE: t[0] = 0x06; t[1] = U8(p1); t[2] = U8(Scale(p2)); t[3] = U8(p3); break;
        default:              t[0] = 0x05; break;
    }
}

DLLEXPORT void ds_set_lightbar(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    InitFx();
    if (ARG(7)) {
        sFx.enableBits2 |= 0x04;
        sFx.red = U8(ARG(4));
        sFx.green = U8(ARG(5));
        sFx.blue = U8(ARG(6));
    } else {
        sFx.enableBits2 &= (uint8_t)~0x04;
    }
}

// Vibracao "simples" do mod. NAO usa SDL_GameControllerRumble: o recomp chama essa funcao com 0
// sempre que o jogo nao esta vibrando, o que apagava a vibracao do mod na hora. Em vez disso os
// motores vao no mesmo bloco de efeitos dos gatilhos/lightbar (SDL_GameControllerSendEffect),
// e o estado de rumble do SDL (que o recomp controla) continua em 0, sem brigar.
static int sRumLeft = 0, sRumRight = 0;
static DWORD sRumEnd = 0;

DLLEXPORT void ds_rumble(uint8_t* rdram, recomp_context* ctx) {
    int left = U16(Scale(ARG(4))), right = U16(Scale(ARG(5))), ms = ARG(6);
    DWORD now = GetTickCount();
    int active = sRumEnd != 0 && (int)(sRumEnd - now) > 0;
    (void)rdram;
    if (ms <= 0 || (left == 0 && right == 0)) return;
    // Sobreposicao de eventos: fica com o mais forte de cada motor e o fim mais tardio.
    if (active) {
        if (left > sRumLeft) sRumLeft = left;
        if (right > sRumRight) sRumRight = right;
        if ((int)(now + ms - sRumEnd) > 0) sRumEnd = now + ms;
    } else {
        sRumLeft = left;
        sRumRight = right;
        sRumEnd = now + ms;
    }
    if (sRumEnd == 0) sRumEnd = 1;
}

static void ApplyRumbleToFx(void) {
    DWORD now = GetTickCount();
    if (sRumEnd != 0 && (int)(sRumEnd - now) > 0) {
        sFx.enableBits1 |= 0x01 | 0x02;  // emulacao de rumble + desliga haptics por audio
        sFx.enableBits3 |= 0x04;         // rumble melhorado (firmware 2.24+)
        sFx.rumbleLeft = (uint8_t)(sRumLeft >> 8);
        sFx.rumbleRight = (uint8_t)(sRumRight >> 8);
    } else {
        // Sem os bits de rumble o controle para os motores (e volta a aceitar haptics por audio).
        sRumEnd = 0;
        sFx.enableBits1 &= (uint8_t)~(0x01 | 0x02);
        sFx.enableBits3 &= (uint8_t)~0x04;
        sFx.rumbleLeft = sFx.rumbleRight = 0;
    }
}

static void Haptics_Tick(SDL_GameController* pad);
static void ApplySpeakerToFx(void);

DLLEXPORT void ds_commit(uint8_t* rdram, recomp_context* ctx) {
    SDL_GameController* pad = GetPad();
    (void)rdram;
    (void)ctx;
    InitFx();
    Haptics_Tick(pad);
    if (!pad) return;
    ApplyRumbleToFx();
    ApplySpeakerToFx();
    if (pad != sLastPad) { sHaveLast = 0; sLastPad = pad; } // reconectou: reenvia tudo
    if (!sHaveLast || memcmp(&sFx, &sLastSent, sizeof(sFx)) != 0) {
        if (sdl.GameControllerSendEffect(pad, &sFx, sizeof(sFx)) == 0) {
            sLastSent = sFx;
            sHaveLast = 1;
        }
    }
}

DLLEXPORT void ds_is_connected(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    RET(GetPad() != NULL);
}


// =====================================================================================
//  Vibracao HD: sintetizador proprio -> canais 3/4 (indices 2/3) do audio USB do DualSense
// =====================================================================================

typedef struct {
    int freq;
    uint16_t format;
    uint8_t channels;
    uint8_t silence;
    uint16_t samples;
    uint16_t padding;
    uint32_t size;
    void (*callback)(void* userdata, uint8_t* stream, int len);
    void* userdata;
} SDL_AudioSpec;

#define SDL_INIT_AUDIO 0x00000010u
#define AUDIO_F32SYS 0x8120
#define SDL_AUDIO_ALLOW_FREQUENCY_CHANGE 0x01
#define SDL_AUDIO_ALLOW_FORMAT_CHANGE    0x02
#define SDL_AUDIO_ALLOW_CHANNELS_CHANGE  0x04
#define SDL_AUDIO_PLAYING 1

static struct {
    int loaded;
    uint32_t (*WasInit)(uint32_t);
    int (*InitSubSystem)(uint32_t);
    int (*GetNumAudioDevices)(int);
    const char* (*GetAudioDeviceName)(int, int);
    uint32_t (*OpenAudioDevice)(const char*, int, const SDL_AudioSpec*, SDL_AudioSpec*, int);
    void (*PauseAudioDevice)(uint32_t, int);
    void (*CloseAudioDevice)(uint32_t);
    int (*GetAudioDeviceStatus)(uint32_t);
} sda;

static int LoadSDLAudio(void) {
    if (sda.loaded) return sda.loaded > 0;
    HMODULE h = GetModuleHandleA("SDL2.dll");
    sda.loaded = -1;
    if (h == NULL) return 0;
#define LOADA(name) if (!(*(FARPROC*)&sda.name = GetProcAddress(h, "SDL_" #name))) return 0
    LOADA(WasInit);
    LOADA(InitSubSystem);
    LOADA(GetNumAudioDevices);
    LOADA(GetAudioDeviceName);
    LOADA(OpenAudioDevice);
    LOADA(PauseAudioDevice);
    LOADA(CloseAudioDevice);
    LOADA(GetAudioDeviceStatus);
#undef LOADA
    sda.loaded = 1;
    return 1;
}

enum { DS_HAP_DECAY = 0, DS_HAP_FLAT = 1, DS_HAP_NOISE = 2 };

#define MAX_VOICES 16
#define MAX_LOOPS 4

typedef struct {
    int active;
    int sides;
    int shape;
    float phase, phaseInc;
    float amp, env, decay;
    int remaining, total;
    float lp; // filtro do ruido
    float lpCoef;
} Voice;

typedef struct {
    int sides;
    float phase, phaseInc;
    float target, current;
} Loop;

static CRITICAL_SECTION sHapLock;
static int sHapLockInit = 0;
static Voice sVoices[MAX_VOICES];
static Loop sLoops[MAX_LOOPS];
static uint32_t sAudioDev = 0;
static float sSampleRate = 48000.0f;
static int sHapWanted = 0;
static int sHapRetry = 0;
static int sRumbleSilenced = 0;
static uint32_t sNoiseSeed = 0x12345678u;

static void HapLock(void) {
    if (!sHapLockInit) { InitializeCriticalSection(&sHapLock); sHapLockInit = 1; }
    EnterCriticalSection(&sHapLock);
}
static void HapUnlock(void) { LeaveCriticalSection(&sHapLock); }

static float Noise(void) {
    sNoiseSeed = sNoiseSeed * 1664525u + 1013904223u;
    return ((float)(sNoiseSeed >> 8) / 8388608.0f) - 1.0f;
}

// ---------- Diagnostico: log em n64recomp_dualsense.log ao lado da DLL ----------
#include <stdarg.h>
#include <stdio.h>

static volatile long sDiagCallbacks = 0;
static volatile float sDiagPeakL = 0.0f, sDiagPeakR = 0.0f;
static volatile long sDiagHaptics = 0;
static int sDiagLines = 0;

static void DsLog(const char* fmt, ...) {
    static char path[MAX_PATH] = { 0 };
    FILE* f;
    va_list ap;
    if (sDiagLines > 400) return; // limite para nao crescer
    if (!path[0]) {
        HMODULE self = NULL;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)&DsLog, &self);
        GetModuleFileNameA(self, path, MAX_PATH);
        char* dot = strrchr(path, '.');
        if (dot) strcpy(dot, ".log");
        f = fopen(path, "w"); // novo log a cada sessao
        if (f) fclose(f);
    }
    f = fopen(path, "a");
    if (!f) return;
    fprintf(f, "[%8lu] ", GetTickCount());
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
    sDiagLines++;
}

// ---------- Gravador de eventos (para descobrir onde caberiam novas vibracoes) ----------
// O mod chama ds_event(tipo, id, a, b) e aqui vira uma linha CSV em
// n64recomp_dualsense_events.csv (ao lado da DLL). Os numeros sao interpretados pelo mod/script de analise;
// a DLL nao conhece o jogo. Um arquivo novo por sessao; limite de linhas para nao encher o disco.
#define EVT_MAX_LINES 300000
static FILE* sEvtFile = NULL;
static long sEvtLines = 0;
static int sEvtFailed = 0;

static void EventLogClose(void) {
    if (sEvtFile) { fflush(sEvtFile); fclose(sEvtFile); sEvtFile = NULL; }
}

DLLEXPORT void ds_event(uint8_t* rdram, recomp_context* ctx) {
    int kind = ARG(4), id = ARG(5), a = ARG(6), b = ARG(7);
    (void)rdram;
    if (sEvtFailed || sEvtLines >= EVT_MAX_LINES) return;
    if (!sEvtFile) {
        char path[MAX_PATH];
        HMODULE self = NULL;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)&ds_event, &self);
        GetModuleFileNameA(self, path, MAX_PATH);
        char* dot = strrchr(path, '.');
        if (dot) strcpy(dot, "_events.csv");
        sEvtFile = fopen(path, "w");
        if (!sEvtFile) { sEvtFailed = 1; DsLog("ERRO: nao consegui criar %s", path); return; }
        fprintf(sEvtFile, "ms,kind,id,a,b\n");
        DsLog("gravador de eventos: %s", path);
    }
    fprintf(sEvtFile, "%lu,%d,0x%08X,%d,%d\n", GetTickCount(), kind, (unsigned)id, a, b);
    sEvtLines++;
    // Grava no disco com frequencia: se o jogo fechar de repente, perde no maximo alguns eventos.
    if ((kind == 5) || ((sEvtLines & 63) == 0)) fflush(sEvtFile);
    if (sEvtLines >= EVT_MAX_LINES) { fprintf(sEvtFile, "# limite de linhas atingido\n"); EventLogClose(); }
}

// ---------- Alto-falante / fone do controle (canais 1/2 do audio USB) ----------
// O mod empurra audio estereo s16 (taxa do jogo, ~32 kHz) lido da RDRAM; aqui vira mono,
// e convertido para a taxa do dispositivo (48 kHz) e fica numa fila circular lida pelo callback.
#define SPK_RING 16384                 // ~340 ms a 48 kHz
static float sSpkRing[SPK_RING];
static int sSpkWrite = 0, sSpkRead = 0; // protegidos por sHapLock
static int sSpkPriming = 1;
static float sSpkPos = 0.0f;            // posicao fracionaria da conversao de taxa
static float sSpkPrev = 0.0f;           // ultima amostra de entrada do lote anterior
static int sSpkWanted = 0, sSpkVolume = 60, sSpkOutput = 0;
static float sSpkGain = 0.6f;
static volatile long sDiagSpkPushes = 0;
static volatile float sDiagSpkPeak = 0.0f;

static int SpkFill(void) { return (sSpkWrite - sSpkRead + SPK_RING) % SPK_RING; }

// Chamado dentro do callback (com sHapLock).
static float SpeakerNext(void) {
    float s;
    if (sSpkPriming) {
        if (SpkFill() < 2400) return 0.0f;  // junta ~50 ms antes de comecar a tocar
        sSpkPriming = 0;
    }
    if (sSpkRead == sSpkWrite) { sSpkPriming = 1; return 0.0f; } // faltou audio: espera encher de novo
    s = sSpkRing[sSpkRead];
    sSpkRead = (sSpkRead + 1) % SPK_RING;
    return s;
}

static void HapCallback(void* user, uint8_t* stream, int len) {
    float* out = (float*)stream;
    int frames = len / (int)(sizeof(float) * 4);
    const float twoPi = 6.28318530718f;
    (void)user;

    sDiagCallbacks++;
    if (sShuttingDown) { memset(stream, 0, (size_t)len); return; } // jogo fechando: silencio, sem travas
    EnterCriticalSection(&sHapLock);
    for (int i = 0; i < frames; i++) {
        float l = 0.0f, r = 0.0f;

        for (int v = 0; v < MAX_VOICES; v++) {
            Voice* vo = &sVoices[v];
            float s, e;
            if (!vo->active) continue;
            if (vo->shape == DS_HAP_NOISE) {
                vo->lp += vo->lpCoef * (Noise() - vo->lp);
                s = vo->lp * 2.5f;
            } else {
                s = sinf(vo->phase);
                vo->phase += vo->phaseInc;
                if (vo->phase > twoPi) vo->phase -= twoPi;
            }
            if (vo->shape == DS_HAP_FLAT) {
                // fade de 5 ms nas pontas para nao "estalar"
                int fade = (int)(sSampleRate * 0.005f);
                int done = vo->total - vo->remaining;
                e = 1.0f;
                if (done < fade) e = (float)done / fade;
                if (vo->remaining < fade) e = (float)vo->remaining / fade;
            } else {
                e = vo->env;
                vo->env *= vo->decay;
            }
            s *= vo->amp * e;
            if (vo->sides & 1) l += s;
            if (vo->sides & 2) r += s;
            if (--vo->remaining <= 0) vo->active = 0;
        }

        for (int k = 0; k < MAX_LOOPS; k++) {
            Loop* lo = &sLoops[k];
            float s;
            lo->current += (lo->target - lo->current) * 0.0015f; // suaviza ~15 ms
            if (lo->current < 0.0005f && lo->target == 0.0f) { lo->current = 0.0f; continue; }
            s = sinf(lo->phase) * lo->current;
            lo->phase += lo->phaseInc;
            if (lo->phase > twoPi) lo->phase -= twoPi;
            if (lo->sides & 1) l += s;
            if (lo->sides & 2) r += s;
        }

        if (l > 1.0f) l = 1.0f; else if (l < -1.0f) l = -1.0f;
        if (r > 1.0f) r = 1.0f; else if (r < -1.0f) r = -1.0f;
        if (fabsf(l) > sDiagPeakL) sDiagPeakL = fabsf(l);
        if (fabsf(r) > sDiagPeakR) sDiagPeakR = fabsf(r);
        {
            float sp = SpeakerNext();
            out[i * 4 + 0] = sp;  // fone L
            out[i * 4 + 1] = sp;  // fone R / alto-falante
        }
        out[i * 4 + 2] = l;      // atuador esquerdo
        out[i * 4 + 3] = r;      // atuador direito
    }
    LeaveCriticalSection(&sHapLock);
}

static void Haptics_Close(void) {
    if (sAudioDev) {
        sda.CloseAudioDevice(sAudioDev);
        sAudioDev = 0;
    }
    sRumbleSilenced = 0;
}

static int Haptics_Open(void) {
    if (!LoadSDLAudio()) { DsLog("ERRO: funcoes de audio do SDL2 nao encontradas"); return 0; }
    if (!(sda.WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO)) {
        DsLog("audio do SDL nao estava iniciado; iniciando");
        if (sda.InitSubSystem(SDL_INIT_AUDIO) != 0) { DsLog("ERRO: SDL_InitSubSystem(AUDIO) falhou"); return 0; }
    }
    int n = sda.GetNumAudioDevices(0);
    DsLog("dispositivos de saida vistos pelo SDL: %d", n);
    for (int i = 0; i < n; i++) {
        const char* name = sda.GetAudioDeviceName(i, 0);
        SDL_AudioSpec want, have;
        uint32_t dev;
        DsLog("  [%d] %s", i, name ? name : "(null)");
        if (!name || !(strstr(name, "DualSense") || strstr(name, "Wireless Controller"))) continue;

        memset(&want, 0, sizeof(want));
        want.freq = 48000;
        want.format = AUDIO_F32SYS;
        want.channels = 4;
        want.samples = 256;     // ~5 ms de latencia
        want.callback = HapCallback;
        HapLock(); HapUnlock(); // garante o lock criado antes do callback

        // Permite trocar o numero de canais para DESCOBRIR o formato real:
        // se o Windows deixou o controle em estereo, os canais de vibracao nao existem
        // e o "ruido" de vibracao iria para o alto-falante -> nesse caso desiste.
        memset(&have, 0, sizeof(have));
        dev = sda.OpenAudioDevice(name, 0, &want, &have, SDL_AUDIO_ALLOW_CHANNELS_CHANGE);
        DsLog("  abrir '%s' -> dev=%u canais=%d freq=%d formato=0x%04x amostras=%d", name, dev, have.channels,
              have.freq, have.format, have.samples);
        if (dev == 0) continue;
        if (have.channels != 4) {
            DsLog("  descartado: precisa de 4 canais (o Windows esta com o controle em %d)", have.channels);
            sda.CloseAudioDevice(dev);
            continue;
        }
        sSampleRate = (float)have.freq;
        sAudioDev = dev;
        sda.PauseAudioDevice(dev, 0);
        DsLog("HD ATIVO no dispositivo '%s'", name);
        return 1;
    }
    DsLog("HD indisponivel: nenhum dispositivo do DualSense com 4 canais");
    return 0;
}

// Chamado em ds_commit (1x por frame, thread do jogo).
static void Haptics_Tick(SDL_GameController* pad) {
    if (sShuttingDown) return; // nao abre nem fecha audio enquanto o jogo fecha
    // O stream de audio do controle serve a vibracao HD e ao alto-falante (radio).
    if (!sHapWanted && !sSpkWanted) {
        if (sAudioDev) Haptics_Close();
        return;
    }
    if (sAudioDev && sda.GetAudioDeviceStatus(sAudioDev) != SDL_AUDIO_PLAYING) {
        DsLog("stream HD parou (status %d); fechando", sda.GetAudioDeviceStatus(sAudioDev));
        Haptics_Close(); // controle desconectado
    }
    if (sAudioDev) {
        static int diagTimer = 0;
        if (++diagTimer >= 120) { // ~2 s
            DsLog("callbacks=%ld eventos=%ld pico_esq=%.3f pico_dir=%.3f intensidade=%d | radio: lotes=%ld "
                  "pico=%.3f fila=%d vol=%d saida=%s",
                  sDiagCallbacks, sDiagHaptics, sDiagPeakL, sDiagPeakR, sIntensity, sDiagSpkPushes, sDiagSpkPeak,
                  SpkFill(), sSpkWanted ? sSpkVolume : 0, sSpkOutput ? "fone" : "alto-falante");
            diagTimer = 0;
            sDiagPeakL = sDiagPeakR = 0.0f;
            sDiagSpkPeak = 0.0f;
        }
    }
    if (!sAudioDev) {
        if (sHapRetry > 0) { sHapRetry--; return; }
        sHapRetry = 120; // o endpoint de audio pode levar 1-2 s para aparecer apos conectar
        if (!pad || !Haptics_Open()) return;
    }
    if (pad && sHapWanted && !sRumbleSilenced) {
        // A vibracao "simples" (HID) brigaria pelos mesmos motores.
        sdl.GameControllerRumble(pad, 0, 0, 0);
        sRumbleSilenced = 1;
    }
}

DLLEXPORT void ds_haptics_enable(uint8_t* rdram, recomp_context* ctx) {
    int want = ARG(4) != 0;
    (void)rdram;
    if (want != sHapWanted) DsLog("modo de vibracao: %s", want ? "HD" : "Simples");
    sHapWanted = want;
}

DLLEXPORT void ds_haptics_available(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    RET(sHapWanted && sAudioDev != 0);
}

DLLEXPORT void ds_haptic(uint8_t* rdram, recomp_context* ctx) {
    int sides = ARG(4), freq = ARG(5), ampShape = ARG(6), ms = ARG(7);
    int amp = ampShape & 0xFF, shape = (ampShape >> 8) & 0xFF;
    Voice* slot = NULL;
    (void)rdram;
    if (!sAudioDev || ms <= 0 || amp <= 0 || sIntensity == 0) return;
    if (freq < 10) freq = 10;
    if (freq > 1000) freq = 1000;
    if (amp > 100) amp = 100;

    HapLock();
    for (int v = 0; v < MAX_VOICES; v++) {
        if (!sVoices[v].active) { slot = &sVoices[v]; break; }
    }
    if (!slot) { // tudo ocupado: substitui a voz com menos tempo restante
        slot = &sVoices[0];
        for (int v = 1; v < MAX_VOICES; v++) {
            if (sVoices[v].remaining < slot->remaining) slot = &sVoices[v];
        }
    }
    memset(slot, 0, sizeof(*slot));
    slot->sides = sides & 3;
    slot->shape = shape;
    slot->phaseInc = 6.28318530718f * (float)freq / sSampleRate;
    slot->amp = (float)Scale(amp) / 100.0f;
    slot->env = 1.0f;
    slot->total = slot->remaining = (int)(sSampleRate * (float)ms / 1000.0f);
    // decai ate ~1% no fim da duracao
    slot->decay = expf(logf(0.01f) / (float)(slot->total > 0 ? slot->total : 1));
    // ruido passa-baixa: corte aproximado em "freq"
    slot->lpCoef = 1.0f - expf(-6.28318530718f * (float)freq / sSampleRate);
    slot->active = 1;
    HapUnlock();
    sDiagHaptics++;
}

DLLEXPORT void ds_haptic_loop(uint8_t* rdram, recomp_context* ctx) {
    int slotIdx = ARG(4), sides = ARG(5), freq = ARG(6), amp = ARG(7);
    (void)rdram;
    if (slotIdx < 0 || slotIdx >= MAX_LOOPS) return;
    if (freq < 10) freq = 10;
    if (amp < 0) amp = 0;
    if (amp > 100) amp = 100;
    HapLock();
    sLoops[slotIdx].sides = sides & 3;
    sLoops[slotIdx].phaseInc = 6.28318530718f * (float)freq / sSampleRate;
    sLoops[slotIdx].target = (float)Scale(amp) / 100.0f;
    HapUnlock();
}


// ---------- API do alto-falante ----------

// ds_speaker_config(enabled, volume 0-100, output 0 = alto-falante / 1 = fone do controle)
DLLEXPORT void ds_speaker_config(uint8_t* rdram, recomp_context* ctx) {
    int want = ARG(4) != 0, vol = ARG(5), output = ARG(6) != 0;
    (void)rdram;
    if (vol < 0) vol = 0;
    if (vol > 100) vol = 100;
    if (want != sSpkWanted || vol != sSpkVolume || output != sSpkOutput) {
        DsLog("radio: %s, volume %d, saida %s", want ? "ligado" : "desligado", vol, output ? "fone" : "alto-falante");
    }
    if (want && !sSpkWanted && !sAudioDev) sHapRetry = 0; // tenta abrir ja
    sSpkWanted = want;
    sSpkVolume = vol;
    sSpkOutput = output;
    // curva quadratica: o ouvido percebe melhor o ajuste nos volumes baixos.
    // As vozes do jogo vem bem abaixo do maximo digital; 100% = ganho 2,5x, e o limitador suave
    // em ds_speaker_push segura os picos (nada passa do nivel maximo normal do alto-falante).
    sSpkGain = 2.5f * (float)(vol * vol) / 10000.0f;
}

DLLEXPORT void ds_speaker_available(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    RET(sSpkWanted && sAudioDev != 0);
}

// ds_speaker_push(endereco na RDRAM do jogo, quadros estereo s16, taxa em Hz)
DLLEXPORT void ds_speaker_push(uint8_t* rdram, recomp_context* ctx) {
    uint32_t addr = (uint32_t)ARG(4);
    int frames = ARG(5), rate = ARG(6);
    uint32_t base;
    float step, gain, peak = 0.0f;
    if (!sSpkWanted || !sAudioDev || frames <= 0 || frames > 4096 || rate < 8000) return;
    // So aceita a RAM do jogo (8 MB): o buffer vem do audio do proprio jogo.
    if (addr < 0x80000000u || addr + (uint32_t)frames * 4 > 0x80800000u) return;
    base = addr - 0x80000000u;
    step = (float)rate / sSampleRate;   // amostras de entrada por amostra de saida
    gain = sSpkGain;

    HapLock();
    {
        float pos = sSpkPos;
        float prev = sSpkPrev;
        // pos e relativo a este lote; -1 = "prev" (ultima amostra do lote anterior)
        while (pos < (float)(frames - 1)) {
            int i0 = (int)floorf(pos);
            float frac = pos - (float)i0, a, b, s;
            if (i0 < 0) {
                a = prev;
            } else {
                // RDRAM do recomp: palavras de 32 bits com os halfwords trocados (endereco ^ 2)
                uint32_t o = base + (uint32_t)i0 * 4;
                a = ((float)*(int16_t*)(rdram + (o ^ 2)) + (float)*(int16_t*)(rdram + ((o + 2) ^ 2))) * 0.5f;
            }
            {
                uint32_t o = base + (uint32_t)(i0 + 1) * 4;
                b = ((float)*(int16_t*)(rdram + (o ^ 2)) + (float)*(int16_t*)(rdram + ((o + 2) ^ 2))) * 0.5f;
            }
            s = (a + (b - a) * frac) / 32768.0f * gain;
            // Limitador suave: ate 0,6 passa intacto; acima disso comprime em direcao a 1,0 sem "cortar".
            {
                float m = fabsf(s);
                if (m > 0.6f) {
                    m = 0.6f + 0.4f * tanhf((m - 0.6f) / 0.4f);
                    s = (s < 0.0f) ? -m : m;
                }
            }
            if (fabsf(s) > peak) peak = fabsf(s);
            if (SpkFill() >= SPK_RING - 1) {
                sSpkRead = (sSpkRead + 1) % SPK_RING; // fila cheia: descarta o mais antigo
            }
            sSpkRing[sSpkWrite] = s;
            sSpkWrite = (sSpkWrite + 1) % SPK_RING;
            pos += step;
        }
        {
            uint32_t o = base + (uint32_t)(frames - 1) * 4;
            sSpkPrev = ((float)*(int16_t*)(rdram + (o ^ 2)) + (float)*(int16_t*)(rdram + ((o + 2) ^ 2))) * 0.5f;
        }
        sSpkPos = pos - (float)frames; // continua no proximo lote (fica entre -1 e 0)
        // Relogios do jogo e do controle diferem um pouco: se a fila crescer demais, corta o atraso.
        if (SpkFill() > 9600) sSpkRead = (sSpkWrite - 3600 + SPK_RING) % SPK_RING;
    }
    HapUnlock();
    sDiagSpkPushes++;
    if (peak > sDiagSpkPeak) sDiagSpkPeak = peak;
}

// Roteamento do audio dentro do controle (bloco de efeitos, bytes 4-9).
static void ApplySpeakerToFx(void) {
    sFx.enableBits1 &= (uint8_t)~(0x10 | 0x20 | 0x80);
    if (sSpkWanted && sAudioDev) {
        sFx.enableBits1 |= 0x10 | 0x20 | 0x80; // volume do fone + volume do alto-falante + controle de audio
        sFx.headphoneVol = 0x7C;
        sFx.speakerVol = 0x64;
        // OutputPathSelect (bits 4-5): 0 = canais 1/2 no fone; 3 = canal 2 no alto-falante
        sFx.audioEnable = sSpkOutput ? 0x00 : 0x30;
    }
}


// =====================================================================================
//  Ao fechar o jogo: devolve o controle ao normal (gatilhos soltos, lightbar azul, sem vibracao)
// =====================================================================================

#define SDL_QUIT_EVENT 0x100
#define SDL_INIT_GAMECONTROLLER 0x00002000u

static void ResetController(void) {
    DS5Effects fx;
    if (sShuttingDown) return;
    sShuttingDown = 1;
    DsLog("saindo: devolvendo o controle ao normal");
    EventLogClose();
    // NAO fecha o dispositivo de audio aqui: SDL_CloseAudioDevice espera a thread de audio terminar e,
    // durante o fechamento do jogo, isso pode travar a thread da janela (o Windows mata o jogo por
    // "parou de responder"). O callback passa a mandar silencio e o proprio SDL_Quit fecha o dispositivo.
    if (!sPad || !sdl.GameControllerGetAttached(sPad)) { DsLog("saindo: controle ja desconectado"); return; }
    memset(&fx, 0, sizeof(fx));
    fx.enableBits1 = 0x04 | 0x08;
    fx.rightTrigger[0] = 0x05;
    fx.leftTrigger[0] = 0x05;
    fx.enableBits2 = 0x04;
    fx.red = 0; fx.green = 0; fx.blue = 255;   // azul padrao do DualSense no PC
    sdl.GameControllerSendEffect(sPad, &fx, sizeof(fx));
    sdl.GameControllerRumble(sPad, 0, 0, 0);
    DsLog("saindo: pronto");
}

// Chamado pelo SDL quando a janela do jogo e fechada (evento SDL_QUIT).
static int ShutdownWatch(void* user, void* event) {
    (void)user;
    if (event && *(uint32_t*)event == SDL_QUIT_EVENT) ResetController();
    return 1;
}

static void RegisterShutdownWatch(void) {
    static int done = 0;
    if (done) return;
    done = 1;
    sdl.AddEventWatch(ShutdownWatch, NULL);
}

// Plano B: a DLL esta sendo descarregada com o jogo ainda vivo (FreeLibrary; reserved == NULL).
// Durante o encerramento do processo (reserved != NULL) as outras threads ja morreram e uma trava
// do SDL pode estar presa: mexer no controle ai poderia travar o fechamento, entao nao fazemos nada.
// So mexe no controle se o SDL ainda nao foi desligado, para nunca usar um ponteiro invalido.
BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved) {
    (void)inst;
    if (reason == DLL_PROCESS_DETACH && reserved == NULL && sdl.loaded > 0 && GetModuleHandleA("SDL2.dll") &&
        (sdl.WasInitCtl(SDL_INIT_GAMECONTROLLER) & SDL_INIT_GAMECONTROLLER)) {
        ResetController();
    }
    return TRUE;
}
