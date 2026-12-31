/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verifies that holding Tab / wheel button drives the native CBarrel weapon wheel
   (TeamSelect_InitWeaponChoices, TeamSelect_UpdateDraftPanel) with mouse and right stick
   highlighting plus release to equip, and that Dpad Left/Right cycle carried weapons. The look runs through the real
   store of code/input/in_look.c, so a stun, a lock and the wheel are checked with the counts the mouse gave. */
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
#include "WEAPONS/WEAPON_RACK.H"

extern int ContPad_NativeWeaponWheelHeld(const void *player);
extern void TeamSelect_UpdateDraftPanel(void *state, void *player, s32 unused2);
extern void TeamSelect_ResetWeaponWheel(CBarrel *menu);

static struct {
    SharedPlayer player;
    Shared_PlayerSettingsRecord profile;
    ControllerInput input;
    WeaponRecord weaponInfo[22];
} arena;

struct ControllerProfile g_controllerProfiles[IN_PLAYERS];

f32 g_frameElapsedTime = 0.5f;
f32 g_weaponWheelInitialSlotScale = 1.0f;
f32 g_weaponWheelResetAngleStep = 0.5235988f;
f32 g_weaponWheelPositiveAnglePeriod = 6.283186f;
f32 g_weaponWheelNegativeAnglePeriod = 6.283186f;
f32 g_weaponWheelScalePoolPrefix[2] = {1.0f, 1.0f};
Shared_Game g_gameSettings;
ButtonRemap g_controllerButtonRemap[1] = {{0, 0}};
WeaponRecord *g_weaponInfoByType[22];
int UI_ScreenTop(int layer) { (void)layer; return -1; }

static WeaponWheelInput fake_weapon_input;

int mwui_control_scheme(void) { return 2; }
unsigned UI_MenuCurrent(void) { return 0; }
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
    SharedPlayer *actor = (SharedPlayer *)player;
    if (weapon >= 64) return Weapon_PlaceOf(actor, weapon) >= 0;
    if (weapon < 0 || weapon >= 22) return 0;
    return weapon == 0 || actor->slots[weapon].kind != 0;
}
s16 Playerai_GetWeaponAmmo(void *actor, s32 weaponId) { (void)actor; (void)weaponId; return 50; }
s32 Weaponai_NextAvailableWeapon(void *player) { (void)player; return 0; }
s32 Playerai_IsRoundEndState(void *player) { (void)player; return 0; }
s32 Cinema_IsSequenceActive(void) { return 0; }
s16 Weapon_PickRandomArmedWeapon(void *player) { (void)player; return 0; }
s32 Rumble_SetEffectOwnerSlot(s32 a, s32 b) { (void)a; (void)b; return 0; }
uint32_t G_SoundFlat(uint32_t cue) { (void)cue; return 0; }
f32 Graphu64_DecayToZero(f32 v, f32 s, f32 frameStep) { (void)frameStep; (void)s; return v; }
/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the fake takes the game's own signature. */
f32 Graphu64_ApproachValue(f32 c, f32 t, f32 s, f32 frameStep) { (void)frameStep; (void)c; (void)s; return t; }
void Graphu64_IdentityMatrix(Matrix *m) { memset(m, 0, sizeof *m); }
void RollMatrix(Matrix *m, f32 a) { (void)m; (void)a; }
void Graphu64_TransformPoint(Matrix *m, CVector3 *in, CVector3 *out) { (void)m; *out = *in; }
void Graphu64_WrapPeriodicValue(f32 *v) { (void)v; }
void OnScreen_GetImageDimensions(s32 a, s32 b, s32 *w, s32 *h) { (void)a; (void)b; *w = 32; *h = 32; }
void OnScreen_DrawSpriteResource(s32, s32, f32, f32, f32, f32, s32, u32) {}
/* The wheel is laid out on the match grid of a 4:3 target. */
s32 g_hudReferenceViewportWidth = 480;
s32 g_hudReferenceViewportHeight = 360;
float Hud_TextAspectScale(void) { return 1.0f; }
f32 Math_Cosf(f32 x) { return cosf(x); }

static CBarrel *barrel_of(void) {
    return &arena.player.weaponWheel;
}

static void setup_player(unsigned serial) {
    int i;
    memset(&arena, 0, sizeof arena);
    memset(g_controllerProfiles, 0, sizeof g_controllerProfiles);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    for (i = 0; i < 22; ++i) {
        arena.weaponInfo[i].fields.alternate = -1;
        g_weaponInfoByType[i] = &arena.weaponInfo[i];
    }
    SharedPlayer *actor = &arena.player;
    actor->record = &arena.profile;
    actor->controller = &g_controllerProfiles[0];
    arena.input.controller = &g_controllerProfiles[0];
    arena.profile.profileMode = 2;
    actor->health = 100 * 256;
    for (i = 0; i < 22; ++i) {
        actor->slots[i].kind = 0;
        actor->slots[i].category = -1;
    }
    /* Slot 0 (12 o'clock): weapon 0 (Warhammer)
       Slot 2 (3 o'clock):  weapon 3 (Shotgun)
       Slot 4 (6 o'clock):  weapon 5 (Plasma)
       Slot 6 (9 o'clock):  weapon 7 (Crossbow) */
    actor->slots[0].kind = 1; actor->slots[0].category = 0;
    actor->slots[3].kind = 1; actor->slots[3].category = 2;
    actor->slots[5].kind = 1; actor->slots[5].category = 4;
    actor->slots[7].kind = 1; actor->slots[7].category = 6;
    actor->selectedWeapon = 0;
    actor->requestedWeapon = 0;
    TeamSelect_ResetWeaponWheel(barrel_of());
    fake_weapon_input = (WeaponWheelInput){.serial = serial, .active = 1};
    assert(IN_LookScheme(0, 2));
    IN_LookClear(0);
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){0});
}

/* Asserts that the last tick staged no turn, of the mouse or of the stick. */
static void assert_no_turn(void) {
    const NativeMouseLook stick = IN_LookStagedStick(0), look = IN_LookTakeStep(0);
    assert(look.x == 0.0 && look.y == 0.0 && stick.x == 0.0 && stick.y == 0.0);
}

static void step_frame(void) {
    ContPad_BuildControllerState(&arena.input, &arena.player);
    TeamSelect_UpdateDraftPanel(barrel_of(), &arena.player, 0);
}

static void test_tab_hold_mouse_select_and_release(void) {
    setup_player(1);
    SharedPlayer *actor = &arena.player;
    CBarrel *barrel = barrel_of();

    /* Hold Tab: opens native CBarrel immediately without locking player movement. */
    fake_weapon_input.held = 1;
    fake_weapon_input.pressed = 1;
    step_frame();
    assert(ContPad_NativeWeaponWheelHeld(actor) == 1);
    assert(actor->locked == 0);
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
    assert(actor->requestedWeapon == 0); /* Not equipped until release. */

    /* Release Tab: equips weapon 3 and transitions native barrel to closing (m_Mode == 3). */
    fake_weapon_input.held = 0;
    step_frame();
    assert(ContPad_NativeWeaponWheelHeld(actor) == 0);
    assert(actor->requestedWeapon == 3);
    assert(barrel->m_Mode == 3);

    /* Fade out finishes back to closed (m_Mode == 0). */
    int f;
    for (f = 0; f < 10; ++f) step_frame();
    assert(barrel->m_Mode == 0);
    assert(barrel->m_Alpha == 0.0f);
}

static void test_stick_highlight_and_cancel(void) {
    setup_player(2);
    SharedPlayer *actor = &arena.player;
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
    assert(actor->requestedWeapon == 5);

    /* Right stick takes over cleanly even after prior mouse drift during the same hold,
     * returning the stick to center retains the highlighted sector, and releasing commits it. */
    actor->selectedWeapon = 5;
    fake_weapon_input.held = 1;
    fake_weapon_input.pressed = 1;
    fake_weapon_input.mouse_x = 40.0f; /* mouse points 3 o'clock -> slot 2 (weapon 3) */
    fake_weapon_input.mouse_y = 0.0f;
    fake_weapon_input.stick_x = 0.0f;
    fake_weapon_input.stick_y = 0.0f;
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){-1.0f, 0.0f}, (NativeMouseLook){40.0, 0.0});
    step_frame();
    assert(barrel->m_Selected == 2);
    assert_no_turn();
    /* Now move right stick left (9 o'clock -> slot 6, weapon 7) with zero mouse motion. */
    fake_weapon_input.stick_x = -1.0f;
    fake_weapon_input.stick_y = 0.0f;
    step_frame();
    assert(barrel->m_Selected == 6);
    assert_no_turn();
    /* Return right stick to center while still holding L2: keeps slot 6 highlighted. */
    fake_weapon_input.stick_x = 0.0f;
    fake_weapon_input.stick_y = 0.0f;
    step_frame();
    assert(barrel->m_Selected == 6);
    /* Release L2: commits weapon 7. */
    fake_weapon_input.held = 0;
    step_frame();
    assert(actor->requestedWeapon == 7);

    /* Holding L2 without moving stick and releasing keeps current weapon unchanged. */
    actor->selectedWeapon = 7;
    actor->requestedWeapon = 7;
    fake_weapon_input.held = 1;
    fake_weapon_input.pressed = 1;
    step_frame();
    assert(barrel->m_Selected == 6);
    fake_weapon_input.held = 0;
    step_frame();
    assert(actor->requestedWeapon == 7);

    /* Now reopen, highlight right (3 o'clock -> slot 2, weapon 3), and cancel with Escape. */
    actor->selectedWeapon = 5;
    actor->requestedWeapon = 5;
    fake_weapon_input.held = 1;
    fake_weapon_input.pressed = 1;
    fake_weapon_input.stick_x = 1.0f;
    fake_weapon_input.stick_y = 0.0f;
    step_frame();
    assert(barrel->m_Selected == 2);
    fake_weapon_input.held = 0;
    fake_weapon_input.cancel = 1;
    step_frame();
    assert(actor->requestedWeapon == 5); /* Unchanged on cancel. */
    assert(barrel->m_Mode == 3);
}

static void test_dpad_left_right_cycle_weapons(void) {
    setup_player(3);
    SharedPlayer *actor = &arena.player;

    /* Dpad Right (0x0100 = NEXT_WEAPON) cycles up: 0 -> 3 -> 5 -> 7 -> 0. */
    g_controllerProfiles[0].pressedButtons = 0x0100;
    g_controllerProfiles[0].buttons = 0x0100;
    step_frame();
    assert(actor->requestedWeapon == 3);
    assert(((unsigned)arena.input.pressedButtons & 0x0300U) == 0);
    actor->selectedWeapon = 3;

    g_controllerProfiles[0].pressedButtons = 0x0100;
    step_frame();
    assert(actor->requestedWeapon == 5);
    actor->selectedWeapon = 5;

    /* Dpad Left (0x0200 = PREVIOUS_WEAPON) cycles down: 5 -> 3 -> 0 -> 7. */
    g_controllerProfiles[0].pressedButtons = 0x0200;
    g_controllerProfiles[0].buttons = 0x0200;
    step_frame();
    assert(actor->requestedWeapon == 3);
    assert(((unsigned)arena.input.pressedButtons & 0x0300U) == 0);
    actor->selectedWeapon = 3;

    g_controllerProfiles[0].pressedButtons = 0x0200;
    step_frame();
    assert(actor->requestedWeapon == 0);
    actor->selectedWeapon = 0;

    g_controllerProfiles[0].pressedButtons = 0x0200;
    step_frame();
    assert(actor->requestedWeapon == 7);
}

/* selectedWeapon only moves when the weapon state machine reaches its idle switch, so while a switch
   is pending (or blocked) every tap anchored on selectedWeapon recomputed the same target and cycling never advanced
   until the wheel set an absolute target. Taps must walk on from the pending requestedWeapon. */
static void test_cycle_walks_from_pending_switch(void) {
    setup_player(4);
    SharedPlayer *actor = &arena.player;

    /* selectedWeapon stays 0 throughout: the switch never lands. */
    g_controllerProfiles[0].pressedButtons = 0x0100;
    step_frame();
    assert(actor->requestedWeapon == 3);
    g_controllerProfiles[0].pressedButtons = 0x0100;
    step_frame();
    assert(actor->requestedWeapon == 5);
    g_controllerProfiles[0].pressedButtons = 0x0100;
    step_frame();
    assert(actor->requestedWeapon == 7);
    g_controllerProfiles[0].pressedButtons = 0x0200;
    step_frame();
    assert(actor->requestedWeapon == 5);

    /* A pending weapon that left the inventory falls back to the equipped weapon. */
    actor->requestedWeapon = 9;
    g_controllerProfiles[0].pressedButtons = 0x0100;
    step_frame();
    assert(actor->requestedWeapon == 3);
}

/* The stick and the look buttons are named as their own part of the staged turn, and the mouse is not in it. */
static void test_stick_part_of_the_turn(void) {
    const double unit = IN_LOOK_STICK_DEGREES_PER_CLOCK_UNIT * IN_LOOK_RAD_PER_DEGREE * (double)g_frameElapsedTime;
    setup_player(20);
    const NativeMouseLook counts = {40.0, -20.0}, moused = IN_LookMouseAngles(counts);
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){8.0f, -4.0f}, counts);
    step_frame();
    NativeMouseLook stick = IN_LookStagedStick(0), look = IN_LookTakeStep(0);
    assert(fabs(stick.x - 8.0 * unit) < 1e-12 && fabs(stick.y + 4.0 * unit) < 1e-12);
    assert(fabs(look.x - stick.x - moused.x) < 1e-12 && fabs(look.y - stick.y - moused.y) < 1e-12);
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){0});
    g_controllerProfiles[0].buttons = 0x0006; /* C left and C up */
    step_frame();
    stick = IN_LookStagedStick(0);
    assert(fabs(stick.x + IN_LOOK_DIGITAL_LEVEL * unit) < 1e-12 && fabs(stick.y - IN_LOOK_DIGITAL_LEVEL * unit) < 1e-12);
    g_controllerProfiles[0].buttons = 0;
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, counts);
    step_frame();
    stick = IN_LookStagedStick(0);
    look = IN_LookTakeStep(0);
    assert(stick.x == 0.0 && stick.y == 0.0 && fabs(look.x - moused.x) < 1e-12);
}

/* What keeps a view from turning: a stun or a jump lock runs the cooldown, the weapon panel of the cartridge locks the player, and
 * the weapon wheel takes the mouse. */
static constexpr unsigned HOLD_NONE = 0U, HOLD_COOLDOWN = 1U, HOLD_LOCK = 2U, HOLD_WHEEL = 4U, HOLD_ALL = 7U;

static void hold_view(unsigned holds) {
    const int wheel = (holds & HOLD_WHEEL) != 0;
    arena.player.jumpCooldown = (holds & HOLD_COOLDOWN) != 0 ? 75.0f : 0.0f;
    arena.player.locked = (holds & HOLD_LOCK) != 0;
    fake_weapon_input.pressed = wheel && !fake_weapon_input.held;
    fake_weapon_input.held = wheel;
}

/* One tick under these holds with these counts of the mouse, and the frame it builds. The tick must turn the view by exactly the
 * wanted counts. The holds are set for each tick, as the closed weapon panel takes its lock off at the end of one. */
static void tick_turns(unsigned holds, NativeMouseLook counts, NativeMouseLook wanted) {
    const NativeMouseLook turn = IN_LookMouseAngles(wanted);
    hold_view(holds);
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, counts);
    step_frame();
    const NativeMouseLook look = IN_LookTakeStep(0);
    IN_LookFrameBuilt();
    assert(fabs(look.x - turn.x) < 1e-12 && fabs(look.y - turn.y) < 1e-12);
}

/* The mouse moves on while the view is held, for five seconds of ticks. The first free tick turns by its own counts and by none
 * of those, whatever held the view and however often. */
static void test_held_mouse_never_turns_a_free_view(void) {
    enum { HELD_TICKS = 300, ROUNDS = 3 };
    const NativeMouseLook none = {0}, swing = {40.0, -25.0}, nudge = {-3.0, 2.0};
    for (unsigned holds = 1; holds <= HOLD_ALL; ++holds) {
        setup_player(40 + holds);
        for (int round = 0; round < ROUNDS; ++round) {
            tick_turns(HOLD_NONE, nudge, nudge);
            for (int tick = 0; tick < HELD_TICKS; ++tick) tick_turns(holds, swing, none);
            /* The hand rests in one round and moves in the next. */
            const NativeMouseLook first = round % 2 == 0 ? none : nudge;
            tick_turns(HOLD_NONE, first, first);
            tick_turns(HOLD_NONE, none, none);
        }
    }
}

/* One hold that ends inside another frees nothing, and the end of the last one has no turn of either. */
static void test_holds_that_overlap_leave_no_turn(void) {
    static const unsigned steps[] = {HOLD_COOLDOWN, HOLD_COOLDOWN | HOLD_WHEEL, HOLD_WHEEL, HOLD_WHEEL | HOLD_LOCK, HOLD_LOCK};
    const NativeMouseLook none = {0}, swing = {-600.0, 90.0}, nudge = {1.0, 1.0};
    setup_player(50);
    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; ++i) {
        tick_turns(steps[i], swing, none);
        tick_turns(steps[i], swing, none);
    }
    tick_turns(HOLD_NONE, nudge, nudge);
    tick_turns(HOLD_NONE, none, none);
}

/* A number key picks a weapon with no wheel, so the view turns on through the pick. */
static void test_number_key_pick_keeps_the_turn(void) {
    const NativeMouseLook swing = {15.0, 5.0};
    setup_player(51);
    fake_weapon_input.direct = 2;
    tick_turns(HOLD_NONE, swing, swing);
    assert(arena.player.requestedWeapon == 3);
    tick_turns(HOLD_NONE, swing, swing);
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
    SharedPlayer *actor = &arena.player;
    fake_weapon_input.direct = 3;
    step_frame();
    assert(actor->requestedWeapon == 5);
    fake_weapon_input.direct = 9;
    step_frame();
    assert(actor->requestedWeapon == 5);
    assert(ContPad_NativeWeaponWheelHeld(&arena.player) == 0);
    _Static_assert(WEAPON_NUMBER_KEYS == 10 && IN_PLAYERS == 8, "weapon wheel sizes");
}

/* A hold that was already down when the gesture began stays blocked until it is let go. */
static void test_hold_before_gesture_is_blocked(void) {
    setup_player(9);
    fake_weapon_input.held = 1;
    step_frame();
    assert(ContPad_NativeWeaponWheelHeld(&arena.player) == 0);
    assert(barrel_of()->m_Mode == 0);
    fake_weapon_input.held = 0;
    step_frame();
    open_wheel();
    assert(ContPad_NativeWeaponWheelHeld(&arena.player) == 1);
}

/* The wheel closes without equipping when input goes inactive, the player is locked or the player is dead. */
static void test_wheel_closes_when_play_stops(void) {
    SharedPlayer *actor = &arena.player;
    int reason;
    for (reason = 0; reason < 3; ++reason) {
        setup_player(10 + reason);
        open_wheel();
        assert(ContPad_NativeWeaponWheelHeld(actor) == 1);
        fake_weapon_input.mouse_x = 40.0f;
        step_frame();
        assert(barrel_of()->m_Selected == 2);
        if (reason == 0) fake_weapon_input.active = 0;
        if (reason == 1) actor->locked = 1;
        if (reason == 2) actor->health = 0;
        step_frame();
        assert(ContPad_NativeWeaponWheelHeld(actor) == 0);
        assert(barrel_of()->m_Mode == 3);
        assert(actor->requestedWeapon == 0);
    }
}

/* The move stick reaches the player as it is: no curve bends a full, a slanted or a walking push. */
static void test_move_reaches_the_player(void) {
    static const IN_Stick pushes[] = {{0.0f, 1.0f},  {0.0f, -1.0f},  {1.0f, 0.0f},         {-1.0f, 0.0f},
                                      {0.0f, 0.5f},  {-0.5f, 0.0f},  {0.70710678f, 0.70710678f}, {-0.35355339f, 0.35355339f},
                                      {0.25f, -0.75f}, {0.0f, 0.0f}};
    size_t i;
    setup_player(20);
    for (i = 0; i < sizeof pushes / sizeof pushes[0]; ++i) {
        IN_ModernInputSample(0, pushes[i], (IN_Stick){0}, (NativeMouseLook){0});
        step_frame();
        assert(arena.input.forward == pushes[i].y && arena.input.shapedForward == pushes[i].y);
        assert(arena.input.strafe == pushes[i].x && arena.input.shapedStrafe == pushes[i].x);
    }
}

static s32 no_rounds(const SharedPlayer *player, const WeaponRecord *record, s32 mode) {
    (void)player;
    (void)record;
    (void)mode;
    return 7;
}

/* A pack weapon stands at its place of the wheel with its own picture, the cycle walks through it, and a weapon that is used up
 * leaves the wheel. */
static void test_pack_weapon_on_the_wheel(void) {
    static const WeaponOperations operations = {.rounds = no_rounds, .icon = 0x100000, .altIcon = 0x100001, .crosshair = -1};
    static WeaponRecord record = {.fields = {.alternate = -1}, .operations = &operations};
    SharedPlayer *actor = &arena.player;
    setup_player(30);
    actor->packs[5] = (WeaponHeld){.record = &record, .number = 700, .owned = 1};
    open_wheel();
    assert(barrel_of()->m_WeaponList[5].m_Weapon == 700);
    assert(barrel_of()->m_WeaponList[5].m_bEnabled == 1);
    assert(Weapon_Icon(actor, Weapon_Info(actor, 700)) == 0x100000);
    actor->weapon.behavior.fireMode = 2;
    assert(Weapon_Icon(actor, Weapon_Info(actor, 700)) == 0x100001);

    setup_player(31);
    actor->packs[5] = (WeaponHeld){.record = &record, .number = 700, .owned = 1};
    actor->selectedWeapon = actor->requestedWeapon = 5; /* at place 4 */
    g_controllerProfiles[0].pressedButtons = 0x0100U;
    step_frame();
    assert(actor->requestedWeapon == 700);
    step_frame();
    assert(actor->requestedWeapon == 7);

    /* A second one of another group, such as a melee weapon beside a bow, follows it on key 6. */
    setup_player(32);
    actor->slots[7].kind = 0;
    actor->slots[7].category = -1;
    actor->packs[5] = (WeaponHeld){.record = &record, .number = 700, .owned = 1};
    actor->packs[6] = (WeaponHeld){.record = &record, .number = 710, .owned = 1};
    actor->selectedWeapon = actor->requestedWeapon = 5;
    g_controllerProfiles[0].pressedButtons = 0x0100U;
    step_frame();
    assert(actor->requestedWeapon == 700);
    step_frame();
    assert(actor->requestedWeapon == 710);
    Weapon_Drop(actor, 710);

    /* A melee weapon took the place of the Warhammer: the wheel shows it at 12 o'clock and the cycle has no Warhammer. */
    setup_player(33);
    Weapon_Drop(actor, 0);
    actor->packs[0] = (WeaponHeld){.record = &record, .number = 720, .owned = 1};
    actor->selectedWeapon = actor->requestedWeapon = 7;
    g_controllerProfiles[0].pressedButtons = 0x0100U;
    step_frame();
    assert(actor->requestedWeapon == 720);
    step_frame();
    assert(actor->requestedWeapon == 3);
    g_controllerProfiles[0].pressedButtons = 0;
    open_wheel();
    assert(barrel_of()->m_WeaponList[0].m_Weapon == 720);

    setup_player(34);
    actor->packs[5] = (WeaponHeld){.record = &record, .number = 700, .owned = 1};
    Weapon_Drop(actor, 700);
    assert(Weapon_PlaceOf(actor, 700) == -1 && Weapon_InPlace(actor, 5) == -1);
    assert(Weapon_Info(actor, 700) == &record); /* the hands still put it away */
    assert(Weapon_Info(actor, 701) == NULL && Weapon_Info(actor, -1) == NULL);
}

int main(void) {
    test_pack_weapon_on_the_wheel();
    test_move_reaches_the_player();
    test_mouse_dead_zone_accumulates();
    test_mouse_offset_is_clamped();
    test_stick_dead_zone();
    test_number_key_direct_pick();
    test_hold_before_gesture_is_blocked();
    test_wheel_closes_when_play_stops();
    test_cycle_walks_from_pending_switch();
    test_stick_part_of_the_turn();
    test_held_mouse_never_turns_a_free_view();
    test_holds_that_overlap_leave_no_turn();
    test_number_key_pick_keeps_the_turn();
    test_tab_hold_mouse_select_and_release();
    test_stick_highlight_and_cancel();
    test_dpad_left_right_cycle_weapons();
    puts("weapon_wheel: ok");
    return 0;
}
