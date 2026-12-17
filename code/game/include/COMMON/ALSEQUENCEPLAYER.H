#include "PORT/GUEST_LAYOUT.H"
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr loopStart;
#else
#line 14
    ALSeqMarker *loopStart;
#endif
#line 15
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr loopEnd;
#else
#line 15
    ALSeqMarker *loopEnd;
#endif
#line 16
    s32 loopCount;
};
struct ALSequenceLoopEvent {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr start;
#else
#line 19
    ALSeqMarker *start;
#endif
#line 20
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr end;
#else
#line 20
    ALSeqMarker *end;
#endif
#line 21
    s32 count;
};


extern void alSeqNextEvent(struct ALSeq_s *, ALEvent *);                 /* alSeqNextEvent */
extern void Seqplayer_HandleSequenceMidiEvent(ALSeqPlayer *, ALEvent *);           /* __handleMIDIMsg */
#include "COMMON/AUDIO_SEQUENCE_EVENTS.H"
extern int alSeqGetTicks(struct ALSeq_s *sequence);                             /* alSeqGetTicks */
extern void alSeqSetLoc(struct ALSeq_s *, ALSeqMarker *);             /* alSeqSetLoc */
extern void alEvtqPostEvent(ALEventQueue *, ALEvent *, ALMicroTime);  /* alEvtqPostEvent */
                /* __assert */

static inline void postNextSeqEvent(struct ALSequencePlayer *seqp)
{
    ALEvent evt;
    s32 deltaTicks;
#if __SIZEOF_POINTER__ > 4
    struct ALSeq_s *seq = GUEST_GET(seqp->base.target, struct ALSeq_s *);
#else
#line 40
    struct ALSeq_s *seq = seqp->base.target;
#endif
#line 41

    if ((seqp->base.state != 1) || (seq == 0))
        return;

    if (!__alSeqNextDelta(seq, &deltaTicks))
        return;

    if (seqp->loopCount) {
#if __SIZEOF_POINTER__ > 4
        if (alSeqGetTicks(seq) + deltaTicks >= GUEST_GET(seqp->loopEnd, ALSeqMarker *)->curTicks) {
            alSeqSetLoc(seq, GUEST_GET(seqp->loopStart, ALSeqMarker *));
#else
#line 49
        if (alSeqGetTicks(seq) + deltaTicks >= seqp->loopEnd->curTicks) {
            alSeqSetLoc(seq, seqp->loopStart);
#endif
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
