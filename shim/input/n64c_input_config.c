/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Port-wide factory bindings: no game identity or game logic belongs here. */
#ifdef N64C_INPUT_SDL3
#include "n64c_input.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static N64cBind key(SDL_Scancode code) { return (N64cBind){N64C_BIND_KEY, 0, (short)code}; }
static N64cBind btn(SDL_GamepadButton b) { return (N64cBind){N64C_BIND_PAD_BUTTON, 0, (short)b}; }
static N64cBind axis(SDL_GamepadAxis a, int dir) { return (N64cBind){N64C_BIND_PAD_AXIS, (signed char)dir, (short)a}; }
static void put(N64cBinds *binds, int player, int action, int slot, N64cBind bind)
{
    n64c_binds_set(binds, player, action, slot, bind);
}
#if RAGE_NATIVE_SETTINGS
static void menu_defaults(N64cBinds *binds, int player)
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
    for (int action = N64C_ACT_MENU_UP; action < N64C_ALL_ACT_COUNT; ++action) {
        const int i = action - N64C_ACT_MENU_UP;
        put(binds, player, action, 2, btn(buttons[i]));
        if (player == 0)
            for (int slot = 0; slot < 2; ++slot)
                if (keys[i][slot]) put(binds, player, action, slot, key(keys[i][slot]));
    }
    put(binds, player, N64C_ACT_MENU_UP, 3, axis(SDL_GAMEPAD_AXIS_LEFTY, -1));
    put(binds, player, N64C_ACT_MENU_DOWN, 3, axis(SDL_GAMEPAD_AXIS_LEFTY, 1));
    put(binds, player, N64C_ACT_MENU_LEFT, 3, axis(SDL_GAMEPAD_AXIS_LEFTX, -1));
    put(binds, player, N64C_ACT_MENU_RIGHT, 3, axis(SDL_GAMEPAD_AXIS_LEFTX, 1));
    if (player != 0) return;
    put(binds, player, N64C_ACT_MENU_CONFIRM, 4, (N64cBind){N64C_BIND_MOUSE_BUTTON, 0, SDL_BUTTON_LEFT});
    put(binds, player, N64C_ACT_MENU_BACK, 4, (N64cBind){N64C_BIND_MOUSE_BUTTON, 0, SDL_BUTTON_RIGHT});
    put(binds, player, N64C_ACT_MENU_UP, 4, (N64cBind){N64C_BIND_MOUSE_BUTTON, 0, N64C_MOUSE_WHEEL_UP});
    put(binds, player, N64C_ACT_MENU_DOWN, 4, (N64cBind){N64C_BIND_MOUSE_BUTTON, 0, N64C_MOUSE_WHEEL_DOWN});
}
#endif
void n64c_binds_player_scheme_defaults(N64cBinds *binds, int player, int scheme)
{
    memset(&binds->player[player], 0, sizeof binds->player[player]);
    binds->device_override[player] = 0;
    if (player == 0 && scheme == 2) {
        static const struct { int action; SDL_Scancode code; } keys[] = {
            {N64C_ACT_STICK_UP, SDL_SCANCODE_W}, {N64C_ACT_STICK_DOWN, SDL_SCANCODE_S},
            {N64C_ACT_STICK_LEFT, SDL_SCANCODE_A}, {N64C_ACT_STICK_RIGHT, SDL_SCANCODE_D},
            {N64C_ACT_R, SDL_SCANCODE_SPACE},
#if RAGE_NATIVE_SETTINGS
            {N64C_ACT_A, SDL_SCANCODE_TAB}, {N64C_ACT_DRIGHT, SDL_SCANCODE_Q},
            {N64C_ACT_DDOWN, SDL_SCANCODE_E},
#else
            {N64C_ACT_A, SDL_SCANCODE_RETURN}, {N64C_ACT_B, SDL_SCANCODE_E},
#endif
            {N64C_ACT_START, SDL_SCANCODE_ESCAPE}, {N64C_ACT_WALK, SDL_SCANCODE_LSHIFT},
        };
        for (size_t i = 0; i < sizeof keys / sizeof *keys; ++i)
            put(binds, player, keys[i].action, 0, key(keys[i].code));
        put(binds, player, N64C_ACT_LOOK_UP, 4, (N64cBind){N64C_BIND_MOUSE_LOOK, -1, 1});
        put(binds, player, N64C_ACT_LOOK_DOWN, 4, (N64cBind){N64C_BIND_MOUSE_LOOK, 1, 1});
        put(binds, player, N64C_ACT_LOOK_LEFT, 4, (N64cBind){N64C_BIND_MOUSE_LOOK, -1, 0});
        put(binds, player, N64C_ACT_LOOK_RIGHT, 4, (N64cBind){N64C_BIND_MOUSE_LOOK, 1, 0});
        put(binds, player, N64C_ACT_Z, 4, (N64cBind){N64C_BIND_MOUSE_BUTTON, 0, SDL_BUTTON_LEFT});
#if RAGE_NATIVE_SETTINGS
        put(binds, player, N64C_ACT_DLEFT, 1, key(SDL_SCANCODE_F));
        /* Fire is on the left button and on Left Ctrl, the usual shooter key for it. */
        put(binds, player, N64C_ACT_Z, 1, key(SDL_SCANCODE_LCTRL));
        put(binds, player, N64C_ACT_B, 4, (N64cBind){N64C_BIND_MOUSE_BUTTON, 0, SDL_BUTTON_RIGHT});
        put(binds, player, N64C_ACT_DLEFT, 4, (N64cBind){N64C_BIND_MOUSE_BUTTON, 0, N64C_MOUSE_WHEEL_UP});
        put(binds, player, N64C_ACT_DRIGHT, 4, (N64cBind){N64C_BIND_MOUSE_BUTTON, 0, N64C_MOUSE_WHEEL_DOWN});
#else
        put(binds, player, N64C_ACT_A, 4, (N64cBind){N64C_BIND_MOUSE_BUTTON, 0, N64C_MOUSE_WHEEL_UP});
        put(binds, player, N64C_ACT_DLEFT, 4, (N64cBind){N64C_BIND_MOUSE_BUTTON, 0, N64C_MOUSE_WHEEL_DOWN});
#endif
    } else if (player == 0) { /* the keyboard belongs to player 1 until another player binds keys */
        static const struct { int action, slot; SDL_Scancode code; } keys[] = {
            {N64C_ACT_STICK_LEFT, 0, SDL_SCANCODE_LEFT}, {N64C_ACT_STICK_RIGHT, 0, SDL_SCANCODE_RIGHT},
            {N64C_ACT_STICK_UP, 0, SDL_SCANCODE_UP}, {N64C_ACT_STICK_DOWN, 0, SDL_SCANCODE_DOWN},
            {N64C_ACT_A, 0, SDL_SCANCODE_X}, {N64C_ACT_B, 0, SDL_SCANCODE_C}, {N64C_ACT_Z, 0, SDL_SCANCODE_Z},
            {N64C_ACT_START, 0, SDL_SCANCODE_RETURN}, {N64C_ACT_L, 0, SDL_SCANCODE_A}, {N64C_ACT_R, 0, SDL_SCANCODE_S},
            {N64C_ACT_CUP, 0, SDL_SCANCODE_I}, {N64C_ACT_CDOWN, 0, SDL_SCANCODE_K},
            {N64C_ACT_CLEFT, 0, SDL_SCANCODE_J}, {N64C_ACT_CRIGHT, 0, SDL_SCANCODE_L},
            {N64C_ACT_DUP, 0, SDL_SCANCODE_T}, {N64C_ACT_DDOWN, 0, SDL_SCANCODE_G},
            {N64C_ACT_DLEFT, 0, SDL_SCANCODE_F}, {N64C_ACT_DRIGHT, 0, SDL_SCANCODE_H}};
        for (size_t i = 0; i < sizeof keys / sizeof *keys; ++i)
            put(binds, 0, keys[i].action, keys[i].slot, key(keys[i].code));
        if (scheme == 1) put(binds, 0, N64C_ACT_WALK, 0, key(SDL_SCANCODE_LSHIFT));
    }
    put(binds, player, N64C_ACT_A, 2, btn(SDL_GAMEPAD_BUTTON_SOUTH));
    put(binds, player, N64C_ACT_B, 2, btn(SDL_GAMEPAD_BUTTON_EAST));
    put(binds, player, N64C_ACT_Z, 2, axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 1));
    put(binds, player, N64C_ACT_Z, 3, axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 1));
    put(binds, player, N64C_ACT_L, 2, btn(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER));
    put(binds, player, N64C_ACT_R, 2, btn(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER));
    put(binds, player, N64C_ACT_START, 2, btn(SDL_GAMEPAD_BUTTON_START));
    put(binds, player, scheme == 2 ? N64C_ACT_LOOK_UP : N64C_ACT_CUP, 2, axis(SDL_GAMEPAD_AXIS_RIGHTY, -1));
    put(binds, player, N64C_ACT_CUP, 3, btn(SDL_GAMEPAD_BUTTON_NORTH));
    put(binds, player, scheme == 2 ? N64C_ACT_LOOK_DOWN : N64C_ACT_CDOWN, 2, axis(SDL_GAMEPAD_AXIS_RIGHTY, 1));
    put(binds, player, scheme == 2 ? N64C_ACT_LOOK_LEFT : N64C_ACT_CLEFT, 2, axis(SDL_GAMEPAD_AXIS_RIGHTX, -1));
    put(binds, player, N64C_ACT_CLEFT, 3, btn(SDL_GAMEPAD_BUTTON_WEST));
    put(binds, player, scheme == 2 ? N64C_ACT_LOOK_RIGHT : N64C_ACT_CRIGHT, 2, axis(SDL_GAMEPAD_AXIS_RIGHTX, 1));
    put(binds, player, N64C_ACT_DUP, 2, btn(SDL_GAMEPAD_BUTTON_DPAD_UP));
    put(binds, player, N64C_ACT_DDOWN, 2, btn(SDL_GAMEPAD_BUTTON_DPAD_DOWN));
    put(binds, player, N64C_ACT_DLEFT, 2, btn(SDL_GAMEPAD_BUTTON_DPAD_LEFT));
    put(binds, player, N64C_ACT_DRIGHT, 2, btn(SDL_GAMEPAD_BUTTON_DPAD_RIGHT));
    put(binds, player, N64C_ACT_STICK_UP, 2, axis(SDL_GAMEPAD_AXIS_LEFTY, -1));
    put(binds, player, N64C_ACT_STICK_DOWN, 2, axis(SDL_GAMEPAD_AXIS_LEFTY, 1));
    put(binds, player, N64C_ACT_STICK_LEFT, 2, axis(SDL_GAMEPAD_AXIS_LEFTX, -1));
    put(binds, player, N64C_ACT_STICK_RIGHT, 2, axis(SDL_GAMEPAD_AXIS_LEFTX, 1));
#if RAGE_NATIVE_SETTINGS
    if (scheme == 2) {
        put(binds, player, N64C_ACT_A, 2, axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 1));
        put(binds, player, N64C_ACT_A, 3, (N64cBind){0});
        put(binds, player, N64C_ACT_B, 2, axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 1));
        put(binds, player, N64C_ACT_B, 3, (N64cBind){0});
        put(binds, player, N64C_ACT_Z, 2, btn(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER));
        put(binds, player, N64C_ACT_Z, 3, (N64cBind){0});
        put(binds, player, N64C_ACT_R, 2, btn(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER));
        put(binds, player, N64C_ACT_R, 3, btn(SDL_GAMEPAD_BUTTON_SOUTH));
        put(binds, player, N64C_ACT_L, 2, (N64cBind){0});
        put(binds, player, N64C_ACT_L, 3, (N64cBind){0});
        put(binds, player, N64C_ACT_CLEFT, 3, (N64cBind){0});
        put(binds, player, N64C_ACT_DUP, 2, (N64cBind){0});
        put(binds, player, N64C_ACT_DLEFT, 2, btn(SDL_GAMEPAD_BUTTON_WEST));
        put(binds, player, N64C_ACT_DLEFT, 3, btn(SDL_GAMEPAD_BUTTON_DPAD_LEFT));
        put(binds, player, N64C_ACT_DRIGHT, 2, btn(SDL_GAMEPAD_BUTTON_EAST));
        put(binds, player, N64C_ACT_DRIGHT, 3, btn(SDL_GAMEPAD_BUTTON_DPAD_RIGHT));
    }
    menu_defaults(binds, player);
#endif
}
void n64c_binds_player_defaults(N64cBinds *binds, int player)
{
    n64c_binds_player_scheme_defaults(binds, player, 0);
#if RAGE_NATIVE_SETTINGS
    /* A first run plays the Modern scheme, so the stored mouse default is its mouse group and fire is on the left
     * button. The classic table has no mouse slot to store that. */
    if (player != 0) return;
    N64cBinds *modern = malloc(sizeof *modern);
    if (!modern) return;
    memset(modern, 0, sizeof *modern);
    n64c_binds_player_scheme_defaults(modern, player, 2);
    for (int action = 0; action < N64C_ALL_ACT_COUNT; ++action)
        for (int slot = 0; slot < N64C_SLOTS_PER_DEVICE; ++slot) {
            const int at = N64C_DEV_MOUSE * N64C_SLOTS_PER_DEVICE + slot;
            binds->player[player].slot[action][at] = modern->player[player].slot[action][at];
        }
    free(modern);
#endif
}

/* The default of a pad, by button position and the same for every layout. Jump is L1 and South (the N64 R button), fire
 * is R1 (Z), alt fire / weapon mode is R2 (B), weapon wheel / weapon select is L2 (A), previous weapon is West and
 * D-Pad Left (D-Left), and next weapon is East and D-Pad Right (D-Right). The slots 0 and 1 are the two gamepad slots.
 * North keeps its C-Up slot, C-Left stays on the right stick only, and L stays free. */
void n64c_binds_pad_defaults(N64cPadMap *out)
{
    N64cBinds *work = malloc(sizeof *work);
    memset(out, 0, sizeof *out);
    if (!work) return;
    memset(work, 0, sizeof *work);
    n64c_binds_player_scheme_defaults(work, 1, 0); /* a player other than the first holds no keyboard or mouse */
    for (int action = 0; action < N64C_ALL_ACT_COUNT; ++action)
        for (int slot = 0; slot < N64C_SLOTS_PER_DEVICE; ++slot)
            out->slot[action][slot] = work->player[1].slot[action][N64C_DEV_GAMEPAD * N64C_SLOTS_PER_DEVICE + slot];
    /* The PC layout looks with the look actions, so the map holds the right stick there as its own binds beside the
     * C buttons the other layouts look with. */
    memset(work, 0, sizeof *work);
    n64c_binds_player_scheme_defaults(work, 1, 2);
    for (int action = N64C_ACT_LOOK_UP; action <= N64C_ACT_LOOK_RIGHT; ++action)
        for (int slot = 0; slot < N64C_SLOTS_PER_DEVICE; ++slot)
            out->slot[action][slot] = work->player[1].slot[action][N64C_DEV_GAMEPAD * N64C_SLOTS_PER_DEVICE + slot];
    free(work);
    const N64cBind none = {0};
    for (int slot = 0; slot < N64C_SLOTS_PER_DEVICE; ++slot) {
        out->slot[N64C_ACT_Z][slot] = none;
        out->slot[N64C_ACT_L][slot] = none;
        out->slot[N64C_ACT_R][slot] = none;
        out->slot[N64C_ACT_B][slot] = none;
    }
    out->slot[N64C_ACT_R][0] = btn(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
    out->slot[N64C_ACT_R][1] = btn(SDL_GAMEPAD_BUTTON_SOUTH);
    out->slot[N64C_ACT_Z][0] = btn(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
    out->slot[N64C_ACT_B][0] = axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 1);
    out->slot[N64C_ACT_A][0] = axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 1);
    out->slot[N64C_ACT_A][1] = none;
    out->slot[N64C_ACT_CLEFT][1] = none;
    out->slot[N64C_ACT_DLEFT][0] = btn(SDL_GAMEPAD_BUTTON_WEST);
    out->slot[N64C_ACT_DLEFT][1] = btn(SDL_GAMEPAD_BUTTON_DPAD_LEFT);
    out->slot[N64C_ACT_DRIGHT][0] = btn(SDL_GAMEPAD_BUTTON_EAST);
    out->slot[N64C_ACT_DRIGHT][1] = btn(SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
}
int n64c_binds_legacy_pad(const N64cBinds *binds, int player, N64cPadMap *out)
{
    if (!binds || player < 0 || player >= N64C_PLAYERS) return 0;
    if (!(binds->device_override[player] & (1u << N64C_DEV_GAMEPAD))) return 0;
    const int first = N64C_DEV_GAMEPAD * N64C_SLOTS_PER_DEVICE;
    if (out)
        for (int action = 0; action < N64C_ALL_ACT_COUNT; ++action)
            for (int slot = 0; slot < N64C_SLOTS_PER_DEVICE; ++slot)
                out->slot[action][slot] = binds->player[player].slot[action][first + slot];
    return 1;
}
void n64c_binds_pad_base(const N64cBinds *binds, int port, N64cPadMap *out)
{
    if (n64c_binds_legacy_pad(binds, port, out)) return;
    if (binds && binds->has_template) *out = binds->pad_template;
    else n64c_binds_pad_defaults(out);
}
#if RAGE_NATIVE_SETTINGS
/* The factory menu confirm and back sit on the south and east buttons, the positions of an Xbox pad. On a pad whose east
 * button SDL labels A (n64c_input_pad_label_swap) the factory table trades them: confirm on east, back on south. */
static void swap_menu_face(N64cPadMap *map)
{
    static const int actions[] = {N64C_ACT_MENU_CONFIRM, N64C_ACT_MENU_BACK};
    for (size_t i = 0; i < sizeof actions / sizeof *actions; ++i)
        for (int slot = 0; slot < N64C_SLOTS_PER_DEVICE; ++slot) {
            N64cBind *bind = &map->slot[actions[i]][slot];
            if (bind->kind != N64C_BIND_PAD_BUTTON) continue;
            if (bind->code == SDL_GAMEPAD_BUTTON_SOUTH) bind->code = SDL_GAMEPAD_BUTTON_EAST;
            else if (bind->code == SDL_GAMEPAD_BUTTON_EAST) bind->code = SDL_GAMEPAD_BUTTON_SOUTH;
        }
}
static int labelled(const char *id) { return id && *id && n64c_input_pad_label_swap(id); }
#else
static void swap_menu_face(N64cPadMap *map) { (void)map; }
static int labelled(const char *id) { (void)id; return 0; }
#endif
/* What a pad with no scheme of its own plays: the base, and when that base is the factory table (no edited legacy slots, no
 * template of an older build) and the pad is label swapped, the factory of that pad. A table the player made is never
 * touched. */
static void pad_start(const N64cBinds *binds, const char *id, int port, N64cPadMap *out)
{
    n64c_binds_pad_base(binds, port, out);
    if (labelled(id) && !n64c_binds_legacy_pad(binds, port, NULL) && !(binds && binds->has_template))
        swap_menu_face(out);
}
int n64c_binds_pad_is_previous_defaults(const N64cPadMap *map)
{
    if (!map) return 0;
    N64cPadMap old;
    n64c_binds_pad_defaults(&old);
    const N64cBind none = {0};
    old.slot[N64C_ACT_R][1] = none;
    old.slot[N64C_ACT_B][0] = btn(SDL_GAMEPAD_BUTTON_EAST);
    old.slot[N64C_ACT_B][1] = axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 1);
    old.slot[N64C_ACT_A][0] = btn(SDL_GAMEPAD_BUTTON_SOUTH);
    old.slot[N64C_ACT_A][1] = none;
    old.slot[N64C_ACT_CLEFT][1] = btn(SDL_GAMEPAD_BUTTON_WEST);
    old.slot[N64C_ACT_DLEFT][0] = btn(SDL_GAMEPAD_BUTTON_DPAD_LEFT);
    old.slot[N64C_ACT_DLEFT][1] = none;
    old.slot[N64C_ACT_DRIGHT][0] = btn(SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    old.slot[N64C_ACT_DRIGHT][1] = none;
    if (!memcmp(map, &old, sizeof old)) return 1;
    swap_menu_face(&old);
    return !memcmp(map, &old, sizeof old);
}
void n64c_binds_pad_map(const N64cBinds *binds, const char *id, int port, N64cPadMap *out)
{
    const N64cPadScheme *stored = n64c_binds_pad_find(binds, id);
    if (stored) *out = stored->map;
    else pad_start(binds, id, port, out);
}
void n64c_binds_compose_pad(const N64cBinds *binds, const char *pad_id, int port, int layout, N64cPlayerBinds *out)
{
    const int first = N64C_DEV_GAMEPAD * N64C_SLOTS_PER_DEVICE;
    N64cPadMap map;
    const int present = pad_id && *pad_id;
    if (present) n64c_binds_pad_map(binds, pad_id, port, &map);
    for (int action = 0; action < N64C_ALL_ACT_COUNT; ++action)
        for (int slot = 0; slot < N64C_SLOTS_PER_DEVICE; ++slot)
            out->slot[action][first + slot] = present ? map.slot[action][slot] : (N64cBind){0};
    if (layout != 2) {
        /* The look actions are the PC layout's. The other layouts look with the C buttons, which hold the same stick. */
        for (int action = N64C_ACT_LOOK_UP; action <= N64C_ACT_LOOK_RIGHT; ++action)
            for (int slot = 0; slot < N64C_SLOTS_PER_DEVICE; ++slot) out->slot[action][first + slot] = (N64cBind){0};
        return;
    }
    /* The PC layout looks with the look actions, which the map holds as their own binds. A right stick axis on a C
     * button is how the other layouts look, so the PC layout does not play it. A C button on the face or shoulder
     * buttons stays what the scheme made it. */
    for (int c = 0; c < 4; ++c)
        for (int slot = 0; slot < N64C_SLOTS_PER_DEVICE; ++slot) {
            N64cBind *bind = &out->slot[N64C_ACT_CUP + c][first + slot];
            if (bind->kind == N64C_BIND_PAD_AXIS &&
                (bind->code == SDL_GAMEPAD_AXIS_RIGHTX || bind->code == SDL_GAMEPAD_AXIS_RIGHTY))
                *bind = (N64cBind){0};
        }
}
/* The scheme of one pad, made from the base on port when the pad has none. NULL when the id does not fit. */
static N64cPadScheme *scheme_of(N64cBinds *binds, const char *id, int port, const N64cPadMap *start)
{
    if (!binds || !id || !*id || strlen(id) >= N64C_BIND_ID_MAX) return NULL;
    const N64cPadScheme *found = n64c_binds_pad_find(binds, id);
    int at = found ? (int)(found - binds->pad) : -1;
    if (at < 0) {
        N64cPadMap base;
        if (start) base = *start;
        else pad_start(binds, id, port, &base);
        if (binds->pad_count >= N64C_BIND_PADS) { /* the oldest scheme goes, and the log names whose */
            fprintf(stderr, "n64c_binds: %d pad schemes held, the scheme of %s is dropped for %s\n", N64C_BIND_PADS,
                    binds->pad[0].id, id);
            memmove(&binds->pad[0], &binds->pad[1], sizeof binds->pad[0] * (N64C_BIND_PADS - 1));
            --binds->pad_count;
        }
        at = binds->pad_count++;
        memset(&binds->pad[at], 0, sizeof binds->pad[at]);
        snprintf(binds->pad[at].id, sizeof binds->pad[at].id, "%s", id);
        binds->pad[at].map = base;
    }
    return &binds->pad[at];
}
int n64c_binds_pad_reset(N64cBinds *binds, const char *id)
{
    N64cPadMap defaults;
    n64c_binds_pad_defaults(&defaults);
    if (labelled(id)) swap_menu_face(&defaults);
    N64cPadScheme *scheme = scheme_of(binds, id, -1, &defaults);
    if (!scheme) return 0;
    scheme->map = defaults;
    return 1;
}
void n64c_binds_kbm_reset(N64cBinds *binds)
{
    if (!binds) return;
    N64cBinds *work = malloc(sizeof *work);
    if (!work) return;
    memset(work, 0, sizeof *work);
    n64c_binds_player_defaults(work, 0);
    for (int action = 0; action < N64C_ALL_ACT_COUNT; ++action) {
        for (int slot = 0; slot < N64C_SLOTS_PER_DEVICE; ++slot) {
            binds->player[0].slot[action][N64C_DEV_KEYBOARD * N64C_SLOTS_PER_DEVICE + slot] =
                work->player[0].slot[action][N64C_DEV_KEYBOARD * N64C_SLOTS_PER_DEVICE + slot];
            binds->player[0].slot[action][N64C_DEV_MOUSE * N64C_SLOTS_PER_DEVICE + slot] =
                work->player[0].slot[action][N64C_DEV_MOUSE * N64C_SLOTS_PER_DEVICE + slot];
        }
    }
    binds->device_override[0] &= ~((1u << N64C_DEV_KEYBOARD) | (1u << N64C_DEV_MOUSE));
    free(work);
}
int n64c_binds_pad_set(N64cBinds *binds, const char *id, int port, int action, int slot, N64cBind bind)
{
    if (!binds || !id || !*id || strlen(id) >= N64C_BIND_ID_MAX || action < 0 || action >= N64C_ALL_ACT_COUNT ||
        slot < 0 || slot >= N64C_SLOTS_PER_DEVICE || !n64c_bind_fits(N64C_DEV_GAMEPAD, &bind))
        return 0;
    if (bind.kind == N64C_BIND_NONE) bind = (N64cBind){0};
    N64cPadScheme *scheme = scheme_of(binds, id, port, NULL);
    if (!scheme) return 0;
    scheme->map.slot[action][slot] = bind;
    return 1;
}
/* What the player plays: a device the player edited (device_override) plays its stored slots, any other device plays the
 * factory table of this scheme. The flag is the only truth; a store written before it existed is brought to it once by
 * n64c_binds_migrate_unversioned. */
void n64c_binds_player_effective(const N64cBinds *binds, int player, int scheme, N64cPlayerBinds *out)
{
    /* n64c_look_scheme takes only a real scheme, so every caller that reads it back holds one. */
    if (scheme < 0 || scheme >= N64C_SCHEMES) {
        fprintf(stderr, "n64c_binds: control scheme %d is not one of the %d\n", scheme, N64C_SCHEMES);
        abort();
    }
    *out = binds->player[player];

    N64cBinds factory;
    n64c_binds_player_scheme_defaults(&factory, player, scheme);
    const size_t size = sizeof(N64cBind) * N64C_SLOTS_PER_DEVICE;
    for (int first = 0; first < N64C_SLOT_COUNT; first += N64C_SLOTS_PER_DEVICE) {
        if (binds->device_override[player] & (1u << n64c_bind_slot_device(first))) continue;
        for (int action = 0; action <= N64C_ACT_WALK; ++action)
            memcpy(&out->slot[action][first], &factory.player[player].slot[action][first], size);
    }
}

/* Whether the slots of one device of a player, over the actions from 0 up to and including last, equal those of table. */
static int device_matches(const N64cPlayerBinds *stored, const N64cPlayerBinds *table, int device, int last)
{
    const int first = device * N64C_SLOTS_PER_DEVICE;
    for (int action = 0; action <= last; ++action)
        if (memcmp(&stored->slot[action][first], &table->slot[action][first], sizeof(N64cBind) * N64C_SLOTS_PER_DEVICE))
            return 0;
    return 1;
}

#if RAGE_NATIVE_SETTINGS
/* The keyboard group a release before the Tab wheel wrote for the Modern scheme: the Modern factory with Return on the
 * wheel action, Left Ctrl on L and no F key. That release flagged it as edited too. It is no edit: it takes the current
 * factory, and the wheel key is Tab again. */
static int is_old_modern_keyboard(const N64cPlayerBinds *stored, const N64cPlayerBinds *modern)
{
    N64cPlayerBinds old = *modern;
    old.slot[N64C_ACT_A][0] = (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_RETURN};
    old.slot[N64C_ACT_L][0] = (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_LCTRL};
    old.slot[N64C_ACT_DLEFT][1] = (N64cBind){0};
    old.slot[N64C_ACT_Z][1] = (N64cBind){0};
    return device_matches(stored, &old, N64C_DEV_KEYBOARD, N64C_ACT_WALK);
}
#endif

void n64c_binds_migrate_unversioned(N64cBinds *binds)
{
    N64cBinds normal, classic;
#if RAGE_NATIVE_SETTINGS
    N64cBinds modern;
#endif
    for (int player = 0; player < N64C_PLAYERS; ++player) {
        n64c_binds_player_defaults(&normal, player);
        n64c_binds_player_scheme_defaults(&classic, player, 0);
#if RAGE_NATIVE_SETTINGS
        n64c_binds_player_scheme_defaults(&modern, player, 2);
#endif
        const N64cPlayerBinds *stored = &binds->player[player];
        for (int device = 0; device < N64C_DEV_COUNT; ++device) {
            int unedited;
#if RAGE_NATIVE_SETTINGS
            if (player == 0 && device == N64C_DEV_KEYBOARD && is_old_modern_keyboard(stored, &modern.player[player])) {
                binds->device_override[player] &= ~(1u << device);
                continue;
            }
#endif
            if (binds->device_override[player] & (1u << device)) continue;
            if (device == N64C_DEV_GAMEPAD) /* the gamepad slots hold every action, menu actions included */
                unedited = device_matches(stored, &normal.player[player], device, N64C_ALL_ACT_COUNT - 1);
            else
                unedited = device_matches(stored, &normal.player[player], device, N64C_ACT_WALK) ||
                           device_matches(stored, &classic.player[player], device, N64C_ACT_WALK);
            if (!unedited) binds->device_override[player] |= 1u << device;
        }
    }
}

void n64c_binds_defaults(N64cBinds *binds)
{
    memset(binds, 0, sizeof *binds);
    binds->button_threshold = N64C_BUTTON_THRESHOLD_FACTORY_RAW;
    for (int i = 0; i < N64C_TUNE_COUNT; ++i)
        n64c_binds_tuning_set(binds, i, n64c_tuning_ranges[i].initial);
    for (int p = 0; p < N64C_PLAYERS; ++p) n64c_binds_player_defaults(binds, p);
}
#endif
