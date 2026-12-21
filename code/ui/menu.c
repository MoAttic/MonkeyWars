/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The options screen (menu.h): model, settings file and pad steering. Host layer only; no SDL, no guest state.
 * The native menu hooks live in menu_native.c behind menu_edition.h. */
#include "menu_edition.h"
#include "menu_pointer.h"
#include "design.h"
#include "gfx/n64c_world_scale.h"
#include <ctype.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    PAD_A = 0x8000, PAD_B = 0x4000, PAD_START = 0x1000, PAD_UP = 0x0800, PAD_DOWN = 0x0400,
    PAD_LEFT = 0x0200, PAD_RIGHT = 0x0100, PAD_L = 0x0020, PAD_R = 0x0010
};
enum { STICK_ON = 40, REPEAT_DELAY = 20, REPEAT_EVERY = 4, ERROR_CAP = 96 };

pthread_mutex_t menu_lock = PTHREAD_MUTEX_INITIALIZER;
static u32 render_width, render_height;
static MwuiOptions opts;         /* what the screen shows: the options in force plus a change not yet applied */
typedef struct {
    void *context;
    SettingsLoadFn load;
    SettingsRequestFn request;
    SettingsObserveFn observe;
} Host;
static Host host;                /* the bound host; request == NULL: none */
static char menu_error[ERROR_CAP];   /* why the last change was refused, shown until the next one */
static unsigned changes;             /* N64C_DO_* bits of changes waiting for apply */
static PresentationCaps caps;     /* what the window can present */
static int mobile, is_open, selected, quit_armed;
unsigned menu_menus;
static unsigned todo;
int menu_screen_index = -1;      /* the game's screen the port last reported */
enum { POINTER_QUEUE_CAPACITY = 32 };
/* Viewports stay on the SDL thread. The queue passes gestures to the game thread. */
static MenuRect pointer_views[POINTER_PAGES];
static MenuPointer pointer_queue[POINTER_QUEUE_CAPACITY];
static unsigned pointer_head, pointer_count;
static unsigned pointer_epoch;
static const void *pointer_root;
static int pointer_screen, pointer_blocked;
static int pointer_option_lines;
static int pointer_option_columns;
/* Each row's rectangle and its two arrows, in cells. An arrow rectangle with no width is no arrow. */
static struct { MenuRect row, left, right; } pointer_option_widget[9];
static unsigned held, suppress;   /* buttons down at the previous sample; buttons the game must not see until released */
static int suppress_stick, hotkey_was, repeat_count;
static int ask_state;             /* N64C_ASK_*: how the last options_ask ended */
static unsigned ask_serial;       /* counts options_ask calls: a take answers only the request it applied */

void options_default(MwuiOptions *o)
{
    *o = (MwuiOptions){.display = {.fullscreen = WIN_WINDOWED, .width = DESIGN_DEFAULT_WINDOW_W, .height = DESIGN_DEFAULT_WINDOW_H, .render_scale = 100, .aspect_ratio = ASPECT_AUTO},
                       .presentation = {.unlock = 1, .vsync = 1, .cap_policy = CAP_AUTO, .cap_hz = 0}};
    menu_ed_default_options(o);
}

bool settings_bind(void *context, SettingsLoadFn load, SettingsRequestFn request, SettingsObserveFn observe)
{
    if (!load || !request || !observe) return false;
    pthread_mutex_lock(&menu_lock);
    const bool vacant = host.request == NULL;
    if (vacant) host = (Host){.context = context, .load = load, .request = request, .observe = observe};
    pthread_mutex_unlock(&menu_lock);
    return vacant;
}

void settings_unbind(void)
{
    pthread_mutex_lock(&menu_lock);
    memset(&host, 0, sizeof host);
    menu_ed_unbound_locked();
    pthread_mutex_unlock(&menu_lock);
}

bool settings_load(MwuiOptions *o)
{
    pthread_mutex_lock(&menu_lock);
    const SettingsLoadFn load = host.load;
    void *const context = host.context;
    pthread_mutex_unlock(&menu_lock);
    if (!load || !load(context, o)) return false;
    o->enhanced_menus = 1;
    return true;
}

void settings_observe(const MwuiOptions *realized)
{
    pthread_mutex_lock(&menu_lock);
    const Host h = host;
    pthread_mutex_unlock(&menu_lock);
    if (h.observe) h.observe(h.context, realized);
}

static void sync_player_from_scalar(MwuiOptions *o)
{
    int same_hud = 1, same_fov = 1;
    for (int p = 1; p < MWUI_PLAYER_SLOTS; ++p) {
        if (o->player_hud_corners[p] != o->player_hud_corners[0]) same_hud = 0;
        if (o->player_fov[p] != o->player_fov[0]) same_fov = 0;
    }
    if (o->hud_corners != o->player_hud_corners[0]) {
        if (same_hud) {
            for (int p = 0; p < MWUI_PLAYER_SLOTS; ++p) o->player_hud_corners[p] = o->hud_corners;
        } else {
            o->hud_corners = o->player_hud_corners[0];
        }
    }
    if (o->advanced_video.value[MWUI_FOV] != o->player_fov[0]) {
        if (same_fov) {
            for (int p = 0; p < MWUI_PLAYER_SLOTS; ++p) o->player_fov[p] = o->advanced_video.value[MWUI_FOV];
        } else {
            o->advanced_video.value[MWUI_FOV] = o->player_fov[0];
        }
    }
}

void menu_configure(const MwuiOptions *now, int phone, const PresentationCaps *window)
{
    pthread_mutex_lock(&menu_lock);
    caps = *window;
    opts = *now;
    opts.enhanced_menus = 1;
    sync_player_from_scalar(&opts);
    menu_committed = opts;
    render_width = render_height = 0;
    menu_error[0] = 0;
    changes = 0;
    mobile = phone;
    menu_ed_configure_locked();
    is_open = selected = quit_armed = 0;
    menu_menus = todo = held = suppress = 0;
    pointer_count = pointer_option_lines = 0;
    ++pointer_epoch;
    pointer_root = NULL;
    pointer_screen = -1;
    pointer_blocked = 0;
    menu_screen_index = -1;
    suppress_stick = hotkey_was = repeat_count = 0;
    ask_state = ASK_NONE;
    pthread_mutex_unlock(&menu_lock);
}

void menu_drawable_size(u32 width, u32 height)
{
    if (!width || !height) return;
    pthread_mutex_lock(&menu_lock);
    menu_committed.display.width = width;
    menu_committed.display.height = height;
    if (!(changes & DO_WINDOW)) {
        opts.display.width = width;
        opts.display.height = height;
    }
    pthread_mutex_unlock(&menu_lock);
}

void menu_render_size(u32 width, u32 height)
{
    pthread_mutex_lock(&menu_lock);
    render_width = width;
    render_height = height;
    pthread_mutex_unlock(&menu_lock);
}

void menu_get_render_size(u32 *width, u32 *height)
{
    pthread_mutex_lock(&menu_lock);
    *width = render_width;
    *height = render_height;
    pthread_mutex_unlock(&menu_lock);
}

void options_now(MwuiOptions *now)
{
    pthread_mutex_lock(&menu_lock);
    *now = menu_committed;
    pthread_mutex_unlock(&menu_lock);
}

void (options_ask)(const MwuiOptions *wanted, unsigned what)
{
    pthread_mutex_lock(&menu_lock);
    if (menu_ed_ask_defers_all(&what, &todo)) {
        pthread_mutex_unlock(&menu_lock);
        return;
    }
    opts = *wanted;
    if (opts.hud_corners != menu_committed.hud_corners &&
        !memcmp(opts.player_hud_corners, menu_committed.player_hud_corners, sizeof opts.player_hud_corners))
        opts.player_hud_corners[0] = opts.hud_corners;
    else
        opts.hud_corners = opts.player_hud_corners[0];
    if (opts.advanced_video.value[MWUI_FOV] != menu_committed.advanced_video.value[MWUI_FOV] &&
        !memcmp(opts.player_fov, menu_committed.player_fov, sizeof opts.player_fov))
        opts.player_fov[0] = opts.advanced_video.value[MWUI_FOV];
    else
        opts.advanced_video.value[MWUI_FOV] = opts.player_fov[0];
    menu_error[0] = 0;
    changes |= what;
    ask_state = N64C_ASK_PENDING;
    ask_serial++;
    pthread_mutex_unlock(&menu_lock);
}

/* Every N64C_DO_* bit but the two that name no setting of the options (quit, and the controls the bindings mailbox owns):
 * a reload asks them all and the host applies what differs. */
static const unsigned SETTINGS_ALL = ~(unsigned)(DO_QUIT | DO_CONTROLS);

bool options_reload(void)
{
    MwuiOptions loaded;
    options_now(&loaded);
    if (!settings_load(&loaded)) return false;
    pthread_mutex_lock(&menu_lock);
    opts = loaded;
    menu_error[0] = 0;
    changes |= SETTINGS_ALL;
    ask_state = N64C_ASK_PENDING;
    ask_serial++;
    pthread_mutex_unlock(&menu_lock);
    MwuiOptions now;
    const unsigned what = (menu_take)(&now);
    pthread_mutex_lock(&menu_lock);
    todo |= what; /* the next take hands the caller what this one applied */
    const int state = ask_state;
    pthread_mutex_unlock(&menu_lock);
    return state == ASK_APPLIED;
}

int options_answer(char *error, size_t capacity)
{
    pthread_mutex_lock(&menu_lock);
    const int state = ask_state;
    if (capacity) snprintf(error, capacity, "%s", state == N64C_ASK_REFUSED ? menu_error : "");
    pthread_mutex_unlock(&menu_lock);
    return state;
}


int menu_host_bound_locked(void)
{
    return host.request != NULL;
}

PresentationCaps menu_window_caps_locked(void)
{
    return caps;
}

void menu_pointer_view(enum PointerPage page, MenuRect rect, int width, int height,
                            enum PointerRaster raster)
{
    if (width <= 0 || height <= 0) rect = (MenuRect){0};
    else {
        rect = menu_ed_pointer_view(page, rect, width, height, raster);
        rect = (MenuRect){rect.x / width, rect.y / height, rect.width / width, rect.height / height};
    }
    pointer_views[page] = rect;
}

MenuRect menu_pointer_rect(enum PointerPage page)
{
    return pointer_views[page];
}

MenuPointer menu_pointer_map(enum PointerPage page, MenuPointer pointer, int width, int height)
{
    const MenuRect rect = pointer_views[page];
    if (width <= 0 || height <= 0 || rect.width <= 0 || rect.height <= 0)
        return (MenuPointer){-1, -1, pointer.action};
    pointer.x = (pointer.x / width - rect.x) / rect.width;
    pointer.y = (pointer.y / height - rect.y) / rect.height;
    return pointer;
}

int menu_pointer_inside(MenuPointer pointer)
{
    const float margin = menu_ed_pointer_x_margin();
    return pointer.x >= -margin && pointer.x < 1.0f + margin && pointer.y >= 0 && pointer.y < 1;
}

static int in_cells(MenuRect rect, float x, float y)
{
    return rect.width > 0 && x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height;
}

int menu_pointer_delta(enum PointerAction action)
{
    const int step = menu_ed_pointer_step_delta(action);
    if (step) return step;
    if (action == N64C_POINTER_WHEEL_UP || action == POINTER_STEP_RIGHT) return 1;
    if (action == POINTER_WHEEL_DOWN || action == N64C_POINTER_STEP_LEFT) return -1;
    return 0;
}

static int pointer_on_slider; /* the game saw the pointer rest on a slider row at its last hit */

void menu_invalidate_pointer_locked(void)
{
    pointer_count = 0;
    pointer_on_slider = 0;
    ++pointer_epoch;
}

void menu_pointer_slider_hover(int on)
{
    pthread_mutex_lock(&menu_lock);
    pointer_on_slider = on != 0;
    pthread_mutex_unlock(&menu_lock);
}

int menu_pointer_slider_hovered(void)
{
    pthread_mutex_lock(&menu_lock);
    const int on = pointer_on_slider;
    pthread_mutex_unlock(&menu_lock);
    return on;
}

void menu_pointer_target(int screen, const void *root, int blocked)
{
    pthread_mutex_lock(&menu_lock);
    if (pointer_screen != screen || pointer_root != root) menu_ed_pointer_retargeted_locked();
    if (pointer_screen != screen || pointer_root != root || pointer_blocked != blocked)
        menu_invalidate_pointer_locked();
    pointer_screen = screen;
    pointer_root = root;
    pointer_blocked = blocked;
    pthread_mutex_unlock(&menu_lock);
}

unsigned menu_pointer_epoch(void)
{
    pthread_mutex_lock(&menu_lock);
    const unsigned epoch = pointer_epoch;
    pthread_mutex_unlock(&menu_lock);
    return epoch;
}

/* The mouse cursor starts hidden. Mouse motion shows it and arms clicks, and any pad or key input hides it and disarms
 * clicks until the next motion. A click acts only while armed and inside the menu's own bounds. */
static int pointer_armed, pointer_cursor;

void menu_pointer_motion(void)
{
    pthread_mutex_lock(&menu_lock);
    pointer_armed = pointer_cursor = 1;
    pthread_mutex_unlock(&menu_lock);
}

void menu_pointer_pad_input(void)
{
    pthread_mutex_lock(&menu_lock);
    const int was_active = pointer_armed || pointer_cursor;
    pointer_armed = pointer_cursor = 0;
    pointer_on_slider = 0;
    pthread_mutex_unlock(&menu_lock);
    if (was_active) menu_pointer_cancel_hover();
}

/* A pad axis hides the cursor only when it is pushed: it must rise from rest to the button threshold. An axis that rests
 * past the threshold (an uncalibrated trigger at -32768) or that jitters around it never hides the cursor, and it must
 * fall back under half the threshold before it can count again. The state of each axis of each pad is the caller's. */
int menu_pointer_pad_axis(AxisPush *axis, int value, int threshold)
{
    const int mag = value < 0 ? -value : value;
    int push = 0;
    if (mag < threshold / 2) {
        axis->settled = 1;
        axis->high = 0;
    } else if (mag >= threshold && axis->settled && !axis->high) {
        axis->high = push = 1;
    }
    if (push) menu_pointer_pad_input();
    return push;
}

int menu_pointer_cursor_visible(void)
{
    pthread_mutex_lock(&menu_lock);
    const int visible = pointer_cursor;
    pthread_mutex_unlock(&menu_lock);
    return visible;
}

int menu_pointer_armed(void)
{
    pthread_mutex_lock(&menu_lock);
    const int armed = pointer_armed;
    pthread_mutex_unlock(&menu_lock);
    return armed;
}

int menu_pointer_accepts(MenuPointer pointer)
{
    if (!menu_pointer_armed()) return 0;
    /* A held slider follows the cursor past the menu's edge and is let go wherever the button comes up. */
    return pointer.action == POINTER_HOVER || pointer.action == POINTER_DRAG ||
           pointer.action == N64C_POINTER_RELEASE || menu_pointer_inside(pointer);
}

int menu_pointer_submit(MenuPointer pointer, unsigned epoch)
{
    if (!menu_pointer_accepts(pointer)) return 0;
    pthread_mutex_lock(&menu_lock);
    int queued = 0;
    if (menu_menus && !is_open && epoch == pointer_epoch && !pointer_blocked &&
        (!pointer_root || pointer_screen == menu_screen_index)) {
        const unsigned tail = (pointer_head + pointer_count) % POINTER_QUEUE_CAPACITY;
        const unsigned last = (tail + POINTER_QUEUE_CAPACITY - 1) % POINTER_QUEUE_CAPACITY;
        if (pointer_count && (pointer_queue[last].action == POINTER_HOVER ||
                              (pointer.action == POINTER_DRAG && pointer_queue[last].action == POINTER_DRAG))) {
            pointer_queue[last] = pointer;
            queued = 1;
        } else if (pointer_count < POINTER_QUEUE_CAPACITY) {
            pointer_queue[tail] = pointer;
            ++pointer_count;
            queued = 1;
        }
    }
    pthread_mutex_unlock(&menu_lock);
    return queued;
}

int menu_pointer_take(MenuPointer *pointer)
{
    pthread_mutex_lock(&menu_lock);
    const int ready = pointer_count != 0;
    if (ready) {
        *pointer = pointer_queue[pointer_head];
        pointer_head = (pointer_head + 1) % POINTER_QUEUE_CAPACITY;
        --pointer_count;
        if (pointer->action == N64C_POINTER_CONFIRM || pointer->action == POINTER_BACK) {
            const unsigned last = (pointer_head + pointer_count + POINTER_QUEUE_CAPACITY - 1) % POINTER_QUEUE_CAPACITY;
            const int moved = menu_ed_keeps_hover_after_click() && pointer_count &&
                              pointer_queue[last].action == POINTER_HOVER;
            const MenuPointer hover = pointer_queue[last];
            menu_invalidate_pointer_locked();
            /* Keep movement after the click if it leaves the same page active. */
            if (moved) {
                pointer_queue[pointer_head] = hover;
                pointer_count = 1;
            }
        }
    }
    pthread_mutex_unlock(&menu_lock);
    return ready;
}

static void discard_pointer(int hover_only)
{
    pthread_mutex_lock(&menu_lock);
    const unsigned last = (pointer_head + pointer_count + POINTER_QUEUE_CAPACITY - 1) % POINTER_QUEUE_CAPACITY;
    if (!hover_only) menu_invalidate_pointer_locked();
    else if (pointer_count && pointer_queue[last].action == POINTER_HOVER) --pointer_count;
    pthread_mutex_unlock(&menu_lock);
}

void menu_pointer_clear(void) { discard_pointer(0); }
void menu_pointer_cancel_hover(void) { discard_pointer(1); }

static int row_at(int index)
{
    return menu_ed_row_at(mobile, index);
}

static int row_count(void) { return menu_ed_row_count(mobile); }
int menu_position(MenuRow row)
{
    for (int i = 0; i < row_count(); i++)
        if (row_at(i) == (int)row) return i;
    return -1;
}

/* A change waits for the next menu_take, which applies it and only then saves. */
static void changed(unsigned what)
{
    changes |= what;
}

/* Left/right on a row: delta -1 or +1. */
static void adjust(int row, int delta)
{
    quit_armed = 0;
    menu_error[0] = 0;
    if (row == N64C_ROW_WINDOW) {
        opts.display.fullscreen = (opts.display.fullscreen + delta + 3) % 3;
        changed(DO_WINDOW);
    } else if (row == N64C_ROW_SCALE) {
        int choice = n64c_world_scale_index(opts.display.render_scale) + delta;
        if (choice < 0) choice = 0;
        const int top = menu_ed_scale_top();
        opts.display.render_scale = n64c_world_scale_choice(choice > top ? top : choice);
        changed(DO_SCALE);
    } else if (row == ROW_UNLOCK) {
        if (!caps.unlock_available) snprintf(menu_error, sizeof menu_error, "this window cannot draw extra pictures");
        else {
            opts.presentation.unlock = !opts.presentation.unlock;
            changed(DO_PRESENTATION);
        }
    } else if (row == ROW_VSYNC) {
        if (!caps.vsync_available) snprintf(menu_error, sizeof menu_error, "this window cannot wait for the display");
        else {
            /* off, on, then adaptive where the window offers it */
            const int modes = caps.vrr_available ? 3 : 2;
            const int mode = opts.presentation.vsync ? (opts.presentation.vrr ? 2 : 1) : 0;
            const int next = (mode + (delta < 0 ? modes - 1 : 1)) % modes;
            opts.presentation.vsync = next != 0;
            opts.presentation.vrr = next == 2;
            changed(DO_PRESENTATION);
        }
    } else if (row == N64C_ROW_CAP) {
        static const struct { int policy; u32 hz; } steps[] = {
            {CAP_AUTO, 0}, {CAP_FIXED, 30}, {CAP_FIXED, 60}, {CAP_FIXED, 120},
            {CAP_FIXED, 144}, {CAP_FIXED, 240}, {N64C_CAP_MAX, 0}};
        const int count = (int)(sizeof steps / sizeof steps[0]);
        int i = -1;
        for (int k = 0; k < count; k++)
            if (steps[k].policy == opts.presentation.cap_policy && (steps[k].policy != CAP_FIXED || steps[k].hz == opts.presentation.cap_hz)) i = k;
        i = i < 0 ? (delta > 0 ? 0 : count - 1) : (i + delta + count) % count;
        opts.presentation.cap_policy = steps[i].policy;
        opts.presentation.cap_hz = steps[i].hz;
        changed(DO_PRESENTATION);
    }
}

static void close_screen(void)
{
    is_open = quit_armed = 0;
    menu_invalidate_pointer_locked();
    suppress = held;   /* whatever closed it is still down: the game must not see it */
    suppress_stick = 1;
}

static void press(unsigned button)
{
    const int row = row_at(selected);
    if (button == PAD_UP || button == PAD_DOWN) {
        quit_armed = 0;
        selected = (selected + (button == PAD_DOWN ? 1 : row_count() - 1)) % row_count();
    } else if (button == PAD_LEFT || button == PAD_RIGHT) {
        adjust(row, button == PAD_RIGHT ? 1 : -1);
    } else if (button == PAD_A) {
        if (row == ROW_RESUME) close_screen();
        else if (row == N64C_ROW_QUIT) {
            if (quit_armed) { todo |= DO_QUIT; close_screen(); }
            else quit_armed = 1;
        } else if (row == ROW_UNLOCK || row == N64C_ROW_CAP || row == ROW_VSYNC || row == N64C_ROW_WINDOW || row == N64C_ROW_SCALE) adjust(row, 1);
    } else if (button == PAD_B || button == PAD_START) {
        if (quit_armed) quit_armed = 0;
        else close_screen();
    }
}

void menu_pointer_options(MenuPointer pointer)
{
    if (!menu_pointer_accepts(pointer)) return;
    pthread_mutex_lock(&menu_lock);
    if (is_open) {
        /* The picture is the text's cell grid with a cell of margin at each side. */
        const float cell_x = pointer.x * (float)(pointer_option_columns + 2) - 1;
        const float cell_y = pointer.y * (float)pointer_option_lines;
        int row = -1;
        for (int i = 0; i < row_count() && row < 0; ++i)
            if (in_cells(pointer_option_widget[i].row, cell_x, cell_y)) row = i;
        if (pointer.action == POINTER_BACK) {
            press(PAD_B);
        } else if (row >= 0) {
            const int value = pointer_option_widget[row].left.width > 0;
            const int delta = menu_pointer_delta(pointer.action);
            const int wheel = pointer.action == N64C_POINTER_WHEEL_UP || pointer.action == POINTER_WHEEL_DOWN;
            if ((!delta || value) && selected != row) {
                quit_armed = 0;
                selected = row;
                repeat_count = 0;
            }
            if (pointer.action == N64C_POINTER_CONFIRM) {
                if (in_cells(pointer_option_widget[row].left, cell_x, cell_y)) press(PAD_LEFT);
                else if (in_cells(pointer_option_widget[row].right, cell_x, cell_y)) press(PAD_RIGHT);
                else press(PAD_A);
            }
            if (delta && value) press(delta > 0 ? PAD_RIGHT : PAD_LEFT);
            else if (wheel) press(delta > 0 ? PAD_UP : PAD_DOWN);
        }
    }
    pthread_mutex_unlock(&menu_lock);
}

void menu_filter(OSContPad *pad, int hotkey)
{
    pthread_mutex_lock(&menu_lock);
    const unsigned raw = pad->button;
    const int stick_up = pad->stick_y > STICK_ON, stick_down = pad->stick_y < -STICK_ON;
    const int stick_left = pad->stick_x < -STICK_ON, stick_right = pad->stick_x > STICK_ON;
    unsigned now = raw & (PAD_A | PAD_B | PAD_START | PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT | PAD_L | PAD_R);
    if (stick_up) now |= PAD_UP;
    if (stick_down) now |= PAD_DOWN;
    if (stick_left) now |= PAD_LEFT;
    if (stick_right) now |= PAD_RIGHT;
    const unsigned chord = PAD_L | PAD_R;
    const int open_now = (hotkey && !hotkey_was) || ((now & chord) == chord && (held & chord) != chord);
    hotkey_was = hotkey != 0;
    const int was_open = is_open;
    if (!is_open) {
        if (menu_menus && open_now) {
            is_open = 1;
            menu_invalidate_pointer_locked();
            pointer_option_lines = 0;
            selected = quit_armed = repeat_count = 0;
            held = now; /* what is down as it opens (a finger resting on B beside the L+R chord) is not a press */
        } else {
            pad->button = (u16)(raw & ~suppress);
            suppress &= raw;
            if (suppress_stick && !stick_up && !stick_down && !stick_left && !stick_right) suppress_stick = 0;
            if (suppress_stick) pad->stick_x = pad->stick_y = 0;
            held = now;
            pthread_mutex_unlock(&menu_lock);
            return;
        }
    } else if (open_now) {
        close_screen();
    }
    if (is_open) {
        static const unsigned nav[] = {PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT, PAD_A, PAD_B, PAD_START};
        const unsigned fresh = now & ~held;
        const unsigned moves = PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT;
        int repeat = 0;
        if (now & moves) {
            repeat_count++;
            repeat = repeat_count > REPEAT_DELAY && (repeat_count - REPEAT_DELAY) % REPEAT_EVERY == 0;
        } else repeat_count = 0;
        for (size_t i = 0; i < sizeof nav / sizeof nav[0] && is_open; i++)
            if ((fresh & nav[i]) || (repeat && (now & nav[i]) && (nav[i] & moves))) press(nav[i]);
        *pad = (OSContPad){.errno_ = pad->errno_};
    } else {
        pad->button = 0;
        pad->stick_x = pad->stick_y = 0;
    }
    held = now;
    if (was_open && !is_open) suppress = now; /* what closed it (and anything else down) stays hidden until released */
    pthread_mutex_unlock(&menu_lock);
}

int menu_is_open(void)
{
    pthread_mutex_lock(&menu_lock);
    const int open = is_open;
    pthread_mutex_unlock(&menu_lock);
    return open;
}

int menu_is_mobile(void)
{
#if defined(__ANDROID__)
    return 1;
#else
    pthread_mutex_lock(&menu_lock);
    const int is_mobile = mobile != 0;
    pthread_mutex_unlock(&menu_lock);
    return is_mobile;
#endif
}

unsigned menu_current(void)
{
    pthread_mutex_lock(&menu_lock);
    const unsigned now = menu_menus;
    pthread_mutex_unlock(&menu_lock);
    return now;
}

int menu_screen(void)
{
    pthread_mutex_lock(&menu_lock);
    const int now = menu_screen_index;
    pthread_mutex_unlock(&menu_lock);
    return now;
}

static const char *const mode_labels[] = {"WINDOWED", "BORDERLESS", "FULLSCREEN"};

size_t menu_text(char *buf, size_t cap, int *selected_line, int *scale)
{
    pthread_mutex_lock(&menu_lock);
    size_t n = 0;
    *selected_line = -1;
    if (!is_open) { /* inert while closed: nothing drawn */
        pthread_mutex_unlock(&menu_lock);
        return n >= cap ? cap - 1 : n;
    }
    *scale = 3;
    n = (size_t)snprintf(buf, cap, "OPTIONS\n\n");
    memset(pointer_option_widget, 0, sizeof pointer_option_widget);
    for (int i = 0; i < row_count() && n < cap; i++) {
        /* A row is its label, then a plain value or a choice between two arrows and what follows them. */
        char choice[24] = "", tail[24] = "";
        char value[sizeof choice + sizeof tail + sizeof "<  >" - 2] = "";
        const char *label = "";
        switch (row_at(i)) {
        case ROW_RESUME: label = "RESUME"; break;
        case N64C_ROW_WINDOW: label = "WINDOW MODE"; snprintf(choice, sizeof choice, "%s", mode_labels[opts.display.fullscreen]); break;
        case MWUI_ROW_RESOLUTION:
            label = "RESOLUTION";
            snprintf(value, sizeof value, "%ux%u", opts.display.width, opts.display.height);
            break;
        case N64C_ROW_SCALE:
            label = "RENDER SCALE";
            snprintf(choice, sizeof choice, "%s", n64c_world_scale_label(opts.display.render_scale));
            if (render_width != 0 && render_height != 0) snprintf(tail, sizeof tail, " %uX%u", render_width, render_height);
            break;
        case ROW_UNLOCK: label = "FRAMERATE UNLOCK"; snprintf(choice, sizeof choice, "%s", opts.presentation.unlock ? "ON" : "OFF"); break;
        case ROW_VSYNC: label = "VSYNC"; snprintf(choice, sizeof choice, "%s", !opts.presentation.vsync ? "OFF" : opts.presentation.vrr ? "ADAPTIVE" : "ON"); break;
        case N64C_ROW_CAP:
            label = "FRAME CAP";
            if (opts.presentation.cap_policy == CAP_FIXED) snprintf(choice, sizeof choice, "%u FPS", (unsigned)opts.presentation.cap_hz);
            else snprintf(choice, sizeof choice, "%s", opts.presentation.cap_policy == N64C_CAP_MAX ? "MAX" : "AUTO");
            break;
        default: label = menu_ed_row_label(row_at(i), quit_armed); break;
        }
        if (i == selected) *selected_line = 2 + i;
        char head[96];
        const int value_column = snprintf(head, sizeof head, "%s%s%s", i == selected ? "> " : "  ", label,
                                          *choice || *value ? "  " : "");
        /* The layout records where it put each widget, in cells from the left edge of the text. */
        pointer_option_widget[i].row = (MenuRect){0, (float)(2 + i), 0, 1};
        if (*choice) {
            snprintf(value, sizeof value, "< %s >%s", choice, tail);
            pointer_option_widget[i].left = (MenuRect){(float)value_column, (float)(2 + i), 1, 1};
            pointer_option_widget[i].right = (MenuRect){(float)(value_column + 2 + (int)strlen(choice)), (float)(2 + i), 1, 1};
        }
        n += (size_t)snprintf(buf + n, cap - n, "%s%s\n", head, value);
    }
    if (n < cap && menu_error[0]) { /* the font has capitals only */
        n += (size_t)snprintf(buf + n, cap - n, "\nNOT APPLIED:\n");
        for (const char *c = menu_error; *c && n + 1 < cap; c++) buf[n++] = *c == '\n' ? ' ' : (char)toupper((unsigned char)*c);
        buf[n < cap ? n : cap - 1] = 0;
    }
    if (n < cap) n += menu_ed_footer(buf + n, cap - n);
    pointer_option_lines = 1;
    pointer_option_columns = 0;
    for (size_t i = 0, columns = 0; i < n && i + 1 < cap; ++i) {
        if (buf[i] == '\n') {
            ++pointer_option_lines;
            columns = 0;
        } else if ((int)++columns > pointer_option_columns) {
            pointer_option_columns = (int)columns;
        }
    }
    /* A row answers across the whole picture, one cell of margin each side of the text. */
    for (int i = 0; i < row_count(); ++i) {
        pointer_option_widget[i].row.x = -1;
        pointer_option_widget[i].row.width = (float)(pointer_option_columns + 2);
    }
    pthread_mutex_unlock(&menu_lock);
    return n >= cap ? cap - 1 : n;
}

unsigned menu_take(MwuiOptions *now)
{
    pthread_mutex_lock(&menu_lock);
    unsigned what = todo;
    todo = 0;
    if (changes) {
        const unsigned asked = changes;
        const MwuiOptions requested = opts;
        const Host h = host;
        const int asking = ask_state == N64C_ASK_PENDING;
        const unsigned serial = ask_serial;
        changes = 0;
        pthread_mutex_unlock(&menu_lock);
        MwuiOptions effective = requested;
        char error[ERROR_CAP] = "";
        const bool ok = h.request ? h.request(h.context, &requested, &effective, error, sizeof error) : false;
        if (!h.request) snprintf(error, sizeof error, "no options host is registered");
        pthread_mutex_lock(&menu_lock);
        if (ok) { /* the host applied and saved; what is really in force is what the screen keeps */
            effective.enhanced_menus = 1;
            effective.hud_corners = effective.player_hud_corners[0];
            effective.advanced_video.value[MWUI_FOV] = effective.player_fov[0];
            menu_committed = effective;
            if (!memcmp(&opts, &requested, sizeof opts)) opts = effective; /* none made meanwhile */
            menu_error[0] = 0;
            what |= asked;
        } else {
            opts = menu_committed; /* the prior options stay in force and on screen */
            changes = 0;
            snprintf(menu_error, sizeof menu_error, "%s", error[0] ? error : "the host refused the change");
        }
        /* a refusal drops every waiting change, a later request too; a success answers only the request it applied */
        if (!ok) { if (ask_state == N64C_ASK_PENDING) ask_state = N64C_ASK_REFUSED; }
        else if (asking && serial == ask_serial) ask_state = ASK_APPLIED;
    }
    *now = menu_committed;
    pthread_mutex_unlock(&menu_lock);
    return what;
}
