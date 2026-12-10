// SF64 Radio no DualSense - toca as vozes do radio no alto-falante (ou fone) do controle.
//
// Como funciona: o jogo mistura todas as "notas" de audio em AudioSynth_DoOneAudioUpdate.
// As vozes do radio vem de um tocador exclusivo (SEQ_PLAYER_VOICE). Este patch:
//   1. mistura PRIMEIRO so as notas de voz e salva o resultado num buffer proprio;
//   2. depois mistura o resto normalmente para a saida principal (TV/headset),
//      com ou sem as vozes, conforme a opcao do menu.
// O buffer de vozes vai para o mod "DualSense Features", que o toca no controle.

#include "modding.h"
#include "recompconfig.h"

#include "sys.h"
#include "sf64audio_provisional.h"

// Funcoes exportadas pelo mod DualSense Features (dependencia).
RECOMP_IMPORT("sf64_dualsense", void dsx_speaker_config(int enabled, int volume, int output));
RECOMP_IMPORT("sf64_dualsense", void dsx_speaker_push(void* stereoS16, int frames, int sampleRate));
RECOMP_IMPORT("sf64_dualsense", int dsx_speaker_available(void));

// Funcoes do proprio jogo usadas pelo patch.
Acmd* AudioSynth_ProcessNote(s32 noteIndex, NoteSubEu* noteSub, NoteSynthesisState* synthState, s16* aiBuf,
                             s32 aiBufLen, Acmd* aList, s32 updateIndex);
Acmd* AudioSynth_LoadReverbSamples(Acmd* aList, s32 aiBufLen, s16 reverbIndex, s16 updateIndex);
Acmd* AudioSynth_SaveReverbSamples(Acmd* aList, s16 reverbIndex, s16 updateIndex);

// Enderecos de DMEM (memoria do RSP) definidos localmente em src/audio/audio_synthesis.c da decomp.
#define DMEM_TEMP 0x450
#define DMEM_LEFT_CH 0x990
#define DMEM_RIGHT_CH 0xB10

// Destino das vozes (opcao "destination" do menu)
#define DEST_CONTROLLER_ONLY 0
#define DEST_CONTROLLER_AND_TV 1
#define DEST_OFF 2

// ---------------- Onde as vozes sao gravadas ----------------
// O RSP do Recomp corta os enderecos de DMA em 16 MB, e a memoria dos mods fica acima disso
// (0x81000000): gravar num array do mod corromperia a RAM do jogo. Por isso as vozes vao para a
// METADE DE CIMA do proprio buffer de audio do jogo (gAiBuffers[i], AIBUF_LEN amostras s16).
// O jogo so usa o comeco dele (~560 quadros estereo = 1120 amostras de 2720); a saida de audio
// (AI) le apenas esse comeco, entao a metade de cima fica livre.
#define VOICE_OFS (AIBUF_LEN / 2) // em amostras s16 (= 1360)

// O jogo gira 3 buffers de audio. Entregamos as vozes com 2 atualizacoes de atraso (~33 ms):
// assim a tarefa do RSP que as gravou com certeza ja terminou, e o buffer ainda nao foi reusado.
#define HIST 3
static s16* sHistBase[HIST];
static s32 sHistLen[HIST]; // quadros de voz gravados naquela atualizacao
static s32 sHistIdx = 0;
static s32 sUpdFrames = 0;  // quadros ja processados na atualizacao atual
static s32 sDest = DEST_OFF; // lido no thread do jogo, usado no thread de audio

static s32 IsVoiceNote(s32 noteIndex) {
    NotePlaybackState* pb = &gNotes[noteIndex].playbackState;
    SequenceLayer* layer = pb->parentLayer;

    // Nota em "release" (soltando): o layer atual some, mas o anterior ainda diz de onde ela veio.
    if ((layer == NULL) || (layer == NO_LAYER)) layer = pb->prevParentLayer;
    if ((layer == NULL) || (layer == NO_LAYER) || (layer->channel == NULL)) return false;
    return layer->channel->seqPlayer == &gSeqPlayers[SEQ_PLAYER_VOICE];
}

// ---------------- Menu ----------------
RECOMP_HOOK_RETURN("Display_Update") void radio_on_frame(void) {
    s32 dest = (s32) recomp_get_config_u32("destination");
    s32 volume = (s32) recomp_get_config_double("volume");
    s32 output = (s32) recomp_get_config_u32("output"); // 0 = alto-falante, 1 = fone do controle

    dsx_speaker_config(dest != DEST_OFF, volume, output);
    // Se o audio do controle nao abriu (Bluetooth, saida desativada no Windows...),
    // as vozes continuam na TV normalmente.
    sDest = dsx_speaker_available() ? dest : DEST_OFF;
}

// ---------------- Patch da mistura ----------------
RECOMP_PATCH Acmd* AudioSynth_DoOneAudioUpdate(s16* aiBuf, s32 aiBufLen, Acmd* aList, s32 updateIndex) {
    u8 noteList[0x3C];
    u8 voiceList[0x3C];
    NoteSubEu* noteSub;
    s16 count = 0;
    s16 voiceCount = 0;
    s16 i;
    s32 j;
    s32 dest = sDest;
    s32 splitVoices;

    // Comeco de uma nova atualizacao de audio (aiBuf aponta para o inicio do buffer).
    if (updateIndex == 0) {
        s32 old = (sHistIdx + 1) % HIST; // a de 2 atualizacoes atras
        if ((dest != DEST_OFF) && (sHistBase[old] != NULL) && (sHistLen[old] > 0)) {
            dsx_speaker_push(sHistBase[old] + VOICE_OFS, sHistLen[old], gAudioBufferParams.aiSamplingFrequency);
        }
        sHistIdx = old;
        sHistBase[sHistIdx] = aiBuf;
        sHistLen[sHistIdx] = 0;
        sUpdFrames = 0;
    }

    // So separa se o trecho cabe na metade de cima, logo depois do que ja foi gravado.
    splitVoices = (dest != DEST_OFF) && (sHistLen[sHistIdx] == sUpdFrames) &&
                  (((sUpdFrames + aiBufLen) * 2) <= VOICE_OFS);
    sUpdFrames += aiBufLen;

    // Seleciona as notas ativas (mesma ordem do original: agrupadas por reverb).
    // Com o radio no controle, as notas de voz vao para uma lista separada.
#define ADD_NOTE(idx)                                    \
    if (splitVoices && IsVoiceNote(idx)) {               \
        voiceList[voiceCount++] = (idx);                 \
    } else {                                             \
        noteList[count++] = (idx);                       \
    }

    if (gNumSynthReverbs == 0) {
        for (j = 0; j < gNumNotes; j++) {
            if (gNoteSubsEu[gNumNotes * updateIndex + j].bitField0.enabled) {
                ADD_NOTE(j);
            }
        }
    } else {
        for (i = 0; i < gNumSynthReverbs; i++) {
            for (j = 0; j < gNumNotes; j++) {
                noteSub = &gNoteSubsEu[gNumNotes * updateIndex + j];
                if (noteSub->bitField0.enabled && (noteSub->bitField1.reverbIndex == i)) {
                    ADD_NOTE(j);
                }
            }
        }
        for (j = 0; j < gNumNotes; j++) {
            noteSub = &gNoteSubsEu[gNumNotes * updateIndex + j];
            if (noteSub->bitField0.enabled && (noteSub->bitField1.reverbIndex >= gNumSynthReverbs)) {
                ADD_NOTE(j);
            }
        }
    }
#undef ADD_NOTE

    // ---- Passo 1: so as vozes -> buffer do controle ----
    if (splitVoices) {
        s32 bytes = aiBufLen * 4; // estereo s16
        s16* dst = sHistBase[sHistIdx] + VOICE_OFS + sHistLen[sHistIdx] * 2;

        aClearBuffer(aList++, DMEM_LEFT_CH, DMEM_2CH_SIZE);
        D_8014C1B2 = 0; // voz "seca": sem reverb no controle
        for (j = 0; j < voiceCount; j++) {
            aList = AudioSynth_ProcessNote(voiceList[j], &gNoteSubsEu[updateIndex * gNumNotes + voiceList[j]],
                                           &gNotes[voiceList[j]].synthesisState, aiBuf, aiBufLen, aList,
                                           updateIndex);
        }
        aSetBuffer(aList++, 0, 0, DMEM_TEMP, aiBufLen * 2);
        aInterleave(aList++, DMEM_LEFT_CH, DMEM_RIGHT_CH);
        aSaveBuffer(aList++, DMEM_TEMP, OS_K0_TO_PHYSICAL(dst), bytes);
        sHistLen[sHistIdx] += aiBufLen;
    }

    // ---- Passo 2: mistura principal (igual ao original) ----
    // "Controle e TV": as vozes do passo 1 continuam no DMEM e entram na mistura principal.
    if (!(splitVoices && (dest == DEST_CONTROLLER_AND_TV))) {
        aClearBuffer(aList++, DMEM_LEFT_CH, DMEM_2CH_SIZE);
    }

    for (i = 0, j = 0; i < gNumSynthReverbs; i++) {
        D_8014C1B2 = gSynthReverbs[i].useReverb;
        if (D_8014C1B2) {
            aList = AudioSynth_LoadReverbSamples(aList, aiBufLen, i, updateIndex);
        }
        while (j < count) {
            if (i != gNoteSubsEu[updateIndex * gNumNotes + noteList[j]].bitField1.reverbIndex) {
                break;
            }
            aList = AudioSynth_ProcessNote(noteList[j], &gNoteSubsEu[updateIndex * gNumNotes + noteList[j]],
                                           &gNotes[noteList[j]].synthesisState, aiBuf, aiBufLen, aList, updateIndex);
            j++;
        }
        if (gSynthReverbs[i].useReverb) {
            aList = AudioSynth_SaveReverbSamples(aList, i, updateIndex);
        }
    }

    while (j < count) {
        aList = AudioSynth_ProcessNote(noteList[j], &gNoteSubsEu[updateIndex * gNumNotes + noteList[j]],
                                       &gNotes[noteList[j]].synthesisState, aiBuf, aiBufLen, aList, updateIndex);
        j++;
    }

    j = aiBufLen * 2;
    aSetBuffer(aList++, 0, 0, DMEM_TEMP, j);
    aInterleave(aList++, DMEM_LEFT_CH, DMEM_RIGHT_CH);
    aSaveBuffer(aList++, DMEM_TEMP, OS_K0_TO_PHYSICAL(aiBuf), j * 2);

    return aList;
}
