/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The state a scene and a match reset: lights and their pools, controller profiles, match counters
 * and the clock. */
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/CONTROLLER_SESSION_OPERATIONS.H"
#include "COMMON/CONTROLLER_STATUS.H"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJB.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/RENDER_DIRECTION.H"
#include "COMMON/RESULTS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/WORLD.H"
#include "SYSTEM/LIST.H"
#include "stubs.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

typedef struct MatchRules {
    s32 mode;
    s32 fragTag;
    s32 teams;
    s32 captureTheFlag;
} MatchRules;

extern void Scene_LoadSceneLight(Shared_World *scene);
extern void Scene_LoadSelectionLighting(Shared_World *state);
extern void Scene_SetSelection(void *storage, int selection, int mode);
extern void Scene_ResetSelectionState(char *state);
extern void Ovlgame_InitializeDynamicLightPool(struct CGameDynamicLight_t *lightPool);
extern void Ovlgame_InitializeSceneEffectPool(struct CAnimPool *animationPool);
extern void Effect_InitEffectPool(EffectSlotPool *world);
extern void Ovlgame_InitializeRenderDirection(RenderSettings *state);
extern s32 Match_InitParticleQuad(void);
extern void Match_ResetMatchControllerState(char *match);
extern void Match_ResetGameClockAndSelectSpawn(GameSession *gameSession);
extern void Match_StartMatchTransition(GameSession *session, s32 key);
extern void Confirming_InitMatchCounters(f32 duration, const MatchRules *rules);

float g_confirmationDialogTimeScale;
f32 g_confirmationDialogDefaultTimeLimit;
Shared_ParticleLighting g_playerModelLighting[1];
float g_vectorNormalizeUnitScale = 1.0f;

static Shared_World s_world;
static EffectSlotPool s_effects;

void G_SoundFlat(s32 sound) {
    Run_Value(g_stubRun, sound);
}

void Playerai_InitializeCompactAnimationState(void *definition) {
    (void)definition;
    Run_Value(g_stubRun, 201);
}

u32 Graphu64_NextRandom(void) {
    return 0;
}

void Rumble_InitPoolNodes(char *pool, char *nodes, s32 count) {
    (void)pool;
    (void)nodes;
    Run_Value(g_stubRun, count);
}

void IN_PadStatusAll(IN_ContStatus status[IN_PLAYERS]) {
    memset(status, 0, IN_PLAYERS * sizeof status[0]);
}

uint8_t IN_PadPresence(void) {
    return (uint8_t)(g_stubRun->variant.width % 16);
}

s32 Control_IsControllerConnected(s32 port) {
    return (s32)(((uint32_t)g_stubRun->variant.width >> (uint32_t)port) & 1U);
}

void Control_DisableControllerPak(s32 port) {
    Run_Value(g_stubRun, port);
}

void Control_SetControllerMode(s32 mode) {
    Run_Value(g_stubRun, mode);
}

void Rumble_FreeAllPoolNodes(void *pool) {
    (void)pool;
    Run_Value(g_stubRun, 202);
}

void Playerai_ResetPlayerControllers(CPlayerPool *players) {
    (void)players;
    Run_Value(g_stubRun, 203);
}

static void scene_light(Run *run) {
    const Variant *variant = &run->variant;
    struct CROMLevel_t *level = Run_Alloc(run, 256);
    int cycle;
    int i;

    memset(&s_world, run->poison, sizeof s_world);
    memset(g_playerModelLighting, run->poison, sizeof g_playerModelLighting[0]);
    memset(g_savedPlayerModelLighting, run->poison, 4);
    memset(g_savedSecondaryMenuByteOptions, run->poison, 4);
    memset(g_sceneLightDirection, run->poison, 3);
    memset(level, 0, 256);
    s_world.levelInfo = level;
    memset(s_world.lightDirection, 0, sizeof s_world.lightDirection);
    /* A level with a direction, one without, which keeps the last, then the first kind again. */
    for (cycle = 0; cycle < 3; cycle++) {
        for (i = 0; i < 3; i++) {
            level->m_AmbientLight[i] = (u8)(variant->width + i * cycle);
            level->m_DirectionalLight[i] = (u8)(variant->height + i + cycle);
            level->m_Direction[i] = cycle == 1 ? 0 : (s8)(variant->width / (i + 1) + cycle + 1);
        }
        Scene_LoadSceneLight(&s_world);
        Scene_LoadSelectionLighting(&s_world);
        Run_Bytes(run, g_playerModelLighting[0].ambient, 3);
        Run_Bytes(run, g_playerModelLighting[0].diffuse, 3);
        Run_Bytes(run, g_savedPlayerModelLighting, 3);
        Run_Bytes(run, g_savedSecondaryMenuByteOptions, 3);
        Run_Bytes(run, g_sceneLightDirection, 3);
        Run_Bytes(run, s_world.lightDirection, sizeof s_world.lightDirection);
        Run_Value(run, g_geometryFogEffectEnabled);
    }
    Scene_ResetSelectionState((char *)&s_world);
    Scene_SetSelection(&s_world, variant->width, 2);
    Run_Value(run, s_world.selectionState);
    Run_Value(run, s_world.frozen);
    Run_Float(run, s_world.selectionTimer);
    Run_Value(run, s_world.selectionFlags);
    Run_Bytes(run, s_world.selectionValues, 4 * sizeof s_world.selectionValues[0]);
}

static void light_pools(Run *run) {
    struct CGameDynamicLight_t *lights = Run_Alloc(run, sizeof *lights);
    struct CAnimPool *actors = Run_Alloc(run, sizeof *actors);
    const int used = Variant_Count(&run->variant, 8);
    CDLight *light;
    SceneActor *actor;
    int cycle;
    int i;

    for (cycle = 0; cycle < 3; cycle++) {
        Ovlgame_InitializeDynamicLightPool(lights);
        Run_Value(run, lights->m_ActiveList.count);
        Run_Offset(run, lights->m_ActiveList.head, lights, sizeof *lights);
        Run_Offset(run, lights->m_ActiveList.tail, lights, sizeof *lights);
        Run_Value(run, lights->m_FreeList.count);
        for (light = lights->m_FreeList.head; light != NULL; light = light->m_pNext) {
            Run_Offset(run, light, lights, sizeof *lights);
            Run_Offset(run, light->m_pPrev, lights, sizeof *lights);
            Run_Offset(run, light->m_pROMLight, lights, sizeof *lights);
            Run_Float(run, light->m_ColorFade);
            Run_Value(run, light->m_bEnabled);
        }
        /* A scene uses some of the pool before the next one resets it. */
        for (i = 0; i < used; i++) {
            light = lights->m_FreeList.head;
            Test_Check(light != NULL, "the pool has a free light");
            List_RemoveIntrusive(&lights->m_FreeList, light);
            List_AppendIntrusive(&lights->m_ActiveList, light);
            light->m_bEnabled = 1;
            light->m_ColorFade = (float)i;
        }

        Ovlgame_InitializeSceneEffectPool(actors);
        Run_Value(run, actors->UsedList.count);
        Run_Value(run, actors->FreeList.count);
        for (actor = actors->FreeList.head; actor != NULL; actor = actor->next) {
            Run_Offset(run, actor, actors, sizeof *actors);
            Run_Offset(run, actor->prev, actors, sizeof *actors);
        }
        for (i = 0; i < used; i++) {
            actor = actors->FreeList.head;
            List_RemoveIntrusive(&actors->FreeList, actor);
            List_AppendIntrusive(&actors->UsedList, actor);
        }
    }
}

static void effect_pool(Run *run) {
    RenderSettings *settings = Run_Alloc(run, sizeof *settings);
    int i;

    memset(&s_effects, run->poison, sizeof s_effects);
    g_effectDefinitionDefaultBounds = (float)run->variant.height;
    Effect_InitEffectPool(&s_effects);
    Run_Offset(run, s_effects.free, &s_effects, sizeof s_effects);
    Run_Offset(run, s_effects.head, &s_effects, sizeof s_effects);
    Run_Offset(run, s_effects.tail, &s_effects, sizeof s_effects);
    for (i = 0; i < EFFECT_SLOTS; i++) {
        Run_Offset(run, s_effects.slots[i].prev, &s_effects, sizeof s_effects);
        Run_Offset(run, s_effects.slots[i].next, &s_effects, sizeof s_effects);
        Run_Offset(run, s_effects.slots[i].definition, &g_defaultEffectDefinition,
                   sizeof g_defaultEffectDefinition);
        Run_Value(run, s_effects.slots[i].active);
        Run_Value(run, s_effects.slots[i].state);
    }
    Run_Value(run, g_defaultEffectDefinition.header.kind);
    Run_Value(run, g_boundedEffectDefinition.header.kind);
    Run_Float(run, g_boundedEffectDefinition.radius);
    Run_Float(run, g_boundedEffectDefinition.height);

    Ovlgame_InitializeRenderDirection(settings);
    Run_Float(run, settings->direction.x);
    Run_Float(run, settings->direction.y);
    Run_Float(run, settings->direction.z);
    Run_Value(run, settings->ready);

    memset(&g_particleQuadVertices, run->poison, sizeof g_particleQuadVertices);
    Run_Value(run, Match_InitParticleQuad());
    for (i = 0; i < 4; i++) {
        const Vtx *vertex = &g_particleQuadVertices[i];

        Run_Value(run, vertex->x);
        Run_Value(run, vertex->y);
        Run_Value(run, vertex->z);
        Run_Value(run, vertex->flag);
        Run_Value(run, vertex->s);
        Run_Value(run, vertex->t);
        Run_Value(run, vertex->r);
        Run_Value(run, vertex->g);
        Run_Value(run, vertex->b);
        Run_Value(run, vertex->a);
    }
}

static void digest_profile(Run *run, const ControllerProfile *profile) {
    int i;

    Run_Value(run, profile->connected);
    Run_Value(run, profile->port);
    Run_Float(run, profile->position.x);
    Run_Float(run, profile->position.y);
    Run_Float(run, profile->position.z);
    Run_Value(run, profile->inputPreviousButtons);
    Run_Value(run, profile->inputButtons);
    Run_Value(run, profile->inputPressedButtons);
    Run_Bytes(run, profile->inputHistory, sizeof profile->inputHistory);
    for (i = 0; i < 32; i++) {
        Run_Value(run, profile->buttonHistory[i].taps);
        Run_Value(run, profile->buttonHistory[i].age);
        Run_Value(run, profile->buttonHistory[i].repeat);
        Run_Value(run, profile->buttonHistory[i].held);
    }
    Run_Value(run, profile->stickX);
    Run_Value(run, profile->stickY);
    Run_Value(run, profile->previousStickX);
    Run_Value(run, profile->previousStickY);
    Run_Value(run, profile->pakActive);
    Run_Value(run, profile->mode);
    Run_Float(run, profile->pakAmount);
    Run_Float(run, profile->pakTimer);
    Run_Value(run, profile->reset);
}

static void controllers(Run *run) {
    int i;

    memset(g_controllerProfiles, run->poison, 4 * sizeof g_controllerProfiles[0]);
    Run_Value(run, Ovlgame_InitializeControllerSession());
    Run_Value(run, g_firstConnectedControllerPort);
    Run_Value(run, g_connectedControllerProfileCount);
    Run_Value(run, g_controllerPresenceBits[0]);
    for (i = 0; i < 4; i++) {
        digest_profile(run, &g_controllerProfiles[i]);
        Run_Value(run, g_controllerPakState[i]);
        Run_Value(run, g_controllerPakReinitializePending[i]);
        Run_Value(run, g_controllerPakProbePending[i]);
    }
}

static void digest_session(Run *run, const GameSession *session) {
    const CGameStatus *state = &g_gameSettings.counters;

    Run_Value(run, session->selectionActive);
    Run_Value(run, session->selector);
    Run_Value(run, session->phase);
    Run_Value(run, session->target);
    Run_Float(run, state->m_GameTimeFifteenth);
    Run_Float(run, state->m_GameTimeSeconds);
    Run_Float(run, state->m_GameTimeMinutes);
    Run_Float(run, state->m_GameTimeHours);
    Run_Value(run, state->first);
}

static void match(Run *run) {
    const Variant *variant = &run->variant;
    const float durations[] = {(float)variant->width, (float)variant->height / 7.0f, 0.0f, NAN};
    const MatchRules rules = {variant->width % 5, variant->height % 2, 1, variant->width % 2};
    struct {
        s32 tag, count, keys[2];
    } keys = {0, 2, {7, 9}};
    struct {
        s32 tag, count;
        Shared_Placed objects[2];
    } placed = {0, 2, {{{0}}}};
    const void *sections[2] = {&keys, &placed};
    const size_t sizes[2] = {sizeof keys, sizeof placed};
    GameSession *session = Run_Alloc(run, sizeof *session);
    CGameStatus *state = &g_gameSettings.counters;
    size_t d;
    int i;

    g_confirmationDialogTimeScale = (float)variant->hz;
    g_confirmationDialogDefaultTimeLimit = 900.0f * (float)variant->hz;
    for (d = 0; d < sizeof durations / sizeof durations[0]; d++) {
        memset(state, run->poison, sizeof *state);
        Confirming_InitMatchCounters(durations[d], &rules);
        Run_Value(run, state->m_bFragTagOn);
        Run_Value(run, state->teams);
        Run_Value(run, state->m_CTFPlayerWithFlag);
        Run_Float(run, state->timeLimit);
        Run_Value(run, state->mask);
        Run_Value(run, state->mode);
        Run_Value(run, state->elapsed);
        Run_Value(run, state->m_bCTFOn);
        for (i = 0; i < 5; i++) {
            Run_Value(run, state->scores[i]);
            Run_Value(run, state->counts[i]);
        }
        Run_Value(run, state->round);
        Run_Value(run, state->state);
    }

    memset(&g_world, run->poison, sizeof g_world);
    g_world.placedObjectTable = Run_Pack(run, 2, sections, sizes);
    Match_ResetMatchControllerState((char *)session);
    Run_Value(run, state->transitionActive);
    Run_Value(run, session->phase);
    Run_Value(run, session->target);
    Match_ResetGameClockAndSelectSpawn(session);
    digest_session(run, session);
    for (i = 0; i < 4; i++) {
        g_gameSettings.local = i % 2;
        state->transitionActive = i / 2;
        Match_StartMatchTransition(session, i == 3 ? 8 : 7 + 2 * (i % 2));
        digest_session(run, session);
    }
}

void State_Scenario(Run *run) {
    g_stubRun = run;
    scene_light(run);
    light_pools(run);
    effect_pool(run);
    controllers(run);
    match(run);
}
