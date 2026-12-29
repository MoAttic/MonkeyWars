/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The sounds that pack characters make as they move and fight. It watches each player once a tick and plays the cues
 * of its look. It reads the match and writes nothing back.
 */
#include <string.h>

#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/FIGHTER_SOUND.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/HUMAN_SEAT.H"
#include "assets/pack_cast.h"
#include "audio/s_events.h"
#include "fighter/fighter_voice.h"
#include "qcommon/com_rng.h"
#include "qcommon/com_seat.h"

enum { SEATS = COM_SEAT_MAX, WALKS = 3, TURNS = 4, JUMPS = 5, LEAPS = 8 }; /* the last four are action states */

extern float g_playerWalkingStepInterval, g_playerWalkingStepSpeedThreshold;

static struct {
    FighterVoice voice;
    bool targeting; /* since the step before */
} s_seats[SEATS];

/** Gives the place of a player among the seats. */
static size_t seat_of(const SharedPlayer *player) {
    if (player->playerIndex < 0 || player->playerIndex >= SEATS)
        G_Fatal("Fighter: player %d has no seat", player->playerIndex);
    return (size_t)player->playerIndex;
}

/** Gives the share of a stride that a player walks in one tick. The step clock of the cartridge counts the same pace. */
static float stride_of(const SharedPlayer *player) {
    const bool walks = player->actionState == WALKS || player->actionState == TURNS;
    if (!walks || player->onGround == 0 || player->verticalSpeed <= g_playerWalkingStepSpeedThreshold)
        return 0.0f;
    return Game_StepUnits(g_tickSeconds) / g_playerWalkingStepInterval;
}

void Fighter_SeesTarget(const SharedPlayer *player) {
    if (!Player_IsHumanSeat(player))
        s_seats[seat_of(player)].targeting = true;
}

/** Steps the voice of a player who wears a look. */
static void step_player(SharedPlayer *player) {
    static const struct {
        uint32_t bit;
        const char *name;
    } cues[] = {{FIGHTER_CUE_FOOTSTEP, "footstep"}, {FIGHTER_CUE_JUMP, "jump"}, {FIGHTER_CUE_LAND, "land"},
                {FIGHTER_CUE_ATTACK, "attack"},     {FIGHTER_CUE_QUIP, "quip"}};
    const Pack_Character *character = Pack_CastByNumber(Fighter_Number(player->record));
    const size_t seat = seat_of(player);
    S_PackQuip quip;
    const bool speaks = s_seats[seat].targeting && S_PackQuipOf(character->pack, character->id, &quip);
    const FighterMoves moves = {.seconds = (float)g_tickSeconds,
                                .alive = player->health > 0,
                                .airborne = player->actionState >= JUMPS && player->actionState <= LEAPS,
                                .swimming = ((uint32_t)player->actor.motionState & 0x1000u) != 0,
                                .stride = stride_of(player),
                                .shooting = Fighter_Shoots(player),
                                .targeting = s_seats[seat].targeting,
                                .draw = motech_rng_unit_f32(Com_RngLocal(COM_RNG_QUIP))};
    const uint32_t started = FighterVoice_Step(&s_seats[seat].voice, &moves, speaks ? &quip : NULL);
    for (size_t i = 0; i < sizeof cues / sizeof *cues; ++i) {
        if (started & cues[i].bit)
            (void)Fighter_PlayCue(player, cues[i].name);
    }
}

void Fighter_SoundStep(void) {
    for (SharedPlayer *player = g_transientPlayerList; player != NULL; player = player->next) {
        if (player->record->look != 0)
            step_player(player);
        s_seats[seat_of(player)].targeting = false;
    }
}

void Fighter_SoundReset(void) {
    memset(s_seats, 0, sizeof s_seats);
}

void Fighter_PlaySelect(int number) {
    const Pack_Character *character = Pack_CastByNumber(number);
    const uint32_t sound = S_PackCue(character->pack, S_OWNER_CHARACTER, character->id, "select");
    if (sound != 0)
        (void)G_SoundFlat(sound);
}
