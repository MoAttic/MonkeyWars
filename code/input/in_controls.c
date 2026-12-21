/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "in_controls_json.h"
#include "core/n64c_ranges.h"

#include <pthread.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *key;
    size_t offset;
    bool flag;
    int min;
    int max;
    int initial;
    int scale;
} Item;

#define ITEM_(type, member, key, flag, min, max, initial) {key, offsetof(type, member), flag, min, max, initial, 0}
#define ITEM(...) ITEM_(__VA_ARGS__) /* a range name below stands for its two limits: it expands before ITEM_ counts */
#define ITEM_SCALED_(type, member, key, flag, min, max, initial, scale)                                               \
    {key, offsetof(type, member), flag, min, max, initial, scale}
#define ITEM_SCALED(...) ITEM_SCALED_(__VA_ARGS__)
/* The one table of limits for each group: the store checks itself by it, the settings file and the menu rows read it
 * (N64cControls_Range). The numbers are the named ranges of n64c_ranges.h. */
#define SENS N64C_RANGE_SENSITIVITY_MIN, N64C_RANGE_SENSITIVITY_MAX
#define MOUSE_SENS N64C_RANGE_MOUSE_SENSITIVITY_MIN, N64C_RANGE_MOUSE_SENSITIVITY_MAX
#define RATIO N64C_RANGE_RATIO_MIN, N64C_RANGE_RATIO_MAX
#define SWITCH 0, N64C_RANGE_SWITCH_MAX
#define PERCENT 0, N64C_RANGE_PERCENT_MAX
#define DEAD_ZONE 0, N64C_RANGE_DEAD_ZONE_MAX
static const Item mouse_items[] = {
    ITEM_SCALED(N64cMouseSettings, sensitivity, "sensitivity", false, MOUSE_SENS, N64C_MOUSE_SENSITIVITY_DEFAULT,
                N64C_RANGE_MOUSE_SENSITIVITY_SCALE),
    ITEM(N64cMouseSettings, vertical_ratio, "vertical_ratio", false, RATIO, 100),
    ITEM(N64cMouseSettings, invert_y, "invert_y", true, SWITCH, 0),
    ITEM(N64cMouseSettings, raw_input, "raw_input", true, SWITCH, 1),
    ITEM(N64cMouseSettings, acceleration, "acceleration", true, SWITCH, 0),
    ITEM(N64cMouseSettings, accel_strength, "accel_strength", false, PERCENT, 30),
    ITEM(N64cMouseSettings, smoothing, "smoothing", false, PERCENT, 0),
};
static const Item keyboard_items[] = {
    ITEM(NativeKeyboardSettings, walk_mode, "walk_mode", false, SWITCH, 0),
    ITEM(NativeKeyboardSettings, walk_speed, "walk_speed", false, N64C_RANGE_WALK_SPEED_MIN, N64C_RANGE_WALK_SPEED_MAX, 50),
    ITEM(NativeKeyboardSettings, wheel_key, "wheel_key", false, 0, N64C_WHEEL_KEY_MAX, 0),
    ITEM(NativeKeyboardSettings, wheel_pick, "wheel_pick", false, SWITCH, 0),
    ITEM(NativeKeyboardSettings, wheel_cursor_speed, "wheel_cursor_speed", false, SENS, 8),
    ITEM(NativeKeyboardSettings, wheel_select, "wheel_select", false, SWITCH, 0),
    ITEM(NativeKeyboardSettings, number_keys, "number_keys", true, SWITCH, 1),
};
static const Item gamepad_items[] = {
    ITEM(N64cGamepadSettings, look_sensitivity, "look_sensitivity", false, SENS, 16),
    ITEM(N64cGamepadSettings, look_vertical_ratio, "look_vertical_ratio", false, RATIO, 100),
    ITEM(N64cGamepadSettings, invert_y, "invert_y", true, SWITCH, 0),
    ITEM(N64cGamepadSettings, look_invert_x, "look_invert_x", true, SWITCH, 0),
    ITEM(N64cGamepadSettings, look_curve, "look_curve", false, 0, N64C_LOOK_CURVE_MAX, 0),
    ITEM(N64cGamepadSettings, move_dead_zone, "move_dead_zone", false, DEAD_ZONE, 24),
    ITEM(N64cGamepadSettings, move_sensitivity, "move_sensitivity", false, SENS, 16),
    ITEM(N64cGamepadSettings, move_invert_x, "move_invert_x", true, SWITCH, 0),
    ITEM(N64cGamepadSettings, move_invert_y, "move_invert_y", true, SWITCH, 0),
    ITEM(N64cGamepadSettings, look_dead_zone, "look_dead_zone", false, DEAD_ZONE, 24),
    ITEM(N64cGamepadSettings, outer_dead_zone, "outer_dead_zone", false, 0, N64C_RANGE_OUTER_DEAD_ZONE_MAX, 0),
    ITEM(N64cGamepadSettings, dead_zone_shape, "dead_zone_shape", false, SWITCH, 0),
    ITEM(N64cGamepadSettings, trigger_threshold, "trigger_threshold", false, N64C_RANGE_TRIGGER_MIN, N64C_RANGE_TRIGGER_MAX, 50),
    ITEM(N64cGamepadSettings, stick_layout, "stick_layout", false, SWITCH, 0),
    ITEM(N64cGamepadSettings, vibration, "vibration", true, SWITCH, 1),
    ITEM(N64cGamepadSettings, vibration_strength, "vibration_strength", false, PERCENT, 100),
};
#undef ITEM
#undef ITEM_SCALED
#undef SENS
#undef MOUSE_SENS
#undef RATIO
#undef SWITCH
#undef PERCENT
#undef DEAD_ZONE
#define COUNT(items) (sizeof(items) / sizeof *(items))

static int *At(void *group, const Item *item) { return (int *)((char *)group + item->offset); }

static int Get(const void *group, const Item *item) { return *(const int *)((const char *)group + item->offset); }

static void Fill(void *group, const Item *items, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        *At(group, &items[i]) = items[i].initial;
}

static void Say(char *why, size_t capacity, const char *format, ...)
{
    if (!why || !capacity)
        return;
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(why, capacity, format, arguments);
    va_end(arguments);
}

static bool Fail(char *why, size_t capacity, const char *message)
{
    Say(why, capacity, "%s", message);
    return false;
}

static bool CheckGroup(const void *group, const Item *items, size_t count, const char *path, char *why,
                       size_t capacity)
{
    for (size_t i = 0; i < count; ++i) {
        const int value = Get(group, &items[i]);
        if (value < items[i].min || value > items[i].max) {
            Say(why, capacity, "%s.%s is %d, allowed %d to %d", path, items[i].key, value, items[i].min, items[i].max);
            return false;
        }
    }
    return true;
}

static size_t Length(const char *text, size_t maximum)
{
    const char *end = memchr(text, '\0', maximum);
    return end ? (size_t)(end - text) : maximum;
}

static bool BindText(const char *text)
{
    const size_t length = Length(text, N64C_CTL_BIND_MAX);
    if (length >= N64C_CTL_BIND_MAX)
        return false;
    for (size_t i = 0; i < length; ++i) {
        const char c = text[i];
        if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '_'))
            return false;
    }
    return true;
}

static bool PadId(const char *id)
{
    const size_t length = Length(id, N64C_CTL_ID_MAX);
    if (length < 5 || length >= N64C_CTL_ID_MAX || strncmp(id, "pad:", 4))
        return false;
    for (size_t i = 4; i < length; ++i)
        if (id[i] < 0x21 || id[i] > 0x7e)
            return false;
    return true;
}

static bool PlayerValue(int player) { return player >= N64C_CTL_UNSET && player <= 4; }

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static N64cControlSettings live;
static bool live_ready; /* live holds the factory values until the first Replace */

static void Ready(void)
{
    if (!live_ready) {
        N64cControls_Defaults(&live);
        live_ready = true;
    }
}

/* ---- settings.json: any bad value refuses the file ---- */
static bool ReadInt(const Com_Json *value, const Item *item, int *out)
{
    if (item->flag) {
        if (!Com_JsonIsBool(value))
            return false;
        *out = Com_JsonGetBool(value) ? 1 : 0;
        return true;
    }
    if (item->scale > 1) {
        if (!Com_JsonIsNumber(value))
            return false;
        const double number = Com_JsonGetNumber(value);
        const double low = (double)item->min / (double)item->scale - 1.0;
        const double high = (double)item->max / (double)item->scale + 1.0;
        if (!(number >= low && number <= high))
            return false;
        const double scaled = number * (double)item->scale;
        const long long rounded = (long long)(scaled + (scaled >= 0.0 ? 0.5 : -0.5));
        const double diff = scaled - (double)rounded;
        if (diff < -1e-6 || diff > 1e-6 || rounded < item->min || rounded > item->max)
            return false;
        *out = (int)rounded;
        return true;
    }
    if (!Com_JsonIsInteger(value))
        return false;
    const long long number = Com_JsonGetInteger(value);
    if (number < item->min || number > item->max)
        return false;
    *out = (int)number;
    return true;
}

static bool ReadGroup(const Com_Json *object, const Item *items, size_t count, void *group, const char *path,
                      char *why, size_t capacity)
{
    for (size_t i = 0; i < count; ++i) {
        const Com_Json *found = Com_JsonMember(object, items[i].key);
        if (!found)
            continue;
        if (!ReadInt(found, &items[i], At(group, &items[i]))) {
            Say(why, capacity, "%s.%s is not an allowed %s", path, items[i].key,
                items[i].flag ? "true or false" : "number");
            return false;
        }
    }
    return true;
}

static bool ReadText(const Com_Json *value, char out[N64C_CTL_BIND_MAX], const char *path, char *why,
                     size_t capacity)
{
    size_t length;
    const char *text = Com_JsonGetString(value, &length);
    if (!text || !BindText(text) || length >= N64C_CTL_BIND_MAX) {
        Say(why, capacity, "%s is not a binding text", path);
        return false;
    }
    snprintf(out, N64C_CTL_BIND_MAX, "%s", text);
    return true;
}

static bool ReadPlayer(const Com_Json *value, int *out, const char *path, char *why, size_t capacity)
{
    if (!Com_JsonIsInteger(value) || Com_JsonGetInteger(value) < 0 || Com_JsonGetInteger(value) > 4) {
        Say(why, capacity, "%s is not a player 0 to 4", path);
        return false;
    }
    *out = (int)Com_JsonGetInteger(value);
    return true;
}

/* Find or add the entry for an id in a file being read. NULL when the ids exceed the limit. */
static N64cStoredPad *Entry(N64cControlSettings *out, const char *id)
{
    N64cStoredPad *pad = N64cControls_FindPad(out, id);
    if (pad)
        return pad;
    if (out->pad_count >= N64C_CTL_PADS_MAX)
        return NULL;
    pad = &out->pads[out->pad_count++];
    memset(pad, 0, sizeof *pad);
    snprintf(pad->id, sizeof pad->id, "%s", id);
    pad->player = N64C_CTL_UNSET;
    pad->settings = out->gamepad_default;
    return pad;
}

/* A member key that starts with "pad:". */
static bool PadKey(const char *key, size_t length) { return length >= 4 && !memcmp(key, "pad:", 4); }

static bool CheckPadKey(const char *key, const char *where, char *why, size_t capacity)
{
    if (!PadId(key)) {
        Say(why, capacity, "%s names a bad pad id", where);
        return false;
    }
    return true;
}

static N64cStoredPad *KeyEntry(N64cControlSettings *out, const char *key, char *why, size_t capacity)
{
    N64cStoredPad *pad = Entry(out, key);
    if (!pad)
        Say(why, capacity, "more than 16 pads are stored");
    return pad;
}

static bool ReadControls(const Com_Json *controls, N64cControlSettings *out, char *why, size_t capacity)
{
    char path[N64C_CTL_ID_MAX + 64];
    const Com_Json *automatic = Com_JsonMember(controls, "auto_assign");
    if (!Com_JsonIsNull(automatic)) {
        if (!Com_JsonIsBool(automatic))
            return Fail(why, capacity, "controls.auto_assign is not true or false");
        out->auto_assign = Com_JsonGetBool(automatic) ? 1 : 0;
    }
    const struct {
        const char *key;
        void *group;
        const Item *items;
        size_t count;
    } groups[] = {{"mouse", &out->mouse, mouse_items, COUNT(mouse_items)},
                  {"keyboard", &out->keyboard, keyboard_items, COUNT(keyboard_items)},
                  {"gamepad_default", &out->gamepad_default, gamepad_items, COUNT(gamepad_items)}};
    for (size_t i = 0; i < COUNT(groups); ++i) {
        const Com_Json *object = Com_JsonMember(controls, groups[i].key);
        if (Com_JsonIsNull(object))
            continue;
        snprintf(path, sizeof path, "controls.%s", groups[i].key);
        if (!Com_JsonIsObject(object)) {
            Say(why, capacity, "%s is not an object", path);
            return false;
        }
        if (!ReadGroup(object, groups[i].items, groups[i].count, groups[i].group, path, why, capacity))
            return false;
    }
    const Com_Json *assign = Com_JsonMember(controls, "assign");
    if (!Com_JsonIsNull(assign) && !Com_JsonIsObject(assign))
        return Fail(why, capacity, "controls.assign is not an object");
    for (size_t i = 0; i < Com_JsonSize(assign); ++i) {
        size_t length;
        const char *key = Com_JsonKeyAt(assign, i, &length);
        const Com_Json *entry = Com_JsonAt(assign, i);
        if (length == 3 && !memcmp(key, "kbm", 3)) {
            if (!ReadPlayer(entry, &out->kbm_player, "controls.assign.kbm", why, capacity))
                return false;
        } else if (PadKey(key, length)) {
            if (!CheckPadKey(key, "controls.assign", why, capacity))
                return false;
            N64cStoredPad *pad = KeyEntry(out, key, why, capacity);
            if (!pad)
                return false;
            snprintf(path, sizeof path, "controls.assign.%s", key);
            if (!ReadPlayer(entry, &pad->player, path, why, capacity))
                return false;
        }
    }
    const Com_Json *gamepads = Com_JsonMember(controls, "gamepads");
    if (!Com_JsonIsNull(gamepads) && !Com_JsonIsObject(gamepads))
        return Fail(why, capacity, "controls.gamepads is not an object");
    for (size_t i = 0; i < Com_JsonSize(gamepads); ++i) {
        size_t length;
        const char *key = Com_JsonKeyAt(gamepads, i, &length);
        const Com_Json *entry = Com_JsonAt(gamepads, i);
        if (!PadKey(key, length))
            continue;
        if (!CheckPadKey(key, "controls.gamepads", why, capacity))
            return false;
        snprintf(path, sizeof path, "controls.gamepads.%s", key);
        if (!Com_JsonIsObject(entry)) {
            Say(why, capacity, "%s is not an object", path);
            return false;
        }
        N64cStoredPad *pad = KeyEntry(out, key, why, capacity);
        if (!pad || !ReadGroup(entry, gamepad_items, COUNT(gamepad_items), &pad->settings, path, why, capacity))
            return false;
        const Com_Json *seen = Com_JsonMember(entry, "seen");
        if (!Com_JsonIsNull(seen)) {
            if (!Com_JsonIsInteger(seen) || Com_JsonGetInteger(seen) < 0 ||
                Com_JsonGetInteger(seen) > 1000000000) {
                Say(why, capacity, "%s.seen is not a count", path);
                return false;
            }
            pad->seen = (int)Com_JsonGetInteger(seen);
        }
    }
    return true;
}

static bool ReadBindings(const Com_Json *bindings, N64cControlSettings *out, char *why, size_t capacity)
{
    const Com_Json *kbm = Com_JsonMember(bindings, "kbm");
    if (!Com_JsonIsNull(kbm) && !Com_JsonIsObject(kbm))
        return Fail(why, capacity, "bindings.kbm is not an object");
    if (Com_JsonIsObject(kbm)) {
        const Com_Json *keyboard = Com_JsonMember(kbm, "keyboard");
        if (!Com_JsonIsNull(keyboard) && !ReadText(keyboard, out->kbm_keyboard, "bindings.kbm.keyboard", why, capacity))
            return false;
        const Com_Json *mouse = Com_JsonMember(kbm, "mouse");
        if (!Com_JsonIsNull(mouse) && !ReadText(mouse, out->kbm_mouse, "bindings.kbm.mouse", why, capacity))
            return false;
    }
    const Com_Json *templated = Com_JsonMember(bindings, "pad_template");
    if (!Com_JsonIsNull(templated) && !ReadText(templated, out->pad_template, "bindings.pad_template", why, capacity))
        return false;
    const Com_Json *pads = Com_JsonMember(bindings, "pads");
    if (!Com_JsonIsNull(pads) && !Com_JsonIsObject(pads))
        return Fail(why, capacity, "bindings.pads is not an object");
    for (size_t i = 0; i < Com_JsonSize(pads); ++i) {
        size_t length;
        const char *key = Com_JsonKeyAt(pads, i, &length);
        if (!PadKey(key, length))
            continue;
        if (!CheckPadKey(key, "bindings.pads", why, capacity))
            return false;
        N64cStoredPad *pad = KeyEntry(out, key, why, capacity);
        if (!pad)
            return false;
        char path[N64C_CTL_ID_MAX + 64];
        snprintf(path, sizeof path, "bindings.pads.%s", key);
        if (!ReadText(Com_JsonAt(pads, i), pad->bindings, path, why, capacity))
            return false;
    }
    return true;
}

static bool ReadStore(const Com_Json *document, N64cControlSettings *out, char *why, size_t capacity)
{
    const Com_Json *controls = Com_JsonMember(document, "controls");
    if (!Com_JsonIsObject(controls) && !Com_JsonIsNull(controls))
        return Fail(why, capacity, "controls is not an object");
    if (Com_JsonIsObject(controls) && !ReadControls(controls, out, why, capacity))
        return false;
    const Com_Json *bindings = Com_JsonMember(document, "bindings");
    if (Com_JsonIsObject(bindings)) {
        if (!ReadBindings(bindings, out, why, capacity))
            return false;
    } else if (!Com_JsonIsNull(bindings)) {
        return Fail(why, capacity, "bindings is not an object");
    }
    for (int i = 0; i < out->pad_count; ++i)
        if (out->pads[i].seen + 1 > out->seen_next)
            out->seen_next = out->pads[i].seen + 1;
    return true;
}

/* ---- writing ---- */
static bool WriteGroup(Com_Json *object, const void *group, const Item *items, size_t count, const void *base)
{
    bool ok = object != NULL;
    for (size_t i = 0; ok && i < count; ++i) {
        const int value = Get(group, &items[i]);
        if (base && value == Get(base, &items[i])) {
            Com_JsonErase(object, items[i].key);
            continue;
        }
        Com_Json *encoded = NULL;
        if (items[i].flag)
            encoded = Com_JsonBool(value != 0);
        else if (items[i].scale > 1)
            encoded = (value % items[i].scale == 0) ? Com_JsonInteger(value / items[i].scale)
                                                    : Com_JsonFloat((double)value / (double)items[i].scale);
        else
            encoded = Com_JsonInteger(value);
        ok = Com_JsonSet(object, items[i].key, encoded);
    }
    return ok;
}

static bool WriteText(Com_Json *object, const char *key, const char *text)
{
    if (!*text) {
        Com_JsonErase(object, key);
        return true;
    }
    return Com_JsonSet(object, key, Com_JsonString(text));
}

static const N64cStoredPad *FindStored(const N64cControlSettings *settings, const char *id)
{
    for (int i = 0; i < settings->pad_count && i < N64C_CTL_PADS_MAX; ++i)
        if (!strncmp(settings->pads[i].id, id, N64C_CTL_ID_MAX))
            return &settings->pads[i];
    return NULL;
}

/* Drops the pad members of pads the store no longer holds. */
static void Prune(Com_Json *object, const N64cControlSettings *settings)
{
    for (size_t i = 0; i < Com_JsonSize(object);) {
        size_t length;
        const char *key = Com_JsonKeyAt(object, i, &length);
        if (PadKey(key, length) && !FindStored(settings, key))
            Com_JsonEraseAt(object, i);
        else
            ++i;
    }
}

static bool RangeIn(const Item *items, size_t count, size_t offset, int *minimum, int *maximum)
{
    for (size_t i = 0; i < count; ++i)
        if (items[i].offset == offset) {
            *minimum = items[i].min;
            *maximum = items[i].max;
            return true;
        }
    return false;
}

void N64cControls_Defaults(N64cControlSettings *settings)
{
    memset(settings, 0, sizeof *settings);
    settings->auto_assign = 1;
    settings->kbm_player = N64C_CTL_UNSET;
    Fill(&settings->mouse, mouse_items, COUNT(mouse_items));
    Fill(&settings->keyboard, keyboard_items, COUNT(keyboard_items));
    Fill(&settings->gamepad_default, gamepad_items, COUNT(gamepad_items));
}

bool N64cControls_Range(N64cControlGroup group, size_t offset, int *minimum, int *maximum)
{
    switch (group) {
    case N64C_CONTROL_MOUSE: return RangeIn(mouse_items, COUNT(mouse_items), offset, minimum, maximum);
    case N64C_CONTROL_KEYBOARD: return RangeIn(keyboard_items, COUNT(keyboard_items), offset, minimum, maximum);
    case N64C_CONTROL_GAMEPAD: return RangeIn(gamepad_items, COUNT(gamepad_items), offset, minimum, maximum);
    }
    return false;
}

bool N64cControls_Check(const N64cControlSettings *settings, char *why, size_t capacity)
{
    if (settings->auto_assign < 0 || settings->auto_assign > 1)
        return Fail(why, capacity, "auto_assign is not 0 or 1");
    if (!PlayerValue(settings->kbm_player))
        return Fail(why, capacity, "kbm_player is not a player");
    if (!CheckGroup(&settings->mouse, mouse_items, COUNT(mouse_items), "mouse", why, capacity) ||
        !CheckGroup(&settings->keyboard, keyboard_items, COUNT(keyboard_items), "keyboard", why, capacity) ||
        !CheckGroup(&settings->gamepad_default, gamepad_items, COUNT(gamepad_items), "gamepad_default", why, capacity))
        return false;
    const char *const texts[] = {settings->kbm_keyboard, settings->kbm_mouse, settings->pad_template};
    for (size_t i = 0; i < COUNT(texts); ++i)
        if (!BindText(texts[i]))
            return Fail(why, capacity, "a kbm or template binding is not a binding text");
    if (settings->pad_count < 0 || settings->pad_count > N64C_CTL_PADS_MAX || settings->seen_next < 0)
        return Fail(why, capacity, "pad_count or seen_next is out of range");
    for (int i = 0; i < settings->pad_count; ++i) {
        const N64cStoredPad *pad = &settings->pads[i];
        if (!PadId(pad->id))
            return Fail(why, capacity, "a stored pad has a bad id");
        char path[N64C_CTL_ID_MAX + 16];
        snprintf(path, sizeof path, "pad %s", pad->id);
        for (int j = 0; j < i; ++j)
            if (!strcmp(settings->pads[j].id, pad->id))
                return Fail(why, capacity, "a pad is stored twice");
        if (!PlayerValue(pad->player) || pad->seen < 0 || pad->seen >= settings->seen_next)
            return Fail(why, capacity, "a stored pad has a player or seen value out of range");
        if (!BindText(pad->bindings))
            return Fail(why, capacity, "a stored pad binding is not a binding text");
        if (!CheckGroup(&pad->settings, gamepad_items, COUNT(gamepad_items), path, why, capacity))
            return false;
    }
    return true;
}

N64cStoredPad *N64cControls_FindPad(N64cControlSettings *settings, const char *id)
{
    for (int i = 0; i < settings->pad_count && i < N64C_CTL_PADS_MAX; ++i)
        if (!strncmp(settings->pads[i].id, id, N64C_CTL_ID_MAX))
            return &settings->pads[i];
    return NULL;
}

N64cStoredPad *N64cControls_TouchPad(N64cControlSettings *settings, const char *id)
{
    if (!PadId(id))
        return NULL;
    N64cStoredPad *pad = N64cControls_FindPad(settings, id);
    if (!pad) {
        if (settings->pad_count >= N64C_CTL_PADS_MAX) {
            int oldest = 0;
            for (int i = 1; i < settings->pad_count; ++i)
                if (settings->pads[i].seen < settings->pads[oldest].seen)
                    oldest = i;
            settings->pads[oldest] = settings->pads[--settings->pad_count];
        }
        pad = &settings->pads[settings->pad_count++];
        memset(pad, 0, sizeof *pad);
        snprintf(pad->id, sizeof pad->id, "%s", id);
        pad->player = N64C_CTL_UNSET;
        pad->settings = settings->gamepad_default;
    } else {
        /* Already the newest: the order of use stays the same, so the store keeps its values. */
        bool newest = true;
        for (int i = 0; i < settings->pad_count; ++i)
            if (&settings->pads[i] != pad && settings->pads[i].seen >= pad->seen)
                newest = false;
        if (newest)
            return pad;
    }
    pad->seen = settings->seen_next++;
    return pad;
}

void IN_ControlsGet(N64cControlSettings *out)
{
    pthread_mutex_lock(&lock);
    Ready();
    *out = live;
    pthread_mutex_unlock(&lock);
}

bool IN_ControlsSet(const N64cControlSettings *settings, char *why, size_t capacity)
{
    if (why && capacity)
        why[0] = '\0';
    if (!N64cControls_Check(settings, why, capacity))
        return false;
    IN_ControlsReplace(settings);
    return true;
}

bool IN_ControlsRead(const Com_Json *document, N64cControlSettings *out, char *why, size_t capacity)
{
    N64cControls_Defaults(out);
    return ReadStore(document, out, why, capacity);
}

bool IN_ControlsWrite(Com_Json *document, const N64cControlSettings *settings)
{
    Com_Json *controls = Com_JsonSection(document, "controls");
    if (!controls || !Com_JsonSet(controls, "auto_assign", Com_JsonBool(settings->auto_assign != 0)) ||
        !WriteGroup(Com_JsonSection(controls, "mouse"), &settings->mouse, mouse_items, COUNT(mouse_items), NULL) ||
        !WriteGroup(Com_JsonSection(controls, "keyboard"), &settings->keyboard, keyboard_items,
                    COUNT(keyboard_items), NULL) ||
        !WriteGroup(Com_JsonSection(controls, "gamepad_default"), &settings->gamepad_default, gamepad_items,
                    COUNT(gamepad_items), NULL))
        return false;
    Com_Json *assign = Com_JsonSection(controls, "assign");
    if (!assign)
        return false;
    Prune(assign, settings);
    if (settings->kbm_player == N64C_CTL_UNSET)
        Com_JsonErase(assign, "kbm");
    else if (!Com_JsonSet(assign, "kbm", Com_JsonInteger(settings->kbm_player)))
        return false;
    Com_Json *gamepads = Com_JsonSection(controls, "gamepads");
    Com_Json *bindings = Com_JsonSection(document, "bindings");
    Com_Json *kbm = Com_JsonSection(bindings, "kbm");
    if (!gamepads || !kbm)
        return false;
    Prune(gamepads, settings);
    if (!WriteText(kbm, "keyboard", settings->kbm_keyboard) || !WriteText(kbm, "mouse", settings->kbm_mouse) ||
        !WriteText(bindings, "pad_template", settings->pad_template))
        return false;
    Com_Json *pads = Com_JsonSection(bindings, "pads");
    if (!pads)
        return false;
    Prune(pads, settings);
    for (int i = 0; i < settings->pad_count; ++i) {
        const N64cStoredPad *pad = &settings->pads[i];
        if (pad->player == N64C_CTL_UNSET)
            Com_JsonErase(assign, pad->id);
        else if (!Com_JsonSet(assign, pad->id, Com_JsonInteger(pad->player)))
            return false;
        Com_Json *entry = Com_JsonSection(gamepads, pad->id);
        if (!WriteGroup(entry, &pad->settings, gamepad_items, COUNT(gamepad_items), &settings->gamepad_default) ||
            !Com_JsonSet(entry, "seen", Com_JsonInteger(pad->seen)) || !WriteText(pads, pad->id, pad->bindings))
            return false;
    }
    return true;
}

void IN_ControlsReplace(const N64cControlSettings *settings)
{
    pthread_mutex_lock(&lock);
    live = *settings;
    live_ready = true;
    pthread_mutex_unlock(&lock);
}

void IN_ControlsReset(void)
{
    N64cControlSettings defaults;
    N64cControls_Defaults(&defaults);
    IN_ControlsReplace(&defaults);
}

/* ---- config.cfg: the store as console command lines ---- */
static const struct {
    const char *name;
    const Item *items;
    size_t count;
    size_t offset;
} command_groups[] = {
    {"mouse", mouse_items, COUNT(mouse_items), offsetof(N64cControlSettings, mouse)},
    {"keyboard", keyboard_items, COUNT(keyboard_items), offsetof(N64cControlSettings, keyboard)},
    {"gamepad", gamepad_items, COUNT(gamepad_items), offsetof(N64cControlSettings, gamepad_default)},
};

typedef struct {
    char *out;
    size_t capacity, length;
    bool full;
} Lines;

static void Append(Lines *lines, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    const int wrote = lines->full ? -1 : vsnprintf(lines->out + lines->length, lines->capacity - lines->length, format, arguments);
    va_end(arguments);
    if (wrote < 0 || (size_t)wrote >= lines->capacity - lines->length)
        lines->full = true;
    else
        lines->length += (size_t)wrote;
}

/* A pad id the command parser reads back whole: no quote, semicolon, backslash or comment mark. */
static bool CommandSafe(const char *text)
{
    return !strpbrk(text, "\";\\") && !strstr(text, "//");
}

size_t IN_ControlsFormatCommands(const N64cControlSettings *settings, char *out, size_t capacity)
{
    Lines lines = {out, capacity, 0, false};
    if (!capacity)
        return 0;
    Append(&lines, "ctl assign auto_assign %d\n", settings->auto_assign);
    if (settings->kbm_player != N64C_CTL_UNSET)
        Append(&lines, "ctl assign kbm %d\n", settings->kbm_player);
    for (size_t g = 0; g < COUNT(command_groups); ++g)
        for (size_t i = 0; i < command_groups[g].count; ++i)
            Append(&lines, "ctl %s %s %d\n", command_groups[g].name, command_groups[g].items[i].key,
                   Get((const char *)settings + command_groups[g].offset, &command_groups[g].items[i]));
    if (settings->kbm_keyboard[0])
        Append(&lines, "ctl bindings keyboard %s\n", settings->kbm_keyboard);
    if (settings->kbm_mouse[0])
        Append(&lines, "ctl bindings mouse %s\n", settings->kbm_mouse);
    if (settings->pad_template[0])
        Append(&lines, "ctl bindings template %s\n", settings->pad_template);
    /* The pads oldest first, so reading them back in order keeps the order of use. */
    bool done[N64C_CTL_PADS_MAX] = {false};
    for (int round = 0; round < settings->pad_count; ++round) {
        int next = -1;
        for (int i = 0; i < settings->pad_count; ++i)
            if (!done[i] && (next < 0 || settings->pads[i].seen < settings->pads[next].seen))
                next = i;
        done[next] = true;
        const N64cStoredPad *pad = &settings->pads[next];
        if (!CommandSafe(pad->id))
            continue;
        Append(&lines, "padcfg \"%s\" %d", pad->id, pad->player);
        for (size_t i = 0; i < COUNT(gamepad_items); ++i)
            Append(&lines, " %d", Get(&pad->settings, &gamepad_items[i]));
        Append(&lines, "\n");
        if (pad->bindings[0])
            Append(&lines, "padbind \"%s\" %s\n", pad->id, pad->bindings);
    }
    return lines.full ? 0 : lines.length;
}

static bool ParseWhole(const char *text, int *out)
{
    char *end = NULL;
    const long value = strtol(text, &end, 10);
    if (end == text || *end || value < -1000000 || value > 1000000)
        return false;
    *out = (int)value;
    return true;
}

static bool CopyBinding(char *to, const char *text, char *why, size_t capacity)
{
    if (!BindText(text) || strlen(text) >= N64C_CTL_BIND_MAX)
        return Fail(why, capacity, "that is not a binding text");
    snprintf(to, N64C_CTL_BIND_MAX, "%s", text);
    return true;
}

bool IN_ControlsApplyCommand(N64cControlSettings *settings, int argc, char *const *argv, char *why, size_t capacity)
{
    int value;
    if (why && capacity)
        why[0] = '\0';
    if (argc < 1)
        return Fail(why, capacity, "no command");
    if (!strcmp(argv[0], "ctl") && argc == 4) {
        if (!strcmp(argv[1], "assign") && ParseWhole(argv[3], &value)) {
            if (!strcmp(argv[2], "auto_assign"))
                settings->auto_assign = value;
            else if (!strcmp(argv[2], "kbm"))
                settings->kbm_player = value;
            else
                return Fail(why, capacity, "ctl assign takes auto_assign or kbm");
            return N64cControls_Check(settings, why, capacity);
        }
        if (!strcmp(argv[1], "bindings")) {
            if (!strcmp(argv[2], "keyboard"))
                return CopyBinding(settings->kbm_keyboard, argv[3], why, capacity);
            if (!strcmp(argv[2], "mouse"))
                return CopyBinding(settings->kbm_mouse, argv[3], why, capacity);
            if (!strcmp(argv[2], "template"))
                return CopyBinding(settings->pad_template, argv[3], why, capacity);
            return Fail(why, capacity, "ctl bindings takes keyboard, mouse or template");
        }
        for (size_t g = 0; g < COUNT(command_groups); ++g) {
            if (strcmp(argv[1], command_groups[g].name))
                continue;
            for (size_t i = 0; i < command_groups[g].count; ++i)
                if (!strcmp(argv[2], command_groups[g].items[i].key)) {
                    if (!ParseWhole(argv[3], &value))
                        return Fail(why, capacity, "the value is not a whole number");
                    *At((char *)settings + command_groups[g].offset, &command_groups[g].items[i]) = value;
                    return N64cControls_Check(settings, why, capacity);
                }
            return Fail(why, capacity, "no such control setting");
        }
        return Fail(why, capacity, "no such control group");
    }
    if (!strcmp(argv[0], "padcfg") && argc == 3 + (int)COUNT(gamepad_items)) {
        N64cStoredPad *pad = N64cControls_TouchPad(settings, argv[1]);
        if (!pad || !ParseWhole(argv[2], &pad->player))
            return Fail(why, capacity, "padcfg needs a pad id and a player");
        for (size_t i = 0; i < COUNT(gamepad_items); ++i)
            if (!ParseWhole(argv[3 + i], At(&pad->settings, &gamepad_items[i])))
                return Fail(why, capacity, "a pad setting is not a whole number");
        return N64cControls_Check(settings, why, capacity);
    }
    if (!strcmp(argv[0], "padbind") && argc == 3) {
        N64cStoredPad *pad = N64cControls_FindPad(settings, argv[1]);
        if (!pad)
            return Fail(why, capacity, "padbind names a pad that padcfg has not set");
        return CopyBinding(pad->bindings, argv[2], why, capacity);
    }
    return Fail(why, capacity, "usage: ctl <group> <name> <value>, padcfg <id> <player> <settings>, padbind <id> <text>");
}
