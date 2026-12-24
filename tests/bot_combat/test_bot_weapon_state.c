/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A weapon keeps its fire mode in its own state record: the mode button turns it, the trigger reads it, and every weapon
 * switch gives the weapon actor the state table and the pose callback of the new weapon. */
#include "COMMON/AIPROFILE.H"
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_OPTIONS.H"
#include "sys/sys_engine.h"
#include "test_check.h"

#include <string.h>

extern int Defs_IsAddressInStaticRanges(uintptr_t address);
extern int Defs_IsAddressInCodeRanges(uintptr_t address);
extern ActorStateCallback Weaponai_UpdateAlternateFire;
extern s32 Weaponai_TryRequestFiringState(void *actor, void *attack);
extern void Weaponai_ApplyWeaponSwitch(void *part, void *body);
extern ActorStateCallback Weaponai_InitializeSwitchForSingleRound;
extern ActorPoseCallback Weapon_ApplyScaledSideYaw;
extern ActorPoseCallback Weapon_ApplySideDependentYaw;

enum { WEAPONS = 22, WEAPON = 3, PRIMARY = 1, ALTERNATE = 2, MODE_BUTTON = 0x4000, STATES_FROZEN = 2, OTHER_PART = 6,
    LIST_ROOM = 24, FIRST_KIND = 20000, LAST_KIND = 21000 };

static SharedPlayer player;
static AiController brain;
static Shared_PlayerSettingsRecord settings;

/** Gives the test a bot with full ammunition that holds a weapon in its primary mode. The world leaves actor states alone. */
static void reset(int weapon)
{
    memset(&player, 0, sizeof player);
    memset(&brain, 0, sizeof brain);
    memset(&settings, 0, sizeof settings);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_world, 0, sizeof g_world);
    g_world.mode = STATES_FROZEN;
    player.record = &settings;
    player.aiController = &brain;
    player.computerControlled = 1;
    player.actionState = 5;
    player.selectedWeapon = player.requestedWeapon = (s16)weapon;
    for (size_t i = 0; i < sizeof player.ammo / sizeof player.ammo[0]; ++i) player.ammo[i] = 100;
    player.weapon.kind = 1;
    player.weapon.flags = 0x300000;
    player.weapon.behavior.animation = &player;
    player.weapon.behavior.fireMode = PRIMARY;
    player.weapon.behavior.fireEnabled = 1;
}

static void test_mode_button(void)
{
    struct Dest *state = &player.weapon.behavior;
    reset(WEAPON);
    Weaponai_UpdateAlternateFire(&player.weapon, state);
    Test_Check(state->fireMode == PRIMARY, "the mode stays without the button");
    player.actionFlags = MODE_BUTTON;
    Weaponai_UpdateAlternateFire(&player.weapon, state);
    Test_Check(state->fireMode == ALTERNATE, "the button turns the weapon to its alternate mode");
    Weaponai_UpdateAlternateFire(&player.weapon, state);
    Test_Check(state->fireMode == PRIMARY, "the button turns it back");
}

static void test_trigger(void)
{
    struct Dest *state = &player.weapon.behavior;
    reset(WEAPON);
    Test_Check(Weaponai_TryRequestFiringState(&player.weapon, state) == 0, "a bot that asks for no shot fires none");
    brain.fireRequested = 1;
    state->busy = 5;
    Test_Check(Weaponai_TryRequestFiringState(&player.weapon, state) == 1, "the trigger fires the primary mode");
    Test_Check(state->busy == 0, "a primary shot starts from a ready weapon");
    Test_Check(brain.fireRequested == 0, "one request fires once");
    brain.fireRequested = 1;
    state->fireMode = ALTERNATE;
    Test_Check(Weaponai_TryRequestFiringState(&player.weapon, state) == 2, "the trigger fires the alternate mode");
}

static void test_switch(void)
{
    int poses = 0;
    for (int weapon = 0; weapon < WEAPONS; ++weapon) {
        const WeaponRecord *record = g_weaponInfoByType[weapon];
        reset(weapon);
        player.selectedWeapon = -1;
        Weaponai_ApplyWeaponSwitch(&player.weapon, &player.weapon.behavior);
        Test_Check(player.selectedWeapon == weapon && player.weapon.behavior.table == record->states, "the weapon and its states");
        Test_Check(player.weapon.behavior.updateAngle == record->update, "a switch brings the pose callback of the weapon");
        reset(weapon);
        player.selectedWeapon = -1;
        Weaponai_InitializeSwitchForSingleRound(&player.weapon, &player.weapon.behavior);
        Test_Check(player.weapon.behavior.updateAngle == record->update, "a round start brings the pose callback too");
        poses += record->update != 0;
    }
    Test_Check(poses > 0, "some weapons have a pose callback");
}

/** Checks the animations of one weapon state: none, one kind, or a list of kinds and weights with an end. */
static int state_animations(const StateEntry *entry)
{
    const uintptr_t animation = (uintptr_t)entry->callback;
    const s16 (*list)[2] = entry->callback;
    int choices = 0;
    if (animation <= UINT16_MAX) return 0;
    Test_Check(Defs_IsAddressInStaticRanges(animation) && !Defs_IsAddressInCodeRanges(animation), "a list is plain data");
    while (choices < LIST_ROOM && list[choices][0] != -1) {
        Test_Check(list[choices][0] >= FIRST_KIND && list[choices][0] <= LAST_KIND, "a list names weapon animations");
        Test_Check(list[choices][1] == 10, "each choice of a list has its weight");
        ++choices;
    }
    Test_Check(choices == 4, "a list has four choices and ends");
    return 1;
}

static void test_state_animations(void)
{
    int lists = 0;
    for (int weapon = 0; weapon < WEAPONS; ++weapon) {
        const struct ActorStateTable *table = g_weaponInfoByType[weapon]->states;
        int states = 0;
        bool raises = false;
        for (; table; table = table->head.next) {
            for (const StateEntry *entry = table->entries; entry->id != -1; ++entry, ++states) {
                lists += state_animations(entry);
                raises = raises || entry->id == 0;
                Test_Check(states < 64 && entry->update != 0, "a state has a step");
            }
        }
        Test_Check(raises, "every weapon can be raised");
    }
    Test_Check(lists > 0, "some states choose from a list");
}

/** Whether a pose callback turns one part of a weapon that spins at a pitch. */
static bool turns(ActorPoseCallback *callback, int part, f32 pitch)
{
    f32 matrix[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    f32 before[4][4];
    struct Shared_PoseContext pose = {.index = part, .actor = &player.weapon};
    memcpy(before, matrix, sizeof before);
    player.weapon.behavior.pitch = pitch;
    callback(matrix, &pose);
    for (int i = 0; i < 16; ++i)
        if (matrix[i / 4][i % 4] != before[i / 4][i % 4]) return true;
    return false;
}

static void test_pose(void)
{
    ActorPoseCallback *const callbacks[] = {Weapon_ApplyScaledSideYaw, Weapon_ApplySideDependentYaw};
    reset(WEAPON);
    g_gameSession.players[0].active.count = 1;
    for (size_t i = 0; i < sizeof callbacks / sizeof callbacks[0]; ++i) {
        int turned = 0;
        for (int part = 0; part <= 2; ++part) turned += turns(callbacks[i], part, 0.5f);
        Test_Check(turned > 0, "a spinning weapon turns its moving part");
        Test_Check(!turns(callbacks[i], OTHER_PART, 0.5f), "the other parts keep their pose");
    }
}

int main(void)
{
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the options the pose reads");
    Sys_EngineBind(engine);
    test_mode_button();
    test_trigger();
    test_switch();
    test_state_animations();
    test_pose();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    puts("bot_weapon_state: ok");
    return 0;
}
