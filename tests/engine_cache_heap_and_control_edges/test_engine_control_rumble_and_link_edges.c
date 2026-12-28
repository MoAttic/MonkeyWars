/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the pad, rumble, snapshot, trigger, matrix pool and material helpers, over the real
 * units and the real globals. A tick is a sixtieth of a second; other tick lengths
 * are set through the curve time scale. */
#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/CONTROLLER_STATUS.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/WORLD.H"
#include "RENDER/ACTOR_LIST_AND_RANDOM_CURVE.H"
#include "RENDER/POOLRECAT28V1.H"
#include "RENDER/RESIDENT_TEXTURE_MENU_VIEWS.H"
#include "input/in_pad.h"
#include "qcommon/com_rng.h"
#include "sys/sys_public.h"
#include "sys/sys_thread.h"
#include "test_check.h"

#include <limits.h>
#include <math.h>
#include <string.h>

/** No case here may stop the game. */
_Noreturn void G_Fatal(const char *format, ...);
_Noreturn void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "G_Fatal: %s\n", format);
    exit(EXIT_FAILURE);
}

extern void Control_UpdateControllerRumble(ControllerProfile *profile);
extern void Control_ResetControllerPak(ControllerProfile *profile);
extern void Control_CommitControllerInputs(void);
extern s32 Control_AcquireControllerLock(s32 block);
extern void Control_ReleasePakLock(void);
extern int Control_IsControllerConnected(int port);
extern s32 Control_AnyControllerConnected(void);
extern s32 Control_CountConnectedControllers(void);
extern s32 Control_FindConnectedControllerPort(s32 ordinal);
extern s32 Control_IsAnyControllerPakEnabled(void);
extern int Control_IsControllerPakEnabled(int port);
extern void Control_EnableControllerPak(int port);
extern void Control_DisableControllerPak(int port);
extern void Control_EnableAllControllerPaks(void);
extern void Control_DisableAllControllerPaks(void);
extern s32 Control_TakePakChange(s32 port);
extern s32 Control_PeekPakChange(s32 port);
extern void Rumble_InitPoolNodes(void *pool, void *storage, s32 count);
extern RumbleEffectNode *Rumble_AllocatePoolNode(RumbleNodePoolView *pool, Clip *key,
                                                 CVector3 position, f32 value0, f32 value1,
                                                 RumbleEffectNode **owner);
extern void Rumble_RecycleFinishedEffectNodes(void *pool);
extern void Rumble_FreeAllPoolNodes(void *pool);
extern f32 Rumble_SamplePackedFloatRange(s32 range);
extern void Rumble_ExpandMeshMaterial(MeshMaterial *material, CROMSection *section);
extern void Map_ResetFramePool(void *pool);
extern void *Map_ReserveEntries(s32 count);
extern f32 Link_GetLightAnimationOffset(void *link);
extern void Link_ApplyPackedVertexDeltas(void *table, s32 count, CVector3 *vertices);
extern void Link_DispatchTrigger(Trigger *trigger);
extern void Link_DispatchMatchingTriggers(Trigger *triggers, s32 count, s32 require, s32 enter,
                                          s32 exclude, s32 group, struct SharedPlayer *player);
extern void Link_DispatchObjectLinks(void *object, s32 event, void *context);
extern void Link_DispatchActorLinks(struct LevelActor *actor, s32 event, void *context);
extern s32 ContPad_SwapButtonPairs(s32 buttons);
extern void ContPad_InitControllerInput(void *input, void *controller);
extern void ContPad_PlaceController(void *input, CVector3 position);
extern int ContPad_NativeWeaponWheelHeld(const void *player);
extern intptr_t Tengine_QueryArtsendOverride(s32 selector);
extern void Control_SetProfileMode(ControllerProfile *profile, s32 mode);
extern void Control_CycleActorSnapshotMode(void);
extern void Control_ResetActorSnapshot(void);
extern void Control_RestoreActorSnapshot(void);
extern void Control_SaveActorSnapshot(void);
extern void Control_TickSnapshotCountdown(void);
extern s32 Control_IsSnapshotActive(void);
extern void Control_InitializeCurvePlayer(SampledEffectCurveState *player, void *curve);
extern s32 Control_AdvanceEffectCurve(void *player);
extern float Control_SampleEffectCurve(SampledEffectCurveState *player);
extern ScalarFloatView g_controllerEffectTimeAdvanceScale;
extern float g_controllerRumbleUpdateInterval;
extern s8 g_lightAnimationOffsetTable[];
extern int g_sessionOptionResetMode;
extern int g_controllerPakState[4];
extern u8 g_controllerInputReady;

enum { PORTS = 4, NODES = 3 };

/* The seams outside the units. */
static float s_strength;
static uint32_t s_milliseconds;
static int s_rumbles, s_logs, s_replays_possible, s_window;
static SampledCurve s_curves[2];
static int s_secondary, s_queued, s_stored, s_actor_calls, s_level_calls, s_textures,
    s_range_lookups;
static s32 s_delta_table[8];

/* Globals whose shipped definitions sit beside data that points at the rest of the game. */
u32 g_gameFrameCounter;
double g_tickSeconds = 1.0 / 60.0;
s32 g_lightingBufferIndex;
f32 g_gameplaySoundTable, k_triggerSoundWeight_de;
s32 g_gameLoopFrameCount;
int g_textureVariationBypassEnabled;

int IN_Rumble(int player, float strength, uint32_t milliseconds) {
    (void)player;
    s_strength = strength;
    s_milliseconds = milliseconds;
    s_rumbles++;
    return 0;
}
int32_t IN_PfsMotorProbe(int player) {
    return player == 0 ? 0 : -1;
}
void Sys_Log(const char *message) {
    (void)message;
    s_logs++;
}
uint64_t Sys_ThreadCurrent(void) {
    return 7;
}
int UI_ScreenTop(int layer) {
    (void)layer;
    return -1;
}
int TextLoad_GetArtsendPrimaryButtonMask(void) {
    const FrontendInputSelector *selector = g_artsendTextureViewer.selector;
    return (int)(1U << selector->primaryButton);
}
int TextLoad_GetArtsendSecondaryButtonMask(void) {
    const FrontendInputSelector *selector = g_artsendTextureViewer.selector;
    return (int)(1U << selector->secondaryButton);
}
void Control_ReadControllerStates(void) {}
int Cinema_IsSequenceInWindow(void) {
    return s_window;
}
void *Scene_GetEffectCurveRecord(Shared_World *world, s32 index) {
    (void)world;
    return &s_curves[index];
}
f32 Graphu64_RandomBetween(f32 low, f32 high) {
    return (low + high) * 0.5f;
}
u32 Graphu64_NextRandom(void) {
    return 0;
}
int IsModeThirteen(void) {
    return s_replays_possible;
}
void *Playerai_GetFirstPlayer(void *pool) {
    (void)pool;
    return NULL;
}
u32 Scene_GetModelSectionTwoIndex(Shared_World *world, void *model) {
    (void)world;
    return (u32)(uintptr_t)model;
}
void *Scene_GetModelSectionTwoRecord(void *world, s32 index) {
    (void)world;
    return (void *)(uintptr_t)(u32)index;
}
void *GetPackSection(void *table, s32 index) {
    (void)table;
    (void)index;
    return s_delta_table;
}
void Textload_LocateTextureResource(s32 *resource, s32 section) {
    *resource = section + 1;
    s_textures++;
}
s32 Scene_TestTriggerStateBit(Shared_World *world, Trigger *trigger) {
    (void)world;
    return trigger->action == 1;
}
void Scene_SetTriggerStateBit(Shared_World *world, Trigger *trigger, s32 value) {
    (void)world;
    (void)trigger;
    s_stored += value;
}
s32 Scene_QueueTriggerTimer(struct Shared_World *world, Record14 *trigger) {
    (void)world;
    (void)trigger;
    s_queued++;
    return 0;
}
s32 Scene_TestTriggerKindFlags(Shared_World *world, s32 id) {
    (void)world;
    return id;
}
void Scene_DispatchSecondaryTriggersOfKind(Shared_World *world, s32 id) {
    (void)world;
    (void)id;
    s_secondary++;
}
void Scene_DecrementTriggerCounter(Shared_World *world, s32 id) {
    (void)world;
    (void)id;
}
s32 Scene_TestTriggerCounterZero(Shared_World *world, s32 id) {
    (void)world;
    (void)id;
    return 0;
}
void Scene_ActivateTriggersOfKind(Shared_World *world, s32 id) {
    (void)world;
    (void)id;
}

/* No actor or object here has a trigger, and no message or sound is due. */
void Scene_FindActorTriggerRange(char *world, void *actor, uintptr_t *first, s32 *count) {
    (void)world;
    (void)actor;
    *first = 0;
    *count = 0;
    s_range_lookups++;
}
s32 Scene_FindAlternateTriggerRange(char *world, u16 *ids, uintptr_t *first, s32 *count) {
    (void)world;
    (void)ids;
    *first = 0;
    *count = 0;
    s_range_lookups++;
    return 0;
}
s32 Action_ShowTriggerMessage(struct LevelActor *actor, struct Dest *guard,
                              struct SharedPlayer *player) {
    (void)actor;
    (void)guard;
    (void)player;
    return 0;
}
void Gsky_PostTargetedScreenMessage(void *players, void *target, void *message, intptr_t frame,
                                    f32 weight) {
    (void)players;
    (void)target;
    (void)message;
    (void)frame;
    (void)weight;
}
uint32_t G_SoundFlat(uint32_t cue) {
    return cue;
}
s32 Track_RequestTrackByKey(s32 key) {
    return key;
}

static void actor_trigger(struct LevelActor *actor, struct Dest *behavior,
                          struct Trigger *trigger) {
    (void)behavior;
    (void)trigger;
    Test_Check(actor == (struct LevelActor *)g_world.actors + 1, "the trigger names its actor");
    s_actor_calls++;
}
static void level_trigger(struct Trigger *trigger) {
    (void)trigger;
    s_level_calls++;
}
static struct ActorTriggerOperations s_operations[2] = {{NULL, NULL},
                                                        {actor_trigger, level_trigger}};
struct ActorTriggerOperations *g_actorTriggerDispatchTables[] = {NULL, s_operations};

static void test_ports(void) {
    for (int port = 0; port < PORTS; port++) {
        g_controllerQueryStatus[port].errno_ = IN_CONT_NO_CONTROLLER;
    }
    Test_Check(!Control_AnyControllerConnected() && Control_CountConnectedControllers() == 0,
               "no pad is connected");
    g_controllerQueryStatus[1].errno_ = 0;
    g_controllerQueryStatus[3].errno_ = 0;
    Test_Check(Control_AnyControllerConnected() && Control_CountConnectedControllers() == 2,
               "two pads are connected");
    Test_Check(Control_FindConnectedControllerPort(0) == 1 &&
                   Control_FindConnectedControllerPort(1) == 3,
               "an ordinal names a connected port");
    Test_Check(Control_FindConnectedControllerPort(2) == -1 &&
                   Control_FindConnectedControllerPort(PORTS) == -1 &&
                   Control_FindConnectedControllerPort(INT_MAX) == -1,
               "an ordinal past the pads names no port");

    Control_DisableAllControllerPaks();
    Test_Check(!Control_IsAnyControllerPakEnabled(), "no pak is enabled");
    g_controllerPakState[3] = 5;
    Test_Check(Control_PeekPakChange(3) == 0 && Control_TakePakChange(3) == 0 &&
                   g_controllerPakState[3] == 5,
               "a disabled port keeps its change");
    Control_EnableControllerPak(3);
    Test_Check(Control_IsAnyControllerPakEnabled() && Control_IsControllerPakEnabled(3) &&
                   !Control_IsControllerPakEnabled(0),
               "the last port is enabled alone");
    Test_Check(Control_PeekPakChange(3) == 5 && Control_TakePakChange(3) == 5 &&
                   Control_TakePakChange(3) == 0,
               "a change is taken once");
    Control_DisableControllerPak(3);
    Control_EnableAllControllerPaks();
    for (int port = 0; port < PORTS; port++) {
        Test_Check(Control_IsControllerPakEnabled(port), "every port is enabled");
    }

    Test_Check(Control_AcquireControllerLock(1) && !Control_AcquireControllerLock(1),
               "the lock is not recursive");
    Control_ReleasePakLock();
    Control_ReleasePakLock();
    Test_Check(Control_AcquireControllerLock(0), "a freed lock is taken again");
    Control_ReleasePakLock();
}

static void test_combined_sticks(void) {
    g_controllerInputReady = 1;
    for (int port = 0; port < PORTS; port++) {
        g_controllerProfiles[port].connected = 1;
        g_controllerProfiles[port].stickX = 127;
        g_controllerProfiles[port].stickY = -128;
    }
    for (int twice = 0; twice < 2; twice++) {
        Control_CommitControllerInputs();
    }
    Test_Check(g_combinedControllerProfile.previousStickX == 80 &&
                   g_combinedControllerProfile.previousStickY == -80,
               "four full sticks stop at the range and keep their direction");
    g_controllerProfiles[2].connected = 0;
    g_controllerProfiles[2].stickX = 127;
    Control_CommitControllerInputs();
    Test_Check(g_controllerProfiles[2].previousStickX == 0, "a missing pad has no stick");
}

static void test_contpad(void) {
    static const u32 paired[] = {0x10000U, 8U, 0x80000U, 4U};
    const u32 pairs = 0x9000CU;
    for (u32 i = 0; i < 16U; i++) {
        u32 set = 0;
        for (u32 bit = 0; bit < 4U; bit++) {
            set += (i >> bit) % 2U * paired[bit];
        }
        const s32 buttons = (s32)set;
        Test_Check(ContPad_SwapButtonPairs(ContPad_SwapButtonPairs(buttons)) == buttons,
                   "a swap undoes itself");
    }
    Test_Check(ContPad_SwapButtonPairs(-1) == -1 && ContPad_SwapButtonPairs(0) == 0,
               "all and none stay");
    const s32 others = (s32)(UINT32_MAX - pairs);
    Test_Check(ContPad_SwapButtonPairs(others) == others, "other bits stay");

    struct Shared_Input input;
    ControllerProfile pad;
    memset(&input, 0xFF, sizeof input);
    memset(&pad, 0, sizeof pad);
    ContPad_InitControllerInput(&input, &pad);
    Test_Check(input.controller == &pad && input.held == 0 && input.pressed == 0 &&
                   input.word20 == 0,
               "an input starts clear with its pad");
    ContPad_PlaceController(&input, (CVector3){NAN, -INFINITY, 0.0f});
    Test_Check(isnan(pad.position.x) && isinf(pad.position.y), "a position is stored as given");
    Test_Check(!ContPad_NativeWeaponWheelHeld(NULL) && !ContPad_NativeWeaponWheelHeld(&pad),
               "no wheel is open");
}

/** Curves of one second at tick rates that divide it and ones that do not. */
static void test_curve_rates(void) {
    static const int rates[] = {1, 30, 37, 60, 120, 240, 984};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; r++) {
        SampledCurve curve = {.type = 0, .length = 1.0f};
        for (int i = 0; i < 16; i++) {
            curve.samples[i] = (unsigned char)(i * 17);
        }
        SampledEffectCurveState player;
        Control_InitializeCurvePlayer(&player, &curve);
        g_tickSeconds = 1.0 / rates[r];
        int ticks = 0;
        float last = 0.0f;
        do {
            const float level = Control_SampleEffectCurve(&player);
            Test_Check(level >= last && level <= 1.0f, "a ramp rises within 0 to 1");
            last = level;
            ticks++;
        } while (!Control_AdvanceEffectCurve(&player) && ticks <= 2 * rates[r]);
        Test_Check(abs(ticks - rates[r]) <= 1, "a curve lasts one second at every tick length");
    }
    g_tickSeconds = 1.0 / 60.0;

    RandomCurve random = {.type = 1, .period = 0.0f, .minimum = 0, .maximum = 255};
    SampledEffectCurveState player;
    Control_InitializeCurvePlayer(&player, &random);
    for (int i = 0; i < 100; i++) {
        Test_Check(!Control_AdvanceEffectCurve(&player), "a random curve never ends");
        Test_Check(fabsf(Control_SampleEffectCurve(&player) - 0.5f) < 1e-6f,
                   "a period of 0 draws each tick");
    }
    SampledCurve unknown = {.type = -1};
    Control_InitializeCurvePlayer(&player, &unknown);
    Test_Check(!Control_AdvanceEffectCurve(&player) && Control_SampleEffectCurve(&player) == 0.0f,
               "an unknown curve type is silent");
}

static void test_rumble(void) {
    s_curves[0] = (SampledCurve){.type = 0, .length = 1.0f};
    s_curves[1] = (SampledCurve){.type = 0, .length = 2.0f};
    memset(s_curves[0].samples, 255, sizeof s_curves[0].samples);
    memset(s_curves[1].samples, 255, sizeof s_curves[1].samples);

    ControllerProfile *pad = &g_controllerProfiles[0];
    memset(pad, 0, sizeof *pad);
    pad->connected = 1;
    Control_ResetControllerPak(pad);
    Test_Check(pad->pakActive && pad->effectPool.free.count == NODES,
               "a reset pad has its motor and nodes");
    Test_Check(s_milliseconds == 0 && s_strength == 0.0f, "a reset stops the motor");
    Rumble_InitPoolNodes(&g_controllerRumblePool, NULL, 0);
    Rumble_InitPoolNodes(&g_controllerRumblePool, NULL, INT_MIN);
    Test_Check(g_controllerRumblePool.free.count == 0, "a pool of no nodes is empty");

    Clip clip = {.mode = 0, .frames = 1};
    const CVector3 origin = {0.0f, 0.0f, 0.0f};
    Test_Check(Rumble_AllocatePoolNode(&g_controllerRumblePool, &clip, origin, 1.0f, 1.0f, NULL) ==
                   NULL,
               "an empty pool gives no node");

    RumbleEffectNode *owners[NODES] = {0};
    for (int i = 0; i < NODES; i++) {
        Test_Check(Rumble_AllocatePoolNode(&pad->effectPool, &clip, origin, 10.0f, 0.1f,
                                           &owners[i]) == owners[i] &&
                       owners[i] != NULL,
                   "a node is stored with its owner");
    }
    Test_Check(Rumble_AllocatePoolNode(&pad->effectPool, &clip, origin, 10.0f, 0.1f, NULL) ==
                       NULL &&
                   pad->effectPool.active.count == NODES,
               "a full pool gives no more");

    RumbleNodePoolView *pool = &pad->effectPool;
    Test_Check(fabsf(Rumble_GetSpatialEffectLevel(pool, origin) - 0.3f) < 1e-5f, "sources add up");
    Test_Check(fabsf(Rumble_GetSpatialEffectLevel(pool, (CVector3){5.0f, 0.0f, 0.0f}) - 0.15f) <
                   1e-5f,
               "half way is half as strong");
    Test_Check(Rumble_GetSpatialEffectLevel(pool, (CVector3){10.0f, 0.0f, 0.0f}) == 0.0f &&
                   Rumble_GetSpatialEffectLevel(pool, (CVector3){INFINITY, 0.0f, 0.0f}) == 0.0f &&
                   Rumble_GetSpatialEffectLevel(pool, (CVector3){NAN, 0.0f, 0.0f}) == 0.0f,
               "a far or unknown place feels nothing");
    pool->baseLevel = 100.0f;
    Test_Check(Rumble_GetSpatialEffectLevel(pool, origin) == 1.0f, "a level stops at 1");
    pool->baseLevel = -100.0f;
    Test_Check(Rumble_GetSpatialEffectLevel(pool, origin) == 0.0f, "a level stops at 0");
    pool->baseLevel = 0.0f;
    s_window = 1;
    Test_Check(Rumble_GetSpatialEffectLevel(pool, origin) == 0.0f, "a sequence is still");
    s_window = 0;

    pad->mode = 1;
    g_gameSession.target = 13;
    static const float intervals[] = {1.0f, 37.0f, 984.0f, 1.0f / 984.0f, 0.0f, -1.0f, NAN};
    for (size_t i = 0; i < sizeof intervals / sizeof intervals[0]; i++) {
        g_controllerRumbleUpdateInterval = intervals[i];
        Control_UpdateControllerRumble(pad);
        const bool runs = intervals[i] > 0.0f;
        Test_Check(s_milliseconds == (runs ? 100u : 0u), "the motor runs for 100 ms or stops");
        Test_Check(s_strength >= 0.0f && s_strength <= 1.0f && (s_strength > 0.0f) == runs,
                   "the strength stays in 0 to 1");
    }
    g_controllerRumbleUpdateInterval = 1.0f;
    pool->baseLevel = NAN;
    Control_UpdateControllerRumble(pad);
    Test_Check(s_milliseconds == 0, "an unknown level does not run the motor");
    pool->baseLevel = 0.0f;

    g_gameSession.simFrozen = 1;
    Control_UpdateControllerRumble(pad);
    Test_Check(s_milliseconds == 0 && pool->active.count == 0 && pool->free.count == NODES,
               "a pause frees every node");
    g_gameSession.simFrozen = 0;
    const int calls = s_rumbles;
    pad->pakActive = 0;
    Control_UpdateControllerRumble(pad);
    Test_Check(s_rumbles == calls && s_logs == 0, "a pad without a motor is left alone");

    Rumble_AllocatePoolNode(pool, &clip, origin, 10.0f, 1.0f, &owners[0]);
    g_controllerEffectTimeAdvanceScale.value = 60.0f; /* one tick runs the curve out */
    Rumble_RecycleFinishedEffectNodes(pool);
    Test_Check(owners[0] == NULL && pool->active.count == 0 && pool->free.count == NODES,
               "a finished node clears its owner and returns");
    g_controllerEffectTimeAdvanceScale.value = 1.0f;
    Rumble_FreeAllPoolNodes(pool);
    Control_SetProfileMode(pad, 0);
    Test_Check(pad->mode == 0 && pool->free.count == NODES, "switching off resets the pool");
}

static void test_snapshot(void) {
    g_gameSettings.local = 1;
    g_sessionOptionResetMode = 1;
    s_replays_possible = 1;
    g_gameSession.menu[0].count = 0;
    Control_ResetActorSnapshot();
    static const s32 next[] = {1, 2, 0};
    for (int i = 0; i < 3; i++) {
        Control_CycleActorSnapshotMode();
        Test_Check(g_controllerActorSnapshot.mode == next[i], "the mode cycles 1, 2, 0");
        Test_Check(Control_IsSnapshotActive() == (next[i] != 0), "a mode arms the snapshot");
    }
    g_controllerActorSnapshot.mode = INT_MIN;
    Control_CycleActorSnapshotMode();
    Test_Check(g_controllerActorSnapshot.mode == 0, "an unknown mode goes to off");

    Control_CycleActorSnapshotMode();
    for (int i = 0; i < 239; i++) {
        Control_TickSnapshotCountdown();
    }
    Test_Check(g_controllerActorSnapshot.mode == 1, "the mode holds for 239 ticks");
    Control_TickSnapshotCountdown();
    Control_TickSnapshotCountdown();
    Test_Check(g_controllerActorSnapshot.mode == 0 && g_controllerActorSnapshot.countdown == 0,
               "and ends at 240");
    g_tickSeconds = 1.0 / 240.0;
    Control_CycleActorSnapshotMode();
    Test_Check(g_controllerActorSnapshot.countdown == 960, "four seconds are 960 ticks at 240 a second");
    g_tickSeconds = 1.0 / 60.0;
    Control_ResetActorSnapshot();
    s_replays_possible = 0;
    Control_CycleActorSnapshotMode();
    Test_Check(!Control_IsSnapshotActive() && g_controllerActorSnapshot.mode == 0,
               "no replay outside its mode");

    /* every slot of the snapshot */
    enum {
        ACTORS = sizeof g_controllerActorSnapshot.blocks /
        sizeof g_controllerActorSnapshot.blocks[0]
    };
    static SharedPlayer players[ACTORS];
    g_gameSession.menu[0].m_Players = players;
    g_gameSession.menu[0].count = ACTORS;
    for (int i = 0; i < ACTORS; i++) {
        players[i].actor.yaw = (float)i;
        players[i].actor.model = (void *)(uintptr_t)(i + 1);
    }
    g_controllerActorSnapshot.mode = 1;
    Control_SaveActorSnapshot();
    for (int i = 0; i < ACTORS; i++) {
        players[i].actor.yaw = -1.0f;
        players[i].actor.model = NULL;
    }
    Control_RestoreActorSnapshot();
    for (int i = 0; i < ACTORS; i++) {
        Test_Check(players[i].actor.yaw == (float)i &&
                       players[i].actor.model == (void *)(uintptr_t)(i + 1),
                   "every actor is restored");
    }
    g_gameSession.menu[0].count = 0;
}

static void test_matrix_pool(void) {
    static unsigned char entries[16 * 64];
    EntryBlock *pool = &g_world.matrixPool;
    pool->entries = entries;
    pool->half = 8;
    for (int frame = 0; frame < 2; frame++) {
        g_lightingBufferIndex = frame;
        Map_ResetFramePool(pool);
        unsigned char *start = entries + (ptrdiff_t)frame * 8 * 64;
        Test_Check(Map_ReserveEntries(0) == NULL && Map_ReserveEntries(-1) == NULL &&
                       Map_ReserveEntries(INT_MIN) == NULL && Map_ReserveEntries(9) == NULL &&
                       Map_ReserveEntries(INT_MAX) == NULL && pool->remaining == 8,
                   "a bad count takes nothing");
        Test_Check(Map_ReserveEntries(7) == start && Map_ReserveEntries(2) == NULL,
                   "one too many is refused");
        Test_Check(Map_ReserveEntries(1) == start + (ptrdiff_t)7 * 64 && pool->remaining == 0,
                   "the last entry is given out");
        Test_Check(Map_ReserveEntries(1) == NULL, "an empty pool gives nothing");
    }
}

static void test_material(void) {
    CROMSection section = {.textureId = -1, .flags = 0x40, .renderMode = 3, .width = 65535};
    MeshMaterial material = {.texture = 99};
    Rumble_ExpandMeshMaterial(&material, &section);
    Test_Check(material.texture == 0 && material.renderMode == 7 && material.width == 65535 &&
                   s_textures == 0,
               "no texture is looked up for -1");
    section.textureId = 0;
    section.flags = 0;
    Rumble_ExpandMeshMaterial(&material, &section);
    Test_Check(material.texture == 1 && material.renderMode == 6 && s_textures == 1,
               "texture 0 is looked up");

    Test_Check(Rumble_SamplePackedFloatRange(0) == 0.0f &&
                   Rumble_SamplePackedFloatRange(0x3F800000) == 1.0f,
               "no spread gives the base");
    for (int i = 0; i < 1000; i++) {
        const f32 sample = Rumble_SamplePackedFloatRange(0x3F804000);
        Test_Check(sample >= 1.0f && sample <= 3.0f, "a sample stays in its range");
    }
}

static void test_links(void) {
    static SceneLightVolume volume;
    static const u32 frames[] = {0u, 89u, 90u, 37u * 984u, (u32)INT_MAX - 112u};
    for (size_t f = 0; f < sizeof frames / sizeof frames[0]; f++) {
        for (int seed = 0; seed < 14; seed++) {
            g_gameLoopFrameCount = (s32)frames[f];
            volume.animationSeed = seed;
            const s32 index = (s32)((frames[f] + (u32)(seed % 7 + 1) * 16u) % 90u);
            Test_Check(Link_GetLightAnimationOffset(&volume) ==
                           (f32)g_lightAnimationOffsetTable[index],
                       "a light offset wraps inside the table");
        }
    }

    CVector3 vertices[2] = {{1.0f, 1.0f, 1.0f}, {1.0f, 1.0f, 1.0f}};
    Table *table = (Table *)s_delta_table;
    table->count = 1;
    table->deltas[0] = 0x00010101;
    Link_ApplyPackedVertexDeltas(NULL, 0, NULL);
    Link_ApplyPackedVertexDeltas(NULL, INT_MIN, NULL);
    table->count = 0;
    Link_ApplyPackedVertexDeltas(NULL, 2, NULL);
    table->count = 1;
    Link_ApplyPackedVertexDeltas(NULL, 1, vertices);
    Test_Check(vertices[0].y == 3.0f && vertices[0].z == 3.0f && vertices[1].x == 1.0f,
               "only the counted ones move");

    static LevelActor actors[2];
    g_world.actors = actors;
    g_world.actorCount = 2;
    g_world.level = 5;
    g_world.mode = 0;
    g_gameSettings.local = 1;
    Trigger trigger = {.mask = 1, .actor = 1, .owner = 5, .table = 1, .entry = 1};
    Link_DispatchTrigger(&trigger);
    trigger.owner = 6;
    Link_DispatchTrigger(&trigger);
    Test_Check(s_actor_calls == 1 && s_level_calls == 1, "the owning level runs the actor action");
    trigger.entry = 0;
    Link_DispatchTrigger(&trigger);
    trigger.table = 0;
    Link_DispatchTrigger(&trigger);
    Test_Check(s_actor_calls == 1 && s_level_calls == 1, "an empty table or entry runs nothing");

    trigger = (Trigger){.mask = 1, .owner = 6, .table = 1, .entry = 1};
    Link_DispatchMatchingTriggers(NULL, 0, 0, 1, 0, 0, NULL);
    Link_DispatchMatchingTriggers(NULL, INT_MIN, 0, 1, 0, 0, NULL);
    Link_DispatchMatchingTriggers(&trigger, 1, 2, 0, 0, 0, NULL);
    Link_DispatchMatchingTriggers(&trigger, 1, 0, 2, 0, 0, NULL);
    trigger.action = 1;
    Link_DispatchMatchingTriggers(&trigger, 1, 0, 1, 0, 0, NULL);
    Test_Check(s_level_calls == 1 && trigger.flags.bytes.state == 0,
               "no mask match or a spent trigger does nothing");
    trigger.action = 0;
    Link_DispatchMatchingTriggers(&trigger, 1, 0, 0, 0, 0, NULL);
    Test_Check(s_level_calls == 2 && s_stored == 1 && trigger.flags.bytes.state == 0x10,
               "a match fires");
    Link_DispatchMatchingTriggers(&trigger, 1, 0, 0, 0, 0, NULL);
    Test_Check(s_level_calls == 2, "a fired trigger does not fire again");

    trigger = (Trigger){.mask = 1, .table = 1, .entry = 1};
    trigger.flags.bytes.id = 255;
    Link_DispatchMatchingTriggers(&trigger, 1, 0, 1, 0, 0, NULL);
    Link_DispatchMatchingTriggers(&trigger, 1, 0, 1, 0, 0, NULL);
    Test_Check(s_secondary == 2 && s_stored == 2, "a counted trigger is stored once");

    g_world.mode = 4;
    trigger = (Trigger){.mask = 1};
    trigger.flags.bytes.state = 2;
    Link_DispatchMatchingTriggers(&trigger, 1, 0, 0, 0, 0, NULL);
    Test_Check(s_queued == 1 && s_level_calls == 2, "a timed trigger waits");
    g_world.mode = 0;

    LevelActor spawned = {0};
    spawned.flags = 0x80000;
    Link_DispatchActorLinks(&spawned, -1, NULL);
    Link_DispatchObjectLinks(NULL, -1, NULL);
    Test_Check(s_range_lookups == 0, "a spawned actor and no object have no links");
    u16 ids[1] = {0};
    spawned.flags = 0;
    Link_DispatchActorLinks(&spawned, -1, NULL);
    Link_DispatchObjectLinks(ids, -1, NULL);
    Test_Check(s_range_lookups == 2 && s_level_calls == 2, "an empty range dispatches nothing");
}

static void test_art_override(void) {
    FrontendInputSelector selector = {.mode = 0, .primaryButton = 0, .secondaryButton = 30};
    g_artsendTextureViewer.selector = &selector;
    g_textureVariationBypassEnabled = 0;
    Test_Check(Tengine_QueryArtsendOverride(0x103) == 0, "a disabled viewer overrides nothing");
    g_textureVariationBypassEnabled = 1;
    Test_Check(Tengine_QueryArtsendOverride(-1) == 0 && Tengine_QueryArtsendOverride(0) == 0 &&
                   Tengine_QueryArtsendOverride(0x100) == 0 &&
                   Tengine_QueryArtsendOverride(0x107) == 0 &&
                   Tengine_QueryArtsendOverride(INT_MAX) == 0,
               "an unknown selector gives 0");
    Test_Check(Tengine_QueryArtsendOverride(0x103) == 1 &&
                   Tengine_QueryArtsendOverride(0x104) == 1073741824,
               "a button selector gives its mask");
    static const int masks[] = {8, 4, 32, 4, 16, 4, 0, 0};
    static const u8 modes[] = {0, 1, 2, 3, 4, 5, 6, 255};
    for (size_t i = 0; i < sizeof modes; i++) {
        selector.mode = modes[i];
        Test_Check(Tengine_QueryArtsendOverride(0x105) == masks[i], "a mode gives its mask");
    }
}

int main(void) {
    Com_RngReseed(984);
    test_ports();
    test_combined_sticks();
    test_contpad();
    test_curve_rates();
    test_rumble();
    test_snapshot();
    test_matrix_pool();
    test_material();
    test_links();
    test_art_override();
    return 0;
}
