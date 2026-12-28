/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pools the game overlay sets up for a level (lights, scene actors, effect slots, ribbon
 * timers) run dry and are set up again, and the match state takes time limits, placed object keys
 * and controller ports at their edges. */
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/RESULTS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "SYSTEM/LIST.H"
#include "input/in_actions.h"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <string.h>
#include "PORT/NET_SEAM.H"

/* The record of code/game/src/OVLGAME/CONFIRMING/CONFIRMING.c, which declares it for itself. */
typedef struct MatchRules {
    s32 mode;
    s32 fragTag;
    s32 teams;
    s32 captureTheFlag;
} MatchRules;

extern void Ovlgame_InitializeDynamicLightPool(struct CGameDynamicLight_t *lightPool);
extern void *Gdynlight_AllocateLightNode(void *intrusiveList, void *radiusDescriptor);
extern void Gdynlight_ReleaseLight(IntrusiveList *active, struct CDLight_t *light);
extern void Ovlgame_InitializeSceneEffectPool(struct CAnimPool *pool);
extern s32 Animpool_ReleaseSceneEffect(SceneActor *actor);
extern void Effect_InitEffectPool(EffectSlotPool *pool);
extern void Ovlgame_InitializeRenderDirection(RenderSettings *settings);
extern void Hud_InitializeWorldActorPools(RibbonWorld *world);
extern void Fx_AddTimedCallback(void *owner, void (*callback)(void *), void *data,
                                s32 remainingCalls, f32 interval);
extern void Fx_UpdateTimedCallbacks(void *owner);
extern void Confirming_InitMatchCounters(f32 duration, const MatchRules *rules);
extern s32 Match_InitParticleQuad(void);
extern void Match_ResetMatchControllerState(char *match);
extern void Match_ResetGameClockAndSelectSpawn(GameSession *session);
extern void Match_StartMatchTransition(GameSession *session, s32 key);
extern s32 Ovlgame_ResetControllerProfile(ControllerProfile *profile, s32 port);
extern void Scene_ResetSelectionState(char *state);
extern void Scene_SetSelection(void *storage, int selection, int mode);
/* No unit of the game defines the two constants, and nothing in the game calls the match counter
 * set up. */
float g_confirmationDialogTimeScale = 900.0f;
f32 g_confirmationDialogDefaultTimeLimit = 4500.0f;

static bool holds(IntrusiveList *list, int count) {
    int seen = 0;
    for (char *node = list->head; node != 0 && seen <= count;
         node = *(void **)(node + list->nextOffset)) {
        ++seen;
    }
    return list->count == count && seen == count;
}

static void test_light_pool(void) {
    static struct CGameDynamicLight_t pool;
    static int pattern;
    struct CDLight_t *lights[8];

    for (int pass = 0; pass < 2; ++pass) {
        memset(&pool, 0xA5, sizeof pool);
        Ovlgame_InitializeDynamicLightPool(&pool);
        Test_Check(holds(&pool.m_ActiveList, 0) && holds(&pool.m_FreeList, 8),
                   "eight lights start free");
        for (int i = 0; i < 8; ++i) {
            lights[i] = Gdynlight_AllocateLightNode(&pool, &pattern);
            Test_Check(lights[i] != 0 && lights[i]->m_ColorFade == 1.0f &&
                           lights[i]->m_bEnabled == 0,
                       "a fresh light");
            for (int j = 0; j < i; ++j)
                Test_Check(lights[i] != lights[j], "no light is handed out twice");
        }
        Test_Check(Gdynlight_AllocateLightNode(&pool, &pattern) == 0, "a ninth light is refused");
        Test_Check(holds(&pool.m_ActiveList, 8) && holds(&pool.m_FreeList, 0),
                   "a refusal changes nothing");

        /* Middle, both ends, then the rest. */
        const int order[8] = {3, 0, 7, 4, 1, 6, 2, 5};
        for (int i = 0; i < 8; ++i) {
            Gdynlight_ReleaseLight(&pool.m_ActiveList, lights[order[i]]);
            Test_Check(holds(&pool.m_ActiveList, 7 - i) && holds(&pool.m_FreeList, i + 1),
                       "a release moves one");
        }
        Test_Check(Gdynlight_AllocateLightNode(&pool, 0) == lights[5],
                   "the last light released is the next one out");
    }
}

static void test_scene_actor_pool(void) {
    struct CAnimPool *pool = &g_world.effectPool[0];
    SceneActor *actors[32];
    s32 held = 32;

    memset(pool, 0xA5, sizeof *pool);
    Ovlgame_InitializeSceneEffectPool(pool);
    Test_Check(holds(&pool->FreeList, 32) && holds(&pool->UsedList, 0),
               "thirty two scene actors start free");
    for (int i = 0; i < 32; ++i) {
        actors[i] = pool->FreeList.head;
        Test_Check(actors[i] == &pool->DynAnims[i], "they are queued in order");
        List_RemoveIntrusive(&pool->FreeList, actors[i]);
        List_AppendIntrusive(&pool->UsedList, actors[i]);
        actors[i]->ref = &held;
    }
    Test_Check(pool->FreeList.head == 0 && holds(&pool->UsedList, 32), "the pool is dry");
    for (int i = 31; i >= 0; i -= 2)
        Animpool_ReleaseSceneEffect(actors[i]);
    for (int i = 0; i < 32; i += 2)
        Animpool_ReleaseSceneEffect(actors[i]);
    Test_Check(holds(&pool->FreeList, 32) && holds(&pool->UsedList, 0) && held == 0,
               "every actor comes back once");
    Ovlgame_InitializeSceneEffectPool(pool);
    Test_Check(holds(&pool->FreeList, 32), "a second set up starts over");
}

static void test_effect_slots(void) {
    static EffectSlotPool pool;

    memset(&pool, 0xA5, sizeof pool);
    for (int pass = 0; pass < 2; ++pass) {
        Effect_InitEffectPool(&pool);
        Test_Check((void *)pool.free == &pool.slots[0] && pool.head == 0 && pool.tail == 0,
                   "all slots free, none live");
        int seen = 0;
        void *previous = 0;
        for (struct EffectSlot *slot = (void *)pool.free; slot != 0 && seen <= EFFECT_SLOTS;
             slot = (void *)slot->next) {
            Test_Check((void *)slot->prev == previous && slot->active == 3 && slot->state == 0,
                       "a linked, idle slot");
            Test_Check((void *)slot->definition == &g_defaultEffectDefinition.header,
                       "with the default definition");
            previous = slot;
            ++seen;
        }
        Test_Check(seen == EFFECT_SLOTS, "the free chain holds every slot once");
    }
    Test_Check(g_defaultEffectDefinition.header.flags == 1 &&
                   g_boundedEffectDefinition.header.flags == 0,
               "the two shared definitions");
}

static int calls;

static void count_call(void *timer) {
    (void)timer;
    ++calls;
}

static void test_timers_at_odd_rates(void) {
    static RibbonWorld world;
    const int rates[3] = {1, 37, 984};

    for (int r = 0; r < 3; ++r) {
        memset(&world, 0, sizeof world);
        Hud_InitializeWorldActorPools(&world);
        calls = 0;
        /* One time unit apart, ten seconds of fifteen units each. */
        for (int i = 0; i < 3; ++i)
            Fx_AddTimedCallback(&world, count_call, 0, INT_MAX, 1.0f);
        Fx_AddTimedCallback(&world, count_call, 0, INT_MAX, 1.0f);
        Test_Check(world.timerLists.inactive.count == 3 && world.timerLists.active.count == 0,
                   "a fourth timer is dropped");
        g_frameElapsedTime = 15.0f / (f32)rates[r];
        for (int frame = 0; frame < rates[r] * 10; ++frame)
            Fx_UpdateTimedCallbacks(&world);
        const int each = calls / 3;
        if (rates[r] == 1) {
            Test_Check(calls == 30, "a step longer than the interval runs a timer once a step");
        } else if (rates[r] == 37) {
            /* The overshoot is carried, so the rate holds although the step does not divide the
             * interval. */
            Test_Check(each >= 149 && each <= 151, "one call a time unit at 37 Hz");
        } else {
            Test_Check(each >= 149 && each <= 151, "one call a time unit at 984 Hz");
        }
    }
    g_frameElapsedTime = 1.0f;
}

static void test_time_limits(void) {
    const MatchRules rules = {3, 1, 1, 1};
    const f32 unset[6] = {0.0f, -0.0f, NAN, INFINITY, -INFINITY, FLT_MAX};
    CGameStatus *state = &g_gameSettings.counters;

    for (int i = 0; i < 6; ++i) {
        memset(state, 0x5A, sizeof *state);
        Confirming_InitMatchCounters(unset[i], &rules);
        Test_Check(state->timeLimit == g_confirmationDialogDefaultTimeLimit,
                   "no usable duration takes the default");
        Test_Check(state->mode == 3 && state->teams == 1 && state->m_bFragTagOn == 1 &&
                       state->m_bCTFOn == 1,
                   "the rules");
        Test_Check(state->elapsed == 0 && state->round == 0 && state->state == 0,
                   "the clock starts over");
        for (int j = 0; j < 5; ++j)
            Test_Check(state->scores[j] == 0 && state->counts[j] == 0, "no score is carried over");
    }
    Confirming_InitMatchCounters(10.0f, &rules);
    Test_Check(state->timeLimit == 10.0f * g_confirmationDialogTimeScale,
               "a usable duration is scaled");
    Confirming_InitMatchCounters(FLT_MIN, &rules);
    Test_Check(state->timeLimit > 0.0f, "the smallest duration is still a limit");
}

static void test_particle_quad(void) {
    Vtx *quad = (Vtx *)&g_particleQuadVertices;

    memset(quad, 0x7F, 4 * sizeof *quad);
    Test_Check(Match_InitParticleQuad() == 0 && Match_InitParticleQuad() == 0,
               "the quad is set up, again too");
    for (int i = 0; i < 4; ++i) {
        Test_Check(abs(quad[i].x) == 1 && quad[i].y == 0 && abs(quad[i].z) == 1 &&
                       quad[i].flag == 0,
                   "a unit corner");
        Test_Check((quad[i].s == 0 || quad[i].s == 1024) && quad[i].a == 255,
                   "a full texture corner");
    }
}

/* A placed object table of two sections: the sorted keys, then the objects in the same order. */
static struct PlacedTable {
    u32 words[4];
    struct {
        s32 tag, count, keys[3];
    } keys;
    struct {
        s32 tag, count;
        Shared_Placed objects[3];
    } list;
} table;

static void set_table(s32 count) {
    memset(&table, 0, sizeof table);
    table.words[0] = 2;
    table.words[1] = (u32)offsetof(struct PlacedTable, keys);
    table.words[2] = (u32)offsetof(struct PlacedTable, list);
    table.words[3] = (u32)sizeof table;
    table.keys.count = table.list.count = count;
    table.keys.keys[0] = 4;
    table.keys.keys[1] = 7;
    table.keys.keys[2] = -1; /* sorted as unsigned words */
    g_world.placedObjectTable = (void *)&table;
}

static void test_match_transitions(void) {
    static GameSession session;
    CGameStatus *state = &g_gameSettings.counters;
    const struct {
        s32 key, selector;
    } cases[] = {{4, 4}, {7, 7}, {-1, -1}, {0, 0}, {5, 0}, {INT_MAX, 0}, {INT_MIN, 0}};

    set_table(3);
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        for (int local = 0; local < 2; ++local) {
            for (int pending = 0; pending < 2; ++pending) {
                g_gameSettings.local = local;
                state->transitionActive = pending;
                state->m_GameTimeSeconds = state->m_GameTimeHours = 59;
                session.selectionActive = 1;
                Match_StartMatchTransition(&session, cases[i].key);
                Test_Check(session.selector == cases[i].selector,
                           "a key with no object falls back to zero");
                Test_Check(session.phase == 2 && session.target == (local && pending ? 13 : 12),
                           "the next mode");
                Test_Check(state->m_GameTimeSeconds == 0 && state->m_GameTimeHours == 0 &&
                               session.selectionActive == 0,
                           "the clock restarts");
            }
        }
    }
    static const NetSeam network;
    g_netSeam = &network;
    g_gameSettings.local = state->transitionActive = 0;
    Match_StartMatchTransition(&session, 4);
    g_netSeam = NULL;
    Test_Check(session.target == 13, "a network match plays no intro");
    Match_ResetGameClockAndSelectSpawn(&session);
    Test_Check(session.selector == -1 && session.target == 12,
               "a reset keeps the minus one key when it is there");
    set_table(0);
    Match_ResetGameClockAndSelectSpawn(&session);
    Test_Check(session.selector == 0, "an empty table has no spawn");

    for (int i = 0; i < 2; ++i) {
        state->teams = state->m_bFragTagOn = state->m_bCTFOn = 1;
        Match_ResetMatchControllerState((char *)&session);
        Test_Check(state->teams == 0 && state->m_bFragTagOn == 0 && state->m_bCTFOn == 0,
                   "the rules are dropped");
        Test_Check(session.phase == 2 && session.target == 1, "and the session leaves the match");
    }
}

static void test_controller_ports(void) {
    static ControllerProfile profile;
    const s32 none[4] = {IN_PLAYERS, IN_PLAYERS + 1, 127, INT_MAX};

    for (int i = 0; i < 4; ++i) {
        memset(&profile, 0xA5, sizeof profile);
        Test_Check(Ovlgame_ResetControllerProfile(&profile, none[i]) == 0,
                   "a port past the last has no controller");
        Test_Check(profile.connected == 0 && profile.inputButtons == 0 && profile.pakAmount == 0,
                   "and a clean profile");
        Test_Check(profile.buttonHistory[0].repeat == 48 && profile.buttonHistory[31].repeat == 48,
                   "every button");
    }
}

static void test_scene_state(void) {
    static Shared_World world;
    RenderSettings settings;

    memset(&world, 0xA5, sizeof world);
    Scene_ResetSelectionState((char *)&world);
    Test_Check(world.selectionState == 2 && world.frozen == 0 && world.selectionTimer == 0,
               "the selection is idle");
    Scene_SetSelection(&world, 999, 2);
    Test_Check(world.frozen == 1 && world.selectionState == 2 && world.selectionValues[1] == 999,
               "the silent choice");
    Scene_SetSelection(&world, INT_MIN, INT_MAX);
    Test_Check(world.selectionState == INT_MAX && world.selectionValues[1] == INT_MIN,
               "any words are stored");

    memset(&settings, 0xA5, sizeof settings);
    Ovlgame_InitializeRenderDirection(&settings);
    const f32 length =
        hypotf(hypotf(settings.direction.x, settings.direction.y), settings.direction.z);
    Test_Check(settings.ready == 1 && fabsf(length - 1.0f) < 0.001f,
               "the light direction is a unit vector");
}

int main(void) {
    Com_RngReseed(1);
    test_light_pool();
    test_scene_actor_pool();
    test_effect_slots();
    test_timers_at_odd_rates();
    test_time_limits();
    test_particle_quad();
    test_match_transitions();
    test_controller_ports();
    test_scene_state();
    puts("ovlgame_pools_and_match_edges: ok");
    return 0;
}
