/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verifies that holding Tab / wheel button drives the native CBarrel weapon wheel
   (TeamSelect_InitWeaponChoices, TeamSelect_UpdateDraftPanel) with mouse and right stick
   highlighting plus release to equip, and that Dpad Left/Right cycle carried weapons. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VECTOR4F.H"
#include "CONTPAD/CONTPAD.H"
#include "FX/CONTROLLER_INPUT.H"
#include "MENU/TEAMMENU.H"
#include "PORT/MOUSE_LOOK.H"
#include "TYPES.H"
#include "input/in_look_host.h"
#include "weapon_select.h"

extern void ContPad_BuildControllerState(ControllerInput *input, Player *player);
extern int ContPad_NativeWeaponWheelHeld(const void *player);
extern void TeamSelect_UpdateDraftPanel(void *state, void *player, s32 unused2);
extern void TeamSelect_ResetWeaponWheel(CBarrel *menu);

#define GUEST_BASE 0x80100000u

static struct {
    SharedPlayer player;
    AiProfile profile;
    ControllerInput input;
    WeaponInfo weaponInfo[22];
} arena;

#undef g_controllerProfiles
_Alignas(struct ControllerProfile) unsigned char g_controllerProfiles[sizeof(struct ControllerProfile[4])];
#define g_controllerProfiles STORAGE_VIEW(g_controllerProfiles, struct ControllerProfile[4])

void *guest_pointer(unsigned int word) {
    if (word >= GUEST_BASE && word - GUEST_BASE < sizeof arena)
        return (char *)&arena + (word - GUEST_BASE);
    if (word >= GUEST_BASE + 0x10000u && word - (GUEST_BASE + 0x10000u) < sizeof g_controllerProfiles)
        return (char *)g_controllerProfiles + (word - (GUEST_BASE + 0x10000u));
    return 0;
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    if ((const char *)host >= (const char *)&arena && (const char *)host < (const char *)&arena + sizeof arena)
        return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
    if ((const char *)host >= (const char *)g_controllerProfiles &&
        (const char *)host < (const char *)g_controllerProfiles + sizeof g_controllerProfiles)
        return (unsigned int)((const char *)host - (const char *)g_controllerProfiles) + GUEST_BASE + 0x10000u;
    return 0;
}

f32 g_frameElapsedTime = 0.5f;
f32 g_weaponWheelInitialSlotScale = 1.0f;
f32 g_weaponWheelResetAngleStep = 0.5235988f;
f32 g_weaponWheelPositiveAnglePeriod = 6.283186f;
f32 g_weaponWheelNegativeAnglePeriod = 6.283186f;
f32 g_weaponWheelScalePoolPrefix[2] = {1.0f, 1.0f};
Shared_Game g_gameSettings;
ButtonRemap g_controllerButtonRemap[1] = {{0, 0}};
N64cGuestPtr g_weaponInfoByType[22];
N64cGuestPtr g_displayListCursor;

static WeaponWheelInput fake_weapon_input;
static IN_ModernInput fake_modern_input;
static int staged_look_calls;

int mwui_control_scheme(void) { return 2; }
int IN_LookCurrentScheme(int port) { (void)port; return 2; }
int IN_LookScheme(int port, int scheme) { (void)port; (void)scheme; return 1; }
unsigned UI_MenuCurrent(void) { return 0; }
IN_ModernInput IN_ModernInputRead(int port) { (void)port; return fake_modern_input; }
void IN_LookStage(int port, NativeMouseLook look) { (void)port; (void)look; staged_look_calls++; }
void IN_LookDeferMouse(int port, NativeMouseLook mouse) { (void)port; (void)mouse; }
WeaponWheelInput IN_TakeWeaponInput(int port) {
    WeaponWheelInput out = fake_weapon_input;
    (void)port;
    fake_weapon_input.pressed = 0;
    fake_weapon_input.direct = 0;
    fake_weapon_input.cancel = 0;
    fake_weapon_input.mouse_x = 0.0f;
    fake_weapon_input.mouse_y = 0.0f;
    return out;
}

s32 Playerai_PlayerHasAmmoForWeapon(void *player, s32 weapon) {
    Shared_ActorView *actor = (Shared_ActorView *)player;
    if (weapon < 0 || weapon >= 22) return 0;
    return weapon == 0 || actor->actions[weapon].kind != 0;
}
s16 Playerai_GetWeaponAmmo(void *actor, s32 weaponId) { (void)actor; (void)weaponId; return 50; }
s32 Weaponai_NextAvailableWeapon(void *player) { (void)player; return 0; }
s32 Playerai_IsRoundEndState(void *player) { (void)player; return 0; }
s32 Cinema_IsSequenceActive(void) { return 0; }
s16 Weapon_PickRandomArmedWeapon(void *player) { (void)player; return 0; }
s32 Rumble_SetEffectOwnerSlot(s32 a, s32 b) { (void)a; (void)b; return 0; }
void SoundElement_PlayFlatSound(s32 id) { (void)id; }
f32 Graphu64_DecayToZero(f32 v, f32 s) { (void)s; return v; }
f32 Graphu64_ApproachValue(f32 c, f32 t, f32 s) { (void)c; (void)s; return t; }
void Graphu64_IdentityMatrix(Matrix *m) { memset(m, 0, sizeof *m); }
void RollMatrix(Matrix *m, f32 a) { (void)m; (void)a; }
void Graphu64_TransformPoint(Matrix *m, CVector3 *in, CVector3 *out) { (void)m; *out = *in; }
void Graphu64_WrapPeriodicValue(f32 *v) { (void)v; }
void Onscrn_SetupSpriteMode(s32 a) { (void)a; }
void Onscrn_SetSpriteEnvColor(s32 r, s32 g, s32 b, s32 a) { (void)r; (void)g; (void)b; (void)a; }
void OnScreen_GetImageDimensions(s32 a, s32 b, s32 *w, s32 *h) { (void)a; (void)b; *w = 32; *h = 32; }
void OnScreen_DrawSpriteResource(s32 a, s32 b, f32 x, f32 y, f32 sx, f32 sy, s32 c) {
    (void)a; (void)b; (void)x; (void)y; (void)sx; (void)sy; (void)c;
}
f32 Math_Cosf(f32 x) { return cosf(x); }

static CBarrel *barrel_of(void) {
    return (CBarrel *)(void *)&arena.player.views5E8.view938_162.weaponWheel;
}

static void setup_player(unsigned serial) {
    int i;
    memset(&arena, 0, sizeof arena);
    memset(g_controllerProfiles, 0, sizeof g_controllerProfiles);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    for (i = 0; i < 22; ++i) {
        arena.weaponInfo[i].alternate = -1;
        GUEST_SET(g_weaponInfoByType[i], &arena.weaponInfo[i]);
    }
    Player *p = (Player *)&arena.player;
    Shared_ActorView *actor = (Shared_ActorView *)&arena.player;
    GUEST_SET(p->profile, &arena.profile);
    GUEST_SET(p->weaponAnimation, &g_controllerProfiles[0]);
    GUEST_SET(arena.input.controller, &g_controllerProfiles[0]);
    arena.profile.controlMode = 2;
    actor->health = 100 << 8;
    for (i = 0; i < 22; ++i) {
        actor->actions[i].kind = 0;
        actor->actions[i].category = -1;
    }
    /* Slot 0 (12 o'clock): weapon 0 (Warhammer)
       Slot 2 (3 o'clock):  weapon 3 (Shotgun)
       Slot 4 (6 o'clock):  weapon 5 (Plasma)
       Slot 6 (9 o'clock):  weapon 7 (Crossbow) */
    actor->actions[0].kind = 1; actor->actions[0].category = 0;
    actor->actions[3].kind = 1; actor->actions[3].category = 2;
    actor->actions[5].kind = 1; actor->actions[5].category = 4;
    actor->actions[7].kind = 1; actor->actions[7].category = 6;
    actor->selectedAction = 0;
    actor->nextWeapon = 0;
    TeamSelect_ResetWeaponWheel(barrel_of());
    fake_weapon_input = (WeaponWheelInput){.serial = serial, .active = 1};
    fake_modern_input = (IN_ModernInput){.has_sample = 1};
    staged_look_calls = 0;
}

static void step_frame(void) {
    ContPad_BuildControllerState(&arena.input, (Player *)&arena.player);
    TeamSelect_UpdateDraftPanel(&arena.player.views5E8.view938_162.weaponWheel, &arena.player, 0);
}

static void test_tab_hold_mouse_select_and_release(void) {
    setup_player(1);
    Shared_ActorView *actor = (Shared_ActorView *)&arena.player;
    Player *p = (Player *)&arena.player;
    CBarrel *barrel = barrel_of();

    /* Hold Tab: opens native CBarrel immediately without locking player movement. */
    fake_weapon_input.held = 1;
    fake_weapon_input.pressed = 1;
    step_frame();
    assert(ContPad_NativeWeaponWheelHeld(p) == 1);
    assert(p->locked == 0);
    assert(barrel->m_Mode == 1);
    assert(barrel->m_Selected == 0);
    assert(barrel->m_WeaponList[0].m_Weapon == 0);
    assert(barrel->m_WeaponList[2].m_Weapon == 3);
    assert(barrel->m_WeaponList[4].m_Weapon == 5);
    assert(barrel->m_WeaponList[6].m_Weapon == 7);

    /* Advance frames: m_Alpha reaches 1.0, m_Mode transitions 1 -> 2 and stays open. */
    step_frame();
    assert(barrel->m_Mode == 2);
    assert(barrel->m_Alpha == 1.0f);
    assert(barrel->m_Glow > 0.0f);

    /* Left stick movement while holding Tab must not hijack m_Selected. */
    g_controllerProfiles[0].previousStickX = -80;
    g_controllerProfiles[0].previousStickY = 0;
    step_frame();
    assert(barrel->m_Mode == 2);
    assert(barrel->m_Selected == 0);

    /* Move mouse right (+30, 0): highlights slot 2 (weapon 3 at 3 o'clock). */
    fake_weapon_input.mouse_x = 30.0f;
    fake_weapon_input.mouse_y = 0.0f;
    step_frame();
    assert(barrel->m_Selected == 2);
    assert(actor->nextWeapon == 0); /* Not equipped until release. */

    /* Release Tab: equips weapon 3 and transitions native barrel to closing (m_Mode == 3). */
    fake_weapon_input.held = 0;
    step_frame();
    assert(ContPad_NativeWeaponWheelHeld(p) == 0);
    assert(actor->nextWeapon == 3);
    assert(barrel->m_Mode == 3);

    /* Fade out finishes back to closed (m_Mode == 0). */
    int f;
    for (f = 0; f < 10; ++f) step_frame();
    assert(barrel->m_Mode == 0);
    assert(barrel->m_Alpha == 0.0f);
}

static void test_stick_highlight_and_cancel(void) {
    setup_player(2);
    Shared_ActorView *actor = (Shared_ActorView *)&arena.player;
    CBarrel *barrel = barrel_of();

    /* Hold wheel button + right stick down (6 o'clock -> slot 4, weapon 5). */
    fake_weapon_input.held = 1;
    fake_weapon_input.pressed = 1;
    fake_weapon_input.stick_x = 0.0f;
    fake_weapon_input.stick_y = 1.0f;
    step_frame();
    assert(barrel->m_Selected == 4);

    /* Release equips weapon 5. */
    fake_weapon_input.held = 0;
    fake_weapon_input.stick_y = 0.0f;
    step_frame();
    assert(actor->nextWeapon == 5);

    /* Right stick takes over cleanly even after prior mouse drift during the same hold,
     * returning the stick to center retains the highlighted sector, and releasing commits it. */
    actor->selectedAction = 5;
    fake_weapon_input.held = 1;
    fake_weapon_input.pressed = 1;
    fake_weapon_input.mouse_x = 40.0f; /* mouse points 3 o'clock -> slot 2 (weapon 3) */
    fake_weapon_input.mouse_y = 0.0f;
    fake_weapon_input.stick_x = 0.0f;
    fake_weapon_input.stick_y = 0.0f;
    staged_look_calls = 0;
    step_frame();
    assert(barrel->m_Selected == 2);
    assert(staged_look_calls == 0);
    /* Now move right stick left (9 o'clock -> slot 6, weapon 7) with zero mouse motion. */
    fake_weapon_input.stick_x = -1.0f;
    fake_weapon_input.stick_y = 0.0f;
    step_frame();
    assert(barrel->m_Selected == 6);
    assert(staged_look_calls == 0);
    /* Return right stick to center while still holding L2: keeps slot 6 highlighted. */
    fake_weapon_input.stick_x = 0.0f;
    fake_weapon_input.stick_y = 0.0f;
    step_frame();
    assert(barrel->m_Selected == 6);
    /* Release L2: commits weapon 7. */
    fake_weapon_input.held = 0;
    step_frame();
    assert(actor->nextWeapon == 7);

    /* Holding L2 without moving stick and releasing keeps current weapon unchanged. */
    actor->selectedAction = 7;
    actor->nextWeapon = 7;
    fake_weapon_input.held = 1;
    fake_weapon_input.pressed = 1;
    step_frame();
    assert(barrel->m_Selected == 6);
    fake_weapon_input.held = 0;
    step_frame();
    assert(actor->nextWeapon == 7);

    /* Now reopen, highlight right (3 o'clock -> slot 2, weapon 3), and cancel with Escape. */
    actor->selectedAction = 5;
    actor->nextWeapon = 5;
    fake_weapon_input.held = 1;
    fake_weapon_input.pressed = 1;
    fake_weapon_input.stick_x = 1.0f;
    fake_weapon_input.stick_y = 0.0f;
    step_frame();
    assert(barrel->m_Selected == 2);
    fake_weapon_input.held = 0;
    fake_weapon_input.cancel = 1;
    step_frame();
    assert(actor->nextWeapon == 5); /* Unchanged on cancel. */
    assert(barrel->m_Mode == 3);
}

static void test_dpad_left_right_cycle_weapons(void) {
    setup_player(3);
    Shared_ActorView *actor = (Shared_ActorView *)&arena.player;

    /* Dpad Right (0x0100 = NEXT_WEAPON) cycles up: 0 -> 3 -> 5 -> 7 -> 0. */
    g_controllerProfiles[0].pressedButtons = 0x0100;
    g_controllerProfiles[0].buttons = 0x0100;
    step_frame();
    assert(actor->nextWeapon == 3);
    assert((arena.input.pressedButtons & 0x0300) == 0);
    actor->selectedAction = 3;

    g_controllerProfiles[0].pressedButtons = 0x0100;
    step_frame();
    assert(actor->nextWeapon == 5);
    actor->selectedAction = 5;

    /* Dpad Left (0x0200 = PREVIOUS_WEAPON) cycles down: 5 -> 3 -> 0 -> 7. */
    g_controllerProfiles[0].pressedButtons = 0x0200;
    g_controllerProfiles[0].buttons = 0x0200;
    step_frame();
    assert(actor->nextWeapon == 3);
    assert((arena.input.pressedButtons & 0x0300) == 0);
    actor->selectedAction = 3;

    g_controllerProfiles[0].pressedButtons = 0x0200;
    step_frame();
    assert(actor->nextWeapon == 0);
    actor->selectedAction = 0;

    g_controllerProfiles[0].pressedButtons = 0x0200;
    step_frame();
    assert(actor->nextWeapon == 7);
}

/* Card aJvRjLE089Rz: selectedAction only moves when the weapon state machine reaches its idle switch, so while a switch
   is pending (or blocked) every tap anchored on selectedAction recomputed the same target and cycling never advanced
   until the wheel set an absolute target. Taps must walk on from the pending nextWeapon. */
static void test_cycle_walks_from_pending_switch(void) {
    setup_player(4);
    Shared_ActorView *actor = (Shared_ActorView *)&arena.player;

    /* selectedAction stays 0 throughout: the switch never lands. */
    g_controllerProfiles[0].pressedButtons = 0x0100;
    step_frame();
    assert(actor->nextWeapon == 3);
    g_controllerProfiles[0].pressedButtons = 0x0100;
    step_frame();
    assert(actor->nextWeapon == 5);
    g_controllerProfiles[0].pressedButtons = 0x0100;
    step_frame();
    assert(actor->nextWeapon == 7);
    g_controllerProfiles[0].pressedButtons = 0x0200;
    step_frame();
    assert(actor->nextWeapon == 5);

    /* A pending weapon that left the inventory falls back to the equipped weapon. */
    actor->nextWeapon = 9;
    g_controllerProfiles[0].pressedButtons = 0x0100;
    step_frame();
    assert(actor->nextWeapon == 3);
}

static void open_wheel(void) {
    fake_weapon_input.held = 1;
    fake_weapon_input.pressed = 1;
    step_frame();
    fake_weapon_input.pressed = 0;
}

/* A mouse offset inside WHEEL_MOUSE_DEAD of the centre picks nothing, and the offset adds up across frames. */
static void test_mouse_dead_zone_accumulates(void) {
    setup_player(5);
    CBarrel *barrel = barrel_of();
    open_wheel();
    assert(barrel->m_Selected == 0);
    fake_weapon_input.mouse_x = 5.0f;
    step_frame();
    assert(barrel->m_Selected == 0);
    fake_weapon_input.mouse_x = 3.0f;
    step_frame();
    assert(barrel->m_Selected == 0);
    fake_weapon_input.mouse_x = 3.0f; /* 11 units in all: past the dead zone, 3 o'clock */
    step_frame();
    assert(barrel->m_Selected == 2);
}

/* The mouse offset is held inside WHEEL_MOUSE_RADIUS, so a huge swing is undone by a short move back. */
static void test_mouse_offset_is_clamped(void) {
    setup_player(6);
    CBarrel *barrel = barrel_of();
    open_wheel();
    fake_weapon_input.mouse_x = 1000.0f;
    step_frame();
    assert(barrel->m_Selected == 2);
    fake_weapon_input.mouse_x = -150.0f; /* 96 - 150 = -54: 9 o'clock only when the first swing was clamped */
    step_frame();
    assert(barrel->m_Selected == 6);
}

/* A stick under WHEEL_STICK_DEAD picks nothing, a stick past it does. */
static void test_stick_dead_zone(void) {
    setup_player(7);
    CBarrel *barrel = barrel_of();
    open_wheel();
    fake_weapon_input.stick_x = 0.25f;
    step_frame();
    assert(barrel->m_Selected == 0);
    fake_weapon_input.stick_x = 0.35f;
    step_frame();
    assert(barrel->m_Selected == 2);
}

/* A number key picks the nth carried weapon at once, and a key past the carried count does nothing. */
static void test_number_key_direct_pick(void) {
    setup_player(8);
    Shared_ActorView *actor = (Shared_ActorView *)&arena.player;
    fake_weapon_input.direct = 3;
    step_frame();
    assert(actor->nextWeapon == 5);
    fake_weapon_input.direct = 9;
    step_frame();
    assert(actor->nextWeapon == 5);
    assert(ContPad_NativeWeaponWheelHeld((Player *)&arena.player) == 0);
    _Static_assert(WEAPON_NUMBER_KEYS == 10 && WEAPON_TYPES == 22 && WEAPON_PORTS == 4, "weapon wheel sizes");
}

/* A hold that was already down when the gesture began stays blocked until it is let go. */
static void test_hold_before_gesture_is_blocked(void) {
    setup_player(9);
    fake_weapon_input.held = 1;
    step_frame();
    assert(ContPad_NativeWeaponWheelHeld((Player *)&arena.player) == 0);
    assert(barrel_of()->m_Mode == 0);
    fake_weapon_input.held = 0;
    step_frame();
    open_wheel();
    assert(ContPad_NativeWeaponWheelHeld((Player *)&arena.player) == 1);
}

/* The wheel closes without equipping when input goes inactive, the player is locked or the player is dead. */
static void test_wheel_closes_when_play_stops(void) {
    Player *p = (Player *)&arena.player;
    Shared_ActorView *actor = (Shared_ActorView *)&arena.player;
    int reason;
    for (reason = 0; reason < 3; ++reason) {
        setup_player(10 + reason);
        open_wheel();
        assert(ContPad_NativeWeaponWheelHeld(p) == 1);
        fake_weapon_input.mouse_x = 40.0f;
        step_frame();
        assert(barrel_of()->m_Selected == 2);
        if (reason == 0) fake_weapon_input.active = 0;
        if (reason == 1) p->locked = 1;
        if (reason == 2) actor->health = 0;
        step_frame();
        assert(ContPad_NativeWeaponWheelHeld(p) == 0);
        assert(barrel_of()->m_Mode == 3);
        assert(actor->nextWeapon == 0);
    }
}

int main(void) {
    test_mouse_dead_zone_accumulates();
    test_mouse_offset_is_clamped();
    test_stick_dead_zone();
    test_number_key_direct_pick();
    test_hold_before_gesture_is_blocked();
    test_wheel_closes_when_play_stops();
    test_cycle_walks_from_pending_switch();
    test_tab_hold_mouse_select_and_release();
    test_stick_highlight_and_cancel();
    test_dpad_left_right_cycle_weapons();
    puts("weapon_wheel: ok");
    return 0;
}
