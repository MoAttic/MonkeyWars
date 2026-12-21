#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_ALSEQUENCEPLAYER_H
#define COMMON_ALSEQUENCEPLAYER_H
#include "COMMON/LONE/SEQUENCE_PLAYER_ASSERT_TEXT.H"
#include "COMMON/LONE/G_AUDIOSEQPLAYERTEXT.H"
struct ALSeq_s;
#ifndef COMMON_SEQUENCE_PLAYER_EVENT_HELPERS_H
#define COMMON_SEQUENCE_PLAYER_EVENT_HELPERS_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ALBANK_S.H"
#include "COMMON/OBJRECAT18V1.H"
struct ALSequencePlayer {
    ALSeqPlayer base;
    void *loopStart;
#line 15
    void *loopEnd;
#line 16
    s32 loopCount;
};
struct ALSequenceLoopEvent {
    void *start;
#line 20
    void *end;
#line 21
    s32 count;
};


extern void alSeqNextEvent(struct ALSeq_s *, ALEvent *);                 /* alSeqNextEvent */
extern void Seqplayer_HandleSequenceMidiEvent(ALSeqPlayer *, ALEvent *);           /* __handleMIDIMsg */
#include "COMMON/AUDIO_SEQUENCE_EVENTS.H"
extern int alSeqGetTicks(struct ALSeq_s *sequence);                             /* alSeqGetTicks */
extern void alSeqSetLoc(struct ALSeq_s *, ALSeqMarker *);             /* alSeqSetLoc */
extern void alEvtqPostEvent(ALEventQueue *, ALEvent *, ALMicroTime);  /* alEvtqPostEvent */
                /* n64c_assert */

static inline void postNextSeqEvent(struct ALSequencePlayer *seqp)
{
    ALEvent evt;
    s32 deltaTicks;
    struct ALSeq_s *seq = ((struct ALSeq_s *)(seqp->base.target));
#line 41

    if ((seqp->base.state != 1) || (seq == 0))
        return;

    if (!__alSeqNextDelta(seq, &deltaTicks))
        return;

    if (seqp->loopCount) {
        if (alSeqGetTicks(seq) + deltaTicks >= ((ALSeqMarker *)(seqp->loopEnd))->curTicks) {
            alSeqSetLoc(seq, ((ALSeqMarker *)(seqp->loopStart)));
#line 51
            if (seqp->loopCount != -1)
                seqp->loopCount--;
        }
    }

    __builtin_memset(&evt, 0, sizeof(evt));
    evt.type = 0;   /* AL_SEQ_REF_EVT */
    alEvtqPostEvent(&seqp->base.evtq, &evt, deltaTicks * seqp->base.uspt);
}


#endif
#endif
