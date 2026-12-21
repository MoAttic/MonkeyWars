/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pause QUIT leaves the pause root for the Quit Game confirmation (screen 31). The switch destroys the pause menu, and
 * Frontend_DestroyPauseMenu restores the controller setup, which resets the rumble pak of every port that has one
 * (Control_ResetControllerPak). That reset is a pak access: it takes the reply of the read the poll left running and
 * leaves state 2. The confirmation runs the frontend update, which asks the poll for a status query every 60 frames.
 * A request that falls between the reset and the next poll must wait for the next one. A poll that takes it waits for a
 * serial reply nobody started and holds the scheduler thread, so game frames and graphics tasks stop on the pause root
 * while the menu reports owner 31. The pause destroy, the setup restore, the rumble reset, the poll and the frontend
 * update are the game's own objects. The serial bus around them is a count of the exchanges started and not answered. */
#include <stdio.h>
#include <stdlib.h>

typedef signed char s8;
typedef unsigned char u8;
typedef int s32;
typedef unsigned int u32;
typedef float f32;

extern s32 Frontend_DestroyPauseMenu(void);
extern void Control_PollControllerPaks(void);
extern void Tsmos_UpdateFrontend(void);

enum { PROFILE_BYTES = 548, CONFIRMATION_SCREEN = 31, GUEST_BASE = 0x80200000u };

/* The pak state and the controller lock queue 8 bytes above it are one PakQueueState in the game. */
_Alignas(16) u8 g_controllerPakQueueState[8 + 64];
__asm__(".globl g_controllerPakFrontendState\n.set g_controllerPakFrontendState, g_controllerPakQueueState\n"
        ".globl g_controllerReadMessageQueue\n.set g_controllerReadMessageQueue, g_controllerPakQueueState+8\n");
extern s8 g_controllerPakFrontendState;
extern u8 g_controllerReadMessageQueue[];

/* What the objects read, sized past the strides and offsets they use. */
_Alignas(16) u8 g_controllerProfiles[4 * PROFILE_BYTES + 0x400];
_Alignas(16) u8 g_controllerProfileModeBase[4 * PROFILE_BYTES];
s32 g_controllerSnapshotProfileValues[4];
s32 g_controllerSetupSaved;
_Alignas(16) u8 g_combinedControllerProfile[0x400];
_Alignas(16) u8 g_controllerPadData[64];
_Alignas(16) u8 g_controllerQueryStatus[64];
_Alignas(16) u8 g_controllerSiMessageQueue[64];
_Alignas(16) u8 g_controllerSiMessageBuffer[64];
_Alignas(16) u8 g_controllerRumblePool[64];
_Alignas(16) u8 g_controllerReadStatusBytes[16];
_Alignas(16) u8 g_controllerPakState[16];
_Alignas(16) u8 g_controllerPakProbePending[16];
_Alignas(16) u8 g_controllerPakReinitializePending[16];
_Alignas(16) u8 g_controllerPakEnabledBytes[16];
_Alignas(16) u8 g_gameSession[0x4000];
_Alignas(16) u8 g_world[0x40000];
f32 g_controllerRumbleUpdateInterval;
s32 g_controllerAudioThreadId;
u8 g_controllerInputReady = 1;
f32 g_controllerInputScale = 1.0f;
#if __SIZEOF_POINTER__ > 4
u32 g_pauseMenuState;
#else
void *g_pauseMenuState;
#endif
_Alignas(16) u8 g_gameSettings[0x1000];
s32 g_frontendActiveState = 1;
s32 g_frontendShutdownState[4];
struct { f32 value; s32 state; } g_frontendTimerState;
s32 g_frontendTransitionCountdown;
f32 g_frameElapsedTime;

/* The serial bus: exchanges started whose SI interrupt the game has not taken yet. */
static int running;
static int queries;
static int locked;
static int resets;

static void fail(const char *why)
{
    fprintf(stderr, "pause_quit_query_after_rumble_reset: %s\n", why);
    exit(1);
}

#if __SIZEOF_POINTER__ > 4
/* The profiles are the only guest records the rumble reset follows. */
u32 n64c_guest_word(const void *host)
{
    if (!host) return 0;
    const u8 *at = host;
    if (at < g_controllerProfiles || at >= g_controllerProfiles + sizeof g_controllerProfiles)
        fail("a guest word for a record that is not a controller profile");
    return GUEST_BASE + (u32)(at - g_controllerProfiles);
}
void *guest_pointer(u32 word)
{
    if (word < GUEST_BASE || word - GUEST_BASE >= sizeof g_controllerProfiles) return 0;
    return g_controllerProfiles + (word - GUEST_BASE);
}
void *n64c_guest_to_host(u32 word, u32 size) { (void)word; (void)size; return 0; }
#endif

s32 osRecvMesg(void *mq, void *msg, s32 flag)
{
    (void)msg;
    if (mq == g_controllerReadMessageQueue) {
        if (locked) {
            if (flag) fail("the controller lock is taken twice");
            return -1;
        }
        locked = 1;
        return 0;
    }
    if (mq != g_controllerSiMessageQueue) fail("a receive on a queue the controller code does not own");
    if (running == 0) {
        if (flag) fail("the poll waits for a serial reply with no exchange running");
        return -1;
    }
    --running;
    return 0;
}
#if __SIZEOF_POINTER__ > 4
s32 n64c_guest_osRecvMesg(void *mq, u32 *msg, s32 flag) { return osRecvMesg(mq, msg, flag); }
#endif
s32 osSendMesg(void *mq, void *msg, s32 flag)
{
    (void)msg; (void)flag;
    if (mq != g_controllerReadMessageQueue) fail("a send on a queue the controller code does not own");
    locked = 0;
    return 0;
}
s32 n64c_cont_start_read_data(void *mq) { (void)mq; ++running; return 0; }
s32 n64c_cont_start_query(void *mq) { (void)mq; ++running; return 0; }
void native_cont_bus_reset(void *mq, void *status) { (void)mq; (void)status; fail("no reset is asked for"); }
void n64c_cont_get_read_data(void *pads) { (void)pads; }
void n64c_cont_get_query(void *status) { (void)status; ++queries; }
s32 native_cont_rescan(void *mq, void *status) { (void)mq; (void)status; return 0; }
s32 osGetThreadId(void *thread) { (void)thread; return 1; }
void Rumble_RecycleFinishedEffectNodes(void *pool) { (void)pool; }
void Rumble_FreeAllPoolNodes(void *pool) { (void)pool; }
s32 Rumble_InitPoolNodes(void *pool, void *nodes, s32 count) { (void)pool; (void)nodes; (void)count; return 0; }
/* The motor calls answer each of their own exchanges before they return. */
s32 native_motor_init(void *mq, void *pfs, s32 channel) { (void)mq; (void)pfs; (void)channel; ++resets; return 0; }
u32 Control_StopMotorEuX(void *motor) { (void)motor; return 0; }
u32 native_motor_stop(void *motor) { (void)motor; return 0; }
u32 Control_StopMotorDe(void *motor) { (void)motor; return 0; }
/* A rumbling port asks the host for its motor level, never the serial bus. */
f32 Rumble_GetSpatialEffectLevel(void *pool, ...) { (void)pool; return 0.0f; }
int native_cont_rumble_level(int channel, float level) { (void)channel; (void)level; return 0; }
void Cache_FreeMemory(void *block) { (void)block; }
void Tsmos_SetModeOneFlag(s32 mode) { (void)mode; }

/* The frontend around the update while the confirmation is up: no attract timer runs there. */
s32 GetMenuScreenOwner(void) { return CONFIRMATION_SCREEN; }
void ESmem_SwapFrameHeap(void) {}
void Menu_RouteElementEvent(s32 owner, s32 event, s32 a, s32 b, s32 c) { (void)owner; (void)event; (void)a; (void)b; (void)c; }
void Menu_DrawScreenStack(void) {}
void Node_EvictExpiredImages(void) {}
void N64Eng_AdvanceFrameCounter(void) {}
void Random_SetupRandomTeams(void) { fail("no match starts from the Quit Game confirmation"); }
void Stage_StartConfiguredMatch(void) { fail("no match starts from the Quit Game confirmation"); }
int Frontend_RunRunnerRequest(int owner) { (void)owner; return 0; }
void Tsmos_SetIdleTimer(f32 value) { (void)value; }
void Tsmos_ShutdownFrontend(void) {}

/* One frontend frame on which the 60 frame countdown runs out. */
static void query_request_due(void)
{
    g_frontendTimerState.state = 1;
    g_frontendTransitionCountdown = 1;
    Tsmos_UpdateFrontend();
}

int main(void)
{
    /* The match left the poll in state 0 with its read running. */
    g_controllerPakFrontendState = 2;
    Control_PollControllerPaks();
    Control_PollControllerPaks();
    if (running != 1 || g_controllerPakFrontendState != 0) fail("each poll leaves one read running");

    /* Port 1 has a rumble pak and the pause menu saved the controller setup when it opened. QUIT destroys it. */
    *(s32 *)g_controllerProfiles = 1;
    g_controllerSetupSaved = 1;
    Frontend_DestroyPauseMenu();
    if (resets == 0) fail("the pause destroy resets the rumble pak");
    if (running != 0 || g_controllerPakFrontendState != 2) fail("the rumble reset takes the running reply");

    /* The confirmation's first frontend frame runs the countdown out before the scheduler polls again. */
    query_request_due();
    Control_PollControllerPaks();
    if (running != 1 || g_controllerPakFrontendState != 0 || queries != 0)
        fail("the poll after the rumble reset starts its read and reads no status");

    /* With the read running the next request is taken and the status is read on that reply. */
    query_request_due();
    if (g_controllerPakFrontendState != 1) fail("a query request with a read running is taken");
    Control_PollControllerPaks();
    if (running != 1 || g_controllerPakFrontendState != 0 || queries != 1) fail("the requested status is read once");
    puts("pause quit query request after the rumble reset waits for the next one");
    return 0;
}
