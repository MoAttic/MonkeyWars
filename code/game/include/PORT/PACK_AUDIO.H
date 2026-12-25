/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_PACK_AUDIO_H
#define PORT_PACK_AUDIO_H
/**
 * @module Game side calls for the cues of the pack arena in play.
 */
#include <stdint.h>

#include "COMMON/VECTOR3.H"

/**
 * Plays a cue of the arena in play at a place.
 * @param cue Level cue name, such as "lift" or "pickup".
 * @param position World position of the source.
 * @param owner Owner key for G_SoundStopOwner, -1 for none.
 * @return False on a cartridge level or when the arena has no such sound.
 */
bool G_PackLevelCue(const char *cue, CVector3 position, intptr_t owner);

#endif
