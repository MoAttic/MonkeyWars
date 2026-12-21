/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NATIVE_GUEST_AL_H
#define NATIVE_GUEST_AL_H
/* Audio imports at the original 32-bit C ABI. Guest record names describe
 * caller-owned storage; the implementations are the decomp audio library's original units
 * (code/game/src/LIBAUDIO). Declarations only. */
struct ListLink;
struct ALCSeq_s;
struct ALCSeqMarker;
struct ALCMidiHdr;
struct ALEvent;
void alUnlink(struct ListLink *link);
void alLink(void *link, void **previous);
void alClose(int *globals);
int alCSPGetState(void *player);
void alCSPSetChlFXMix(void *player, unsigned char channel, unsigned char mix);
void alCSPPlay(void *player);
float alCSeqTicksToSec(void **sequence, int ticks, int tempo);
unsigned int alCSeqSecToTicks(void **sequence, float seconds, int tempo);
int alCSeqGetTicks(void *sequence);
void alCSeqGetLoc(struct ALCSeq_s *sequence, struct ALCSeqMarker *marker);
void alCSeqSetLoc(struct ALCSeq_s *sequence, struct ALCSeqMarker *marker);
void alCSeqNewMarker(struct ALCSeq_s *sequence, struct ALCSeqMarker *marker, unsigned int ticks);
void alCSeqNew(struct ALCSeq_s *sequence, struct ALCMidiHdr *data);
void alCSeqNextEvent(struct ALCSeq_s *sequence, struct ALEvent *event);
int __alCSeqNextDelta(struct ALCSeq_s *sequence, int *ticks);
#endif
