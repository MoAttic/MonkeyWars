/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_AUDIO_SEQUENCE_INTERNAL_H
#define COMMON_AUDIO_SEQUENCE_INTERNAL_H
/* Internal entry points named by the original game units. The link policy
 * decides which are shim imports and which remain explicit unsupported stops. */
extern char __CSPVoiceHandler_Address;
void __CSPHandleNextSeqEvent(void *player);
void __CSPPostNextSeqEvent(void *player);
s32 __voiceNeedsNoteKill(void *voice, s32 target, s32 deadline);
void __seqpStopOsc(void *player, void *voice);
#endif
