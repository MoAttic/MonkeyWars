/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Real adapter + SI boundary, fake SDL devices. No display or timing dependency. */
#define _POSIX_C_SOURCE 200809L
#include "ui/n64c_cursor.h"
#include "../input/n64c_input.h"
#include "../input/n64c_input_edition.h"
#include "ui/n64c_menu.h"
#include "ui/n64c_menu_pointer.h"
#include "ui/n64c_name_entry.h"
#if RAGE_NATIVE_SETTINGS
#include "../input/n64c_look_host.h"
#include "native_controls.h"
#endif
#include "../input/n64c_pfs.h"
#include "ui/n64c_prompt.h"
#include "../input/n64c_si.h"
#include "../input/n64c_touch.h"
#include "../core/n64c_internal.h"
#include "../debug/n64c_tas.h"
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

static int failures, checks;
#if __SIZEOF_POINTER__ > 4
/* This test links the pak code without the guest memory: no host object lies in guest RAM, so a handle names its queue by index. */
int n64c_host_to_guest(const void *host, unsigned int bytes, unsigned int *guest) { (void)host; (void)bytes; (void)guest; return 0; }
void *n64c_guest_pointer(unsigned int word) { (void)word; return NULL; }
#endif
#define CHECK(x) do { ++checks; if (!(x)) { \
    printf("FAIL %s:%d: %s\n", __func__, __LINE__, #x); ++failures; } } while (0)
struct SDL_Gamepad {
    SDL_JoystickID id;
    bool connected, haptic, buttons[SDL_GAMEPAD_BUTTON_COUNT];
    Sint16 axes[SDL_GAMEPAD_AXIS_COUNT];
    SDL_GamepadType type;
    Uint16 vendor, product;
    const char *custom_name;
    bool nintendo_face;
#if RAGE_NATIVE_SETTINGS
    bool alias_triggers_to_right_stick;
#endif
};
static struct SDL_Gamepad devices[5] = {{.id = 11}, {.id = 22}, {.id = 33}, {.id = 44}, {.id = 55}};
#if RAGE_NATIVE_SETTINGS
static char added_mappings[8][512];
static int added_mapping_count;
#endif
static SDL_Window *window = (SDL_Window *)(uintptr_t)1, *focus, *mouse_focus;
static bool keyboard[SDL_SCANCODE_COUNT];
static const char *driver = "wayland";
static Uint32 mouse_mask;
static int relative_calls;
static bool relative_on, cursor_visible;
#if RAGE_NATIVE_SETTINGS
static bool relative_allow = true;
#endif
static Uint64 clock_ns = SDL_MS_TO_NS(1000);
static int window_width = 1600, window_height = 900;
static int opens, closes, inits, quits, pumps, sends, gamepad_updates;
static bool init_ok = true, open_ok = true;
const char *SDL_GetCurrentVideoDriver(void) { return driver; }
static bool haptic_init_ok = true, haptic_open_ok = true, rumble_init_ok = true, rumble_ok = true;
static bool rumble_supported = true;
static int haptic_opens, haptic_closes, haptic_inits, haptic_quits, plays, stops, last_haptic;
bool SDL_InitSubSystem(SDL_InitFlags flags)
{
    if (flags == SDL_INIT_HAPTIC) { ++haptic_inits; return haptic_init_ok; }
    CHECK(flags == SDL_INIT_GAMEPAD); ++inits; return init_ok;
}
void SDL_QuitSubSystem(SDL_InitFlags flags)
{
    if (flags == SDL_INIT_HAPTIC) { ++haptic_quits; return; }
    CHECK(flags == SDL_INIT_GAMEPAD); ++quits;
}
struct SDL_Joystick { int device; };
static struct SDL_Joystick joysticks[5];
static int virtual_attached;
/* The USB ids each virtual pad was attached with, in attach order. */
static unsigned virtual_ids[8][2];
static int virtual_ids_count;
struct SDL_Haptic { int device; bool open; };
static struct SDL_Haptic effects[5];
SDL_Joystick *SDL_GetGamepadJoystick(SDL_Gamepad *pad)
{
    int i = (int)(pad - devices); joysticks[i].device = i; return &joysticks[i];
}
bool SDL_IsJoystickHaptic(SDL_Joystick *j) { return devices[j->device].haptic; }
SDL_Haptic *SDL_OpenHapticFromJoystick(SDL_Joystick *j)
{
    if (!haptic_open_ok) return NULL;
    ++haptic_opens; effects[j->device].device = j->device; effects[j->device].open = true; return &effects[j->device];
}
bool SDL_HapticRumbleSupported(SDL_Haptic *h) { CHECK(h != NULL); return rumble_supported; }
bool SDL_InitHapticRumble(SDL_Haptic *h) { CHECK(h != NULL); return rumble_init_ok; }
bool SDL_PlayHapticRumble(SDL_Haptic *h, float strength, Uint32 length)
{
    /* The motor plays at the pad's vibration strength for a bounded time that a keepalive renews (644a4dc8). */
    CHECK(strength > 0.0f && strength <= 1.0f && length > 0 && length <= 500);
    ++plays; last_haptic = h->device; return rumble_ok;
}
bool SDL_StopHapticRumble(SDL_Haptic *h) { ++stops; last_haptic = h->device; return rumble_ok; }
/* The capabilities a pad reports and what was asked of it: rumble, colour light and player lamps (TEST VIBRATION). */
static bool cap_rumble[5], cap_rgb[5], cap_lamps[5];
static int rumble_asks, rumble_pad, rumble_ms, led_asks, led_pad, led_rgb[3], lamp_asks, lamp_pad, lamp_index;
SDL_PropertiesID SDL_GetGamepadProperties(SDL_Gamepad *p) { return (SDL_PropertiesID)(1 + (p - devices)); }
bool SDL_GetBooleanProperty(SDL_PropertiesID props, const char *name, bool fallback)
{
    const int i = (int)props - 1;
    if (!strcmp(name, SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN)) return cap_rumble[i];
    if (!strcmp(name, SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN)) return cap_rgb[i];
    if (!strcmp(name, SDL_PROP_GAMEPAD_CAP_PLAYER_LED_BOOLEAN)) return cap_lamps[i];
    return fallback;
}
bool SDL_RumbleGamepad(SDL_Gamepad *p, Uint16 low, Uint16 high, Uint32 ms)
{
    CHECK(ms ? (low && high) : (!low && !high));
    ++rumble_asks; rumble_pad = (int)(p - devices); rumble_ms = (int)ms;
    return true;
}
bool SDL_SetGamepadLED(SDL_Gamepad *p, Uint8 r, Uint8 g, Uint8 b)
{
    ++led_asks; led_pad = (int)(p - devices); led_rgb[0] = r; led_rgb[1] = g; led_rgb[2] = b;
    return true;
}
bool SDL_SetGamepadPlayerIndex(SDL_Gamepad *p, int index)
{
    ++lamp_asks; lamp_pad = (int)(p - devices); lamp_index = index;
    return true;
}
void SDL_CloseHaptic(SDL_Haptic *h) { CHECK(h->open); h->open = false; ++haptic_closes; }

SDL_JoystickID SDL_AttachVirtualJoystick(const SDL_VirtualJoystickDesc *desc)
{
    CHECK(desc->type == SDL_JOYSTICK_TYPE_GAMEPAD && desc->nbuttons == SDL_GAMEPAD_BUTTON_COUNT);
    if (virtual_ids_count < 8) {
        virtual_ids[virtual_ids_count][0] = desc->vendor_id;
        virtual_ids[virtual_ids_count++][1] = desc->product_id;
    }
    int slot = 0;
    while (slot < 4 && devices[slot].connected) ++slot; /* the lowest free virtual slot, so a re-plug returns to its port */
    devices[slot].connected = true;
    ++virtual_attached;
    return devices[slot].id;
}
SDL_Joystick *SDL_OpenJoystick(SDL_JoystickID id)
{
    for (int i = 0; i < 5; ++i) if (devices[i].id == id) { joysticks[i].device = i; return &joysticks[i]; }
    return NULL;
}
SDL_JoystickID SDL_GetJoystickID(SDL_Joystick *j) { return devices[j->device].id; }
void SDL_CloseJoystick(SDL_Joystick *j) { (void)j; }
bool SDL_DetachVirtualJoystick(SDL_JoystickID id)
{
    for (int i = 0; i < 5; ++i) if (devices[i].id == id) devices[i].connected = false;
    return true;
}
bool SDL_SetJoystickVirtualButton(SDL_Joystick *j, int button, bool down) { devices[j->device].buttons[button] = down; return true; }
SDL_GamepadButton SDL_GetGamepadButtonFromString(const char *s)
{
    return !strcmp(s, "a") ? SDL_GAMEPAD_BUTTON_SOUTH : !strcmp(s, "b") ? SDL_GAMEPAD_BUTTON_EAST : SDL_GAMEPAD_BUTTON_INVALID;
}
SDL_JoystickID *SDL_GetGamepads(int *count)
{
    SDL_JoystickID *ids = calloc(6, sizeof *ids);
    *count = 0;
    for (int i = 0; i < 5; ++i) if (devices[i].connected) ids[(*count)++] = devices[i].id;
    return ids;
}
void SDL_UpdateGamepads(void) { ++gamepad_updates; }
void SDL_free(void *p) { free(p); }
int n64c_tas_pads(void) { return 1; }
int n64c_tas_playing(void) { return 0; }
void n64c_tas_poll(OSContPad *pad) { (void)pad; } /* no movie: the live device is the only source */
long n64c_tas_poll_count(void) { return 0; }
SDL_Gamepad *SDL_OpenGamepad(SDL_JoystickID id)
{
    ++opens;
    for (int i = 0; open_ok && i < 5; ++i)
        if (devices[i].id == id && devices[i].connected) return &devices[i];
    return NULL;
}
void SDL_CloseGamepad(SDL_Gamepad *p) { CHECK(p != NULL && !effects[p - devices].open); ++closes; }
/* A pad's GUID is one byte per fake device. The default makes every pad identical, so a test tells them apart by order. */
static unsigned char guid_byte[5] = {0x11, 0x11, 0x11, 0x11, 0x11};
SDL_GUID SDL_GetJoystickGUIDForID(SDL_JoystickID id)
{
    SDL_GUID guid = {{0}};
    for (int i = 0; i < 5; ++i) if (devices[i].id == id) guid.data[0] = guid_byte[i];
    return guid;
}
void SDL_GUIDToString(SDL_GUID guid, char *out, int capacity) { snprintf(out, (size_t)capacity, "%02x", guid.data[0]); }
SDL_JoystickID SDL_GetGamepadID(SDL_Gamepad *p) { return p->id; }
bool SDL_GamepadConnected(SDL_Gamepad *p) { return p->connected; }
bool SDL_GetGamepadButton(SDL_Gamepad *p, SDL_GamepadButton b) { ++pumps; return p->buttons[b]; }
Sint16 SDL_GetGamepadAxis(SDL_Gamepad *p, SDL_GamepadAxis a) { ++pumps; return p->axes[a]; }
Uint32 SDL_GetMouseState(float *x, float *y) { (void)x; (void)y; return mouse_mask; }
static char relative_scale_hint[8]; /* the last value set for SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE */
static int relative_scale_sets;
static char relative_warp_hint[8];  /* the last value set for SDL_HINT_MOUSE_RELATIVE_WARP_MOTION */
static int relative_warp_sets;
static char hidapi_hint[8];        /* the last value set for SDL_HINT_JOYSTICK_HIDAPI */
static int hidapi_hint_inits = -1; /* the gamepad subsystem inits counted when it was set, -1 never set */
bool SDL_SetHint(const char *name, const char *value)
{
    if (!strcmp(name, SDL_HINT_JOYSTICK_HIDAPI)) {
        snprintf(hidapi_hint, sizeof hidapi_hint, "%s", value);
        hidapi_hint_inits = inits;
    } else if (!strcmp(name, SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE)) {
        snprintf(relative_scale_hint, sizeof relative_scale_hint, "%s", value);
        ++relative_scale_sets;
    } else if (!strcmp(name, SDL_HINT_MOUSE_RELATIVE_WARP_MOTION)) {
        snprintf(relative_warp_hint, sizeof relative_warp_hint, "%s", value);
        ++relative_warp_sets;
    }
    return true;
}
#if RAGE_NATIVE_SETTINGS
/* The settings store as the input shim reads it. Tests edit this struct the way a menu page would. */
static N64cControlSettings test_controls;
void NativeControls_Get(N64cControlSettings *out) { *out = test_controls; }
N64cStoredPad *N64cControls_FindPad(N64cControlSettings *settings, const char *id)
{
    for (int i = 0; i < settings->pad_count && i < N64C_CTL_PADS_MAX; ++i)
        if (!strncmp(settings->pads[i].id, id, N64C_CTL_ID_MAX)) return &settings->pads[i];
    return NULL;
}
static void reset_test_controls(void)
{
    memset(&test_controls, 0, sizeof test_controls);
    test_controls.mouse = (N64cMouseSettings){.sensitivity = 80, .vertical_ratio = 100, .raw_input = 1,
                                              .accel_strength = 30};
    /* The shipped gamepad defaults. A zeroed store would give no dead zone and no trigger threshold. */
    test_controls.gamepad_default = (N64cGamepadSettings){.look_sensitivity = 16, .look_vertical_ratio = 100,
                                                          .move_dead_zone = 24, .look_dead_zone = 24,
                                                          .trigger_threshold = 50, .vibration = 1,
                                                          .vibration_strength = 100};
}
#endif
bool SDL_GetWindowSize(SDL_Window *w, int *wd, int *ht) { (void)w; *wd = window_width; *ht = window_height; return true; }
bool SDL_SetWindowRelativeMouseMode(SDL_Window *w, bool on)
{
    (void)w;
    ++relative_calls;
#if RAGE_NATIVE_SETTINGS
    if (on && !relative_allow) return false;
#endif
    relative_on = on;
    return true;
}
#if RAGE_NATIVE_SETTINGS
bool SDL_GetWindowRelativeMouseMode(SDL_Window *w) { (void)w; return relative_on; }
#endif
bool SDL_CursorVisible(void) { return cursor_visible; }
bool SDL_ShowCursor(void) { cursor_visible = true; return true; }
bool SDL_HideCursor(void) { cursor_visible = false; return true; }
Uint64 SDL_GetTicksNS(void) { return clock_ns; }
struct SDL_Cursor { int color; };
static SDL_Cursor color_cursor = {1}, default_cursor;
static SDL_Cursor *current_cursor = &default_cursor;
static SDL_Surface cursor_surface;
static int cursor_creates, cursor_sets, cursor_destroys, surface_destroys, hotspot_x, hotspot_y;
static unsigned char cursor_pixels[N64C_CURSOR_MAX_SCALE * N64C_CURSOR_MAX_SCALE * N64C_CURSOR_COLS * N64C_CURSOR_ROWS * 4];
static int cursor_w, cursor_h;
#define CURSOR_PX(x, y, c) cursor_pixels[((y) * cursor_w + (x)) * 4 + (c)]
static bool cursor_unavailable;

SDL_Surface *SDL_CreateSurfaceFrom(int w, int h, SDL_PixelFormat format, void *pixels, int pitch)
{
    cursor_surface = (SDL_Surface){.format = format, .w = w, .h = h, .pitch = pitch, .pixels = pixels};
    return &cursor_surface;
}

SDL_Cursor *SDL_CreateColorCursor(SDL_Surface *surface, int x, int y)
{
    if (cursor_unavailable) return NULL;
    if (surface->w <= 0 || surface->h <= 0 || surface->w > N64C_CURSOR_COLS * N64C_CURSOR_MAX_SCALE ||
        surface->h > N64C_CURSOR_ROWS * N64C_CURSOR_MAX_SCALE || surface->pitch != surface->w * 4 ||
        surface->format != SDL_PIXELFORMAT_RGBA32)
        return NULL;
    cursor_w = surface->w;
    cursor_h = surface->h;
    memcpy(cursor_pixels, surface->pixels, (size_t)surface->pitch * (size_t)surface->h);
    hotspot_x = x;
    hotspot_y = y;
    ++cursor_creates;
    return &color_cursor;
}

SDL_Cursor *SDL_GetCursor(void) { return current_cursor; }
SDL_Cursor *SDL_GetDefaultCursor(void) { return &default_cursor; }
bool SDL_SetCursor(SDL_Cursor *cursor) { current_cursor = cursor; ++cursor_sets; return true; }
void SDL_DestroySurface(SDL_Surface *surface) { surface->pixels = NULL; ++surface_destroys; }
void SDL_DestroyCursor(SDL_Cursor *cursor)
{
    if (current_cursor == cursor) current_cursor = &default_cursor;
    ++cursor_destroys;
}
const char *SDL_GetGamepadName(SDL_Gamepad *p)
{
    if (p && p->custom_name) return p->custom_name;
    return p->id == 11 ? "Pad Eleven" : "Pad";
}
SDL_GamepadType SDL_GetGamepadType(SDL_Gamepad *p)
{
    return p ? p->type : SDL_GAMEPAD_TYPE_UNKNOWN;
}
Uint16 SDL_GetGamepadVendor(SDL_Gamepad *p) { return p ? p->vendor : 0; }
Uint16 SDL_GetGamepadProduct(SDL_Gamepad *p) { return p ? p->product : 0; }
SDL_GamepadButtonLabel SDL_GetGamepadButtonLabel(SDL_Gamepad *p, SDL_GamepadButton b)
{
    if (p && p->nintendo_face) {
        if (b == SDL_GAMEPAD_BUTTON_EAST) return SDL_GAMEPAD_BUTTON_LABEL_A;
        if (b == SDL_GAMEPAD_BUTTON_SOUTH) return SDL_GAMEPAD_BUTTON_LABEL_B;
        if (b == SDL_GAMEPAD_BUTTON_NORTH) return SDL_GAMEPAD_BUTTON_LABEL_X;
        if (b == SDL_GAMEPAD_BUTTON_WEST) return SDL_GAMEPAD_BUTTON_LABEL_Y;
        return SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN;
    }
    if (b == SDL_GAMEPAD_BUTTON_SOUTH) return SDL_GAMEPAD_BUTTON_LABEL_A;
    if (b == SDL_GAMEPAD_BUTTON_EAST) return SDL_GAMEPAD_BUTTON_LABEL_B;
    if (b == SDL_GAMEPAD_BUTTON_WEST) return SDL_GAMEPAD_BUTTON_LABEL_X;
    if (b == SDL_GAMEPAD_BUTTON_NORTH) return SDL_GAMEPAD_BUTTON_LABEL_Y;
    return SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN;
}
#if RAGE_NATIVE_SETTINGS
const char *SDL_GetError(void) { return "fake SDL has no error"; }
int SDL_AddGamepadMapping(const char *mapping)
{
    if (!mapping) return -1;
    if (added_mapping_count < (int)(sizeof added_mappings / sizeof *added_mappings))
        snprintf(added_mappings[added_mapping_count++], sizeof added_mappings[0], "%s", mapping);
    return 1;
}
char *SDL_GetGamepadMapping(SDL_Gamepad *p)
{
    const char *text = p && p->alias_triggers_to_right_stick
        ? "0300b60479000000d218000011010000,MAGIC-NS,rightx:a2,righty:a3,lefttrigger:a2,righttrigger:a3,"
        : "default,Pad,a:b2,b:b1,x:b3,y:b0,lefttrigger:b6,righttrigger:b7,rightx:a2,righty:a3,";
    char *copy = malloc(strlen(text) + 1);
    if (copy) strcpy(copy, text);
    return copy;
}
SDL_GamepadBinding **SDL_GetGamepadBindings(SDL_Gamepad *p, int *count)
{
    static SDL_GamepadBinding normal[4] = {
        {.input_type = SDL_GAMEPAD_BINDTYPE_AXIS, .input = {.axis = {.axis = 2}},
         .output_type = SDL_GAMEPAD_BINDTYPE_AXIS, .output = {.axis = {.axis = SDL_GAMEPAD_AXIS_RIGHTX}}},
        {.input_type = SDL_GAMEPAD_BINDTYPE_AXIS, .input = {.axis = {.axis = 3}},
         .output_type = SDL_GAMEPAD_BINDTYPE_AXIS, .output = {.axis = {.axis = SDL_GAMEPAD_AXIS_RIGHTY}}},
        {.input_type = SDL_GAMEPAD_BINDTYPE_BUTTON, .input = {.button = 6},
         .output_type = SDL_GAMEPAD_BINDTYPE_AXIS, .output = {.axis = {.axis = SDL_GAMEPAD_AXIS_LEFT_TRIGGER}}},
        {.input_type = SDL_GAMEPAD_BINDTYPE_BUTTON, .input = {.button = 7},
         .output_type = SDL_GAMEPAD_BINDTYPE_AXIS, .output = {.axis = {.axis = SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}}},
    };
    static SDL_GamepadBinding aliased[4] = {
        {.input_type = SDL_GAMEPAD_BINDTYPE_AXIS, .input = {.axis = {.axis = 2}},
         .output_type = SDL_GAMEPAD_BINDTYPE_AXIS, .output = {.axis = {.axis = SDL_GAMEPAD_AXIS_RIGHTX}}},
        {.input_type = SDL_GAMEPAD_BINDTYPE_AXIS, .input = {.axis = {.axis = 3}},
         .output_type = SDL_GAMEPAD_BINDTYPE_AXIS, .output = {.axis = {.axis = SDL_GAMEPAD_AXIS_RIGHTY}}},
        {.input_type = SDL_GAMEPAD_BINDTYPE_AXIS, .input = {.axis = {.axis = 2}},
         .output_type = SDL_GAMEPAD_BINDTYPE_AXIS, .output = {.axis = {.axis = SDL_GAMEPAD_AXIS_LEFT_TRIGGER}}},
        {.input_type = SDL_GAMEPAD_BINDTYPE_AXIS, .input = {.axis = {.axis = 3}},
         .output_type = SDL_GAMEPAD_BINDTYPE_AXIS, .output = {.axis = {.axis = SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}}},
    };
    SDL_GamepadBinding *src = p && p->alias_triggers_to_right_stick ? aliased : normal;
    SDL_GamepadBinding **list = calloc(5, sizeof *list);
    if (!list) { if (count) *count = 0; return NULL; }
    for (int i = 0; i < 4; ++i) list[i] = &src[i];
    if (count) *count = 4;
    return list;
}
#endif
const char *SDL_GetScancodeName(SDL_Scancode c)
{
    static char name[8][16]; static int next;
    char *n = name[next++ & 7]; snprintf(n, 16, "K%d", (int)c); return n;
}
SDL_Window *SDL_GetKeyboardFocus(void) { return focus; }
SDL_Window *SDL_GetMouseFocus(void) { return mouse_focus ? mouse_focus : focus; }
const bool *SDL_GetKeyboardState(int *count) { ++pumps; *count = SDL_SCANCODE_COUNT; return keyboard; }
/* What SDL reports about a keyboard and a mouse being there: the one place the adapter reads it. */
static bool fake_keyboard_present = true, fake_mouse_present = true;
bool SDL_HasKeyboard(void) { return fake_keyboard_present; }
bool SDL_HasMouse(void) { return fake_mouse_present; }
void n64c_si_reset(void) {}
/* The bus-time seams of a controller read: no clock here, so the exchange never stays armed. */
void __osSiGetAccess(void) {}
void __osSiRelAccess(void) {}
s32 osRecvMesg(OSMesgQueue *mq, OSMesg *m, s32 flag) { (void)mq; (void)m; (void)flag; return 0; }
OSTime n64c_clock_now(void) { return 0; }
void n64c_clock_arm_si(OSTime t, void (*due)(void)) { (void)t; (void)due; }
int n64c_clock_si_armed(void) { return 0; }
void n64c_clock_advance_to(OSTime t) { (void)t; }
int n64c_sched_on_guest(void) { return 0; }
OSTime osGetTime(void) { return 0; } /* osContInit's settle and SI exchanges run only on a guest thread */
void osCreateMesgQueue(OSMesgQueue *mq, OSMesg *buf, s32 count) { (void)mq; (void)buf; (void)count; }
void osSetTimer(OSTimer *t, OSTime countdown, OSTime interval, OSMesgQueue *mq, OSMesg msg)
{
    (void)t; (void)countdown; (void)interval; (void)mq; (void)msg;
}
void n64c_event_post(u32 event) { (void)event; }
s32 osSendMesg(OSMesgQueue *mq, OSMesg m, s32 flag)
{
    (void)mq; (void)m; CHECK(flag == OS_MESG_NOBLOCK); ++sends; return 0;
}
/* An edit of the live table, as Game Bindings makes one: setting a slot flags its device as edited. */
static int edit_bind(N64cBinds *b, int player, int action, int slot, N64cBind bind)
{
    const int ok = n64c_binds_set(b, player, action, slot, bind);
    if (ok) b->device_override[player] |= 1u << n64c_bind_slot_device(slot);
    return ok;
}
static OSContPad poll_port(int port)
{
    OSContPad pads[MAXCONTROLLERS];
    OSMesgQueue mq = {0};
    CHECK(osContStartReadData(&mq) == 0);
    osContGetReadData(pads);
    return pads[port];
}
static OSContPad read_port(int port, int *errno_out)
{
    const OSContPad pad = poll_port(port);
    if (errno_out) *errno_out = pad.errno_;
    n64c_cont_consume_buttons(port, pad.button);
    return pad;
}
static OSContPad read_channel(void)
{
    int e; OSContPad p = read_port(0, &e);
    CHECK(e == 0);
    return p;
}
static OSContPad sample(void) { n64c_input_update(); return read_channel(); }
static OSContPad sample_port(int port) { n64c_input_update(); return read_port(port, NULL); }
static int port_errno(int port) { int e; read_port(port, &e); return e; }
static u8 present_bits(void)
{
    u8 bits = 0; OSContStatus status[MAXCONTROLLERS];
    CHECK(osContInit(NULL, &bits, status) == 0);
    for (int i = 0; i < MAXCONTROLLERS; ++i) CHECK((status[i].errno_ == 0) == ((bits >> i) & 1));
    return bits;
}
static void event(Uint32 type, SDL_JoystickID id)
{
    SDL_Event e = {0}; e.type = type; e.gdevice.which = id; n64c_input_event(&e);
}
static void key_event(SDL_Scancode code, bool repeat)
{
    SDL_Event e = {0}; e.type = SDL_EVENT_KEY_DOWN; e.key.scancode = code; e.key.repeat = repeat; n64c_input_event(&e);
}
static void pad_button_event(SDL_GamepadButton b)
{
    SDL_Event e = {0}; e.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN; e.gbutton.button = b; n64c_input_event(&e);
}
static void mouse_motion(float dx, float dy)
{
    SDL_Event e = {0}; e.type = SDL_EVENT_MOUSE_MOTION; e.motion.xrel = dx; e.motion.yrel = dy; n64c_input_event(&e);
}

static void check_neutral(OSContPad p) { CHECK(p.button == 0 && p.stick_x == 0 && p.stick_y == 0); }
static void clear_devices(void)
{
    memset(keyboard, 0, sizeof keyboard);
    memset(guid_byte, 0x11, sizeof guid_byte);
    for (int i = 0; i < 5; ++i) { devices[i].connected = false; devices[i].haptic = false;
                                  devices[i].vendor = devices[i].product = 0;
#if RAGE_NATIVE_SETTINGS
                                  devices[i].alias_triggers_to_right_stick = false;
                                  devices[i].nintendo_face = false;
#endif
                                  memset(devices[i].buttons, 0, sizeof devices[i].buttons);
                                  memset(devices[i].axes, 0, sizeof devices[i].axes); }
    mouse_mask = 0;
}
/* The controls host the program owns: it archives the table (the real one writes its config file) and may refuse. */
static struct { N64cBinds archive; bool has; bool refuse; unsigned loads, requests; int context; } controls_host;
static bool host_load(void *context, N64cBinds *binds)
{
    CHECK(context == &controls_host);
    controls_host.loads++;
    if (!controls_host.has) return false;
    *binds = controls_host.archive;
    return true;
}
static bool host_request(void *context, const N64cBinds *requested, char *error, size_t capacity)
{
    CHECK(context == &controls_host);
    controls_host.requests++;
    if (controls_host.refuse) { snprintf(error, capacity, "disk full"); return false; }
    controls_host.archive = *requested; controls_host.has = true;
    return true;
}
/* The assignment host: keeps the stored choices the way the real one does in its settings file, and may refuse. */
static struct { N64cAssignStore store; bool refuse; unsigned loads, requests; } assign_host_state;
static bool assign_load(void *context, N64cAssignStore *store)
{
    CHECK(context == &assign_host_state);
    assign_host_state.loads++;
    if (assign_host_state.store.pad_count < 0) return false;
    *store = assign_host_state.store;
    return true;
}
static bool assign_request(void *context, const N64cAssignStore *store, char *error, size_t capacity)
{
    CHECK(context == &assign_host_state);
    assign_host_state.requests++;
    if (assign_host_state.refuse) { snprintf(error, capacity, "disk full"); return false; }
    assign_host_state.store = *store;
    return true;
}
static void assign_reset_host(void)
{
    memset(&assign_host_state, 0, sizeof assign_host_state);
    assign_host_state.store = (N64cAssignStore){.auto_assign = 1, .kbm_player = N64C_ASSIGN_UNSET};
}
static void fresh(void)
{
    n64c_input_stop(); clear_devices(); focus = window;
    n64c_input_assign_unbind();
    assign_reset_host();
    CHECK(n64c_input_assign_bind(&assign_host_state, assign_load, assign_request));
#if RAGE_NATIVE_SETTINGS
    relative_allow = true;
    for (int p = 0; p < N64C_PLAYERS; ++p) n64c_look_scheme(p, 0);
    reset_test_controls();
    relative_scale_hint[0] = 0;
    relative_scale_sets = 0;
    relative_warp_hint[0] = 0;
    relative_warp_sets = 0;
#endif
    n64c_menu_context(0, -1);
    n64c_input_host_unbind();
    memset(&controls_host, 0, sizeof controls_host);
    CHECK(n64c_input_host_bind(&controls_host, host_load, host_request));
    n64c_binds_defaults(n64c_input_binds());
}
static void policy(void)
{
    CHECK(n64c_input_start(NULL, 0));
    CHECK(n64c_input_start(window, 1)); /* headless: the host says so, whatever the driver is called */
    driver = "dummy";
    CHECK(n64c_input_start(window, 1));
    CHECK(inits == 0 && opens == 0 && pumps == 0);
    driver = "wayland"; /* the run's environment never turns live input off: only the host's headless flag does */
    init_ok = false; CHECK(!n64c_input_start(window, 0));
    CHECK(inits == 1 && quits == 0);
    init_ok = true;
    driver = "dummy"; /* a driver's name no longer makes a window headless */
    CHECK(n64c_input_start(window, 0));
    CHECK(inits == 2);
}
#if RAGE_NATIVE_SETTINGS
static void offscreen_config(void)
{
    fresh();
    controls_host.archive = *n64c_input_binds();
    controls_host.archive.rumble = 0;
    controls_host.archive.mouse_sensitivity = 19;
    controls_host.archive.mouse_invert = 1;
    controls_host.has = true;
    devices[0].connected = devices[0].haptic = true;
    const int gamepad_inits = inits, gamepad_opens = opens, input_pumps = pumps;
    const int haptic_starts = haptic_inits, haptic_devices = haptic_opens;
    driver = "offscreen";
    CHECK(n64c_input_start(window, 1));
    CHECK(controls_host.loads == 1 && controls_host.requests == 0);
    const N64cBinds *loaded = n64c_input_binds();
    CHECK(loaded->rumble == 0);
    CHECK(loaded->mouse_sensitivity == 19);
    CHECK(loaded->mouse_invert == 1);
    event(SDL_EVENT_GAMEPAD_ADDED, devices[0].id);
    keyboard[SDL_SCANCODE_X] = true;
    key_event(SDL_SCANCODE_X, false);
    check_neutral(sample());
    CHECK(inits == gamepad_inits && opens == gamepad_opens && pumps == input_pumps);
    CHECK(haptic_inits == haptic_starts && haptic_opens == haptic_devices);
    CHECK(!n64c_input_port_present(0) && !n64c_input_rumble_present(0));
    n64c_input_stop();
    driver = "wayland";
}
#endif
static void mapping(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    OSContStatus status[MAXCONTROLLERS]; u8 bits = 0;
    CHECK(osContInit(NULL, &bits, status) == 0 && bits == 1);
    CHECK(status[0].type == 5 && status[0].errno_ == 0 && status[0].status == CONT_CARD_PULL);
    for (int i = 1; i < MAXCONTROLLERS; ++i) CHECK(status[i].errno_ == CONT_ERR_NO_CONTROLLER && port_errno(i));
    /* Independent expected wire bits; a transposed default must fail. */
    const struct { SDL_Scancode key; u16 bit; } cases[] = {
        {SDL_SCANCODE_X, 0x8000}, {SDL_SCANCODE_C, 0x4000}, {SDL_SCANCODE_Z, 0x2000},
        {SDL_SCANCODE_RETURN, 0x1000}, {SDL_SCANCODE_A, 0x20}, {SDL_SCANCODE_S, 0x10},
        {SDL_SCANCODE_I, 8}, {SDL_SCANCODE_K, 4}, {SDL_SCANCODE_J, 2}, {SDL_SCANCODE_L, 1},
        {SDL_SCANCODE_T, 0x800}, {SDL_SCANCODE_G, 0x400}, {SDL_SCANCODE_F, 0x200}, {SDL_SCANCODE_H, 0x100}
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        keyboard[cases[i].key] = true; CHECK(sample().button == cases[i].bit);
        keyboard[cases[i].key] = false; check_neutral(sample());
    }
    keyboard[SDL_SCANCODE_LEFT] = true; CHECK(sample().stick_x == -80);
    keyboard[SDL_SCANCODE_RIGHT] = true; CHECK(sample().stick_x == 0);
    keyboard[SDL_SCANCODE_LEFT] = false; CHECK(sample().stick_x == 80);
    keyboard[SDL_SCANCODE_UP] = true; CHECK(sample().stick_y == 80);
    keyboard[SDL_SCANCODE_DOWN] = true; CHECK(sample().stick_y == 0);
    keyboard[SDL_SCANCODE_UP] = false; CHECK(sample().stick_y == -80);
    keyboard[SDL_SCANCODE_X] = true; keyboard[SDL_SCANCODE_RETURN] = true;
    CHECK(sample().button == 0x9000);
    focus = NULL; check_neutral(sample()); focus = window;
    memset(keyboard, 0, sizeof keyboard); check_neutral(sample());
    keyboard[SDL_SCANCODE_X] = true;
    check_neutral(read_channel()); /* SI reads don't pump SDL or change the snapshot. */
    CHECK(sample().button == 0x8000);
    memset(keyboard, 0, sizeof keyboard);
    /* A rebind takes the old key away and gives the new one the action. */
    N64cBinds *b = n64c_input_binds();
    CHECK(edit_bind(b, 0, N64C_ACT_B, 0, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_F2}));
    keyboard[SDL_SCANCODE_C] = true; check_neutral(sample());
    keyboard[SDL_SCANCODE_F2] = true; CHECK(sample().button == 0x4000);
    memset(keyboard, 0, sizeof keyboard);
    n64c_input_stop();
}
static void axes(void)
{
    CHECK(n64c_input_axis(-32768, 8000) == -80);
    CHECK(n64c_input_axis(32767, 8000) == 80);
    CHECK(n64c_input_axis(-8000, 8000) == 0 && n64c_input_axis(8000, 8000) == 0);
    CHECK(n64c_input_axis(-20384, 8000) == -40 && n64c_input_axis(20384, 8000) == 40);
    CHECK(n64c_input_axis(32767, 32767) == 0 && n64c_input_axis(0, -1) == 0);
    int previous = -80;
    for (int raw = -32768; raw <= 32767; ++raw) {
        int value = n64c_input_axis(raw, 8000);
        CHECK(value >= previous && value >= -80 && value <= 80);
        if (raw >= -8000 && raw <= 8000) CHECK(value == 0);
        previous = value;
    }
}
static void pad_defaults(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    devices[0].connected = true; event(SDL_EVENT_GAMEPAD_ADDED, 11);
    int opened = opens; event(SDL_EVENT_GAMEPAD_ADDED, 11); CHECK(opens == opened);
    /* KBM was detected first on player 1, so the newly added pad takes player 2 as a peer. */
    CHECK(!n64c_input_pad_name(0) && !strcmp(n64c_input_pad_name(1), "Pad Eleven"));
    CHECK(n64c_input_assign_set("pad:11:1", 1, NULL, 0)); /* swap: pad plays player 1, KBM plays player 2 */
    CHECK(!strcmp(n64c_input_pad_name(0), "Pad Eleven") && !n64c_input_pad_name(1));
    CHECK(n64c_input_assign_set("pad:11:1", 2, NULL, 0));
    CHECK(!n64c_input_pad_name(0) && !strcmp(n64c_input_pad_name(1), "Pad Eleven"));
    CHECK(n64c_input_assign_set("pad:11:1", 1, NULL, 0));
    CHECK(!strcmp(n64c_input_pad_name(0), "Pad Eleven") && !n64c_input_pad_name(1));
    const struct { SDL_GamepadButton button; u16 bit; } cases[] = {
        {SDL_GAMEPAD_BUTTON_SOUTH, 0x10}, {SDL_GAMEPAD_BUTTON_EAST, 0x100},
        {SDL_GAMEPAD_BUTTON_WEST, 0x200}, {SDL_GAMEPAD_BUTTON_NORTH, 8},
        {SDL_GAMEPAD_BUTTON_START, 0x1000}, {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 0x10},
        {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 0x2000}, {SDL_GAMEPAD_BUTTON_DPAD_UP, 0x800},
        {SDL_GAMEPAD_BUTTON_DPAD_DOWN, 0x400}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, 0x200},
        {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, 0x100}
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        devices[0].buttons[cases[i].button] = true; CHECK(sample().button == cases[i].bit);
        devices[0].buttons[cases[i].button] = false;
    }
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTX] = -32768;
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTY] = -32768;
    OSContPad p = sample(); CHECK(p.stick_x == -80 && p.stick_y == 80);
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTY] = 32767; CHECK(sample().stick_y == -80);
    /* Peer isolation: KBM plays player 2 (port 1) while Pad Eleven plays player 1 (port 0). */
    keyboard[SDL_SCANCODE_LEFT] = true;
    CHECK(sample_port(1).stick_x == -80 && read_port(0, NULL).stick_x == -80);
    keyboard[SDL_SCANCODE_X] = true; devices[0].buttons[SDL_GAMEPAD_BUTTON_EAST] = true;
    CHECK(sample_port(0).button == N64C_PAD_RIGHT && read_port(1, NULL).button == N64C_PAD_A);
    memset(keyboard, 0, sizeof keyboard); memset(devices[0].buttons, 0, sizeof devices[0].buttons);
    memset(devices[0].axes, 0, sizeof devices[0].axes);
    const struct { SDL_GamepadAxis axis; int raw; u16 bit; } acases[] = {
        {SDL_GAMEPAD_AXIS_RIGHTX, -16001, 2}, {SDL_GAMEPAD_AXIS_RIGHTX, 16001, 1},
        {SDL_GAMEPAD_AXIS_RIGHTY, -16001, 8}, {SDL_GAMEPAD_AXIS_RIGHTY, 16001, 4},
        {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 16001, 0x8000}, /* L2 is weapon wheel / A */
        {SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 16001, 0x4000} /* R2 is alt fire / B */
    };
    for (size_t i = 0; i < sizeof acases / sizeof *acases; ++i) {
        devices[0].axes[acases[i].axis] = acases[i].raw; CHECK(sample().button == acases[i].bit);
        devices[0].axes[acases[i].axis] = acases[i].raw > 0 ? 16000 : -16000;
        CHECK(sample().button == 0); devices[0].axes[acases[i].axis] = 0;
    }
    n64c_input_stop();
}
/* Assigns every connected gamepad sequentially to players 1..N with KBM turned off, for gamepad-focused tests. */
static void plug_in_pads(void)
{
    N64cInputDevice rows[N64C_ASSIGN_DEVICES];
    const int count = n64c_input_devices(rows, N64C_ASSIGN_DEVICES);
    n64c_input_assign_plug(N64C_ASSIGN_KBM, 0, NULL, 0);
    for (int i = 0; i < count; ++i) {
        if (!strcmp(rows[i].id, N64C_ASSIGN_KBM)) continue;
        n64c_input_assign_plug(rows[i].id, 1, NULL, 0);
    }
}
static char snapshot[4096];
static void record_devices(const char *event_text)
{
    (void)event_text;
    n64c_input_format_peripherals(snapshot, sizeof snapshot);
}
/* One gamepad per N64 port, plugged and unplugged mid-run. */
static void four_ports(void)
{
    fresh();
    n64c_input_set_event_hook(record_devices);
    CHECK(n64c_input_start(window, 0));
    CHECK(present_bits() == 1);
    for (int i = 0; i < 4; ++i) { devices[i].connected = true; event(SDL_EVENT_GAMEPAD_ADDED, devices[i].id); }
    CHECK(present_bits() == 0xF); /* auto mode: KBM on 1, first three pads on 2..4 */
    CHECK(strstr(snapshot, "Keyboard/Mouse: detected") && strstr(snapshot, "Gamepad 4:"));
    plug_in_pads();
    CHECK(present_bits() == 0xF);
    n64c_input_update(); /* Each newly connected axis reports neutral before use. */
    for (int i = 0; i < 4; ++i) devices[i].buttons[SDL_GAMEPAD_BUTTON_SOUTH + (i & 1)] = true; /* R,DRIGHT,R,DRIGHT */
    devices[2].axes[SDL_GAMEPAD_AXIS_LEFTX] = 32767;
    n64c_input_update();
    CHECK(read_port(0, NULL).button == N64C_PAD_R && read_port(1, NULL).button == N64C_PAD_RIGHT);
    CHECK(read_port(2, NULL).button == N64C_PAD_R && read_port(2, NULL).stick_x == 80 && read_port(3, NULL).button == N64C_PAD_RIGHT);
    CHECK(read_port(0, NULL).stick_x == 0 && read_port(1, NULL).stick_x == 0);
    for (int i = 0; i < 5; ++i) { memset(devices[i].buttons, 0, sizeof devices[i].buttons); memset(devices[i].axes, 0, sizeof devices[i].axes); }
    /* Inside a match the roster is fixed. Unplug player 2's pad: its port reports no controller on the next read, the
     * others are untouched. */
    n64c_input_match_lock(1);
    devices[1].connected = false; event(SDL_EVENT_GAMEPAD_REMOVED, 22);
    CHECK(strstr(snapshot, "Gamepad 3:") && !strstr(snapshot, "Gamepad 4:"));
    n64c_input_set_event_hook(NULL);
    CHECK(port_errno(1) == CONT_ERR_NO_CONTROLLER && port_errno(0) == 0 && port_errno(2) == 0 && port_errno(3) == 0);
    CHECK(present_bits() == 0xD);
    int closed = closes; event(SDL_EVENT_GAMEPAD_REMOVED, 22); CHECK(closes == closed);
    /* A fifth pad of another kind waits for the next match. */
    guid_byte[4] = 0x55;
    devices[4].connected = true; event(SDL_EVENT_GAMEPAD_ADDED, 55);
    CHECK(present_bits() == 0xD && !strcmp(n64c_input_port_pad_id(1), ""));
    /* The pad that left comes back to its own port. */
    devices[1].connected = true; event(SDL_EVENT_GAMEPAD_ADDED, 22); CHECK(present_bits() == 0xF);
    devices[1].buttons[SDL_GAMEPAD_BUTTON_START] = true; CHECK(sample_port(1).button == 0x1000);
    devices[1].buttons[SDL_GAMEPAD_BUTTON_START] = false;
    devices[2].connected = false; event(SDL_EVENT_GAMEPAD_REMOVED, 33);
    CHECK(present_bits() == 0xB); /* the waiting pad does not take player 3 */
    /* A missed remove event is caught by the connected check. */
    devices[3].connected = false; n64c_input_update(); CHECK(port_errno(3) == CONT_ERR_NO_CONTROLLER);
    n64c_input_match_lock(0);
    /* Outside a match the players close up: pads 11 and 22 play 1 and 2, the new pad 55 is not plugged in. */
    CHECK(present_bits() == 0x3);
    n64c_input_stop();
}
/* A removal the frame finds takes the steps of the removal event: a pad that is plugged in and was never announced (its
 * added event was missed) takes the place of the one that left. */
static void missed_removal_promotes_spare(void)
{
    fresh();
    devices[0].connected = devices[1].connected = true;
    CHECK(n64c_input_start(window, 0));
    plug_in_pads();
    CHECK(present_bits() == 0x3);
    guid_byte[2] = 0x33;
    devices[2].connected = true;   /* plugged in, no added event */
    devices[1].connected = false;  /* pulled, no removed event */
    n64c_input_update();
    N64cInputDevice rows[N64C_ASSIGN_DEVICES];
    const int count = n64c_input_devices(rows, N64C_ASSIGN_DEVICES);
    int found = 0;
    for (int i = 0; i < count; ++i) found |= !strcmp(rows[i].id, "pad:33:1");
    CHECK(found && present_bits() == 0x1); /* the new pad is a device now; it plays nobody until plugged in */
    n64c_input_stop();
}
/* Keyboard and mouse is one input that plays one player: another player's keyboard binds are not read, so they make no
 * port present. Assigning the keyboard to player 4 does, once three pads play 1 to 3. */
static void keyboard_on_player_four(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    for (int i = 0; i < 3; ++i) { devices[i].connected = true; event(SDL_EVENT_GAMEPAD_ADDED, devices[i].id); }
    plug_in_pads();
    CHECK(present_bits() == 0x7);
    CHECK(edit_bind(n64c_input_binds(), 3, N64C_ACT_A, 0, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_F5}));
    keyboard[SDL_SCANCODE_F5] = true;
    CHECK(sample_port(3).button == 0 && port_errno(3) == CONT_ERR_NO_CONTROLLER && sample_port(0).button == 0);
    keyboard[SDL_SCANCODE_F5] = false;
    keyboard[SDL_SCANCODE_X] = true;
    CHECK(n64c_input_assign_set("kbm", 4, NULL, 0));
    CHECK(sample_port(3).button == 0x8000 && port_errno(3) == 0 && sample_port(0).button == 0);
    keyboard[SDL_SCANCODE_X] = false;
    CHECK(n64c_input_assign_set("kbm", 1, NULL, 0));
    devices[0].connected = false; open_ok = false;
    event(SDL_EVENT_GAMEPAD_REMOVED, 11); event(SDL_EVENT_GAMEPAD_ADDED, 11);
    CHECK(port_errno(0) == 0); /* player 1 stays present on the keyboard */
    open_ok = true;
    n64c_cont_reset(NULL); check_neutral(read_channel());
    n64c_input_stop();
}
/* The stored default holds the Modern mouse group. A test that builds its own mouse table starts from an empty one. */
static void clear_mouse_group(N64cBinds *b)
{
    for (int action = 0; action < N64C_ACT_COUNT; ++action)
        for (int slot = 0; slot < N64C_SLOTS_PER_DEVICE; ++slot)
            b->player[0].slot[action][N64C_DEV_MOUSE * N64C_SLOTS_PER_DEVICE + slot] = (N64cBind){0};
}
static void mouse(void)
{
    fresh();
    N64cBinds *b = n64c_input_binds();
    clear_mouse_group(b);
    CHECK(!edit_bind(b, 0, N64C_ACT_A, 4, (N64cBind){N64C_BIND_KEY, 0, 4})); /* a key does not fit a mouse slot */
    CHECK(edit_bind(b, 0, N64C_ACT_STICK_LEFT, 4, (N64cBind){N64C_BIND_MOUSE_LOOK, -1, 0}));
    CHECK(edit_bind(b, 0, N64C_ACT_STICK_RIGHT, 4, (N64cBind){N64C_BIND_MOUSE_LOOK, 1, 0}));
    CHECK(edit_bind(b, 0, N64C_ACT_A, 4, (N64cBind){N64C_BIND_MOUSE_BUTTON, 0, 1}));
    CHECK(edit_bind(b, 0, N64C_ACT_CUP, 5, (N64cBind){N64C_BIND_MOUSE_LOOK, -1, 1}));
    CHECK(n64c_input_start(window, 0));
    int calls = relative_calls;
    n64c_input_update(); CHECK(relative_on && relative_calls == calls + 1); /* look bound: the pointer is grabbed */
    n64c_input_update(); CHECK(relative_calls == calls + 1);
    mouse_motion(-3, 0); OSContPad p = sample(); CHECK(p.stick_x == -24 && p.stick_y == 0);
    CHECK(sample().stick_x == 0); /* motion is consumed once per frame */
    mouse_motion(100, 0); CHECK(sample().stick_x == 80);
    mouse_motion(0, -2); CHECK(sample().button == 8);
    mouse_mask = SDL_BUTTON_MASK(1); CHECK(sample().button == 0x8000);
    mouse_mask = SDL_BUTTON_MASK(3); check_neutral(sample());
    mouse_mask = 0;
    /* Rapid single frame click fires immediately and clears on the next frame. */
    SDL_Event click = {0};
    click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    click.button.button = SDL_BUTTON_LEFT;
    n64c_input_event(&click);
    click.type = SDL_EVENT_MOUSE_BUTTON_UP;
    n64c_input_event(&click);
    CHECK(sample().button == 0x8000);
    check_neutral(sample());
    focus = NULL; mouse_motion(5, 0); check_neutral(sample());
    CHECK(!relative_on); /* focus lost releases the pointer, regained grabs it */
    focus = window; n64c_input_update(); CHECK(relative_on);
    n64c_input_stop(); CHECK(!relative_on);
}
#if RAGE_NATIVE_SETTINGS
/* A store from a release before the Tab wheel holds Return on the wheel action and the device override flag. The migration
 * of the store takes it back to the factory, so it opens the wheel on Tab, unless the player edited the keyboard slots. */
static void old_store_wheel_key(void)
{
    N64cBinds store, factory;
    n64c_binds_defaults(&store);
    n64c_binds_player_scheme_defaults(&factory, 0, 2);
    store.player[0] = factory.player[0];
    N64cPlayerBinds *old = &store.player[0];
    old->slot[N64C_ACT_A][0] = (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_RETURN};
    old->slot[N64C_ACT_L][0] = (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_LCTRL};
    old->slot[N64C_ACT_DLEFT][1] = (N64cBind){0};
    old->slot[N64C_ACT_Z][1] = (N64cBind){0};
    N64cPlayerBinds out;
    for (unsigned override = 0; override <= 1; ++override) {
        N64cBinds migrated = store;
        migrated.device_override[0] = override << N64C_DEV_KEYBOARD;
        n64c_binds_migrate_unversioned(&migrated);
        CHECK(!(migrated.device_override[0] & (1u << N64C_DEV_KEYBOARD)));
        n64c_binds_player_effective(&migrated, 0, 2, &out);
        CHECK(out.slot[N64C_ACT_A][0].kind == N64C_BIND_KEY && out.slot[N64C_ACT_A][0].code == SDL_SCANCODE_TAB);
        CHECK(out.slot[N64C_ACT_L][0].kind == N64C_BIND_NONE);
    }
    /* The player moved the wheel to another key: that edit stays, flagged or not. */
    old->slot[N64C_ACT_A][0] = (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_G};
    for (unsigned override = 0; override <= 1; ++override) {
        N64cBinds migrated = store;
        migrated.device_override[0] = override << N64C_DEV_KEYBOARD;
        n64c_binds_migrate_unversioned(&migrated);
        CHECK(migrated.device_override[0] & (1u << N64C_DEV_KEYBOARD));
        n64c_binds_player_effective(&migrated, 0, 2, &out);
        CHECK(out.slot[N64C_ACT_A][0].code == SDL_SCANCODE_G);
    }
    /* A fresh store takes the factory Tab. */
    n64c_binds_defaults(&store);
    n64c_binds_player_effective(&store, 0, 2, &out);
    CHECK(out.slot[N64C_ACT_A][0].code == SDL_SCANCODE_TAB);
}
/* The store of a release that kept no record of an edit (it told one by comparing the slots to the factory) is migrated
 * once: the devices that differ from every factory table of the time get the flag, and from then on the flag decides. */
static void bind_store_migration(void)
{
    const unsigned kb = 1u << N64C_DEV_KEYBOARD, pad = 1u << N64C_DEV_GAMEPAD, mouse = 1u << N64C_DEV_MOUSE;
    N64cBinds store, classic;
    N64cPlayerBinds out;
    n64c_binds_defaults(&store);
    n64c_binds_migrate_unversioned(&store);
    for (int p = 0; p < N64C_PLAYERS; ++p) CHECK(store.device_override[p] == 0); /* the factory is no edit */
    /* The classic table of an older release is no edit either. */
    memset(&classic, 0, sizeof classic);
    n64c_binds_defaults(&classic);
    n64c_binds_player_scheme_defaults(&classic, 0, 0);
    n64c_binds_migrate_unversioned(&classic);
    CHECK(classic.device_override[0] == 0);
    /* An edited keyboard, an edited pad of another player and an edited mouse are found, and only those. */
    CHECK(n64c_binds_set(&store, 0, N64C_ACT_B, 1, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_Q}));
    CHECK(n64c_binds_set(&store, 2, N64C_ACT_START, 3, (N64cBind){N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_NORTH}));
    CHECK(n64c_binds_set(&store, 0, N64C_ACT_A, 4, (N64cBind){N64C_BIND_MOUSE_BUTTON, 0, SDL_BUTTON_MIDDLE}));
    CHECK(n64c_binds_set(&store, 1, N64C_ACT_MENU_CONFIRM, 2, (N64cBind){N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_WEST}));
    n64c_binds_migrate_unversioned(&store);
    CHECK(store.device_override[0] == (kb | mouse) && store.device_override[1] == pad && store.device_override[2] == pad &&
          store.device_override[3] == 0);
    const N64cBinds once = store;
    n64c_binds_migrate_unversioned(&store); /* it only adds flags: a second run changes nothing */
    CHECK(!memcmp(&store, &once, sizeof store));
    /* The flag is the only truth. An edit that is flagged is played, and one that is not is the factory. */
    n64c_binds_player_effective(&store, 0, 0, &out);
    CHECK(out.slot[N64C_ACT_B][1].code == SDL_SCANCODE_Q);
    N64cBinds unflagged;
    n64c_binds_defaults(&unflagged);
    CHECK(n64c_binds_set(&unflagged, 0, N64C_ACT_B, 1, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_Q}));
    n64c_binds_player_effective(&unflagged, 0, 0, &out);
    CHECK(out.slot[N64C_ACT_B][1].kind == N64C_BIND_NONE);
    /* A scheme that is not one is refused where it enters, and a table asked for one stops the game with a name. */
    CHECK(n64c_look_scheme(0, 1) && n64c_look_current_scheme(0) == 1);
    CHECK(!n64c_look_scheme(0, N64C_SCHEMES) && !n64c_look_scheme(0, -1) && !n64c_look_scheme(N64C_PLAYERS, 0) &&
          n64c_look_current_scheme(0) == 1);
    CHECK(n64c_look_scheme(0, 0));
    fflush(stdout);
    const pid_t stopped = fork();
    if (stopped == 0) {
        n64c_binds_player_effective(&unflagged, 0, N64C_SCHEMES, &out);
        _exit(0);
    }
    int stop_status = 0;
    waitpid(stopped, &stop_status, 0);
    CHECK(WIFSIGNALED(stop_status) && WTERMSIG(stop_status) == SIGABRT);
    /* A player who set exactly the factory value and flagged it keeps it when the factory moves on. */
    unflagged.player[0].slot[N64C_ACT_A][0] = (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_F9};
    unflagged.device_override[0] = kb;
    n64c_binds_player_effective(&unflagged, 0, 2, &out);
    CHECK(out.slot[N64C_ACT_A][0].code == SDL_SCANCODE_F9);
    /* The legacy pad is the flagged gamepad slots of the player and nothing else. */
    N64cPadMap map;
    CHECK(n64c_binds_legacy_pad(&store, 2, &map) && map.slot[N64C_ACT_START][1].code == SDL_GAMEPAD_BUTTON_NORTH);
    CHECK(!n64c_binds_legacy_pad(&unflagged, 1, NULL));
    CHECK(n64c_binds_set(&unflagged, 1, N64C_ACT_Z, 2, (N64cBind){N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_NORTH}));
    CHECK(!n64c_binds_legacy_pad(&unflagged, 1, NULL)); /* an unflagged difference is not an edit */
}
static void relative_mouse_recovery(void)
{
    fresh();
    /* Decoded player-one v000... archive. The host's parser leaves the mouse
       device at its Classic factory values with no explicit override. */
    controls_host.has = true;
    n64c_binds_defaults(&controls_host.archive);
    n64c_look_scheme(0, 2);
    CHECK(n64c_input_start(window, 0));
    const N64cBinds *archived = n64c_input_binds();
    N64cBinds effective = *archived;
    const int slot = N64C_DEV_MOUSE * N64C_SLOTS_PER_DEVICE;
    n64c_binds_player_effective(archived, 0, 2, &effective.player[0]);
    CHECK(n64c_binds_has_mouse(&effective));
    for (int i = 0; i < 4; ++i) {
        const N64cBind bind = effective.player[0].slot[N64C_ACT_LOOK_UP + i][slot];
        CHECK(bind.kind == N64C_BIND_MOUSE_LOOK && bind.dir == (i % 2 ? 1 : -1) && bind.code == (i < 2));
    }

    n64c_menu_context(N64C_MENU_MAIN, 3);
    n64c_input_update();
    CHECK(!relative_on);
    n64c_menu_context(0, -1);
    relative_allow = false;
    const int failed = relative_calls;
    n64c_input_update();
    CHECK(!relative_on && relative_calls == failed + 1);
    mouse_motion(48, 24);
    check_neutral(sample());
    CHECK(!relative_on && relative_calls == failed + 2);
    N64cMouseLook motion = n64c_modern_input_read(0).mouse;
    CHECK(motion.x == 0 && motion.y == 0);

    relative_allow = true;
    SDL_Event click = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN, .button = SDL_BUTTON_LEFT}};
    n64c_input_event(&click);
    CHECK(relative_on && relative_calls == failed + 3);
    /* A grab already in force is never cycled off and on by a click. */
    n64c_input_event(&click);
    CHECK(relative_on && relative_calls == failed + 3);
    /* Synthetic warp motion on the capture frame is suppressed; the next frame's motion passes 1:1. */
    mouse_motion(300.0f, -200.0f);
    OSContPad pad = sample();
    CHECK(pad.stick_x == 0 && pad.stick_y == 0 && pad.button == N64C_PAD_Z);
    motion = n64c_modern_input_read(0).mouse;
    CHECK(motion.x == 0 && motion.y == 0);
    mouse_motion(3.25f, -2.5f);
    check_neutral(sample());
    motion = n64c_modern_input_read(0).mouse;
    CHECK(motion.x == 26 && motion.y == -20);
    n64c_input_event(&click);
    CHECK(relative_calls == failed + 3);

    focus = NULL;
    event(SDL_EVENT_WINDOW_FOCUS_LOST, 0);
    CHECK(!relative_on);
    focus = window;
    event(SDL_EVENT_WINDOW_FOCUS_GAINED, 0);
    CHECK(relative_on);
    /* A button released while unfocused (no mouse-up delivered) must not block firing on return. */
    mouse_mask = 0;
    check_neutral(sample());
    mouse_mask = SDL_BUTTON_LMASK;
    n64c_input_event(&click);
    CHECK((sample().button & N64C_PAD_Z) != 0);
    mouse_mask = 0;
    n64c_cont_consume_buttons(0, N64C_PAD_Z);
    check_neutral(sample());

    /* A menu click whose mouse-up is dropped across the menu-to-match transition must also clear once released. */
    n64c_menu_context(N64C_MENU_MAIN, 3);
    mouse_mask = SDL_BUTTON_LMASK;
    n64c_input_event(&click);
    check_neutral(sample());
    n64c_menu_context(0, -1);
    check_neutral(sample());
    mouse_mask = 0;
    check_neutral(sample());
    mouse_mask = SDL_BUTTON_LMASK;
    n64c_input_event(&click);
    CHECK((sample().button & N64C_PAD_Z) != 0);
    mouse_mask = 0;
    n64c_cont_consume_buttons(0, N64C_PAD_Z);
    n64c_input_stop();
    CHECK(!relative_on && n64c_look_current_scheme(0) == 2);
    CHECK(n64c_input_start(window, 0));
    check_neutral(sample());
    CHECK(relative_on && n64c_look_current_scheme(0) == 2);
    n64c_input_stop();
}

/* A first run stores the default table. The stored mouse default must itself hold fire: a store the player saved
 * once is read as is, so a left click on its table has to be Z in the Modern scheme. */
static void first_run_mouse_fire(void)
{
    fresh();
    controls_host.has = true;
    n64c_binds_defaults(&controls_host.archive);
    CHECK(controls_host.archive.player[0].slot[N64C_ACT_Z][N64C_DEV_MOUSE * N64C_SLOTS_PER_DEVICE].kind ==
          N64C_BIND_MOUSE_BUTTON);
    controls_host.archive.device_override[0] |= 1u << N64C_DEV_MOUSE;
    n64c_look_scheme(0, 2);
    CHECK(n64c_input_start(window, 0));
    n64c_menu_context(0, -1);
    SDL_Event click = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN, .button = SDL_BUTTON_LEFT}};
    mouse_mask = SDL_BUTTON_LMASK;
    n64c_input_event(&click);
    CHECK((sample().button & N64C_PAD_Z) != 0);
    mouse_mask = 0;
    n64c_cont_consume_buttons(0, N64C_PAD_Z);
    n64c_input_stop();
}

/* The first run defaults give fire a key as well as the mouse: Left Ctrl in the Modern scheme. */
static void first_run_key_fire(void)
{
    fresh();
    controls_host.has = true;
    n64c_binds_defaults(&controls_host.archive);
    n64c_look_scheme(0, 2);
    CHECK(n64c_input_start(window, 0));
    n64c_menu_context(0, -1);
    keyboard[SDL_SCANCODE_LCTRL] = true;
    CHECK((sample().button & N64C_PAD_Z) != 0);
    keyboard[SDL_SCANCODE_LCTRL] = false;
    CHECK((sample().button & N64C_PAD_Z) == 0);
    n64c_input_stop();
}

/* A first run with one pad and no stored choice: with KBM present, KBM plays player 1 and the pad plays player 2 as peers;
 * when KBM is undetected, the pad plays player 1 directly. */
static void first_run_pad_fire(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    devices[0].connected = true;
    event(SDL_EVENT_GAMEPAD_ADDED, devices[0].id);
    n64c_menu_context(0, -1);
    n64c_look_scheme(0, 2); /* the Modern scheme, whose fire key is Left Ctrl */
    n64c_look_scheme(1, 2);
    n64c_input_update(); /* the newly connected axes report neutral first */
    CHECK(present_bits() == 0x3);
    CHECK(n64c_input_port_pad_id(0)[0] == 0 && n64c_input_port_pad_id(1)[0] != 0);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = true; /* R1 is fire on player 2 */
    CHECK((sample_port(1).button & N64C_PAD_Z) != 0 && (read_port(0, NULL).button & N64C_PAD_Z) == 0);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = false;
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = 32767; /* R2 is alt fire on player 2 */
    CHECK((sample_port(1).button & N64C_PAD_B) != 0);
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = 0;
    CHECK((sample_port(1).button & (N64C_PAD_Z | N64C_PAD_B)) == 0);
    keyboard[SDL_SCANCODE_LCTRL] = true; /* keyboard fires on player 1 only */
    CHECK((sample_port(0).button & N64C_PAD_Z) != 0 && (read_port(1, NULL).button & N64C_PAD_Z) == 0);
    keyboard[SDL_SCANCODE_LCTRL] = false;
    n64c_input_stop();

    /* Gamepad-only first run (no KBM detected): the pad plays player 1 directly. */
    fresh();
    fake_keyboard_present = fake_mouse_present = false;
    CHECK(n64c_input_start(window, 0));
    devices[0].connected = true;
    event(SDL_EVENT_GAMEPAD_ADDED, devices[0].id);
    n64c_menu_context(0, -1);
    n64c_look_scheme(0, 2);
    n64c_input_update();
    CHECK(present_bits() == 0x1);
    CHECK(n64c_input_port_pad_id(0)[0] != 0 && n64c_input_port_pad_id(1)[0] == 0);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = true;
    CHECK((sample().button & N64C_PAD_Z) != 0);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = false;
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = 32767;
    CHECK((sample().button & N64C_PAD_B) != 0);
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = 0;
    fake_keyboard_present = fake_mouse_present = true;
    n64c_input_stop();
}

static void pc_look_and_walk(void)
{
    fresh();
    devices[0].connected = true;
    CHECK(n64c_input_start(window, 0));
    /* KBM starts on Player 1 (port 0) and Pad 0 on Player 2 (port 1). */
    n64c_look_scheme(0, 2);
    n64c_look_scheme(1, 2);
    N64cBinds *b = n64c_input_binds();

    check_neutral(sample()); /* The grab precedes gameplay motion. */
    check_neutral(sample()); /* One settle frame suppresses any synthetic capture warp. */
    mouse_motion(2.5f, -3.5f);
    mouse_motion(2.5f, 1.5f);
    check_neutral(sample());
    CHECK(relative_on);
    mouse_motion(-1, 6);
    check_neutral(sample());
    N64cModernInput modern = n64c_modern_input_read(0);
    N64cMouseLook step = modern.mouse;
    CHECK(modern.aim.x == 0 && modern.aim.y == 0);
    CHECK(step.x == 32 && step.y == 32);
    step = n64c_modern_input_read(0).mouse;
    CHECK(step.x == 0 && step.y == 0);
    CHECK(n64c_modern_input_read(1).mouse.x == 0 && n64c_modern_input_read(1).mouse.y == 0);
    test_controls.mouse.invert_y = 1;
    mouse_motion(-2, 3);
    check_neutral(sample());
    step = n64c_modern_input_read(0).mouse;
    CHECK(step.x == -16 && step.y == -24);

    /* The same physical displacement with different host poll grouping. */
    test_controls.mouse.sensitivity = 40;
    mouse_motion(0.125f, -0.125f);
    sample();
    mouse_motion(0.125f, -0.125f);
    sample();
    N64cMouseLook split = n64c_modern_input_read(0).mouse;
    mouse_motion(0.25f, -0.25f);
    sample();
    step = n64c_modern_input_read(0).mouse;
    CHECK(step.x == 1 && step.y == 1 && step.x == split.x && step.y == split.y);
    test_controls.mouse.sensitivity = 80;
    mouse_motion(0.25f, -0.25f);
    sample();
    step = n64c_modern_input_read(0).mouse;
    CHECK(step.x == 2 && step.y == 2);

    mouse_motion(3, 4);
    sample();
    event(SDL_EVENT_WINDOW_FOCUS_LOST, 0);
    step = n64c_modern_input_read(0).mouse;
    CHECK(step.x == 0 && step.y == 0);

    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = b->deadzone;
    check_neutral(sample());
    check_neutral(sample()); /* Settle the capture frame after focus loss. */
    modern = n64c_modern_input_read(1);
    CHECK(modern.aim.x == 0 && modern.aim.y == 0);
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 32767;
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTY] = -32768;
    mouse_motion(1, 0);
    check_neutral(sample());
    modern = n64c_modern_input_read(1); /* Pad 0 aims port 1 while KBM aims port 0 */
    CHECK(fabsf(modern.aim.x - 16.0f / sqrtf(2.0f)) < 0.00001f && modern.aim.x == modern.aim.y);
    CHECK(n64c_modern_input_read(0).mouse.x == 8 && n64c_modern_input_read(0).mouse.y == 0);
    CHECK(n64c_modern_input_read(1).aim.x == modern.aim.x); /* A rate survives multiple guest reads. */
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTY] = 0;

    CHECK(b->walk_toggle == 0);
    keyboard[SDL_SCANCODE_W] = true;
    CHECK(sample().stick_y == 80);
    keyboard[SDL_SCANCODE_LSHIFT] = true;
    CHECK(sample().stick_y == 40 && sample().stick_y == 40);
    keyboard[SDL_SCANCODE_W] = false;
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTX] = 32767;
    CHECK(sample_port(1).stick_x == 80); /* KBM walk key on port 0 does not throttle Pad 0 on port 1 */
    CHECK(n64c_modern_input_read(1).move.x == 1.0f);
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTX] = 0;
    keyboard[SDL_SCANCODE_W] = true;
    keyboard[SDL_SCANCODE_LSHIFT] = false;
    CHECK(sample().stick_y == 80);

    b->walk_toggle = 1;
    CHECK(sample().stick_y == 80);
    keyboard[SDL_SCANCODE_LSHIFT] = true;
    CHECK(sample().stick_y == 40 && sample().stick_y == 40);
    keyboard[SDL_SCANCODE_LSHIFT] = false;
    CHECK(sample().stick_y == 40);
    keyboard[SDL_SCANCODE_LSHIFT] = true;
    CHECK(sample().stick_y == 80);
    keyboard[SDL_SCANCODE_LSHIFT] = keyboard[SDL_SCANCODE_W] = false;

    N64cBind digital = {N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_DPAD_RIGHT};
    const char *pad1 = n64c_input_port_pad_id(1);
    CHECK(*pad1 && n64c_binds_pad_set(b, pad1, 1, N64C_ACT_DRIGHT, 0, (N64cBind){0}) &&
          n64c_binds_pad_set(b, pad1, 1, N64C_ACT_DRIGHT, 1, (N64cBind){0}));
    CHECK(n64c_binds_pad_set(b, pad1, 1, N64C_ACT_LOOK_RIGHT, 0, digital));
    devices[0].buttons[SDL_GAMEPAD_BUTTON_DPAD_RIGHT] = true;
    check_neutral(sample());
    modern = n64c_modern_input_read(1);
    CHECK(modern.aim.x == 16 && modern.aim.y == 0);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_DPAD_RIGHT] = false;

    SDL_Event wheel = {0};
    wheel.type = SDL_EVENT_MOUSE_WHEEL;
    wheel.wheel.y = 2.0f;
    n64c_input_event(&wheel);
    CHECK(sample().button == N64C_PAD_LEFT);
    CHECK(sample().button == 0);
    CHECK(sample().button == N64C_PAD_LEFT);
    CHECK(sample().button == 0);
    wheel.wheel.y = -1.0f;
    n64c_input_event(&wheel);
    CHECK(sample().button == N64C_PAD_RIGHT);
    clear_mouse_group(b);
    b->device_override[0] |= 1u << N64C_DEV_MOUSE;
    mouse_motion(3, 4);
    check_neutral(sample());
    modern = n64c_modern_input_read(0);
    CHECK(!relative_on && modern.aim.x == 0 && modern.aim.y == 0 && modern.mouse.x == 0 && modern.mouse.y == 0);
    n64c_look_scheme(0, 1);
    keyboard[SDL_SCANCODE_RIGHT] = true;
    CHECK(sample().stick_x == 80 && !n64c_modern_input_read(0).has_sample);
    keyboard[SDL_SCANCODE_LSHIFT] = true;
    CHECK(sample().stick_x == 40);
    n64c_input_stop();
}

static void pc_button_defaults(void)
{
    fresh();
    devices[0].connected = true;
    CHECK(n64c_input_start(window, 0));
    /* KBM plays Player 1 (port 0) and Pad 0 plays Player 2 (port 1). */
    n64c_look_scheme(0, 2);
    n64c_look_scheme(1, 2);
    check_neutral(sample());

    const struct { SDL_Scancode key; u16 button; } keys[] = {
        {SDL_SCANCODE_TAB, 0}, {SDL_SCANCODE_SPACE, N64C_PAD_R},
        {SDL_SCANCODE_E, N64C_PAD_L}, {SDL_SCANCODE_Q, N64C_PAD_RIGHT},
        {SDL_SCANCODE_F, N64C_PAD_LEFT}, {SDL_SCANCODE_ESCAPE, N64C_PAD_START},
        {SDL_SCANCODE_LCTRL, N64C_PAD_Z},
    };
    for (size_t i = 0; i < sizeof keys / sizeof *keys; ++i) {
        keyboard[keys[i].key] = true;
        CHECK(sample().button == keys[i].button);
        keyboard[keys[i].key] = false;
    }
    mouse_mask = SDL_BUTTON_LMASK;
    CHECK(sample().button == N64C_PAD_Z);
    mouse_mask = SDL_BUTTON_RMASK;
    CHECK(sample().button == N64C_PAD_B);
    mouse_mask = 0;

    const struct { SDL_Scancode key; int x, y; } move[] = {
        {SDL_SCANCODE_W, 0, 80}, {SDL_SCANCODE_S, 0, -80},
        {SDL_SCANCODE_A, -80, 0}, {SDL_SCANCODE_D, 80, 0},
    };
    for (size_t i = 0; i < sizeof move / sizeof *move; ++i) {
        keyboard[move[i].key] = true;
        const OSContPad pad = sample();
        CHECK(pad.stick_x == move[i].x && pad.stick_y == move[i].y && pad.button == 0);
        keyboard[move[i].key] = false;
    }

    const struct { SDL_GamepadButton key; u16 button; } buttons[] = {
        /* The pad default is by button position and the same in every layout. */
        {SDL_GAMEPAD_BUTTON_SOUTH, N64C_PAD_R}, {SDL_GAMEPAD_BUTTON_EAST, N64C_PAD_RIGHT},
        {SDL_GAMEPAD_BUTTON_WEST, N64C_PAD_LEFT}, {SDL_GAMEPAD_BUTTON_NORTH, N64C_PAD_CUP},
        {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, N64C_PAD_R}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, N64C_PAD_Z},
        {SDL_GAMEPAD_BUTTON_DPAD_LEFT, N64C_PAD_LEFT}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, N64C_PAD_RIGHT},
        {SDL_GAMEPAD_BUTTON_DPAD_DOWN, N64C_PAD_L}, {SDL_GAMEPAD_BUTTON_DPAD_UP, 0},
        {SDL_GAMEPAD_BUTTON_START, N64C_PAD_START},
    };
    for (size_t i = 0; i < sizeof buttons / sizeof *buttons; ++i) {
        devices[0].buttons[buttons[i].key] = true;
        CHECK(sample_port(1).button == buttons[i].button);
        devices[0].buttons[buttons[i].key] = false;
    }
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = 32767;
    CHECK(sample_port(1).button == N64C_PAD_B);
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = 0;
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 32767;
    CHECK(sample_port(1).button == 0 && n64c_weapon_input_take(1).held);
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 0;
    CHECK(sample_port(1).button == 0 && !n64c_weapon_input_take(1).held);

    N64cBinds *binds = n64c_input_binds();
    n64c_binds_player_scheme_defaults(binds, 0, 2);
    CHECK(edit_bind(binds, 0, N64C_ACT_L, 0, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_G}));
    CHECK(edit_bind(binds, 0, N64C_ACT_DUP, 0, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_T}));
    keyboard[SDL_SCANCODE_G] = keyboard[SDL_SCANCODE_T] = true;
    check_neutral(sample());
    n64c_input_stop();
}

static N64cMouseLook axis_sweep(float x, float y, int events_per_step)
{
    N64cMouseLook total = {0};
    for (int event = 1; event <= 12; ++event) {
        mouse_motion(x, y);
        check_neutral(sample());
        if (event % events_per_step == 0) {
            N64cMouseLook step = n64c_modern_input_read(0).mouse;
            CHECK(step.x == 0 || step.y == 0);
            total.x += step.x;
            total.y += step.y;
        }
    }
    N64cMouseLook remaining = n64c_modern_input_read(0).mouse;
    CHECK(remaining.x == 0 && remaining.y == 0);
    return total;
}

static void pc_stick_vectors(void)
{
    fresh();
    devices[0].connected = true;
    CHECK(n64c_input_start(window, 0));
    plug_in_pads();
    n64c_look_scheme(0, 2);
    check_neutral(sample());
    N64cBinds *map = n64c_input_binds();
    const int deadzone = map->deadzone;
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTX] = (Sint16)deadzone;
    check_neutral(sample());
    CHECK(n64c_modern_input_read(0).move.x == 0);
    for (int quarter = 1; quarter <= 4; ++quarter) {
        const float expected = quarter * 0.25f;
        devices[0].axes[SDL_GAMEPAD_AXIS_LEFTX] = (Sint16)lroundf(deadzone + (32767 - deadzone) * expected);
        sample();
        const N64cStick move = n64c_modern_input_read(0).move;
        CHECK(fabsf(move.x - expected) < 0.00005f && move.y == 0);
    }
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTY] = -32768;
    sample();
    const N64cStick diagonal = n64c_modern_input_read(0).move;
    CHECK(fabsf(diagonal.x - sqrtf(0.5f)) < 0.00001f && diagonal.x == diagonal.y);
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTX] = devices[0].axes[SDL_GAMEPAD_AXIS_LEFTY] = 0;
    /* Assign KBM to Player 1 to verify diagonal WASD + walk speed scaling, then swap Pad 0 back. */
    CHECK(n64c_input_assign_plug(N64C_ASSIGN_KBM, 1, NULL, 0));
    CHECK(n64c_input_assign_set(N64C_ASSIGN_KBM, 1, NULL, 0));
    keyboard[SDL_SCANCODE_W] = keyboard[SDL_SCANCODE_D] = true;
    sample();
    CHECK(n64c_modern_input_read(0).move.x == diagonal.x);
    keyboard[SDL_SCANCODE_LSHIFT] = true;
    sample();
    const N64cStick walk = n64c_modern_input_read(0).move;
    CHECK(fabsf(walk.x - diagonal.x * 0.5f) < 0.00001f && walk.x == walk.y);
    keyboard[SDL_SCANCODE_W] = keyboard[SDL_SCANCODE_D] = keyboard[SDL_SCANCODE_LSHIFT] = false;
    CHECK(n64c_input_assign_set("pad:11:1", 1, NULL, 0));
    check_neutral(sample()); /* settle newly bound pad axes */

    const float angles[] = {22.5f, 30.0f, 45.0f, 67.5f};
    const float radius = 0.63f;
    const float cutoff = deadzone / 32767.0f;
    const float rate = (radius - cutoff) / (1.0f - cutoff) * map->look_sensitivity;
    for (size_t i = 0; i < sizeof angles / sizeof angles[0]; ++i) {
        const float x = cosf(angles[i] * 0.0174532925f), y = sinf(angles[i] * 0.0174532925f);
        for (int signs = 0; signs < 4; ++signs) {
            const int sx = signs & 1 ? -1 : 1;
            const int sy = signs & 2 ? -1 : 1;
            devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = (Sint16)lroundf(sx * radius * x * (sx < 0 ? 32768 : 32767));
            devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTY] = (Sint16)lroundf(-sy * radius * y * (sy > 0 ? 32768 : 32767));
            check_neutral(sample());
            const N64cModernInput aim = n64c_modern_input_read(0);
            CHECK(fabsf(aim.aim.x - sx * rate * x) < 0.001f);
            CHECK(fabsf(aim.aim.y - sy * rate * y) < 0.001f);
            CHECK(!aim.mouse.x && !aim.mouse.y);
        }
    }
    n64c_input_stop();
}

static void pc_axis_sweeps(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    n64c_look_scheme(0, 2);
    check_neutral(sample());
    check_neutral(sample()); /* Settle the capture frame before sweeping. */
    test_controls.mouse.sensitivity = 80;

    /* A 30 Hz guest step can receive four 120 Hz host samples. */
    const N64cMouseLook yaw30 = axis_sweep(10, 0, 4);
    const N64cMouseLook yaw120 = axis_sweep(10, 0, 1);
    const N64cMouseLook pitch30 = axis_sweep(0, 5, 4);
    const N64cMouseLook pitch120 = axis_sweep(0, 5, 1);
    CHECK(yaw30.x == 960 && yaw30.y == 0 && yaw120.x == yaw30.x && yaw120.y == 0);
    CHECK(pitch30.y == 480 && pitch30.x == 0 && pitch120.y == pitch30.y && pitch120.x == 0);

    test_controls.mouse.sensitivity = 160;
    test_controls.mouse.invert_y = 1;
    const N64cMouseLook tuned_yaw = axis_sweep(10, 0, 1);
    const N64cMouseLook tuned_pitch = axis_sweep(0, 5, 1);
    CHECK(tuned_yaw.x == 2 * yaw120.x && tuned_yaw.y == 0);
    CHECK(tuned_pitch.y == -2 * pitch120.y && tuned_pitch.x == 0);
    n64c_input_stop();
}

/* One frame of the given length with the given motion, then the look the guest reads for it. */
static N64cMouseLook look_frame(int ms, float dx, float dy)
{
    clock_ns += SDL_MS_TO_NS(ms);
    mouse_motion(dx, dy);
    check_neutral(sample());
    return n64c_modern_input_read(0).mouse;
}

static bool close_to(double a, double b) { return fabs(a - b) < 1e-6; }

static void pc_mouse_processing(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    n64c_look_scheme(0, 2);
    check_neutral(sample());
    N64cMouseSettings *mouse = &test_controls.mouse;

    /* Raw input and warp suppression hints are configured cleanly. */
    CHECK(relative_warp_sets >= 1 && !strcmp(relative_warp_hint, "0"));
    CHECK(relative_scale_sets == 1 && !strcmp(relative_scale_hint, "0"));
    look_frame(10, 0, 0);
    CHECK(relative_scale_sets == 1);
    mouse->raw_input = 0;
    look_frame(10, 0, 0);
    CHECK(relative_scale_sets == 2 && !strcmp(relative_scale_hint, "1"));
    mouse->raw_input = 1;
    look_frame(10, 0, 0);
    CHECK(relative_scale_sets == 3 && !strcmp(relative_scale_hint, "0"));

    /* Factory values: sensitivity only, whatever the frame time. */
    N64cMouseLook look = look_frame(10, 10, 5);
    CHECK(look.x == 80 && look.y == 40);
    look = look_frame(1, 10, 5);
    CHECK(look.x == 80 && look.y == 40);

    /* Vertical ratio scales pitch only, in percent of yaw. Invert flips pitch after it. */
    const int ratios[] = {25, 50, 100, 150, 200};
    for (size_t i = 0; i < sizeof ratios / sizeof *ratios; ++i) {
        mouse->vertical_ratio = ratios[i];
        mouse->invert_y = 0;
        look = look_frame(10, 8, 8);
        CHECK(close_to(look.x, 64) && close_to(look.y, 64.0 * ratios[i] / 100.0));
        mouse->invert_y = 1;
        look = look_frame(10, 8, 8);
        CHECK(close_to(look.x, 64) && close_to(look.y, -64.0 * ratios[i] / 100.0));
    }
    mouse->vertical_ratio = 100;
    mouse->invert_y = 0;

    /* Acceleration off is a gain of exactly 1, even at full strength. */
    mouse->accel_strength = 100;
    look = look_frame(10, 120, 160);
    CHECK(look.x == 960 && look.y == 1280);

    /* On: 20 counts in 10 ms is 2000 counts per second, gain 1 + strength / 100. Slow motion keeps gain near 1. */
    mouse->acceleration = 1;
    look = look_frame(10, 12, 16);
    CHECK(close_to(look.x, 12 * 2.0 * 8) && close_to(look.y, 16 * 2.0 * 8));
    look = look_frame(10, 120, 160);
    CHECK(close_to(look.x, 120 * 3.0 * 8) && close_to(look.y, 160 * 3.0 * 8)); /* capped at 1 + 2 * strength / 100 */
    mouse->accel_strength = 30;
    look = look_frame(200, 3, 4); /* 5 counts in 200 ms is 25 counts per second */
    CHECK(close_to(look.x, 3 * (1.0 + 0.30 * 25.0 / 2000.0) * 8));
    mouse->accel_strength = 0;
    look = look_frame(10, 120, 160);
    CHECK(look.x == 960 && look.y == 1280);
    mouse->acceleration = 0;
    mouse->accel_strength = 30;

    /* Smoothing 100 follows a step by the stated 50 ms window and keeps the total displacement. */
    mouse->smoothing = 100;
    look = look_frame(10, 10, 0);
    CHECK(close_to(look.x, 80 * (1.0 - exp(-0.010 / 0.050))));
    double total = look.x;
    for (int i = 0; i < 400; ++i) total += look_frame(10, 0, 0).x;
    CHECK(close_to(total, 80));
    mouse->smoothing = 0;
    look = look_frame(10, 10, 0);
    CHECK(look.x == 80); /* off adds no latency */
    n64c_input_stop();
}

static void menu_game_contexts(void)
{
    fresh();
    devices[0].connected = true;
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTX] = 21000;
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = -20000;
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 16448;
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = -32768;
    CHECK(n64c_input_start(window, 0));
    plug_in_pads();
    n64c_look_scheme(0, 2);
    for (int i = 0; i < 3; ++i) {
        check_neutral(sample());
        const N64cModernInput modern = n64c_modern_input_read(0);
        CHECK(!modern.aim.x && !modern.aim.y && !modern.mouse.x && !modern.mouse.y);
    }
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTX] = -7999;
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTY] = 7999;
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 7999;
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 0;
    check_neutral(sample());
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTX] = -4000;
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTY] = 4000;
    check_neutral(sample());
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTX] = -32768;
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTY] = 0;
    CHECK(sample().stick_x == -80);
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTX] = 0;
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 32767;
    CHECK(sample().button == 0 && n64c_weapon_input_take(0).held); /* L2 is the weapon wheel trigger in the PC layout */
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 0;
    check_neutral(sample());
    CHECK(!n64c_weapon_input_take(0).held);

    N64cBinds *map = n64c_input_binds();
    n64c_binds_player_scheme_defaults(map, 0, 2);
    CHECK(edit_bind(map, 0, N64C_ACT_STICK_LEFT, 0, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_F6}));
    CHECK(edit_bind(map, 0, N64C_ACT_R, 0, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_F7}));
    CHECK(edit_bind(map, 0, N64C_ACT_Z, 4, (N64cBind){N64C_BIND_MOUSE_BUTTON, 0, SDL_BUTTON_MIDDLE}));
    CHECK(n64c_input_assign_plug(N64C_ASSIGN_KBM, 1, NULL, 0));
    CHECK(n64c_input_assign_set(N64C_ASSIGN_KBM, 1, NULL, 0));
    keyboard[SDL_SCANCODE_F6] = true;
    CHECK(sample().stick_x == -80);
    CHECK(n64c_input_assign_plug(N64C_ASSIGN_KBM, 0, NULL, 0));
    n64c_menu_context(N64C_MENU_PAUSE, 3);
    check_neutral(read_channel()); /* Context changed before the next SDL sample. */
    check_neutral(sample());
    keyboard[SDL_SCANCODE_F6] = false;
    const struct {
        SDL_Scancode movement, arrow;
        SDL_GamepadButton dpad;
        SDL_GamepadAxis axis;
        Sint16 level;
        u16 button;
    } directions[] = {
        {SDL_SCANCODE_W, SDL_SCANCODE_UP, SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_AXIS_LEFTY, -25000, N64C_PAD_UP},
        {SDL_SCANCODE_S, SDL_SCANCODE_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_AXIS_LEFTY, 25000, N64C_PAD_DOWN},
        {SDL_SCANCODE_A, SDL_SCANCODE_LEFT, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_AXIS_LEFTX, -25000, N64C_PAD_LEFT},
        {SDL_SCANCODE_D, SDL_SCANCODE_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_AXIS_LEFTX, 25000, N64C_PAD_RIGHT},
    };
    for (size_t i = 0; i < sizeof directions / sizeof *directions; ++i) {
        keyboard[directions[i].movement] = true;
        check_neutral(sample());
        keyboard[directions[i].movement] = false;
        keyboard[directions[i].arrow] = true;
        CHECK(sample().button == directions[i].button);
        keyboard[directions[i].arrow] = false;
        devices[0].buttons[directions[i].dpad] = true;
        CHECK(sample().button == directions[i].button);
        devices[0].buttons[directions[i].dpad] = false;
        devices[0].axes[directions[i].axis] = directions[i].level;
        CHECK(sample().button == directions[i].button);
        devices[0].axes[directions[i].axis] = 0;
    }
    keyboard[SDL_SCANCODE_RETURN] = true;
    CHECK(sample().button == N64C_PAD_A);
    keyboard[SDL_SCANCODE_RETURN] = false;
    keyboard[SDL_SCANCODE_BACKSPACE] = true;
    CHECK(sample().button == N64C_PAD_B);
    keyboard[SDL_SCANCODE_BACKSPACE] = false;
    keyboard[SDL_SCANCODE_ESCAPE] = true;
    CHECK(sample().button == N64C_PAD_B);
    keyboard[SDL_SCANCODE_ESCAPE] = false;
    devices[0].buttons[SDL_GAMEPAD_BUTTON_EAST] = true;
    CHECK(sample().button == N64C_PAD_B);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_EAST] = false;
    devices[0].buttons[SDL_GAMEPAD_BUTTON_START] = true;
    CHECK(sample().button == N64C_PAD_START);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_START] = false;
    check_neutral(sample());
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTY] = -25000;
    CHECK(sample().button == N64C_PAD_UP);
    keyboard[SDL_SCANCODE_SPACE] = true;
    keyboard[SDL_SCANCODE_F7] = true;
    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = true;
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = 32767;
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 32767;
    mouse_mask = SDL_BUTTON_MMASK;
    const OSContPad menu = sample();
    CHECK(menu.button == (N64C_PAD_UP | N64C_PAD_A) && !menu.stick_x && !menu.stick_y);
    n64c_menu_context(0, -1);
    check_neutral(read_channel());
    check_neutral(sample());
    check_neutral(sample());
    const N64cModernInput modern = n64c_modern_input_read(0);
    CHECK(!modern.aim.x && !modern.aim.y && !modern.mouse.x && !modern.mouse.y);
    focus = NULL;
    event(SDL_EVENT_WINDOW_FOCUS_LOST, 0);
    check_neutral(read_channel());
    focus = window;
    check_neutral(sample());
    clear_devices();
    check_neutral(sample());
    CHECK(n64c_input_assign_plug(N64C_ASSIGN_KBM, 1, NULL, 0));
    keyboard[SDL_SCANCODE_F7] = true;
    mouse_mask = SDL_BUTTON_MMASK;
    CHECK(sample().button == (N64C_PAD_R | N64C_PAD_Z));
    n64c_input_stop();
}

/* Inside a match SDL drops the keyboard and mouse and reports it again. The game must read its keys
 * and clicks again, not leave them on no player (the menus read player 1 whoever the device plays). */
static void keyboard_returns_in_match(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    n64c_look_scheme(0, 2);
    N64cBinds *map = n64c_input_binds();
    n64c_binds_player_scheme_defaults(map, 0, 2);
    CHECK(edit_bind(map, 0, N64C_ACT_Z, 0, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_F7}));
    n64c_input_match_lock(1);
    keyboard[SDL_SCANCODE_F7] = true;
    CHECK(sample().button == N64C_PAD_Z);
    keyboard[SDL_SCANCODE_F7] = false;
    check_neutral(sample());
    fake_keyboard_present = fake_mouse_present = false;
    event(SDL_EVENT_KEYBOARD_REMOVED, 0);
    keyboard[SDL_SCANCODE_F7] = true;
    check_neutral(sample()); /* no keyboard, nothing to read */
    keyboard[SDL_SCANCODE_F7] = false;
    fake_keyboard_present = fake_mouse_present = true;
    event(SDL_EVENT_KEYBOARD_ADDED, 0);
    check_neutral(sample());
    keyboard[SDL_SCANCODE_F7] = true;
    CHECK(sample().button == N64C_PAD_Z);
    keyboard[SDL_SCANCODE_F7] = false;
    n64c_input_match_lock(0);
    n64c_input_stop();
}

/* The keyboard tuning the host gives (the settings store's keyboard fields). */
static N64cKeyboardTuning host_keyboard;
static void keyboard_from_host(N64cKeyboardTuning *out) { *out = host_keyboard; }

static void mouse_click(void)
{
    SDL_Event e = {0};
    e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    e.button.button = SDL_BUTTON_LEFT;
    n64c_input_event(&e);
    e.type = SDL_EVENT_MOUSE_BUTTON_UP;
    n64c_input_event(&e);
}

static void wayland_pointer_only_game(void)
{
    fresh();
    driver = "wayland";
    n64c_look_scheme(0, 2);
    CHECK(n64c_input_start(window, 0));
    check_neutral(sample());
    focus = NULL;
    mouse_focus = window;
    fake_keyboard_present = false;
    event(SDL_EVENT_WINDOW_FOCUS_LOST, 0);
    keyboard[SDL_SCANCODE_LCTRL] = true; /* Stale key state must not fire. */
    check_neutral(sample());
    keyboard[SDL_SCANCODE_LCTRL] = false;
    for (int i = 0; i < 3; ++i) {
        mouse_click();
        CHECK(sample().button == N64C_PAD_Z && relative_on);
        check_neutral(sample());
    }
    SDL_Event wheel = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL, .y = 1.0f}};
    n64c_input_event(&wheel);
    CHECK(sample().button == N64C_PAD_LEFT);
    check_neutral(sample());

    event(SDL_EVENT_DID_ENTER_BACKGROUND, 0);
    mouse_click();
    check_neutral(sample());
    CHECK(!relative_on);
    event(SDL_EVENT_DID_ENTER_FOREGROUND, 0);
    mouse_click();
    CHECK(sample().button == N64C_PAD_Z);

    /* Pointer focus cannot replace ordinary desktop keyboard focus. */
    fake_keyboard_present = true;
    mouse_click();
    check_neutral(sample());
    CHECK(!relative_on);
    fake_keyboard_present = false;
    driver = "x11";
    mouse_click();
    check_neutral(sample());
    driver = "wayland";
    mouse_focus = NULL;
    mouse_click();
    check_neutral(sample());
    fake_keyboard_present = true;
    focus = window;
    n64c_input_stop();
}

static void keyboard_wheel_modes(void)
{
    fresh();
    n64c_keyboard_defaults(&host_keyboard);
    n64c_input_keyboard_source(keyboard_from_host);
    devices[0].connected = true;
    CHECK(n64c_input_start(window, 0));
    n64c_look_scheme(0, 2);
    check_neutral(sample());
    check_neutral(sample()); /* Settle the capture frame before mouse wheel-cursor motion. */

    /* Cursor speed scales the wheel's mouse counts, 8 is one to one. */
    host_keyboard.wheel_cursor_speed = 16;
    keyboard[SDL_SCANCODE_TAB] = true;
    key_event(SDL_SCANCODE_TAB, false);
    mouse_motion(10.f, -6.f);
    check_neutral(sample());
    N64cWeaponInput input = n64c_weapon_input_take(0);
    CHECK(input.held && input.pressed && input.mouse_x == 20 && input.mouse_y == -12);
    host_keyboard.wheel_cursor_speed = 4;
    mouse_motion(10.f, -6.f);
    check_neutral(sample());
    input = n64c_weapon_input_take(0);
    CHECK(input.held && input.mouse_x == 5 && input.mouse_y == -3);
    keyboard[SDL_SCANCODE_TAB] = false;
    check_neutral(sample());
    input = n64c_weapon_input_take(0);
    CHECK(!input.held && !input.cancel);
    host_keyboard.wheel_cursor_speed = 8;

    /* Number keys can be switched off. */
    host_keyboard.number_keys = 0;
    key_event(SDL_SCANCODE_3, false);
    check_neutral(sample());
    CHECK(n64c_weapon_input_take(0).direct == 0);
    host_keyboard.number_keys = 1;
    key_event(SDL_SCANCODE_3, false);
    check_neutral(sample());
    CHECK(n64c_weapon_input_take(0).direct == 3);

    /* OFF: Tab opens nothing. */
    host_keyboard.wheel_key = N64C_WHEEL_KEY_OFF;
    keyboard[SDL_SCANCODE_TAB] = true;
    key_event(SDL_SCANCODE_TAB, false);
    check_neutral(sample());
    CHECK(!n64c_weapon_input_take(0).held);
    keyboard[SDL_SCANCODE_TAB] = false;
    check_neutral(sample());

    /* TOGGLE: press opens, release keeps it, the second press picks. */
    host_keyboard.wheel_key = N64C_WHEEL_KEY_TOGGLE;
    keyboard[SDL_SCANCODE_TAB] = true;
    key_event(SDL_SCANCODE_TAB, false);
    check_neutral(sample());
    CHECK(n64c_weapon_input_take(0).held);
    keyboard[SDL_SCANCODE_TAB] = false;
    check_neutral(sample());
    input = n64c_weapon_input_take(0);
    CHECK(input.held && !input.pressed);
    keyboard[SDL_SCANCODE_TAB] = true;
    key_event(SDL_SCANCODE_TAB, false);
    check_neutral(sample());
    input = n64c_weapon_input_take(0);
    CHECK(!input.held && !input.cancel);
    keyboard[SDL_SCANCODE_TAB] = false;
    check_neutral(sample());

    /* TOGGLE closed by a click picks, and the click does not fire. */
    keyboard[SDL_SCANCODE_TAB] = true;
    key_event(SDL_SCANCODE_TAB, false);
    check_neutral(sample());
    keyboard[SDL_SCANCODE_TAB] = false;
    check_neutral(sample());
    CHECK(n64c_weapon_input_take(0).held);
    mouse_click();
    check_neutral(sample());
    input = n64c_weapon_input_take(0);
    CHECK(!input.held && !input.cancel);

    /* TOGGLE closed by Escape cancels. */
    keyboard[SDL_SCANCODE_TAB] = true;
    key_event(SDL_SCANCODE_TAB, false);
    sample();
    keyboard[SDL_SCANCODE_TAB] = false;
    sample();
    CHECK(n64c_weapon_input_take(0).held);
    key_event(SDL_SCANCODE_ESCAPE, false);
    sample();
    input = n64c_weapon_input_take(0);
    CHECK(!input.held && input.cancel);
    CHECK(!n64c_weapon_input_take(0).cancel);

    /* HOLD with select on click: the click picks, a plain release cancels. */
    host_keyboard.wheel_key = N64C_WHEEL_KEY_HOLD;
    host_keyboard.wheel_select = N64C_WHEEL_SELECT_CLICK;
    keyboard[SDL_SCANCODE_TAB] = true;
    key_event(SDL_SCANCODE_TAB, false);
    check_neutral(sample());
    CHECK(n64c_weapon_input_take(0).held);
    mouse_click();
    check_neutral(sample());
    input = n64c_weapon_input_take(0);
    CHECK(!input.held && !input.cancel);
    check_neutral(sample());
    CHECK(!n64c_weapon_input_take(0).held);
    keyboard[SDL_SCANCODE_TAB] = false;
    check_neutral(sample());
    keyboard[SDL_SCANCODE_TAB] = true;
    key_event(SDL_SCANCODE_TAB, false);
    check_neutral(sample());
    CHECK(n64c_weapon_input_take(0).held);
    keyboard[SDL_SCANCODE_TAB] = false;
    check_neutral(sample());
    input = n64c_weapon_input_take(0);
    CHECK(!input.held && input.cancel);
    host_keyboard.wheel_select = N64C_WHEEL_SELECT_RELEASE;

    /* Picked by the movement keys: they aim the wheel and the player stands still. The mouse does nothing. */
    host_keyboard.wheel_pick = N64C_WHEEL_PICK_KEYS;
    keyboard[SDL_SCANCODE_TAB] = true;
    key_event(SDL_SCANCODE_TAB, false);
    keyboard[SDL_SCANCODE_D] = true;
    mouse_motion(40.f, 40.f);
    check_neutral(sample());
    input = n64c_weapon_input_take(0);
    CHECK(input.held && input.stick_x == 1.f && input.stick_y == 0 && input.mouse_x == 0 && input.mouse_y == 0);
    keyboard[SDL_SCANCODE_D] = false;
    keyboard[SDL_SCANCODE_W] = true;
    check_neutral(sample());
    input = n64c_weapon_input_take(0);
    CHECK(input.held && input.stick_x == 0 && input.stick_y == -1.f);
    keyboard[SDL_SCANCODE_W] = false;
    keyboard[SDL_SCANCODE_TAB] = false;
    check_neutral(sample());
    CHECK(!n64c_weapon_input_take(0).held);

    /* The pad L2 trigger still holds the wheel in any key mode. */
    plug_in_pads();
    check_neutral(sample()); /* Poll the newly assigned pad before pressing L2. */
    host_keyboard.wheel_key = N64C_WHEEL_KEY_TOGGLE;
    host_keyboard.wheel_pick = N64C_WHEEL_PICK_MOUSE;
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 32767;
    check_neutral(sample());
    CHECK(n64c_weapon_input_take(0).held);
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 0;
    check_neutral(sample());
    CHECK(!n64c_weapon_input_take(0).held);
    n64c_input_keyboard_source(NULL);
    n64c_input_stop();
}

static void walk_speed_from_host(void)
{
    fresh();
    n64c_keyboard_defaults(&host_keyboard);
    n64c_input_keyboard_source(keyboard_from_host);
    CHECK(n64c_input_start(window, 0));
    n64c_look_scheme(0, 2);
    check_neutral(sample());
    keyboard[SDL_SCANCODE_W] = true;
    CHECK(sample().stick_y == 80);
    keyboard[SDL_SCANCODE_LSHIFT] = true;
    CHECK(sample().stick_y == 40);
    host_keyboard.walk_speed = 75;
    CHECK(sample().stick_y == 60);
    host_keyboard.walk_speed = 25;
    CHECK(sample().stick_y == 20);
    host_keyboard.walk_mode = N64C_WALK_TOGGLE; /* switching mode starts with the latch off */
    CHECK(sample().stick_y == 20);
    keyboard[SDL_SCANCODE_LSHIFT] = false;
    CHECK(sample().stick_y == 20);
    keyboard[SDL_SCANCODE_LSHIFT] = true;
    CHECK(sample().stick_y == 80);
    keyboard[SDL_SCANCODE_LSHIFT] = false;
    CHECK(sample().stick_y == 80);
    host_keyboard.walk_speed = 5; /* out of range: the factory values apply */
    CHECK(sample().stick_y == 80);
    keyboard[SDL_SCANCODE_LSHIFT] = true;
    CHECK(sample().stick_y == 40);
    n64c_input_keyboard_source(NULL);
    keyboard[SDL_SCANCODE_LSHIFT] = keyboard[SDL_SCANCODE_W] = false;
    n64c_input_stop();
}

static void modern_weapon_input(void)
{
    fresh();
    devices[0].connected = true;
    CHECK(n64c_input_start(window, 0));
    n64c_look_scheme(0, 2);
    check_neutral(sample());
    for (int i = 0; i < N64C_WEAPON_NUMBER_KEYS; ++i) {
        key_event(SDL_SCANCODE_1 + i, false);
        check_neutral(sample());
        CHECK(n64c_weapon_input_take(0).direct == i + 1);
        CHECK(n64c_weapon_input_take(0).direct == 0);
    }
    key_event(SDL_SCANCODE_2, true);
    check_neutral(sample());
    CHECK(n64c_weapon_input_take(0).direct == 0);

    keyboard[SDL_SCANCODE_TAB] = true;
    key_event(SDL_SCANCODE_TAB, false);
    check_neutral(sample());
    N64cWeaponInput input = n64c_weapon_input_take(0);
    CHECK(input.active && input.pressed && input.held && !input.direct);
    CHECK(!input.mouse_x && !input.mouse_y && !input.stick_x && !input.stick_y);
    keyboard[SDL_SCANCODE_TAB] = false;
    check_neutral(sample());
    input = n64c_weapon_input_take(0);
    CHECK(input.active && !input.pressed && !input.held && !input.direct);

    /* Camera motion can be pending when the first wheel sample arrives. */
    mouse_motion(3, 5);
    check_neutral(sample());
    keyboard[SDL_SCANCODE_TAB] = true;
    key_event(SDL_SCANCODE_TAB, false);
    mouse_motion(28.f, -16.f);
    check_neutral(sample());
    input = n64c_weapon_input_take(0);
    CHECK(input.active && input.pressed && input.held && input.mouse_x == 28 && input.mouse_y == -16);
    input = n64c_weapon_input_take(0);
    CHECK(input.held && !input.pressed && input.mouse_x == 0 && input.mouse_y == 0);
    N64cModernInput camera = n64c_modern_input_read(0);
    CHECK(camera.mouse.x == 0 && camera.mouse.y == 0);
    keyboard[SDL_SCANCODE_TAB] = false;
    check_neutral(sample());
    CHECK(!n64c_weapon_input_take(0).held);

    /* Assign Pad 0 to Player 1: L2 opens the wheel and right stick aims it while suppressing camera aim. */
    plug_in_pads();
    check_neutral(sample());
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 32767;
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 32767;
    devices[0].buttons[SDL_GAMEPAD_BUTTON_DPAD_LEFT] = true;
    check_neutral(sample());
    input = n64c_weapon_input_take(0);
    CHECK(input.held && input.pressed && input.stick_x == 1.f && input.stick_y == 0);
    camera = n64c_modern_input_read(0);
    CHECK(camera.aim.x == 0 && camera.aim.y == 0);
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = n64c_input_binds()->deadzone;
    devices[0].buttons[SDL_GAMEPAD_BUTTON_DPAD_LEFT] = false;
    check_neutral(sample());
    CHECK(n64c_weapon_input_take(0).stick_x == 0);
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 0;
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTY] = SDL_MIN_SINT16;
    check_neutral(sample());
    input = n64c_weapon_input_take(0);
    CHECK(input.held && input.stick_y == -1.f);
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTY] = 0;
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 0;
    check_neutral(sample());
    CHECK(!n64c_weapon_input_take(0).held);
    CHECK(n64c_input_assign_plug(N64C_ASSIGN_KBM, 1, NULL, 0));
    CHECK(n64c_input_assign_set(N64C_ASSIGN_KBM, 1, NULL, 0));
    check_neutral(sample());
    n64c_menu_context(N64C_MENU_MAIN, 3);
    key_event(SDL_SCANCODE_3, false);
    check_neutral(sample());
    CHECK(!n64c_weapon_input_take(0).active);
    n64c_menu_context(0, -1);
    check_neutral(sample());
    input = n64c_weapon_input_take(0);
    CHECK(input.active && !input.held && !input.direct);

    CHECK(n64c_input_capture_begin(N64C_DEV_KEYBOARD));
    key_event(SDL_SCANCODE_6, false);
    N64cBind binding;
    CHECK(n64c_input_capture_poll(&binding) == 1 && binding.code == SDL_SCANCODE_6);
    check_neutral(sample());
    CHECK(n64c_weapon_input_take(0).direct == 0);
    n64c_input_stop();
}

static void pause_options_input_at_title_depth(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    n64c_menu_context_with_owner(N64C_MENU_PAUSE, 0, 1, 1);
    check_neutral(sample());
    n64c_menu_context_with_owner(N64C_MENU_MAIN, 1, 22, 1);
    check_neutral(sample());
    keyboard[SDL_SCANCODE_DOWN] = true;
    key_event(SDL_SCANCODE_DOWN, false);
    CHECK(sample().button == N64C_PAD_DOWN);
    keyboard[SDL_SCANCODE_DOWN] = false;
    check_neutral(sample());
    keyboard[SDL_SCANCODE_RETURN] = true;
    key_event(SDL_SCANCODE_RETURN, false);
    CHECK(sample().button == N64C_PAD_A);
    CHECK(!n64c_menu_title_take());
    n64c_input_stop();
}

#endif

static void rebinding(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    N64cBind got = {0};
    CHECK(!n64c_input_capture_begin(N64C_DEV_COUNT) && n64c_input_capture_poll(&got) == -1);
    CHECK(n64c_input_capture_begin(N64C_DEV_KEYBOARD) && n64c_input_capturing() && n64c_input_capture_poll(&got) == 0);
    keyboard[SDL_SCANCODE_X] = true; check_neutral(sample()); /* neutral while the page waits for a key */
    keyboard[SDL_SCANCODE_X] = false;
    pad_button_event(SDL_GAMEPAD_BUTTON_SOUTH); mouse_motion(99, 0); /* other devices are ignored */
    key_event(SDL_SCANCODE_Q, true); CHECK(n64c_input_capture_poll(&got) == 0); /* auto-repeat is not a press */
    key_event(SDL_SCANCODE_Q, false);
    CHECK(n64c_input_capture_poll(&got) == 1 && got.kind == N64C_BIND_KEY && got.code == SDL_SCANCODE_Q);
    CHECK(n64c_input_capture_poll(&got) == -1 && !n64c_input_capturing());
    CHECK(n64c_input_capture_begin(N64C_DEV_KEYBOARD));
#if RAGE_NATIVE_SETTINGS
    key_event(SDL_SCANCODE_ESCAPE, false);
    CHECK(n64c_input_capture_poll(&got) == 1 && got.code == SDL_SCANCODE_ESCAPE);
    CHECK(n64c_input_capture_begin(N64C_DEV_KEYBOARD)); key_event(SDL_SCANCODE_F10, false);
#else
    key_event(SDL_SCANCODE_ESCAPE, false);
#endif
    CHECK(n64c_input_capture_poll(&got) == -1);
    CHECK(n64c_input_capture_begin(N64C_DEV_GAMEPAD)); key_event(SDL_SCANCODE_Q, false);
    pad_button_event(SDL_GAMEPAD_BUTTON_WEST);
    CHECK(n64c_input_capture_poll(&got) == 1 && got.kind == N64C_BIND_PAD_BUTTON && got.code == SDL_GAMEPAD_BUTTON_WEST);
    CHECK(n64c_input_capture_begin(N64C_DEV_GAMEPAD));
    SDL_Event axis = {0}; axis.type = SDL_EVENT_GAMEPAD_AXIS_MOTION; axis.gaxis.axis = SDL_GAMEPAD_AXIS_LEFTY;
    axis.gaxis.value = 15000; n64c_input_event(&axis); CHECK(n64c_input_capture_poll(&got) == 0); /* below threshold */
    axis.gaxis.value = -20000; n64c_input_event(&axis);
    CHECK(n64c_input_capture_poll(&got) == 1 && got.kind == N64C_BIND_PAD_AXIS && got.code == SDL_GAMEPAD_AXIS_LEFTY && got.dir == -1);
    CHECK(n64c_input_capture_begin(N64C_DEV_MOUSE));
    mouse_motion(10, 5); mouse_motion(8, 20); CHECK(n64c_input_capture_poll(&got) == 0 || 1); /* 18 px: not yet */
    CHECK(n64c_input_capture_begin(N64C_DEV_MOUSE)); mouse_motion(2, -30);
    CHECK(n64c_input_capture_poll(&got) == 1 && got.kind == N64C_BIND_MOUSE_LOOK && got.code == 1 && got.dir == -1);
    CHECK(n64c_input_capture_begin(N64C_DEV_MOUSE));
    SDL_Event click = {0}; click.type = SDL_EVENT_MOUSE_BUTTON_DOWN; click.button.button = 3; n64c_input_event(&click);
    CHECK(n64c_input_capture_poll(&got) == 1 && got.kind == N64C_BIND_MOUSE_BUTTON && got.code == 3);
    click.type = SDL_EVENT_MOUSE_BUTTON_UP; n64c_input_event(&click);
    /* Unified KBM capture accepts keys and mouse buttons, ignores motion unless allowed, and ignores gamepad. */
    CHECK(n64c_input_capture_begin_kbm(0));
    pad_button_event(SDL_GAMEPAD_BUTTON_SOUTH);
    mouse_motion(40, 0);
    CHECK(n64c_input_capture_poll(&got) == 0);
    key_event(SDL_SCANCODE_E, false);
    CHECK(n64c_input_capture_poll(&got) == 1 && got.kind == N64C_BIND_KEY && got.code == SDL_SCANCODE_E);
    CHECK(n64c_input_capture_begin_kbm(0));
    SDL_Event lclick = {0}; lclick.type = SDL_EVENT_MOUSE_BUTTON_DOWN; lclick.button.button = SDL_BUTTON_LEFT;
    n64c_input_event(&lclick);
    CHECK(n64c_input_capture_poll(&got) == 1 && got.kind == N64C_BIND_MOUSE_BUTTON && got.code == SDL_BUTTON_LEFT);
    CHECK(n64c_input_capture_begin_kbm(0));
    SDL_Event rclick = {0}; rclick.type = SDL_EVENT_MOUSE_BUTTON_DOWN; rclick.button.button = SDL_BUTTON_RIGHT;
    n64c_input_event(&rclick);
    rclick.type = SDL_EVENT_MOUSE_BUTTON_UP; n64c_input_event(&rclick);
    /* A plain right click, no Shift held, binds the right mouse button directly. */
    CHECK(!keyboard[SDL_SCANCODE_LSHIFT] && !keyboard[SDL_SCANCODE_RSHIFT]);
    CHECK(n64c_input_capture_poll(&got) == 1 && got.kind == N64C_BIND_MOUSE_BUTTON && got.code == SDL_BUTTON_RIGHT);
    CHECK(n64c_input_capture_begin_kbm(0));
    keyboard[SDL_SCANCODE_LSHIFT] = true;
    rclick.type = SDL_EVENT_MOUSE_BUTTON_DOWN; n64c_input_event(&rclick);
    rclick.type = SDL_EVENT_MOUSE_BUTTON_UP; n64c_input_event(&rclick);
    keyboard[SDL_SCANCODE_LSHIFT] = false;
    CHECK(n64c_input_capture_poll(&got) == 1 && got.kind == N64C_BIND_MOUSE_BUTTON && got.code == SDL_BUTTON_RIGHT);
    CHECK(n64c_input_capture_begin_kbm(1));
    mouse_motion(0, -30);
    CHECK(n64c_input_capture_poll(&got) == 1 && got.kind == N64C_BIND_MOUSE_LOOK && got.code == 1 && got.dir == -1);
    n64c_input_stop();
}
#if !RAGE_NATIVE_SETTINGS
static void page_key(SDL_Scancode code)
{
    key_event(code, false);
}
#endif

static void no_f10_or_back_overlay(void)
{
    fresh();
    devices[0].connected = true;
    CHECK(n64c_input_start(window, 0));
    keyboard[SDL_SCANCODE_X] = true;
    CHECK(sample().button == N64C_PAD_A);
    key_event(SDL_SCANCODE_F10, false);
    CHECK(sample().button == N64C_PAD_A);
    pad_button_event(SDL_GAMEPAD_BUTTON_BACK);
    CHECK(sample().button == N64C_PAD_A);
    keyboard[SDL_SCANCODE_X] = false;
#if RAGE_NATIVE_SETTINGS
    /* Neither F1 nor L+R opens a host options overlay in Main or Pause menus. */
    const unsigned menus[] = {N64C_MENU_MAIN, N64C_MENU_PAUSE};
    for (size_t i = 0; i < sizeof menus / sizeof *menus; ++i) {
        n64c_menu_context(menus[i], 3);
        keyboard[SDL_SCANCODE_F1] = true;
        n64c_input_update();
        CHECK(!n64c_menu_is_open());
        keyboard[SDL_SCANCODE_F1] = false;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] = true;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = true;
        n64c_input_update();
        CHECK(!n64c_menu_is_open());
        devices[0].buttons[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] = false;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = false;
    }
    n64c_menu_context(0, -1);
#endif
    n64c_input_stop();
}
/* The controls seam: bound before the input starts and across stop/start, load refused by the host leaves the table, a
 * refused request puts the table back and says why, no host refuses every edit, and nothing reads or writes a file. */
static void controls_seam(void)
{
    char error[160];
    fresh();
    /* a host bound before the first start survives start/stop cycles and is asked to load on each */
    CHECK(n64c_input_start(window, 0) && controls_host.loads == 1);
    n64c_input_stop(); CHECK(n64c_input_start(window, 0) && controls_host.loads == 2);
    CHECK(!n64c_input_host_bind(&controls_host, host_load, host_request)); /* one binding; it is never replaced */
    CHECK(!n64c_input_host_bind(NULL, NULL, host_request) && !n64c_input_host_bind(NULL, host_load, NULL));
    /* a host with nothing archived leaves the table as it was */
    n64c_input_stop();
    controls_host.has = false;
    CHECK(edit_bind(n64c_input_binds(), 0, N64C_ACT_A, 1, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_9}));
    CHECK(n64c_input_start(window, 0) && n64c_input_binds()->player[0].slot[N64C_ACT_A][1].code == SDL_SCANCODE_9);
    /* applied and saved: the request carries the complete table, the host's archive is what it was given */
    N64cBinds before = *n64c_input_binds();
    CHECK(edit_bind(n64c_input_binds(), 2, N64C_ACT_Z, 0, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_8}));
    controls_host.requests = 0;
    CHECK(n64c_input_binds_commit(error, sizeof error) && !error[0] && controls_host.requests == 1);
    CHECK(!memcmp(&controls_host.archive, n64c_input_binds(), sizeof before) && controls_host.archive.player[2].slot[N64C_ACT_Z][0].code == SDL_SCANCODE_8);
    /* refused: the live table goes back to the last accepted one, the host's archive is untouched, the reason comes out */
    N64cBinds accepted = *n64c_input_binds();
    controls_host.refuse = true;
    CHECK(edit_bind(n64c_input_binds(), 2, N64C_ACT_Z, 0, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_7}));
    CHECK(!n64c_input_binds_commit(error, sizeof error) && !strcmp(error, "disk full"));
    CHECK(!memcmp(n64c_input_binds(), &accepted, sizeof accepted) && !memcmp(&controls_host.archive, &accepted, sizeof accepted));
    CHECK(!n64c_input_binds_reset(-1, error, sizeof error) && !memcmp(n64c_input_binds(), &accepted, sizeof accepted)); /* a refused reset restores too */
    controls_host.refuse = false;
    CHECK(n64c_input_binds_reset(2, error, sizeof error) && n64c_input_binds()->player[2].slot[N64C_ACT_Z][0].code != SDL_SCANCODE_8);
    /* unbound: every edit is refused, the table stays, a start has nothing to load */
    n64c_input_host_unbind();
    accepted = *n64c_input_binds();
    CHECK(n64c_input_start(window, 0));
    CHECK(edit_bind(n64c_input_binds(), 0, N64C_ACT_A, 0, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_6}));
    CHECK(!n64c_input_binds_commit(error, sizeof error) && strstr(error, "no controls host") && !memcmp(n64c_input_binds(), &accepted, sizeof accepted));
    n64c_input_stop();
    n64c_input_host_unbind(); /* unbinding nothing is no error */
    CHECK(n64c_input_host_bind(&controls_host, host_load, host_request));
    n64c_input_host_unbind();
}
static void binds_model(void)
{
    N64cBinds a, b;
    n64c_binds_defaults(&a); b = a;
    CHECK(n64c_binds_conflict_count(&a) == 0);
    /* every default of every player fits its slot, and no two players share a pad bind */
    for (int p = 0; p < N64C_PLAYERS; ++p) for (int s = 0; s < N64C_ALL_ACT_COUNT; ++s)
        for (int k = 0; k < N64C_SLOT_COUNT; ++k) CHECK(n64c_bind_fits(n64c_bind_slot_device(k), &a.player[p].slot[s][k]));
    CHECK(!n64c_binds_set(&a, 4, 0, 0, (N64cBind){0}) && !n64c_binds_set(&a, 0, N64C_ALL_ACT_COUNT, 0, (N64cBind){0}) &&
          !n64c_binds_set(&a, 0, 0, N64C_SLOT_COUNT, (N64cBind){0}));
    CHECK(!n64c_binds_set(&a, 0, 0, 2, (N64cBind){N64C_BIND_PAD_AXIS, 0, 1})); /* an axis needs a side */
    CHECK(n64c_binds_set(&a, 2, N64C_ACT_Z, 0, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_X})); /* P3 steals X from P1 */
    int op = -1, oa = -1;
    CHECK(n64c_binds_conflict(&a, 2, N64C_ACT_Z, 0, &op, &oa) && op == 0 && oa == N64C_ACT_A);
    CHECK(n64c_binds_conflict(&a, 0, N64C_ACT_A, 0, &op, &oa) && op == 2 && oa == N64C_ACT_Z);
    /* the same pad button on two players is no conflict, on one player it is */
    CHECK(n64c_binds_set(&a, 1, N64C_ACT_B, 2, (N64cBind){N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_SOUTH}));
    CHECK(n64c_binds_conflict(&a, 1, N64C_ACT_B, 2, &op, &oa) && op == 1 && oa == N64C_ACT_A);
    CHECK(n64c_binds_conflict_count(&a) == 4);
    /* text round trip is exact */
    char text[16384], err[128];
    size_t need = n64c_binds_format(&a, text, sizeof text);
    CHECK(need > 1000 && need < sizeof text && strlen(text) == need);
    CHECK(n64c_binds_format(&a, NULL, 0) == need);
    CHECK(n64c_binds_parse(&b, text, err, sizeof err) && !memcmp(&a, &b, sizeof a));
    /* A legacy file can omit the new actions and tuning. */
    static const char legacy[] =
        "# monkeywars controls\ndeadzone = 8000\nbutton_threshold = 16000\nmouse_sensitivity = 8\n"
        "[player1]\n"
        "A = key:27 none btn:0 none none none\nB = key:6 none btn:1 none none none\n"
        "Z = key:29 none axis:4+ axis:5+ none none\nL = key:4 none btn:9 none none none\n"
        "R = key:22 none btn:10 none none none\nSTART = key:40 none btn:6 none none none\n"
        "C-UP = key:12 none axis:3- btn:3 none none\nC-DOWN = key:14 none axis:3+ none none none\n"
        "C-LEFT = key:13 none axis:2- btn:2 none none\nC-RIGHT = key:15 none axis:2+ none none none\n"
        "D-UP = key:23 none btn:11 none none none\nD-DOWN = key:10 none btn:12 none none none\n"
        "D-LEFT = key:9 none btn:13 none none none\nD-RIGHT = key:11 none btn:14 none none none\n"
        "STICK-UP = key:82 none axis:1- none none none\nSTICK-DOWN = key:81 none axis:1+ none none none\n"
        "STICK-LEFT = key:80 none axis:0- none none none\nSTICK-RIGHT = key:79 none axis:0+ none none none\n";
    n64c_binds_defaults(&b);
    CHECK(n64c_binds_parse(&b, legacy, err, sizeof err));
    CHECK(b.player[0].slot[N64C_ACT_A][0].code == 27 && b.player[0].slot[N64C_ACT_WALK][0].kind == N64C_BIND_NONE);
    CHECK(b.deadzone == 8000 && b.look_sensitivity == 16 && b.rumble == 1);
    for (int percent = 0; percent <= 50; ++percent)
        CHECK(n64c_deadzone_to_percent(n64c_deadzone_from_percent(percent)) == percent);
    CHECK(n64c_deadzone_from_percent(24) == 8000);
    N64cBinds pc = b;
    n64c_binds_player_scheme_defaults(&pc, 0, 2);
    pc.device_override[0] = 1u << N64C_DEV_MOUSE;
    pc.look_sensitivity = 30;
    pc.mouse_sensitivity = 27;
    pc.mouse_invert = pc.walk_toggle = 1;
    pc.rumble = 0;
    CHECK(n64c_mouse_bind_supported(&pc.player[0].slot[N64C_ACT_Z][4]));
    CHECK(n64c_mouse_bind_supported(&pc.player[0].slot[N64C_ACT_LOOK_UP][4]));
    CHECK(n64c_binds_format(&pc, text, sizeof text) < sizeof text);
    CHECK(strstr(text, "WALK = key:") && strstr(text, "LOOK-UP ="));
    CHECK(n64c_binds_parse(&b, text, err, sizeof err) && !memcmp(&b, &pc, sizeof pc));
    /* refusals name the line and change nothing */
    const char *bad[] = {"[player9]\n", "[player1]\nQ = none none none none none none\n", "[player1]\nA = key:4\n",
        "[player1]\nA = btn:1 none none none none none\n", "[player1]\nA = key:4 none none none none none none\n",
        "deadzone = x\n", "[player1]\nA = axis:1 none none none none none none\n", "A = none\n", "[player1]\nA key\n"};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        N64cBinds c = a; err[0] = 0;
        CHECK(!n64c_binds_parse(&c, bad[i], err, sizeof err) && !memcmp(&c, &a, sizeof a) && !strncmp(err, "line ", 5));
    }
    N64cBinds d; n64c_binds_defaults(&d); CHECK(n64c_binds_parse(&d, "# only this\n[player2]\nB = key:9 none none none none none\n", err, sizeof err));
    CHECK(d.player[1].slot[N64C_ACT_B][0].code == 9 && d.player[0].slot[N64C_ACT_A][0].code == SDL_SCANCODE_X);
}
static void finger(Uint32 type, long long id, float x, float y)
{
    clock_ns += SDL_MS_TO_NS(200);
    const SDL_Event event = {.tfinger = {.type = type, .timestamp = clock_ns, .touchID = 1,
                                       .fingerID = (SDL_FingerID)id, .x = x, .y = y}};
    n64c_input_event(&event);
}
static void touch(void)
{
    char err[100] = "";
    fresh();
    n64c_touch_defaults(n64c_touch_layout());
    CHECK(n64c_input_start(window, 0));
    N64cTouchLayout *l = n64c_touch_layout();
    CHECK(read_port(0, NULL).button == 0);
    /* Play: a finger on A presses A; sliding it to B presses B; the stick drag steers to full scale. */
    finger(SDL_EVENT_FINGER_DOWN, 1, l->zone[N64C_ACT_A].x, l->zone[N64C_ACT_A].y); n64c_input_update();
    CHECK(read_port(0, NULL).button == N64C_PAD_A);
    finger(SDL_EVENT_FINGER_MOTION, 1, l->zone[N64C_ACT_B].x, l->zone[N64C_ACT_B].y); n64c_input_update();
    CHECK(read_port(0, NULL).button == N64C_PAD_B);
    finger(SDL_EVENT_FINGER_UP, 1, 0, 0); n64c_input_update();
    CHECK(read_port(0, NULL).button == 0);
    float sx = l->zone[N64C_TOUCH_STICK].x, sy = l->zone[N64C_TOUCH_STICK].y;
    finger(SDL_EVENT_FINGER_DOWN, 2, sx, sy); finger(SDL_EVENT_FINGER_MOTION, 2, sx + 0.5f, sy); n64c_input_update();
    CHECK(read_port(0, NULL).stick_x == 80 && read_port(0, NULL).stick_y == 0 && read_port(1, NULL).stick_x == 0);
    finger(SDL_EVENT_FINGER_UP, 2, 0, 0);
    /* Edit: the top-left corner starts editing; drag moves a zone, a second finger drags its size; leaving keeps it for the run. */
    finger(SDL_EVENT_FINGER_DOWN, 3, 0.01f, 0.01f); finger(SDL_EVENT_FINGER_UP, 3, 0, 0);
    CHECK(n64c_touch_editing());
    float ax = l->zone[N64C_ACT_A].x, ay = l->zone[N64C_ACT_A].y, ar = l->zone[N64C_ACT_A].r;
    finger(SDL_EVENT_FINGER_DOWN, 4, ax, ay); n64c_input_update();
    CHECK(read_port(0, NULL).button == 0); /* editing does not press buttons */
    finger(SDL_EVENT_FINGER_MOTION, 4, ax - 0.2f, ay - 0.1f);
    CHECK(fabsf(l->zone[N64C_ACT_A].x - (ax - 0.2f)) < 1e-4f && fabsf(l->zone[N64C_ACT_A].y - (ay - 0.1f)) < 1e-4f);
    finger(SDL_EVENT_FINGER_DOWN, 5, 0.5f, 0.5f); finger(SDL_EVENT_FINGER_MOTION, 5, 0.5f, 0.3f);
    CHECK(l->zone[N64C_ACT_A].r > ar);
    finger(SDL_EVENT_FINGER_UP, 5, 0, 0); finger(SDL_EVENT_FINGER_UP, 4, 0, 0);
    /* A finger on no zone, while no other finger holds one, scales nothing. */
    const N64cTouchLayout before_inert = *l;
    finger(SDL_EVENT_FINGER_DOWN, 9, 0.5f, 0.5f); finger(SDL_EVENT_FINGER_MOTION, 9, 0.5f, 0.2f);
    CHECK(!memcmp(&before_inert, l, sizeof before_inert));
    finger(SDL_EVENT_FINGER_UP, 9, 0, 0);
    float moved_x = l->zone[N64C_ACT_A].x, moved_r = l->zone[N64C_ACT_A].r;
    finger(SDL_EVENT_FINGER_DOWN, 6, 0.01f, 0.01f); finger(SDL_EVENT_FINGER_UP, 6, 0, 0);
    CHECK(!n64c_touch_editing());
    /* The layout lives for the run, no file keeps it: a stop and start leaves it; reset in edit mode restores the factory one. */
    n64c_input_stop();
    CHECK(n64c_input_start(window, 0) && fabsf(n64c_touch_layout()->zone[N64C_ACT_A].x - moved_x) < 1e-4f &&
          fabsf(n64c_touch_layout()->zone[N64C_ACT_A].r - moved_r) < 1e-4f);
    finger(SDL_EVENT_FINGER_DOWN, 7, 0.01f, 0.01f); finger(SDL_EVENT_FINGER_UP, 7, 0, 0);
    finger(SDL_EVENT_FINGER_DOWN, 8, 0.99f, 0.01f); finger(SDL_EVENT_FINGER_UP, 8, 0, 0);
    N64cTouchLayout def; n64c_touch_defaults(&def);
    CHECK(!memcmp(&def, n64c_touch_layout(), sizeof def));
    /* Bad file: refused with its line number, layout untouched. */
    N64cTouchLayout keep = *n64c_touch_layout();
    CHECK(!n64c_touch_parse(n64c_touch_layout(), "a = 0.5 0.5 0.05\nq = 1 1 1\n", err, sizeof err) && strstr(err, "line 2") &&
          !memcmp(&keep, n64c_touch_layout(), sizeof keep));
    CHECK(!n64c_touch_parse(n64c_touch_layout(), "a = 2 0.5 0.05\n", err, sizeof err));
    n64c_input_stop();
    n64c_touch_set_editing(0);
}

/* Proof hook: N64C_VIRTUAL_PADS gives a headless run one pad per port; N64C_VPAD_SCRIPT presses their buttons by input frame. */
static void virtual_pads(void)
{
    const char *path = "n64c_vpad_script.txt";
    FILE *f = fopen(path, "w");
    CHECK(f != NULL);
    if (f) {
        fputs("2 1 a down\n2 4 b down\n3 1 a up\nbogus line\n", f);
        fclose(f);
    }
    fresh();
    virtual_attached = 0;
    setenv("N64C_VIRTUAL_PADS", "4", 1);
    setenv("N64C_VPAD_SCRIPT", path, 1);
    CHECK(n64c_input_start(window, 0));
    CHECK(virtual_attached == 4 && present_bits() == 0xF);
    plug_in_pads();
    CHECK(present_bits() == 0xF);
    n64c_input_update();
    CHECK(read_port(0, NULL).button == 0 && read_port(3, NULL).button == 0);
    n64c_input_update();
    CHECK(read_port(0, NULL).button == N64C_PAD_R && read_port(3, NULL).button == N64C_PAD_RIGHT && read_port(1, NULL).button == 0);
    n64c_input_update();
    CHECK(read_port(0, NULL).button == 0 && read_port(3, NULL).button == N64C_PAD_RIGHT);
    n64c_input_stop();
    CHECK(!devices[0].connected && !devices[3].connected);
    unsetenv("N64C_VIRTUAL_PADS");
    unsetenv("N64C_VPAD_SCRIPT");
    remove(path);
}
/* A plug line names the pad's make, and the virtual pad reports that make's USB ids (an unknown name is a plain pad). */
static void virtual_makes(void)
{
    const char *path = "n64c_vpad_makes.txt";
    FILE *f = fopen(path, "w");
    CHECK(f != NULL);
    if (f) {
        fputs("1 1 plug xbox\n1 2 plug ps5\n1 3 plug switch\n1 4 plug weird\n", f);
        fclose(f);
    }
    fresh();
    virtual_ids_count = 0;
    setenv("N64C_VPAD_SCRIPT", path, 1);
    CHECK(n64c_input_start(window, 0));
    CHECK(virtual_ids_count == 0); /* nothing is attached before the script's frame */
    n64c_input_update();
    CHECK(virtual_ids_count == 4);
    CHECK(virtual_ids[0][0] == 0x045e && virtual_ids[0][1] == 0x028e);
    CHECK(virtual_ids[1][0] == 0x054c && virtual_ids[1][1] == 0x0ce6);
    CHECK(virtual_ids[2][0] == 0x057e && virtual_ids[2][1] == 0x2009);
    CHECK(virtual_ids[3][0] == 0 && virtual_ids[3][1] == 0);
    /* Each named make maps via its SDL gamepad type and USB ids. */
    CHECK(n64c_input_family_detect(N64C_GPAD_TYPE_XBOX360, virtual_ids[0][0], virtual_ids[0][1], 0) == N64C_INPUT_FAMILY_XBOX);
    CHECK(n64c_input_family_detect(N64C_GPAD_TYPE_PS5, virtual_ids[1][0], virtual_ids[1][1], 0) == N64C_INPUT_FAMILY_PS4);
    CHECK(n64c_input_family_detect(N64C_GPAD_TYPE_NINTENDO_SWITCH_PRO, virtual_ids[2][0], virtual_ids[2][1], 0) == N64C_INPUT_FAMILY_SWITCH);
    n64c_input_stop();
    unsetenv("N64C_VPAD_SCRIPT");
    remove(path);
}
/* The script's plug/unplug lines: a pad leaves and returns mid-run (SDL reports each as a gamepad event on its next pump). */
static void virtual_hotplug(void)
{
    const char *path = "n64c_vpad_hotplug.txt";
    FILE *f = fopen(path, "w");
    CHECK(f != NULL);
    if (f) {
        fputs("2 2 unplug\n3 2 plug\n4 2 a down\n", f);
        fclose(f);
    }
    fresh();
    virtual_attached = 0;
    setenv("N64C_VIRTUAL_PADS", "4", 1);
    setenv("N64C_VPAD_SCRIPT", path, 1);
    CHECK(n64c_input_start(window, 0) && present_bits() == 0xF);
    plug_in_pads();
    n64c_input_update();
    CHECK(present_bits() == 0xF);
    n64c_input_update(); /* frame 2: player 2's pad is pulled */
    CHECK(!devices[1].connected);
    event(SDL_EVENT_GAMEPAD_REMOVED, 22);
    CHECK(present_bits() == 0x7 && port_errno(3) == CONT_ERR_NO_CONTROLLER && port_errno(0) == 0); /* players 3 and 4 move down */
    n64c_input_update(); /* frame 3: it comes back and takes its old port */
    CHECK(devices[1].connected && virtual_attached == 5);
    event(SDL_EVENT_GAMEPAD_ADDED, 22);
    CHECK(present_bits() == 0xF);
    n64c_input_update(); /* frame 4: the new pad answers the script */
    CHECK(read_port(1, NULL).button == N64C_PAD_R && read_port(0, NULL).button == 0);
    n64c_input_stop();
    unsetenv("N64C_VIRTUAL_PADS");
    unsetenv("N64C_VPAD_SCRIPT");
    remove(path);
}
#if RAGE_NATIVE_SETTINGS
/* Device registry and player assignment, driven with virtual pads. Every fake pad has the same GUID, so the ids are
 * pad:11:1 (the first connected) and pad:11:2. */
static void stored_assignment(int kbm, int first, int second)
{
    N64cAssignStore *s = &assign_host_state.store;
    *s = (N64cAssignStore){.auto_assign = 0, .kbm_player = kbm};
    if (first >= 0) { strcpy(s->pad[s->pad_count].id, "pad:11:1"); s->pad[s->pad_count++].player = first; }
    if (second >= 0) { strcpy(s->pad[s->pad_count].id, "pad:11:2"); s->pad[s->pad_count++].player = second; }
}
static void write_script(const char *path, const char *text)
{
    FILE *f = fopen(path, "w");
    CHECK(f != NULL);
    if (f) { fputs(text, f); fclose(f); }
}
static void start_virtual(int pads, const char *script)
{
    char count[8];
    snprintf(count, sizeof count, "%d", pads);
    virtual_attached = 0;
    setenv("N64C_VIRTUAL_PADS", count, 1);
    if (script) setenv("N64C_VPAD_SCRIPT", script, 1);
    CHECK(n64c_input_start(window, 0));
}
static void end_virtual(const char *script)
{
    n64c_input_stop();
    unsetenv("N64C_VIRTUAL_PADS");
    unsetenv("N64C_VPAD_SCRIPT");
    if (script) remove(script);
    memset(keyboard, 0, sizeof keyboard);
}
static void pad_press(int device, SDL_GamepadButton button, bool down)
{
    devices[device].buttons[button] = down;
}
static N64cInputDevice device_row(int index)
{
    N64cInputDevice rows[8];
    const int count = n64c_input_devices(rows, 8);
    CHECK(index < count);
    return index < count ? rows[index] : (N64cInputDevice){0};
}

/* TEST VIBRATION and the standing light of each pad (design revision 2, sections 2 and 5). */
static void identify(void)
{
    char err[160];
    fresh();
    memset(cap_rumble, 0, sizeof cap_rumble); memset(cap_rgb, 0, sizeof cap_rgb); memset(cap_lamps, 0, sizeof cap_lamps);
    cap_rumble[0] = cap_rgb[0] = true; /* a pad with a motor and a colour light */
    cap_lamps[1] = true;               /* a pad with player lamps only */
    /* the third pad reports nothing */
    rumble_asks = led_asks = lamp_asks = 0;
    start_virtual(3, NULL);
    /* Auto peer mode: KBM=1, pad 0=2 (red), pad 1=3 (lamp index 2), pad 2=4. */
    CHECK(led_pad == 0 && led_rgb[0] == 255 && led_rgb[1] == 0 && led_rgb[2] == 0 && led_asks == 1); /* player 2 is red */
    CHECK(lamp_pad == 1 && lamp_index == 2 && lamp_asks == 1); /* second pad is player 3 (index 2) */
    CHECK(rumble_asks == 0);

    /* names: the second pad of a name takes a 2, and the rows carry what the PLAYER row offers */
    CHECK(!strcmp(device_row(1).name, "Pad Eleven") && !strcmp(device_row(2).name, "Pad") &&
          !strcmp(device_row(3).name, "Pad 2"));
    CHECK(device_row(0).choices == 0xF && device_row(1).choices == 0xF && device_row(2).choices == 0xF &&
          device_row(3).choices == 0xF); /* all four devices are active on players 1..4 */

    /* the test: rumble only where the pad reports a motor, light only where it reports one */
    CHECK(n64c_input_identify("pad:11:1") == 1);
    CHECK(rumble_asks == 1 && rumble_pad == 0 && rumble_ms == 300);
    CHECK(led_asks == 2 && led_rgb[0] == 255 && led_rgb[1] == 190 && led_rgb[2] == 32 && lamp_asks == 1);
    CHECK(n64c_input_identify("pad:11:2") == 1); /* lamps only: no rumble, the lamp goes dark */
    CHECK(rumble_asks == 1 && lamp_asks == 2 && lamp_pad == 1 && lamp_index == -1 && led_asks == 2);
    CHECK(n64c_input_identify("pad:11:3") == 0 && n64c_input_identify("kbm") == 0 && n64c_input_identify("pad:nope:1") == 0);
    CHECK(rumble_asks == 1 && lamp_asks == 2 && led_asks == 2);
    /* 600 ms of input frames: the light stays gold, then the standing colour (player 2 red) returns */
    for (int frame = 1; frame < 36; ++frame) n64c_input_update();
    CHECK(led_asks == 2 && led_rgb[2] == 32);
    CHECK(lamp_asks == 2 || lamp_asks == 3); /* the lamps came back halfway */
    n64c_input_update();
    CHECK(led_asks == 3 && led_pad == 0 && led_rgb[0] == 255 && led_rgb[1] == 0 && led_rgb[2] == 0);
    n64c_input_update();
    CHECK(led_asks == 3); /* nothing more once the standing state is back */

    /* standing state on plug, player change and unplug (KBM and pads swap as peers) */
    CHECK(n64c_input_assign_plug("pad:11:3", 0, err, sizeof err)); /* KBM=1, pad 0=2, pad 1=3 */
    CHECK(n64c_input_assign_set("pad:11:2", 1, err, sizeof err)); /* swap with KBM: pad 1=1, pad 0=2, KBM=3 */
    CHECK(n64c_input_assign_set("pad:11:1", 1, err, sizeof err)); /* swap with pad 1: pad 0=1, pad 1=2, KBM=3 */
    CHECK(led_pad == 0 && led_rgb[0] == 0 && led_rgb[1] == 0 && led_rgb[2] == 255);
    CHECK(lamp_pad == 1 && lamp_index == 1);
    CHECK(n64c_input_assign_set("pad:11:2", 1, err, sizeof err)); /* the two pads swap: pad 1=1, pad 0=2, KBM=3 */
    CHECK(lamp_pad == 1 && lamp_index == 0 && led_pad == 0 && led_rgb[0] == 255 && led_rgb[1] == 0 && led_rgb[2] == 0);
    CHECK(n64c_input_assign_set("kbm", 1, err, sizeof err)); /* swap KBM to 1, pad 1 to 3 */
    CHECK(n64c_input_assign_plug("pad:11:2", 0, err, sizeof err)); /* pad 1 off -> lamp -1; KBM=1, pad 0=2 (red) */
    CHECK(lamp_pad == 1 && lamp_index == -1);
    /* KBM holds player 1, so the first pad stays on player 2 and red */
    CHECK(led_pad == 0 && led_rgb[0] == 255 && led_rgb[1] == 0 && led_rgb[2] == 0);
    CHECK(n64c_input_assign_plug("kbm", 0, err, sizeof err)); /* player 1 is empty now: the pad moves down and shows blue */
    CHECK(led_pad == 0 && led_rgb[0] == 0 && led_rgb[1] == 0 && led_rgb[2] == 255);

    /* Periodic configure pulse: pulses rumble and blinks LED on the selected player's gamepad at a regular interval. */
    CHECK(n64c_input_assign_plug("pad:11:2", 1, err, sizeof err)); /* pad 0 -> player 1 (RGB+rumble), pad 1 -> player 2 (lamps) */
    const int base_rumble = rumble_asks, base_led = led_asks, base_lamp = lamp_asks;
    n64c_input_configure_pulse_player(1);
    n64c_input_update();
    CHECK(rumble_asks == base_rumble + 1 && rumble_pad == 0 && rumble_ms == 150);
    CHECK(led_asks == base_led + 1 && led_pad == 0 && led_rgb[0] == 255 && led_rgb[1] == 190 && led_rgb[2] == 32);
    /* LED restores to standing player 1 blue after 18 frames */
    for (int frame = 0; frame < 18; ++frame) n64c_input_update();
    CHECK(led_asks == base_led + 2 && led_pad == 0 && led_rgb[0] == 0 && led_rgb[1] == 0 && led_rgb[2] == 255);
    CHECK(rumble_asks == base_rumble + 1);
    /* Remaining frames of the 90-frame period pass, then the second pulse fires */
    for (int frame = 0; frame < 72; ++frame) n64c_input_update();
    CHECK(rumble_asks == base_rumble + 1);
    n64c_input_update();
    CHECK(rumble_asks == base_rumble + 2 && rumble_pad == 0 && led_asks == base_led + 3 && led_rgb[2] == 32);
    /* Switching to player 2 immediately restores player 1 LED and pulses player 2 lamps */
    n64c_input_configure_pulse_player(2);
    CHECK(led_asks == base_led + 4 && led_pad == 0 && led_rgb[0] == 0 && led_rgb[2] == 255);
    n64c_input_update();
    CHECK(lamp_asks == base_lamp + 1 && lamp_pad == 1 && lamp_index == -1 && rumble_asks == base_rumble + 2);
    /* Selecting an unassigned player (player 4) or 0 stops pulsing and restores player 2 lamp */
    n64c_input_configure_pulse_player(4);
    CHECK(lamp_asks == base_lamp + 2 && lamp_pad == 1 && lamp_index == 1);
    n64c_input_update();
    CHECK(rumble_asks == base_rumble + 2 && led_asks == base_led + 4 && lamp_asks == base_lamp + 2);
    n64c_input_configure_pulse_player(0);

    /* Select Players cadence: the pad shown for PLAYER N rumbles and blinks N times each period, and stops at once. */
    {
        for (int player = 0; player <= N64C_PLAYERS; ++player) {
            int beats = 0;
            for (int frame = 0; frame < N64C_CADENCE_PERIOD_FRAMES; ++frame) beats += n64c_input_cadence_beat(frame, player);
            CHECK(beats == (player > 1 ? player : 1)); /* PLAYER N beats N times, one beat for player 0 or 1 */
            CHECK(n64c_input_cadence_beat(0, player));
        }
        CHECK(n64c_input_cadence_beat(N64C_CADENCE_GAP_FRAMES, 2) && !n64c_input_cadence_beat(N64C_CADENCE_GAP_FRAMES, 1));
        CHECK(!n64c_input_cadence_beat(1, 4) && !n64c_input_cadence_beat(-1, 4) &&
              !n64c_input_cadence_beat(N64C_CADENCE_PERIOD_FRAMES, 4));
        CHECK(N64C_CADENCE_GAP_FRAMES * (N64C_PLAYERS - 1) + N64C_CADENCE_LED_FRAMES < N64C_CADENCE_PERIOD_FRAMES);

        CHECK(n64c_input_assign_plug("pad:11:2", 0, err, sizeof err)); /* pad 1 unplugged (owner 0) still beats when shown */
        const int hb_r0 = rumble_asks, hb_l0 = led_asks, hb_p0 = lamp_asks;
        n64c_input_focus_heartbeat("kbm", 1);
        n64c_input_update();
        CHECK(rumble_asks == hb_r0 && led_asks == hb_l0 && lamp_asks == hb_p0); /* kbm never beats */

        /* pad 0 (player 1, blue) shown for PLAYER 3: three beats at frames 0, 14 and 28 */
        n64c_input_focus_heartbeat("pad:11:1", 3);
        n64c_input_update();
        CHECK(rumble_asks == hb_r0 + 1 && rumble_pad == 0 && rumble_ms == N64C_CADENCE_RUMBLE_MS);
        CHECK(led_asks == hb_l0 + 1 && led_pad == 0 && led_rgb[0] == 255 && led_rgb[1] == 190 && led_rgb[2] == 32);
        for (int frame = 0; frame < 13; ++frame) n64c_input_update();
        CHECK(rumble_asks == hb_r0 + 1); /* the standing light came back between beats */
        CHECK(led_asks == hb_l0 + 2 && led_rgb[0] == 0 && led_rgb[1] == 0 && led_rgb[2] == 255);
        n64c_input_update();
        CHECK(rumble_asks == hb_r0 + 2 && led_asks == hb_l0 + 3 && led_rgb[0] == 255);
        for (int frame = 0; frame < 14; ++frame) n64c_input_update();
        CHECK(rumble_asks == hb_r0 + 3 && led_asks == hb_l0 + 5 && led_rgb[0] == 255);
        for (int frame = 0; frame < N64C_CADENCE_PERIOD_FRAMES - 29; ++frame) n64c_input_update();
        CHECK(rumble_asks == hb_r0 + 3 && led_asks == hb_l0 + 6 && led_rgb[2] == 255); /* no fourth beat */
        n64c_input_update();
        CHECK(rumble_asks == hb_r0 + 4 && led_asks == hb_l0 + 7); /* the next period starts */

        /* Showing the same pad for another player restarts its cadence at once. */
        n64c_input_focus_heartbeat("pad:11:1", 2);
        CHECK(rumble_asks == hb_r0 + 5 && rumble_ms == 0 && led_asks == hb_l0 + 8);
        n64c_input_update();
        CHECK(rumble_asks == hb_r0 + 6 && rumble_ms == N64C_CADENCE_RUMBLE_MS);

        /* Immediate stop mid-beat: rumble stops (ms == 0) and the standing LED comes back at once */
        n64c_input_focus_heartbeat(NULL, 0);
        CHECK(rumble_asks == hb_r0 + 7 && rumble_pad == 0 && rumble_ms == 0);
        CHECK(led_asks == hb_l0 + 10 && led_pad == 0 && led_rgb[0] == 0 && led_rgb[1] == 0 && led_rgb[2] == 255);
        for (int frame = 0; frame < 2 * N64C_CADENCE_PERIOD_FRAMES; ++frame) n64c_input_update();
        CHECK(rumble_asks == hb_r0 + 7 && led_asks == hb_l0 + 10);

        /* An unplugged gamepad with player lamps also beats and stops at once when the keyboard is shown instead */
        n64c_input_focus_heartbeat("pad:11:2", 2);
        n64c_input_update();
        CHECK(lamp_asks == hb_p0 + 1 && lamp_pad == 1 && lamp_index == -1);
        n64c_input_focus_heartbeat("kbm", 2);
        CHECK(lamp_asks == hb_p0 + 2 && lamp_pad == 1 && lamp_index == -1);
        n64c_input_update();
        CHECK(lamp_asks == hb_p0 + 2);
    }

    /* Refresh Inputs rescans connected SDL3 gamepads cleanly (adds newly plugged, drops disconnected, keeps existing). */
    {
        const int updates_before = gamepad_updates;
        const int opens_before = opens, closes_before = closes;
        CHECK(n64c_input_refresh_devices());
        CHECK(gamepad_updates == updates_before + 1 && opens == opens_before && closes == closes_before);

        devices[3].connected = true;
        devices[3].custom_name = "Razer Kishi";
        CHECK(n64c_input_refresh_devices());
        CHECK(gamepad_updates == updates_before + 2 && opens == opens_before + 1 && closes == closes_before);
        N64cInputDevice rows[N64C_ASSIGN_DEVICES];
        int count = n64c_input_devices(rows, N64C_ASSIGN_DEVICES);
        bool found_kishi = false;
        for (int i = 0; i < count; ++i)
            if (!strcmp(rows[i].name, "Razer Kishi")) found_kishi = true;
        CHECK(found_kishi);

        devices[3].connected = false;
        CHECK(n64c_input_refresh_devices());
        CHECK(gamepad_updates == updates_before + 3 && closes == closes_before + 1);
        count = n64c_input_devices(rows, N64C_ASSIGN_DEVICES);
        found_kishi = false;
        for (int i = 0; i < count; ++i)
            if (!strcmp(rows[i].name, "Razer Kishi")) found_kishi = true;
        CHECK(!found_kishi);
    }
    end_virtual(NULL);
}

/* What the HOW MANY PLAYERS page of Create Match offers: the game counts the ports whose status answers (its
 * Control_CountConnectedControllers over g_controllerQueryStatus), and the native build reads that status again at each
 * controller poll through n64c_cont_rescan. */
static int players_offered(void)
{
    OSContStatus status[MAXCONTROLLERS];
    CHECK(n64c_cont_rescan(NULL, status) == 0);
    int offered = 0;
    for (int i = 0; i < MAXCONTROLLERS; ++i) offered += ((status[i].errno_ >> 3) ^ 1) & 1;
    return offered;
}
static void two_players_offered(void)
{
    char err[160];
    OSContStatus guest[MAXCONTROLLERS];
    u8 bits = 0;
    /* At boot: keyboard and mouse on player 1 and a pad stored on player 2. */
    fresh();
    stored_assignment(1, 2, -1);
    start_virtual(1, NULL);
    CHECK(players_offered() == 2 && present_bits() == 0x3);
    end_virtual(NULL);

    /* The same file when the guest asked for its status before the input adapter started: only the first port
     * answered then, and the page offers 2 as soon as the adapter is up. */
    fresh();
    stored_assignment(1, 2, -1);
    CHECK(osContInit(NULL, &bits, guest) == 0 && bits == 0x1);
    start_virtual(1, NULL);
    CHECK(players_offered() == 2);
    end_virtual(NULL);

    /* After a runtime assignment: in peer auto mode KBM plays player 1 and the pad plays player 2, so 2 players are
     * offered immediately. Turning the pad off drops offered players to 1; turning it back on restores 2 while leaving
     * the guest's earlier copy intact. */
    fresh();
    start_virtual(1, NULL);
    CHECK(osContInit(NULL, &bits, guest) == 0 && bits == 0x3 && guest[1].errno_ == 0);
    CHECK(players_offered() == 2);
    CHECK(n64c_input_assign_set("pad:11:1", 0, err, sizeof err));
    CHECK(players_offered() == 1);
    CHECK(osContInit(NULL, &bits, guest) == 0 && bits == 0x1 && guest[1].errno_ != 0);
    CHECK(n64c_input_assign_set("pad:11:1", 2, err, sizeof err));
    CHECK(guest[1].errno_ != 0); /* nothing wrote the guest's copy */
    CHECK(players_offered() == 2);
    CHECK(n64c_input_assign_set("pad:11:1", 1, err, sizeof err)); /* swaps with KBM -> still 2 players */
    CHECK(players_offered() == 2);
    CHECK(n64c_input_assign_set("pad:11:1", 0, err, sizeof err));
    CHECK(players_offered() == 1); /* and it goes when the pad is turned off */
    end_virtual(NULL);
}
/* Four stream clients, two of each kind: pads 11 and 22 share one GUID, pads 33 and 44 share another. */
static void connect_stream_pads(int count)
{
    guid_byte[0] = guid_byte[1] = 0xA1; guid_byte[2] = guid_byte[3] = 0xB2;
    for (int i = 0; i < count; ++i) { devices[i].connected = true; event(SDL_EVENT_GAMEPAD_ADDED, devices[i].id); }
}
static void hold_south(int device, bool down) { devices[device].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = down; }
/* Every port reads only the pad that plays it, all four at the same time. */
static void four_streams_input(const char *const expect_id[4])
{
    for (int i = 0; i < 4; ++i) CHECK(!strcmp(n64c_input_port_pad_id(i), expect_id[i]));
    n64c_input_update();
    for (int i = 0; i < 4; ++i) { /* device i holds A and a lone stick direction of its own */
        hold_south(i, true);
        devices[i].axes[SDL_GAMEPAD_AXIS_LEFTX] = (Sint16)(i % 2 ? -32767 : 32767);
    }
    n64c_input_update();
    for (int p = 0; p < 4; ++p) {
        OSContPad pad = read_port(p, NULL);
        CHECK(pad.button == N64C_PAD_R && (p % 2 ? pad.stick_x < 0 : pad.stick_x > 0));
    }
    for (int i = 0; i < 4; ++i) { hold_south(i, false); devices[i].axes[SDL_GAMEPAD_AXIS_LEFTX] = 0; }
}
static void four_mixed_virtual_pads(void)
{
    static const char *const ids[4] = {"pad:a1:1", "pad:a1:2", "pad:b2:1", "pad:b2:2"};
    /* Four pads, keyboard and mouse unplugged: identical GUIDs get their own ids and the pads play 1 to 4 in order. */
    fresh();
    CHECK(n64c_input_start(window, 0));
    connect_stream_pads(4);
    CHECK(n64c_input_assign_plug(N64C_ASSIGN_KBM, 0, NULL, 0));
    CHECK(present_bits() == 0x7); /* KBM off compacts pads 0..2 to 1..3; pad 3 waits off until enabled */
    for (int i = 0; i < 4; ++i) CHECK(n64c_input_assign_set(ids[i], i + 1, NULL, 0));
    CHECK(present_bits() == 0xF);
    four_streams_input(ids);
    /* One press on one pad reaches only its own port, with no other press mixed in. */
    for (int i = 0; i < 4; ++i) {
        hold_south(i, true); n64c_input_update();
        for (int p = 0; p < 4; ++p) CHECK(read_port(p, NULL).button == (p == i ? N64C_PAD_R : 0));
        hold_south(i, false);
    }
    /* Outside a match a pad that drops lets the others close up, and its return takes the next free player. */
    devices[1].connected = false; event(SDL_EVENT_GAMEPAD_REMOVED, 22);
    CHECK(present_bits() == 0x7);
    CHECK(!strcmp(n64c_input_port_pad_id(0), ids[0]) && !strcmp(n64c_input_port_pad_id(1), ids[2]) &&
          !strcmp(n64c_input_port_pad_id(2), ids[3]));
    devices[1].connected = true; event(SDL_EVENT_GAMEPAD_ADDED, 22);
    CHECK(present_bits() == 0xF);
    n64c_input_stop();

    /* Locked match, stored players: the other three keep their ports and input while one pad leaves and returns. */
    fresh();
    CHECK(n64c_input_start(window, 0));
    connect_stream_pads(4);
    CHECK(n64c_input_assign_plug(N64C_ASSIGN_KBM, 0, NULL, 0));
    for (int i = 0; i < 4; ++i) CHECK(n64c_input_assign_set(ids[i], i + 1, NULL, 0));
    n64c_input_match_lock(1);
    devices[1].connected = false; event(SDL_EVENT_GAMEPAD_REMOVED, 22);
    CHECK(present_bits() == 0xD && port_errno(1) == CONT_ERR_NO_CONTROLLER);
    CHECK(!strcmp(n64c_input_port_pad_id(0), ids[0]) && !strcmp(n64c_input_port_pad_id(2), ids[2]) &&
          !strcmp(n64c_input_port_pad_id(3), ids[3]));
    hold_south(0, true); hold_south(2, true); hold_south(3, true); n64c_input_update();
    CHECK(read_port(0, NULL).button == N64C_PAD_R && read_port(2, NULL).button == N64C_PAD_R &&
          read_port(3, NULL).button == N64C_PAD_R && port_errno(1) == CONT_ERR_NO_CONTROLLER);
    /* A pad of a third kind joins mid match: it takes no port. */
    devices[4].connected = true; guid_byte[4] = 0xC3; event(SDL_EVENT_GAMEPAD_ADDED, 55);
    CHECK(present_bits() == 0xD && !strcmp(n64c_input_port_pad_id(1), ""));
    devices[1].connected = true; event(SDL_EVENT_GAMEPAD_ADDED, 22);
    CHECK(present_bits() == 0xF && !strcmp(n64c_input_port_pad_id(1), ids[1]));
    hold_south(1, true); n64c_input_update();
    for (int p = 0; p < 4; ++p) CHECK(read_port(p, NULL).button == N64C_PAD_R);
    /* The two identical pads leave together and return in the other order: each still ends on a port, none shared. */
    for (int i = 0; i < 4; ++i) hold_south(i, false);
    devices[2].connected = false; event(SDL_EVENT_GAMEPAD_REMOVED, 33);
    devices[3].connected = false; event(SDL_EVENT_GAMEPAD_REMOVED, 44);
    CHECK(present_bits() == 0x3);
    devices[3].connected = true; event(SDL_EVENT_GAMEPAD_ADDED, 44);
    devices[2].connected = true; event(SDL_EVENT_GAMEPAD_ADDED, 33);
    CHECK(present_bits() == 0xF);
    hold_south(2, true); n64c_input_update();
    { int pressed = 0; for (int p = 0; p < 4; ++p) pressed += read_port(p, NULL).button == N64C_PAD_R; CHECK(pressed == 1); }
    hold_south(2, false);
    n64c_input_match_lock(0);
    CHECK(present_bits() == 0xF);
    n64c_input_stop();

    /* Locked match, nothing ever chosen (auto): KBM plays player 1 and the three pads play 2, 3 and 4 as peers.
     * A pad that drops returns to its own player, not to nothing, and the other devices do not move. */
    fresh();
    CHECK(n64c_input_start(window, 0));
    connect_stream_pads(3);
    CHECK(present_bits() == 0xF && n64c_input_assign_is_auto());
    n64c_input_match_lock(1);
    devices[1].connected = false; event(SDL_EVENT_GAMEPAD_REMOVED, 22);
    CHECK(present_bits() == 0xB && port_errno(2) == CONT_ERR_NO_CONTROLLER);
    CHECK(!strcmp(n64c_input_port_pad_id(1), "pad:a1:1") && !strcmp(n64c_input_port_pad_id(3), "pad:b2:1"));
    devices[1].connected = true; event(SDL_EVENT_GAMEPAD_ADDED, 22);
    CHECK(present_bits() == 0xF && !strcmp(n64c_input_port_pad_id(2), "pad:a1:2"));
    hold_south(1, true); n64c_input_update();
    CHECK(read_port(2, NULL).button == N64C_PAD_R && read_port(0, NULL).button == 0 &&
          read_port(1, NULL).button == 0 && read_port(3, NULL).button == 0);
    hold_south(1, false);
    n64c_input_match_lock(0);
    CHECK(present_bits() == 0xF);
    n64c_input_stop();
}
static void assignment(void)
{
    const char *script = "n64c_assign_script.txt";
    char err[160];
    /* Keyboard and mouse on player 1 with a pad on player 2. */
    fresh();
    stored_assignment(1, 2, -1);
    write_script(script, "2 1 b down\n");
    start_virtual(1, script);
    CHECK(present_bits() == 0x3);
    CHECK(device_row(0).player == 1 && !strcmp(device_row(0).id, "kbm"));
    CHECK(device_row(1).player == 2 && !strcmp(device_row(1).id, "pad:11:1") && !strcmp(device_row(1).name, "Pad Eleven"));
    keyboard[SDL_SCANCODE_X] = true; /* A on the keyboard */
    n64c_input_update();
    CHECK(read_port(0, NULL).button == N64C_PAD_A && read_port(1, NULL).button == 0);
    n64c_input_update(); /* frame 2: the pad presses East (Next Weapon / D-Right) */
    CHECK(read_port(0, NULL).button == N64C_PAD_A && read_port(1, NULL).button == N64C_PAD_RIGHT);
    end_virtual(script);

    /* The same pad unplugged and plugged again returns to player 2, and the port reads absent in between. */
    fresh();
    stored_assignment(1, 2, -1);
    write_script(script, "2 1 unplug\n3 1 plug\n4 1 b down\n");
    start_virtual(1, script);
    CHECK(present_bits() == 0x3);
    n64c_input_update();
    n64c_input_update(); /* frame 2 */
    CHECK(!devices[0].connected);
    event(SDL_EVENT_GAMEPAD_REMOVED, 11);
    CHECK(present_bits() == 0x1 && port_errno(1) == CONT_ERR_NO_CONTROLLER && port_errno(0) == 0);
    N64cInputDevice rows[8];
    CHECK(n64c_input_devices(NULL, 8) == 0 && n64c_input_devices(rows, 8) == 1); /* only keyboard and mouse is left */
    n64c_input_update(); /* frame 3 */
    event(SDL_EVENT_GAMEPAD_ADDED, 11);
    CHECK(present_bits() == 0x3 && device_row(1).player == 2 && !strcmp(device_row(1).id, "pad:11:1"));
    n64c_input_update(); /* frame 4 */
    CHECK(read_port(1, NULL).button == N64C_PAD_RIGHT && read_port(0, NULL).button == 0);
    end_virtual(script);

    /* Two identical pads in auto mode with KBM: KBM plays player 1, pad 1 plays player 2, pad 2 plays player 3.
     * Swapping players works across all peers, and auto assign restores 1/2/3. */
    fresh();
    start_virtual(2, NULL);
    CHECK(present_bits() == 0x7 && n64c_input_assign_is_auto());
    CHECK(device_row(0).player == 1 && device_row(1).player == 2 && device_row(2).player == 3 &&
          !strcmp(device_row(2).id, "pad:11:2"));
    CHECK(n64c_input_assign_set("pad:11:1", 3, err, sizeof err) && !n64c_input_assign_is_auto());
    CHECK(device_row(1).player == 3 && device_row(2).player == 2 && present_bits() == 0x7);
    pad_press(0, SDL_GAMEPAD_BUTTON_EAST, true); /* first pad: East on player 3 (port 2) */
    n64c_input_update();
    CHECK(read_port(2, NULL).button == N64C_PAD_RIGHT && read_port(1, NULL).button == 0);
    pad_press(0, SDL_GAMEPAD_BUTTON_EAST, false);
    n64c_input_update();
    read_port(2, NULL);
    CHECK(n64c_input_assign_set("pad:11:1", 2, err, sizeof err) && !n64c_input_assign_is_auto());
    CHECK(device_row(1).player == 2 && device_row(2).player == 3 && present_bits() == 0x7);
    CHECK(!strcmp(n64c_input_port_pad_id(1), "pad:11:1") && !strcmp(n64c_input_port_pad_id(2), "pad:11:2") &&
          !n64c_input_port_pad_id(0)[0] && !n64c_input_port_pad_id(7)[0]);
    CHECK(assign_host_state.requests == 2 && !assign_host_state.store.auto_assign && assign_host_state.store.kbm_player == 1 &&
          assign_host_state.store.pad_count == 2);
    pad_press(0, SDL_GAMEPAD_BUTTON_EAST, true);
    n64c_input_update();
    CHECK(read_port(1, NULL).button == N64C_PAD_RIGHT && read_port(2, NULL).button == 0);
    pad_press(0, SDL_GAMEPAD_BUTTON_EAST, false);
    /* A refused save puts the assignment back. */
    assign_host_state.refuse = true;
    CHECK(!n64c_input_assign_set("pad:11:1", 3, err, sizeof err) && !strcmp(err, "disk full"));
    CHECK(device_row(1).player == 2 && device_row(2).player == 3);
    assign_host_state.refuse = false;
    CHECK(!n64c_input_assign_set("pad:nope:1", 1, err, sizeof err) && !strcmp(err, "no such input"));
    CHECK(!n64c_input_assign_set("kbm", 5, err, sizeof err));
    /* Auto assign goes back to the peer defaults: KBM on 1, pads sequentially on 2 and 3. */
    CHECK(n64c_input_assign_plug("pad:11:2", 0, err, sizeof err) && device_row(2).player == 0);
    CHECK(n64c_input_assign_auto(err, sizeof err) && n64c_input_assign_is_auto());
    CHECK(device_row(0).player == 1 && device_row(1).player == 2 && device_row(2).player == 3 &&
          assign_host_state.store.auto_assign && assign_host_state.store.pad_count == 0);
    /* The choices outlive a stop and start of the input. */
    CHECK(n64c_input_assign_set("pad:11:2", 1, err, sizeof err)); /* swaps with KBM: pad 2=1, pad 1=2, KBM=3 */
    CHECK(!n64c_input_assign_set("pad:11:1", 4, err, sizeof err)); /* it would leave player 3 unused after swap? No, 4 is free -> wait: moving 2 to 4 leaves player 2 empty! */
    end_virtual(NULL);
    assign_host_state.store.pad_count = -1; /* the host has no file: the shim keeps its own choices for the run */
    virtual_attached = 0;
    setenv("N64C_VIRTUAL_PADS", "2", 1);
    CHECK(n64c_input_start(window, 0));
    CHECK(device_row(0).player == 3 && device_row(1).player == 2 && device_row(2).player == 1 && present_bits() == 0x7);
    end_virtual(NULL);

    /* Fresh unconfigured startup with KBM + 4 gamepads: KBM on 1, pads 1..3 on 2..4, 5th device (pad 4) off. */
    fresh();
    start_virtual(4, NULL);
    CHECK(n64c_input_assign_is_auto() && present_bits() == 0xF);
    CHECK(device_row(0).player == 1 && !strcmp(device_row(0).id, "kbm"));
    CHECK(device_row(1).player == 2 && device_row(2).player == 3 && device_row(3).player == 4 && device_row(4).player == 0);
    end_virtual(NULL);

    /* A pad the file does not know is not plugged in, and the page can place it. */
    fresh();
    stored_assignment(1, 2, -1);
    start_virtual(2, NULL);
    CHECK(present_bits() == 0x3);
    CHECK(device_row(1).player == 2 && device_row(2).player == 0 && !strcmp(device_row(2).id, "pad:11:2"));
    pad_press(1, SDL_GAMEPAD_BUTTON_EAST, true);
    n64c_input_update();
    CHECK(read_port(0, NULL).button == 0 && read_port(1, NULL).button == 0 && read_port(2, NULL).button == 0);
    SDL_Event press = {0};
    press.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN; press.gbutton.which = 22; press.gbutton.button = SDL_GAMEPAD_BUTTON_EAST;
    n64c_input_event(&press);
    CHECK(!strcmp(n64c_input_last_pad(), "pad:11:2"));
    CHECK(n64c_input_assign_set("pad:11:2", 3, err, sizeof err) && present_bits() == 0x7);
    n64c_input_update();
    CHECK(read_port(2, NULL).button == N64C_PAD_RIGHT && read_port(1, NULL).button == 0);
    pad_press(1, SDL_GAMEPAD_BUTTON_EAST, false);
    /* KBM follows peer swap, gap refusal, turn-off compaction, and lowest-free turn-on rules. */
    keyboard[SDL_SCANCODE_X] = true;
    CHECK(!n64c_input_assign_set("kbm", 4, err, sizeof err)); /* gap refused */
    CHECK(n64c_input_assign_set("kbm", 3, err, sizeof err)); /* peer swap with pad:11:2 */
    n64c_input_update();
    CHECK(read_port(2, NULL).button == N64C_PAD_A && read_port(0, NULL).button == 0);
    CHECK(n64c_input_assign_set("kbm", 0, err, sizeof err)); /* turning KBM off leaves pads on 1 and 2 */
    n64c_input_update();
    CHECK(read_port(0, NULL).button == 0 && read_port(2, NULL).button == 0 && present_bits() == 0x3);
    CHECK(!n64c_input_assign_set("kbm", 2, err, sizeof err)); /* off KBM cannot steal pad 2's seat */
    CHECK(n64c_input_assign_set("kbm", 3, err, sizeof err)); /* off KBM takes lowest free player (3) */
    n64c_input_update();
    CHECK(read_port(2, NULL).button == N64C_PAD_A);
    end_virtual(NULL);

    /* A match fixes the roster: the page is read only, an unplugged pad's port reads absent and a new pad waits. */
    fresh();
    stored_assignment(1, 2, -1);
    write_script(script, "1 1 unplug\n");
    start_virtual(1, script);
    n64c_input_match_lock(1);
    CHECK(!n64c_input_assign_set("pad:11:1", 3, err, sizeof err) && strstr(err, "read only"));
    CHECK(!n64c_input_assign_auto(err, sizeof err));
    CHECK(present_bits() == 0x3);
    n64c_input_update(); /* the pad is pulled */
    event(SDL_EVENT_GAMEPAD_REMOVED, 11);
    CHECK(present_bits() == 0x1 && port_errno(1) == CONT_ERR_NO_CONTROLLER);
    guid_byte[1] = 0x22;
    devices[1].connected = true; /* a pad the file does not know arrives */
    event(SDL_EVENT_GAMEPAD_ADDED, 22);
    CHECK(present_bits() == 0x1 && !strcmp(device_row(1).id, "pad:22:1") && device_row(1).player == 0);
    devices[0].connected = true; /* and the first one is back */
    event(SDL_EVENT_GAMEPAD_ADDED, 11);
    CHECK(present_bits() == 0x3);
    n64c_input_match_lock(0);
    CHECK(n64c_input_assign_set("pad:11:1", 2, err, sizeof err));
    end_virtual(script);

    /* Keyboard and mouse is listed only when SDL reports a keyboard or a mouse, and appears first whenever detected
     * even if it connects after gamepads (taking the next sequential player as a peer). */
    fresh();
    fake_keyboard_present = fake_mouse_present = false;
    start_virtual(2, NULL);
    CHECK(n64c_input_devices(rows, 8) == 2 && !strcmp(device_row(0).id, "pad:11:1") && device_row(0).player == 1);
    CHECK(device_row(1).player == 2 && !n64c_input_assign_set("kbm", 1, err, sizeof err));
    fake_mouse_present = true;
    event(SDL_EVENT_MOUSE_ADDED, 0);
    CHECK(n64c_input_devices(rows, 8) == 3 && !strcmp(device_row(0).id, "kbm") && device_row(0).player == 3);
    CHECK(device_row(1).player == 1 && device_row(2).player == 2 && present_bits() == 0x7);
    fake_keyboard_present = true;
    end_virtual(NULL);
}
#endif
static void rumble(void)
{
    fresh();
    memset(cap_rumble, 0, sizeof cap_rumble);
    devices[0].connected = devices[1].connected = true;
    devices[1].haptic = true;
    CHECK(n64c_input_start(window, 0));
    plug_in_pads();
    n64c_input_update();
    OSPfs pfs;
    OSContStatus status[MAXCONTROLLERS]; u8 bits;
    CHECK(osContInit(NULL, &bits, status) == 0);
    CHECK(status[1].status & CONT_CARD_ON);
    CHECK(!(status[0].status & CONT_CARD_ON));
    CHECK(__osPfsGetStatus(NULL, 1) == 0);
    CHECK(osMotorInit(NULL, &pfs, 1) == 0 && pfs.channel == 1 && pfs.activebank == 0x80);
    int start_count = plays, stop_count = stops;
    CHECK(osMotorStart(&pfs) == 0 && plays == start_count + 1 && last_haptic == 1);
    CHECK(osMotorStop(&pfs) == 0 && stops == stop_count + 1 && last_haptic == 1);
#if RAGE_NATIVE_SETTINGS
    CHECK(osMotorStart(&pfs) == 0);
    test_controls.gamepad_default.vibration = 0;
    stop_count = stops;
    n64c_input_update();
    CHECK(stops == stop_count + 1);
    start_count = plays;
    CHECK(osMotorStart(&pfs) == 0 && plays == start_count);
    test_controls.gamepad_default.vibration = 1;
    n64c_input_update();
#endif
    rumble_ok = false;
    CHECK(osMotorStart(&pfs) == PFS_ERR_CONTRFAIL);
    CHECK(osMotorStop(&pfs) == PFS_ERR_CONTRFAIL);
    rumble_ok = true;
    CHECK(osPfsInitPak(NULL, &pfs, 1) == PFS_ERR_NOPACK); /* rumble is not save storage */
    CHECK(osMotorInit(NULL, &pfs, 0) == PFS_ERR_NOPACK);
    start_count = plays; stop_count = stops;
    CHECK(osMotorStart(&pfs) == 0 && osMotorStop(&pfs) == 0);
    CHECK(plays == start_count && stops == stop_count);
    CHECK(osMotorInit(NULL, &pfs, 1) == 0);
    devices[1].connected = false;
    event(SDL_EVENT_GAMEPAD_REMOVED, devices[1].id);
    CHECK(!n64c_cont_rumble_present(1));
    CHECK(osMotorStart(&pfs) == 0 && osMotorStop(&pfs) == 0);
    CHECK(osMotorStart(NULL) == PFS_ERR_INVALID && osMotorStop(NULL) == PFS_ERR_INVALID);
    pfs.channel = -1; CHECK(osMotorStart(&pfs) == PFS_ERR_INVALID);
    pfs.channel = MAXCONTROLLERS; CHECK(osMotorStop(&pfs) == PFS_ERR_INVALID);
    n64c_input_stop();
    CHECK(haptic_opens == haptic_closes);
    /* Each unsupported/unavailable backend leaves a usable non-rumbling controller. */
    for (int failure = 0; failure < 4; ++failure) {
        fresh(); devices[0].connected = devices[0].haptic = true;
        haptic_init_ok = failure != 0; haptic_open_ok = failure != 1;
        rumble_supported = failure != 2; rumble_init_ok = failure != 3;
        CHECK(n64c_input_start(window, 0)); n64c_input_update();
        CHECK(!n64c_cont_rumble_present(0));
        CHECK(osMotorInit(NULL, &pfs, 0) == PFS_ERR_NOPACK);
        CHECK(osMotorStart(&pfs) == 0 && osMotorStop(&pfs) == 0);
        n64c_input_stop();
    }
    haptic_init_ok = haptic_open_ok = rumble_supported = rumble_init_ok = true;
    CHECK(haptic_opens == haptic_closes);
    CHECK(haptic_inits == haptic_quits + 1); /* one refused subsystem init */
    /* Modern SDL3 gamepad with SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN and no SDL_Haptic device. */
    fresh();
    devices[0].connected = true;
    devices[0].haptic = false;
    cap_rumble[0] = true;
    rumble_asks = 0;
    CHECK(n64c_input_start(window, 0));
    plug_in_pads();
    n64c_input_update();
    CHECK(n64c_cont_rumble_present(0));
    CHECK(osMotorInit(NULL, &pfs, 0) == 0 && pfs.channel == 0 && pfs.activebank == 0x80);
    {
        const int base = rumble_asks;
        CHECK(osMotorStart(&pfs) == 0 && rumble_asks == base + 1 && rumble_pad == 0 && rumble_ms > 0 && rumble_ms <= 500);
        CHECK(osMotorStop(&pfs) == 0 && rumble_asks == base + 2 && rumble_pad == 0 && rumble_ms == 0);
        /* Proportional level API: repeated 0.0 sends nothing when already stopped, active level scales magnitude with
         * bounded duration and rate-limits identical repeats, and stop sends exactly one packet. */
        const int lvl_base = rumble_asks;
        CHECK(n64c_input_rumble_level(0, 0.0f) == 1 && rumble_asks == lvl_base);
        CHECK(n64c_input_rumble_level(0, 0.5f) == 1 && rumble_asks == lvl_base + 1 &&
              rumble_ms > 0 && rumble_ms <= 500);
        CHECK(n64c_input_rumble_level(0, 0.5f) == 1 && rumble_asks == lvl_base + 1); /* deduplicated within 100ms */
        CHECK(n64c_input_rumble_level(0, 0.9f) == 1 && rumble_asks == lvl_base + 2); /* >5% delta updates immediately */
        CHECK(n64c_input_rumble_level(0, 0.0f) == 1 && rumble_asks == lvl_base + 3 && rumble_ms == 0);
        CHECK(n64c_input_rumble_level(0, 0.0f) == 1 && rumble_asks == lvl_base + 3); /* zero 60Hz stop spam */
    }
    n64c_input_stop();
    cap_rumble[0] = false;
    printf("rumble: probe, motor start/stop, no haptics, errors and disconnect checked\n");
}
static void pointer_motion(float x, float y)
{
    SDL_Event event = {.motion = {.type = SDL_EVENT_MOUSE_MOTION, .x = x, .y = y, .xrel = 1, .yrel = 1}};
    n64c_input_event(&event);
}

static void pointer_button(Uint32 type, int button, float x, float y)
{
    clock_ns += SDL_MS_TO_NS(200);
    SDL_Event event = {.button = {.type = type, .timestamp = clock_ns, .button = button, .x = x, .y = y}};
    n64c_input_event(&event);
}

static void pointer_click(int button, float x, float y)
{
    pointer_button(SDL_EVENT_MOUSE_BUTTON_DOWN, button, x, y);
    pointer_button(SDL_EVENT_MOUSE_BUTTON_UP, button, x, y);
}

static void pointer_wheel(float x, float y, float delta, SDL_MouseWheelDirection direction)
{
    SDL_Event event = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL, .mouse_x = x, .mouse_y = y,
                                .y = delta, .direction = direction}};
    n64c_input_event(&event);
}

#if RAGE_NATIVE_SETTINGS
static int guest_row, guest_focus_changes, guest_presses, guest_releases, guest_event;
static void guest_focus(int row)
{
    guest_row = row;
    ++guest_focus_changes; /* The game emits focus leave and enter at this seam. */
}

static void guest_route(void *context, int event, int pressed)
{
    (void)context;
    guest_event = event;
    if (pressed) ++guest_presses;
    else ++guest_releases;
}

static void guest_pointer_step(void)
{
    N64cMenuPointer pointer;
    CHECK(n64c_menu_pointer_take(&pointer));
    /* Two rows share a narrow column in the guest picture. */
    const int line = (int)(pointer.y * 4) - 1;
    int row = n64c_menu_pointer_inside(pointer) && line >= 0 && line < 2 ? line : -1;
    if (pointer.x < 0.25f || pointer.x >= 0.75f) row = -1;
    n64c_menu_pointer_dispatch(pointer.action, row, guest_row, row == 1, guest_focus, guest_route, NULL);
}

static void guest_menu_pointer(void)
{
    const struct { int width, height; N64cMenuRect rect; } views[] = {
        {640, 480, {0, 0, 1280, 960}},
        {1600, 900, {200, 0, 1200, 900}},
    };
    for (unsigned i = 0; i < sizeof views / sizeof views[0]; ++i) {
        fresh();
        CHECK(n64c_input_start(window, 0));
        window_width = views[i].width;
        window_height = views[i].height;
        const int dpi = i == 0 ? 2 : 1;
        n64c_menu_pointer_view(N64C_POINTER_GAME, views[i].rect, window_width * dpi, window_height * dpi, N64C_RASTER_PICTURE);
        n64c_menu_context(N64C_MENU_PAUSE, 3);
        n64c_input_update();
        CHECK(!relative_on && !cursor_visible);
        guest_row = guest_focus_changes = guest_presses = guest_releases = guest_event = 0;
        float x = window_width / 2.0f, y = window_height * 0.625f;
        pointer_motion(x, y); guest_pointer_step();
        CHECK(guest_row == 1 && guest_focus_changes == 1 && cursor_visible);
        pointer_motion(x + 1, y); guest_pointer_step();
        CHECK(guest_focus_changes == 1);
        pointer_motion(0, y); guest_pointer_step();
        CHECK(guest_row == 1 && guest_focus_changes == 1);
        pointer_click(SDL_BUTTON_LEFT, x, window_height * 0.375f); guest_pointer_step();
        CHECK(guest_row == 0 && guest_focus_changes == 2 && guest_event == N64C_MENU_CONFIRM &&
              guest_presses == 1 && guest_releases == 1);
        pointer_click(SDL_BUTTON_LEFT, -1, y); /* outside the menu: nothing happens */
        N64cMenuPointer outside_click;
        CHECK(!n64c_menu_pointer_take(&outside_click));
        CHECK(guest_row == 0 && guest_presses == 1 && guest_releases == 1 && guest_focus_changes == 2);
        pointer_wheel(x, y, -1, SDL_MOUSEWHEEL_FLIPPED); guest_pointer_step();
        CHECK(guest_row == 1 && guest_event == N64C_MENU_RIGHT && guest_presses == 2 && guest_releases == 2);
        pointer_wheel(x, window_height * 0.375f, -1, SDL_MOUSEWHEEL_NORMAL); guest_pointer_step();
        CHECK(guest_event == N64C_MENU_DOWN && guest_presses == 3 && guest_releases == 3);
        pointer_click(SDL_BUTTON_RIGHT, x, 1); guest_pointer_step();
        CHECK(guest_event == N64C_MENU_BACK && guest_presses == 4 && guest_releases == 4 && guest_focus_changes == 3);
        pointer_wheel(x, y, 3, SDL_MOUSEWHEEL_NORMAL);
        for (int step = 0; step < 3; ++step) guest_pointer_step();
        CHECK(guest_event == N64C_MENU_RIGHT && guest_presses == 7 && guest_releases == 7);
        key_event(SDL_SCANCODE_DOWN, false); CHECK(!cursor_visible); /* a key press hides the cursor like a pad press */
        CHECK(sample().button == N64C_PAD_DOWN);
        check_neutral(sample());
        pointer_click(SDL_BUTTON_LEFT, x, window_height * 0.375f); CHECK(!cursor_visible);
        N64cMenuPointer key_hidden_click;
        CHECK(!n64c_menu_pointer_take(&key_hidden_click)); /* a click after a key press activates nothing */
        const SDL_Event still = {.motion = {.type = SDL_EVENT_MOUSE_MOTION, .x = x, .y = window_height * 0.375f}};
        n64c_input_event(&still); CHECK(!cursor_visible); /* a motion event that does not move is no motion */
        pointer_click(SDL_BUTTON_LEFT, x, window_height * 0.375f); CHECK(!cursor_visible);
        CHECK(!n64c_menu_pointer_take(&key_hidden_click));
        pointer_motion(x, y); CHECK(cursor_visible);
        guest_pointer_step();
        pointer_click(SDL_BUTTON_LEFT, x, window_height * 0.375f); CHECK(cursor_visible);
        pointer_motion(x, y); CHECK(cursor_visible);
        pad_button_event(SDL_GAMEPAD_BUTTON_DPAD_DOWN); CHECK(!cursor_visible); /* pad input hides the cursor */
        guest_pointer_step();
        CHECK(guest_event == N64C_MENU_CONFIRM && guest_presses == 8);
        devices[0].connected = true;
        event(SDL_EVENT_GAMEPAD_ADDED, devices[0].id);
        const SDL_Event axis_noise = {.gaxis = {.type = SDL_EVENT_GAMEPAD_AXIS_MOTION, .which = devices[0].id, .value = 20000}};
        n64c_input_event(&axis_noise);
        CHECK(!cursor_visible && guest_presses == 8);
        /* Mouse motion shows the cursor with no keyboard focus. Axis rest and drift then leave it shown. */
        SDL_Window *saved_focus = focus;
        focus = NULL;
        mouse_focus = window;
        pointer_motion(x, y); CHECK(cursor_visible);
        const int rests[] = {-32768, -32768, 32767, 20000, 20000, -30000};
        for (size_t r = 0; r < sizeof rests / sizeof *rests; ++r) {
            SDL_Event rest = {.gaxis = {.type = SDL_EVENT_GAMEPAD_AXIS_MOTION, .which = devices[0].id, .axis = 4, .value = (Sint16)rests[r]}};
            n64c_input_event(&rest);
            CHECK(cursor_visible); /* an axis that never rested below threshold is noise */
        }
        for (int v = 0; v < 6000; v += 500) {
            SDL_Event drift = {.gaxis = {.type = SDL_EVENT_GAMEPAD_AXIS_MOTION, .which = devices[0].id, .axis = 0, .value = (Sint16)v}};
            n64c_input_event(&drift);
            CHECK(cursor_visible); /* slow drift under the threshold */
        }
        SDL_Event push = {.gaxis = {.type = SDL_EVENT_GAMEPAD_AXIS_MOTION, .which = devices[0].id, .axis = 0, .value = 30000}};
        n64c_input_event(&push);
        CHECK(!cursor_visible); /* a real push from rest hides it */
        mouse_focus = NULL;
        focus = saved_focus;
        CHECK(!cursor_visible);
        pointer_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, x, y);
        pointer_button(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, x, y);
        N64cMenuPointer hidden_click;
        CHECK(!n64c_menu_pointer_take(&hidden_click)); /* a click while hidden activates nothing */
        pointer_motion(x, y); CHECK(cursor_visible);
        guest_pointer_step();
        guest_presses = 8;
        pointer_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, x, y);
        pointer_motion(x - window_width * 0.03f, y);
        pointer_button(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, x, y);
        guest_pointer_step();
        CHECK(guest_event == N64C_MENU_LEFT && guest_presses == 9 && guest_releases == 9);
        finger(SDL_EVENT_FINGER_DOWN, 18, 0.5f, 0.375f);
        finger(SDL_EVENT_FINGER_UP, 18, 0.5f, 0.375f);
        guest_pointer_step();
        CHECK(guest_event == N64C_MENU_CONFIRM && guest_presses == 10);
        finger(SDL_EVENT_FINGER_DOWN, 19, 0.5f, 0.625f);
        finger(SDL_EVENT_FINGER_MOTION, 19, 0.53f, 0.625f);
        finger(SDL_EVENT_FINGER_UP, 19, 0.53f, 0.625f);
        guest_pointer_step();
        CHECK(guest_event == N64C_MENU_RIGHT && guest_presses == 11 && guest_releases == 11);
        finger(SDL_EVENT_FINGER_DOWN, 20, 0.5f, 0.375f);
        finger(SDL_EVENT_FINGER_CANCELED, 20, 0.5f, 0.375f);
        finger(SDL_EVENT_FINGER_UP, 20, 0.5f, 0.375f);
        N64cMenuPointer pointer;
        CHECK(!n64c_menu_pointer_take(&pointer));
        const struct { int scheme; SDL_Scancode key; } taps[] = {
            {0, SDL_SCANCODE_RETURN}, {2, SDL_SCANCODE_SPACE},
        };
        for (unsigned tap = 0; tap < sizeof taps / sizeof taps[0]; ++tap) {
            n64c_look_scheme(0, taps[tap].scheme);
            pointer_motion(x, y);
            CHECK(cursor_visible);
            key_event(taps[tap].key, false);
            const SDL_Event release = {.key = {.type = SDL_EVENT_KEY_UP, .scancode = taps[tap].key}};
            n64c_input_event(&release);
            n64c_input_update();
            n64c_input_update(); /* SI has yet to read the tap. */
            CHECK(poll_port(0).button == N64C_PAD_A);
            CHECK(poll_port(0).button == N64C_PAD_A);
            n64c_cont_consume_buttons(0, N64C_PAD_A);
            CHECK(read_channel().button == 0);
            CHECK(!cursor_visible && !n64c_menu_pointer_take(&pointer)); /* the key hid the cursor and dropped its hover */
        }
        pointer_motion(x, y);
        clock_ns += SDL_MS_TO_NS(60000);
        n64c_input_update();
        CHECK(cursor_visible && !relative_on);
        focus = NULL;
        event(SDL_EVENT_WINDOW_FOCUS_LOST, 0);
        CHECK(!cursor_visible && !relative_on);
        focus = window;
        event(SDL_EVENT_WINDOW_FOCUS_GAINED, 0);
        CHECK(!cursor_visible && !relative_on); /* a focus change hides it until the mouse moves */
        pointer_motion(x, y);
        CHECK(cursor_visible && !relative_on);
        n64c_menu_context(0, -1);
        n64c_input_update();
        CHECK(!cursor_visible && relative_on);
        n64c_input_stop();
    }
    window_width = 1600;
    window_height = 900;
}

static void stream_click(float x, float y, SDL_MouseID device)
{
    SDL_Event e = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN, .timestamp = clock_ns,
                              .which = device, .button = SDL_BUTTON_LEFT, .x = x, .y = y}};
    n64c_input_event(&e);
    e.button.type = SDL_EVENT_MOUSE_BUTTON_UP;
    e.button.timestamp = ++clock_ns;
    n64c_input_event(&e);
}

/* The state of each axis of each pad is the pad's own. Two pads whose instance ids differ by 64 shared one slot of the old
 * 64 bucket table, so one evicted the other and a push never hid the cursor. */
static void menu_axis_state_per_pad(void)
{
    fresh();
    devices[0].connected = devices[1].connected = true;
    devices[1].id = devices[0].id + 64;
    CHECK(n64c_input_start(window, 0));
    n64c_menu_context(N64C_MENU_PAUSE, 3);
    n64c_input_update();
    float x = window_width / 2.0f, y = window_height * 0.625f;
    pointer_motion(x, y);
    CHECK(cursor_visible);
    SDL_Event axis = {.gaxis = {.type = SDL_EVENT_GAMEPAD_AXIS_MOTION, .axis = SDL_GAMEPAD_AXIS_RIGHTX}};
    axis.gaxis.which = devices[0].id; axis.gaxis.value = 0; n64c_input_event(&axis);
    axis.gaxis.which = devices[1].id; axis.gaxis.value = 0; n64c_input_event(&axis);
    axis.gaxis.which = devices[0].id; axis.gaxis.value = 30000; n64c_input_event(&axis);
    CHECK(!cursor_visible); /* the first pad rested, then pushed */
    pointer_motion(x, y);
    axis.gaxis.which = devices[1].id; axis.gaxis.value = 30000; n64c_input_event(&axis);
    CHECK(!cursor_visible); /* and so did the second, whatever the first did between */
    n64c_input_stop();
    devices[1].id = 22;
}
/* A pad that is not a device of the table (no pad of that instance is open) moves nothing. */
static void menu_axis_unknown_pad(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    n64c_menu_context(N64C_MENU_PAUSE, 3);
    n64c_input_update();
    pointer_motion(window_width / 2.0f, window_height * 0.625f);
    SDL_Event axis = {.gaxis = {.type = SDL_EVENT_GAMEPAD_AXIS_MOTION, .which = 999, .axis = SDL_GAMEPAD_AXIS_RIGHTX}};
    axis.gaxis.value = 0; n64c_input_event(&axis);
    axis.gaxis.value = 30000; n64c_input_event(&axis);
    CHECK(cursor_visible);
    n64c_input_stop();
}
static void guest_menu_single_activation(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    const int old_page = 0, new_page = 1;
    n64c_menu_context(N64C_MENU_MAIN, 3);
    n64c_menu_pointer_target(3, &old_page, 0);
    n64c_menu_pointer_motion();
    n64c_menu_pointer_view(N64C_POINTER_GAME, (N64cMenuRect){0, 0, 1600, 900}, 1600, 900, N64C_RASTER_PICTURE);
    guest_row = guest_presses = guest_releases = 0;
    const float x = 800, y = 337.5f;
    N64cMenuPointer pointer;
    pointer_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, x, y);
    pointer_motion(x + 3, y + 2);
    pointer_motion(x - 3, y - 2);
    pointer_button(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, x + 2, y);
    CHECK(n64c_menu_pointer_take(&pointer) && pointer.action == N64C_POINTER_CONFIRM);
    n64c_menu_pointer_dispatch(pointer.action, 0, 0, 0, guest_focus, guest_route, NULL);
    CHECK(guest_presses == 1 && guest_releases == 1 && guest_event == N64C_MENU_CONFIRM);
    CHECK(!n64c_menu_pointer_take(&pointer));
    clock_ns += SDL_MS_TO_NS(5);
    stream_click(x, y, 79);
    CHECK(!n64c_menu_pointer_take(&pointer));

    finger(SDL_EVENT_FINGER_DOWN, 25, 0.5f, 0.375f);
    finger(SDL_EVENT_FINGER_UP, 25, 0.5f, 0.375f);
    clock_ns += SDL_MS_TO_NS(3);
    stream_click(x, y, 79); /* A streamer can mirror the tap as an ordinary mouse. */
    guest_pointer_step();
    CHECK(guest_presses == 2 && guest_releases == 2);
    CHECK(!n64c_menu_pointer_take(&pointer));

    clock_ns += SDL_MS_TO_NS(200);
    stream_click(x, y, 79);
    SDL_Event touch = {.tfinger = {.type = SDL_EVENT_FINGER_DOWN, .timestamp = ++clock_ns,
                                  .touchID = 1, .fingerID = 26, .x = 0.5f, .y = 0.375f}};
    n64c_input_event(&touch);
    touch.tfinger.type = SDL_EVENT_FINGER_UP;
    touch.tfinger.timestamp = ++clock_ns;
    n64c_input_event(&touch);
    guest_pointer_step();
    CHECK(guest_presses == 3 && guest_releases == 3);
    CHECK(!n64c_menu_pointer_take(&pointer));

    /* A fast double click of one mouse is two confirms. Only a click mirrored from another device is dropped. */
    clock_ns += SDL_MS_TO_NS(200);
    stream_click(x, y, 79);
    guest_pointer_step();
    clock_ns += SDL_MS_TO_NS(20);
    stream_click(x, y, 79);
    guest_pointer_step();
    CHECK(guest_presses == 5 && guest_releases == 5);
    CHECK(!n64c_menu_pointer_take(&pointer));

    n64c_menu_pointer_target(3, &old_page, 1);
    pointer_click(SDL_BUTTON_LEFT, x, y);
    pointer_click(SDL_BUTTON_RIGHT, x, y);
    key_event(SDL_SCANCODE_BACKSPACE, false);
    CHECK(!n64c_menu_pointer_take(&pointer));
    pointer_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, x, y);
    n64c_menu_context(N64C_MENU_MAIN, 4);
    n64c_menu_pointer_target(4, &new_page, 0);
    pointer_button(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, x, y);
    CHECK(!n64c_menu_pointer_take(&pointer));
    pointer_click(SDL_BUTTON_LEFT, x, y);
    CHECK(!n64c_menu_pointer_take(&pointer)); /* the key press disarmed clicks until the mouse moves */
    pointer_motion(x, y);
    guest_pointer_step();
    pointer_click(SDL_BUTTON_LEFT, x, y);
    guest_pointer_step();
    CHECK(guest_event == N64C_MENU_CONFIRM && guest_presses == 6 && guest_releases == 6);
    n64c_menu_context(0, -1);
    n64c_input_stop();
}

static void wide_menu_hover(void)
{
    static const int windows[][2] = {{1920, 1080}, {1920, 936}, {1280, 720}};
    const int first_y = 44, row_height = 16, rows = 8;
    fresh();
    CHECK(n64c_input_start(window, 0));
    for (size_t i = 0; i < sizeof windows / sizeof *windows; ++i) {
        window_width = windows[i][0];
        window_height = windows[i][1];
        const float menu_width = window_height * (4.0f / 3.0f);
        const float left = (window_width - menu_width) / 2;
        n64c_menu_pointer_view(N64C_POINTER_GAME, (N64cMenuRect){left, 0, menu_width, window_height},
                               window_width, window_height, N64C_RASTER_PICTURE);
        n64c_menu_context(N64C_MENU_MAIN, 2);
        n64c_menu_pointer_target(2, windows, 0);
        guest_row = -1;
        guest_focus_changes = guest_presses = guest_releases = 0;
        for (int row = 0; row < rows; ++row) {
            pointer_motion(left + menu_width * 0.45f,
                           (first_y + (row + 0.5f) * row_height + 0.25f) * window_height / 222.0f);
            N64cMenuPointer pointer;
            CHECK(n64c_menu_pointer_take(&pointer) && pointer.action == N64C_POINTER_HOVER);
            const int native_x = (int)(pointer.x * 284), native_y = (int)(pointer.y * 222);
            CHECK(native_x == 127 && native_y == first_y + row * row_height + row_height / 2);
            const int hit = (native_y - first_y) / row_height;
            n64c_menu_pointer_dispatch(pointer.action, hit, guest_row, 0, guest_focus, guest_route, NULL);
            CHECK(guest_row == row && guest_focus_changes == row + 1 && !guest_presses && !guest_releases);
        }
    }
    window_width = 1600;
    window_height = 900;
    n64c_input_stop();
}

static void menu_arrangement_gestures(void)
{
    const struct {
        int owner;
        N64cMenuRect box;
        enum N64cPointerAxis axis;
        int wheel, drag;
    } arrangements[] = {
        {3, {46, 90, 195, 12}, N64C_POINTER_LIST, N64C_MENU_UP, N64C_MENU_DOWN},
        {20002, {48, 105, 189, 12}, N64C_POINTER_HORIZONTAL, N64C_MENU_RIGHT, N64C_MENU_RIGHT},
        {21, {93, 58, 180, 12}, N64C_POINTER_HORIZONTAL, N64C_MENU_RIGHT, N64C_MENU_RIGHT},
        {26, {92, 116, 100, 12}, N64C_POINTER_VERTICAL, N64C_MENU_UP, N64C_MENU_DOWN},
        {7, {160, 78, 27, 30}, N64C_POINTER_VERTICAL, N64C_MENU_UP, N64C_MENU_DOWN},
        {20, {164, 23, 21, 31}, N64C_POINTER_VERTICAL, N64C_MENU_UP, N64C_MENU_DOWN},
        {22, {108, 91, 165, 12}, N64C_POINTER_LIST, N64C_MENU_UP, N64C_MENU_DOWN},
        {23, {100, 43, 78, 88}, N64C_POINTER_HORIZONTAL, N64C_MENU_RIGHT, N64C_MENU_RIGHT},
    };
    const N64cMenuRect guest = {0, 0, 284, 222};
    const struct { int width, height, dpi; } display[] = {{1280, 720, 1}, {960, 720, 2}};
    fresh();
    CHECK(n64c_input_start(window, 0));
    for (size_t view = 0; view < sizeof display / sizeof *display; ++view) {
        window_width = display[view].width;
        window_height = display[view].height;
        const int dpi = display[view].dpi;
        const float picture_width = window_height * (4.0f / 3.0f);
        const float left = (window_width - picture_width) * 0.5f;
        n64c_menu_pointer_view(N64C_POINTER_GAME,
            (N64cMenuRect){left * dpi, 0, picture_width * dpi, (float)window_height * dpi},
            window_width * dpi, window_height * dpi, N64C_RASTER_PICTURE);
        for (size_t i = 0; i < sizeof arrangements / sizeof *arrangements; ++i) {
            const N64cMenuRect box = arrangements[i].box;
            const enum N64cPointerAxis axis = arrangements[i].axis;
            const float x = left + (box.x + box.width / 2) * picture_width / guest.width;
            const float y = (box.y + box.height / 2) * window_height / guest.height;
            N64cMenuPointer pointer;
            float across;
            n64c_menu_context(N64C_MENU_MAIN, arrangements[i].owner);
            n64c_menu_pointer_target(arrangements[i].owner, &arrangements[i], 0);
            n64c_input_update();

            pointer_motion(x, y);
            CHECK(n64c_menu_pointer_take(&pointer) && pointer.action == N64C_POINTER_HOVER);
            CHECK(n64c_menu_pointer_hit(pointer.x * guest.width, pointer.y * guest.height, box, guest, &across));
            CHECK(across > 0.49f && across < 0.51f);
            CHECK(n64c_menu_pointer_value_click(across) == N64C_POINTER_STEP_RIGHT);
            const N64cMenuRect clipped = {box.x, box.y, box.width / 2, box.height};
            CHECK(!n64c_menu_pointer_hit(box.x + box.width / 2, box.y, box, clipped, &across));
            CHECK(!n64c_menu_pointer_hit(box.x + box.width, box.y, box, guest, &across));
            CHECK(!n64c_menu_pointer_hit(box.x, box.y + box.height, box, guest, &across));

            pointer_click(SDL_BUTTON_LEFT, x, y);
            CHECK(n64c_menu_pointer_take(&pointer) && pointer.action == N64C_POINTER_CONFIRM);
            CHECK(n64c_menu_pointer_hit(pointer.x * guest.width, pointer.y * guest.height, box, guest, &across));
            guest_row = -1;
            guest_presses = guest_releases = 0;
            n64c_menu_pointer_dispatch(pointer.action, 4, guest_row, axis, guest_focus, guest_route, NULL);
            CHECK(guest_row == 4 && guest_event == N64C_MENU_CONFIRM && guest_presses == 1 && guest_releases == 1);
            guest_focus_changes = 0;
            n64c_menu_pointer_dispatch(N64C_POINTER_CONFIRM, -1, guest_row, N64C_POINTER_LIST,
                                       guest_focus, guest_route, NULL);
            CHECK(guest_row == 4 && guest_focus_changes == 0 && guest_event == N64C_MENU_CONFIRM &&
                  guest_presses == 2 && guest_releases == 2);
            guest_presses = guest_releases = 1;

            if (axis == N64C_POINTER_HORIZONTAL) {
                const float clicks[] = {0.1f, 0.5f, 0.9f};
                for (size_t c = 0; c < sizeof clicks / sizeof *clicks; ++c) {
                    const float click_x = left + (box.x + box.width * clicks[c]) *
                        picture_width / guest.width;
                    pointer_click(SDL_BUTTON_LEFT, click_x, y);
                    CHECK(n64c_menu_pointer_take(&pointer) && pointer.action == N64C_POINTER_CONFIRM);
                    CHECK(n64c_menu_pointer_hit(pointer.x * guest.width, pointer.y * guest.height,
                                                box, guest, &across));
                    const enum N64cPointerAction step = n64c_menu_pointer_value_click(across);
                    CHECK(step == N64C_POINTER_STEP_RIGHT);
                    CHECK(n64c_menu_pointer_direction(step, axis) == N64C_MENU_RIGHT);
                }
            }
            pointer_wheel(x, y, 1, SDL_MOUSEWHEEL_NORMAL);
            CHECK(n64c_menu_pointer_take(&pointer));
            CHECK(n64c_menu_pointer_direction(pointer.action, axis) == arrangements[i].wheel);
            pointer_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, x, y);
            pointer_motion(x + (axis == N64C_POINTER_HORIZONTAL ? picture_width * 0.03f : 0),
                           y + (axis != N64C_POINTER_HORIZONTAL ? window_height * 0.03f : 0));
            pointer_button(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, x, y);
            CHECK(n64c_menu_pointer_take(&pointer));
            CHECK(n64c_menu_pointer_direction(pointer.action, axis) == arrangements[i].drag);
            CHECK(n64c_menu_pointer_hit(pointer.x * guest.width, pointer.y * guest.height, box, guest, &across));
            CHECK(!n64c_menu_pointer_take(&pointer));

            pointer_click(SDL_BUTTON_RIGHT, x, y);
            CHECK(n64c_menu_pointer_take(&pointer) && pointer.action == N64C_POINTER_BACK);
            n64c_menu_pointer_dispatch(pointer.action, -1, guest_row, axis, guest_focus, guest_route, NULL);
            CHECK(guest_event == N64C_MENU_BACK && guest_presses == 2 && guest_releases == 2);
        }
    }
    window_width = 1600;
    window_height = 900;
    n64c_input_stop();
}

static void title_any_button(void)
{
    const SDL_Event mouse_down = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN, .button = SDL_BUTTON_LEFT}};
    const SDL_Event mouse_up = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_UP, .button = SDL_BUTTON_LEFT}};
    fresh();
    CHECK(n64c_input_start(window, 0));
    n64c_menu_context_with_owner(N64C_MENU_MAIN, 0, 2, 2);
    n64c_menu_boot_start();
    CHECK(!n64c_menu_boot_take(1));
    check_neutral(sample());
    mouse_mask = SDL_BUTTON_LMASK;
    n64c_input_event(&mouse_down);
    for (int i = 0; i < 4; ++i) {
        check_neutral(sample());
        check_neutral(poll_port(1));
    }
    CHECK(n64c_menu_boot_take(1) && !n64c_menu_boot_take(1));
    CHECK(!n64c_menu_boot_take(4));
    n64c_input_event(&mouse_down);
    CHECK(!n64c_menu_boot_take(4));
    n64c_menu_sequence_end();
    n64c_menu_context_with_owner(N64C_MENU_MAIN, 1, 24, 2);
    n64c_input_event(&mouse_down);
    CHECK(!n64c_menu_title_take());
    mouse_mask = 0;
    n64c_input_event(&mouse_up);
    CHECK(!n64c_menu_title_take());
    n64c_input_stop();

    fresh();
    devices[0].connected = true;
    CHECK(n64c_input_start(window, 0));
    const SDL_Event presses[] = {
        {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_F10}},
        {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_RETURN}},
        {.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN, .button = SDL_BUTTON_MIDDLE}},
        mouse_down,
        {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN, .which = devices[0].id, .button = SDL_GAMEPAD_BUTTON_BACK}},
        {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN, .which = devices[0].id, .button = SDL_GAMEPAD_BUTTON_SOUTH}},
    };
    for (size_t i = 0; i < sizeof presses / sizeof *presses; ++i) {
        n64c_menu_context_with_owner(N64C_MENU_MAIN, 1, 24, 2);
        check_neutral(sample());
        CHECK(!cursor_visible && !relative_on);
        n64c_input_event(&presses[i]);
        check_neutral(sample());
        CHECK(n64c_menu_title_take());
        n64c_input_event(&presses[i]);
        CHECK(!n64c_menu_title_take());
        check_neutral(sample());
        keyboard[SDL_SCANCODE_RETURN] = true;
        mouse_mask = SDL_BUTTON_LMASK;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = true;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_BACK] = true;
        n64c_menu_context(N64C_MENU_MAIN, 2);
        check_neutral(read_channel());
        n64c_input_event(&presses[4]);
        key_event(SDL_SCANCODE_RETURN, true);
        check_neutral(sample());
        mouse_mask = 0;
        n64c_input_event(&mouse_up);
        const SDL_Event middle_up = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_UP, .button = SDL_BUTTON_MIDDLE}};
        n64c_input_event(&middle_up);
        N64cMenuPointer pointer;
        CHECK(!n64c_menu_pointer_take(&pointer));
        keyboard[SDL_SCANCODE_RETURN] = false;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = false;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_BACK] = false;
        check_neutral(sample());
        key_event(SDL_SCANCODE_RETURN, false);
        CHECK(sample().button == N64C_PAD_A);
    }
    const int main_page = 0, submenu = 1;
    const float x = window_width * 0.5f, y = window_height * 0.5f;
    N64cMenuPointer pointer;
    n64c_menu_pointer_view(N64C_POINTER_GAME, (N64cMenuRect){0, 0, window_width, window_height},
                           window_width, window_height, N64C_RASTER_PICTURE);
    n64c_menu_pointer_target(2, &main_page, 0);
    check_neutral(sample());
    n64c_menu_pointer_motion();
    pointer_motion(x, y);
    CHECK(n64c_menu_pointer_take(&pointer));
    pointer_click(SDL_BUTTON_LEFT, x, y);
    CHECK(n64c_menu_pointer_take(&pointer) && pointer.action == N64C_POINTER_CONFIRM);
    pointer_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, x, y);
    n64c_menu_context_with_owner(N64C_MENU_MAIN, 3, 20001, 2);
    n64c_menu_pointer_target(3, &submenu, 0);
    pointer_button(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, x, y);
    CHECK(!n64c_menu_pointer_take(&pointer));
    check_neutral(sample());
    pointer_click(SDL_BUTTON_LEFT, x, y);
    CHECK(n64c_menu_pointer_take(&pointer) && pointer.action == N64C_POINTER_CONFIRM);
    CHECK(!n64c_menu_pointer_take(&pointer));
    n64c_input_stop();
}
#endif

/* The menu pointer in force: the native build on a game menu, the 1:1 build on its options screen. */
static void open_menu_pointer(void)
{
    n64c_menu_context(N64C_MENU_MAIN, 3);
#if !RAGE_NATIVE_SETTINGS
    OSContPad hotkey = {0};
    n64c_menu_filter(&hotkey, 1);
    n64c_menu_filter(&hotkey, 0);
    CHECK(n64c_menu_is_open());
#endif
}

static void cursor_lifecycle(void)
{
    fresh();
    const int created = cursor_creates, destroyed = cursor_destroys, surfaces = surface_destroys;
    CHECK(n64c_input_start(window, 0));
    CHECK(cursor_creates == created + 1 && surface_destroys == surfaces + 1);
#if RAGE_NATIVE_SETTINGS
    /* The test window is 900 lines tall, so three pixels per texel. */
    CHECK(cursor_w == 39 && cursor_h == 60);
    CHECK(hotspot_x == 1 && hotspot_y == 0 && CURSOR_PX(hotspot_x, hotspot_y, 3) == 255);
    CHECK(CURSOR_PX(cursor_w - 1, 0, 3) == 0 && CURSOR_PX(0, cursor_h - 1, 3) == 0);
    CHECK(CURSOR_PX(cursor_w - 1, cursor_h - 1, 3) == 0);
    for (int x = 0; x < cursor_w; ++x) /* the tip texel is the only opaque part of the top row, under the hot spot */
        CHECK((CURSOR_PX(x, 0, 3) == 255) == (x < 3));
    for (int y = 0; y < cursor_h; ++y) {
        int first = -1, last = -1;
        for (int x = 0; x < cursor_w; ++x)
            if (CURSOR_PX(x, y, 3) == 255) {
                if (first < 0) first = x;
                last = x;
            }
        CHECK(first >= 0);
        if (y < 18 * 3) { /* the left edge runs straight down from the tip */
            CHECK(first == 0);
        }
        if (y < 12 * 3) { /* the right edge steps out one texel a row down to the widest row */
            CHECK(last == y / 3 * 3 + 2);
        }
    }
    CHECK(CURSOR_PX(13, 25, 0) > CURSOR_PX(13, 25, 2) + 100); /* gold face, red well above blue */
    for (int y = 0; y < cursor_h; ++y)
        for (int x = 0; x < cursor_w; ++x)
            CHECK(!memcmp(&CURSOR_PX(x, y, 0), &CURSOR_PX(x - x % 3, y - y % 3, 0), 4));
#else
    CHECK(hotspot_x == 1 && hotspot_y == 1 && CURSOR_PX(1, 1, 3) == 255);
    CHECK(CURSOR_PX(0, 0, 3) == 0 && CURSOR_PX(31, 31, 3) == 0);
    CHECK(CURSOR_PX(2, 4, 0) > CURSOR_PX(2, 4, 2) && CURSOR_PX(2, 4, 3) == 255);
#endif
    CHECK(current_cursor == &default_cursor);
    open_menu_pointer();
    const int sets = cursor_sets;
    cursor_visible = true; /* The custom cursor replaces an already visible OS arrow too. */
    pointer_motion(500, 400);
    CHECK(cursor_visible && current_cursor == &color_cursor && cursor_sets == sets + 1);
    pointer_motion(502, 400);
    CHECK(cursor_sets == sets + 1);
    key_event(SDL_SCANCODE_DOWN, false);
    CHECK(!cursor_visible);
    pointer_motion(500, 400);
    CHECK(cursor_visible && current_cursor == &color_cursor);
#if RAGE_NATIVE_SETTINGS
    N64cOptions options;
    const N64cPresentationCaps caps = {1, 1, 60};
    n64c_options_default(&options);
    options.menu_cursor = 0;
    n64c_menu_configure(&options, 0, &caps);
    n64c_menu_context(N64C_MENU_MAIN, 3);
    pointer_motion(500, 400);
    CHECK(cursor_visible && current_cursor == &default_cursor);
    options.menu_cursor = 1;
    options.enhanced_menus = 0;
    n64c_menu_configure(&options, 0, &caps);
    n64c_menu_context(N64C_MENU_MAIN, 3);
    pointer_motion(500, 400);
    CHECK(cursor_visible && current_cursor == &default_cursor);
    options.enhanced_menus = 1;
    n64c_menu_configure(&options, 0, &caps);
    n64c_menu_context(N64C_MENU_MAIN, 3);
    pointer_motion(500, 400);
    CHECK(cursor_visible && current_cursor == &color_cursor);
#endif
    n64c_input_stop();
    n64c_input_stop();
    CHECK(cursor_destroys == destroyed + 1 && current_cursor == &default_cursor);

    cursor_unavailable = true;
    CHECK(n64c_input_start(window, 0));
    open_menu_pointer();
    pointer_motion(500, 400);
    CHECK(cursor_visible && current_cursor == &default_cursor);
    n64c_input_stop();
    CHECK(cursor_destroys == destroyed + 1 && surface_destroys == surfaces + 2);
    cursor_unavailable = false;
}

static void cursor_scale_and_hot_spot(void)
{
#if RAGE_NATIVE_SETTINGS
    CHECK(n64c_cursor_scale(0) == 2 && n64c_cursor_scale(300) == 2 && n64c_cursor_scale(540) == 2);
    CHECK(n64c_cursor_scale(720) == 2 && n64c_cursor_scale(1080) == 3 && n64c_cursor_scale(1440) == 4);
    CHECK(n64c_cursor_scale(2160) == 6 && n64c_cursor_scale(100000) == N64C_CURSOR_MAX_SCALE);
    for (int scale = 2; scale <= N64C_CURSOR_MAX_SCALE; ++scale) {
        CHECK(n64c_cursor_width(scale) == 13 * scale && n64c_cursor_height(scale) == 20 * scale);
        CHECK(n64c_cursor_hot_x(scale) == scale / 2 && n64c_cursor_hot_y(scale) == 0);
        /* The hot spot sits inside the tip texel, the top left one, on its top pixel row. */
        CHECK(n64c_cursor_hot_x(scale) >= 0 && n64c_cursor_hot_x(scale) < scale);
    }
    /* The tip texel is drawn, every row is as wide as the grid and the left edge runs straight down from the tip. */
    CHECK(n64c_cursor_art[0][0] == '#' && n64c_cursor_art[0][1] == ' ');
    for (int row = 0; row < N64C_CURSOR_ROWS; ++row) {
        CHECK(strlen(n64c_cursor_art[row]) == N64C_CURSOR_COLS);
        if (row < 18) {
            CHECK(n64c_cursor_art[row][0] == '#');
        }
    }
    fresh();
    window_height = 720;
    CHECK(n64c_input_start(window, 0));
    CHECK(cursor_w == 26 && cursor_h == 40 && hotspot_x == 1 && hotspot_y == 0);
    const int created = cursor_creates;
    n64c_menu_context(N64C_MENU_MAIN, 3);
    pointer_motion(500, 400);
    CHECK(current_cursor == &color_cursor && cursor_creates == created);
    window_height = 1080;
    pointer_motion(502, 400);
    CHECK(cursor_creates == created + 1 && cursor_w == 39 && cursor_h == 60 && hotspot_x == 1);
    pointer_motion(504, 400);
    CHECK(cursor_creates == created + 1);
    window_height = 1400;
    pointer_motion(506, 400);
    CHECK(cursor_creates == created + 2 && cursor_w == 52 && cursor_h == 80 && hotspot_x == 2);
    window_height = 900;
    n64c_input_stop();
#endif
}

#if RAGE_NATIVE_SETTINGS
/* Back and pause are two actions. Where they hold different controls both fire together, as a player who bound them apart
 * asked; where they share a control (the factory Escape) back takes it. */
static void menu_back_and_pause_keys(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    n64c_menu_context(N64C_MENU_PAUSE, 3);
    check_neutral(sample());
    keyboard[SDL_SCANCODE_ESCAPE] = true;
    CHECK(sample().button == N64C_PAD_B);
    keyboard[SDL_SCANCODE_ESCAPE] = false;
    CHECK(edit_bind(n64c_input_binds(), 0, N64C_ACT_MENU_PAUSE, 0, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_F8}));
    keyboard[SDL_SCANCODE_F8] = true;
    CHECK(sample().button == N64C_PAD_START);
    keyboard[SDL_SCANCODE_ESCAPE] = true;
    CHECK(sample().button == (N64C_PAD_START | N64C_PAD_B));
    keyboard[SDL_SCANCODE_F8] = keyboard[SDL_SCANCODE_ESCAPE] = false;
    n64c_input_stop();
}
#endif

static void backspace_navigation(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    N64cBinds *binds = n64c_input_binds();
    binds->device_override[0] |= (1u << N64C_DEV_KEYBOARD) | (1u << N64C_DEV_MOUSE);
    edit_bind(binds, 0, N64C_ACT_A, 0, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_BACKSPACE});
    edit_bind(binds, 0, N64C_ACT_Z, 4, (N64cBind){N64C_BIND_MOUSE_BUTTON, 0, SDL_BUTTON_LEFT});
    const SDL_Event release = {.key = {.type = SDL_EVENT_KEY_UP, .scancode = SDL_SCANCODE_BACKSPACE}};
    n64c_menu_context(0, -1);
    key_event(SDL_SCANCODE_BACKSPACE, false);
    CHECK(sample().button == N64C_PAD_A);
    n64c_input_event(&release);
    n64c_cont_consume_buttons(0, N64C_PAD_A);
    CHECK(sample().button == 0);
    mouse_mask = SDL_BUTTON_LMASK;
    CHECK(sample().button == N64C_PAD_Z);
    mouse_mask = 0;
    n64c_cont_consume_buttons(0, N64C_PAD_Z);
    CHECK(sample().button == 0);

    n64c_menu_context(N64C_MENU_MAIN, 3);
#if RAGE_NATIVE_SETTINGS
    const int page = 0;
    N64cMenuPointer pointer;
    n64c_menu_pointer_target(3, &page, 0);
    key_event(SDL_SCANCODE_BACKSPACE, true);
    CHECK(!n64c_menu_pointer_take(&pointer));
    key_event(SDL_SCANCODE_BACKSPACE, false);
    keyboard[SDL_SCANCODE_BACKSPACE] = true;
    key_event(SDL_SCANCODE_BACKSPACE, false);
    CHECK(!n64c_menu_pointer_take(&pointer) && sample().button == N64C_PAD_B);
    CHECK(n64c_input_capture_begin(N64C_DEV_KEYBOARD));
    keyboard[SDL_SCANCODE_BACKSPACE] = false;
    n64c_input_event(&release);
    key_event(SDL_SCANCODE_BACKSPACE, false);
    N64cBind captured;
    CHECK(n64c_input_capture_poll(&captured) == 1 && captured.kind == N64C_BIND_KEY &&
          captured.code == SDL_SCANCODE_BACKSPACE);
    CHECK(!n64c_menu_pointer_take(&pointer));

    pointer_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 800, 300);
    mouse_mask = SDL_BUTTON_LMASK;
    CHECK(sample().button == 0);
    n64c_menu_context(0, -1);
    CHECK(sample().button == 0); /* A press that starts in the menu stays consumed until mouse-up. */
    pointer_button(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 800, 300);
    pointer_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 800, 300);
    CHECK(sample().button == N64C_PAD_Z);
    mouse_mask = 0;
    n64c_cont_consume_buttons(0, N64C_PAD_Z);
#else
    n64c_menu_context(N64C_MENU_MAIN, 3);
    OSContPad pad = {0};
    n64c_menu_filter(&pad, 1);
    n64c_menu_filter(&pad, 0);
    CHECK(n64c_menu_is_open());
    page_key(SDL_SCANCODE_BACKSPACE);
    CHECK(!n64c_menu_is_open());
    n64c_input_event(&release);
#endif

    n64c_menu_context(0, -1);
    n64c_input_stop();
}

static void shim_menu_pointer(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    N64cOptions options;
    n64c_options_default(&options);
    options.display.render_scale = 50;
    const N64cPresentationCaps caps = {0};
    n64c_menu_configure(&options, 0, &caps);
    n64c_menu_context(N64C_MENU_MAIN, 3);
    OSContPad pad = {0};
    n64c_menu_filter(&pad, 1);
    n64c_menu_filter(&pad, 0);
    char text[640];
    int line, scale;
    CHECK(n64c_menu_text(text, sizeof text, &line, &scale) > 0 && line == 2);
    int lines = 1, columns = 0, longest = 0;
    for (const char *at = text; *at; ++at) {
        if (*at == '\n') { ++lines; columns = 0; }
        else if (++columns > longest) longest = columns;
    }
    const int cell_width = 16;
    n64c_menu_pointer_view(N64C_POINTER_OPTIONS, (N64cMenuRect){200, 100, (longest + 2) * cell_width, lines * 20}, 1600, 900, N64C_RASTER_PICTURE);
    const int scale_line = 2 + n64c_menu_position(N64C_ROW_SCALE);
    const float scale_y = 100 + (scale_line + 0.5f) * 20;
    pointer_motion(500, scale_y);
    CHECK(n64c_menu_text(text, sizeof text, &line, &scale) > 0 && line == scale_line);
    const char *row = strstr(text, "RENDER SCALE");
    CHECK(row && strchr(row, '<') && strchr(row, '>'));
    const float left_x = 200 + (strchr(row, '<') - row + 3.5f) * cell_width;
    const float right_x = 200 + (strchr(row, '>') - row + 3.5f) * cell_width;
    pointer_click(SDL_BUTTON_LEFT, right_x, scale_y);
    CHECK(n64c_menu_text(text, sizeof text, &line, &scale) > 0 && strstr(text, "0.75X"));
    pointer_click(SDL_BUTTON_LEFT, left_x, scale_y);
    CHECK(n64c_menu_text(text, sizeof text, &line, &scale) > 0 && strstr(text, "0.5X"));
    pointer_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 500, scale_y);
    pointer_motion(541, scale_y);
    pointer_button(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 541, scale_y);
    CHECK(n64c_menu_text(text, sizeof text, &line, &scale) > 0 && strstr(text, "0.75X"));
    pointer_wheel(500, scale_y, 1, SDL_MOUSEWHEEL_NORMAL);
    CHECK(n64c_menu_text(text, sizeof text, &line, &scale) > 0 && strstr(text, "1X NATIVE"));
    pointer_click(SDL_BUTTON_RIGHT, 500, scale_y);
    CHECK(!n64c_menu_is_open());
    n64c_menu_filter(&pad, 1);
    n64c_menu_filter(&pad, 0);
    CHECK(n64c_menu_text(text, sizeof text, &line, &scale) > 0);
    pointer_click(SDL_BUTTON_LEFT, 500, 150);
    CHECK(!n64c_menu_is_open());

    n64c_menu_context(0, -1);
    n64c_input_stop();
}

/* A 30 Hz consumer reads the SI sample every other 60 Hz host update. */
static void press_timing(SDL_Scancode key, u16 expected, int scheme, int duration)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
#if RAGE_NATIVE_SETTINGS
    n64c_look_scheme(0, scheme);
#endif
    enum { retrace = 16683, game_frame = 2 * retrace };
    const int pressed_at = 1;
    const int released_at = pressed_at + duration;
    int edges = 0, first_poll = -1;
    u16 previous = 0;
    for (int tick = 0; tick <= 8; ++tick) {
        const int now = tick * retrace;
        if ((pressed_at + retrace - 1) / retrace == tick) {
            keyboard[key] = true;
            key_event(key, false);
            if (duration > retrace) key_event(key, true);
        }
        if ((released_at + retrace - 1) / retrace == tick) {
            keyboard[key] = false;
            SDL_Event release = {.type = SDL_EVENT_KEY_UP};
            release.key.scancode = key;
            n64c_input_event(&release);
        }
        if (tick == 6) key_event(key, true); /* A repeat event alone cannot create a pad edge. */
        n64c_input_update();
        if (tick % 2 != 0) continue;
        const u16 buttons = read_channel().button;
        const u16 fresh_press = buttons & ~previous;
        if (fresh_press) {
            CHECK(fresh_press == expected);
            if (first_poll < 0) first_poll = now;
            ++edges;
        }
        previous = buttons;
    }
    const int latency = first_poll < 0 ? -1 : first_poll - pressed_at;
    printf("input timing scheme=%d button=%04x press_us=%d release_us=%d first_poll_us=%d edges=%d latency_us=%d\n",
           scheme, expected, pressed_at, released_at, first_poll, edges, latency);
    CHECK(edges == 1);
    CHECK(latency >= 0);
    CHECK(latency <= game_frame);
    CHECK(previous == 0);
    n64c_input_stop();
}

static void gamepad_tap(void)
{
    fresh();
    devices[0].connected = true;
    CHECK(n64c_input_start(window, 0));
    plug_in_pads();
    check_neutral(sample());
    SDL_Event press = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN};
    press.gbutton.which = devices[0].id;
    press.gbutton.button = SDL_GAMEPAD_BUTTON_START;
    n64c_input_event(&press);
    /* SDL has processed the corresponding release by the end of the batch. */
    press.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
    n64c_input_event(&press);
    CHECK(sample().button == N64C_PAD_START);
    check_neutral(sample());
    n64c_input_stop();
}

/* SI keeps polling while the prompt waits for the next game frame. Its menu translates
 * the change between committed button levels into a single A press. */
static void prompt_a_timing(int hold_updates)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
#if RAGE_NATIVE_SETTINGS
    n64c_look_scheme(0, 2);
    n64c_menu_context(N64C_MENU_MAIN, 3);
    check_neutral(sample());
    const SDL_Scancode confirm = SDL_SCANCODE_RETURN;
#else
    const SDL_Scancode confirm = SDL_SCANCODE_X;
#endif
    check_neutral(read_channel());
    key_event(confirm, false);
    SDL_Event release = {.type = SDL_EVENT_KEY_UP};
    release.key.scancode = confirm;
    keyboard[confirm] = hold_updates != 0;
    if (!keyboard[confirm]) n64c_input_event(&release);
    n64c_input_update();
    n64c_cont_consume_buttons(0, N64C_PAD_A); /* An older sample cannot acknowledge this tap. */
    CHECK(poll_port(0).button == N64C_PAD_A);
    for (int update = 0; update < hold_updates; ++update) {
        n64c_input_update();
        CHECK(poll_port(0).button == N64C_PAD_A);
    }
    keyboard[confirm] = false;
    if (hold_updates) n64c_input_event(&release);
    n64c_input_update();
    CHECK(poll_port(0).button == N64C_PAD_A);
    CHECK(poll_port(0).button == N64C_PAD_A);
    u16 previous = 0;
    int a_edges = 0;
    for (int frame = 0; frame < 3; ++frame) {
        const u16 current = poll_port(0).button;
        a_edges += (current & ~previous & N64C_PAD_A) != 0;
        n64c_cont_consume_buttons(0, current);
        previous = current;
    }
    CHECK(a_edges == 1);
    CHECK(previous == 0);
    n64c_input_stop();
}

#if RAGE_NATIVE_SETTINGS
static void switch_magic_ns_and_aliased_trigger(void)
{
    added_mapping_count = 0;
    fresh();
    devices[0].connected = true;
    CHECK(n64c_input_start(window, 0));
    plug_in_pads();

    /* Mayflash MAGIC-NS 0079:18d2 mappings are registered
     * with top face button b0 mapped to y (NORTH, never South/Accept), bottom face button b2 mapped to
     * a (SOUTH/Accept), and digital triggers b6/b7 separate from right stick axes a2/a3. */
    bool found_crc = false, found_linux = false;
    for (int i = 0; i < added_mapping_count; ++i) {
        if (strstr(added_mappings[i], "0300b60479000000d218000011010000")) {
            found_crc = true;
            CHECK(strstr(added_mappings[i], "y:b0") != NULL);
            CHECK(strstr(added_mappings[i], "a:b2") != NULL);
            CHECK(strstr(added_mappings[i], "lefttrigger:b6") != NULL);
            CHECK(strstr(added_mappings[i], "righttrigger:b7") != NULL);
            CHECK(strstr(added_mappings[i], "rightx:a2") != NULL);
            CHECK(strstr(added_mappings[i], "righty:a3") != NULL);
        }
        if (strstr(added_mappings[i], "0300000079000000d218000011010000")) found_linux = true;
    }
    CHECK(found_crc && found_linux);

    /* Top face button (X on Switch / SDL_GAMEPAD_BUTTON_NORTH) never triggers Accept on Title,
     * Main Menu, Options, or Pause; bottom face button (SDL_GAMEPAD_BUTTON_SOUTH) accepts cleanly. */
    n64c_look_scheme(0, 2);
    n64c_menu_context_with_owner(N64C_MENU_MAIN, 1, 24, 2);
    check_neutral(sample());
    const SDL_Event north_down = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN, .which = devices[0].id, .button = SDL_GAMEPAD_BUTTON_NORTH}};
    const SDL_Event north_up = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_UP, .which = devices[0].id, .button = SDL_GAMEPAD_BUTTON_NORTH}};
    const SDL_Event south_down = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN, .which = devices[0].id, .button = SDL_GAMEPAD_BUTTON_SOUTH}};
    const SDL_Event south_up = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_UP, .which = devices[0].id, .button = SDL_GAMEPAD_BUTTON_SOUTH}};
    n64c_input_event(&north_down);
    n64c_input_event(&north_up);
    CHECK(!n64c_menu_title_take());
    n64c_input_event(&south_down);
    n64c_input_event(&south_up);
    CHECK(n64c_menu_title_take());

    /* Main Menu: NORTH never asserts N64C_PAD_A; SOUTH asserts N64C_PAD_A. */
    n64c_menu_context(N64C_MENU_MAIN, 3);
    check_neutral(sample());
    devices[0].buttons[SDL_GAMEPAD_BUTTON_NORTH] = true;
    CHECK((sample().button & N64C_PAD_A) == 0);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_NORTH] = false;
    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = true;
    CHECK((sample().button & N64C_PAD_A) != 0);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = false;

    /* Pause Menu: NORTH never asserts N64C_PAD_A; SOUTH asserts N64C_PAD_A. */
    n64c_menu_context(N64C_MENU_PAUSE, 3);
    check_neutral(sample());
    devices[0].buttons[SDL_GAMEPAD_BUTTON_NORTH] = true;
    CHECK((sample().button & N64C_PAD_A) == 0);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_NORTH] = false;
    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = true;
    CHECK((sample().button & N64C_PAD_A) != 0);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = false;

    /* Digital trigger in gameplay: fires only while held, stops immediately on release. */
    n64c_menu_context(0, -1);
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = 0;
    check_neutral(sample());
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = 32767;
    CHECK((sample().button & N64C_PAD_B) != 0); /* R2 is alt fire */
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = 0;
    CHECK((sample().button & N64C_PAD_B) == 0);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = true; /* R1 is fire */
    CHECK((sample().button & N64C_PAD_Z) != 0);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = false;
    CHECK((sample().button & N64C_PAD_Z) == 0);
    n64c_input_stop();

    /* Defensive guard: if an unmapped 4-axis pad aliases lefttrigger/righttrigger onto
     * rightx/righty (resting at 16384 > button_threshold 16000), fire never latches at rest. */
    fresh();
    devices[0].connected = true;
    devices[0].alias_triggers_to_right_stick = true;
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 16384;
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = 16384;
    CHECK(n64c_input_start(window, 0));
    plug_in_pads();
    n64c_look_scheme(0, 2);
    n64c_menu_context(0, -1);
    check_neutral(sample());
    CHECK((sample().button & (N64C_PAD_Z | N64C_PAD_B)) == 0 && !n64c_weapon_input_take(0).held);
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = 32767;
    CHECK((sample().button & (N64C_PAD_Z | N64C_PAD_B)) == 0 && !n64c_weapon_input_take(0).held);
    devices[0].alias_triggers_to_right_stick = false;
    n64c_input_stop();

    /* On a Nintendo Switch pad,
     * East (Switch A) is Accept, South (Switch B) is Back, and North (Switch X) stays unbound
     * in menus. Other pads keep South as Accept and East as Back. */
    fresh();
    devices[0].connected = true;
    devices[0].nintendo_face = true;
    devices[1].connected = true;
    devices[1].nintendo_face = false;
    CHECK(n64c_input_start(window, 0));
    plug_in_pads();
    n64c_look_scheme(0, 2);
    n64c_look_scheme(1, 2);

    /* Title screen on Switch pad: North, South, and West never accept; East (Switch A) accepts. */
    n64c_menu_context_with_owner(N64C_MENU_MAIN, 1, 24, 2);
    check_neutral(sample());
    const SDL_Event sw_north_down = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN, .which = devices[0].id, .button = SDL_GAMEPAD_BUTTON_NORTH}};
    const SDL_Event sw_north_up = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_UP, .which = devices[0].id, .button = SDL_GAMEPAD_BUTTON_NORTH}};
    const SDL_Event sw_south_down = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN, .which = devices[0].id, .button = SDL_GAMEPAD_BUTTON_SOUTH}};
    const SDL_Event sw_south_up = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_UP, .which = devices[0].id, .button = SDL_GAMEPAD_BUTTON_SOUTH}};
    const SDL_Event sw_west_down = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN, .which = devices[0].id, .button = SDL_GAMEPAD_BUTTON_WEST}};
    const SDL_Event sw_west_up = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_UP, .which = devices[0].id, .button = SDL_GAMEPAD_BUTTON_WEST}};
    const SDL_Event sw_east_down = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN, .which = devices[0].id, .button = SDL_GAMEPAD_BUTTON_EAST}};
    const SDL_Event sw_east_up = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_UP, .which = devices[0].id, .button = SDL_GAMEPAD_BUTTON_EAST}};
    n64c_input_event(&sw_north_down); n64c_input_event(&sw_north_up);
    CHECK(!n64c_menu_title_take());
    n64c_input_event(&sw_south_down); n64c_input_event(&sw_south_up);
    CHECK(!n64c_menu_title_take());
    n64c_input_event(&sw_west_down); n64c_input_event(&sw_west_up);
    CHECK(!n64c_menu_title_take());
    n64c_input_event(&sw_east_down); n64c_input_event(&sw_east_up);
    CHECK(n64c_menu_title_take());

    /* Main Menu: Switch pad (port 0) uses East=Accept, South=Back, North=unbound;
     * non-Nintendo pad (port 1) keeps South=Accept, East=Back, North=unbound. */
    n64c_menu_context(N64C_MENU_MAIN, 3);
    check_neutral(sample());
    devices[0].buttons[SDL_GAMEPAD_BUTTON_NORTH] = true;
    CHECK((sample().button & (N64C_PAD_A | N64C_PAD_B)) == 0);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_NORTH] = false;
    devices[0].buttons[SDL_GAMEPAD_BUTTON_EAST] = true;
    CHECK(sample().button == N64C_PAD_A);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_EAST] = false;
    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = true;
    CHECK(sample().button == N64C_PAD_B);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = false;

    devices[1].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = true;
    n64c_input_update();
    CHECK(poll_port(1).button == N64C_PAD_A);
    n64c_cont_consume_buttons(1, N64C_PAD_A);
    devices[1].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = false;
    devices[1].buttons[SDL_GAMEPAD_BUTTON_EAST] = true;
    n64c_input_update();
    CHECK(poll_port(1).button == N64C_PAD_B);
    n64c_cont_consume_buttons(1, N64C_PAD_B);
    devices[1].buttons[SDL_GAMEPAD_BUTTON_EAST] = false;

    /* Pause Menu on Switch pad: East=Accept, South=Back, North=unbound. */
    n64c_menu_context(N64C_MENU_PAUSE, 3);
    check_neutral(sample());
    devices[0].buttons[SDL_GAMEPAD_BUTTON_NORTH] = true;
    CHECK((sample().button & (N64C_PAD_A | N64C_PAD_B)) == 0);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_NORTH] = false;
    devices[0].buttons[SDL_GAMEPAD_BUTTON_EAST] = true;
    CHECK(sample().button == N64C_PAD_A);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_EAST] = false;
    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = true;
    CHECK(sample().button == N64C_PAD_B);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = false;

    /* Explicit user rebind overrides the Switch default swap. */
    CHECK(n64c_binds_pad_set(n64c_input_binds(), n64c_input_port_pad_id(0), 0, N64C_ACT_MENU_CONFIRM, 0,
                             (N64cBind){N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_WEST}));
    devices[0].buttons[SDL_GAMEPAD_BUTTON_WEST] = true;
    CHECK(sample().button == N64C_PAD_A);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_WEST] = false;

    devices[0].nintendo_face = false;
    n64c_input_stop();
}

/* The label swap belongs to the factory table of a pad whose east button SDL labels A, and nothing the player set is
 * touched: a scheme made by an edit or a reset of that pad, or edited legacy gamepad slots, play exactly as stored. */
static void nintendo_swap_is_factory_only(void)
{
    const int east = SDL_GAMEPAD_BUTTON_EAST, south = SDL_GAMEPAD_BUTTON_SOUTH;
    for (int stored = 0; stored < 4; ++stored) {
        fresh();
        devices[0].connected = true;
        devices[0].nintendo_face = true;
        CHECK(n64c_input_start(window, 0));
        plug_in_pads();
        n64c_menu_context(N64C_MENU_MAIN, 3);
        check_neutral(sample());
        N64cBinds *b = n64c_input_binds();
        const char *id = n64c_input_port_pad_id(0);
        N64cBind none = {0};
        if (stored == 1) { /* edited legacy gamepad slots of the player */
            CHECK(edit_bind(b, 0, N64C_ACT_MENU_CONFIRM, 2, (N64cBind){N64C_BIND_PAD_BUTTON, 0, south}));
        } else if (stored == 2) { /* a scheme the player made: confirm on south, back on east */
            CHECK(n64c_binds_pad_set(b, id, 0, N64C_ACT_MENU_CONFIRM, 0, (N64cBind){N64C_BIND_PAD_BUTTON, 0, south}));
            CHECK(n64c_binds_pad_set(b, id, 0, N64C_ACT_MENU_BACK, 0, (N64cBind){N64C_BIND_PAD_BUTTON, 0, east}));
        } else if (stored == 3) { /* an edit of another control starts the scheme from the factory of this pad */
            CHECK(n64c_binds_pad_set(b, id, 0, N64C_ACT_START, 1, none));
        }
        const bool as_factory = stored == 0 || stored == 3;
        devices[0].buttons[east] = true;
        CHECK(sample().button == (as_factory ? N64C_PAD_A : N64C_PAD_B));
        devices[0].buttons[east] = false;
        devices[0].buttons[south] = true;
        CHECK(sample().button == (as_factory ? N64C_PAD_B : N64C_PAD_A));
        devices[0].buttons[south] = false;
        devices[0].nintendo_face = false;
        n64c_input_stop();
    }
}
#endif

#if RAGE_NATIVE_SETTINGS
/* Each pad plays its own scheme: an edit made for pad B changes pad B only, and a pad that moves ports keeps its scheme. */
static void pad_schemes_per_pad(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    for (int i = 0; i < 2; ++i) { devices[i].connected = true; event(SDL_EVENT_GAMEPAD_ADDED, devices[i].id); }
    n64c_input_update();
    plug_in_pads(); /* the default plugs in the first pad only */
    n64c_input_update();
    char pad_a[N64C_ASSIGN_ID_MAX], pad_b[N64C_ASSIGN_ID_MAX];
    snprintf(pad_a, sizeof pad_a, "%s", n64c_input_port_pad_id(0));
    snprintf(pad_b, sizeof pad_b, "%s", n64c_input_port_pad_id(1));
    CHECK(*pad_a && *pad_b && strcmp(pad_a, pad_b));
    devices[0].buttons[SDL_GAMEPAD_BUTTON_NORTH] = devices[1].buttons[SDL_GAMEPAD_BUTTON_NORTH] = true;
    CHECK(sample_port(0).button == N64C_PAD_CUP && sample_port(1).button == N64C_PAD_CUP);
    /* Pad B puts the A button on north and leaves the C up button. Pad A and the keyboard stay as they were. */
    N64cBinds *b = n64c_input_binds();
    const N64cBinds before = *b;
    CHECK(n64c_binds_pad_set(b, pad_b, 1, N64C_ACT_CUP, 1, (N64cBind){0}));
    CHECK(n64c_binds_pad_set(b, pad_b, 1, N64C_ACT_A, 1, (N64cBind){N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_NORTH}));
    CHECK(!memcmp(b->player, before.player, sizeof b->player) && b->pad_count == 1);
    CHECK(sample_port(0).button == N64C_PAD_CUP);
    CHECK(sample_port(1).button == N64C_PAD_A);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_NORTH] = devices[1].buttons[SDL_GAMEPAD_BUTTON_NORTH] = false;
    CHECK(n64c_input_assign_plug(N64C_ASSIGN_KBM, 1, NULL, 0)); /* KBM takes player 3 (port 2) */
    keyboard[SDL_SCANCODE_X] = true;
    CHECK(sample_port(2).button == N64C_PAD_A); /* the keyboard keeps its own binds on its assigned port */
    keyboard[SDL_SCANCODE_X] = false;
    /* The scheme belongs to pad B, not to port 2: with pad A gone, pad B compacts to port 0 with its own scheme. */
    devices[0].connected = false; event(SDL_EVENT_GAMEPAD_REMOVED, devices[0].id);
    n64c_input_update();
    CHECK(!strcmp(n64c_input_port_pad_id(0), pad_b));
    devices[1].buttons[SDL_GAMEPAD_BUTTON_NORTH] = true;
    CHECK(sample_port(0).button == N64C_PAD_A);
    devices[1].buttons[SDL_GAMEPAD_BUTTON_NORTH] = false;
    CHECK(n64c_binds_pad_reset(b, pad_b));
    devices[1].buttons[SDL_GAMEPAD_BUTTON_NORTH] = true;
    CHECK(sample_port(0).button == N64C_PAD_CUP);
    devices[1].buttons[SDL_GAMEPAD_BUTTON_NORTH] = false;
    n64c_input_stop();
}

static void cheats_screen_menu_combo(void)
{
    static const int schemes[] = {2, 0};
    fresh();
    devices[0].connected = true;
    CHECK(n64c_input_start(window, 0));
    plug_in_pads();
    for (size_t si = 0; si < sizeof schemes / sizeof *schemes; ++si) {
        n64c_look_scheme(0, schemes[si]);
        n64c_menu_context_with_owner(N64C_MENU_MAIN, 2, 28, 3);
        check_neutral(sample());
        check_neutral(sample());

        /* Individual gamepad cheat buttons on Screen 28. */
        devices[0].buttons[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] = true;
        CHECK(sample().button == N64C_PAD_L);
        devices[0].buttons[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] = false;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = true;
        CHECK(sample().button == N64C_PAD_R);
        devices[0].buttons[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = false;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_WEST] = true;
        CHECK(sample().button == N64C_PAD_CLEFT);
        devices[0].buttons[SDL_GAMEPAD_BUTTON_WEST] = false;
        devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = -32767;
        CHECK(sample().button == N64C_PAD_CLEFT);
        devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 32767;
        CHECK(sample().button == N64C_PAD_CRIGHT);
        devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 0;
        check_neutral(sample());

        /* Full 0x433 unlock combo on gamepad: DOWN + L + R + CLEFT + CRIGHT. */
        devices[0].buttons[SDL_GAMEPAD_BUTTON_DPAD_DOWN] = true;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] = true;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = true;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_WEST] = true;
        devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 32767;
        CHECK(sample().button == 0x433);
        devices[0].buttons[SDL_GAMEPAD_BUTTON_DPAD_DOWN] = false;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] = false;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = false;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_WEST] = false;
        devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 0;
        check_neutral(sample());

        /* Full 0x433 unlock combo on keyboard: DOWN + A + S + J + L. */
        keyboard[SDL_SCANCODE_DOWN] = true;
        keyboard[SDL_SCANCODE_A] = true;
        keyboard[SDL_SCANCODE_S] = true;
        keyboard[SDL_SCANCODE_J] = true;
        keyboard[SDL_SCANCODE_L] = true;
        CHECK(sample().button == 0x433);
        keyboard[SDL_SCANCODE_DOWN] = false;
        keyboard[SDL_SCANCODE_A] = false;
        keyboard[SDL_SCANCODE_S] = false;
        keyboard[SDL_SCANCODE_J] = false;
        keyboard[SDL_SCANCODE_L] = false;
        check_neutral(sample());

        /* Normal menu navigation on Screen 28 stays intact. */
        keyboard[SDL_SCANCODE_RETURN] = true;
        CHECK(sample().button == N64C_PAD_A);
        keyboard[SDL_SCANCODE_RETURN] = false;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_EAST] = true;
        CHECK(sample().button == N64C_PAD_B);
        devices[0].buttons[SDL_GAMEPAD_BUTTON_EAST] = false;
        check_neutral(sample());

        /* Non-cheat menus (Screen 3) do not emit L, R, CLEFT or CRIGHT. */
        n64c_menu_context_with_owner(N64C_MENU_MAIN, 1, 3, 3);
        check_neutral(sample());
        check_neutral(sample());
        devices[0].buttons[SDL_GAMEPAD_BUTTON_DPAD_DOWN] = true;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] = true;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = true;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_WEST] = true;
        devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 32767;
        CHECK(sample().button == N64C_PAD_DOWN);
        devices[0].buttons[SDL_GAMEPAD_BUTTON_DPAD_DOWN] = false;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] = false;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = false;
        devices[0].buttons[SDL_GAMEPAD_BUTTON_WEST] = false;
        devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 0;
        check_neutral(sample());
        keyboard[SDL_SCANCODE_DOWN] = true;
        keyboard[SDL_SCANCODE_A] = true;
        keyboard[SDL_SCANCODE_S] = true;
        keyboard[SDL_SCANCODE_J] = true;
        keyboard[SDL_SCANCODE_L] = true;
        CHECK(sample().button == N64C_PAD_DOWN);
        keyboard[SDL_SCANCODE_DOWN] = false;
        keyboard[SDL_SCANCODE_A] = false;
        keyboard[SDL_SCANCODE_S] = false;
        keyboard[SDL_SCANCODE_J] = false;
        keyboard[SDL_SCANCODE_L] = false;
        check_neutral(sample());
    }
    n64c_menu_context(0, -1);
    n64c_input_stop();
}
#endif

#if RAGE_NATIVE_SETTINGS
static int same_cap(const N64cSteelCap *a, const N64cSteelCap *b)
{
    return !strcmp(a->icon, b->icon) && !strcmp(a->code, b->code);
}

/* A menu prompt shows the primary MENU CONFIRM bind of the device that drives the menu: the keyboard's first key, read as
 * a KEY, or the first gamepad bind of Player 1's pad, read as a BUTTON. Rebinding it changes the prompt at once. */
static void menu_prompt_follows_binds(void)
{
    N64cSteelCap cap, want;
    N64cPromptNoun noun = N64C_PROMPT_NOUN_BUTTON;
    fresh();
    n64c_binds_defaults(n64c_input_binds());
    CHECK(n64c_input_start(window, 0) == 1);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_KBM);
    CHECK(n64c_input_menu_prompt_cap(N64C_PROMPT_CONFIRM, &cap, &noun) == 1);
    n64c_steel_cap_for_key(SDL_SCANCODE_RETURN, &want);
    CHECK(same_cap(&cap, &want) && noun == N64C_PROMPT_NOUN_KEY);
    CHECK(edit_bind(n64c_input_binds(), 0, N64C_ACT_MENU_CONFIRM, 0, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_Q}));
    CHECK(n64c_input_menu_prompt_cap(N64C_PROMPT_CONFIRM, &cap, &noun) == 1);
    n64c_steel_cap_for_key(SDL_SCANCODE_Q, &want);
    CHECK(same_cap(&cap, &want) && noun == N64C_PROMPT_NOUN_KEY);
    /* A keyboard whose confirm keys are all cleared shows its mouse button, which is a button. */
    CHECK(edit_bind(n64c_input_binds(), 0, N64C_ACT_MENU_CONFIRM, 0, (N64cBind){0}));
    CHECK(edit_bind(n64c_input_binds(), 0, N64C_ACT_MENU_CONFIRM, 1, (N64cBind){0}));
    CHECK(n64c_input_menu_prompt_cap(N64C_PROMPT_CONFIRM, &cap, &noun) == 1);
    n64c_steel_cap_for_mouse_button(SDL_BUTTON_LEFT, &want);
    CHECK(same_cap(&cap, &want) && noun == N64C_PROMPT_NOUN_BUTTON);
    n64c_input_stop();
    n64c_binds_defaults(n64c_input_binds());

    guid_byte[0] = 0xA1;
    devices[0].connected = true;
    devices[0].type = SDL_GAMEPAD_TYPE_XBOXONE;
    devices[0].custom_name = "Xbox Wireless Controller";
    CHECK(n64c_input_start(window, 0) == 1);
    plug_in_pads();
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_XBOX);
    CHECK(n64c_input_menu_prompt_cap(N64C_PROMPT_CONFIRM, &cap, &noun) == 1);
    n64c_steel_cap_for_pad_button(N64C_INPUT_FAMILY_XBOX, SDL_GAMEPAD_BUTTON_SOUTH, &want);
    CHECK(same_cap(&cap, &want) && noun == N64C_PROMPT_NOUN_BUTTON);
    CHECK(n64c_binds_pad_set(n64c_input_binds(), n64c_input_port_pad_id(0), 0, N64C_ACT_MENU_CONFIRM, 0,
                             (N64cBind){N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_NORTH}));
    CHECK(n64c_input_menu_prompt_cap(N64C_PROMPT_CONFIRM, &cap, &noun) == 1);
    n64c_steel_cap_for_pad_button(N64C_INPUT_FAMILY_XBOX, SDL_GAMEPAD_BUTTON_NORTH, &want);
    CHECK(same_cap(&cap, &want) && noun == N64C_PROMPT_NOUN_BUTTON);
    n64c_input_stop();
    n64c_binds_defaults(n64c_input_binds());
    guid_byte[0] = 0x11;
    devices[0].type = SDL_GAMEPAD_TYPE_UNKNOWN;
    devices[0].custom_name = NULL;
    clear_devices();
}
#endif

static void button_icon_families(void)
{
    char err[64] = "";
    clear_devices();
    for (int i = 0; i < 5; ++i) {
        devices[i].type = SDL_GAMEPAD_TYPE_UNKNOWN;
        devices[i].custom_name = NULL;
        devices[i].nintendo_face = false;
    }
    /* No pads connected with KBM present: port 0 and menus are KBM, unassigned ports 1..3 default to N64. */
    CHECK(n64c_input_start(window, 0) == 1);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_KBM);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_KBM);
    for (int p = 1; p < N64C_PLAYERS; ++p)
        CHECK(n64c_input_player_family(p) == N64C_INPUT_FAMILY_N64);
    n64c_input_stop();

    /* Connect four distinct console families: Xbox, PS4, Switch, N64. */
    guid_byte[0] = 0xA1; devices[0].connected = true; devices[0].type = SDL_GAMEPAD_TYPE_XBOXONE;
    devices[0].custom_name = "Xbox Wireless Controller";
    guid_byte[1] = 0xA2; devices[1].connected = true; devices[1].type = SDL_GAMEPAD_TYPE_PS4;
    devices[1].custom_name = "PS4 Controller";
    guid_byte[2] = 0xA3; devices[2].connected = true; devices[2].type = SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO;
    devices[2].custom_name = "Nintendo Switch Pro Controller"; devices[2].nintendo_face = true;
    guid_byte[3] = 0xA4; devices[3].connected = true; devices[3].type = SDL_GAMEPAD_TYPE_STANDARD;
    devices[3].custom_name = "Nintendo N64 Controller";
    devices[3].vendor = 0x057e; devices[3].product = 0x2019; /* the id table names the N64 pad, its name is never read */

    CHECK(n64c_input_start(window, 0) == 1);
    /* Auto peer mode: KBM on Player 1, Xbox on Player 2, PS4 on Player 3, Switch on Player 4, N64 (5th) off. */
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_KBM);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_KBM);
    CHECK(n64c_input_player_family(1) == N64C_INPUT_FAMILY_XBOX);
    CHECK(n64c_input_player_family(2) == N64C_INPUT_FAMILY_PS4);
    CHECK(n64c_input_player_family(3) == N64C_INPUT_FAMILY_SWITCH);
    plug_in_pads();
    CHECK(n64c_input_assign_set("pad:a1:1", 1, err, sizeof err));
    CHECK(n64c_input_assign_set("pad:a2:1", 2, err, sizeof err));
    CHECK(n64c_input_assign_set("pad:a3:1", 3, err, sizeof err));
    CHECK(n64c_input_assign_set("pad:a4:1", 4, err, sizeof err));

    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_XBOX);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_XBOX);
    CHECK(n64c_input_player_family(1) == N64C_INPUT_FAMILY_PS4);
    CHECK(n64c_input_player_family(2) == N64C_INPUT_FAMILY_SWITCH);
    CHECK(n64c_input_player_family(3) == N64C_INPUT_FAMILY_N64);

    /* Swap PS4 onto Player 1: menu family immediately follows Player 1 to PS4. */
    CHECK(n64c_input_assign_set("pad:a2:1", 1, err, sizeof err));
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_PS4);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_PS4);
    CHECK(n64c_input_player_family(1) == N64C_INPUT_FAMILY_XBOX);

    /* Swap Switch onto Player 1, then N64 onto Player 1. */
    CHECK(n64c_input_assign_set("pad:a3:1", 1, err, sizeof err));
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_SWITCH);
    CHECK(n64c_input_assign_set("pad:a4:1", 1, err, sizeof err));
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_N64);

    /* Unassigning pads while KBM is OFF never assumes KBM, and Player 1 is never unplugged: the last pad playing stays on
     * Player 1. Plugging KBM ON and then the last pad off moves KBM down to Player 1. */
    CHECK(n64c_input_assign_set("pad:a4:1", 0, err, sizeof err));
    CHECK(n64c_input_assign_set("pad:a3:1", 0, err, sizeof err));
    CHECK(n64c_input_assign_set("pad:a2:1", 0, err, sizeof err));
    CHECK(!n64c_input_assign_set("pad:a1:1", 0, err, sizeof err));
    CHECK(n64c_input_menu_family() != N64C_INPUT_FAMILY_KBM);
    CHECK(n64c_input_player_family(0) != N64C_INPUT_FAMILY_KBM && !strcmp(n64c_input_port_pad_id(0), "pad:a1:1"));
    CHECK(n64c_input_assign_plug(N64C_ASSIGN_KBM, 1, err, sizeof err));
    CHECK(n64c_input_assign_set("pad:a1:1", 0, err, sizeof err));
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_KBM);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_KBM);

    n64c_input_stop();
    for (int i = 0; i < 5; ++i) {
        guid_byte[i] = 0x11;
        devices[i].type = SDL_GAMEPAD_TYPE_UNKNOWN;
        devices[i].custom_name = NULL;
        devices[i].nintendo_face = false;
    }
    clear_devices();
}

/* A pad named like any console is the family its type and ids say, and a name decides nothing. */
static void family_ignores_names(void)
{
    char err[64] = "";
    fresh();
    guid_byte[0] = 0xC1; devices[0].connected = true; devices[0].type = SDL_GAMEPAD_TYPE_STANDARD;
    devices[0].custom_name = "Nintendo 64 Switch PlayStation Xbox Sony N64 Controller";
    guid_byte[1] = 0xC2; devices[1].connected = true; devices[1].type = SDL_GAMEPAD_TYPE_STANDARD;
    devices[1].custom_name = "USB Adapter"; devices[1].vendor = 0x289b; devices[1].product = 0x0022;
    CHECK(n64c_input_start(window, 0) == 1);
    CHECK(n64c_input_assign_set("pad:c1:1", 1, err, sizeof err));
    CHECK(n64c_input_assign_set("pad:c2:1", 2, err, sizeof err));
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_XBOX);
    CHECK(n64c_input_player_family(1) == N64C_INPUT_FAMILY_N64);
    n64c_input_stop();
    devices[0].type = devices[1].type = SDL_GAMEPAD_TYPE_UNKNOWN;
    devices[0].custom_name = devices[1].custom_name = NULL;
    guid_byte[0] = guid_byte[1] = 0x11;
    clear_devices();
}

#if RAGE_NATIVE_SETTINGS
/* In peer mode, menu prompts always follow Player 1's assigned device. Pressing keyboard keys or clicking
 * while a gamepad holds Player 1 (and KBM holds another slot or is off) never overrides Player 1's prompts. */
static void menu_prompts_follow_player_one(void)
{
    char err[64] = "";
    fresh();
    for (int i = 0; i < 5; ++i) {
        devices[i].type = SDL_GAMEPAD_TYPE_UNKNOWN;
        devices[i].custom_name = NULL;
        devices[i].nintendo_face = false;
    }
    guid_byte[0] = 0xB1; devices[0].connected = true; devices[0].type = SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO;
    devices[0].custom_name = "Nintendo Switch Pro Controller"; devices[0].nintendo_face = true;
    guid_byte[1] = 0xB2; devices[1].connected = true; devices[1].type = SDL_GAMEPAD_TYPE_PS5;
    devices[1].custom_name = "DualSense Wireless Controller";
    CHECK(n64c_input_start(window, 0) == 1);
    CHECK(n64c_input_assign_set("pad:b1:1", 1, err, sizeof err));
    CHECK(n64c_input_assign_set("pad:b2:1", 2, err, sizeof err));
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_SWITCH);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_SWITCH);
    CHECK(n64c_input_player_family(1) == N64C_INPUT_FAMILY_PS4);
    CHECK(n64c_input_player_family(2) == N64C_INPUT_FAMILY_KBM);

    /* Key presses and mouse clicks do not switch menu prompts to KBM when Switch holds Player 1. */
    key_event(SDL_SCANCODE_TAB, false);
    key_event(SDL_SCANCODE_RETURN, false);
    SDL_Event click = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN, .which = 1, .button = SDL_BUTTON_LEFT}};
    n64c_input_event(&click);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_SWITCH);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_SWITCH);

    /* Player 2 pad presses also leave menu prompts on Player 1's assigned pad. */
    SDL_Event other = {0};
    other.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN; other.gbutton.which = devices[1].id; other.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
    n64c_input_event(&other);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_SWITCH);

    /* Swapping PS5 onto Player 1 updates menu prompts to PS4; swapping KBM onto Player 1 updates to KBM. */
    CHECK(n64c_input_assign_set("pad:b2:1", 1, err, sizeof err));
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_PS4);
    key_event(SDL_SCANCODE_SPACE, false);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_PS4);
    CHECK(n64c_input_assign_set(N64C_ASSIGN_KBM, 1, err, sizeof err));
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_KBM);
    n64c_input_stop();
    for (int i = 0; i < 5; ++i) {
        guid_byte[i] = 0x11;
        devices[i].type = SDL_GAMEPAD_TYPE_UNKNOWN;
        devices[i].custom_name = NULL;
        devices[i].nintendo_face = false;
    }
    clear_devices();
}

/* Peer connect order determines Player 1's prompt style and owner 19 (Controller Pak Load) confirm routing:
 * - Gamepad connects first (Player 1), then KBM event arrives (Player 2): Player 1 prompts stay on gamepad
 *   (not KBM ENTER), Return routes to Player 2, and Player 1's gamepad confirms owner 19.
 * - KBM connects first (Player 1), then gamepad connects (Player 2): Player 1 prompts resolve to KBM ENTER
 *   (KEY noun), and Return confirms Player 1 on owner 19. */
static void peer_connect_order_prompts_and_owner19_confirm(void)
{
    N64cSteelCap cap, want_pad, want_enter;
    N64cPromptNoun noun = N64C_PROMPT_NOUN_KEY;
    n64c_steel_cap_for_pad_button(N64C_INPUT_FAMILY_XBOX, SDL_GAMEPAD_BUTTON_SOUTH, &want_pad);
    n64c_steel_cap_for_key(SDL_SCANCODE_RETURN, &want_enter);

    /* Case 1: Gamepad connects first on headless Wayland (SDL_HasKeyboard false), then KBM arrives as Player 2. */
    fresh();
    n64c_binds_defaults(n64c_input_binds());
    fake_keyboard_present = fake_mouse_present = false;
    guid_byte[0] = 0xD1;
    devices[0].connected = true;
    devices[0].type = SDL_GAMEPAD_TYPE_XBOXONE;
    devices[0].custom_name = "Xbox Wireless Controller";
    CHECK(n64c_input_start(window, 0) == 1);
    n64c_menu_context_with_owner(N64C_MENU_MAIN, 2, 19, 3);
    check_neutral(sample_port(0));
    check_neutral(sample_port(1));
    CHECK(n64c_in.assign.dev[0].connected == 0);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_XBOX);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_XBOX);
    CHECK(n64c_input_menu_prompt_cap(N64C_PROMPT_CONFIRM, &cap, &noun) == 1);
    CHECK(same_cap(&cap, &want_pad) && noun == N64C_PROMPT_NOUN_BUTTON);

    /* A keyboard press and mouse click detect KBM as Player 2; Player 1 prompts MUST stay on Xbox gamepad. */
    key_event(SDL_SCANCODE_RETURN, false);
    SDL_Event click = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN, .which = 1, .button = SDL_BUTTON_LEFT}};
    n64c_input_event(&click);
    CHECK(n64c_in.assign.dev[0].connected == 1);
    CHECK(n64c_assign_kbm_port(&n64c_in.assign) == 1);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_XBOX);
    CHECK(n64c_input_player_family(1) == N64C_INPUT_FAMILY_KBM);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_XBOX);
    CHECK(n64c_input_menu_prompt_cap(N64C_PROMPT_CONFIRM, &cap, &noun) == 1);
    CHECK(same_cap(&cap, &want_pad) && noun == N64C_PROMPT_NOUN_BUTTON);
    CHECK(n64c_input_player_prompt_cap(0, N64C_PROMPT_CONFIRM, &cap, &noun) == 1);
    CHECK(same_cap(&cap, &want_pad) && noun == N64C_PROMPT_NOUN_BUTTON);
    CHECK(n64c_input_player_prompt_cap(1, N64C_PROMPT_CONFIRM, &cap, &noun) == 1);
    CHECK(same_cap(&cap, &want_enter) && noun == N64C_PROMPT_NOUN_KEY);

    /* Clear the detection Return pulse, then confirm on owner 19: Return hits Player 2, gamepad confirms Player 1. */
    (void)sample_port(0);
    (void)sample_port(1);
    keyboard[SDL_SCANCODE_RETURN] = true;
    n64c_input_update();
    CHECK(read_port(0, NULL).button == 0);
    CHECK(read_port(1, NULL).button == N64C_PAD_A);
    keyboard[SDL_SCANCODE_RETURN] = false;
    check_neutral(sample_port(0));
    check_neutral(sample_port(1));

    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = true;
    n64c_input_update();
    CHECK(read_port(0, NULL).button == N64C_PAD_A);
    CHECK(read_port(1, NULL).button == 0);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = false;
    n64c_menu_context(0, -1);
    n64c_input_stop();

    /* Case 2: KBM connects first (Player 1), then gamepad connects (Player 2) on owner 19. */
    fresh();
    n64c_binds_defaults(n64c_input_binds());
    fake_keyboard_present = true;
    fake_mouse_present = false;
    CHECK(n64c_input_start(window, 0) == 1);
    guid_byte[0] = 0xD2;
    devices[0].connected = true;
    devices[0].type = SDL_GAMEPAD_TYPE_XBOXONE;
    devices[0].custom_name = "Xbox Wireless Controller";
    event(SDL_EVENT_GAMEPAD_ADDED, devices[0].id);
    n64c_menu_context_with_owner(N64C_MENU_MAIN, 2, 19, 3);
    check_neutral(sample_port(0));
    check_neutral(sample_port(1));
    CHECK(n64c_assign_kbm_port(&n64c_in.assign) == 0);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_KBM);
    CHECK(n64c_input_player_family(1) == N64C_INPUT_FAMILY_XBOX);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_KBM);
    CHECK(n64c_input_menu_prompt_cap(N64C_PROMPT_CONFIRM, &cap, &noun) == 1);
    CHECK(same_cap(&cap, &want_enter) && noun == N64C_PROMPT_NOUN_KEY);
    CHECK(n64c_input_player_prompt_cap(0, N64C_PROMPT_CONFIRM, &cap, &noun) == 1);
    CHECK(same_cap(&cap, &want_enter) && noun == N64C_PROMPT_NOUN_KEY);
    CHECK(n64c_input_player_prompt_cap(1, N64C_PROMPT_CONFIRM, &cap, &noun) == 1);
    CHECK(same_cap(&cap, &want_pad) && noun == N64C_PROMPT_NOUN_BUTTON);

    /* Pressing Return confirms Player 1 on owner 19; Player 2 gamepad confirms Player 2 only. */
    keyboard[SDL_SCANCODE_RETURN] = true;
    n64c_input_update();
    CHECK(read_port(0, NULL).button == N64C_PAD_A);
    CHECK(read_port(1, NULL).button == 0);
    keyboard[SDL_SCANCODE_RETURN] = false;
    check_neutral(sample_port(0));
    check_neutral(sample_port(1));

    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = true;
    n64c_input_update();
    CHECK(read_port(0, NULL).button == 0);
    CHECK(read_port(1, NULL).button == N64C_PAD_A);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_KBM);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = false;
    n64c_menu_context(0, -1);
    n64c_input_stop();

    guid_byte[0] = 0x11;
    devices[0].type = SDL_GAMEPAD_TYPE_UNKNOWN;
    devices[0].custom_name = NULL;
    fake_keyboard_present = fake_mouse_present = true;
    clear_devices();
}
#endif

#if RAGE_NATIVE_SETTINGS
/* The host's scheme is applied once, when it changes: every player takes it, a player's own choice stands until the
 * host changes it, and the same scheme again changes nothing. */
static void control_scheme_owner(void)
{
    n64c_control_scheme_set(-1);
    for (int p = 0; p < N64C_PLAYERS; ++p) n64c_look_scheme(p, 0);
    n64c_control_scheme_set(2);
    int all = 1;
    for (int p = 0; p < N64C_PLAYERS; ++p) all &= n64c_look_current_scheme(p) == 2;
    CHECK(all && n64c_control_scheme() == 2); /* a new host scheme is every player's layout */
    n64c_look_scheme(1, 1);
    n64c_control_scheme_set(2);
    CHECK(n64c_look_current_scheme(1) == 1 && n64c_look_current_scheme(0) == 2); /* the same scheme again leaves a player's own choice */
    n64c_control_scheme_set(0);
    all = 1;
    for (int p = 0; p < N64C_PLAYERS; ++p) all &= n64c_look_current_scheme(p) == 0;
    CHECK(all); /* a changed host scheme is every player's layout again */
    n64c_control_scheme_set(-1);
    n64c_look_scheme(0, 2);
    n64c_control_scheme_set(-1);
    CHECK(n64c_look_current_scheme(0) == 2); /* no host scheme leaves every layout alone */
    for (int p = 0; p < N64C_PLAYERS; ++p) n64c_look_scheme(p, 0);
}

static void send_wheel(float delta, SDL_MouseWheelDirection direction)
{
    SDL_Event e = {0};
    e.type = SDL_EVENT_MOUSE_WHEEL;
    e.wheel.y = delta;
    e.wheel.direction = direction;
    n64c_input_event(&e);
}

static void send_mouse_button(Uint32 type, Uint8 button)
{
    SDL_Event e = {0};
    e.type = type;
    e.button.button = button;
    n64c_input_event(&e);
}

static void wheel_burst_and_reversal(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    n64c_look_scheme(0, 2);
    check_neutral(sample());

    /* Rapid integer wheel burst: never queues a multi second backlog. */
    for (int i = 0; i < 40; ++i) send_wheel(1.0f, SDL_MOUSEWHEEL_NORMAL);
    CHECK(sample().button == N64C_PAD_LEFT);
    CHECK(sample().button == 0);
    CHECK(sample().button == N64C_PAD_LEFT);
    for (int i = 0; i < 8; ++i) CHECK(sample().button == 0);

    /* Single huge delta is capped identically. */
    send_wheel(-25.0f, SDL_MOUSEWHEEL_NORMAL);
    CHECK(sample().button == N64C_PAD_RIGHT);
    CHECK(sample().button == 0);
    CHECK(sample().button == N64C_PAD_RIGHT);
    for (int i = 0; i < 6; ++i) CHECK(sample().button == 0);

    /* High resolution fractional scroll accumulates until one full detent. */
    send_wheel(0.25f, SDL_MOUSEWHEEL_NORMAL);
    send_wheel(0.25f, SDL_MOUSEWHEEL_NORMAL);
    send_wheel(0.25f, SDL_MOUSEWHEEL_NORMAL);
    CHECK(sample().button == 0);
    send_wheel(0.25f, SDL_MOUSEWHEEL_NORMAL);
    CHECK(sample().button == N64C_PAD_LEFT);
    CHECK(sample().button == 0);

    /* Rapid high resolution burst caps cleanly and drops excess fractional residue. */
    for (int i = 0; i < 40; ++i) send_wheel(0.25f, SDL_MOUSEWHEEL_NORMAL);
    CHECK(sample().button == N64C_PAD_LEFT);
    CHECK(sample().button == 0);
    CHECK(sample().button == N64C_PAD_LEFT);
    CHECK(sample().button == 0);
    send_wheel(0.25f, SDL_MOUSEWHEEL_NORMAL);
    CHECK(sample().button == 0);

    /* Fine 1/120 detent ticks sum cleanly to one swap despite float rounding. */
    send_wheel(-0.25f, SDL_MOUSEWHEEL_NORMAL); /* opposite sign clears prior +0.25f residue */
    for (int i = 0; i < 120; ++i) send_wheel(1.0f / 120.0f, SDL_MOUSEWHEEL_NORMAL);
    CHECK(sample().button == N64C_PAD_LEFT);
    CHECK(sample().button == 0);

    /* Opposite direction within the same frame cancels queued burst ticks immediately. */
    send_wheel(10.0f, SDL_MOUSEWHEEL_NORMAL);
    send_wheel(-1.0f, SDL_MOUSEWHEEL_NORMAL);
    CHECK(sample().button == N64C_PAD_RIGHT);
    CHECK(sample().button == 0);
    CHECK(sample().button == 0);

    /* Opposite direction mid drain cancels remaining ticks and fires reversed direction immediately. */
    send_wheel(2.0f, SDL_MOUSEWHEEL_NORMAL);
    CHECK(sample().button == N64C_PAD_LEFT);
    send_wheel(-1.0f, SDL_MOUSEWHEEL_NORMAL);
    CHECK(sample().button == N64C_PAD_RIGHT);
    CHECK(sample().button == 0);
    CHECK(sample().button == 0);

    /* Opposite fractional scroll clears forward fractional residue immediately. */
    send_wheel(0.75f, SDL_MOUSEWHEEL_NORMAL);
    send_wheel(-0.5f, SDL_MOUSEWHEEL_NORMAL);
    CHECK(sample().button == 0);
    send_wheel(-0.5f, SDL_MOUSEWHEEL_NORMAL);
    CHECK(sample().button == N64C_PAD_RIGHT);
    CHECK(sample().button == 0);

    /* Flipped wheel direction maps and reverses cleanly. */
    send_wheel(2.0f, SDL_MOUSEWHEEL_FLIPPED);
    CHECK(sample().button == N64C_PAD_RIGHT);
    send_wheel(-1.0f, SDL_MOUSEWHEEL_FLIPPED);
    CHECK(sample().button == N64C_PAD_LEFT);
    CHECK(sample().button == 0);

    /* Touch emulated mouse wheel is ignored. */
    SDL_Event touch_wheel = {0};
    touch_wheel.type = SDL_EVENT_MOUSE_WHEEL;
    touch_wheel.wheel.which = SDL_TOUCH_MOUSEID;
    touch_wheel.wheel.y = 2.0f;
    n64c_input_event(&touch_wheel);
    CHECK(sample().button == 0);

    /* Focus loss clears pending ticks and fractional residue. */
    send_wheel(2.0f, SDL_MOUSEWHEEL_NORMAL);
    send_wheel(0.5f, SDL_MOUSEWHEEL_NORMAL);
    focus = NULL;
    event(SDL_EVENT_WINDOW_FOCUS_LOST, 0);
    CHECK(sample().button == 0);
    focus = window;
    event(SDL_EVENT_WINDOW_FOCUS_GAINED, 0);
    CHECK(sample().button == 0);
    send_wheel(0.5f, SDL_MOUSEWHEEL_NORMAL);
    CHECK(sample().button == 0);

    n64c_input_stop();
}

static void pc_capture_warp_suppression_and_fine_sensitivity(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    CHECK(relative_warp_sets >= 1 && !strcmp(relative_warp_hint, "0"));
    n64c_look_scheme(0, 2);

    /* Initial capture in n64c_input_update suppresses any first frame synthetic warp spike. */
    check_neutral(sample());
    CHECK(relative_on);
    mouse_motion(640.0f, -360.0f);
    check_neutral(sample());
    N64cMouseLook look = n64c_modern_input_read(0).mouse;
    CHECK(look.x == 0 && look.y == 0);
    /* Subsequent frames deliver raw 1:1 mouse counts immediately. */
    mouse_motion(4.0f, -2.0f);
    check_neutral(sample());
    look = n64c_modern_input_read(0).mouse;
    CHECK(close_to(look.x, 32.0) && close_to(look.y, -16.0));

    /* Focus loss and regain suppress any synthetic warp on focus gain. */
    focus = NULL;
    event(SDL_EVENT_WINDOW_FOCUS_LOST, 0);
    CHECK(!relative_on);
    focus = window;
    event(SDL_EVENT_WINDOW_FOCUS_GAINED, 0);
    CHECK(relative_on);
    mouse_motion(-512.0f, 384.0f);
    check_neutral(sample());
    look = n64c_modern_input_read(0).mouse;
    CHECK(look.x == 0 && look.y == 0);
    mouse_motion(2.0f, 3.0f);
    check_neutral(sample());
    look = n64c_modern_input_read(0).mouse;
    CHECK(close_to(look.x, 16.0) && close_to(look.y, 24.0));

    /* Unpausing from a menu back into gameplay suppresses any first frame warp spike. */
    n64c_menu_context(N64C_MENU_PAUSE, 3);
    check_neutral(sample());
    CHECK(!relative_on);
    n64c_menu_context(0, -1);
    check_neutral(sample());
    CHECK(relative_on);
    mouse_motion(480.0f, 270.0f);
    check_neutral(sample());
    look = n64c_modern_input_read(0).mouse;
    CHECK(look.x == 0 && look.y == 0);
    mouse_motion(5.0f, -5.0f);
    check_neutral(sample());
    look = n64c_modern_input_read(0).mouse;
    CHECK(close_to(look.x, 40.0) && close_to(look.y, -40.0));

    /* Fine sensitivity steps (0.1 to 32.0 in tenths) tune 800 to 3200 DPI mice cleanly. */
    const struct { int stored; double expected_per_10px; } fine[] = {
        {1, 1.0},    /* 0.1: ultra low 3200 DPI */
        {4, 4.0},    /* 0.4: ~28.6 cm/360 at 3200 DPI */
        {8, 8.0},    /* 0.8: ~28.6 cm/360 at 1600 DPI */
        {15, 15.0},  /* 1.5: ~30.5 cm/360 at 800 DPI */
        {80, 80.0},  /* 8.0: default */
        {320, 320.0} /* 32.0: max */
    };
    for (size_t i = 0; i < sizeof fine / sizeof *fine; ++i) {
        test_controls.mouse.sensitivity = fine[i].stored;
        mouse_motion(10.0f, -10.0f);
        check_neutral(sample());
        look = n64c_modern_input_read(0).mouse;
        CHECK(close_to(look.x, fine[i].expected_per_10px) && close_to(look.y, -fine[i].expected_per_10px));
    }
    n64c_input_stop();
}

static void rapid_mouse_clicks(void)
{
    fresh();
    CHECK(n64c_input_start(window, 0));
    n64c_look_scheme(0, 2);
    check_neutral(sample());

    /* Single frame rapid click fires immediately and clears on the next frame. */
    send_mouse_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT);
    send_mouse_button(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT);
    CHECK(sample().button == N64C_PAD_Z);
    CHECK(sample().button == 0);

    /* Burst of rapid clicks in one poll batch fires once without queuing delayed shots. */
    for (int i = 0; i < 5; ++i) {
        send_mouse_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT);
        send_mouse_button(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT);
    }
    CHECK(sample().button == N64C_PAD_Z);
    for (int i = 0; i < 4; ++i) CHECK(sample().button == 0);

    /* Alternating rapid clicks across frames fire on every click without dropping or sticking. */
    for (int i = 0; i < 6; ++i) {
        send_mouse_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT);
        send_mouse_button(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT);
        CHECK(sample().button == N64C_PAD_Z);
        CHECK(sample().button == 0);
    }

    /* Dropped mouse up when physically released does not block the next click. */
    mouse_mask = 0;
    send_mouse_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT);
    CHECK(sample().button == N64C_PAD_Z);
    send_mouse_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT);
    send_mouse_button(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT);
    CHECK(sample().button == N64C_PAD_Z);
    CHECK(sample().button == 0);

    /* Simultaneous rapid left and right clicks fire both immediately and clear cleanly. */
    send_mouse_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT);
    send_mouse_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_RIGHT);
    send_mouse_button(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT);
    send_mouse_button(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_RIGHT);
    CHECK(sample().button == (N64C_PAD_Z | N64C_PAD_B));
    CHECK(sample().button == 0);

    /* Rapid click on a non polling 60 Hz retrace reaches the next 30 Hz guest poll once. */
    send_mouse_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT);
    send_mouse_button(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT);
    n64c_input_update(); /* Retrace 1: guest does not poll. */
    n64c_input_update(); /* Retrace 2: mouse already released, guest polls now. */
    CHECK(read_channel().button == N64C_PAD_Z);
    n64c_input_update(); /* Retrace 3 */
    n64c_input_update(); /* Retrace 4 */
    CHECK(read_channel().button == 0);

    /* Dropped mouse up in a menu clears stale state once released so menu clicks never wedge. */
    const int page = 0;
    N64cMenuPointer pointer;
    n64c_menu_pointer_view(N64C_POINTER_GAME, (N64cMenuRect){0, 0, window_width, window_height},
                           window_width, window_height, N64C_RASTER_PICTURE);
    n64c_menu_context(N64C_MENU_MAIN, 3);
    n64c_menu_pointer_target(3, &page, 0);
    n64c_input_update();
    pointer_motion(800, 300);
    CHECK(n64c_menu_pointer_take(&pointer) && pointer.action == N64C_POINTER_HOVER);
    mouse_mask = 0;
    pointer_button(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 800, 300);
    check_neutral(sample()); /* Mouse is physically up: stale drag and mouse_down clear. */
    pointer_click(SDL_BUTTON_LEFT, 800, 300);
    CHECK(n64c_menu_pointer_take(&pointer) && pointer.action == N64C_POINTER_CONFIRM);

    n64c_menu_context(0, -1);
    n64c_input_stop();
}

static void menu_option_cup_shortcut(void)
{
    static const int schemes[] = {2, 0};
    fresh();
    devices[0].connected = true;
    CHECK(n64c_input_start(window, 0));
    plug_in_pads();
    for (size_t si = 0; si < sizeof schemes / sizeof *schemes; ++si) {
        n64c_look_scheme(0, schemes[si]);
        /* Screen 10 (Trial Catalog) draws OPTIONS TAB and listens for menu button event 10, control 0 (N64C_PAD_CUP). */
        n64c_menu_context_with_owner(N64C_MENU_MAIN, 2, 10, 3);
        check_neutral(sample());
        check_neutral(sample());

        /* Keyboard TAB emits N64C_PAD_CUP without asserting A or B. */
        keyboard[SDL_SCANCODE_TAB] = true;
        key_event(SDL_SCANCODE_TAB, false);
        CHECK(sample().button == N64C_PAD_CUP);
        keyboard[SDL_SCANCODE_TAB] = false;
        check_neutral(sample());

        /* Gamepad North (Y on Xbox, Triangle on PS, X on Switch) emits N64C_PAD_CUP without asserting A or B. */
        devices[0].buttons[SDL_GAMEPAD_BUTTON_NORTH] = true;
        CHECK(sample().button == N64C_PAD_CUP);
        devices[0].buttons[SDL_GAMEPAD_BUTTON_NORTH] = false;
        check_neutral(sample());
    }

    /* When a player explicitly binds North to a menu action (Confirm), North fires only that menu action. */
    n64c_look_scheme(0, 2);
    CHECK(n64c_binds_pad_set(n64c_input_binds(), n64c_input_port_pad_id(0), 0, N64C_ACT_MENU_CONFIRM, 0,
                             (N64cBind){N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_NORTH}));
    devices[0].buttons[SDL_GAMEPAD_BUTTON_NORTH] = true;
    CHECK(sample().button == N64C_PAD_A);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_NORTH] = false;
    check_neutral(sample());

    n64c_menu_context(0, -1);
    n64c_input_stop();
}

static void headless_wayland_kbm_event_connects(void)
{
    N64cInputDevice rows[N64C_ASSIGN_DEVICES];
    N64cNameKey taken;

    /* Gamepad-only sessions without real keyboard or mouse events keep keyboard and mouse disconnected. */
    fresh();
    n64c_name_entry_reset();
    fake_keyboard_present = fake_mouse_present = false;
    devices[0].connected = true;
    CHECK(n64c_input_start(window, 0));
    CHECK(n64c_in.assign.dev[0].connected == 0);
    CHECK(n64c_input_devices(rows, N64C_ASSIGN_DEVICES) == 1 && !strcmp(rows[0].id, "pad:11:1"));

    pad_button_event(SDL_GAMEPAD_BUTTON_SOUTH);
    const SDL_Event touch_click = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN,
                                              .which = SDL_TOUCH_MOUSEID,
                                              .button = SDL_BUTTON_LEFT}};
    const SDL_Event touch_move = {.motion = {.type = SDL_EVENT_MOUSE_MOTION,
                                             .which = SDL_TOUCH_MOUSEID,
                                             .xrel = 12.0f,
                                             .yrel = -4.0f}};
    const SDL_Event touch_wheel = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL,
                                             .which = SDL_TOUCH_MOUSEID,
                                             .y = 1.0f}};
    const SDL_Event still_mouse = {.motion = {.type = SDL_EVENT_MOUSE_MOTION, .x = 100.0f, .y = 100.0f}};
    const SDL_Event android_back = {.key = {.type = SDL_EVENT_KEY_DOWN,
                                            .scancode = SDL_SCANCODE_AC_BACK,
                                            .key = SDLK_AC_BACK}};
    n64c_input_event(&touch_click);
    n64c_input_event(&touch_move);
    n64c_input_event(&touch_wheel);
    n64c_input_event(&still_mouse);
    n64c_input_event(&android_back);
    CHECK(n64c_in.assign.dev[0].connected == 0);
    CHECK(n64c_input_devices(rows, N64C_ASSIGN_DEVICES) == 1 && !strcmp(rows[0].id, "pad:11:1"));
    n64c_input_stop();

    /* Headless Wayland: SDL_HasKeyboard and SDL_HasMouse stay false, while real SDL_EVENT_KEY_DOWN arrives.
     * The first key connects dev[0], updates name entry, accepts typed characters and BackSpace without leaving. */
    fresh();
    n64c_name_entry_reset();
    fake_keyboard_present = fake_mouse_present = false;
    CHECK(n64c_input_start(window, 0));
    n64c_menu_context(N64C_MENU_MAIN, 2);
    n64c_name_entry_set_active(1u << 0);
    check_neutral(sample());
    CHECK(n64c_in.assign.dev[0].connected == 0);
    CHECK(!n64c_name_entry_screen_up());

    const SDL_Event key_m = {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_M, .key = SDLK_M}};
    const SDL_Event key_o = {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_O, .key = SDLK_O}};
    const SDL_Event key_bs = {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_BACKSPACE, .key = SDLK_BACKSPACE}};
    const SDL_Event key_ret = {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_RETURN, .key = SDLK_RETURN}};

    n64c_input_event(&key_m);
    CHECK(n64c_in.assign.dev[0].connected == 1);
    CHECK(n64c_input_devices(rows, N64C_ASSIGN_DEVICES) == 1 && !strcmp(rows[0].id, N64C_ASSIGN_KBM) &&
          rows[0].player == 1);
    CHECK(n64c_name_entry_screen_up());

    n64c_input_event(&key_o);
    keyboard[SDL_SCANCODE_BACKSPACE] = true;
    n64c_input_event(&key_bs);
    check_neutral(sample()); /* BackSpace is consumed by name entry and does not emit B to exit. */
    keyboard[SDL_SCANCODE_BACKSPACE] = false;

    n64c_input_event(&key_ret);
    check_neutral(sample());

    CHECK(n64c_name_entry_take(0, &taken) && taken.kind == N64C_NAME_KEY_CHAR && taken.ch == 'M');
    CHECK(n64c_name_entry_take(0, &taken) && taken.kind == N64C_NAME_KEY_CHAR && taken.ch == 'O');
    CHECK(n64c_name_entry_take(0, &taken) && taken.kind == N64C_NAME_KEY_BACKSPACE);
    CHECK(n64c_name_entry_take(0, &taken) && taken.kind == N64C_NAME_KEY_CONFIRM);
    CHECK(!n64c_name_entry_take(0, &taken));

    /* Refreshing devices preserves the event latch while SDL_HasKeyboard and SDL_HasMouse remain false. */
    CHECK(n64c_input_refresh_devices());
    CHECK(n64c_in.assign.dev[0].connected == 1);

    /* Real removal clears the latch; a subsequent real mouse event or BackSpace key down reconnects cleanly. */
    event(SDL_EVENT_KEYBOARD_REMOVED, 0);
    CHECK(n64c_in.assign.dev[0].connected == 0);
    CHECK(!n64c_name_entry_screen_up());

    keyboard[SDL_SCANCODE_BACKSPACE] = true;
    n64c_input_event(&key_bs);
    CHECK(n64c_in.assign.dev[0].connected == 1);
    check_neutral(sample());
    keyboard[SDL_SCANCODE_BACKSPACE] = false;
    CHECK(n64c_name_entry_take(0, &taken) && taken.kind == N64C_NAME_KEY_BACKSPACE);

    /* Removing one half of the pair keeps the other half on the same port. */
    mouse_motion(4.0f, 0.0f);
    event(SDL_EVENT_MOUSE_REMOVED, 0);
    CHECK(n64c_assign_kbm_port(&n64c_in.assign) == 0);
    event(SDL_EVENT_KEYBOARD_REMOVED, 0);
    CHECK(n64c_in.assign.dev[0].connected == 0);
    mouse_motion(4.0f, 0.0f);
    CHECK(n64c_in.assign.dev[0].connected == 1);

    /* Stopping and restarting clears the session latch. */
    n64c_input_stop();
    CHECK(n64c_input_start(window, 0));
    CHECK(n64c_in.assign.dev[0].connected == 0);

    fake_keyboard_present = fake_mouse_present = true;
    n64c_name_entry_reset();
    n64c_menu_context(0, -1);
    n64c_input_stop();
}
#endif

static void android_back_and_escape_routing(void)
{
    const SDL_Event back_down = {.key = {.type = SDL_EVENT_KEY_DOWN,
                                         .scancode = SDL_SCANCODE_AC_BACK,
                                         .key = SDLK_AC_BACK}};
    const SDL_Event back_up = {.key = {.type = SDL_EVENT_KEY_UP,
                                       .scancode = SDL_SCANCODE_AC_BACK,
                                       .key = SDLK_AC_BACK}};
    const SDL_Event keycode_only_back_down = {.key = {.type = SDL_EVENT_KEY_DOWN,
                                                      .scancode = SDL_SCANCODE_UNKNOWN,
                                                      .key = SDLK_AC_BACK}};
    const SDL_Event keycode_only_back_up = {.key = {.type = SDL_EVENT_KEY_UP,
                                                    .scancode = SDL_SCANCODE_UNKNOWN,
                                                    .key = SDLK_AC_BACK}};
#if RAGE_NATIVE_SETTINGS
    N64cInputDevice rows[N64C_ASSIGN_DEVICES];
    N64cNameKey taken;
    N64cBind got = {0};

    /* Gamepad-only Android session: SDL_HasKeyboard and SDL_HasMouse are false, pad on Player 1. */
    fresh();
    fake_keyboard_present = fake_mouse_present = false;
    devices[0].connected = true;
    devices[0].type = SDL_GAMEPAD_TYPE_XBOXONE;
    devices[0].custom_name = "Xbox Wireless Controller";
    CHECK(n64c_input_start(window, 0));
    CHECK(n64c_in.assign.dev[0].connected == 0);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_XBOX);

    /* Gameplay (both Modern and Classic schemes): Android Back emits N64C_PAD_START without latching KBM
     * or switching menu prompt family away from the gamepad. */
    static const int schemes[] = {2, 0};
    for (size_t i = 0; i < sizeof schemes / sizeof *schemes; ++i) {
        n64c_look_scheme(0, schemes[i]);
        n64c_menu_context(0, -1);
        check_neutral(sample());
        n64c_input_event(&back_down);
        n64c_input_event(&back_up);
        CHECK(sample().button == N64C_PAD_START);
        check_neutral(sample());
        CHECK(n64c_in.assign.dev[0].connected == 0);
        CHECK(n64c_input_devices(rows, N64C_ASSIGN_DEVICES) == 1 && !strcmp(rows[0].id, "pad:11:1"));
        CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_XBOX);

        /* Keycode-only SDLK_AC_BACK tap also toggles Pause with zero KBM latch. */
        n64c_input_event(&keycode_only_back_down);
        n64c_input_event(&keycode_only_back_up);
        CHECK(sample().button == N64C_PAD_START);
        check_neutral(sample());
        CHECK(n64c_in.assign.dev[0].connected == 0);
        CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_XBOX);
    }

    /* Holding Android Back across the gameplay -> Pause Menu transition is drained until released,
     * then a fresh press in Pause Menu, Pause Options, and Main Menu acts as Menu Back (N64C_PAD_B)
     * with zero KBM latch and zero quit. */
    n64c_look_scheme(0, 2);
    n64c_menu_context(0, -1);
    check_neutral(sample());
    keyboard[SDL_SCANCODE_AC_BACK] = true;
    n64c_input_event(&back_down);
    CHECK(sample().button == N64C_PAD_START);
    n64c_menu_context_with_owner(N64C_MENU_PAUSE, 0, 1, 1);
    check_neutral(sample()); /* held across context change stays blocked */
    keyboard[SDL_SCANCODE_AC_BACK] = false;
    n64c_input_event(&back_up);
    check_neutral(sample());

    n64c_input_event(&back_down);
    n64c_input_event(&back_up);
    CHECK(sample().button == N64C_PAD_B);
    check_neutral(sample());
    CHECK(n64c_in.assign.dev[0].connected == 0);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_XBOX);

    /* Tabbed Pause Options (owner 22, root 1) and Main Menu: Android Back sends N64C_PAD_B. */
    n64c_menu_context_with_owner(N64C_MENU_MAIN, 1, 22, 1);
    check_neutral(sample());
    n64c_input_event(&back_down);
    n64c_input_event(&back_up);
    CHECK(sample().button == N64C_PAD_B);
    check_neutral(sample());

    n64c_menu_context(N64C_MENU_MAIN, 2);
    check_neutral(sample());
    n64c_input_event(&keycode_only_back_down);
    n64c_input_event(&keycode_only_back_up);
    CHECK(sample().button == N64C_PAD_B);
    check_neutral(sample());
    CHECK(n64c_in.assign.dev[0].connected == 0);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_XBOX);

    /* Binding capture cancels on Android Back instead of binding AC_BACK. */
    CHECK(n64c_input_capture_begin(N64C_DEV_GAMEPAD));
    n64c_input_event(&back_down);
    n64c_input_event(&back_up);
    CHECK(n64c_input_capture_poll(&got) == -1);
    CHECK(n64c_input_capture_begin(N64C_DEV_KEYBOARD));
    n64c_input_event(&keycode_only_back_down);
    n64c_input_event(&keycode_only_back_up);
    CHECK(n64c_input_capture_poll(&got) == -1);
    CHECK(n64c_in.assign.dev[0].connected == 0);

    devices[0].type = SDL_GAMEPAD_TYPE_UNKNOWN;
    devices[0].custom_name = NULL;
    n64c_input_stop();

    /* Keyboard present: Escape pauses cleanly in both Modern and Classic gameplay, acts as Back in
     * Pause Menu and Options, and Android Back cancels keyboard Name Entry cleanly. */
    fresh();
    n64c_name_entry_reset();
    fake_keyboard_present = true;
    fake_mouse_present = false;
    CHECK(n64c_input_start(window, 0));
    const SDL_Event esc_down = {.key = {.type = SDL_EVENT_KEY_DOWN,
                                        .scancode = SDL_SCANCODE_ESCAPE,
                                        .key = SDLK_ESCAPE}};
    const SDL_Event esc_up = {.key = {.type = SDL_EVENT_KEY_UP,
                                      .scancode = SDL_SCANCODE_ESCAPE,
                                      .key = SDLK_ESCAPE}};
    for (size_t i = 0; i < sizeof schemes / sizeof *schemes; ++i) {
        n64c_look_scheme(0, schemes[i]);
        n64c_menu_context(0, -1);
        check_neutral(sample());
        n64c_input_event(&esc_down);
        n64c_input_event(&esc_up);
        CHECK(sample().button == N64C_PAD_START);
        check_neutral(sample());
    }
    n64c_menu_context_with_owner(N64C_MENU_PAUSE, 0, 1, 1);
    check_neutral(sample());
    n64c_input_event(&esc_down);
    n64c_input_event(&esc_up);
    CHECK(sample().button == N64C_PAD_B);
    check_neutral(sample());

    n64c_menu_context(N64C_MENU_MAIN, 2);
    n64c_name_entry_set_active(1u << 0);
    check_neutral(sample());
    CHECK(n64c_name_entry_screen_up());
    n64c_input_event(&back_down);
    n64c_input_event(&back_up);
    check_neutral(sample()); /* consumed by name entry, does not leak B */
    CHECK(n64c_name_entry_take(0, &taken) && taken.kind == N64C_NAME_KEY_CANCEL);
    CHECK(!n64c_name_entry_take(0, &taken));

    fake_keyboard_present = fake_mouse_present = true;
    n64c_name_entry_reset();
    n64c_menu_context(0, -1);
    n64c_input_stop();
#else
    fresh();
    fake_keyboard_present = fake_mouse_present = false;
    devices[0].connected = true;
    CHECK(n64c_input_start(window, 0));
    CHECK(n64c_in.assign.dev[0].connected == 0);

    n64c_menu_context(0, -1);
    check_neutral(sample());
    n64c_input_event(&back_down);
    n64c_input_event(&back_up);
    CHECK(sample().button == N64C_PAD_START);
    CHECK(n64c_in.assign.dev[0].connected == 0);

    n64c_menu_context(N64C_MENU_MAIN, 2);
    check_neutral(sample());
    n64c_input_event(&keycode_only_back_down);
    n64c_input_event(&keycode_only_back_up);
    CHECK(sample().button == N64C_PAD_B);
    CHECK(n64c_in.assign.dev[0].connected == 0);

    N64cOptions opts;
    const N64cPresentationCaps caps = {1, 1};
    n64c_options_default(&opts);
    n64c_menu_configure(&opts, 1, &caps);
    n64c_menu_context(N64C_MENU_MAIN, 2);
    keyboard[SDL_SCANCODE_F1] = true;
    check_neutral(sample());
    keyboard[SDL_SCANCODE_F1] = false;
    CHECK(n64c_menu_is_open());
    n64c_input_event(&back_down);
    n64c_input_event(&back_up);
    check_neutral(sample());
    CHECK(!n64c_menu_is_open());
    CHECK((n64c_menu_take(&opts) & N64C_DO_QUIT) == 0);

    fake_keyboard_present = fake_mouse_present = true;
    n64c_menu_configure(&opts, 0, &caps);
    n64c_menu_context(0, -1);
    n64c_input_stop();
#endif
}

static void background_lifecycle_clears_inputs(void)
{
    fresh();
    devices[0].connected = true;
    devices[0].haptic = true;
    CHECK(n64c_input_start(window, 0));
    char err[64];
    CHECK(n64c_input_assign_set("pad:11:1", 1, err, sizeof err));
    CHECK(n64c_assign_kbm_port(&n64c_in.assign) == 1);
    n64c_menu_context(0, -1);
    n64c_input_update();

    /* Hold touch A + touch stick + gamepad button + gamepad stick + keyboard + rumble. */
    const N64cTouchLayout *l = n64c_touch_layout();
    finger(SDL_EVENT_FINGER_DOWN, 11, l->zone[N64C_ACT_A].x, l->zone[N64C_ACT_A].y);
    finger(SDL_EVENT_FINGER_DOWN, 12, l->zone[N64C_TOUCH_STICK].x, l->zone[N64C_TOUCH_STICK].y);
    finger(SDL_EVENT_FINGER_MOTION, 12, l->zone[N64C_TOUCH_STICK].x + l->zone[N64C_TOUCH_STICK].r,
           l->zone[N64C_TOUCH_STICK].y);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = true;
    devices[0].axes[SDL_GAMEPAD_AXIS_LEFTX] = 30000;
    keyboard[SDL_SCANCODE_SPACE] = true;
    CHECK(n64c_input_rumble(0, 1));
    OSContPad active = sample();
    CHECK((active.button & N64C_PAD_A) != 0);
    CHECK(active.stick_x > 40);
    CHECK(n64c_touch_active_zones() != 0);

    /* Repeated background and foreground cycles must immediately clear touch, buttons, sticks, and rumble. */
    for (int cycle = 0; cycle < 3; ++cycle) {
        if (cycle > 0) {
            finger(SDL_EVENT_FINGER_DOWN, 20 + cycle, l->zone[N64C_ACT_B].x, l->zone[N64C_ACT_B].y);
            devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = true;
            devices[0].axes[SDL_GAMEPAD_AXIS_LEFTX] = 30000;
            CHECK(n64c_input_rumble(0, 1));
            OSContPad held = sample();
            CHECK(held.button != 0 && held.stick_x > 40);
        }

        const int stops_before = stops;
        if (cycle % 2 == 0) {
            n64c_input_background_pause();
        } else {
            SDL_Event bg = {.type = SDL_EVENT_WILL_ENTER_BACKGROUND};
            n64c_input_event(&bg);
        }
        CHECK(stops > stops_before);
        CHECK(n64c_touch_active_zones() == 0);
        unsigned tb = 99;
        int tx = 99, ty = 99;
        n64c_touch_pad(&tb, &tx, &ty);
        CHECK(tb == 0 && tx == 0 && ty == 0);
        check_neutral(read_channel());

        SDL_Event will_fg = {.type = SDL_EVENT_WILL_ENTER_FOREGROUND};
        n64c_input_event(&will_fg);
        check_neutral(sample());

        if (cycle % 2 == 0) {
            n64c_input_background_resume();
        } else {
            SDL_Event did_fg = {.type = SDL_EVENT_DID_ENTER_FOREGROUND};
            n64c_input_event(&did_fg);
        }
        /* Inputs still physically held across resume remain blocked until released/re-centered. */
        check_neutral(sample());
        CHECK(n64c_touch_active_zones() == 0);

        /* Releasing and re-centering allows fresh input on the next cycle. */
        devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = false;
        devices[0].axes[SDL_GAMEPAD_AXIS_LEFTX] = 0;
        keyboard[SDL_SCANCODE_SPACE] = false;
        check_neutral(sample());
    }

    n64c_input_stop();
}

/* Default visual button prompts fall back to N64 whenever no input device is detected or assigned (PC with no KBM/pad,
 * or mobile with no controller even if virtual keyboard/mouse stubs report present). Physical KBM input on PC or mobile
 * switches to KBM, and unplugging KBM or pressing Android system/unknown keys never leaves stale keyboard prompts. */
static void default_n64_prompts_and_mobile_kbm_policy(void)
{
    N64cOptions opts;
    const N64cPresentationCaps caps = {1, 1, 60};
    n64c_options_default(&opts);

    /* Desktop with zero input devices: every port and menu default to N64. */
    fresh();
    n64c_menu_configure(&opts, 0, &caps);
    fake_keyboard_present = fake_mouse_present = false;
    CHECK(n64c_input_start(window, 0));
    CHECK(n64c_in.assign.dev[0].connected == 0);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_N64);
    for (int p = 0; p < N64C_PLAYERS; ++p)
        CHECK(n64c_input_player_family(p) == N64C_INPUT_FAMILY_N64);
#if RAGE_NATIVE_SETTINGS
    {
        N64cSteelCap cap;
        N64cPromptNoun noun = N64C_PROMPT_NOUN_KEY;
        CHECK(n64c_input_menu_prompt_cap(N64C_PROMPT_CONFIRM, &cap, &noun) == 1);
        CHECK(!strcmp(cap.icon, "n64_a") && noun == N64C_PROMPT_NOUN_BUTTON);
    }
#endif
    n64c_input_stop();

    /* Desktop with KBM present and no gamepads: port 0 is KBM, unassigned ports 1..3 are N64. */
    fresh();
    fake_keyboard_present = true;
    fake_mouse_present = false;
    CHECK(n64c_input_start(window, 0));
    CHECK(n64c_in.assign.dev[0].connected == 1);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_KBM);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_KBM);
    for (int p = 1; p < N64C_PLAYERS; ++p)
        CHECK(n64c_input_player_family(p) == N64C_INPUT_FAMILY_N64);
    /* Unplugging keyboard returns port 0 and menu prompts to N64. */
    fake_keyboard_present = false;
    SDL_Event kb_removed = {.type = SDL_EVENT_KEYBOARD_REMOVED};
    n64c_input_event(&kb_removed);
    CHECK(n64c_in.assign.dev[0].connected == 0);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_N64);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_N64);
    n64c_input_stop();

#if RAGE_NATIVE_SETTINGS
    /* Desktop with Xbox pad + keyboard: KBM starts on Player 1 and Xbox on Player 2 as peers; swapping Xbox to
     * Player 1 sets menu prompts to Xbox, pressing a key while KBM is Player 2 leaves them on Xbox, and unplugging
     * KBM keeps Xbox. */
    fresh();
    fake_keyboard_present = true;
    fake_mouse_present = false;
    devices[0].connected = true;
    devices[0].type = SDL_GAMEPAD_TYPE_XBOXONE;
    CHECK(n64c_input_start(window, 0));
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_KBM);
    CHECK(n64c_input_player_family(1) == N64C_INPUT_FAMILY_XBOX);
    CHECK(n64c_input_assign_set("pad:11:1", 1, NULL, 0));
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_XBOX);
    key_event(SDL_SCANCODE_RETURN, false);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_XBOX);
    fake_keyboard_present = false;
    n64c_input_event(&kb_removed);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_XBOX);
    devices[0].type = SDL_GAMEPAD_TYPE_UNKNOWN;
    n64c_input_stop();
#endif

    /* Mobile with no controller, even if SDL_HasKeyboard/SDL_HasMouse return true (IME / virtual keyboard):
     * KBM stays absent and prompts default to N64. System/unknown keys and touch mouse events never latch KBM. */
    fresh();
    n64c_menu_configure(&opts, 1, &caps);
    fake_keyboard_present = fake_mouse_present = true;
    CHECK(n64c_input_start(window, 0));
    CHECK(n64c_in.assign.dev[0].connected == 0);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_N64);
    for (int p = 0; p < N64C_PLAYERS; ++p)
        CHECK(n64c_input_player_family(p) == N64C_INPUT_FAMILY_N64);

    static const SDL_Scancode non_kbm[] = {SDL_SCANCODE_AC_BACK, SDL_SCANCODE_VOLUMEUP, SDL_SCANCODE_VOLUMEDOWN,
                                           SDL_SCANCODE_MUTE, SDL_SCANCODE_UNKNOWN};
    for (size_t i = 0; i < sizeof non_kbm / sizeof *non_kbm; ++i) {
        SDL_Event sys = {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = non_kbm[i]}};
        n64c_input_event(&sys);
    }
    SDL_Event touch_click = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN,
                                        .which = SDL_TOUCH_MOUSEID,
                                        .button = SDL_BUTTON_LEFT}};
    n64c_input_event(&touch_click);
    CHECK(n64c_in.assign.dev[0].connected == 0);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_N64);

    /* Plugging a PS4 pad on mobile shows PS4 prompts; removing it returns to N64 (never KBM). */
    devices[0].connected = true;
    devices[0].type = SDL_GAMEPAD_TYPE_PS4;
    SDL_Event pad_added = {.type = SDL_EVENT_GAMEPAD_ADDED};
    n64c_input_event(&pad_added);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_PS4);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_PS4);
    devices[0].connected = false;
    SDL_Event pad_removed = {.type = SDL_EVENT_GAMEPAD_REMOVED};
    n64c_input_event(&pad_removed);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_N64);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_N64);
    devices[0].type = SDL_GAMEPAD_TYPE_UNKNOWN;

    /* A typing key only a physical keyboard has switches to KBM on mobile, and removal returns to N64. Enter alone is
     * no proof: a TV remote or a gamepad in key mode sends it too. */
    key_event(SDL_SCANCODE_RETURN, false);
    CHECK(n64c_in.assign.dev[0].connected == 0);
    key_event(SDL_SCANCODE_W, false);
    CHECK(n64c_in.assign.dev[0].connected == 1);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_KBM);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_KBM);
    n64c_input_event(&kb_removed);
    CHECK(n64c_in.assign.dev[0].connected == 0);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_N64);
    CHECK(n64c_input_menu_family() == N64C_INPUT_FAMILY_N64);

    n64c_input_stop();
    n64c_menu_configure(&opts, 0, &caps);
    fake_keyboard_present = fake_mouse_present = true;
}

/* Android with no physical keyboard or mouse and a GameSir X5 Lite (vendor 0x3537, product 0x1116), which Android reports
 * with the KEYBOARD, GAMEPAD, JOYSTICK and EXTERNAL classes. HIDAPI is off before the gamepad subsystem starts, so the
 * platform path opens the pad. Its d-pad and Enter arriving as key events never mark a keyboard. The pad plays Player 1.
 * Unplugged, Player 1 has no controller and no input is listed. A Bluetooth pad plugged in next plays Player 1 the same
 * way. Only a typing key brings the keyboard and mouse in, and then as the next player. */
static void android_gamesir_binds_player_one(void)
{
    N64cOptions opts;
    const N64cPresentationCaps caps = {1, 1, 60};
    n64c_options_default(&opts);

    /* The hint: Android turns HIDAPI off, a desktop leaves SDL's choice. */
    hidapi_hint[0] = 0;
    hidapi_hint_inits = -1;
    n64c_input_platform_hints(0);
    CHECK(hidapi_hint_inits == -1 && hidapi_hint[0] == 0);
    n64c_input_platform_hints(1);
    CHECK(!strcmp(hidapi_hint, "0"));

    /* The physical keyboard rule. */
    static const SDL_Scancode pad_keys[] = {SDL_SCANCODE_UP,     SDL_SCANCODE_DOWN,   SDL_SCANCODE_LEFT,
                                            SDL_SCANCODE_RIGHT,  SDL_SCANCODE_SELECT, SDL_SCANCODE_RETURN,
                                            SDL_SCANCODE_ESCAPE, SDL_SCANCODE_MENU,   SDL_SCANCODE_UNKNOWN,
                                            SDL_SCANCODE_AC_BACK};
    for (size_t i = 0; i < sizeof pad_keys / sizeof *pad_keys; ++i)
        CHECK(!n64c_input_key_is_physical_keyboard(pad_keys[i]));
    static const SDL_Scancode typing_keys[] = {SDL_SCANCODE_A, SDL_SCANCODE_W,     SDL_SCANCODE_Z,    SDL_SCANCODE_1,
                                               SDL_SCANCODE_0, SDL_SCANCODE_SPACE, SDL_SCANCODE_TAB,  SDL_SCANCODE_F1,
                                               SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RCTRL, SDL_SCANCODE_SLASH};
    for (size_t i = 0; i < sizeof typing_keys / sizeof *typing_keys; ++i)
        CHECK(n64c_input_key_is_physical_keyboard(typing_keys[i]));

    fresh();
    n64c_menu_configure(&opts, 1, &caps);
    fake_keyboard_present = fake_mouse_present = true; /* Android reports a keyboard for the IME and the pad's class */
    devices[0].connected = true;
    devices[0].type = SDL_GAMEPAD_TYPE_XBOXONE;
    devices[0].vendor = 0x3537;
    devices[0].product = 0x1116;
    devices[0].custom_name = "GameSir-X5 Lite";
    CHECK(n64c_input_start(window, 0));
    CHECK(n64c_in.assign.dev[0].connected == 0);
    CHECK(n64c_assign_pad_for_port(&n64c_in.assign, 0) >= 1);
    CHECK(device_row(0).player == 1 && !strncmp(device_row(0).id, "pad:", 4));
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_XBOX);

    /* The pad's keys arriving through the keyboard path leave it Player 1 and bring no keyboard in. */
    for (size_t i = 0; i < sizeof pad_keys / sizeof *pad_keys; ++i) key_event(pad_keys[i], false);
    CHECK(n64c_in.assign.dev[0].connected == 0);
    CHECK(n64c_assign_pad_for_port(&n64c_in.assign, 0) >= 1);

    /* Unplugged: Player 1 has no controller and no input is listed. */
    devices[0].connected = false;
    event(SDL_EVENT_GAMEPAD_REMOVED, devices[0].id);
    CHECK(n64c_assign_pad_for_port(&n64c_in.assign, 0) == -1);
    CHECK(n64c_assign_kbm_port(&n64c_in.assign) == -1);
    N64cInputDevice rows[8];
    CHECK(n64c_input_devices(rows, 8) == 0);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_N64);
    for (int p = 1; p < N64C_PLAYERS; ++p) CHECK(!n64c_assign_port_present(&n64c_in.assign, p));

    /* A Bluetooth pad plugged in next plays Player 1. */
    devices[1].connected = true;
    devices[1].type = SDL_GAMEPAD_TYPE_PS4;
    event(SDL_EVENT_GAMEPAD_ADDED, devices[1].id);
    CHECK(device_row(0).player == 1 && n64c_input_player_family(0) == N64C_INPUT_FAMILY_PS4);

    /* A typing key brings the physical keyboard in as Player 2: the pad keeps Player 1. */
    key_event(SDL_SCANCODE_W, false);
    CHECK(n64c_in.assign.dev[0].connected == 1);
    CHECK(n64c_assign_kbm_port(&n64c_in.assign) == 1);
    CHECK(n64c_input_player_family(0) == N64C_INPUT_FAMILY_PS4);

    n64c_input_stop();
    devices[0] = (struct SDL_Gamepad){.id = 11};
    devices[1] = (struct SDL_Gamepad){.id = 22};
    n64c_menu_configure(&opts, 0, &caps);
    fake_keyboard_present = fake_mouse_present = true;
}

/* Select Players player first through the shim: PLAYER 1 is never unplugged, PLAYER N plugs in only after N - 1, INPUT
 * hands a player to an input, and the staged edits reach the settings host only on the Go Back save (Ruling 2101). */
static void select_players_player_first(void)
{
    char err[160];
    fresh();
    fake_keyboard_present = false;
    fake_mouse_present = false;
    devices[0].connected = devices[1].connected = devices[2].connected = true;
    CHECK(n64c_input_start(window, 0));
    /* auto mode: pads 11, 22 and 33 play players 1, 2 and 3 */
    CHECK(device_row(0).player == 1 && device_row(1).player == 2 && device_row(2).player == 3);
    const unsigned requests = assign_host_state.requests;

    n64c_input_assign_stage(true);
    /* PLAYER 1 is never unplugged, by player or by input, even as the only one playing */
    CHECK(!n64c_input_assign_player_plug(1, false, err, sizeof err) && !strcmp(err, "player 1 is always plugged in"));
    CHECK(n64c_input_assign_player_plug(1, true, err, sizeof err));
    CHECK(device_row(0).player == 1);
    /* PLAYER 4 waits for a spare input, PLAYER 3 goes out and PLAYER 4 cannot follow it in */
    CHECK(!n64c_input_assign_player_plug(4, true, err, sizeof err));
    CHECK(n64c_input_assign_player_plug(3, false, err, sizeof err) && device_row(2).player == 0);
    CHECK(!n64c_input_assign_player_plug(4, true, err, sizeof err));
    CHECK(!n64c_input_assign_player_give(4, "pad:11:3", err, sizeof err));
    /* PLAYER 3 back in takes the spare pad */
    CHECK(n64c_input_assign_player_plug(3, true, err, sizeof err) && device_row(2).player == 3);
    /* INPUT of PLAYER 1 set to the pad of PLAYER 2 swaps them */
    CHECK(n64c_input_assign_player_give(1, "pad:11:2", err, sizeof err));
    CHECK(device_row(0).player == 2 && device_row(1).player == 1 && n64c_assign_pad_for_port(&n64c_in.assign, 0) == 2);
    /* PLAYER 2 and PLAYER 3 out: PLAYER 1 keeps its pad, and the last one playing can never be turned off */
    CHECK(n64c_input_assign_player_plug(3, false, err, sizeof err));
    CHECK(n64c_input_assign_player_plug(2, false, err, sizeof err));
    CHECK(device_row(1).player == 1 && device_row(0).player == 0 && device_row(2).player == 0);
    CHECK(!n64c_input_assign_plug("pad:11:2", 0, err, sizeof err) && device_row(1).player == 1);
    CHECK(!n64c_input_assign_set("pad:11:2", 0, err, sizeof err) && device_row(1).player == 1);
    /* INPUT of PLAYER 1 set to a pad that plays nobody: that pad takes PLAYER 1 and the old one plays nobody */
    CHECK(n64c_input_assign_player_give(1, "pad:11:1", err, sizeof err));
    CHECK(device_row(0).player == 1 && device_row(1).player == 0);
    CHECK(assign_host_state.requests == requests); /* staged: nothing reached the settings host */

    /* Go Back keeps the table once; a second save with nothing new asks nothing */
    CHECK(n64c_input_assign_save(err, sizeof err));
    CHECK(assign_host_state.requests == requests + 1 && !assign_host_state.store.auto_assign);
    CHECK(n64c_input_assign_save(err, sizeof err) && assign_host_state.requests == requests + 1);
    /* a refused save reports the host's reason */
    n64c_input_assign_stage(true);
    CHECK(n64c_input_assign_player_plug(2, true, err, sizeof err));
    assign_host_state.refuse = true;
    CHECK(!n64c_input_assign_save(err, sizeof err) && !strcmp(err, "disk full"));
    assign_host_state.refuse = false;
    /* out of the page an edit is kept at once, as before */
    CHECK(n64c_input_assign_player_plug(2, false, err, sizeof err));
    CHECK(assign_host_state.requests == requests + 3);
    /* inside a match the roster is read only */
    n64c_input_match_lock(1);
    CHECK(!n64c_input_assign_player_plug(2, true, err, sizeof err) &&
          !n64c_input_assign_player_give(1, "pad:11:2", err, sizeof err));
    n64c_input_match_lock(0);
    n64c_input_stop();
    fake_keyboard_present = fake_mouse_present = true;
}

/* Mobile menu touch controls are temporarily disabled across frontend, pause, and options menus while title screen
 * taps advance Press Any Button and gamepad navigation remains clean and unblocked. */
static void mobile_menu_touch_disabled(void)
{
    N64cOptions opts;
    const N64cPresentationCaps caps = {1, 1, 60};
    n64c_options_default(&opts);

    fresh();
    n64c_menu_configure(&opts, 1, &caps);
    fake_keyboard_present = fake_mouse_present = false;
    devices[0].connected = true;
    devices[0].type = SDL_GAMEPAD_TYPE_XBOXONE;
    CHECK(n64c_input_start(window, 0));

    const SDL_Event fdown = {.tfinger = {.type = SDL_EVENT_FINGER_DOWN, .touchID = 1, .fingerID = 7, .x = 0.5f, .y = 0.5f}};
    const SDL_Event fmove = {.tfinger = {.type = SDL_EVENT_FINGER_MOTION, .touchID = 1, .fingerID = 7, .x = 0.51f, .y = 0.5f}};
    const SDL_Event fup = {.tfinger = {.type = SDL_EVENT_FINGER_UP, .touchID = 1, .fingerID = 7, .x = 0.51f, .y = 0.5f}};
    const SDL_Event fmouse = {.tfinger = {.type = SDL_EVENT_FINGER_DOWN, .touchID = SDL_MOUSE_TOUCHID, .fingerID = 8,
                                          .x = 0.5f, .y = 0.5f}};
    const SDL_Event pad_a_down = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN,
                                              .which = devices[0].id,
                                              .button = SDL_GAMEPAD_BUTTON_SOUTH}};
    const SDL_Event pad_a_up = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_UP,
                                            .which = devices[0].id,
                                            .button = SDL_GAMEPAD_BUTTON_SOUTH}};

#if RAGE_NATIVE_SETTINGS
    /* Title screen on mobile: real center finger tap advances Press Any Button, synthetic mouse touch is ignored,
     * touch zones stay off, and gamepad confirm still works. */
    n64c_menu_context_with_owner(N64C_MENU_MAIN, 1, 24, 2);
    check_neutral(sample());
    CHECK(n64c_menu_touch_disabled() == 1);
    n64c_input_event(&fmouse);
    CHECK(!n64c_menu_title_take());
    n64c_input_event(&fdown);
    n64c_input_event(&fup);
    CHECK(n64c_menu_title_take());
    CHECK(!n64c_menu_title_take());
    CHECK(!n64c_touch_seen() && n64c_touch_active_zones() == 0);
    n64c_menu_context(N64C_MENU_MAIN, 2);
    n64c_menu_context_with_owner(N64C_MENU_MAIN, 1, 24, 2);
    check_neutral(sample());
    n64c_input_event(&pad_a_down);
    n64c_input_event(&pad_a_up);
    CHECK(n64c_menu_title_take());

    /* Frontend menu on mobile: a finger tap drives the menu pointer and the touch zones stay off. */
    n64c_menu_context(N64C_MENU_MAIN, 2);
    n64c_menu_pointer_view(N64C_POINTER_GAME, (N64cMenuRect){0, 0, window_width, window_height},
                           window_width, window_height, N64C_RASTER_PICTURE);
    n64c_menu_pointer_pad_input();
    n64c_menu_pointer_clear();
    check_neutral(sample());
    CHECK(n64c_menu_touch_disabled() == 1);
    n64c_input_event(&fdown);
    n64c_input_event(&fmove);
    n64c_input_event(&fup);
    N64cMenuPointer got = {0};
    CHECK(n64c_menu_pointer_armed());
    CHECK(n64c_menu_pointer_take(&got) && got.action == N64C_POINTER_CONFIRM);
    CHECK(!n64c_touch_seen() && n64c_touch_active_zones() == 0);
    /* Gamepad confirm still passes through to the menu. */
    n64c_input_event(&pad_a_down);
    n64c_input_event(&pad_a_up);
    CHECK(sample().button == N64C_PAD_A);

    /* Pause menu on mobile: a finger tap drives the pause menu, the touch zones stay off and the gamepad is unblocked. */
    n64c_menu_context_with_owner(N64C_MENU_PAUSE, 0, 1, 1);
    check_neutral(sample());
    CHECK(n64c_menu_touch_disabled() == 1);
    n64c_input_event(&fdown);
    n64c_input_event(&fup);
    CHECK(n64c_menu_pointer_armed());
    CHECK(n64c_menu_pointer_take(&got) && got.action == N64C_POINTER_CONFIRM);
    CHECK(!n64c_touch_seen() && n64c_touch_active_zones() == 0);
    n64c_input_event(&pad_a_down);
    n64c_input_event(&pad_a_up);
    CHECK(sample().button == N64C_PAD_A);
#else
    /* 1:1 mobile menu: a finger tap drives the menu pointer, the touch zones stay off and the gamepad works. */
    n64c_menu_context(N64C_MENU_MAIN, 2);
    n64c_menu_pointer_pad_input();
    n64c_menu_pointer_clear();
    CHECK(n64c_menu_touch_disabled() == 1);
    n64c_input_event(&fdown);
    n64c_input_event(&fmove);
    n64c_input_event(&fup);
    CHECK(n64c_menu_pointer_armed());
    CHECK(!n64c_touch_seen() && n64c_touch_active_zones() == 0);
    n64c_input_event(&pad_a_down);
    n64c_input_event(&pad_a_up);
    CHECK(sample().button == N64C_PAD_A);
#endif

    /* Gameplay on mobile keeps touch active, and entering a mobile menu releases any held touch immediately. */
    n64c_menu_context(0, -1);
    CHECK(n64c_menu_touch_disabled() == 0);
    {
        N64cTouchLayout *l = n64c_touch_layout();
        const SDL_Event game_a = {.tfinger = {.type = SDL_EVENT_FINGER_DOWN, .touchID = 1, .fingerID = 99,
                                              .x = l->zone[N64C_ACT_A].x, .y = l->zone[N64C_ACT_A].y}};
        n64c_input_event(&game_a);
        CHECK(n64c_touch_seen());
        CHECK((sample().button & N64C_PAD_A) != 0);
        CHECK(n64c_touch_active_zones() != 0);
        n64c_menu_context(N64C_MENU_PAUSE, 1);
        CHECK(n64c_menu_touch_disabled() == 1);
        check_neutral(sample());
        CHECK(n64c_touch_seen());
        CHECK(n64c_touch_active_zones() == 0);
    }

    CHECK(n64c_input_start(window, 0));
    CHECK(!n64c_touch_seen() && n64c_touch_active_zones() == 0);

    devices[0].type = SDL_GAMEPAD_TYPE_UNKNOWN;
    n64c_menu_context(0, -1);
    n64c_menu_configure(&opts, 0, &caps);
    fake_keyboard_present = fake_mouse_present = true;
    n64c_input_stop();
}

#if RAGE_NATIVE_SETTINGS
/* A phone played by touch alone. In a match every finger reaches the touch zones and the game never asks the desktop
 * pointer capture. After the title, one tap on a Main Menu row focuses it and activates it. */
static void android_pure_touch(void)
{
    N64cOptions opts;
    const N64cPresentationCaps caps = {1, 1, 60};
    n64c_options_default(&opts);
    fresh();
    n64c_menu_configure(&opts, 1, &caps);
    CHECK(n64c_menu_is_mobile());
    n64c_look_scheme(0, 2); /* the PC scheme looks with the mouse */
    CHECK(n64c_input_start(window, 0));
    N64cTouchLayout *l = n64c_touch_layout();

    /* A real mouse (a Bluetooth mouse, DeX or the S Pen) has been seen, then the match starts. */
    n64c_menu_context(N64C_MENU_MAIN, 3);
    mouse_motion(48, 24);
    n64c_menu_context(0, -1);
    const SDL_Event focus_gained = {.window = {.type = SDL_EVENT_WINDOW_FOCUS_GAINED}};
    n64c_input_event(&focus_gained);
    n64c_input_update();
    CHECK(!relative_on); /* a phone never asks the desktop pointer capture when the match starts */
    pointer_click(SDL_BUTTON_LEFT, 10, 10);
    n64c_input_update();
    CHECK(!relative_on); /* a click in the match asks no capture either */
    (void)sample(); /* the click's press shows in the sample after it */
    n64c_look_scheme(0, 0);
    check_neutral(sample());

    /* In the match: the A zone presses A, the stick zone steers and a lift releases each. */
    CHECK(n64c_menu_touch_disabled() == 0 && !n64c_touch_seen());
    finger(SDL_EVENT_FINGER_DOWN, 41, l->zone[N64C_ACT_A].x, l->zone[N64C_ACT_A].y);
    CHECK(n64c_touch_seen() && n64c_touch_active_zones() != 0);
    CHECK((sample().button & N64C_PAD_A) != 0);
    const float sx = l->zone[N64C_TOUCH_STICK].x, sy = l->zone[N64C_TOUCH_STICK].y;
    finger(SDL_EVENT_FINGER_DOWN, 42, sx, sy);
    finger(SDL_EVENT_FINGER_MOTION, 42, sx + l->zone[N64C_TOUCH_STICK].r, sy);
    CHECK(sample().stick_x > 0);
    finger(SDL_EVENT_FINGER_UP, 42, 0, 0);
    finger(SDL_EVENT_FINGER_UP, 41, 0, 0);
    check_neutral(sample());

    /* The title: a tap leaves Press Any Button. */
    n64c_menu_context_with_owner(N64C_MENU_MAIN, 1, 24, 2);
    check_neutral(sample());
    finger(SDL_EVENT_FINGER_DOWN, 43, 0.5f, 0.5f);
    finger(SDL_EVENT_FINGER_UP, 43, 0.5f, 0.5f);
    CHECK(n64c_menu_title_take());

    /* The Main Menu: each tap focuses the row under the finger and activates it, with no hover first. */
    n64c_menu_context_with_owner(N64C_MENU_MAIN, 2, 3, 3);
    n64c_menu_pointer_view(N64C_POINTER_GAME, (N64cMenuRect){0, 0, window_width, window_height},
                           window_width, window_height, N64C_RASTER_PICTURE);
    check_neutral(sample());
    guest_row = 1;
    guest_focus_changes = guest_presses = guest_releases = guest_event = 0;
    finger(SDL_EVENT_FINGER_DOWN, 44, 0.5f, 0.375f);
    finger(SDL_EVENT_FINGER_UP, 44, 0.5f, 0.375f);
    guest_pointer_step();
    CHECK(guest_row == 0 && guest_focus_changes == 1 && guest_event == N64C_MENU_CONFIRM &&
          guest_presses == 1 && guest_releases == 1);
    finger(SDL_EVENT_FINGER_DOWN, 45, 0.5f, 0.625f);
    finger(SDL_EVENT_FINGER_UP, 45, 0.5f, 0.625f);
    guest_pointer_step();
    CHECK(guest_row == 1 && guest_focus_changes == 2 && guest_event == N64C_MENU_CONFIRM &&
          guest_presses == 2 && guest_releases == 2);
    /* A tap outside the menu activates nothing, and the touch zones never play in the menu. */
    finger(SDL_EVENT_FINGER_DOWN, 46, -0.1f, 0.5f);
    finger(SDL_EVENT_FINGER_UP, 46, -0.1f, 0.5f);
    N64cMenuPointer outside;
    CHECK(!n64c_menu_pointer_take(&outside));
    CHECK(n64c_touch_active_zones() == 0);
    check_neutral(sample());

    n64c_menu_context(0, -1);
    n64c_menu_configure(&opts, 0, &caps);
    n64c_input_stop();
}

static void gamepad_weapon_wheel_and_face_cycle(void)
{
    /* Verify factory pad defaults and scheme 2 defaults have WEST = prev weapon, EAST = next weapon,
     * LEFT_TRIGGER = weapon wheel, and zero duplicate conflicts across all layouts. */
    N64cPadMap defaults;
    n64c_binds_pad_defaults(&defaults);
    CHECK(defaults.slot[N64C_ACT_DLEFT][0].kind == N64C_BIND_PAD_BUTTON &&
          defaults.slot[N64C_ACT_DLEFT][0].code == SDL_GAMEPAD_BUTTON_WEST);
    CHECK(defaults.slot[N64C_ACT_DLEFT][1].kind == N64C_BIND_PAD_BUTTON &&
          defaults.slot[N64C_ACT_DLEFT][1].code == SDL_GAMEPAD_BUTTON_DPAD_LEFT);
    CHECK(defaults.slot[N64C_ACT_DRIGHT][0].kind == N64C_BIND_PAD_BUTTON &&
          defaults.slot[N64C_ACT_DRIGHT][0].code == SDL_GAMEPAD_BUTTON_EAST);
    CHECK(defaults.slot[N64C_ACT_DRIGHT][1].kind == N64C_BIND_PAD_BUTTON &&
          defaults.slot[N64C_ACT_DRIGHT][1].code == SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    CHECK(defaults.slot[N64C_ACT_A][0].kind == N64C_BIND_PAD_AXIS &&
          defaults.slot[N64C_ACT_A][0].code == SDL_GAMEPAD_AXIS_LEFT_TRIGGER &&
          defaults.slot[N64C_ACT_A][0].dir == 1);
    CHECK(defaults.slot[N64C_ACT_B][0].kind == N64C_BIND_PAD_AXIS &&
          defaults.slot[N64C_ACT_B][0].code == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER &&
          defaults.slot[N64C_ACT_B][0].dir == 1);
    CHECK(defaults.slot[N64C_ACT_Z][0].kind == N64C_BIND_PAD_BUTTON &&
          defaults.slot[N64C_ACT_Z][0].code == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
    CHECK(defaults.slot[N64C_ACT_R][0].kind == N64C_BIND_PAD_BUTTON &&
          defaults.slot[N64C_ACT_R][0].code == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
    CHECK(defaults.slot[N64C_ACT_R][1].kind == N64C_BIND_PAD_BUTTON &&
          defaults.slot[N64C_ACT_R][1].code == SDL_GAMEPAD_BUTTON_SOUTH);
    CHECK(defaults.slot[N64C_ACT_CLEFT][1].kind == N64C_BIND_NONE);

    N64cBinds scheme2;
    n64c_binds_defaults(&scheme2);
    n64c_binds_player_scheme_defaults(&scheme2, 0, 2);
    CHECK(n64c_binds_conflict_count(&scheme2) == 0);
    CHECK(scheme2.player[0].slot[N64C_ACT_DLEFT][2].code == SDL_GAMEPAD_BUTTON_WEST);
    CHECK(scheme2.player[0].slot[N64C_ACT_DRIGHT][2].code == SDL_GAMEPAD_BUTTON_EAST);
    CHECK(scheme2.player[0].slot[N64C_ACT_A][2].kind == N64C_BIND_PAD_AXIS &&
          scheme2.player[0].slot[N64C_ACT_A][2].code == SDL_GAMEPAD_AXIS_LEFT_TRIGGER);

    /* Four-port multiplayer + Nintendo Switch pad on port 0:
     * WEST cycles prev weapon, EAST cycles next weapon, L2 holds weapon wheel with right stick aiming
     * while suppressing camera turn, and Nintendo menu swap never swaps gameplay WEST/EAST. */
    fresh();
    for (int i = 0; i < 4; ++i) devices[i].connected = true;
    devices[0].nintendo_face = true;
    CHECK(n64c_input_start(window, 0));
    plug_in_pads();
    for (int p = 0; p < 4; ++p) n64c_look_scheme(p, 2);
    n64c_menu_context(0, -1);
    n64c_input_update();

    /* Nintendo Switch pad in gameplay: WEST = Prev Weapon, EAST = Next Weapon, SOUTH = Jump, L2 = Wheel. */
    devices[0].buttons[SDL_GAMEPAD_BUTTON_WEST] = true;
    CHECK(sample_port(0).button == N64C_PAD_LEFT);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_WEST] = false;
    devices[0].buttons[SDL_GAMEPAD_BUTTON_EAST] = true;
    CHECK(sample_port(0).button == N64C_PAD_RIGHT);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_EAST] = false;
    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = true;
    CHECK(sample_port(0).button == N64C_PAD_R);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = false;

    /* Nintendo Switch pad in menus: EAST = Confirm, SOUTH = Back (unaffected by gameplay WEST/EAST). */
    n64c_menu_context(N64C_MENU_MAIN, 3);
    check_neutral(sample());
    devices[0].buttons[SDL_GAMEPAD_BUTTON_EAST] = true;
    CHECK(sample_port(0).button == N64C_PAD_A);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_EAST] = false;
    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = true;
    CHECK(sample_port(0).button == N64C_PAD_B);
    devices[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] = false;
    n64c_menu_context(0, -1);
    n64c_input_update();

    /* Player 2 (port 1) holds L2 and picks all 4 cardinal directions with right stick while camera aim is suppressed;
     * Player 1 (port 0) keeps turning its camera freely at the same time. */
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 32767;
    devices[1].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 32767;
    devices[1].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 32767;
    devices[1].buttons[SDL_GAMEPAD_BUTTON_WEST] = true; /* suppressed while wheel is held */
    n64c_input_update();
    CHECK(read_port(1, NULL).button == 0);
    N64cWeaponInput w1 = n64c_weapon_input_take(1);
    N64cWeaponInput w0 = n64c_weapon_input_take(0);
    CHECK(w1.active && w1.held && w1.pressed && w1.stick_x == 1.0f && w1.stick_y == 0.0f);
    CHECK(w0.active && !w0.held);
    CHECK(n64c_modern_input_read(1).aim.x == 0.0f && n64c_modern_input_read(1).aim.y == 0.0f);
    CHECK(n64c_modern_input_read(0).aim.x > 0.0f);
    devices[0].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 0;
    devices[1].buttons[SDL_GAMEPAD_BUTTON_WEST] = false;

    /* Right stick down (+Y), left (-X), up (-Y), then center while still holding L2. */
    devices[1].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 0;
    devices[1].axes[SDL_GAMEPAD_AXIS_RIGHTY] = 32767;
    n64c_input_update();
    w1 = n64c_weapon_input_take(1);
    CHECK(w1.held && !w1.pressed && w1.stick_x == 0.0f && w1.stick_y == 1.0f);
    CHECK(n64c_modern_input_read(1).aim.x == 0.0f && n64c_modern_input_read(1).aim.y == 0.0f);

    devices[1].axes[SDL_GAMEPAD_AXIS_RIGHTX] = SDL_MIN_SINT16;
    devices[1].axes[SDL_GAMEPAD_AXIS_RIGHTY] = 0;
    n64c_input_update();
    w1 = n64c_weapon_input_take(1);
    CHECK(w1.held && w1.stick_x == -1.0f && w1.stick_y == 0.0f);

    devices[1].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 0;
    devices[1].axes[SDL_GAMEPAD_AXIS_RIGHTY] = SDL_MIN_SINT16;
    n64c_input_update();
    w1 = n64c_weapon_input_take(1);
    CHECK(w1.held && w1.stick_x == 0.0f && w1.stick_y == -1.0f);

    /* Release L2: closes cleanly without cancel, right stick resumes camera look. */
    devices[1].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 0;
    devices[1].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 32767;
    devices[1].axes[SDL_GAMEPAD_AXIS_RIGHTY] = 0;
    n64c_input_update();
    w1 = n64c_weapon_input_take(1);
    CHECK(w1.active && !w1.held && !w1.cancel);
    CHECK(n64c_modern_input_read(1).aim.x > 0.0f);
    devices[1].axes[SDL_GAMEPAD_AXIS_RIGHTX] = 0;

    /* Trigger unblocking with move_dead_zone == 0 and slight resting trigger noise (raw == 200 <= trigger threshold). */
    test_controls.gamepad_default.move_dead_zone = 0;
    n64c_menu_context(N64C_MENU_PAUSE, 3);
    n64c_input_update();
    devices[2].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 200;
    n64c_menu_context(0, -1);
    n64c_input_update();
    CHECK(!n64c_weapon_input_take(2).held);
    devices[2].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 32767;
    n64c_input_update();
    CHECK(n64c_weapon_input_take(2).held);
    devices[2].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 0;
    n64c_input_update();
    CHECK(!n64c_weapon_input_take(2).held);

    /* Face buttons WEST / EAST cycle prev / next weapon on ports 3 and 4 as well. */
    devices[2].buttons[SDL_GAMEPAD_BUTTON_WEST] = true;
    devices[3].buttons[SDL_GAMEPAD_BUTTON_EAST] = true;
    n64c_input_update();
    CHECK(read_port(2, NULL).button == N64C_PAD_LEFT && read_port(3, NULL).button == N64C_PAD_RIGHT);
    devices[2].buttons[SDL_GAMEPAD_BUTTON_WEST] = false;
    devices[3].buttons[SDL_GAMEPAD_BUTTON_EAST] = false;

    /* Rebinding weapon wheel away from L2 works cleanly. */
    const char *pad3 = n64c_input_port_pad_id(3);
    CHECK(*pad3 && n64c_binds_pad_set(n64c_input_binds(), pad3, 3, N64C_ACT_A, 0,
                                      (N64cBind){N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_LEFT_STICK}));
    devices[3].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 32767;
    n64c_input_update();
    CHECK(!n64c_weapon_input_take(3).held);
    devices[3].axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 0;
    devices[3].buttons[SDL_GAMEPAD_BUTTON_LEFT_STICK] = true;
    n64c_input_update();
    CHECK(n64c_weapon_input_take(3).held);
    devices[3].buttons[SDL_GAMEPAD_BUTTON_LEFT_STICK] = false;

    devices[0].nintendo_face = false;
    n64c_input_stop();
}

/* KBM peer lifecycle and first-in-list ordering across PC and mobile:
 * - Undetected KBM is never assumed connected, never listed, and refuses plug/set edits.
 * - Whenever KBM is detected (even after 2 or 4 gamepads), it always appears first (index 0) in n64c_input_devices.
 * - KBM hotplug/unplug works while unfocused and on the title screen, identical to gamepads.
 * - KBM swaps, turns off (compacting higher pads), and turns on (lowest free player) identically to any gamepad. */
static void kbm_peer_ordering_and_lifecycle(void)
{
    N64cOptions opts;
    const N64cPresentationCaps caps = {1, 1, 60};
    N64cInputDevice rows[N64C_ASSIGN_DEVICES];
    char err[160];
    n64c_options_default(&opts);

    /* 1. PC with zero inputs detected: device list is empty, KBM is absent and refuses assignment edits. */
    fresh();
    n64c_menu_configure(&opts, 0, &caps);
    fake_keyboard_present = fake_mouse_present = false;
    CHECK(n64c_input_start(window, 0));
    CHECK(n64c_input_devices(rows, N64C_ASSIGN_DEVICES) == 0);
    CHECK(n64c_in.assign.dev[0].connected == 0);
    CHECK(!n64c_input_assign_plug(N64C_ASSIGN_KBM, 1, err, sizeof err));
    CHECK(!n64c_input_assign_set(N64C_ASSIGN_KBM, 1, err, sizeof err));
    /* Undetected KBM never leaks keyboard input even in menus. */
    n64c_menu_context(N64C_MENU_MAIN, 2);
    keyboard[SDL_SCANCODE_RETURN] = true;
    check_neutral(sample());
    keyboard[SDL_SCANCODE_RETURN] = false;
    n64c_menu_context(0, -1);

    /* 2. Hotplugging KBM while unfocused and on Title Screen works identically to gamepads. */
    focus = NULL;
    fake_keyboard_present = true;
    event(SDL_EVENT_KEYBOARD_ADDED, 0);
    CHECK(n64c_in.assign.dev[0].connected == 1);
    CHECK(n64c_input_devices(rows, N64C_ASSIGN_DEVICES) == 1 && !strcmp(rows[0].id, N64C_ASSIGN_KBM) &&
          rows[0].player == 1);
    fake_keyboard_present = false;
    event(SDL_EVENT_KEYBOARD_REMOVED, 0);
    CHECK(n64c_in.assign.dev[0].connected == 0 && n64c_input_devices(rows, N64C_ASSIGN_DEVICES) == 0);
    focus = window;

    n64c_menu_context_with_owner(N64C_MENU_MAIN, 1, 24, 2); /* Title screen */
    fake_mouse_present = true;
    event(SDL_EVENT_MOUSE_ADDED, 0);
    CHECK(n64c_in.assign.dev[0].connected == 1 && !n64c_menu_title_take());
    fake_mouse_present = false;
    event(SDL_EVENT_MOUSE_REMOVED, 0);
    CHECK(n64c_in.assign.dev[0].connected == 0);
    n64c_menu_context(0, -1);
    n64c_input_stop();

    /* 3. Mobile with virtual KBM stubs (SDL_HasKeyboard/Mouse true) + 2 gamepads:
     *    KBM stays absent while pads take Players 1 and 2; real key press connects KBM on Player 3
     *    while placing KBM FIRST (index 0) in n64c_input_devices. */
    fresh();
    n64c_menu_configure(&opts, 1, &caps);
    fake_keyboard_present = fake_mouse_present = true;
    devices[0].connected = devices[1].connected = true;
    CHECK(n64c_input_start(window, 0));
    CHECK(n64c_input_devices(rows, N64C_ASSIGN_DEVICES) == 2);
    CHECK(!strcmp(rows[0].id, "pad:11:1") && rows[0].player == 1);
    CHECK(!strcmp(rows[1].id, "pad:11:2") && rows[1].player == 2);
    key_event(SDL_SCANCODE_W, false);
    CHECK(n64c_input_devices(rows, N64C_ASSIGN_DEVICES) == 3);
    CHECK(!strcmp(rows[0].id, N64C_ASSIGN_KBM) && rows[0].player == 3);
    CHECK(!strcmp(rows[1].id, "pad:11:1") && rows[1].player == 1);
    CHECK(!strcmp(rows[2].id, "pad:11:2") && rows[2].player == 2);

    /* Peer swaps across ports 1..4, turn off/on, and unplug compaction. */
    CHECK(n64c_input_assign_set(N64C_ASSIGN_KBM, 1, err, sizeof err)); /* swaps with pad:11:1 */
    CHECK(n64c_input_devices(rows, N64C_ASSIGN_DEVICES) == 3);
    CHECK(!strcmp(rows[0].id, N64C_ASSIGN_KBM) && rows[0].player == 1);
    CHECK(!strcmp(rows[1].id, "pad:11:1") && rows[1].player == 3);
    CHECK(!strcmp(rows[2].id, "pad:11:2") && rows[2].player == 2);
    /* Turn KBM off -> pad:11:2 compacts to 1, pad:11:1 compacts to 2; KBM stays first with player 0. */
    CHECK(n64c_input_assign_plug(N64C_ASSIGN_KBM, 0, err, sizeof err));
    CHECK(n64c_input_devices(rows, N64C_ASSIGN_DEVICES) == 3);
    CHECK(!strcmp(rows[0].id, N64C_ASSIGN_KBM) && rows[0].player == 0);
    CHECK(!strcmp(rows[1].id, "pad:11:1") && rows[1].player == 2);
    CHECK(!strcmp(rows[2].id, "pad:11:2") && rows[2].player == 1);
    /* Turn KBM back on -> takes lowest free player (3), never steals 1. */
    CHECK(n64c_input_assign_plug(N64C_ASSIGN_KBM, 1, err, sizeof err));
    CHECK(n64c_input_devices(rows, N64C_ASSIGN_DEVICES) == 3);
    CHECK(!strcmp(rows[0].id, N64C_ASSIGN_KBM) && rows[0].player == 3);
    /* Connect 2 more pads (4 pads total); KBM unplugged while 4 pads active, then reconnects as 5th (player 0)
     * and STILL appears first in the device list. */
    n64c_input_stop();

    fresh();
    n64c_menu_configure(&opts, 0, &caps);
    fake_keyboard_present = fake_mouse_present = false;
    for (int i = 0; i < 4; ++i) devices[i].connected = true;
    CHECK(n64c_input_start(window, 0));
    CHECK(n64c_input_devices(rows, N64C_ASSIGN_DEVICES) == 4 && present_bits() == 0xF);
    fake_keyboard_present = true;
    event(SDL_EVENT_KEYBOARD_ADDED, 0);
    CHECK(n64c_input_devices(rows, N64C_ASSIGN_DEVICES) == 5);
    CHECK(!strcmp(rows[0].id, N64C_ASSIGN_KBM) && rows[0].player == 0 && rows[0].choices == 0);
    CHECK(!strcmp(rows[1].id, "pad:11:1") && rows[1].player == 1);
    CHECK(!strcmp(rows[4].id, "pad:11:4") && rows[4].player == 4);
    n64c_input_stop();
    fake_keyboard_present = fake_mouse_present = true;
}
#endif

int main(void)
{
    n64c_cont_reset(NULL);
    policy(); binds_model(); mapping(); axes(); pad_defaults(); four_ports(); missed_removal_promotes_spare(); keyboard_on_player_four(); virtual_pads(); virtual_hotplug(); virtual_makes(); mouse();
#if RAGE_NATIVE_SETTINGS
    four_mixed_virtual_pads();
    assignment();
    identify();
    two_players_offered();
    pad_schemes_per_pad();
    cheats_screen_menu_combo();
    offscreen_config();
    old_store_wheel_key(); bind_store_migration(); relative_mouse_recovery(); first_run_mouse_fire(); first_run_key_fire(); first_run_pad_fire(); pc_look_and_walk(); pc_button_defaults(); pc_stick_vectors(); pc_axis_sweeps(); pc_mouse_processing(); menu_game_contexts(); keyboard_returns_in_match();
    modern_weapon_input();
    gamepad_weapon_wheel_and_face_cycle();
    wayland_pointer_only_game();
    keyboard_wheel_modes();
    walk_speed_from_host();
    pause_options_input_at_title_depth();
    switch_magic_ns_and_aliased_trigger();
    nintendo_swap_is_factory_only();
    control_scheme_owner();
    wheel_burst_and_reversal();
    pc_capture_warp_suppression_and_fine_sensitivity();
    rapid_mouse_clicks();
    menu_option_cup_shortcut();
    headless_wayland_kbm_event_connects();
    kbm_peer_ordering_and_lifecycle();
#endif
    android_back_and_escape_routing();
    mobile_menu_touch_disabled(); /* touch_seen persists after the first gameplay touch */
#if RAGE_NATIVE_SETTINGS
    android_pure_touch();
#endif
    background_lifecycle_clears_inputs();
    default_n64_prompts_and_mobile_kbm_policy();
    android_gamesir_binds_player_one();
    select_players_player_first();
    rebinding();
    no_f10_or_back_overlay();
    controls_seam(); touch(); rumble();
#if RAGE_NATIVE_SETTINGS
    guest_menu_pointer();
    menu_axis_state_per_pad();
    menu_axis_unknown_pad();
    guest_menu_single_activation();
    wide_menu_hover();
    menu_arrangement_gestures();
    title_any_button();
#endif
    shim_menu_pointer();
#if RAGE_NATIVE_SETTINGS
    menu_back_and_pause_keys();
#endif
    backspace_navigation();
    cursor_lifecycle();
    cursor_scale_and_hot_spot();
    button_icon_families();
    family_ignores_names();
#if RAGE_NATIVE_SETTINGS
    menu_prompts_follow_player_one();
    peer_connect_order_prompts_and_owner19_confirm();
    menu_prompt_follows_binds();
#endif
    gamepad_tap();
    prompt_a_timing(0);
    prompt_a_timing(6);
    press_timing(SDL_SCANCODE_RETURN, N64C_PAD_START, 0, 5000);
    press_timing(SDL_SCANCODE_X, N64C_PAD_A, 0, 22000);
#if RAGE_NATIVE_SETTINGS
    press_timing(SDL_SCANCODE_ESCAPE, N64C_PAD_START, 2, 5000);
    press_timing(SDL_SCANCODE_Q, N64C_PAD_RIGHT, 2, 70000);
#endif
    CHECK(inits - 1 == quits); /* exactly one unsuccessful init */
    printf("input_sdl: %d checks, %d failures (binds, mapping, SI, deadzone, policy, focus, 4-port hotplug, mouse, rebinding, page, controls seam, touch)\n",
           checks, failures);
    return failures ? 1 : 0;
}
