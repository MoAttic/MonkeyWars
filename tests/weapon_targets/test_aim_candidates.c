/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The lock on weapons and the assisted aim pick their target from the actors the world registered this frame: a prop never
 * locks, an actor behind the shooter is out of the cone, and the one in front is found whatever its place in the list. */
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "ENGINE/INSTANCE/GOBJINST_GETACTOROFFSETPOSITIONANDMODEL.H"
#include "GOBJINST/GASTATE_ADVANCEROOTMOTION_DATA.H"
#include "game/g_world.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern CQuatern Playerai_ComputeAimRotation(SharedPlayer *player, SharedPlayer **target, CVector3 *targetPosition);

enum { RAZOR_WIND = 1, CEREBRAL_BORE = 18, KIND_PROP = 0, KIND_CHARACTER = 11 };
enum { PROP, BEHIND, AHEAD, ACTORS };

/* A definition is a pack record: its kind, then the sizes, here all zero so an actor's height is its position. */
static union {
    struct ActorDefinitionFlagsView header;
    unsigned char bytes[512];
} prop, character;

static SharedPlayer shooter, actors[ACTORS];
static CVector3 ahead, behind;

static bool near(CVector3 a, CVector3 b)
{
    return fabsf(a.x - b.x) < 0.01f && fabsf(a.y - b.y) < 0.01f && fabsf(a.z - b.z) < 0.01f;
}

static void place(SharedPlayer *player, void *definition, CVector3 position, int health)
{
    player->actor.kind = 1;
    player->actor.definition = definition;
    player->actor.position0 = position;
    player->actor.behavior.health = health;
}

/** Puts the shooter at the origin with a prop, an actor behind it and an actor about five degrees off its aim. */
static void build_scene(int weapon)
{
    const CVector3 unit = {0.0f, 0.0f, 1.0f};
    CVector3 forward;

    memset(&shooter, 0, sizeof shooter);
    memset(actors, 0, sizeof actors);
    G_WorldFreeLists(&g_world);
    memset(&g_world, 0, sizeof g_world);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    prop.header.kind = KIND_PROP;
    character.header.kind = KIND_CHARACTER;
    place(&shooter, &character, (CVector3){0.0f, 0.0f, 0.0f}, 100);
    shooter.actor.rotation.w = 1.0f;
    shooter.selectedWeapon = (s16)weapon;

    Gobjinst_TransformVectorByActorAim(&forward, &shooter, unit);
    Test_Check(fabsf(sqrtf(forward.x * forward.x + forward.y * forward.y + forward.z * forward.z) - 1.0f) < 0.001f,
               "the shooter has an aim direction");
    ahead = (CVector3){forward.x * 500.0f + forward.z * 44.0f, forward.y * 500.0f, forward.z * 500.0f - forward.x * 44.0f};
    behind = (CVector3){-forward.x * 100.0f, -forward.y * 100.0f, -forward.z * 100.0f};
    place(&actors[PROP], &prop, ahead, 0);
    place(&actors[BEHIND], &character, behind, 100);
    place(&actors[AHEAD], &character, ahead, 100);
}

static void register_actor(SharedPlayer *player)
{
    G_WorldAddRegistered(&g_world, player);
}

static void test_lock(int weapon, const char *name)
{
    SharedPlayer *target;
    CVector3 position;

    build_scene(weapon);
    if (weapon == CEREBRAL_BORE) {
        /* The bore aims at the head, not at the feet: only the attachment position is in its cone. */
        actors[AHEAD].actor.position0 = behind;
        actors[AHEAD].actor.behavior.attachmentPosition = ahead;
        actors[BEHIND].actor.behavior.attachmentPosition = behind;
    }
    register_actor(&actors[PROP]);
    register_actor(&actors[BEHIND]);
    register_actor(&actors[AHEAD]);
    target = &shooter;
    Playerai_ComputeAimRotation(&shooter, &target, &position);
    Test_Check(target == &actors[AHEAD], name);
    Test_Check(near(position, ahead), "the aim point is the target's");

    g_world.registeredCount = 2;
    target = &shooter;
    Playerai_ComputeAimRotation(&shooter, &target, &position);
    Test_Check(target == nullptr, "an actor past the count is no candidate");

    actors[AHEAD].actor.behavior.health = 0;
    g_world.registeredCount = 3;
    target = &shooter;
    Playerai_ComputeAimRotation(&shooter, &target, &position);
    Test_Check(target == nullptr, "a dead actor does not lock");

    static const int counts[] = {0, -1};
    actors[AHEAD].actor.behavior.health = 100;
    for (size_t i = 0; i < sizeof counts / sizeof *counts; ++i) {
        g_world.registeredCount = counts[i];
        target = &shooter;
        Playerai_ComputeAimRotation(&shooter, &target, &position);
        Test_Check(target == nullptr, "an empty or negative count has no candidate");
    }
}

/* A chicken is a bare actor that wears a player's body. The words a player record would hold its view in are not its
 * own, so no shield is read from them. A player with the same view is shielded. */
static void test_chicken_is_no_player(int weapon)
{
    static union {
        SharedPlayer record;
        LevelActor actor;
    } chicken;
    static GameplayCamera shielded;
    SharedPlayer *target;
    CVector3 position;

    build_scene(weapon);
    memset(&chicken, 0, sizeof chicken);
    shielded.overlay.kind = PLAYER_OVERLAY_KILLED;
    place(&chicken.record, &character, ahead, 100);
    chicken.record.actor.behavior.attachmentPosition = ahead;
    chicken.record.view = &shielded;
    register_actor(&chicken.record);
    Playerai_ComputeAimRotation(&shooter, &target, &position);
    Test_Check(target == &chicken.record, "a chicken locks whatever lies past it");

    chicken.record.actor.flags = 0x100000;
    Playerai_ComputeAimRotation(&shooter, &target, &position);
    Test_Check(target == nullptr, "a shielded player does not lock");
}

/* The one to lock stands past the place where the list once stopped. */
static void test_lock_in_a_crowd(void)
{
    enum { PROPS = 600 };
    SharedPlayer *target = nullptr;
    CVector3 position;

    build_scene(RAZOR_WIND);
    for (int i = 0; i < PROPS; i++) {
        register_actor(&actors[PROP]);
    }
    register_actor(&actors[AHEAD]);
    Playerai_ComputeAimRotation(&shooter, &target, &position);
    Test_Check(target == &actors[AHEAD], "the actor after a crowd of props locks");
}

static void test_assisted_aim(void)
{
    const CVector3 origin = {0.0f, 0.0f, 0.0f};
    const f32 cone = 60.0f;
    CQuatern assist;

    build_scene(RAZOR_WIND);
    register_actor(&actors[PROP]);
    register_actor(&actors[BEHIND]);
    register_actor(&shooter);
    Gobjinst_BuildAssistedAimQuaternion((char *)&shooter, origin, &assist, cone);
    Test_Check(assist.x == 0.0f && assist.y == 0.0f && assist.z == 0.0f && assist.w == 1.0f,
               "no actor in the cone leaves the aim alone");

    register_actor(&actors[AHEAD]);
    Gobjinst_BuildAssistedAimQuaternion((char *)&shooter, origin, &assist, cone);
    Test_Check(fabsf(assist.y) > 0.01f && assist.w < 1.0f, "an actor in the cone turns the aim toward it");
}

int main(void)
{
    test_lock(RAZOR_WIND, "Razor Wind locks the registered actor ahead");
    test_lock(CEREBRAL_BORE, "Cerebral Bore locks the registered actor ahead");
    test_chicken_is_no_player(RAZOR_WIND);
    test_chicken_is_no_player(CEREBRAL_BORE);
    test_lock_in_a_crowd();
    test_assisted_aim();
    puts("aim_candidates: ok");
    return 0;
}
