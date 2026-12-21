/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Regression test: on native PC builds, a controller port with both a persistent Controller Pak save
 * and a rumbling SDL gamepad must report Controller Pak ready (state 3), not Rumble Pak blocking the
 * save slot (state 2). A port with rumble and no Controller Pak still reports state 2. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"

extern void Note_ProbeStatus(s32 kind);
extern s32 Note_GetStatus(s32 index);
extern s32 Note_IsChannelReady(s32 index);

u8 g_controllerPakFrontendState;
u8 g_controllerPakChannelRecords[4 * 112];
u8 g_controllerReadStatusBytes[16];
u8 g_controllerSiMessageQueue[64];
s32 g_controllerPakChannelStates[4];
s32 g_controllerPakChannelStatuses[4];

static s32 mock_motor_ok[4];
static s32 mock_cpak_ok[4];

s32 Control_AcquireControllerLock(s32 a) { (void)a; return 0; }
void Control_ReadControllerStates(void) {}
void Control_ReleasePakLock(void) {}

s32 native_motor_init(u8 *mq, u8 *pfs, s32 channel)
{
    (void)mq;
    (void)pfs;
    return mock_motor_ok[channel] ? 0 : 11;
}

s32 Note_UpdateStatus(s32 channel)
{
    if (mock_cpak_ok[channel]) {
        g_controllerPakChannelStatuses[channel] = 0;
        return 1;
    }
    return 0;
}

int main(void)
{
    /* Port 0: both persistent Controller Pak AND built-in SDL gamepad rumble. */
    mock_motor_ok[0] = 1;
    mock_cpak_ok[0] = 1;
    Note_ProbeStatus(0);
    assert(g_controllerPakChannelStates[0] == 3);
    assert(Note_GetStatus(0) == 0);
    assert(Note_IsChannelReady(0) == 0);

    /* Port 1: built-in SDL gamepad rumble, no Controller Pak. */
    mock_motor_ok[1] = 1;
    mock_cpak_ok[1] = 0;
    Note_ProbeStatus(1);
    assert(g_controllerPakChannelStates[1] == 2);
    assert(Note_IsChannelReady(1) == 1);

    /* Port 2: Controller Pak only, no rumble. */
    mock_motor_ok[2] = 0;
    mock_cpak_ok[2] = 1;
    Note_ProbeStatus(2);
    assert(g_controllerPakChannelStates[2] == 3);
    assert(Note_GetStatus(2) == 0);

    /* Port 3: neither pak nor rumble. */
    mock_motor_ok[3] = 0;
    mock_cpak_ok[3] = 0;
    Note_ProbeStatus(3);
    assert(g_controllerPakChannelStates[3] == 1);

    puts("pak probe rumble coexistence ok");
    return 0;
}
