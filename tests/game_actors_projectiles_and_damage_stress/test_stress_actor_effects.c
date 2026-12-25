/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Player queries, ammunition capacity, turning, weapon shake and effect helpers with 0 to 4
 * players, extreme integers, non-finite floats and odd tick rates. Runs the real game library. */
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/STATERECAT10.H"
#include "COMMON/VECTOR4F.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "SYSTEM/TIMED_EFFECT_AND_ITEM_MENU_VIEWS.H"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <string.h>

extern void *Playerai_FindNearestPlayer(void *pool, CVector3 point);
extern void *Playerai_FindNearestLivePlayer(CPlayerPool *pool, CVector3 point, void *excluded);
extern void *Playerai_GetPlayerByIndex(void *pool, u32 index);
extern void *Playerai_FindPlayerByController(char *pool, void *controller);
extern int Player_GetAmmoCapacity(SharedPlayer *player, int slot);
extern s32 Player_GetMaxHealth(void *player);
extern int Playerai_IsHealthBelowThreshold(SharedPlayer *player, s32 unused);
extern void Barrel_ApplyClampedTurn(void *actor, void *state, f32 limit, f32 turn);
extern f32 Barrel_GetSignedAngleToPoint(void *actor, CVector3 point);
extern u32 Weapon_UpdateShakeAxis(CShakeAxis *state);
extern void Player_AddImpulse(void *player, f32 amount);
extern void Fx_SetAnimatorScript(void *animator, f32 *script);
extern void Fx_ApplyEffectContribution(EffectContribution *contribution);
extern void Fx_UpdateNodeFractions(void *ribbon);
extern void Fx_UpdateChildTransform(ItemMenuRenderNode *ribbon, RibbonSegment *segment);
extern void Fx_AppendAttachedTransform(void *owner, void *ribbon, void *particle, void *matrix);
extern void *Fx_FindAttachedEffect(RibbonWorld *world, void *particle, s32 context);
extern void Fx_DrawEffectPasses(void *world, void *camera);
extern void Fx_UpdateAttachedEffects(RibbonWorld *world);
extern void Fx_DetachEffectObject(ItemMenuRenderNode *ribbon);
extern void Fx_UpdateTimedCallbacks(void *world);
extern void Hud_InitializeWorldActorPools(RibbonWorld *world);
extern struct Particle *Fx_SpawnImpactMark(RibbonWorld *world, CVector3 position, CVector3 normal,
                                           s32 surface, void *owner);

enum { PLAYERS = 4 };

static SharedPlayer players[PLAYERS];
static CPlayerPool pool;

static void seat(int count) {
    memset(players, 0, sizeof players);
    memset(&pool, 0, sizeof pool);
    for (int i = 0; i < count; ++i) {
        players[i].health = 1;
        players[i].actor.position0.x = (float)(i * 10);
        players[i].next = i + 1 < count ? (void *)&players[i + 1] : 0;
    }
    pool.m_ActiveList.head = count ? (void *)&players[0] : 0;
    pool.m_ActiveList.count = count;
}

static void test_player_queries(void) {
    const CVector3 origin = {0.0f, 0.0f, 0.0f};
    const float hostile[] = {NAN, INFINITY, -INFINITY, FLT_MAX};
    const int counts[] = {0, 1, PLAYERS};

    for (int c = 0; c < 3; ++c) {
        const int count = counts[c];
        seat(count);
        void *first = count ? &players[0] : 0;
        Test_Check(Playerai_FindNearestPlayer(&pool, origin) == first,
                   "the nearest of zero, one and four");
        Test_Check(Playerai_FindNearestLivePlayer(&pool, origin, 0) == first,
                   "the nearest live one");
        for (int i = 0; i < count; ++i)
            Test_Check(Playerai_GetPlayerByIndex(&pool, (u32)i) == &players[i],
                       "a player by index");
        Test_Check(Playerai_GetPlayerByIndex(&pool, (u32)count) == 0, "one past the last");
        Test_Check(Playerai_GetPlayerByIndex(&pool, (u32)INT_MIN) == 0 &&
                       Playerai_GetPlayerByIndex(&pool, UINT_MAX) == 0,
                   "an index from a negative number");
        for (int h = 0; h < 4; ++h) {
            const CVector3 point = {hostile[h], 0.0f, 0.0f};
            Test_Check(Playerai_FindNearestPlayer(&pool, point) == 0 &&
                           Playerai_FindNearestLivePlayer(&pool, point, 0) == 0,
                       "a point that is nowhere is near nobody");
        }
    }

    seat(PLAYERS);
    Test_Check(Playerai_FindNearestLivePlayer(&pool, origin, &players[0]) == &players[1],
               "the excluded one");
    for (int i = 0; i < PLAYERS; ++i)
        players[i].health = 0;
    Test_Check(Playerai_FindNearestLivePlayer(&pool, origin, 0) == 0, "nobody alive");
    players[2].health = INT_MIN;
    Test_Check(Playerai_FindNearestLivePlayer(&pool, origin, 0) == &players[2],
               "any health but zero is alive");
    players[3].controller = (void *)&pool;
    Test_Check(Playerai_FindPlayerByController((char *)&pool, &pool) == &players[3],
               "a player by controller");
    Test_Check(Playerai_FindPlayerByController((char *)&pool, &players) == 0,
               "an unknown controller");
}

static void test_capacity_and_health(void) {
    static struct Character character;
    static ActorHealthDefinition body;
    static Shared_PlayerSettingsRecord record;

    seat(1);
    SharedPlayer *player = &players[0];
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);

    player->actor.definition = (void *)&character;
    for (int slot = 0; slot < AMMO_CLASS_COUNT; ++slot) {
        character.caps[slot] = slot % 2 ? INT_MAX : INT_MIN;
        Test_Check(Player_GetAmmoCapacity(player, slot) == character.caps[slot],
                   "a capacity is read as stored");
    }
    Test_Check(Player_GetAmmoCapacity(player, -1) == 0, "the empty slot holds nothing");

    g_gameSettings.controllerMode = 1;
    for (int seat_index = 0; seat_index < PLAYERS; ++seat_index) {
        g_localPlayerProfiles[seat_index].bonus0 = 255;
        g_localPlayerProfiles[seat_index].bonus1 = 1;
        g_localPlayerProfiles[seat_index].bonus2 = 2;
        g_localPlayerProfiles[seat_index].progress = seat_index * 256;
        player->playerIndex = seat_index;
        player->computerControlled = 0;
        const int bonus[AMMO_CLASS_COUNT] = {255, 1, 2};
        for (int slot = 0; slot < AMMO_CLASS_COUNT; ++slot)
            Test_Check(Player_GetAmmoCapacity(player, slot) ==
                           g_baseAmmoCapacities[slot] + bonus[slot],
                       "a person adds the profile bonus to the first three classes");
        player->computerControlled = 1;
        for (int slot = 0; slot < AMMO_CLASS_COUNT; ++slot)
            Test_Check(Player_GetAmmoCapacity(player, slot) == g_baseAmmoCapacities[slot],
                       "a bot has no bonus");
    }

    player->actor.definition = (void *)&body;
    player->record = (void *)&record;
    player->computerControlled = 0;
    player->playerIndex = 3;
    body.health = 100;
    Test_Check(Player_GetMaxHealth(player) == 25600 + 768,
               "definition health and profile progress");
    player->computerControlled = 1;
    Test_Check(Player_GetMaxHealth(player) == 25600, "a bot has the definition health");
    body.health = 0;
    Test_Check(Player_GetMaxHealth(player) == 0, "no health");
    body.health = INT_MAX >> 8;
    Test_Check(Player_GetMaxHealth(player) == (INT_MAX >> 8) * 256, "the largest health that fits");

    body.health = 100;
    g_gameSettings.counters.enabled = 1;
    record.controlMode = 1;
    const struct {
        s8 character;
        s32 health;
    } rows[] = {{11, 0x19000}, {12, 0x19000}, {13, 76800},  {14, 76800},
                {10, 25600},   {15, 25600},   {-128, 25600}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        record.character = rows[i].character;
        Test_Check(Player_GetMaxHealth(player) == rows[i].health,
                   "a stage opponent has the health of its kind");
    }

    const s32 health[] = {INT_MIN, -1, 0, 25599, 25600, INT_MAX};
    for (int i = 0; i < 6; ++i) {
        player->health = health[i];
        Test_Check(Playerai_IsHealthBelowThreshold(player, INT_MIN) == (i < 4),
                   "the low health boundary");
    }
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
}

static int near(float value, float expected) {
    return fabsf(value - expected) < 0.02f;
}

static void test_turning(void) {
    static LevelActor actor;
    const float rates[] = {1.0f, 37.0f, 984.0f};

    for (int r = 0; r < 3; ++r) {
        const float step = 30.0f / rates[r];
        g_frameElapsedTime = step;
        const float limit = 0.02f;
        const float turns[] = {0.5f, -0.5f, 0.001f, -0.001f, 0.0f};
        for (int i = 0; i < 5; ++i) {
            const float bounded = fmaxf(-limit, fminf(limit, turns[i]));
            float expected = bounded * step;
            if (fabsf(expected) > fabsf(turns[i]))
                expected = turns[i];
            memset(&actor, 0, sizeof actor);
            Barrel_ApplyClampedTurn(&actor, 0, limit, turns[i]);
            Test_Check(near(actor.yaw, expected),
                       "a turn is limited by rate and never passes its goal");
        }
        memset(&actor, 0, sizeof actor);
        Barrel_ApplyClampedTurn(&actor, 0, NAN, 0.25f);
        Test_Check(isfinite(actor.yaw) && fabsf(actor.yaw) <= 0.25f,
                   "a limit that is not a number does not spread");
    }
    g_frameElapsedTime = 1.0f;
}

static void test_aim_angle(void) {
    static LevelActor actor;
    const float half = 1.5707964f;
    memset(&actor, 0, sizeof actor);

    Test_Check(Barrel_GetSignedAngleToPoint(&actor, (CVector3){0.0f, NAN, 0.0f}) == 0.0f,
               "height is ignored");
    Test_Check(Barrel_GetSignedAngleToPoint(&actor, (CVector3){1e-45f, 0.0f, -1e-45f}) == 0.0f,
               "a subnormal offset is the same place");
    Test_Check(near(Barrel_GetSignedAngleToPoint(&actor, (CVector3){0.0f, 0.0f, -1.0f}), 0.0f),
               "ahead");
    Test_Check(
        near(fabsf(Barrel_GetSignedAngleToPoint(&actor, (CVector3){0.0f, 0.0f, 1.0f})), 2 * half),
        "behind");
    Test_Check(near(Barrel_GetSignedAngleToPoint(&actor, (CVector3){-1.0f, 0.0f, 0.0f}), half),
               "one side");
    Test_Check(near(Barrel_GetSignedAngleToPoint(&actor, (CVector3){1.0f, 0.0f, 0.0f}), -half),
               "the other");
    const float far_off[] = {1e30f, -1e30f, FLT_MAX, -FLT_MAX};
    for (int i = 0; i < 4; ++i) {
        const float angle =
            Barrel_GetSignedAngleToPoint(&actor, (CVector3){far_off[i], 0.0f, 0.0f});
        Test_Check(isfinite(angle) && near(fabsf(angle), half),
                   "a point too far to square is still finite");
    }
}

static void test_shake_and_impulse(void) {
    const float rates[] = {1.0f, 37.0f, 984.0f};

    for (int r = 0; r < 3; ++r) {
        g_frameElapsedTime = 30.0f / rates[r];
        for (int mode = 0; mode < 2; ++mode) {
            CShakeAxis axis = {mode, 10.0f, 0.0f, 0.0f, 0.0f};
            u32 done = Weapon_UpdateShakeAxis(&axis);
            /* The kick is 20 and one frame takes 6 a unit of time from it, so a frame of one second
             * ends it. */
            const int outlasts_a_frame = 6.0f * g_frameElapsedTime < 20.0f;
            Test_Check(outlasts_a_frame ? !done && axis.m_Amp > 0.0f : done && axis.m_Amp == 0.0f,
                       "a kick shakes unless one frame is longer than it");
            for (int i = 0; i < 10000 && !done; ++i)
                done = Weapon_UpdateShakeAxis(&axis);
            Test_Check(done && axis.m_Amp == 0.0f && axis.value < 10.0f,
                       "and settles at every tick rate");
        }
    }
    g_frameElapsedTime = 1.0f;
    CShakeAxis idle = {INT_MIN, 0.0f, 0.0f, 0.0f, NAN};
    Test_Check(Weapon_UpdateShakeAxis(&idle) && idle.m_Angle == 90.0f,
               "a still axis takes its first angle");

    seat(1);
    Player_AddImpulse(&players[0], 2.0f);
    Test_Check(players[0].timeScaleCountdown == 30.0f && (players[0].fxFlags & 0x2000U),
               "an impulse adds time");
    Player_AddImpulse(&players[0], -2.0f);
    Test_Check(players[0].timeScaleCountdown == 0.0f, "a negative impulse takes it back");
    Player_AddImpulse(&players[0], INFINITY);
    Test_Check(isinf(players[0].timeScaleCountdown), "no limit is applied");
}

static void test_effect_inputs(void) {
    static RibbonWorld world;
    static ItemMenuRenderNode ribbon;
    static RibbonSegment segments[PLAYERS];
    static f32 script[1];
    static int thing;
    Animator animator;

    memset(&animator, 0xA5, sizeof animator);
    Fx_SetAnimatorScript(0, script);
    Fx_SetAnimatorScript(&animator, script);
    Test_Check(animator.mode == 0 && animator.loop == script && animator.script == script,
               "a script is set");

    EffectContribution add;
    memset(&add, 0, sizeof add);
    add.x = add.y = add.z = 7.0f;
    Fx_ApplyEffectContribution(0);
    Fx_ApplyEffectContribution(&add);
    Test_Check(g_menuModelFillColor[0] == 0.0f && g_menuModelFillColor[2] == 0.0f,
               "no weight, no colour");
    add.weight = 1e-45f;
    Fx_ApplyEffectContribution(&add);
    Test_Check(g_menuModelFillColor[0] == 7.0f, "the smallest weight still colours");

    Fx_UpdateNodeFractions(0);
    memset(&ribbon, 0, sizeof ribbon);
    ribbon.vertices = &segments[0];
    for (int i = 0; i < PLAYERS; ++i) {
        segments[i].next = i + 1 < PLAYERS ? &segments[i + 1] : 0;
        segments[i].segmentLength = 2.0f;
        segments[i].phase = -5.0f;
    }
    const float none[] = {0.0f, -1.0f, NAN, -INFINITY};
    for (int i = 0; i < 4; ++i) {
        ribbon.length = none[i];
        Fx_UpdateNodeFractions(&ribbon);
        Test_Check(segments[0].phase == -5.0f && segments[3].phase == -5.0f,
                   "no length, no fractions");
    }
    ribbon.length = 8.0f;
    Fx_UpdateNodeFractions(&ribbon);
    for (int i = 0; i < PLAYERS; ++i)
        Test_Check(segments[i].phase == 0.25f * (float)i, "fractions follow the way");

    Fx_UpdateChildTransform(0, &segments[0]);
    Fx_UpdateChildTransform(&ribbon, &segments[0]);
    ribbon.node = &thing;
    Fx_UpdateChildTransform(&ribbon, 0);
    Fx_AppendAttachedTransform(&world, 0, &thing, &thing);
    Fx_AppendAttachedTransform(&world, &ribbon, 0, &thing);
    Fx_AppendAttachedTransform(&world, &ribbon, &thing, 0);
    Fx_DetachEffectObject(0);
    Fx_UpdateAttachedEffects(0);
    Fx_DrawEffectPasses(0, 0);
    Fx_UpdateTimedCallbacks(0);
    Test_Check(Fx_FindAttachedEffect(0, &thing, INT_MIN) == 0, "no world holds nothing");

    memset(&world, 0, sizeof world);
    Hud_InitializeWorldActorPools(&world);
    Test_Check(Fx_FindAttachedEffect(&world, 0, INT_MAX) == 0, "an empty world holds nothing");
    Fx_DrawEffectPasses(&world, 0);
    Fx_UpdateAttachedEffects(&world);

    const CVector3 at = {0.0f, 0.0f, 0.0f};
    const CVector3 up = {0.0f, 1.0f, 0.0f};
    g_particleQuadDisplayListState = 0;
    Test_Check(Fx_SpawnImpactMark(&world, at, up, INT_MIN, &thing) == 0 &&
                   Fx_SpawnImpactMark(&world, at, up, INT_MAX, &thing) == 0,
               "a surface far off the list is refused");
    Test_Check(g_particleQuadDisplayListState == 0, "and uses nothing");
}

static int calls;

static void count_call(void *timer) {
    (void)timer;
    ++calls;
}

static void test_timers(void) {
    static RibbonWorld world;
    const float rates[] = {1.0f, 37.0f, 984.0f};
    const float intervals[] = {1.0f, 0.0f, -1.0f, 1e-45f};

    for (int r = 0; r < 3; ++r) {
        for (int i = 0; i < 4; ++i) {
            memset(&world, 0, sizeof world);
            Hud_InitializeWorldActorPools(&world);
            g_frameElapsedTime = 30.0f / rates[r];
            calls = 0;
            Fx_AddTimedCallback(&world, count_call, 0, 3, intervals[i]);
            for (int frame = 0; frame < 200; ++frame)
                Fx_UpdateTimedCallbacks(&world);
            Test_Check(calls == 3 && world.timerLists.inactive.head == 0,
                       "a timer runs its count at every tick rate");
        }
    }
    g_frameElapsedTime = 1.0f;
}

int main(void) {
    test_player_queries();
    test_capacity_and_health();
    test_turning();
    test_aim_angle();
    test_shake_and_impulse();
    test_effect_inputs();
    test_timers();
    puts("stress_actor_effects: ok");
    return 0;
}
