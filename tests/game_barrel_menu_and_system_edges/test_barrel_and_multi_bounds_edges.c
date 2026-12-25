/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The aim helpers hold at coincident points, empty lists and any step rate, and the arena, medal,
 * game over and name entry helpers refuse an index outside their tables. The real game library
 * runs. */
#include "COMMON/FIELD_VEC_B0.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "ENGINE/INSTANCE/GOBJINST_GETACTOROFFSETPOSITIONANDMODEL.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "MULTI/SETUP_SETUPNAMESPINNER.H"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <limits.h>
#include <math.h>
#include <string.h>

extern f32 Barrel_GetSignedAngleToPoint(void *actor, CVector3 point);
extern void Barrel_ApplyClampedTurn(void *actor, void *state, f32 turnLimit, f32 desiredTurn);
extern s32 Barrel_GetFacingSide(LevelActor *self, void *unused, LevelActor *target, f32 cone);
extern s32 Cbarrel_IsTargetInViewCone(LevelActor *viewer, LevelActor *target, f32 range, f32 across,
                                      f32 up);
extern LevelActor *Cbarrel_SelectCombatTarget(LevelActor *actor, struct Dest *tracker,
                                              s32 lineOfSight, s32 combat);
extern void Cbarrel_ResolveTrackGoal(LevelActor *actor, struct Dest *tracker, CTargetInfo *out);
extern s32 Cbarrel_SelectWeightedAnimation(void *owner, s32 unused, struct IntPair *table,
                                           s32 flags);
extern f32 Gobjinst_GetActorRadius(LevelActor *actor);
extern void Lists_ClearWeightedTable(WeightedTable *table);
extern s32 Lists_AppendWeightedEntry(WeightedTable *table, s16 value, s16 weight);
extern s16 Lists_ChooseWeightedTableEntry(WeightedTable *table);
extern int ScenarioSetup_GetCategoryEntryCount(int index);
extern int ScenarioSetup_CategoryToList(int category);
extern s32 ScenarioSetup_ResolveArenaFromSelection(s32 gameMode, s32 arenaSelection);
extern s32 Achieve_MatchQualifies(void);
extern void Frontend_AwardMatchAchievements(s32 player, s32 *awarded);
extern s32 Multi_CompleteGameOverDelay(void *menu, void *list);
extern void Multi_DecreaseGameOverTimer(void *entry, void *menu, void *list);
extern s32 Setup_AppendNameCharacter(MenuBuildEntry *entry, struct MenuRules *rules);
extern void Setup_SetupNameSpinner(MenuBuildState *menu);
extern s32 Setup_UpdateNameCursor(void *unused, MenuBuildState *menu);

static const f32 PI = 3.141593f;
static const f32 RATES[] = {1.0f, 37.0f, 60.0f, 984.0f};

/* A definition is a pack record: its kind, then the sizes, here all zero. */
typedef union {
    s32 words[128];
    struct ActorDefinitionFlagsView header;
} Definition;

static Definition character, thinker;

static bool close_to(f32 value, f32 expected) {
    return fabsf(value - expected) < 0.01f;
}

static void place(SharedPlayer *player, Definition *definition, CVector3 position) {
    memset(player, 0, sizeof *player);
    player->actor.kind = 1;
    player->actor.definition = definition;
    player->actor.position0 = position;
    player->actor.rotation.w = 1.0f;
    player->actor.behavior.health = 100;
}

static void test_signed_angle(void) {
    static SharedPlayer actor;
    place(&actor, &character, (CVector3){5.0f, 6.0f, 7.0f});
    void *self = &actor;

    Test_Check(Barrel_GetSignedAngleToPoint(self, (CVector3){5.0f, 6.0f, 7.0f}) == 0.0f,
               "a coincident point is ahead");
    Test_Check(Barrel_GetSignedAngleToPoint(self, (CVector3){5.0f, 900.0f, 7.0f}) == 0.0f,
               "height adds no angle");
    Test_Check(close_to(Barrel_GetSignedAngleToPoint(self, (CVector3){5.0f, 6.0f, -93.0f}), 0.0f),
               "ahead at yaw 0");
    Test_Check(
        close_to(Barrel_GetSignedAngleToPoint(self, (CVector3){-95.0f, 6.0f, 7.0f}), PI / 2.0f),
        "one side");
    Test_Check(
        close_to(Barrel_GetSignedAngleToPoint(self, (CVector3){105.0f, 6.0f, 7.0f}), -PI / 2.0f),
        "other side");
    Test_Check(
        close_to(fabsf(Barrel_GetSignedAngleToPoint(self, (CVector3){5.0f, 6.0f, 107.0f})), PI),
        "behind");
    const f32 huge = Barrel_GetSignedAngleToPoint(self, (CVector3){1.0e30f, 0.0f, -1.0e30f});
    Test_Check(isfinite(huge) && fabsf(huge) <= PI + 0.01f,
               "a point past the squared range still answers an angle");
}

static void test_clamped_turn(void) {
    static SharedPlayer actor;
    const f32 saved = g_frameElapsedTime;

    for (size_t i = 0; i < sizeof RATES / sizeof RATES[0]; ++i) {
        g_frameElapsedTime = 60.0f / RATES[i];
        const f32 step = fminf(0.1f * g_frameElapsedTime, 0.5f);
        for (int side = -1; side <= 1; side += 2) {
            place(&actor, &character, (CVector3){0.0f, 0.0f, 0.0f});
            Barrel_ApplyClampedTurn(&actor, nullptr, 0.1f, 0.5f * (f32)side);
            Test_Check(close_to(actor.actor.yaw, step * (f32)side),
                       "a turn is rate scaled and never overshoots");
        }

        place(&actor, &character, (CVector3){0.0f, 0.0f, 0.0f});
        int steps = 0;
        while (fabsf(1.0f - actor.actor.yaw) > 0.001f && steps < 20000) {
            Barrel_ApplyClampedTurn(&actor, nullptr, 0.05f, 1.0f - actor.actor.yaw);
            Test_Check(actor.actor.yaw <= 1.001f, "the turn closes from one side");
            ++steps;
        }
        Test_Check(steps < 20000, "the turn reaches its goal at every step rate");

        place(&actor, &character, (CVector3){0.0f, 0.0f, 0.0f});
        actor.actor.yaw = 0.25f;
        Barrel_ApplyClampedTurn(&actor, nullptr, 0.1f, 0.0f);
        Test_Check(actor.actor.yaw == 0.25f, "no wanted turn keeps the yaw");
        Barrel_ApplyClampedTurn(&actor, nullptr, 0.0f, 0.5f);
        Test_Check(actor.actor.yaw == 0.25f, "a zero limit keeps the yaw");
    }
    g_frameElapsedTime = 1.0f;
    place(&actor, &character, (CVector3){0.0f, 0.0f, 0.0f});
    actor.actor.yaw = PI - 0.05f;
    Barrel_ApplyClampedTurn(&actor, nullptr, 0.2f, 0.2f);
    Test_Check(close_to(actor.actor.yaw, -PI + 0.15f), "a turn past half a circle wraps");
    g_frameElapsedTime = saved;
}

static void test_facing_side(void) {
    static SharedPlayer self, target;
    const CVector3 unit = {0.0f, 0.0f, 1.0f};
    CVector3 facing;

    place(&target, &thinker, (CVector3){0.0f, 0.0f, 0.0f});
    place(&self, &character, (CVector3){0.0f, 0.0f, 0.0f});
    Test_Check(Barrel_GetFacingSide(&self.actor, nullptr, nullptr, PI) == 0,
               "no target faces nobody");
    target.actor.behavior.result = 4299;
    Test_Check(Barrel_GetFacingSide(&self.actor, nullptr, &target.actor, PI) == 0,
               "an unarmed thinker is skipped");

    target.actor.behavior.result = 4300;
    Gobjinst_TransformVectorByActorAim(&facing, &target, unit);
    self.actor.position0 = (CVector3){facing.x * 100.0f, facing.y * 100.0f, facing.z * 100.0f};
    self.actor.yaw = atan2f(facing.x, facing.z);
    Test_Check(Barrel_GetFacingSide(&self.actor, nullptr, &target.actor, PI / 2.0f) != 0,
               "a target facing us is seen");
    Test_Check(Barrel_GetFacingSide(&self.actor, nullptr, &target.actor, 0.0f) == 0,
               "an empty cone sees nothing");
    Test_Check(Barrel_GetFacingSide(&self.actor, nullptr, &target.actor, NAN) == 0,
               "a cone that is no number sees nothing");
    self.actor.yaw += PI / 2.0f;
    Test_Check(Barrel_GetFacingSide(&self.actor, nullptr, &target.actor, PI) == 0,
               "a target square to us is skipped");
    self.actor.position0 = target.actor.position0;
    Test_Check(Barrel_GetFacingSide(&self.actor, nullptr, &target.actor, PI / 2.0f) == 0,
               "a coincident target is outside");
}

static void test_view_cone(void) {
    static SharedPlayer viewer, target;
    const CVector3 unit = {0.0f, 0.0f, 1.0f};
    CVector3 forward;

    place(&viewer, &character, (CVector3){0.0f, 0.0f, 0.0f});
    place(&target, &character, (CVector3){0.0f, 0.0f, 0.0f});
    Gobjinst_TransformVectorByActorAim(&forward, &viewer, unit);
    target.actor.position0 = (CVector3){forward.x * 100.0f, forward.y * 100.0f, forward.z * 100.0f};
    Test_Check(Cbarrel_IsTargetInViewCone(&viewer.actor, &target.actor, 200.0f, 1.0f, 1.0f) == 1,
               "ahead is in view");
    Test_Check(Cbarrel_IsTargetInViewCone(&viewer.actor, &target.actor, 99.0f, 1.0f, 1.0f) == 0,
               "past the range");
    target.actor.position0 =
        (CVector3){-target.actor.position0.x, -target.actor.position0.y, -target.actor.position0.z};
    Test_Check(Cbarrel_IsTargetInViewCone(&viewer.actor, &target.actor, 200.0f, 1.0f, 1.0f) == 0,
               "behind is not");
    target.actor.position0 = viewer.actor.position0;
    Test_Check(Cbarrel_IsTargetInViewCone(&viewer.actor, &target.actor, 0.0f, 1.0f, 1.0f) == 0,
               "a coincident target is outside a narrow cone");
}

static void test_empty_target_lists(void) {
    static SharedPlayer actor, locked;

    memset(&g_gameSession, 0, sizeof g_gameSession);
    place(&actor, &character, (CVector3){1.0f, 2.0f, 3.0f});
    place(&locked, &character, (CVector3){4.0f, 5.0f, 6.0f});
    struct Dest *tracker = &actor.actor.behavior;
    Test_Check(Cbarrel_SelectCombatTarget(&actor.actor, tracker, 0, 0) == nullptr,
               "no players gives no target");
    Test_Check(Cbarrel_SelectCombatTarget(&actor.actor, tracker, 1, 0) == nullptr,
               "with a sight test as well");
    tracker->lockedTarget = &locked.actor;
    Test_Check(Cbarrel_SelectCombatTarget(&actor.actor, tracker, 0, 0) == &locked.actor,
               "a locked target wins");
}

static void test_track_goal_without_target(void) {
    static SharedPlayer actor;
    static const int health[] = {0, 100};
    static const int kind[] = {6, 3};

    for (size_t i = 0; i < sizeof health / sizeof health[0]; ++i) {
        CTargetInfo info;
        memset(&g_world, 0, sizeof g_world);
        memset(&info, 0xFF, sizeof info);
        place(&actor, &character, (CVector3){10.0f, 0.0f, 20.0f});
        struct Dest *tracker = &actor.actor.behavior;
        tracker->health = health[i];
        tracker->kind1Slot = 1;
        tracker->positionB0 = actor.actor.position0;
        Cbarrel_ResolveTrackGoal(&actor.actor, tracker, &info);
        Test_Check(info.kind == kind[i] && info.target == nullptr,
                   "no target picks the self or home goal");
        Test_Check(close_to(info.m_XZDistFrom, Gobjinst_GetActorRadius(&actor.actor)),
                   "a goal on the actor stands one radius off");
        Test_Check(isfinite(info.m_DeltaAngle) && isfinite(info.m_DistFrom),
                   "the goal holds finite numbers");
    }
}

static void test_weighted_animation(void) {
    static SharedPlayer owner;
    struct IntPair none[] = {{-1, 7}};
    struct IntPair sentinel[] = {{0, 8}, {-1, 0}};
    struct IntPair two[] = {{1, 11}, {2, 12}, {-1, 0}};

    place(&owner, &character, (CVector3){0.0f, 0.0f, 0.0f});
    Test_Check(Cbarrel_SelectWeightedAnimation(&owner, 0, none, -1) == 7,
               "an empty table answers its first id");
    Test_Check(Cbarrel_SelectWeightedAnimation(&owner, 0, sentinel, 0) == 8,
               "a zero mask alone answers its id");
    Test_Check(Cbarrel_SelectWeightedAnimation(&owner, 0, two, 0) == 11,
               "no matching mask answers the first id");
    Test_Check(Cbarrel_SelectWeightedAnimation(&owner, 0, two, -1) == 11,
               "no loaded animation answers the first id");

    WeightedTable table;
    Lists_ClearWeightedTable(&table);
    Test_Check(Lists_ChooseWeightedTableEntry(&table) == -1, "an empty picker picks nothing");
    for (int i = 0; i < 30; ++i) {
        Test_Check(Lists_AppendWeightedEntry(&table, (s16)i, 10) == (i < 24),
                   "a picker holds 24 choices");
    }
    for (int i = 0; i < 200; ++i) {
        const s16 pick = Lists_ChooseWeightedTableEntry(&table);
        Test_Check(pick >= 0 && pick < 24, "a full picker picks a held choice");
    }
}

static void test_arena_bounds(void) {
    static const int outside[] = {INT_MIN, -1, 4, INT_MAX};

    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; ++i) {
        Test_Check(ScenarioSetup_GetCategoryEntryCount(outside[i]) == 0,
                   "an unknown list is empty");
        Test_Check(ScenarioSetup_ResolveArenaFromSelection(outside[i], 1) == 0,
                   "an unknown list has no arena");
    }
    for (int list = 0; list < 4; ++list) {
        const int count = ScenarioSetup_GetCategoryEntryCount(list);
        const int rows[] = {INT_MIN, -1, count, count + 1, INT_MAX};
        for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
            Test_Check(ScenarioSetup_ResolveArenaFromSelection(list, rows[i]) == 0,
                       "a row outside has no arena");
        }
    }
    Test_Check(ScenarioSetup_CategoryToList(INT_MIN) == 0 &&
                   ScenarioSetup_CategoryToList(INT_MAX) == 0,
               "an unknown category takes the first list");
}

static void test_match_counts(void) {
    static const s8 counts[] = {SCHAR_MIN, -1, 0};
    static const s32 seats[] = {INT_MIN, -1, 4, INT_MAX};

    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; ++i) {
        g_gameSettings.laps = counts[i];
        g_gameSettings.players = counts[i];
        Test_Check(Achieve_MatchQualifies() == 0, "a match of no size earns nothing");
    }
    g_gameSettings.laps = SCHAR_MAX;
    g_gameSettings.players = SCHAR_MAX;
    Test_Check(Achieve_MatchQualifies() == 0, "a huge match with no player earns nothing");
    Frontend_AwardMatchAchievements(0, nullptr);
    for (size_t i = 0; i < sizeof seats / sizeof seats[0]; ++i) {
        s32 awarded[2] = {5, 5};
        Frontend_AwardMatchAchievements(seats[i], awarded);
        Test_Check(awarded[0] == -1 && awarded[1] == -1, "a seat outside the match gets no medal");
    }
}

static void test_game_over_timer(void) {
    const f32 saved = g_frameElapsedTime;

    for (size_t i = 0; i < sizeof RATES / sizeof RATES[0]; ++i) {
        g_frameElapsedTime = 60.0f / RATES[i];
        g_gameSettings.counters.m_GameOverTimer = 90.0f;
        Test_Check(Multi_CompleteGameOverDelay(nullptr, nullptr) == 0,
                   "a running delay is not complete");
        int ticks = 0;
        while (g_gameSettings.counters.m_GameOverTimer > 0.0f && ticks < 20000) {
            Multi_DecreaseGameOverTimer(nullptr, nullptr, nullptr);
            ++ticks;
        }
        Test_Check(g_gameSettings.counters.m_GameOverTimer == 0.0f, "the delay stops at zero");
        Test_Check(abs(ticks - (int)ceilf(90.0f / g_frameElapsedTime)) <= 1,
                   "the delay lasts the same at every rate");
    }
    g_frameElapsedTime = saved;
}

static void test_name_entry_seats(void) {
    /* The pool starts two records in, so a seat before it and one past the four spinners are real
     * records. */
    static SharedPlayer records[8];
    static NameSlotModel model;
    static const int outside[] = {1, 6, 7};
    static char letter = 'A';
    static char *letters = &letter;
    MenuBuildEntry entry = {0};
    MenuBuildState menu = {0};
    struct MenuRules rules = {0};

    memset(&g_gameSession, 0, sizeof g_gameSession);
    g_gameSession.menu[0].m_Players = &records[2];
    entry.resource = (intptr_t)&letters;
    menu.entries = (MenuBuildEntry *)&model;
    menu.selected = 1;

    Test_Check(Setup_AppendNameCharacter(nullptr, &rules) == 0, "no key appends nothing");
    Test_Check(Setup_AppendNameCharacter(&entry, nullptr) == 0, "no owner appends nothing");
    Setup_SetupNameSpinner(nullptr);
    Test_Check(Setup_UpdateNameCursor(nullptr, nullptr) == 0, "no menu moves no cursor");

    memset(g_multiplayerNameEntryStates, 0, sizeof g_multiplayerNameEntryStates);
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; ++i) {
        struct NameSpinnerEntry before[4];
        memcpy(before, g_multiplayerNameEntryStates, sizeof before);
        rules.player = &records[outside[i]];
        menu.selectionPlayer = &records[outside[i]];
        (void)Setup_AppendNameCharacter(&entry, &rules);
        Setup_SetupNameSpinner(&menu);
        (void)Setup_UpdateNameCursor(nullptr, &menu);
        for (int seat = 0; seat < 4; ++seat) {
            const struct NameSpinnerEntry *now = &g_multiplayerNameEntryStates[seat];
            Test_Check(now->value == before[seat].value && now->count == before[seat].count &&
                           now->timer == before[seat].timer &&
                           memcmp(now->text, before[seat].text, sizeof now->text) == 0,
                       "a seat outside has no spinner");
        }
    }

    rules.player = &records[5];
    for (int i = 0; i < 12; ++i) {
        (void)Setup_AppendNameCharacter(&entry, &rules);
    }
    Test_Check(g_multiplayerNameEntryStates[3].count == 8 &&
                   g_multiplayerNameEntryStates[3].value == 8 &&
                   strcmp((const char *)g_multiplayerNameEntryStates[3].text, "AAAAAAAA") == 0,
               "the last seat takes eight characters and no more");
    g_multiplayerNameEntryStates[3].count = INT_MAX;
    g_multiplayerNameEntryStates[3].value = -1;
    (void)Setup_AppendNameCharacter(&entry, &rules);
    Test_Check(g_multiplayerNameEntryStates[3].count == INT_MAX &&
                   g_multiplayerNameEntryStates[3].value == -1,
               "a damaged spinner is left alone");
    g_gameSession.menu[0].m_Players = nullptr;
}

int main(void) {
    Com_RngReseed(7);
    thinker.words[0] = 1;
    character.words[0] = 11;
    test_signed_angle();
    test_clamped_turn();
    test_facing_side();
    test_view_cone();
    test_empty_target_lists();
    test_track_goal_without_target();
    test_weighted_animation();
    test_arena_bounds();
    test_match_counts();
    test_game_over_timer();
    test_name_entry_seats();
    puts("barrel_and_multi_bounds_edges: ok");
    return 0;
}
