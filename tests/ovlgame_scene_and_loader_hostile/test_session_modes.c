/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The controller profiles, light and effect pools and render direction of a new
 * session, each set up again over memory full of the last one. The real units and lists run. */
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/CONTROLLER_STATUS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/RENDERSETTINGS.H"
#include "COMMON/RESULTS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "OVLGAME/OVLGAME_INITIALIZEDYNAMICLIGHTPOOL.H"
#include "SYSTEM/LIST.H"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

extern s16 Ovlgame_InitializeControllerSession(void);
extern s32 Ovlgame_ResetControllerProfile(ControllerProfile *profile, s32 port);
extern void Ovlgame_InitializeDynamicLightPool(struct CGameDynamicLight_t *pool);
extern void Ovlgame_InitializeSceneEffectPool(struct CAnimPool *pool);
extern void Ovlgame_InitializeRenderDirection(RenderSettings *settings);
extern void Effect_InitEffectPool(EffectSlotPool *pool);

Shared_Game g_gameSettings;
const f32 g_defaultEffectDirectionX = -0.5f;
const f32 g_defaultEffectDirectionY = 1.0f;
const f32 g_defaultEffectDirectionZ = 0.25f;
EffectDefinitionBounds g_defaultEffectDefinition;
EffectDefinitionBounds g_boundedEffectDefinition;
float g_effectDefinitionDefaultBounds = 122.88f;

struct RumbleNodePoolView g_controllerRumblePool;
char g_controllerRumbleNodes[4096];
signed char g_controllerPakFrontendState;
u8 g_controllerInputReady;
IN_ContStatus g_controllerQueryStatus[IN_PLAYERS];
u8 g_controllerPresenceBits[4];
s32 g_controllerAudioThreadId;
atomic_bool g_controllerReadLock;
short g_firstConnectedControllerPort;
u8 g_connectedControllerProfileCount;
int g_controllerPakState[IN_PLAYERS];
s32 g_controllerPakReinitializePending[IN_PLAYERS];
s32 g_controllerPakProbePending[IN_PLAYERS];
ControllerProfile g_controllerProfiles[IN_PLAYERS];
ControllerProfile g_combinedControllerProfile;

static unsigned connected_ports;
static int slots_set, definitions, normalized;

int Control_IsControllerConnected(int port) {
    Test_Check(port >= 0 && port < IN_PLAYERS, "only a real port is asked");
    return (int)((connected_ports >> (unsigned)port) & 1U);
}
void Control_DisableControllerPak(s32 port) {
    Test_Check(port >= 0 && port < IN_PLAYERS, "only a real pak is disabled");
}
void Rumble_InitPoolNodes(char *pool, char *nodes, s32 count) {
    (void)pool;
    (void)nodes;
    Test_Check(count == 3 || count == 8, "a rumble pool has its size");
}
void IN_PadStatusAll(IN_ContStatus status[IN_PLAYERS]) {
    memset(status, 0, IN_PLAYERS * sizeof *status);
}
uint8_t IN_PadPresence(void) {
    return (uint8_t)connected_ports;
}
void Graphu64_NormalizeVec3(f32 *components) {
    (void)components;
    normalized++;
}
void Playerai_InitializeCompactAnimationState(void *definition) {
    memset(definition, 0, sizeof(EffectDefinitionBounds));
    definitions++;
}
void InitializeEffectSlot(struct EffectSlot *slot) {
    (void)slot;
    slots_set++;
}

static void profiles(void) {
    static const s32 ports[] = {0, 3, 4, IN_PLAYERS - 1, IN_PLAYERS, 127, 128, INT_MAX};
    ControllerProfile *profile = malloc(sizeof *profile);
    Test_Check(profile != NULL, "a profile is allocated");
    connected_ports = (1U << (unsigned)IN_PLAYERS) - 1U;
    for (size_t i = 0; i < sizeof ports / sizeof ports[0]; i++) {
        memset(profile, 0xFF, sizeof *profile);
        const s32 connected = Ovlgame_ResetControllerProfile(profile, ports[i]);
        Test_Check(connected == (ports[i] < IN_PLAYERS), "a port past the pads is not connected");
        Test_Check(profile->port == (s8)ports[i] && profile->mode == 0 && profile->reset == 0 &&
                       profile->inputButtons == 0 && profile->pakTimer == 0.0f &&
                       profile->position.x == 0.0f && profile->stickY == 0,
                   "nothing of the last session stays");
        for (int b = 0; b < 32; b++) {
            Test_Check(profile->buttonHistory[b].repeat == 48 &&
                           profile->buttonHistory[b].held == 0 &&
                           profile->buttonHistory[b].taps == 0,
                       "every button history starts over");
        }
    }
    free(profile);

    for (unsigned mask = 0; mask < 16; mask++) {
        connected_ports = mask;
        int count = 0;
        int first = -1;
        for (int i = IN_PLAYERS - 1; i >= 0; i--) {
            if (mask & (1U << (unsigned)i)) {
                first = i;
                count++;
            }
            g_controllerPakState[i] = g_controllerPakProbePending[i] = INT_MAX;
        }
        Test_Check(Ovlgame_InitializeControllerSession() == first, "the lowest pad is the first");
        Test_Check(g_connectedControllerProfileCount == count && g_controllerInputReady == 1,
                   "a new session counts the pads again");
        Test_Check(g_controllerPakState[0] == 0 && g_controllerPakProbePending[3] == 0,
                   "no pak state stays");
    }
}

static void pools(void) {
    static struct CGameDynamicLight_t lights;
    static struct CAnimPool effects;
    static EffectSlotPool slots;
    memset(&lights, 0xFF, sizeof lights);
    memset(&effects, 0xFF, sizeof effects);
    memset(&slots, 0xFF, sizeof slots);
    for (int cycle = 0; cycle < 37; cycle++) {
        slots_set = definitions = 0;
        Ovlgame_InitializeDynamicLightPool(&lights);
        Ovlgame_InitializeSceneEffectPool(&effects);
        Effect_InitEffectPool(&slots);
        Test_Check(lights.m_FreeList.count == 8 && lights.m_ActiveList.count == 0,
                   "every light is free");
        Test_Check(lights.m_DLights[7].m_bEnabled == 0 && lights.m_DLights[7].m_ColorFade == 1.0f,
                   "every light is off");
        Test_Check(effects.FreeList.count == 32 && effects.UsedList.count == 0,
                   "every scene effect is free");
        Test_Check((void *)slots.free == (void *)slots.slots && slots.head == NULL &&
                       slots.tail == NULL && slots_set == EFFECT_SLOTS && definitions == 2,
                   "every effect slot is set up");
        Test_Check(g_boundedEffectDefinition.radius == 122.88f, "the bounds are set");
        /* Use one of each, so the next cycle starts from a used pool. */
        void *light = lights.m_FreeList.head;
        List_RemoveIntrusive(&lights.m_FreeList, light);
        List_AppendIntrusive(&lights.m_ActiveList, light);
    }
    RenderSettings settings;
    memset(&settings, 0xFF, sizeof settings);
    Ovlgame_InitializeRenderDirection(&settings);
    Test_Check(settings.direction.x == -0.5f && settings.direction.z == 0.25f &&
                   settings.ready == 1 && normalized == 1,
               "the default direction is normalized once");
}

int main(void) {
    profiles();
    pools();
    (void)puts("session_modes: ok");
    return 0;
}
