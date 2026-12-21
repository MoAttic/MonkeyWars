/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Port-wide factory bindings: no game identity or game logic belongs here. */
#ifdef NATIVE_INPUT_SDL3
#include "native_input.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static NativeBind key(SDL_Scancode code) { return (NativeBind){NATIVE_BIND_KEY, 0, (short)code}; }
static NativeBind btn(SDL_GamepadButton b) { return (NativeBind){NATIVE_BIND_PAD_BUTTON, 0, (short)b}; }
static NativeBind axis(SDL_GamepadAxis a, int dir) { return (NativeBind){NATIVE_BIND_PAD_AXIS, (signed char)dir, (short)a}; }
static void put(NativeBinds *binds, int player, int action, int slot, NativeBind bind)
{
    native_binds_set(binds, player, action, slot, bind);
}
static void menu_defaults(NativeBinds *binds, int player)
{
    static const SDL_Scancode keys[][2] = {
        {SDL_SCANCODE_UP, SDL_SCANCODE_UNKNOWN}, {SDL_SCANCODE_DOWN, SDL_SCANCODE_UNKNOWN},
        {SDL_SCANCODE_LEFT, SDL_SCANCODE_UNKNOWN}, {SDL_SCANCODE_RIGHT, SDL_SCANCODE_UNKNOWN},
        {SDL_SCANCODE_RETURN, SDL_SCANCODE_SPACE}, {SDL_SCANCODE_ESCAPE, SDL_SCANCODE_BACKSPACE},
        {SDL_SCANCODE_ESCAPE, SDL_SCANCODE_UNKNOWN},
    };
    static const SDL_GamepadButton buttons[] = {
        SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT,
        SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_START,
    };
    for (int action = NATIVE_ACT_MENU_UP; action < NATIVE_ALL_ACT_COUNT; ++action) {
        const int i = action - NATIVE_ACT_MENU_UP;
        put(binds, player, action, 2, btn(buttons[i]));
        if (player == 0)
            for (int slot = 0; slot < 2; ++slot)
                if (keys[i][slot]) put(binds, player, action, slot, key(keys[i][slot]));
    }
    put(binds, player, NATIVE_ACT_MENU_UP, 3, axis(SDL_GAMEPAD_AXIS_LEFTY, -1));
    put(binds, player, NATIVE_ACT_MENU_DOWN, 3, axis(SDL_GAMEPAD_AXIS_LEFTY, 1));
    put(binds, player, NATIVE_ACT_MENU_LEFT, 3, axis(SDL_GAMEPAD_AXIS_LEFTX, -1));
    put(binds, player, NATIVE_ACT_MENU_RIGHT, 3, axis(SDL_GAMEPAD_AXIS_LEFTX, 1));
    if (player != 0) return;
    put(binds, player, NATIVE_ACT_MENU_CONFIRM, 4, (NativeBind){NATIVE_BIND_MOUSE_BUTTON, 0, SDL_BUTTON_LEFT});
    put(binds, player, NATIVE_ACT_MENU_BACK, 4, (NativeBind){NATIVE_BIND_MOUSE_BUTTON, 0, SDL_BUTTON_RIGHT});
    put(binds, player, NATIVE_ACT_MENU_UP, 4, (NativeBind){NATIVE_BIND_MOUSE_BUTTON, 0, NATIVE_MOUSE_WHEEL_UP});
    put(binds, player, NATIVE_ACT_MENU_DOWN, 4, (NativeBind){NATIVE_BIND_MOUSE_BUTTON, 0, NATIVE_MOUSE_WHEEL_DOWN});
}
void native_binds_player_scheme_defaults(NativeBinds *binds, int player, int scheme)
{
    memset(&binds->player[player], 0, sizeof binds->player[player]);
    binds->device_override[player] = 0;
    if (player == 0 && scheme == 2) {
        static const struct { int action; SDL_Scancode code; } keys[] = {
            {NATIVE_ACT_STICK_UP, SDL_SCANCODE_W}, {NATIVE_ACT_STICK_DOWN, SDL_SCANCODE_S},
            {NATIVE_ACT_STICK_LEFT, SDL_SCANCODE_A}, {NATIVE_ACT_STICK_RIGHT, SDL_SCANCODE_D},
            {NATIVE_ACT_R, SDL_SCANCODE_SPACE},
            {NATIVE_ACT_A, SDL_SCANCODE_TAB}, {NATIVE_ACT_DRIGHT, SDL_SCANCODE_Q},
            {NATIVE_ACT_DDOWN, SDL_SCANCODE_E},
            {NATIVE_ACT_START, SDL_SCANCODE_ESCAPE}, {NATIVE_ACT_WALK, SDL_SCANCODE_LSHIFT},
        };
        for (size_t i = 0; i < sizeof keys / sizeof *keys; ++i)
            put(binds, player, keys[i].action, 0, key(keys[i].code));
        put(binds, player, NATIVE_ACT_LOOK_UP, 4, (NativeBind){NATIVE_BIND_MOUSE_LOOK, -1, 1});
        put(binds, player, NATIVE_ACT_LOOK_DOWN, 4, (NativeBind){NATIVE_BIND_MOUSE_LOOK, 1, 1});
        put(binds, player, NATIVE_ACT_LOOK_LEFT, 4, (NativeBind){NATIVE_BIND_MOUSE_LOOK, -1, 0});
        put(binds, player, NATIVE_ACT_LOOK_RIGHT, 4, (NativeBind){NATIVE_BIND_MOUSE_LOOK, 1, 0});
        put(binds, player, NATIVE_ACT_Z, 4, (NativeBind){NATIVE_BIND_MOUSE_BUTTON, 0, SDL_BUTTON_LEFT});
        put(binds, player, NATIVE_ACT_DLEFT, 1, key(SDL_SCANCODE_F));
        /* Fire is on the left button and on Left Ctrl, the usual shooter key for it. */
        put(binds, player, NATIVE_ACT_Z, 1, key(SDL_SCANCODE_LCTRL));
        put(binds, player, NATIVE_ACT_B, 4, (NativeBind){NATIVE_BIND_MOUSE_BUTTON, 0, SDL_BUTTON_RIGHT});
        put(binds, player, NATIVE_ACT_DLEFT, 4, (NativeBind){NATIVE_BIND_MOUSE_BUTTON, 0, NATIVE_MOUSE_WHEEL_UP});
        put(binds, player, NATIVE_ACT_DRIGHT, 4, (NativeBind){NATIVE_BIND_MOUSE_BUTTON, 0, NATIVE_MOUSE_WHEEL_DOWN});
    } else if (player == 0) { /* the keyboard belongs to player 1 until another player binds keys */
        static const struct { int action, slot; SDL_Scancode code; } keys[] = {
            {NATIVE_ACT_STICK_LEFT, 0, SDL_SCANCODE_LEFT}, {NATIVE_ACT_STICK_RIGHT, 0, SDL_SCANCODE_RIGHT},
            {NATIVE_ACT_STICK_UP, 0, SDL_SCANCODE_UP}, {NATIVE_ACT_STICK_DOWN, 0, SDL_SCANCODE_DOWN},
            {NATIVE_ACT_A, 0, SDL_SCANCODE_X}, {NATIVE_ACT_B, 0, SDL_SCANCODE_C}, {NATIVE_ACT_Z, 0, SDL_SCANCODE_Z},
            {NATIVE_ACT_START, 0, SDL_SCANCODE_RETURN}, {NATIVE_ACT_L, 0, SDL_SCANCODE_A}, {NATIVE_ACT_R, 0, SDL_SCANCODE_S},
            {NATIVE_ACT_CUP, 0, SDL_SCANCODE_I}, {NATIVE_ACT_CDOWN, 0, SDL_SCANCODE_K},
            {NATIVE_ACT_CLEFT, 0, SDL_SCANCODE_J}, {NATIVE_ACT_CRIGHT, 0, SDL_SCANCODE_L},
            {NATIVE_ACT_DUP, 0, SDL_SCANCODE_T}, {NATIVE_ACT_DDOWN, 0, SDL_SCANCODE_G},
            {NATIVE_ACT_DLEFT, 0, SDL_SCANCODE_F}, {NATIVE_ACT_DRIGHT, 0, SDL_SCANCODE_H}};
        for (size_t i = 0; i < sizeof keys / sizeof *keys; ++i)
            put(binds, 0, keys[i].action, keys[i].slot, key(keys[i].code));
        if (scheme == 1) put(binds, 0, NATIVE_ACT_WALK, 0, key(SDL_SCANCODE_LSHIFT));
    }
    put(binds, player, NATIVE_ACT_A, 2, btn(SDL_GAMEPAD_BUTTON_SOUTH));
    put(binds, player, NATIVE_ACT_B, 2, btn(SDL_GAMEPAD_BUTTON_EAST));
    put(binds, player, NATIVE_ACT_Z, 2, axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 1));
    put(binds, player, NATIVE_ACT_Z, 3, axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 1));
    put(binds, player, NATIVE_ACT_L, 2, btn(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER));
    put(binds, player, NATIVE_ACT_R, 2, btn(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER));
    put(binds, player, NATIVE_ACT_START, 2, btn(SDL_GAMEPAD_BUTTON_START));
    put(binds, player, scheme == 2 ? NATIVE_ACT_LOOK_UP : NATIVE_ACT_CUP, 2, axis(SDL_GAMEPAD_AXIS_RIGHTY, -1));
    put(binds, player, NATIVE_ACT_CUP, 3, btn(SDL_GAMEPAD_BUTTON_NORTH));
    put(binds, player, scheme == 2 ? NATIVE_ACT_LOOK_DOWN : NATIVE_ACT_CDOWN, 2, axis(SDL_GAMEPAD_AXIS_RIGHTY, 1));
    put(binds, player, scheme == 2 ? NATIVE_ACT_LOOK_LEFT : NATIVE_ACT_CLEFT, 2, axis(SDL_GAMEPAD_AXIS_RIGHTX, -1));
    put(binds, player, NATIVE_ACT_CLEFT, 3, btn(SDL_GAMEPAD_BUTTON_WEST));
    put(binds, player, scheme == 2 ? NATIVE_ACT_LOOK_RIGHT : NATIVE_ACT_CRIGHT, 2, axis(SDL_GAMEPAD_AXIS_RIGHTX, 1));
    put(binds, player, NATIVE_ACT_DUP, 2, btn(SDL_GAMEPAD_BUTTON_DPAD_UP));
    put(binds, player, NATIVE_ACT_DDOWN, 2, btn(SDL_GAMEPAD_BUTTON_DPAD_DOWN));
    put(binds, player, NATIVE_ACT_DLEFT, 2, btn(SDL_GAMEPAD_BUTTON_DPAD_LEFT));
    put(binds, player, NATIVE_ACT_DRIGHT, 2, btn(SDL_GAMEPAD_BUTTON_DPAD_RIGHT));
    put(binds, player, NATIVE_ACT_STICK_UP, 2, axis(SDL_GAMEPAD_AXIS_LEFTY, -1));
    put(binds, player, NATIVE_ACT_STICK_DOWN, 2, axis(SDL_GAMEPAD_AXIS_LEFTY, 1));
    put(binds, player, NATIVE_ACT_STICK_LEFT, 2, axis(SDL_GAMEPAD_AXIS_LEFTX, -1));
    put(binds, player, NATIVE_ACT_STICK_RIGHT, 2, axis(SDL_GAMEPAD_AXIS_LEFTX, 1));
    if (scheme == 2) {
        put(binds, player, NATIVE_ACT_A, 2, axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 1));
        put(binds, player, NATIVE_ACT_A, 3, (NativeBind){0});
        put(binds, player, NATIVE_ACT_B, 2, axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 1));
        put(binds, player, NATIVE_ACT_B, 3, (NativeBind){0});
        put(binds, player, NATIVE_ACT_Z, 2, btn(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER));
        put(binds, player, NATIVE_ACT_Z, 3, (NativeBind){0});
        put(binds, player, NATIVE_ACT_R, 2, btn(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER));
        put(binds, player, NATIVE_ACT_R, 3, btn(SDL_GAMEPAD_BUTTON_SOUTH));
        put(binds, player, NATIVE_ACT_L, 2, (NativeBind){0});
        put(binds, player, NATIVE_ACT_L, 3, (NativeBind){0});
        put(binds, player, NATIVE_ACT_CUP, 3, (NativeBind){0});
        put(binds, player, NATIVE_ACT_CLEFT, 3, (NativeBind){0});
        put(binds, player, NATIVE_ACT_DUP, 2, (NativeBind){0});
        put(binds, player, NATIVE_ACT_DLEFT, 2, btn(SDL_GAMEPAD_BUTTON_WEST));
        put(binds, player, NATIVE_ACT_DLEFT, 3, btn(SDL_GAMEPAD_BUTTON_DPAD_LEFT));
        put(binds, player, NATIVE_ACT_DRIGHT, 2, btn(SDL_GAMEPAD_BUTTON_EAST));
        put(binds, player, NATIVE_ACT_DRIGHT, 3, btn(SDL_GAMEPAD_BUTTON_DPAD_RIGHT));
    }
    menu_defaults(binds, player);
}
void native_binds_player_defaults(NativeBinds *binds, int player)
{
    native_binds_player_scheme_defaults(binds, player, 0);
    /* A first run plays the Modern scheme, so the stored mouse default is its mouse group and fire is on the left
     * button. The classic table has no mouse slot to store that. */
    if (player != 0) return;
    NativeBinds *modern = malloc(sizeof *modern);
    if (!modern) return;
    memset(modern, 0, sizeof *modern);
    native_binds_player_scheme_defaults(modern, player, 2);
    for (int action = 0; action < NATIVE_ALL_ACT_COUNT; ++action)
        for (int slot = 0; slot < NATIVE_SLOTS_PER_DEVICE; ++slot) {
            const int at = NATIVE_DEV_MOUSE * NATIVE_SLOTS_PER_DEVICE + slot;
            binds->player[player].slot[action][at] = modern->player[player].slot[action][at];
        }
    free(modern);
}

/* The default of a pad, by button position and the same for every layout. Jump is L1 and South (the N64 R button), fire
 * is R1 (Z), alt fire / weapon mode is R2 (B), weapon wheel / weapon select is L2 (A), previous weapon is West and
 * D-Pad Left (D-Left), and next weapon is East and D-Pad Right (D-Right). The slots 0 and 1 are the two gamepad slots.
 * North keeps its C-Up slot, C-Left stays on the right stick only, and L stays free. */
void native_binds_pad_defaults(NativePadMap *out)
{
    NativeBinds *work = malloc(sizeof *work);
    memset(out, 0, sizeof *out);
    if (!work) return;
    memset(work, 0, sizeof *work);
    native_binds_player_scheme_defaults(work, 1, 0); /* a player other than the first holds no keyboard or mouse */
    for (int action = 0; action < NATIVE_ALL_ACT_COUNT; ++action)
        for (int slot = 0; slot < NATIVE_SLOTS_PER_DEVICE; ++slot)
            out->slot[action][slot] = work->player[1].slot[action][NATIVE_DEV_GAMEPAD * NATIVE_SLOTS_PER_DEVICE + slot];
    /* The PC layout looks with the look actions, so the map holds the right stick there as its own binds beside the
     * C buttons the other layouts look with. */
    memset(work, 0, sizeof *work);
    native_binds_player_scheme_defaults(work, 1, 2);
    for (int action = NATIVE_ACT_LOOK_UP; action <= NATIVE_ACT_LOOK_RIGHT; ++action)
        for (int slot = 0; slot < NATIVE_SLOTS_PER_DEVICE; ++slot)
            out->slot[action][slot] = work->player[1].slot[action][NATIVE_DEV_GAMEPAD * NATIVE_SLOTS_PER_DEVICE + slot];
    free(work);
    const NativeBind none = {0};
    for (int slot = 0; slot < NATIVE_SLOTS_PER_DEVICE; ++slot) {
        out->slot[NATIVE_ACT_Z][slot] = none;
        out->slot[NATIVE_ACT_L][slot] = none;
        out->slot[NATIVE_ACT_R][slot] = none;
        out->slot[NATIVE_ACT_B][slot] = none;
    }
    out->slot[NATIVE_ACT_R][0] = btn(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
    out->slot[NATIVE_ACT_R][1] = btn(SDL_GAMEPAD_BUTTON_SOUTH);
    out->slot[NATIVE_ACT_Z][0] = btn(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
    out->slot[NATIVE_ACT_B][0] = axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 1);
    out->slot[NATIVE_ACT_A][0] = axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 1);
    out->slot[NATIVE_ACT_A][1] = none;
    out->slot[NATIVE_ACT_CLEFT][1] = none;
    out->slot[NATIVE_ACT_DLEFT][0] = btn(SDL_GAMEPAD_BUTTON_WEST);
    out->slot[NATIVE_ACT_DLEFT][1] = btn(SDL_GAMEPAD_BUTTON_DPAD_LEFT);
    out->slot[NATIVE_ACT_DRIGHT][0] = btn(SDL_GAMEPAD_BUTTON_EAST);
    out->slot[NATIVE_ACT_DRIGHT][1] = btn(SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
}
int native_binds_legacy_pad(const NativeBinds *binds, int player, NativePadMap *out)
{
    if (!binds || player < 0 || player >= NATIVE_PLAYERS) return 0;
    if (!(binds->device_override[player] & (1u << NATIVE_DEV_GAMEPAD))) return 0;
    const int first = NATIVE_DEV_GAMEPAD * NATIVE_SLOTS_PER_DEVICE;
    if (out)
        for (int action = 0; action < NATIVE_ALL_ACT_COUNT; ++action)
            for (int slot = 0; slot < NATIVE_SLOTS_PER_DEVICE; ++slot)
                out->slot[action][slot] = binds->player[player].slot[action][first + slot];
    return 1;
}
void native_binds_pad_base(const NativeBinds *binds, int port, NativePadMap *out)
{
    if (native_binds_legacy_pad(binds, port, out)) return;
    if (binds && binds->has_template) *out = binds->pad_template;
    else native_binds_pad_defaults(out);
}
/* The factory menu confirm and back sit on the south and east buttons, the positions of an Xbox pad. On a pad whose east
 * button SDL labels A (native_input_pad_label_swap) the factory table trades them: confirm on east, back on south. */
static void swap_menu_face(NativePadMap *map)
{
    static const int actions[] = {NATIVE_ACT_MENU_CONFIRM, NATIVE_ACT_MENU_BACK};
    for (size_t i = 0; i < sizeof actions / sizeof *actions; ++i)
        for (int slot = 0; slot < NATIVE_SLOTS_PER_DEVICE; ++slot) {
            NativeBind *bind = &map->slot[actions[i]][slot];
            if (bind->kind != NATIVE_BIND_PAD_BUTTON) continue;
            if (bind->code == SDL_GAMEPAD_BUTTON_SOUTH) bind->code = SDL_GAMEPAD_BUTTON_EAST;
            else if (bind->code == SDL_GAMEPAD_BUTTON_EAST) bind->code = SDL_GAMEPAD_BUTTON_SOUTH;
        }
}
static int labelled(const char *id) { return id && *id && native_input_pad_label_swap(id); }
/* What a pad with no scheme of its own plays: the base, and when that base is the factory table (no edited legacy slots, no
 * template of an older build) and the pad is label swapped, the factory of that pad. A table the player made is never
 * touched. */
static void pad_start(const NativeBinds *binds, const char *id, int port, NativePadMap *out)
{
    native_binds_pad_base(binds, port, out);
    if (labelled(id) && !native_binds_legacy_pad(binds, port, NULL) && !(binds && binds->has_template))
        swap_menu_face(out);
}
int native_binds_pad_is_previous_defaults(const NativePadMap *map)
{
    if (!map) return 0;
    NativePadMap old;
    native_binds_pad_defaults(&old);
    const NativeBind none = {0};
    old.slot[NATIVE_ACT_R][1] = none;
    old.slot[NATIVE_ACT_B][0] = btn(SDL_GAMEPAD_BUTTON_EAST);
    old.slot[NATIVE_ACT_B][1] = axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 1);
    old.slot[NATIVE_ACT_A][0] = btn(SDL_GAMEPAD_BUTTON_SOUTH);
    old.slot[NATIVE_ACT_A][1] = none;
    old.slot[NATIVE_ACT_CLEFT][1] = btn(SDL_GAMEPAD_BUTTON_WEST);
    old.slot[NATIVE_ACT_DLEFT][0] = btn(SDL_GAMEPAD_BUTTON_DPAD_LEFT);
    old.slot[NATIVE_ACT_DLEFT][1] = none;
    old.slot[NATIVE_ACT_DRIGHT][0] = btn(SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    old.slot[NATIVE_ACT_DRIGHT][1] = none;
    if (!memcmp(map, &old, sizeof old)) return 1;
    swap_menu_face(&old);
    return !memcmp(map, &old, sizeof old);
}
void native_binds_pad_map(const NativeBinds *binds, const char *id, int port, NativePadMap *out)
{
    const NativePadScheme *stored = native_binds_pad_find(binds, id);
    if (stored) *out = stored->map;
    else pad_start(binds, id, port, out);
}
void native_binds_compose_pad(const NativeBinds *binds, const char *pad_id, int port, int layout, NativePlayerBinds *out)
{
    const int first = NATIVE_DEV_GAMEPAD * NATIVE_SLOTS_PER_DEVICE;
    NativePadMap map;
    const int present = pad_id && *pad_id;
    if (present) native_binds_pad_map(binds, pad_id, port, &map);
    for (int action = 0; action < NATIVE_ALL_ACT_COUNT; ++action)
        for (int slot = 0; slot < NATIVE_SLOTS_PER_DEVICE; ++slot)
            out->slot[action][first + slot] = present ? map.slot[action][slot] : (NativeBind){0};
    if (layout != 2) {
        /* The look actions are the PC layout's. The other layouts look with the C buttons, which hold the same stick. */
        for (int action = NATIVE_ACT_LOOK_UP; action <= NATIVE_ACT_LOOK_RIGHT; ++action)
            for (int slot = 0; slot < NATIVE_SLOTS_PER_DEVICE; ++slot) out->slot[action][first + slot] = (NativeBind){0};
        return;
    }
    /* The PC layout looks with the look actions, which the map holds as their own binds. Right stick axes on C buttons
     * and the factory North/Y on C-Up belong to the N64 layouts, so the PC layout does not play them. */
    for (int c = 0; c < 4; ++c)
        for (int slot = 0; slot < NATIVE_SLOTS_PER_DEVICE; ++slot) {
            NativeBind *bind = &out->slot[NATIVE_ACT_CUP + c][first + slot];
            if (bind->kind == NATIVE_BIND_PAD_AXIS &&
                (bind->code == SDL_GAMEPAD_AXIS_RIGHTX || bind->code == SDL_GAMEPAD_AXIS_RIGHTY))
                *bind = (NativeBind){0};
            if (c == 0 && bind->kind == NATIVE_BIND_PAD_BUTTON && bind->code == SDL_GAMEPAD_BUTTON_NORTH)
                *bind = (NativeBind){0};
        }
}
/* The scheme of one pad, made from the base on port when the pad has none. NULL when the id does not fit. */
static NativePadScheme *scheme_of(NativeBinds *binds, const char *id, int port, const NativePadMap *start)
{
    if (!binds || !id || !*id || strlen(id) >= NATIVE_BIND_ID_MAX) return NULL;
    const NativePadScheme *found = native_binds_pad_find(binds, id);
    int at = found ? (int)(found - binds->pad) : -1;
    if (at < 0) {
        NativePadMap base;
        if (start) base = *start;
        else pad_start(binds, id, port, &base);
        if (binds->pad_count >= NATIVE_BIND_PADS) { /* the oldest scheme goes, and the log names whose */
            fprintf(stderr, "native_binds: %d pad schemes held, the scheme of %s is dropped for %s\n", NATIVE_BIND_PADS,
                    binds->pad[0].id, id);
            memmove(&binds->pad[0], &binds->pad[1], sizeof binds->pad[0] * (NATIVE_BIND_PADS - 1));
            --binds->pad_count;
        }
        at = binds->pad_count++;
        memset(&binds->pad[at], 0, sizeof binds->pad[at]);
        snprintf(binds->pad[at].id, sizeof binds->pad[at].id, "%s", id);
        binds->pad[at].map = base;
    }
    return &binds->pad[at];
}
int native_binds_pad_reset(NativeBinds *binds, const char *id)
{
    NativePadMap defaults;
    native_binds_pad_defaults(&defaults);
    if (labelled(id)) swap_menu_face(&defaults);
    NativePadScheme *scheme = scheme_of(binds, id, -1, &defaults);
    if (!scheme) return 0;
    scheme->map = defaults;
    return 1;
}
void native_binds_kbm_reset(NativeBinds *binds)
{
    if (!binds) return;
    NativeBinds *work = malloc(sizeof *work);
    if (!work) return;
    memset(work, 0, sizeof *work);
    native_binds_player_defaults(work, 0);
    for (int action = 0; action < NATIVE_ALL_ACT_COUNT; ++action) {
        for (int slot = 0; slot < NATIVE_SLOTS_PER_DEVICE; ++slot) {
            binds->player[0].slot[action][NATIVE_DEV_KEYBOARD * NATIVE_SLOTS_PER_DEVICE + slot] =
                work->player[0].slot[action][NATIVE_DEV_KEYBOARD * NATIVE_SLOTS_PER_DEVICE + slot];
            binds->player[0].slot[action][NATIVE_DEV_MOUSE * NATIVE_SLOTS_PER_DEVICE + slot] =
                work->player[0].slot[action][NATIVE_DEV_MOUSE * NATIVE_SLOTS_PER_DEVICE + slot];
        }
    }
    binds->device_override[0] &= ~((1u << NATIVE_DEV_KEYBOARD) | (1u << NATIVE_DEV_MOUSE));
    free(work);
}
int native_binds_pad_set(NativeBinds *binds, const char *id, int port, int action, int slot, NativeBind bind)
{
    if (!binds || !id || !*id || strlen(id) >= NATIVE_BIND_ID_MAX || action < 0 || action >= NATIVE_ALL_ACT_COUNT ||
        slot < 0 || slot >= NATIVE_SLOTS_PER_DEVICE || !native_bind_fits(NATIVE_DEV_GAMEPAD, &bind))
        return 0;
    if (bind.kind == NATIVE_BIND_NONE) bind = (NativeBind){0};
    NativePadScheme *scheme = scheme_of(binds, id, port, NULL);
    if (!scheme) return 0;
    scheme->map.slot[action][slot] = bind;
    return 1;
}
/* What the player plays: a device the player edited (device_override) plays its stored slots, any other device plays the
 * factory table of this scheme. The flag is the only truth; a store written before it existed is brought to it once by
 * native_binds_migrate_unversioned. */
void native_binds_player_effective(const NativeBinds *binds, int player, int scheme, NativePlayerBinds *out)
{
    /* native_look_scheme takes only a real scheme, so every caller that reads it back holds one. */
    if (scheme < 0 || scheme >= NATIVE_SCHEMES) {
        fprintf(stderr, "native_binds: control scheme %d is not one of the %d\n", scheme, NATIVE_SCHEMES);
        abort();
    }
    *out = binds->player[player];

    NativeBinds factory;
    native_binds_player_scheme_defaults(&factory, player, scheme);
    const size_t size = sizeof(NativeBind) * NATIVE_SLOTS_PER_DEVICE;
    for (int first = 0; first < NATIVE_SLOT_COUNT; first += NATIVE_SLOTS_PER_DEVICE) {
        if (binds->device_override[player] & (1u << native_bind_slot_device(first))) continue;
        for (int action = 0; action <= NATIVE_ACT_WALK; ++action)
            memcpy(&out->slot[action][first], &factory.player[player].slot[action][first], size);
    }
}

/* Whether the slots of one device of a player, over the actions from 0 up to and including last, equal those of table. */
static int device_matches(const NativePlayerBinds *stored, const NativePlayerBinds *table, int device, int last)
{
    const int first = device * NATIVE_SLOTS_PER_DEVICE;
    for (int action = 0; action <= last; ++action)
        if (memcmp(&stored->slot[action][first], &table->slot[action][first], sizeof(NativeBind) * NATIVE_SLOTS_PER_DEVICE))
            return 0;
    return 1;
}

/* The keyboard group a release before the Tab wheel wrote for the Modern scheme: the Modern factory with Return on the
 * wheel action, Left Ctrl on L and no F key. That release flagged it as edited too. It is no edit: it takes the current
 * factory, and the wheel key is Tab again. */
static int is_old_modern_keyboard(const NativePlayerBinds *stored, const NativePlayerBinds *modern)
{
    NativePlayerBinds old = *modern;
    old.slot[NATIVE_ACT_A][0] = (NativeBind){NATIVE_BIND_KEY, 0, SDL_SCANCODE_RETURN};
    old.slot[NATIVE_ACT_L][0] = (NativeBind){NATIVE_BIND_KEY, 0, SDL_SCANCODE_LCTRL};
    old.slot[NATIVE_ACT_DLEFT][1] = (NativeBind){0};
    old.slot[NATIVE_ACT_Z][1] = (NativeBind){0};
    return device_matches(stored, &old, NATIVE_DEV_KEYBOARD, NATIVE_ACT_WALK);
}

void native_binds_migrate_unversioned(NativeBinds *binds)
{
    NativeBinds normal, classic;
    NativeBinds modern;
    for (int player = 0; player < NATIVE_PLAYERS; ++player) {
        native_binds_player_defaults(&normal, player);
        native_binds_player_scheme_defaults(&classic, player, 0);
        native_binds_player_scheme_defaults(&modern, player, 2);
        const NativePlayerBinds *stored = &binds->player[player];
        for (int device = 0; device < NATIVE_DEV_COUNT; ++device) {
            int unedited;
            if (player == 0 && device == NATIVE_DEV_KEYBOARD && is_old_modern_keyboard(stored, &modern.player[player])) {
                binds->device_override[player] &= ~(1u << device);
                continue;
            }
            if (binds->device_override[player] & (1u << device)) continue;
            if (device == NATIVE_DEV_GAMEPAD) /* the gamepad slots hold every action, menu actions included */
                unedited = device_matches(stored, &normal.player[player], device, NATIVE_ALL_ACT_COUNT - 1);
            else
                unedited = device_matches(stored, &normal.player[player], device, NATIVE_ACT_WALK) ||
                           device_matches(stored, &classic.player[player], device, NATIVE_ACT_WALK);
            if (!unedited) binds->device_override[player] |= 1u << device;
        }
    }
}

void native_binds_defaults(NativeBinds *binds)
{
    memset(binds, 0, sizeof *binds);
    binds->button_threshold = NATIVE_BUTTON_THRESHOLD_FACTORY_RAW;
    for (int i = 0; i < NATIVE_TUNE_COUNT; ++i)
        native_binds_tuning_set(binds, i, native_tuning_ranges[i].initial);
    for (int p = 0; p < NATIVE_PLAYERS; ++p) native_binds_player_defaults(binds, p);
}
#endif
