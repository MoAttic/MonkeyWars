/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The game and menu readers over the MoTech input map.
 */
#include "in_pad.h"

#include <SDL3/SDL_timer.h>
#include <math.h>
#include <string.h>

#include "game/src/ENGINE/CONTPAD/weapon_select.h"
#include "in_keyboard.h"
#include "in_look_host.h"
#include "in_map.h"
#include "in_mouse.h"
#include "in_pak.h"
#include "in_padproc.h"
#include "in_plugin.h"
#include "in_script.h"
#include "in_sdl.h"
#include "in_tune.h"

typedef struct PlayerState {
    uint64_t edge_frame; /* the frame whose edges this player already used */
    IN_WheelKey wheel;
    WeaponWheelInput weapon;
    uint16_t pending;    /* the pad bits that went down since the last read, even when they came back up */
    uint16_t given;      /* the pad bits the last read handed out, before the wheel and the layout */
} PlayerState;

static PlayerState players[IN_PLAYERS];
static uint64_t frame_serial = 1;
static uint64_t mouse_taken_frame;
static double pending_dx;
static double pending_dy;
static IN_MouseFilter mouse_filter; /* as the last tick that took the mouse left it */
static uint64_t mouse_read_ns;      /* the poll whose counts a tick last took, 0 before the first */
/* What the next tick takes, shaped anew by every poll. The pictures before that tick show the same turn. */
static struct {
    IN_MouseFilter filter;
    NativeMouseLook units;
    uint64_t polled_ns;
} mouse_next;
static int number_key;
static int wheel_notches;
static bool wheel_up, wheel_down; /* a notch each way since the frame began */
static int wheel_latched;         /* the notch no tick read yet: many frames can pass between two ticks */

/* The mouse counts waiting for a tick stay inside this, so they always fit the float of the weapon wheel. */
static const double MOTION_COUNTS_MAX = 1e9;

static void motion_add(double *total, double counts)
{
    if (isfinite(counts))
        *total = fmax(-MOTION_COUNTS_MAX, fmin(MOTION_COUNTS_MAX, *total + counts));
}

static const struct {
    int target;
    unsigned bit;
} button_bits[] = {
    {IN_ACT_A, IN_PAD_A},       {IN_ACT_B, IN_PAD_B},         {IN_ACT_Z, IN_PAD_Z},         {IN_ACT_L, IN_PAD_L},
    {IN_ACT_R, IN_PAD_R},       {IN_ACT_START, IN_PAD_START}, {IN_ACT_CUP, IN_PAD_CUP},     {IN_ACT_CDOWN, IN_PAD_CDOWN},
    {IN_ACT_CLEFT, IN_PAD_CLEFT}, {IN_ACT_CRIGHT, IN_PAD_CRIGHT}, {IN_ACT_DUP, IN_PAD_UP},  {IN_ACT_DDOWN, IN_PAD_DOWN},
    {IN_ACT_DLEFT, IN_PAD_LEFT}, {IN_ACT_DRIGHT, IN_PAD_RIGHT}};

/**
 * Samples the pad bits each player holds right now, before the raw buttons of an event are applied.
 * @param snapshot Receives the held bits of every player.
 */
void IN_PadSnapshot(IN_PadDown *snapshot)
{
    const IN_Maps *maps = IN_PluginMaps();
    const IN_MapIds *ids = IN_Ids();
    if (!snapshot)
        return;
    *snapshot = (IN_PadDown){0};
    if (!maps || !ids)
        return;
    for (int player = 0; player < IN_PLAYERS; ++player)
        for (size_t i = 0; i < sizeof button_bits / sizeof button_bits[0]; ++i)
            if (motech_input_action_down(maps->seat[player], ids->action[button_bits[i].target]))
                snapshot->down[player] |= (uint16_t)button_bits[i].bit;
}

/**
 * Latches the pad bits that went down between a snapshot and now, so a tap that is released before the next tick read
 * still reaches that read once.
 * @param before The snapshot taken before the event was applied.
 */
void IN_PadLatch(const IN_PadDown *before)
{
    if (!before)
        return;
    IN_PadDown after;
    IN_PadSnapshot(&after);
    for (int player = 0; player < IN_PLAYERS; ++player)
        players[player].pending |= (uint16_t)((unsigned)after.down[player] & ~(unsigned)before->down[player]);
}

/**
 * Drops every latched pad edge, wheel notch and number key and what the mouse smoothing holds back, so input given to the
 * console or a menu never reaches the game.
 */
void IN_PadClearPending(void)
{
    for (int player = 0; player < IN_PLAYERS; ++player)
        players[player].pending = 0;
    wheel_latched = 0;
    number_key = 0;
    mouse_filter = (IN_MouseFilter){0};
}

/**
 * Shapes the mouse counts that wait for a tick and shows their turn to the pictures before it. The tick takes the very units
 * the last picture showed, so it neither adds to the turn nor takes from it.
 */
static void shape_mouse(void)
{
    const IN_MouseTune tune = IN_TuneMouse();
    mouse_next.polled_ns = SDL_GetTicksNS();
    /* A poll in the same nanosecond as the last take is still a moment after it. */
    const double seconds = mouse_read_ns ? fmax((double)(mouse_next.polled_ns - mouse_read_ns), 1.0) / 1e9 : 0.0;
    mouse_next.filter = mouse_filter;
    const NativeMouseLook counts = IN_MouseShape(&mouse_next.filter, &tune, pending_dx, pending_dy, seconds);
    mouse_filter.gain = mouse_next.filter.gain;
    /* The mouse invert is its own row. The stick invert rows of the seat never reach this line. */
    mouse_next.units = IN_MouseUnits(&tune, IN_TuneGet(0, IN_TUNE_MOUSE_SENSITIVITY), IN_TuneGet(0, IN_TUNE_MOUSE_INVERT) != 0,
                                     counts.x, counts.y);
    /* An open weapon wheel takes the mouse, so the view holds still. */
    IN_LookWaiting(0, players[0].weapon.held ? (NativeMouseLook){0} : mouse_next.units);
}

/**
 * Tells the readers that a new frame of events began.
 */
void IN_PadBeginFrame(void)
{
    ++frame_serial;
    wheel_notches = 0;
    wheel_up = wheel_down = false;
}

/**
 * Tells the readers that the events of the frame were all fed. The mouse motion of the frame is kept for the ticks and shown
 * to the picture of the frame.
 */
void IN_PadEndFrame(void)
{
    const IN_Maps *maps = IN_PluginMaps();
    const IN_MapIds *ids = IN_Ids();
    if (!maps || !ids)
        return;
    motion_add(&pending_dx, (double)motech_input_axis_value(maps->shared, ids->mouse_x));
    motion_add(&pending_dy, (double)motech_input_axis_value(maps->shared, ids->mouse_y));
    shape_mouse();
    wheel_notches = (int)wheel_up - (int)wheel_down;
    if (wheel_notches)
        wheel_latched = wheel_notches;
}

/**
 * Records a notch of the mouse wheel. A frame counts one notch each way at most.
 * @param up True for a notch up.
 */
void IN_PadWheel(bool up)
{
    if (up)
        wheel_up = true;
    else
        wheel_down = true;
}

/**
 * Records a number key press for the weapon wheel of the keyboard player.
 * @param number 1 to 10, where 10 is the zero key.
 */
void IN_PadNumberKey(int number)
{
    if (number >= 1 && number <= 10)
        number_key = number;
}

/**
 * Tests an action of a player.
 * @param player Zero based player.
 * @param target An IN_Target value below IN_ACT_BUTTON_COUNT.
 * @return True while the action is held.
 */
bool IN_ActionDown(int player, int target)
{
    const IN_Maps *maps = IN_PluginMaps();
    const IN_MapIds *ids = IN_Ids();
    if (!maps || !ids)
        return false;
    if (player < 0 || player >= IN_PLAYERS)
        return false;
    if (target < 0 || target >= IN_ACT_BUTTON_COUNT)
        return false;
    return motech_input_action_down(maps->seat[player], ids->action[target]);
}

/**
 * Reads the wheel of the mouse.
 * @return The notches of the last polled frame, up is positive.
 */
int IN_WheelNotches(void)
{
    return wheel_notches;
}

/**
 * Takes the weapon wheel input of a port. The simulation takes each edge once.
 * @param port Zero based player.
 * @return The input, with the edges cleared for the next take.
 */
WeaponWheelInput IN_TakeWeaponInput(int port)
{
    if (port < 0 || port >= IN_PLAYERS)
        return (WeaponWheelInput){0};
    WeaponWheelInput *weapon = &players[port].weapon;
    const WeaponWheelInput input = *weapon;
    weapon->direct = weapon->pressed = weapon->cancel = 0;
    weapon->mouse_x = weapon->mouse_y = 0;
    if (!input.held)
        weapon->stick_x = weapon->stick_y = 0;
    return input;
}

/** Feeds the wheel keys of this frame into the wheel of a player. */
static IN_WheelStep wheel_step(int player, PlayerState *state, const IN_KeyboardTuning *tuning, bool fresh)
{
    const MoTechInputMap *map = IN_PluginMaps()->seat[player];
    const IN_MapIds *ids = IN_Ids();
    const bool key = motech_input_action_down(map, ids->action[IN_ACT_A]);
    const bool click = fresh && player == 0 && motech_input_action_pressed(map, ids->action[IN_ACT_Z]);
    const bool cancel = fresh && motech_input_action_pressed(map, ids->action[IN_ACT_START]);
    return IN_WheelKeyStep(&state->wheel, tuning, key, click, cancel);
}

/** Takes a step of the wheel into the input of the player: the press that opened it and the cancel stay latched. */
static void latch_wheel(WeaponWheelInput *input, IN_WheelStep step, bool opening)
{
    input->active = 1;
    input->pressed = input->pressed || opening;
    input->held = step.held;
    if (opening)
        input->cancel = 0;
    input->cancel = input->cancel || step.cancel;
}

/** Gives the direction the movement keys point the wheel, and takes the movement for it. */
static IN_Stick keys_pick(IN_Stick *move)
{
    const float length = hypotf(move->x, move->y);
    const IN_Stick pick = length > 0 ? (IN_Stick){move->x / length, move->y / length} : (IN_Stick){0};
    *move = (IN_Stick){0};
    return pick;
}

/** Moves the cursor of a held wheel: the mouse counts unless the keys pick, and the pick stick. */
static void hold_cursor(WeaponWheelInput *input, IN_Stick pick, NativeMouseLook pixels, float gain, bool keys)
{
    input->direct = 0;
    if (!keys) {
        input->mouse_x += (float)pixels.x * gain;
        input->mouse_y += (float)pixels.y * gain;
    }
    input->stick_x = pick.x;
    input->stick_y = -pick.y;
}

/**
 * Steps the weapon wheel of a player and tells whether it is open.
 * @param player Zero based player.
 * @param buttons The pad word, edited when the wheel eats a button.
 * @param move The movement stick in unit range, cleared when the movement keys pick.
 * @param aim The look stick of the wheel pick, -1 to 1.
 * @param pixels The raw mouse counts of the frame.
 * @param fresh True on the first tick of a frame, when edges may be used.
 * @return True while the wheel is held open.
 */
static bool step_weapon(int player, uint16_t *buttons, IN_Stick *move, IN_Stick aim, NativeMouseLook pixels, bool fresh)
{
    const IN_KeyboardTuning tuning = IN_TuneKeyboard();
    PlayerState *state = &players[player];
    const IN_WheelStep step = wheel_step(player, state, &tuning, fresh);
    const bool held = step.held;
    const bool keys = held && tuning.wheel_pick == IN_WHEEL_PICK_KEYS;
    *buttons &= (uint16_t)~(unsigned)IN_PAD_A;
    const bool toggled = held && tuning.wheel_key == IN_WHEEL_KEY_TOGGLE;
    if (step.click_used || toggled)
        *buttons &= (uint16_t)IN_PAD_START;
    IN_Stick pick = aim;
    if (keys)
        pick = keys_pick(move);
    const float gain = IN_WheelCursorGain(&tuning);
    WeaponWheelInput *input = &state->weapon;
    const bool opening = held && !input->held;
    const bool picking = fresh && player == 0 && tuning.number_keys; /* a number key picks once a frame */
    latch_wheel(input, step, opening);
    if (held) {
        *buttons &= (uint16_t)~((unsigned)IN_PAD_LEFT | (unsigned)IN_PAD_RIGHT);
        hold_cursor(input, pick, pixels, gain, keys);
    } else if (picking && number_key) {
        input->direct = number_key;
    }
    if (opening)
        IN_LookClear(player);
    return held;
}

/** Gives the pad word of this read, with the buttons let go and pressed again and the latched wheel of player 1. */
static uint16_t pad_buttons(int player, const MoTechInputMap *map, const IN_MapIds *ids, PlayerState *state)
{
    uint16_t buttons = 0;
    for (size_t i = 0; i < sizeof button_bits / sizeof button_bits[0]; ++i)
        if (motech_input_action_down(map, ids->action[button_bits[i].target]))
            buttons |= (uint16_t)button_bits[i].bit;
    /* A button let go and pressed again between two reads would look held. It is up now and pressed in the next read. */
    const uint16_t again = (uint16_t)((unsigned)state->pending & (unsigned)state->given);
    buttons = (uint16_t)(((unsigned)buttons | (unsigned)state->pending) & ~(unsigned)again);
    state->pending = again;
    state->given = buttons;
    if (player == 0) {
        buttons |= wheel_latched > 0 ? (uint16_t)IN_PAD_LEFT : 0u;
        buttons |= wheel_latched < 0 ? (uint16_t)IN_PAD_RIGHT : 0u;
        wheel_latched = 0;
    }
    return buttons;
}

/** Gives player 1 the mouse motion of this frame, once a frame. */
static void take_mouse(int player, NativeMouseLook *mouse, NativeMouseLook *pixels)
{
    if (player == 0 && mouse_taken_frame != frame_serial) {
        mouse_taken_frame = frame_serial;
        *pixels = (NativeMouseLook){pending_dx, pending_dy};
        *mouse = mouse_next.units;
        mouse_filter = (IN_MouseFilter){.x = mouse_next.filter.x, .y = mouse_next.filter.y};
        mouse_read_ns = mouse_next.polled_ns;
        mouse_next.units = (NativeMouseLook){0};
        pending_dx = pending_dy = 0;
    }
}

/**
 * Reads the input of one player for one game tick.
 * @param player Zero based player.
 * @param frame Receives the pad word, the stick and the presence.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a bad player, MOTECH_ERR_CONTRACT before the plugin was built.
 */
int IN_PadRead(int player, IN_PadFrame *frame)
{
    if (player < 0 || player >= IN_PLAYERS || !frame)
        return MOTECH_ERR_INVALID;
    const IN_Maps *maps = IN_PluginMaps();
    const IN_MapIds *ids = IN_Ids();
    if (!maps || !ids)
        return MOTECH_ERR_CONTRACT;
    const MoTechInputMap *map = maps->seat[player];
    PlayerState *state = &players[player];
    const bool fresh = state->edge_frame != frame_serial;
    state->edge_frame = frame_serial;
    *frame = (IN_PadFrame){.connected = player == 0 || IN_SdlPadConnected(player) || IN_ScriptPresent(player)};
    uint16_t buttons = pad_buttons(player, map, ids, state);
    const IN_PadTuning pad = IN_TunePad(player);
    const IN_KeyboardTuning keyboard = IN_TuneKeyboard();
    float move_x = motech_input_axis_value(map, ids->axis[IN_AXIS_MOVE_X]);
    float move_y = motech_input_axis_value(map, ids->axis[IN_AXIS_MOVE_Y]);
    float look_x = motech_input_axis_value(map, ids->axis[IN_AXIS_LOOK_X]);
    float look_y = motech_input_axis_value(map, ids->axis[IN_AXIS_LOOK_Y]);
    if (pad.stick_layout) {
        const float x = move_x;
        const float y = move_y;
        move_x = look_x;
        move_y = look_y;
        look_x = x;
        look_y = y;
    }
    const bool walking = motech_input_axis_value(map, ids->axis[IN_AXIS_WALK]) > 0.5f;
    const int level = IN_WalkLevel(&keyboard, walking, IN_STICK_MAX);
    /* A held movement key is the whole movement: no stick at rest off its centre pulls against it, and none of the pad's
     * dead zones, sensitivity, inverts or layout shape it. */
    const IN_KeyStick keys = IN_KeyboardMove(motech_input_axis_value(map, ids->axis[IN_AXIS_KEY_X]),
                                             motech_input_axis_value(map, ids->axis[IN_AXIS_KEY_Y]));
    const bool keyed = keys.x != 0.0f || keys.y != 0.0f;
    const IN_PadVec moved = keyed ? (IN_PadVec){keys.x, keys.y} : IN_PadprocMove(&pad, move_x, move_y);
    IN_Stick move = {moved.x * (float)level / (float)IN_STICK_MAX, moved.y * (float)level / (float)IN_STICK_MAX};
    const IN_PadVec looked = IN_PadprocLook(&pad, look_x, look_y);
    const float gain = IN_PadprocLookGain(&pad);
    const IN_PadVec shaped = IN_PadprocLookShape(&pad, look_x, look_y);
    IN_Stick aim = {looked.x * gain, looked.y * gain};
    NativeMouseLook mouse = {0};
    NativeMouseLook pixels = {0};
    take_mouse(player, &mouse, &pixels);
    /* Use Item sends the cartridge's L bit. The layout has no L or D-Up action. */
    const bool use_item = ((unsigned)buttons & (unsigned)IN_PAD_DOWN) != 0u;
    buttons &= (uint16_t)~((unsigned)IN_PAD_L | (unsigned)IN_PAD_UP | (unsigned)IN_PAD_DOWN);
    if (use_item)
        buttons |= (uint16_t)IN_PAD_L;
    if (step_weapon(player, &buttons, &move, (IN_Stick){shaped.x, shaped.y}, pixels, fresh)) {
        aim = (IN_Stick){0};
        mouse = (NativeMouseLook){0};
    }
    if (player == 0 && fresh)
        number_key = 0;
    frame->buttons = buttons;
    frame->stick_x = (int8_t)lroundf(move.x * (float)IN_STICK_MAX);
    frame->stick_y = (int8_t)lroundf(move.y * (float)IN_STICK_MAX);
    IN_ModernInputSample(player, move, aim, mouse);
    return MOTECH_OK;
}

/**
 * Tests whether a player has a controller: the keyboard player, a gamepad or a scripted pad.
 * @param player Zero based player.
 * @return True when the player has one.
 */
static bool has_controller(int player)
{
    return player == 0 || IN_SdlPadConnected(player) || IN_ScriptPresent(player);
}

/**
 * Reads every player for one game tick in the cartridge's record layout.
 * @param pads Receives one record per player. A player without a controller gets IN_CONT_NO_CONTROLLER in errno_.
 */
void IN_PadReadAll(IN_ContPad pads[IN_PLAYERS])
{
    if (!pads)
        return;
    for (int player = 0; player < IN_PLAYERS; ++player) {
        IN_PadFrame frame;
        pads[player] = (IN_ContPad){0};
        if (!has_controller(player) || IN_PadRead(player, &frame) != MOTECH_OK) {
            pads[player].errno_ = IN_CONT_NO_CONTROLLER;
            continue;
        }
        pads[player].button = frame.buttons;
        pads[player].stick_x = frame.stick_x;
        pads[player].stick_y = frame.stick_y;
    }
}

/**
 * Gives the presence bit pattern of every player.
 * @return Bit n is set when player n has a controller.
 */
uint8_t IN_PadPresence(void)
{
    uint8_t bits = 0;
    for (int player = 0; player < IN_PLAYERS; ++player)
        bits |= (uint8_t)(has_controller(player) ? 1u << (unsigned)player : 0u);
    return bits;
}

/**
 * Gives the controller status of every player in the cartridge's record layout.
 * @param status Receives one record per player: the type, whether a card or a rumble motor answers, and the error byte.
 */
void IN_PadStatusAll(IN_ContStatus status[IN_PLAYERS])
{
    if (!status)
        return;
    for (int player = 0; player < IN_PLAYERS; ++player) {
        const bool present = has_controller(player);
        const uint16_t type = present ? IN_CONT_TYPE_STANDARD : 0;
        uint8_t card = 0;
        if (present)
            card = IN_PakPresent(player) || IN_SdlRumblePresent(player) ? IN_CONT_CARD_ON : IN_CONT_CARD_PULL;
        status[player] = (IN_ContStatus){
            .type = type,
            .status = card,
            .errno_ = present ? 0 : IN_CONT_NO_CONTROLLER,
        };
    }
}
