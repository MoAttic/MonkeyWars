/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The screech of a melee attack under each value of g_meleeBattleCries. The real animation event of a weapon, the real rule
 * and the real cvar table run, and the calls that would reach the mixer note what they were asked to play. */
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHAREDPLAYER.H"
#include "PORT/MELEE_VOCALS.H"
#include "PORT/QUICKMATCH.H"
#include "SYSTEM/CONTACT_EFFECT.H"
#include "motech/engine.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"

#include <stdio.h>
#include <string.h>

extern void Events_PlayClipEvent(void *source, void *target, s32 event, CVector3 place, ContactEffectStyle style);

enum { KIND_ACTOR = 1, OF_PLAYER = 0x300000, MITE_SCREECH = 3310, MITE_SWIPE = 3312, RAPTOR_SWIPE = 3315,
       RAPTOR_SCREECH = 3316, RIFLE = 5 };

static MoTechCvarRegistry *s_cvars;
static SharedPlayer s_player;
static uint32_t s_cues[16];
static int s_played, s_voiced;

MoTechEngine *own_engine(void) __asm__("__wrap_Sys_Engine");
MoTechEngine *own_engine(void) {
    return nullptr;
}

MoTechCvarRegistry *own_cvars(MoTechEngine *engine) __asm__("__wrap_motech_engine_cvars");
MoTechCvarRegistry *own_cvars(MoTechEngine *engine) {
    (void)engine;
    return s_cvars;
}

uint32_t own_sound(uint32_t cue, CVector3 position, intptr_t owner, const void *shooter,
                   float gain) __asm__("__wrap_G_SoundShotGain");
uint32_t own_sound(uint32_t cue, CVector3 position, intptr_t owner, const void *shooter, float gain) {
    (void)position, (void)owner, (void)gain;
    Test_Check(s_played < 16 && shooter == &s_player, "a sound of the fighter");
    s_cues[s_played++] = cue;
    return 1;
}

bool own_voice(SharedPlayer *player, const char *cue) __asm__("__wrap_Fighter_PlayCue");
bool own_voice(SharedPlayer *player, const char *cue) {
    Test_Check(player == &s_player && strcmp(cue, "attack") == 0, "the attack line of the fighter");
    ++s_voiced;
    return true;
}

/** Places a fighter with a claw before a fresh rule. */
static void fresh(const char *policy) {
    Test_Check(motech_cvar_set(s_cvars, "g_meleeBattleCries", policy) == MOTECH_OK, "the setting turns");
    memset(&s_player, 0, sizeof s_player);
    s_player.selectedWeapon = WEAPON_MELEE_RAPTOR_CLAW;
    s_player.weapon.kind = KIND_ACTOR;
    s_player.weapon.flags = OF_PLAYER;
    s_player.weapon.behavior.animation = &s_player;
    MeleeVocals_Reset();
    s_played = s_voiced = 0;
}

/** Fires one cue of the animation of the weapon in the hands. */
static void clip(s16 cue) {
    const struct {
        s16 mode, cue;
    } event = {0, cue};
    ContactEffectStyle style;
    memset(&style, 0, sizeof style);
    memcpy(&style, &event, sizeof event);
    Events_PlayClipEvent(&s_player.weapon, &s_player.weapon, 0, (CVector3){0.0f, 0.0f, 0.0f}, style);
}

/** One swing of each claw: its swipe and its screech. */
static void swings(void) {
    clip(RAPTOR_SWIPE);
    clip(RAPTOR_SCREECH);
    clip(MITE_SWIPE);
    clip(MITE_SCREECH);
}

static void original(void) {
    fresh("1");
    swings();
    Test_Check(s_played == 4 && s_cues[1] == RAPTOR_SCREECH && s_cues[3] == MITE_SCREECH, "every swing screeches");
    Test_Check(!MeleeVocals_TakesPackAttack(&s_player), "and a pack fighter speaks");
    MeleeVocals_Hit(&s_player);
    Test_Check(s_played == 4 && s_voiced == 0, "a hit adds nothing");
}

static void off(void) {
    fresh("2");
    swings();
    Test_Check(s_played == 2 && s_cues[0] == RAPTOR_SWIPE && s_cues[1] == MITE_SWIPE, "the swipes alone are heard");
    Test_Check(MeleeVocals_TakesPackAttack(&s_player), "a pack fighter is silent");
    MeleeVocals_Hit(&s_player);
    Test_Check(s_played == 2 && s_voiced == 0, "also when it hits");
    s_player.selectedWeapon = RIFLE;
    Test_Check(!MeleeVocals_TakesPackAttack(&s_player), "a shot is no melee attack");
}

static void combat(void) {
    fresh("0");
    clip(RAPTOR_SWIPE);
    clip(RAPTOR_SCREECH);
    Test_Check(MeleeVocals_TakesPackAttack(&s_player), "the pack line waits too");
    Test_Check(s_played == 1 && s_cues[0] == RAPTOR_SWIPE, "a swing alone is a swipe");
    MeleeVocals_Step(0.1f);
    MeleeVocals_Hit(&s_player);
    Test_Check(s_played == 2 && s_cues[1] == RAPTOR_SCREECH && s_voiced == 1, "its hit brings the screech");
    MeleeVocals_Hit(&s_player);
    Test_Check(s_played == 2 && s_voiced == 1, "once");

    fresh("0");
    MeleeVocals_Hit(&s_player);
    MeleeVocals_Step(0.1f);
    clip(MITE_SCREECH);
    Test_Check(s_played == 1 && s_cues[0] == MITE_SCREECH, "a screech behind its hit plays at once");
    clip(MITE_SCREECH);
    Test_Check(s_played == 1, "one hit lets one screech pass");

    fresh("0");
    clip(RAPTOR_SCREECH);
    MeleeVocals_Step(1.0f);
    MeleeVocals_Hit(&s_player);
    Test_Check(s_played == 0, "a later hit is not that of a swing that missed");
    MeleeVocals_Step(1.0f);
    clip(RAPTOR_SCREECH);
    Test_Check(s_played == 0, "and an old hit lets no screech pass");

    fresh("0");
    clip(RAPTOR_SCREECH);
    s_player.selectedWeapon = RIFLE;
    MeleeVocals_Hit(&s_player);
    Test_Check(s_played == 0, "the hit of a shot is not that of a claw");

    fresh("0");
    clip(RAPTOR_SCREECH);
    MeleeVocals_Reset();
    MeleeVocals_Hit(&s_player);
    MeleeVocals_Reset();
    clip(RAPTOR_SCREECH);
    Test_Check(s_played == 0, "a round start forgets the screech and the hit");
}

static void cries_at_sight(void) {
    static Shared_PlayerSettingsRecord record;
    fresh("0");
    s_player.record = &record;
    record.look = 0;
    Test_Check(MeleeVocals_CriesAtSight(&s_player), "a raptor cries at a sight");
    MeleeVocals_Cry(&s_player);
    s_player.selectedWeapon = WEAPON_MELEE_MITE_BITE;
    MeleeVocals_Cry(&s_player);
    Test_Check(s_played == 2 && s_cues[0] == RAPTOR_SCREECH && s_cues[1] == MITE_SCREECH && s_voiced == 0,
               "each claw with its screech");
    s_player.selectedWeapon = WEAPON_MELEE_WARHAMMER;
    Test_Check(!MeleeVocals_CriesAtSight(&s_player), "a hammer of a base fighter has no cry");
    record.look = 1;
    Test_Check(MeleeVocals_CriesAtSight(&s_player), "a pack fighter in melee has its voice");
    MeleeVocals_Cry(&s_player);
    Test_Check(s_played == 2 && s_voiced == 1, "its attack line");
    s_player.selectedWeapon = RIFLE;
    Test_Check(!MeleeVocals_CriesAtSight(&s_player), "a gun is no melee attack");
    static const char *const others[] = {"1", "2"};
    for (size_t i = 0; i < sizeof others / sizeof others[0]; ++i) {
        fresh(others[i]);
        s_player.record = &record;
        Test_Check(!MeleeVocals_CriesAtSight(&s_player), "ORIGINAL and OFF cry at no sight");
    }
}

int main(void) {
    s_cvars = motech_cvar_registry_create();
    Test_Check(s_cvars != nullptr && Sys_CvarsRegister(s_cvars) == MOTECH_OK, "the cvar table registers");
    Test_Check(strcmp(Sys_CvarText(s_cvars, "g_meleeBattleCries"), "0") == 0, "combat is the default");
    original();
    off();
    combat();
    cries_at_sight();
    motech_cvar_registry_destroy(s_cvars);
    puts("melee_vocals: ok");
    return 0;
}
