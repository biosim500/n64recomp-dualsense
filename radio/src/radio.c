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
#include "recomputils.h"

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
// (0x81000000): gravar num array do mod corromperia a RAM do jogo.
// O Recomp da 8 MB ao jogo (osMemSize), mas o SF64 so usa 4 MB; a faixa 0x80400000-0x80800000
// fica livre (so a tela de erro usa o topo dela, em caso de crash). Usamos 0x80700000.
// (Tentativa anterior: metade de cima de gAiBuffers. NAO funciona: o jogo atualiza o audio
//  30x/s e usa ~2130 das 2720 amostras, entao a "metade livre" tinha audio do jogo.)
#define VOICE_RAM 0x80700000u
#define VOICE_BUF_SAMPLES (AIBUF_LEN * 2)          // s16 por buffer (sobra: 2720 quadros estereo)
#define VOICE_BUF(i) ((s16*) (VOICE_RAM + (i) * VOICE_BUF_SAMPLES * sizeof(s16)))

// Entregamos as vozes com 2 atualizacoes de atraso: a tarefa do RSP que as gravou ja terminou,
// e o buffer ainda nao foi reusado (giramos 3).
#define HIST 3
static s32 sHistLen[HIST]; // quadros de voz gravados naquela atualizacao
static s32 sHistIdx = 0;
static s32 sRamState = 0;   // 0 = nao verificada, 1 = livre (ok), -1 = em uso por outra coisa
static s32 sDest = DEST_OFF; // lido no thread do jogo, usado no thread de audio

// Na primeira vez, confere se a faixa esta zerada (memoria nunca usada). Se nao estiver,
// alguma outra coisa usa essa RAM: o mod desiste e deixa as vozes na TV.
static s32 VoiceRamFree(void) {
    if (sRamState == 0) {
        u32* p = (u32*) VOICE_RAM;
        s32 n = (HIST * VOICE_BUF_SAMPLES * sizeof(s16)) / sizeof(u32);
        s32 k;
        sRamState = 1;
        for (k = 0; k < n; k++) {
            if (p[k] != 0) {
                sRamState = -1;
                recomp_printf("[radio] RAM 0x%08X em uso por outra coisa; radio no controle desativado\n",
                              VOICE_RAM);
                break;
            }
        }
    }
    return sRamState == 1;
}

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

    if ((dest != DEST_OFF) && !VoiceRamFree()) dest = DEST_OFF;

    // Comeco de uma nova atualizacao de audio.
    if (updateIndex == 0) {
        s32 old = (sHistIdx + 1) % HIST; // a de 2 atualizacoes atras
        if ((dest != DEST_OFF) && (sHistLen[old] > 0)) {
            dsx_speaker_push(VOICE_BUF(old), sHistLen[old], gAudioBufferParams.aiSamplingFrequency);
        }
        sHistIdx = old;
        sHistLen[sHistIdx] = 0;
    }

    // So separa se o trecho cabe no buffer de voz.
    splitVoices = (dest != DEST_OFF) && (((sHistLen[sHistIdx] + aiBufLen) * 2) <= VOICE_BUF_SAMPLES);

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
        s16* dst = VOICE_BUF(sHistIdx) + sHistLen[sHistIdx] * 2;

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
