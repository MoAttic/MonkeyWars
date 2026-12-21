/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_binds.h"
#include "../../shim/core/n64c_ranges.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const action_names[NATIVE_ALL_ACT_COUNT] = {
    "A", "B", "Z", "L", "R", "START", "C-UP", "C-DOWN", "C-LEFT", "C-RIGHT",
    "D-UP", "D-DOWN", "D-LEFT", "D-RIGHT", "STICK-UP", "STICK-DOWN", "STICK-LEFT", "STICK-RIGHT",
    "LOOK-UP", "LOOK-DOWN", "LOOK-LEFT", "LOOK-RIGHT", "WALK",
    "MENU-UP", "MENU-DOWN", "MENU-LEFT", "MENU-RIGHT", "MENU-CONFIRM", "MENU-BACK", "MENU-PAUSE",
};
const char *native_action_name(int action)
{
    return action >= 0 && action < NATIVE_ALL_ACT_COUNT ? action_names[action] : "?";
}
const NativeTuningRange native_tuning_ranges[NATIVE_TUNE_COUNT] = {
    [NATIVE_TUNE_MOUSE_SENSITIVITY] = {"in_mouseSensitivity", N64C_RANGE_SENSITIVITY_MIN, N64C_RANGE_SENSITIVITY_MAX, 8},
    [NATIVE_TUNE_MOUSE_INVERT] = {"in_mouseInvert", 0, N64C_RANGE_SWITCH_MAX, 0},
    [NATIVE_TUNE_DEADZONE] = {"in_deadzone", 0, N64C_RANGE_DEAD_ZONE_MAX, 24},
    [NATIVE_TUNE_LOOK_SENSITIVITY] = {"in_lookSensitivity", N64C_RANGE_SENSITIVITY_MIN, N64C_RANGE_SENSITIVITY_MAX, 16},
    [NATIVE_TUNE_WALK_TOGGLE] = {"in_walkToggle", 0, N64C_RANGE_SWITCH_MAX, 0},
    [NATIVE_TUNE_RUMBLE] = {"in_rumble", 0, N64C_RANGE_SWITCH_MAX, 1},
};
/* The dead zone setting is linear in raw axis units, on the scale where its factory setting (the tuning table's initial)
 * is the factory dead zone NATIVE_DEADZONE_FACTORY_RAW, so the factory setting keeps the raw value the controls always had
 * and every other setting lies on the same line. */
int native_deadzone_from_percent(int percent)
{
    return percent * NATIVE_DEADZONE_FACTORY_RAW / native_tuning_ranges[NATIVE_TUNE_DEADZONE].initial;
}
int native_deadzone_to_percent(int raw)
{
    const int unit = native_tuning_ranges[NATIVE_TUNE_DEADZONE].initial;
    return (raw * unit + NATIVE_DEADZONE_FACTORY_RAW / 2) / NATIVE_DEADZONE_FACTORY_RAW;
}
int native_binds_tuning_get(const NativeBinds *binds, NativeInputTuning setting)
{
    switch (setting) {
    case NATIVE_TUNE_MOUSE_SENSITIVITY: return binds->mouse_sensitivity;
    case NATIVE_TUNE_MOUSE_INVERT: return binds->mouse_invert;
    case NATIVE_TUNE_DEADZONE: return native_deadzone_to_percent(binds->deadzone);
    case NATIVE_TUNE_LOOK_SENSITIVITY: return binds->look_sensitivity;
    case NATIVE_TUNE_WALK_TOGGLE: return binds->walk_toggle;
    case NATIVE_TUNE_RUMBLE: return binds->rumble;
    default: return 0;
    }
}
int native_binds_tuning_set(NativeBinds *binds, NativeInputTuning setting, int value)
{
    if ((unsigned)setting >= NATIVE_TUNE_COUNT || value < native_tuning_ranges[setting].minimum ||
        value > native_tuning_ranges[setting].maximum) return 0;
    switch (setting) {
    case NATIVE_TUNE_MOUSE_SENSITIVITY: binds->mouse_sensitivity = value; break;
    case NATIVE_TUNE_MOUSE_INVERT: binds->mouse_invert = value; break;
    case NATIVE_TUNE_DEADZONE: binds->deadzone = native_deadzone_from_percent(value); break;
    case NATIVE_TUNE_LOOK_SENSITIVITY: binds->look_sensitivity = value; break;
    case NATIVE_TUNE_WALK_TOGGLE: binds->walk_toggle = value; break;
    case NATIVE_TUNE_RUMBLE: binds->rumble = value; break;
    default: return 0;
    }
    return 1;
}
int native_bind_fits(int device, const NativeBind *bind)
{
    switch (bind->kind) {
    case NATIVE_BIND_NONE: return 1;
    case NATIVE_BIND_KEY: return device == NATIVE_DEV_KEYBOARD && bind->code > 0;
    case NATIVE_BIND_PAD_BUTTON: return device == NATIVE_DEV_GAMEPAD && bind->code >= 0;
    case NATIVE_BIND_PAD_AXIS: return device == NATIVE_DEV_GAMEPAD && bind->code >= 0 && (bind->dir == 1 || bind->dir == -1);
    case NATIVE_BIND_MOUSE_BUTTON: return device == NATIVE_DEV_MOUSE && bind->code > 0;
    case NATIVE_BIND_MOUSE_LOOK:
        return device == NATIVE_DEV_MOUSE && (bind->code == 0 || bind->code == 1) && (bind->dir == 1 || bind->dir == -1);
    }
    return 0;
}
int native_mouse_bind_supported(const NativeBind *bind)
{
    if (!native_bind_fits(NATIVE_DEV_MOUSE, bind)) return 0;
    if (bind->kind != NATIVE_BIND_MOUSE_BUTTON) return 1;
    return bind->dir == 0 &&
           (bind->code <= 32 || bind->code == NATIVE_MOUSE_WHEEL_UP || bind->code == NATIVE_MOUSE_WHEEL_DOWN);
}
int native_bind_equal(const NativeBind *a, const NativeBind *b)
{
    return a->kind == b->kind && a->code == b->code && a->dir == b->dir;
}
int native_binds_set(NativeBinds *binds, int player, int action, int slot, NativeBind bind)
{
    if (!binds || player < 0 || player >= NATIVE_PLAYERS || action < 0 || action >= NATIVE_ALL_ACT_COUNT || slot < 0 ||
        slot >= NATIVE_SLOT_COUNT || !native_bind_fits(native_bind_slot_device(slot), &bind))
        return 0;
    if (bind.kind == NATIVE_BIND_NONE) bind = (NativeBind){0};
    binds->player[player].slot[action][slot] = bind;
    return 1;
}
/* Keyboard and mouse are one physical device for every port; a pad belongs to its port only. */
int native_binds_conflict(const NativeBinds *binds, int player, int action, int slot, int *other_player,
                        int *other_action)
{
    if (!binds || player < 0 || player >= NATIVE_PLAYERS || action < 0 || action >= NATIVE_ALL_ACT_COUNT || slot < 0 ||
        slot >= NATIVE_SLOT_COUNT)
        return 0;
    const NativeBind *mine = &binds->player[player].slot[action][slot];
    if (mine->kind == NATIVE_BIND_NONE) return 0;
    int device = native_bind_slot_device(slot);
    for (int p = 0; p < NATIVE_PLAYERS; ++p) {
        if (device == NATIVE_DEV_GAMEPAD && p != player) continue;
        for (int a = 0; a < NATIVE_ALL_ACT_COUNT; ++a) {
            if (p == player && a == action) continue;
            if (native_action_is_menu(a) != native_action_is_menu(action)) continue;
            /* Back takes precedence when both actions share the same control. */
            if (p == player && ((a == NATIVE_ACT_MENU_BACK && action == NATIVE_ACT_MENU_PAUSE) ||
                                (a == NATIVE_ACT_MENU_PAUSE && action == NATIVE_ACT_MENU_BACK))) continue;
            for (int s = device * NATIVE_SLOTS_PER_DEVICE; s < (device + 1) * NATIVE_SLOTS_PER_DEVICE; ++s)
                if (native_bind_equal(mine, &binds->player[p].slot[a][s])) {
                    if (other_player) *other_player = p;
                    if (other_action) *other_action = a;
                    return 1;
                }
        }
    }
    return 0;
}
void native_binds_back_takes_pause(NativePlayerBinds *table)
{
    for (int device = 0; device < NATIVE_DEV_COUNT; ++device) {
        const int first = device * NATIVE_SLOTS_PER_DEVICE;
        for (int pause = first; pause < first + NATIVE_SLOTS_PER_DEVICE; ++pause)
            for (int back = first; back < first + NATIVE_SLOTS_PER_DEVICE; ++back)
                if (table->slot[NATIVE_ACT_MENU_PAUSE][pause].kind != NATIVE_BIND_NONE &&
                    native_bind_equal(&table->slot[NATIVE_ACT_MENU_PAUSE][pause], &table->slot[NATIVE_ACT_MENU_BACK][back]))
                    table->slot[NATIVE_ACT_MENU_PAUSE][pause] = (NativeBind){0};
    }
}
const NativePadScheme *native_binds_pad_find(const NativeBinds *binds, const char *id)
{
    if (!binds || !id || !*id) return NULL;
    for (int i = 0; i < binds->pad_count && i < NATIVE_BIND_PADS; ++i)
        if (!strncmp(binds->pad[i].id, id, NATIVE_BIND_ID_MAX)) return &binds->pad[i];
    return NULL;
}
/* A pad belongs to one scheme only: no other pad and no player is compared. */
int native_binds_pad_conflict(const NativePadMap *map, int action, int slot, int *other_action)
{
    if (!map || action < 0 || action >= NATIVE_ALL_ACT_COUNT || slot < 0 || slot >= NATIVE_SLOTS_PER_DEVICE) return 0;
    const NativeBind *mine = &map->slot[action][slot];
    if (mine->kind == NATIVE_BIND_NONE) return 0;
    for (int a = 0; a < NATIVE_ALL_ACT_COUNT; ++a) {
        if (a == action) continue;
        if (native_action_is_menu(a) != native_action_is_menu(action)) continue;
        if ((a == NATIVE_ACT_MENU_BACK && action == NATIVE_ACT_MENU_PAUSE) ||
            (a == NATIVE_ACT_MENU_PAUSE && action == NATIVE_ACT_MENU_BACK)) continue;
        for (int s = 0; s < NATIVE_SLOTS_PER_DEVICE; ++s)
            if (native_bind_equal(mine, &map->slot[a][s])) {
                if (other_action) *other_action = a;
                return 1;
            }
    }
    return 0;
}
/* Keyboard and mouse are one scheme: no other player and no pad is compared. */
int native_binds_kbm_conflict(const NativePlayerBinds *kbm, int action, int slot, int *other_action)
{
    if (!kbm || action < 0 || action >= NATIVE_ALL_ACT_COUNT || slot < 0 || slot >= NATIVE_SLOT_COUNT) return 0;
    const int device = native_bind_slot_device(slot);
    if (device == NATIVE_DEV_GAMEPAD) return 0;
    const NativeBind *mine = &kbm->slot[action][slot];
    if (mine->kind == NATIVE_BIND_NONE) return 0;
    for (int a = 0; a < NATIVE_ALL_ACT_COUNT; ++a) {
        if (a == action) continue;
        if (native_action_is_menu(a) != native_action_is_menu(action)) continue;
        if ((a == NATIVE_ACT_MENU_BACK && action == NATIVE_ACT_MENU_PAUSE) ||
            (a == NATIVE_ACT_MENU_PAUSE && action == NATIVE_ACT_MENU_BACK)) continue;
        for (int s = device * NATIVE_SLOTS_PER_DEVICE; s < (device + 1) * NATIVE_SLOTS_PER_DEVICE; ++s)
            if (native_bind_equal(mine, &kbm->slot[a][s])) {
                if (other_action) *other_action = a;
                return 1;
            }
    }
    return 0;
}
int native_binds_conflict_count(const NativeBinds *binds)
{
    int count = 0;
    for (int p = 0; p < NATIVE_PLAYERS; ++p)
        for (int a = 0; a < NATIVE_ALL_ACT_COUNT; ++a)
            for (int s = 0; s < NATIVE_SLOT_COUNT; ++s)
                count += native_binds_conflict(binds, p, a, s, NULL, NULL);
    return count;
}
int native_binds_player_has_device(const NativeBinds *binds, int player, int device)
{
    for (int a = 0; a < NATIVE_ALL_ACT_COUNT; ++a)
        for (int s = device * NATIVE_SLOTS_PER_DEVICE; s < (device + 1) * NATIVE_SLOTS_PER_DEVICE; ++s)
            if (binds->player[player].slot[a][s].kind != NATIVE_BIND_NONE) return 1;
    return 0;
}
int native_binds_has_mouse(const NativeBinds *binds)
{
    for (int p = 0; p < NATIVE_PLAYERS; ++p)
        for (int a = 0; a <= NATIVE_ACT_WALK; ++a)
            for (int s = NATIVE_DEV_MOUSE * NATIVE_SLOTS_PER_DEVICE; s < NATIVE_SLOT_COUNT; ++s)
                if (binds->player[p].slot[a][s].kind != NATIVE_BIND_NONE) return 1;
    return 0;
}
int native_binds_has_mouse_look(const NativeBinds *binds)
{
    for (int p = 0; p < NATIVE_PLAYERS; ++p)
        for (int a = 0; a < NATIVE_ALL_ACT_COUNT; ++a)
            for (int s = NATIVE_DEV_MOUSE * NATIVE_SLOTS_PER_DEVICE; s < NATIVE_SLOT_COUNT; ++s)
                if (binds->player[p].slot[a][s].kind == NATIVE_BIND_MOUSE_LOOK) return 1;
    return 0;
}
/* ---- text form ---- */
static int format_bind(const NativeBind *b, char *out, size_t cap)
{
    switch (b->kind) {
    case NATIVE_BIND_KEY: return snprintf(out, cap, "key:%d", b->code);
    case NATIVE_BIND_PAD_BUTTON: return snprintf(out, cap, "btn:%d", b->code);
    case NATIVE_BIND_PAD_AXIS: return snprintf(out, cap, "axis:%d%c", b->code, b->dir > 0 ? '+' : '-');
    case NATIVE_BIND_MOUSE_BUTTON: return snprintf(out, cap, "mouse:%d", b->code);
    case NATIVE_BIND_MOUSE_LOOK: return snprintf(out, cap, "look:%c%c", b->code ? 'y' : 'x', b->dir > 0 ? '+' : '-');
    default: return snprintf(out, cap, "none");
    }
}
size_t native_binds_format(const NativeBinds *binds, char *buf, size_t cap)
{
    size_t n = 0;
    char line[256];
#define EMIT(...) do { int w_ = snprintf(line, sizeof line, __VA_ARGS__); \
    if (n + (size_t)w_ + 1 <= cap) { memcpy(buf + n, line, (size_t)w_ + 1); } \
    n += (size_t)w_; } while (0)
    EMIT("# monkeywars controls: one line per N64 input, slots keyboard1 keyboard2 pad1 pad2 mouse1 mouse2\n");
    EMIT("# key:<scancode> btn:<button> axis:<axis>+|- mouse:<button> look:x|y+|- none\n");
    EMIT("deadzone = %d\nbutton_threshold = %d\nmouse_sensitivity = %d\n", binds->deadzone, binds->button_threshold,
         binds->mouse_sensitivity);
    EMIT("mouse_invert = %d\nlook_sensitivity = %d\nwalk_toggle = %d\nrumble = %d\n",
         binds->mouse_invert, binds->look_sensitivity, binds->walk_toggle, binds->rumble);
    for (int p = 0; p < NATIVE_PLAYERS; ++p) {
        EMIT("[player%d]\n", p + 1);
        if (binds->device_override[p]) EMIT("device_override = %u\n", binds->device_override[p]);
        for (int a = 0; a < NATIVE_ALL_ACT_COUNT; ++a) {
            char row[200], tok[32];
            int len = snprintf(row, sizeof row, "%s =", native_action_name(a));
            for (int s = 0; s < NATIVE_SLOT_COUNT; ++s) {
                format_bind(&binds->player[p].slot[a][s], tok, sizeof tok);
                len += snprintf(row + len, sizeof row - (size_t)len, " %s", tok);
            }
            EMIT("%s\n", row);
        }
    }
#undef EMIT
    if (cap) buf[n < cap ? n : cap - 1] = 0;
    return n;
}
static int parse_int(const char *s, char **end) { return (int)strtol(s, end, 10); }
static int parse_bind(const char *tok, NativeBind *out)
{
    char *end;
    *out = (NativeBind){0};
    if (!strcmp(tok, "none")) return 1;
    if (!strncmp(tok, "key:", 4)) { out->kind = NATIVE_BIND_KEY; out->code = (short)parse_int(tok + 4, &end); return !*end; }
    if (!strncmp(tok, "btn:", 4)) { out->kind = NATIVE_BIND_PAD_BUTTON; out->code = (short)parse_int(tok + 4, &end); return !*end; }
    if (!strncmp(tok, "mouse:", 6)) { out->kind = NATIVE_BIND_MOUSE_BUTTON; out->code = (short)parse_int(tok + 6, &end); return !*end; }
    if (!strncmp(tok, "axis:", 5)) {
        out->kind = NATIVE_BIND_PAD_AXIS;
        out->code = (short)parse_int(tok + 5, &end);
        if (*end != '+' && *end != '-') return 0;
        out->dir = *end == '+' ? 1 : -1;
        return !end[1];
    }
    if (!strncmp(tok, "look:", 5) && (tok[5] == 'x' || tok[5] == 'y') && (tok[6] == '+' || tok[6] == '-') && !tok[7]) {
        out->kind = NATIVE_BIND_MOUSE_LOOK;
        out->code = tok[5] == 'y';
        out->dir = tok[6] == '+' ? 1 : -1;
        return 1;
    }
    return 0;
}
static void fail(char *err, size_t cap, int line, const char *why, const char *what)
{
    if (err && cap) snprintf(err, cap, "line %d: %s%s%s", line, why, *what ? " " : "", what);
}
int native_binds_parse(NativeBinds *binds, const char *text, char *err, size_t errcap)
{
    NativeBinds work = *binds;
    int player = -1, line_no = 0;
    const char *p = text;
    while (*p) {
        char line[256];
        size_t len = strcspn(p, "\n");
        ++line_no;
        if (len >= sizeof line) { fail(err, errcap, line_no, "line too long", ""); return 0; }
        memcpy(line, p, len);
        line[len] = 0;
        p += len + (p[len] == '\n');
        char *s = line;
        while (*s == ' ' || *s == '\t' || *s == '\r') ++s;
        size_t l = strlen(s);
        while (l && (s[l - 1] == ' ' || s[l - 1] == '\t' || s[l - 1] == '\r')) s[--l] = 0;
        if (!*s || *s == '#') continue;
        if (*s == '[') {
            if (strncmp(s, "[player", 7) || s[7] < '1' || s[7] > '0' + NATIVE_PLAYERS || strcmp(s + 8, "]")) {
                fail(err, errcap, line_no, "unknown section", s);
                return 0;
            }
            player = s[7] - '1';
            continue;
        }
        char *eq = strchr(s, '=');
        if (!eq) { fail(err, errcap, line_no, "expected name = value:", s); return 0; }
        *eq = 0;
        char *key = s, *val = eq + 1;
        size_t kl = strlen(key);
        while (kl && key[kl - 1] == ' ') key[--kl] = 0;
        while (*val == ' ') ++val;
        if (player < 0) {
            char *end;
            int n = parse_int(val, &end);
            int *dst = !strcmp(key, "deadzone") ? &work.deadzone : !strcmp(key, "button_threshold") ? &work.button_threshold :
                       !strcmp(key, "mouse_sensitivity") ? &work.mouse_sensitivity : NULL;
            if (*val && !*end && dst && n >= 0 && n <= 32767) {
                *dst = n;
                continue;
            }
            static const struct { const char *name; NativeInputTuning setting; } tuning[] = {
                {"mouse_invert", NATIVE_TUNE_MOUSE_INVERT}, {"look_sensitivity", NATIVE_TUNE_LOOK_SENSITIVITY},
                {"walk_toggle", NATIVE_TUNE_WALK_TOGGLE}, {"rumble", NATIVE_TUNE_RUMBLE},
            };
            size_t i;
            for (i = 0; i < sizeof tuning / sizeof *tuning; ++i)
                if (!strcmp(key, tuning[i].name)) break;
            if (!*val || *end || i == sizeof tuning / sizeof *tuning ||
                !native_binds_tuning_set(&work, tuning[i].setting, n)) {
                fail(err, errcap, line_no, "bad setting", key);
                return 0;
            }
            continue;
        }
        if (!strcmp(key, "device_override")) {
            char *end;
            int mask = parse_int(val, &end);
            if (!*val || *end || mask < 0 || mask >= (1 << NATIVE_DEV_COUNT)) {
                fail(err, errcap, line_no, "bad device mask", key);
                return 0;
            }
            work.device_override[player] = (unsigned)mask;
            continue;
        }
        int action = -1;
        for (int a = 0; a < NATIVE_ALL_ACT_COUNT; ++a)
            if (!strcmp(key, action_names[a])) action = a;
        if (action < 0) { fail(err, errcap, line_no, "unknown input", key); return 0; }
        NativeBind row[NATIVE_SLOT_COUNT];
        int count = 0;
        for (char *tok = strtok(val, " \t"); tok; tok = strtok(NULL, " \t")) {
            if (count == NATIVE_SLOT_COUNT || !parse_bind(tok, &row[count]) ||
                !native_bind_fits(native_bind_slot_device(count), &row[count])) {
                fail(err, errcap, line_no, count == NATIVE_SLOT_COUNT ? "too many slots:" : "bad bind", tok);
                return 0;
            }
            ++count;
        }
        if (count != NATIVE_SLOT_COUNT) { fail(err, errcap, line_no, "expected 6 slots for", key); return 0; }
        memcpy(work.player[player].slot[action], row, sizeof row);
    }
    *binds = work;
    return 1;
}
