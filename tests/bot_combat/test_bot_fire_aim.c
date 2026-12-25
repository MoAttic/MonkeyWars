/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A player with a view fires along the rotation the aim code keeps, a player without one along its own body, and the
 * thrown weapon counts down in the weapon's state. The real function runs, the spawn is recorded here. */
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <string.h>

int Runner_BotPilot(void) { return 0; }

extern void Playerai_DispatchWeaponFireEffect(SharedPlayer *player, s32 effect);

enum { ORDINARY_EFFECT = 500, THROWN_EFFECT = 1044, RUNNING = 5, WEAPONS = 22 };

Shared_World g_world;
GameSession g_gameSession;
WeaponRecord *g_weaponInfoByType[WEAPONS];
int g_playerCountedShots[8];
float g_playerWeaponFire1004Duration, g_playerWeaponFireFA0Duration, g_playerWeaponFire1130Duration, g_playerWeaponFire1135Duration;
float g_playerWeaponFire1144Duration, g_playerWeaponFire5E5EDuration, g_playerWeaponFire5E5ADuration, g_playerWeaponFireDefaultDuration;

static const CQuatern body = {0.0f, 1.0f, 0.0f, 0.0f};
static CQuatern fired;
static void *owner;
static int spawns;

CQuatern Gobjinst_BuildActorAimQuaternion(void *actor) { (void)actor; return body; }
void *Playerai_GetWeaponFireMode(SharedPlayer *player, s32 weapon) { (void)player; (void)weapon; return 0; }
void Player_GetPlayerViewTranslation(void *player, f32 *origin) { (void)player; origin[0] = origin[1] = origin[2] = 0.0f; }
int use_hd_weapon_models(int players) { (void)players; return 1; }
int use_hd_actor_weapon_models(int computer, int players) { (void)computer; (void)players; return 1; }
s32 Particle_SpawnEffectGroup(EffectSystem *sys, LevelActor *source, LevelActor *effectOwner, s32 *refCount, void *followTarget, s32 kind,
                              CVector3 inheritedVelocity, CQuatern rotation, CVector3 pos, CVector3 *aim, s32 requestedMode, s32 spawnFlags)
{
    (void)sys; (void)source; (void)refCount; (void)followTarget; (void)kind; (void)inheritedVelocity; (void)pos; (void)aim;
    (void)requestedMode; (void)spawnFlags;
    fired = rotation;
    owner = effectOwner;
    ++spawns;
    return 1;
}

static bool same(CQuatern a, CQuatern b) { return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w; }

int main(void)
{
    static SharedPlayer player;
    static GameplayCamera view;
    const CQuatern aim = {0.0f, 0.0f, 0.6f, 0.8f};

    player.actionState = RUNNING;
    player.animationId = 1;
    player.aimRotation = aim;
    player.weapon.behavior.fireEnabled = 1;

    Playerai_DispatchWeaponFireEffect(&player, ORDINARY_EFFECT);
    Test_Check(spawns == 1 && owner == &player, "the shot belongs to the player");
    Test_Check(same(fired, body), "a player without a view fires along its body");
    Test_Check(player.weapon.behavior.fireEnabled == 1, "an ordinary shot leaves the thrown count alone");

    player.view = &view;
    Playerai_DispatchWeaponFireEffect(&player, ORDINARY_EFFECT);
    Test_Check(same(fired, aim), "a player with a view fires where it aims");

    Playerai_DispatchWeaponFireEffect(&player, THROWN_EFFECT);
    Test_Check(player.weapon.behavior.fireEnabled == 0, "a thrown weapon is out until it returns");
    Playerai_DispatchWeaponFireEffect(&player, THROWN_EFFECT);
    Test_Check(player.weapon.behavior.fireEnabled == 0, "the count never falls below none");
    Test_Check(g_playerCountedShots[0] == 4, "every shot counts for the statistics");
    puts("bot_fire_aim: ok");
    return 0;
}
