/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The sounds that pack characters make as they move and fight, and the battle cry of a melee attacker who sights a
 * foe. It watches each player once a tick and plays their cues. It reads the match and writes nothing back.
 */
#include <math.h>
#include <string.h>

#include "TYPES.H"
#include "AI/NAV/SIGHT.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/APPROACHLOCATION.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/MATH_HELPERS.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_MOTION.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/FIGHTER_SOUND.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MELEE_VOCALS.H"
#include "PORT/TRIAL_PARTNER.H"
#include "assets/pack_cast.h"
#include "audio/s_events.h"
#include "fighter/fighter_voice.h"
#include "qcommon/com_rng.h"
#include "qcommon/com_seat.h"

enum { SEATS = COM_SEAT_MAX, WALKS = 3, TURNS = 4, JUMPS = 5, LEAPS = 8 }; /* the last four are action states */

extern float g_playerWalkingStepInterval, g_playerWalkingStepSpeedThreshold;

/* How far to each side of its heading a fighter spots an enemy. */
static const float SPOT_ANGLE = RW_PI_F6 / 4;

static struct {
    FighterVoice voice;
    uint32_t turn; /* counts the looks, one player each */
    Com_SeatMask seen; /* the seats of the foes in view at the last look at each */
} s_seats[SEATS];

/** Gives the place of a player among the seats. */
static size_t seat_of(const SharedPlayer *player) {
    if (player->playerIndex < 0 || player->playerIndex >= SEATS)
        G_Fatal("Fighter: player %d has no seat", player->playerIndex);
    return (size_t)player->playerIndex;
}

/** Gives the share of a stride that a player walks in a time of its own. The step clock of the cartridge counts the same pace. */
static float stride_of(const SharedPlayer *player, double seconds) {
    const bool walks = player->actionState == WALKS || player->actionState == TURNS;
    if (!walks || player->onGround == 0 || player->verticalSpeed <= g_playerWalkingStepSpeedThreshold)
        return 0.0f;
    return Game_StepUnits(seconds) / g_playerWalkingStepInterval;
}

/** Tells whether a player fights another one, who lives and is not cloaked. */
static bool fights(const SharedPlayer *player, const SharedPlayer *other) {
    if (other == player || other->health <= 0 || (other->fxFlags & (u32)PLAYER_FX_CLOAKED) != 0)
        return false;
    if (g_gameSettings.counters.teams != 0 && other->record->rank == player->record->rank)
        return false;
    return !Player_AreRunMates(player, other);
}

/** Tells whether a player has a foe in view: before it, within sight and behind no wall. The look leaves the last contact of the
 * match as it was, for a server without audio never looks. */
static bool has_in_view(SharedPlayer *player, const SharedPlayer *other) {
    if (!fights(player, other) || fabsf(Barrel_GetSignedAngleToPoint(player, other->actor.position0)) > SPOT_ANGLE)
        return false;
    const CollisionResult last = *g_collisionCurrentActor;
    const bool clear = Nav_CanSeePlayer(player, other) != 0;
    *g_collisionCurrentActor = last;
    return clear;
}

/** Looks at one player of the match, the next one at each call, since a look crosses the whole arena. Gives the foes in view, none
 * for the dead. */
static Com_SeatMask look_around(SharedPlayer *player) {
    const size_t seat = seat_of(player);
    uint32_t count = 0;
    for (const SharedPlayer *other = g_transientPlayerList; other != NULL; other = other->next)
        ++count;
    if (count == 0 || player->health <= 0) {
        s_seats[seat].seen = 0;
        return 0;
    }
    uint32_t skip = s_seats[seat].turn++ % count;
    const SharedPlayer *other = g_transientPlayerList;
    while (skip-- > 0)
        other = other->next;
    const Com_SeatMask bit = Com_SeatBit((int)seat_of(other));
    s_seats[seat].seen = has_in_view(player, other) ? s_seats[seat].seen | bit : s_seats[seat].seen & ~bit;
    return s_seats[seat].seen;
}

/** Steps the voice of a player, a person and a bot alike. One without a look has no line but the battle cry. */
static void step_player(SharedPlayer *player) {
    static const struct {
        uint32_t bit;
        const char *name;
    } cues[] = {{FIGHTER_CUE_FOOTSTEP, "footstep"}, {FIGHTER_CUE_JUMP, "jump"}, {FIGHTER_CUE_LAND, "land"},
                {FIGHTER_CUE_ATTACK, "attack"},     {FIGHTER_CUE_QUIP, "quip"}, {FIGHTER_CUE_ENEMY_SPOT, "enemy_spot"}};
    const bool looks = player->record->look != 0;
    FighterLines lines = {0};
    bool quips = false, spots = false;
    if (looks) {
        const Pack_Character *character = Pack_CastByNumber(Fighter_Number(player->record));
        quips = S_PackQuipOf(character->pack, character->id, "quip", &lines.quip);
        spots = S_PackQuipOf(character->pack, character->id, "enemy_spot", &lines.spot);
    }
    const bool cries = MeleeVocals_CriesAtSight(player);
    if (cries)
        lines.cry = FIGHTER_CRY;
    /* The voice keeps the pace of its player, whom slow motion, haste and a stun hold back or speed up. */
    const double seconds = g_tickSeconds * (double)Player_TimeScale(player);
    const size_t seat = seat_of(player);
    FighterMoves moves = {.seconds = (float)seconds,
                          .alive = player->health > 0,
                          .draw = motech_rng_unit_f32(Com_RngLocal(COM_RNG_QUIP))};
    if (looks) {
        moves.airborne = player->actionState >= JUMPS && player->actionState <= LEAPS;
        moves.swimming = Fighter_Swims(player);
        moves.stride = stride_of(player, seconds);
        moves.shooting = Fighter_Shoots(player);
    }
    if (quips || spots || cries)
        moves.seen = look_around(player);
    else
        s_seats[seat].seen = 0; /* an old look says nothing of now */
    const uint32_t started = FighterVoice_Step(&s_seats[seat].voice, &moves, &lines);
    if ((started & FIGHTER_CUE_CRY) != 0)
        MeleeVocals_Cry(player);
    for (size_t i = 0; i < sizeof cues / sizeof *cues; ++i) {
        if ((started & cues[i].bit) == 0)
            continue;
        if (cues[i].bit == FIGHTER_CUE_ATTACK && MeleeVocals_TakesPackAttack(player))
            continue;
        (void)Fighter_PlayCue(player, cues[i].name);
    }
}

void Fighter_SoundStep(void) {
    MeleeVocals_Step((float)g_tickSeconds);
    for (SharedPlayer *player = g_transientPlayerList; player != NULL; player = player->next)
        step_player(player);
}

void Fighter_SoundReset(void) {
    memset(s_seats, 0, sizeof s_seats);
    MeleeVocals_Reset();
}

void Fighter_PlaySelect(int number) {
    const Pack_Character *character = Pack_CastByNumber(number);
    const uint32_t sound = S_PackCue(character->pack, S_OWNER_CHARACTER, character->id, "select");
    if (sound != 0)
        (void)G_SoundFlat(sound);
}
