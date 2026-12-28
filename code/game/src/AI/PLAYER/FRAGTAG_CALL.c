/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Paces the call of a frag tag monkey for each player.
 */
#include <stdint.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "PORT/FRAGTAG_CALL.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_FAIL.H"

enum { PLAYERS = COM_SEAT_MAX };

extern u32 g_gameLoopFrameCount;

typedef struct Last {
    bool called;
    uint32_t frame;
} Last;

static Last s_last[PLAYERS];

void FragTag_CallsReset(void) {
    memset(s_last, 0, sizeof s_last);
}

void FragTag_Call(SharedPlayer *player) {
    static const uint32_t cues[] = {6305, 6505, 6405}; /* by frag tag skin */
    const s32 skin = g_gameSettings.counters.m_nFragTagSkin;
    if (skin < 0 || skin >= (s32)(sizeof cues / sizeof *cues))
        return;
    if (player->playerIndex < 0 || player->playerIndex >= PLAYERS)
        G_Fatal("FragTag_Call: there is no player %d", player->playerIndex);
    Last *last = &s_last[player->playerIndex];
    if (last->called && g_gameLoopFrameCount - last->frame < FRAGTAG_CALL_GAP_FRAMES)
        return;
    *last = (Last){true, g_gameLoopFrameCount};
    G_SoundAt(cues[skin], player->actor.position0, -1);
}
