/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The frontend asks the controller poll for a status query every 60 frames (Tsmos_UpdateFrontend). The poll takes that
 * request as the reply of the exchange it left running. After a pak access (Note_ProbeStatus) no exchange runs, and a
 * request then must wait for the next one: a poll that waits for a reply nobody started holds the scheduler thread, and
 * with it every graphics task. The poll, the pak probe and the frontend update are the game's own objects. The serial
 * bus around them is a count of the exchanges started and not yet answered. */
#include <stdio.h>
#include <stdlib.h>

typedef signed char s8;
typedef unsigned char u8;
typedef int s32;
typedef unsigned int u32;
typedef float f32;

extern void Control_PollControllerPaks(void);
extern void Note_ProbeStatus(s32 kind);
extern void Tsmos_UpdateFrontend(void);

/* What the three objects read, sized past the strides and offsets they use. */
_Alignas(16) u8 g_controllerProfiles[0x1000];
_Alignas(16) u8 g_combinedControllerProfile[0x400];
_Alignas(16) u8 g_controllerPadData[64];
_Alignas(16) u8 g_controllerQueryStatus[64];
_Alignas(16) u8 g_controllerSiMessageQueue[64];
_Alignas(16) u8 g_controllerSiMessageBuffer[64];
_Alignas(16) u8 g_controllerReadMessageQueue[64];
_Alignas(16) u8 g_controllerRumblePool[64];
_Alignas(16) u8 g_controllerReadStatusBytes[16];
_Alignas(16) u8 g_controllerPakChannelRecords[4 * 112];
s32 g_controllerPakChannelStates[4];
s32 g_controllerPakChannelStatuses[4];
s32 g_controllerAudioThreadId;
u8 g_controllerInputReady = 1;
f32 g_controllerInputScale = 1.0f;
s8 g_controllerPakFrontendState;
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

static void fail(const char *why)
{
    fprintf(stderr, "frontend_query_after_pak_access: %s\n", why);
    exit(1);
}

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
s32 Control_IsAnyControllerPakEnabled(void) { return 0; }
s32 Control_IsControllerPakEnabled(s32 port) { (void)port; return 0; }
s32 Control_IsControllerPakPresent(s32 port) { (void)port; return 0; }
void Control_UpdateControllerRumble(void *profile) { (void)profile; }
void Rumble_RecycleFinishedEffectNodes(void *pool) { (void)pool; }
s32 Rumble_InitPoolNodes(void *pool, void *nodes, s32 count) { (void)pool; (void)nodes; (void)count; return 0; }

/* The pak lock as CONTROL.c keeps it, on the same queue the poll takes without blocking. */
s32 Control_AcquireControllerLock(s32 block) { return osRecvMesg(g_controllerReadMessageQueue, 0, block) == 0; }
void Control_ReleasePakLock(void) { osSendMesg(g_controllerReadMessageQueue, 0, 1); }
/* A pak access answers each of its own exchanges before it returns. */
s32 native_motor_init(void *mq, void *pfs, s32 channel) { (void)mq; (void)pfs; (void)channel; return 11; }
s32 Note_UpdateStatus(s32 channel) { (void)channel; return 0; }

/* The frontend screens around the update: owner 20 is scenario setup, no attract timer runs there. */
s32 GetMenuScreenOwner(void) { return 20; }
void ESmem_SwapFrameHeap(void) {}
void Menu_RouteElementEvent(s32 owner, s32 event, s32 a, s32 b, s32 c) { (void)owner; (void)event; (void)a; (void)b; (void)c; }
void Menu_DrawScreenStack(void) {}
void Node_EvictExpiredImages(void) {}
void N64Eng_AdvanceFrameCounter(void) {}
void Random_SetupRandomTeams(void) { fail("no match starts from scenario setup"); }
void Stage_StartConfiguredMatch(void) { fail("no match starts from scenario setup"); }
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
    /* The controller task starts in state 2 with nothing on the bus; its first poll starts the read. */
    g_controllerPakFrontendState = 2;
    Control_PollControllerPaks();
    Control_PollControllerPaks();
    if (running != 1 || g_controllerPakFrontendState != 0) fail("each poll leaves one read running");

    /* A pak access takes the running read's reply and leaves state 2; the query request falls before the next poll. */
    Note_ProbeStatus(0);
    if (running != 0 || g_controllerPakFrontendState != 2) fail("the pak access takes the running reply");
    query_request_due();
    Control_PollControllerPaks();
    if (running != 1 || g_controllerPakFrontendState != 0 || queries != 0)
        fail("the poll after a pak access starts its read and reads no status");

    /* With the read running the request is taken: the next poll reads the status on that reply. */
    query_request_due();
    if (g_controllerPakFrontendState != 1) fail("a query request with a read running is taken");
    Control_PollControllerPaks();
    if (running != 1 || g_controllerPakFrontendState != 0 || queries != 1) fail("the requested status is read once");
    puts("query request after a pak access waits for the next one");
    return 0;
}
