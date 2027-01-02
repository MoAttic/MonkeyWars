/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <string.h>

#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "PORT/FIGHTER_SOUND.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/MELEE_VOCALS.H"
#include "PORT/QUICKMATCH.H"
#include "WEAPONS/WEAPON_RACK.H"
#include "qcommon/com_seat.h"

/* The screeches among the animation cues of the cartridge: 3310 of the Mite Bite and 3316 of the Raptor Claw. Their swipes
 * are 3312 and 3315. */
static const struct {
    int weapon;
    uint32_t cue;
} k_screeches[] = {{WEAPON_MELEE_MITE_BITE, 3310}, {WEAPON_MELEE_RAPTOR_CLAW, 3316}};

/* Seconds that a screech waits for its hit, and a hit for its screech. */
static const float SWING_SECONDS = 0.5f;

/* A swing screeches in the cartridge's animation, in a pack character's voice, or in both. */
typedef enum Voice { VOICE_CLIP, VOICE_PACK, VOICES } Voice;

static struct {
    float cry[VOICES]; /* seconds that a screech still waits for a hit */
    float hit[VOICES]; /* seconds that a hit still waits for a screech */
    const SharedPlayer *holder; /* of the weapon that screeched */
    SharedPlayer *speaker;      /* the pack character that has a line */
    uint32_t cue;
    CVector3 position;
    intptr_t owner;
    float gain;
} s_seats[COM_SEAT_MAX];

static size_t seat_of(const SharedPlayer *player) {
    if (player->playerIndex < 0 || player->playerIndex >= COM_SEAT_MAX)
        G_Fatal("MeleeVocals: player %d has no seat", player->playerIndex);
    return (size_t)player->playerIndex;
}

/* Tells whether a screech is to wait or to stay unheard. A hit that came first lets it play. */
static bool takes(size_t seat, Voice voice) {
    if (s_seats[seat].hit[voice] > 0.0f) {
        s_seats[seat].hit[voice] = 0.0f;
        return false;
    }
    s_seats[seat].cry[voice] = SWING_SECONDS;
    return true;
}

bool MeleeVocals_TakesClip(uint32_t cue, CVector3 position, intptr_t owner, const SharedPlayer *holder, float gain) {
    size_t i = 0;
    while (i < sizeof k_screeches / sizeof k_screeches[0] && k_screeches[i].cue != cue)
        ++i;
    if (i == sizeof k_screeches / sizeof k_screeches[0])
        return false;
    const int policy = G_OptionInt("g_meleeBattleCries");
    if (policy != MELEE_CRIES_COMBAT)
        return policy == MELEE_CRIES_OFF;
    if (holder == NULL) /* no swing of a player, so no hit to wait for */
        return true;
    const size_t seat = seat_of(holder);
    s_seats[seat].holder = holder;
    s_seats[seat].cue = cue;
    s_seats[seat].position = position;
    s_seats[seat].owner = owner;
    s_seats[seat].gain = gain;
    return takes(seat, VOICE_CLIP);
}

static bool in_melee(const SharedPlayer *player) {
    return Weapon_IsMelee(player->selectedWeapon) || player->selectedWeapon == Weapon_Melee(player);
}

/* The screech of the weapon in the hands, 0 for a weapon without one. */
static uint32_t screech_of(const SharedPlayer *player) {
    for (size_t i = 0; i < sizeof k_screeches / sizeof k_screeches[0]; ++i) {
        if (k_screeches[i].weapon == player->selectedWeapon)
            return k_screeches[i].cue;
    }
    return 0;
}

bool MeleeVocals_CriesAtSight(const SharedPlayer *player) {
    const bool voiced = screech_of(player) != 0 || player->record->look != 0;
    return in_melee(player) && voiced && G_OptionInt("g_meleeBattleCries") == MELEE_CRIES_COMBAT;
}

void MeleeVocals_Cry(SharedPlayer *player) {
    const uint32_t screech = screech_of(player);
    if (screech != 0)
        G_SoundShotGain(screech, player->actor.position0, (intptr_t)&player->weapon, player, 1.0f);
    if (player->record->look != 0)
        (void)Fighter_PlayCue(player, "attack");
}

bool MeleeVocals_TakesPackAttack(SharedPlayer *player) {
    if (!in_melee(player))
        return false;
    const int policy = G_OptionInt("g_meleeBattleCries");
    if (policy != MELEE_CRIES_COMBAT)
        return policy == MELEE_CRIES_OFF;
    const size_t seat = seat_of(player);
    s_seats[seat].speaker = player;
    return takes(seat, VOICE_PACK);
}

void MeleeVocals_Hit(SharedPlayer *player) {
    if (!in_melee(player))
        return;
    const size_t seat = seat_of(player);
    for (Voice voice = VOICE_CLIP; voice < VOICES; ++voice) {
        if (s_seats[seat].cry[voice] <= 0.0f) {
            s_seats[seat].hit[voice] = SWING_SECONDS;
            continue;
        }
        s_seats[seat].cry[voice] = 0.0f;
        if (voice == VOICE_CLIP)
            G_SoundShotGain(s_seats[seat].cue, s_seats[seat].position, s_seats[seat].owner, s_seats[seat].holder,
                            s_seats[seat].gain);
        else
            (void)Fighter_PlayCue(s_seats[seat].speaker, "attack");
    }
}

static float aged(float left, float seconds) {
    return left > seconds ? left - seconds : 0.0f;
}

void MeleeVocals_Step(float seconds) {
    for (size_t seat = 0; seat < COM_SEAT_MAX; ++seat) {
        for (Voice voice = VOICE_CLIP; voice < VOICES; ++voice) {
            s_seats[seat].cry[voice] = aged(s_seats[seat].cry[voice], seconds);
            s_seats[seat].hit[voice] = aged(s_seats[seat].hit[voice], seconds);
        }
    }
}

void MeleeVocals_Reset(void) {
    memset(s_seats, 0, sizeof s_seats);
}
