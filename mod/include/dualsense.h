#ifndef DUALSENSE_H
#define DUALSENSE_H

// Header GENERICO: copie para o include/ do mod de qualquer recomp.
// Requer no mod.toml:
//   native_libraries = [ { name = "n64recomp_dualsense", funcs = [ "ds_set_intensity", "ds_set_trigger",
//       "ds_set_lightbar", "ds_rumble", "ds_commit", "ds_is_connected",
//       "ds_haptics_enable", "ds_haptics_available", "ds_haptic", "ds_haptic_loop",
//       "ds_speaker_config", "ds_speaker_available", "ds_speaker_push", "ds_event" ] } ]

#include "modding.h"

RECOMP_IMPORT(".", void ds_set_intensity(int pct));
RECOMP_IMPORT(".", void ds_set_trigger(int which, int mode, int params));
RECOMP_IMPORT(".", void ds_set_lightbar(int r, int g, int b, int enabled));
RECOMP_IMPORT(".", void ds_rumble(int left, int right, int ms));
RECOMP_IMPORT(".", void ds_commit(void));
RECOMP_IMPORT(".", int ds_is_connected(void));

// Vibracao HD (audio USB de 4 canais; so por cabo). Se ds_haptics_available() == 0, use ds_rumble.
RECOMP_IMPORT(".", void ds_haptics_enable(int on));
RECOMP_IMPORT(".", int ds_haptics_available(void));
RECOMP_IMPORT(".", void ds_haptic(int sides, int freq_hz, int amp_shape, int ms));
RECOMP_IMPORT(".", void ds_haptic_loop(int slot, int sides, int freq_hz, int amp));

// Alto-falante / fone do controle (mesmo stream de audio USB, canais 1/2).
// output: 0 = alto-falante, 1 = fone na entrada P2 do controle.
// ds_speaker_push le audio estereo s16 da RAM do JOGO (abaixo de 0x80800000) na taxa informada.
RECOMP_IMPORT(".", void ds_speaker_config(int enabled, int volume, int output));
RECOMP_IMPORT(".", int ds_speaker_available(void));
RECOMP_IMPORT(".", void ds_speaker_push(void* stereo_s16, int frames, int sample_rate));

// Gravador de eventos: uma linha "ms,kind,id,a,b" em n64recomp_dualsense_events.csv.
// O significado de kind/id/a/b e definido pelo mod de cada jogo (ver o script de analise).
RECOMP_IMPORT(".", void ds_event(int kind, int id, int a, int b));

#define DS_LEFT  1
#define DS_RIGHT 2
#define DS_BOTH  3

#define DS_HAP_DECAY 0 // senoide que morre (batidas, tiros)
#define DS_HAP_FLAT  1 // senoide constante com fade curto (pulsos)
#define DS_HAP_NOISE 2 // ruido grave que morre (explosoes, impactos asperos)

#define DS_AMP(amp, shape) (((amp) & 0xFF) | ((shape) << 8))

#define DS_R2 0
#define DS_L2 1

#define DS_TRIG_OFF     0
#define DS_TRIG_RESIST  1
#define DS_TRIG_WALL    2
#define DS_TRIG_VIBRATE 3

#define DS_PARAMS(p1, p2, p3) (((p1) & 0xFF) | (((p2) & 0xFF) << 8) | (((p3) & 0xFF) << 16))

// Atalhos
#define ds_trigger_off(w)                     ds_set_trigger((w), DS_TRIG_OFF, 0)
#define ds_trigger_resist(w, start, force)    ds_set_trigger((w), DS_TRIG_RESIST, DS_PARAMS(start, force, 0))
#define ds_trigger_wall(w, start, end, force) ds_set_trigger((w), DS_TRIG_WALL, DS_PARAMS(start, end, force))
#define ds_trigger_vibrate(w, freq, force, start) \
    ds_set_trigger((w), DS_TRIG_VIBRATE, DS_PARAMS(freq, force, start))

#endif
