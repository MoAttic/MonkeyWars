/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The cues of the pack arena in play, over audio/s_events.h.
 */
#include "PORT/PACK_AUDIO.H"

#include "PORT/GAME_AUDIO.H"
#include "audio/s_events.h"
#include "level/level_build.h"

bool G_PackLevelCue(const char *cue, CVector3 position, intptr_t owner) {
    const Level *level = Level_InPlay();
    if (level == nullptr) {
        return false;
    }
    const Pack_Arena *arena = Level_ArenaOf(level);
    const uint32_t number = S_PackCue(arena->pack, S_OWNER_LEVEL, arena->id, cue);
    if (number == 0) {
        return false;
    }
    (void)G_SoundAt(number, position, owner);
    return true;
}
