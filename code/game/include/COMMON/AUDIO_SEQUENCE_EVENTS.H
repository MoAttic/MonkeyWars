/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_AUDIO_SEQUENCE_EVENTS_H
#define COMMON_AUDIO_SEQUENCE_EVENTS_H
#include "COMMON/ALSEQUENCEPLAYER.H"
void __handleMetaMsg(ALSeqPlayer *player, ALEvent *event);
u8 __alSeqNextDelta(struct ALSeq_s *sequence, s32 *ticks);
#endif
