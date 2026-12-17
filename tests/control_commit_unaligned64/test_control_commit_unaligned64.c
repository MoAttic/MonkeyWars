/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Regression test for x86_64 unaligned 16-byte SSE store faults in Control_CommitControllerInputs
 * and Control_CommitProfileInput. On N64 RDRAM, g_controllerProfiles sits at 0x8010F328 (8 mod 16),
 * with sizeof(ControllerProfile) == 548 (0x224), so element 1 inputPressedButtons..inputHistory[2]
 * sits at offset 0x240 from g_controllerProfiles. If the compiler assumes 16-byte SysV large-array
 * alignment, an aligned movaps store at +0x240 or +0x680 traps with SIGSEGV SI_KERNEL. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/WORLD.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64-bit x86_64 alignment path"
#endif

/* Place g_controllerProfiles at an 8-mod-16 address, matching N64 RDRAM 0x8010F328. */
__asm__(
    ".pushsection .bss.test_unaligned_profiles,\"aw\",@nobits\n"
    ".balign 16\n"
    "test_controller_profiles_backing:\n"
    ".skip 8\n"
    ".globl g_controllerProfiles\n"
    ".type g_controllerProfiles,@object\n"
    ".size g_controllerProfiles,2192\n"
    "g_controllerProfiles:\n"
    ".skip 2192\n"
    ".popsection\n"
);

/* Place g_combinedControllerProfile at a 4-mod-16 address as well to exercise unaligned stores there. */
__asm__(
    ".pushsection .bss.test_unaligned_combined,\"aw\",@nobits\n"
    ".balign 16\n"
    "test_combined_profile_backing:\n"
    ".skip 4\n"
    ".globl g_combinedControllerProfile\n"
    ".type g_combinedControllerProfile,@object\n"
    ".size g_combinedControllerProfile,548\n"
    "g_combinedControllerProfile:\n"
    ".skip 548\n"
    ".popsection\n"
);

u8 g_controllerInputReady = 1;
float g_controllerInputScale = 1.0f;

static unsigned menu_serial = 0;
static s32 frontend_active = 0;
static s32 controller_state_active = 0;
static int consume_calls = 0;
static u16 consumed_buttons[4];
static int dispatch_calls = 0;
static void *dispatched_profiles[4];

unsigned n64c_menu_input_serial(void) {
    return menu_serial;
}

void n64c_cont_consume_buttons(int port, u16 buttons) {
    assert(port >= 0 && port < 4);
    consumed_buttons[port] = buttons;
    consume_calls++;
}

s32 Tsmos_IsFrontendActive(void) {
    return frontend_active;
}

s32 Tsmos_IsControllerStateActive(void) {
    return controller_state_active;
}

void Controller_DispatchControllerProfileChanges(void *controllerProfile) {
    assert(dispatch_calls < 4);
    dispatched_profiles[dispatch_calls++] = controllerProfile;
}

static void seed_profile(ControllerProfile *p, s32 connected, s8 sx, s8 sy, s32 old_btn, s32 in_btn, u32 in_pressed,
                         s32 h0, s32 h1, s32 h2) {
    memset(p, 0, sizeof *p);
    p->connected = connected;
    p->stickX = sx;
    p->stickY = sy;
    p->buttons = old_btn;
    p->inputPreviousButtons = 0x55AA;
    p->inputButtons = in_btn;
    p->inputPressedButtons = in_pressed;
    p->inputHistory[0] = h0;
    p->inputHistory[1] = h1;
    p->inputHistory[2] = h2;
}

static void check_profile_commit_result(const ControllerProfile *p, s8 sx, s8 sy, s32 old_btn, s32 in_btn,
                                        u32 in_pressed, s32 h0, s32 h1, s32 h2) {
    assert(p->previousStickX == sx);
    assert(p->previousStickY == sy);
    assert(p->previousButtons == old_btn);
    assert(p->buttons == in_btn);
    assert(p->pressedButtons == in_pressed);
    assert(p->history[0] == h0);
    assert(p->history[1] == h1);
    assert(p->buttonState == (u32)h2);
    assert(p->inputPressedButtons == 0);
    assert(p->inputHistory[0] == 0);
    assert(p->inputHistory[1] == 0);
    assert(p->inputHistory[2] == 0);
}

static void test_commit_profile_unaligned_pointers(void) {
    static const size_t offsets[4] = { 0, 4, 8, 12 };
    size_t i;

    for (i = 0; i < 4; i++) {
        size_t off = offsets[i];
        unsigned char *raw = malloc(sizeof(ControllerProfile) + 32);
        uintptr_t base;
        ControllerProfile *p;
        assert(raw != NULL);
        base = ((uintptr_t)raw + 15u) & ~(uintptr_t)15u;
        p = (ControllerProfile *)(base + off);
        assert(((uintptr_t)p & 15u) == off);

        seed_profile(p, 1, (s8)(10 + (int)i), (s8)(-20 - (int)i), 0x100 + (s32)i, 0x200 + (s32)i, 0x300u + (u32)i,
                     0x400 + (s32)i, 0x500 + (s32)i, 0x600 + (s32)i);
        Control_CommitProfileInput(p);
        check_profile_commit_result(p, (s8)(10 + (int)i), (s8)(-20 - (int)i), 0x100 + (s32)i, 0x200 + (s32)i,
                                    0x300u + (u32)i, 0x400 + (s32)i, 0x500 + (s32)i, 0x600 + (s32)i);
        free(raw);
    }
}

static void test_commit_controller_inputs_unaligned_globals(void) {
    int i;

    assert(sizeof(ControllerProfile) == 548);
    assert(((uintptr_t)g_controllerProfiles & 15u) == 8u);
    assert(((uintptr_t)&g_combinedControllerProfile & 15u) == 4u);

    /* Pass 1: all four slots connected, same menu serial (0), frontend active. */
    menu_serial = 0;
    frontend_active = 1;
    controller_state_active = 1;
    g_controllerInputReady = 1;
    g_controllerInputScale = 1.0f;
    consume_calls = 0;
    dispatch_calls = 0;
    memset(consumed_buttons, 0, sizeof consumed_buttons);
    memset(&g_combinedControllerProfile, 0, sizeof g_combinedControllerProfile);

    for (i = 0; i < 4; i++) {
        seed_profile(&g_controllerProfiles[i], 1, (s8)(10 * (i + 1)), (s8)(-5 * (i + 1)), 0x10 + i, 0x1000 + i,
                     0x2000u + (u32)i, 0x30 + i, 0x40 + i, 0x50 + i);
    }
    g_combinedControllerProfile.inputButtons = 0x7777;
    g_combinedControllerProfile.inputPressedButtons = 0x8888u;
    g_combinedControllerProfile.inputHistory[0] = 11;
    g_combinedControllerProfile.inputHistory[1] = 22;
    g_combinedControllerProfile.inputHistory[2] = 33;

    Control_CommitControllerInputs();

    for (i = 0; i < 4; i++) {
        check_profile_commit_result(&g_controllerProfiles[i], (s8)(10 * (i + 1)), (s8)(-5 * (i + 1)), 0x10 + i,
                                    0x1000 + i, 0x2000u + (u32)i, 0x30 + i, 0x40 + i, 0x50 + i);
        assert(consumed_buttons[i] == (u16)(0x1000 + i));
        assert(dispatched_profiles[i] == &g_controllerProfiles[i]);
    }
    assert(consume_calls == 4);
    assert(dispatch_calls == 4);
    /* Combined stick sum: x = 10+20+30+40 = 100 -> clamped to 80; y = -5-10-15-20 = -50. */
    assert(g_combinedControllerProfile.previousStickX == 80);
    assert(g_combinedControllerProfile.previousStickY == -50);
    assert(g_combinedControllerProfile.buttons == 0x7777);
    assert(g_combinedControllerProfile.pressedButtons == 0x8888u);
    assert(g_combinedControllerProfile.history[0] == 11);
    assert(g_combinedControllerProfile.history[1] == 22);
    assert(g_combinedControllerProfile.buttonState == 33u);
    assert(g_combinedControllerProfile.inputPressedButtons == 0);
    assert(g_combinedControllerProfile.inputHistory[0] == 0);
    assert(g_combinedControllerProfile.inputHistory[1] == 0);
    assert(g_combinedControllerProfile.inputHistory[2] == 0);

    /* Pass 2: menu context change triggers Control_ClearInputSample on all 4 slots and combined profile. */
    menu_serial = 1;
    frontend_active = 0;
    consume_calls = 0;
    dispatch_calls = 0;
    for (i = 0; i < 4; i++) {
        seed_profile(&g_controllerProfiles[i], 1, 50, -50, 0x20 + i, 0x300 + i, 0x400u + (u32)i, 1, 2, 3);
    }
    seed_profile(&g_combinedControllerProfile, 1, 40, -40, 0x99, 0x88, 0x77u, 4, 5, 6);

    Control_CommitControllerInputs();

    for (i = 0; i < 4; i++) {
        check_profile_commit_result(&g_controllerProfiles[i], 0, 0, 0x20 + i, 0, 0, 0, 0, 0);
        assert(g_controllerProfiles[i].inputPreviousButtons == 0);
        assert(g_controllerProfiles[i].inputButtons == 0);
    }
    check_profile_commit_result(&g_combinedControllerProfile, 0, 0, 0x99, 0, 0, 0, 0, 0);
    assert(dispatch_calls == 0);

    /* Pass 3: disconnected slot 1 triggers Control_ClearInputSample on slot 1 (+0x240) only. */
    consume_calls = 0;
    for (i = 0; i < 4; i++) {
        seed_profile(&g_controllerProfiles[i], i != 1 ? 1 : 0, -30, 30, 0x50 + i, 0x60 + i, 0x70u + (u32)i, 7, 8, 9);
    }

    Control_CommitControllerInputs();

    check_profile_commit_result(&g_controllerProfiles[1], 0, 0, 0x51, 0, 0, 0, 0, 0);
    for (i = 0; i < 4; i++) {
        if (i == 1) continue;
        check_profile_commit_result(&g_controllerProfiles[i], -30, 30, 0x50 + i, 0x60 + i, 0x70u + (u32)i, 7, 8, 9);
    }
    assert(consume_calls == 3);
    /* Three connected slots: x = -90 -> clamped to -80; y = 90 -> clamped to 80. */
    assert(g_combinedControllerProfile.previousStickX == -80);
    assert(g_combinedControllerProfile.previousStickY == 80);
}

int main(void) {
    test_commit_profile_unaligned_pointers();
    test_commit_controller_inputs_unaligned_globals();
    puts("control_commit_unaligned64: ok");
    return 0;
}
