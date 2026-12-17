#include "LIBAUDIO/libaudio.h"

/* cspsetseq.CPP */
struct SeqpSetSeqEvent {
    s16 count;
    s16 _pad2;
    ALCSeq *sequence;
    s32 _pad8;
    s32 _padC;
};

void alCSPSetSeq(ALCSPlayer *player, ALCSeq *sequence) {
    struct SeqpSetSeqEvent setSeqEvent;

    __builtin_memset(&setSeqEvent, 0, sizeof(setSeqEvent));
    setSeqEvent.sequence = sequence;
    setSeqEvent.count = 0xD;
    alEvtqPostEvent(&player->evtq, &setSeqEvent, 0);
}

void alCSPSetVol(ALCSPlayer *player, s16 volume) {
    Buf16b volumeEvent;

    __builtin_memset(&volumeEvent, 0, sizeof(volumeEvent));
    volumeEvent.value = volume;
    volumeEvent.count = 0xA;
    alEvtqPostEvent(&player->evtq, &volumeEvent, 0);
}

void alCSPStop(ALCSPlayer *player) {
    ALEvent stopEvent;

    __builtin_memset(&stopEvent, 0, sizeof(stopEvent));
    stopEvent.type = 0x11;
    alEvtqPostEvent(&player->evtq, &stopEvent, 0);
}
