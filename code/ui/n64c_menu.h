/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The port's options screen: a presentation-layer overlay (window mode, resolution or render scale, frame-rate unlock, frame cap, vsync,
 * quit) opened from the game's main and pause menus and driven by the same pad and keyboard. It lives wholly in the
 * host layer: while it is open the game reads a neutral pad; nothing in the guest's code, clock or memory changes.
 * No SDL here: the host reports the display's sizes and applies what the screen asks for (n64c_menu_take). */
#ifndef N64C_MENU_H
#define N64C_MENU_H
#include "input/n64c_cont.h"
#include "n64c_prompt_marks.h"
#include <stdbool.h>
#include <stddef.h>
#ifndef __cplusplus
#include "input/n64c_control_labels.h"
static inline const char *n64c_binding_action_label(int layout, int action)
{
    static const char *const menu[] = {
        "MENU UP", "MENU DOWN", "MENU LEFT", "MENU RIGHT", "MENU CONFIRM", "MENU BACK", "MENU PAUSE",
    };
    if (action >= N64C_ACT_MENU_UP && action < N64C_ALL_ACT_COUNT) return menu[action - N64C_ACT_MENU_UP];
    if (action == N64C_ACT_DUP && layout != BIND_PC) return "TOGGLE AIM";
    if (action == N64C_ACT_DDOWN && layout != BIND_PC) return "GAME MENU DOWN";
    if (layout == BIND_PC) {
        if (action == N64C_ACT_DLEFT) return "PREVIOUS WEAPON";
        if (action == N64C_ACT_DRIGHT) return "NEXT WEAPON";
    }
    return n64c_control_action_label(layout, action);
}
/* The labelled actions of one category, in display order. Returns how many, or -1 when the page holds fewer than the
 * category lists: a page never drops an action. */
static inline int n64c_binding_page(int layout, int category, int *actions, int capacity)
{
    int count = 0;
    for (size_t i = 0; i < sizeof n64c_binding_display_order; ++i) {
        const int action = n64c_binding_display_order[i];
        if (n64c_binding_category(layout, action) != category || !n64c_binding_action_label(layout, action)) continue;
        if (count == capacity) return -1;
        actions[count++] = action;
    }
    return count;
}
static inline void n64c_binding_hide_inactive(N64cPlayerBinds *binds, int layout)
{
    const N64cBind empty = {0};
    for (int action = 0; action < N64C_ALL_ACT_COUNT; ++action)
        if (!n64c_binding_action_label(layout, action))
            for (int slot = 0; slot < N64C_SLOT_COUNT; ++slot)
                binds->slot[action][slot] = empty;
}
#endif
#ifdef __cplusplus
extern "C" {
#endif
enum { N64C_WIN_WINDOWED, N64C_WIN_BORDERLESS, N64C_WIN_FULLSCREEN };
enum { N64C_MENU_MAIN = 1, N64C_MENU_PAUSE = 2 };                   /* n64c_menu_context: which game menu is up */
enum { N64C_DO_WINDOW = 1, N64C_DO_PRESENTATION = 2, N64C_DO_SCALE = 4, N64C_DO_QUIT = 8, N64C_DO_CONTROLS = 16 }; /* n64c_menu_take */
enum {
    N64C_ASPECT_AUTO = 0,
    N64C_ASPECT_4_3 = 1,
    N64C_ASPECT_16_9 = 2,
    N64C_ASPECT_16_10 = 3,
    N64C_ASPECT_21_9 = 4,
    N64C_ASPECT_MAX = N64C_ASPECT_21_9
};
/* The display half of the options: what the host program applies to its window and renderer. */
typedef struct {
    int fullscreen;      /* N64C_WIN_*: 0 windowed, 1 borderless, 2 fullscreen */
    u32 width, height;   /* the current drawable size in pixels */
    int render_scale;    /* render scale percent, or 0 for the fixed original world target */
    int aspect_ratio;    /* N64C_ASPECT_*: 0 AUTO, 1 4:3, 2 16:9, 3 16:10, 4 21:9 */
} N64cDisplaySettings;
/* The presentation half: how the window shows pictures, never what the guest does (its clock, VI, audio and input polls
 * run as without it). cap_policy picks the rate an unlocked run presents at: AUTO the display's refresh rate or 120,
 * whichever is more (the shim's existing policy), MAX no limit, FIXED cap_hz pictures a second (2..100000). In an
 * effective result cap_hz is the rate the policy resolved to (0 for MAX); a request ignores it unless the policy is FIXED. */
enum { N64C_CAP_AUTO, N64C_CAP_MAX, N64C_CAP_FIXED, N64C_CAP_HZ_MIN = 2, N64C_CAP_HZ_MAX = 100000 };
typedef struct {
    int unlock;          /* 0/1: draw extra pictures between game frames */
    int vsync;           /* 0/1: the window's buffer swap waits for the display */
    int vrr;             /* 0/1: with vsync, the display is variable refresh: adaptive swap, pictures paced on real frame times */
    int cap_policy;      /* N64C_CAP_* */
    u32 cap_hz;
} N64cPresentationSettings;
/* What the host window and renderer can apply (n64c_presentation_caps). */
typedef struct {
    int unlock_available, vsync_available;
    u32 refresh_hz;      /* the display's rate (the AUTO policy's base) */
    int vrr_available;   /* the swap can be adaptive (a variable refresh display's) */
} N64cPresentationCaps;
typedef enum { N64C_TEXTURE_FILTER, N64C_MSAA, N64C_FOV, N64C_WORLD_SMOOTH, N64C_DYNAMIC_LIGHTING,
               N64C_LIGHTING_MODE, N64C_SHADOW_QUALITY, N64C_VIDEO_ADVANCED_FIELDS } N64cAdvancedVideoField;
/* Lighting Mode (r_lightingMode) and Shadow Quality (r_shadowQuality). A settings file without them reads the defaults
 * (Hybrid and Off), so an older settings.json loads unchanged. shim/gfx/n64c_lights.h holds the same values. */
enum { N64C_LIGHTING_CLASSIC, N64C_LIGHTING_HYBRID, N64C_LIGHTING_ENHANCED, N64C_LIGHTING_MODES };
enum { N64C_SHADOW_QUALITY_OFF, N64C_SHADOW_QUALITY_LOW, N64C_SHADOW_QUALITY_MEDIUM, N64C_SHADOW_QUALITY_HIGH,
       N64C_SHADOW_QUALITIES };
enum { N64C_FILTER_THREE_POINT, N64C_FILTER_BILINEAR, N64C_FILTER_NEAREST };
enum { N64C_FOV_ORIGINAL = 0, N64C_FOV_MIN = 60, N64C_FOV_MAX = 110, N64C_FOV_STEP = 1 };
typedef struct {
    int value[N64C_VIDEO_ADVANCED_FIELDS];
} N64cAdvancedVideoSettings;
/* Where the picture and sound go: renderer, graphics adapter, monitor (r_renderer, r_adapter, r_display), and audio
 * playback device, speaker layout, spatial mode (s_device, s_channels, s_spatial). Device and adapter names are empty
 * for auto, so saved choices survive hardware changes. */
enum { N64C_RENDERER_AUTO, N64C_RENDERER_OPENGL, N64C_RENDERER_VULKAN, N64C_RENDERER_SOFTWARE, N64C_RENDERERS };
enum { N64C_LAYOUT_AUTO, N64C_LAYOUT_MONO, N64C_LAYOUT_STEREO, N64C_LAYOUT_5_1, N64C_LAYOUT_7_1, N64C_LAYOUTS };
enum { N64C_SPATIAL_OFF, N64C_SPATIAL_HRTF, N64C_SPATIAL_SURROUND, N64C_SPATIALS };
enum { N64C_TOPOLOGY_MAX = 16, N64C_TOPOLOGY_NAME = 96 };
typedef struct {
    int renderer, monitor;
    char adapter[N64C_TOPOLOGY_NAME];
    int speaker_layout, spatial;
    char audio_device[N64C_TOPOLOGY_NAME];
} N64cOutputSettings;
/* The settings the cartridge keeps in its own options record (g_gameSettings): the music and sound effects volume
 * bytes, the blood colour and the two player split (s_musicVolume, s_soundVolume, g_bloodColor, g_twoPlayerLayout).
 * The host archives each one the player chose and a start puts it back into the game. A setting the player never chose
 * is not archived and the game keeps the cartridge's own value, so its bit in chosen is clear. */
enum { N64C_GAME_MUSIC_VOLUME, N64C_GAME_SOUND_VOLUME, N64C_GAME_BLOOD_COLOR, N64C_GAME_TWO_PLAYER_LAYOUT,
       N64C_GAME_SETTINGS };
enum { N64C_GAME_VOLUME_MAX = 255, N64C_BLOOD_COLOR_MAX = 2, N64C_TWO_PLAYER_LAYOUT_MAX = 1 };
typedef struct {
    int value[N64C_GAME_SETTINGS];
    unsigned chosen; /* bit (1 << N64C_GAME_*) per setting the player chose */
} N64cGameSettings;
static inline int n64c_game_setting_max(int setting)
{
    return setting == N64C_GAME_BLOOD_COLOR ? N64C_BLOOD_COLOR_MAX
         : setting == N64C_GAME_TWO_PLAYER_LAYOUT ? N64C_TWO_PLAYER_LAYOUT_MAX
                                                  : N64C_GAME_VOLUME_MAX;
}
/* What the host machine offers, for the rows that list it. Names are copied by the set call. */
typedef struct {
    int monitors;
    int primary_monitor; /* the index a saved monitor that is no longer connected falls back to */
    char monitor[N64C_TOPOLOGY_MAX][N64C_TOPOLOGY_NAME];
    int monitor_select; /* the host can move the window between monitors (not on Android) */
    unsigned renderers; /* bit per N64C_RENDERER_* the machine offers */
    int adapters;
    char adapter[N64C_TOPOLOGY_MAX][N64C_TOPOLOGY_NAME];
    int audio_devices;
    char audio_device[N64C_TOPOLOGY_MAX][N64C_TOPOLOGY_NAME];
} N64cOutputTopology;
void n64c_settings_output_topology(const N64cOutputTopology *topology);
void n64c_options_output_topology(N64cOutputTopology *topology);
/* Signed decimal config values. Invalid text uses the original value (0). */
int n64c_advanced_video_parse(N64cAdvancedVideoField field, const char *text);
int n64c_advanced_video_clamp(N64cAdvancedVideoField field, long value);
enum { N64C_PLAYER_SLOTS = 4 };
typedef struct {
    N64cDisplaySettings display;
    N64cPresentationSettings presentation;
    int hud_corners, show_fps;
    int player_fov[N64C_PLAYER_SLOTS];         /* r_fov1..4: per-player Field of View (0 = ORIGINAL, 60..110 step 5) */
    int player_hud_corners[N64C_PLAYER_SLOTS]; /* r_hudCorners1..4: per-player HUD layout (1 CORNERS, 0 CENTRE) */
    int frag_tag_bug;
    int flyover_run;     /* g_flyoverRun: 1 keeps the N64 run in place during the arena intro flyover, 0 stands idle */
    int skip_intro;
    int language;        /* g_language: index into the languages present (n64c_languages_set), the menu's text live */
    int censored_models;
    int base_version;    /* g_baseVersion: index into the carts present (n64c_base_versions_set) that the next start runs */
    int enhanced_menus;  /* ui_enhancedMenus: present menus at the display rate */
    int remastered_look; /* r_menuRemasteredLook: show the inner console */
    int menu_cursor;
    int ui_smooth;       /* ui_smoothFilter: 2D interface textures (HUD, text, menus) sample 1 smooth linear, 0 sharp nearest */    int enable_all_cheats;
    int enable_all_unlocks;
    int brightness;      /* r_brightness: 0 to 100 percent, 50 is neutral 1.0x picture */
    int weapon_models;   /* g_weaponModels: N64C_WEAPON_MODELS_* (HIGH, ORIGINAL, LOW) */
    int three_player_layout; /* g_threePlayerLayout: N64C_THREE_PLAYER_* (CENTRE, CLASSIC) */
    N64cAdvancedVideoSettings advanced_video;
    N64cOutputSettings output;
    N64cGameSettings game;
} N64cOptions;

void n64c_options_default(N64cOptions *o); /* windowed 640x480 at 100%; aspect AUTO, unlock on, vsync on, cap AUTO, dynamic lighting on */

/* The settings seam. The host program binds a context with three callbacks and owns its config file and its lifecycle: the
 * shim reads and writes no options file (the host saves in its own exit path, after the game's main returns), and
 * without a bound host the screen refuses every change.
 *   load:    at startup, fills *options (already holding the defaults) from the host's config; false when it has none.
 *   request: when the screen asks for a change, with the complete options requested. The host's controller applies the
 *            display part by calling n64c_display_apply and the presentation part by calling n64c_presentation_apply
 *            (boot/frame.h), each exactly once, and saves its archive (atomically: a temp file renamed into place). A
 *            request is atomic: true means applied AND saved. If the save fails the controller restores what it had (both
 *            apply calls again with the prior effective values, a restore and not a second apply of the request), puts back
 *            its working copy and cvars, and returns false. It returns true after writing into *effective what really took
 *            effect (the window's realized size and render scale, the presentation as the window honours it; *effective
 *            arrives holding the request); the screen shows and keeps those. On failure it returns false after writing a
 *            message into error (capacity bytes, supplied by the shim) and leaves the prior options unchanged: the screen
 *            shows the message and keeps the options it had. The screen never applies a second time and the apply functions
 *            never call back into it. Called from the thread that calls n64c_menu_take, with no shim lock held.
 *   observe: once at startup, when the window exists (n64c_boot_frame_options): the options as the window and the frame
 *            module realized them, display and presentation, never defaults. The host keeps them as observed state.
 * The context is borrowed: the host keeps it alive from bind until n64c_settings_unbind.
 * The registration is the host's and outlives n64c_game_main: the host binds before calling it, the game's boot binds its
 * own flags-only host only when none is bound, and only n64c_settings_unbind removes a binding (the one who bound it
 * unbinds it). There is one public name for it, this one; no other store is consulted. */
typedef bool (*N64cSettingsLoadFn)(void *context, N64cOptions *options);
typedef bool (*N64cSettingsRequestFn)(void *context, const N64cOptions *requested, N64cOptions *effective, char *error,
                                      size_t capacity);
typedef void (*N64cSettingsObserveFn)(void *context, const N64cOptions *realized);
/* Binds the host. False, with nothing changed, when a callback is missing or a host is already bound: a binding is never
 * replaced, it is removed by n64c_settings_unbind first. */
bool n64c_settings_bind(void *context, N64cSettingsLoadFn load, N64cSettingsRequestFn request, N64cSettingsObserveFn observe);
/* Removes the binding (none: no effect). Afterwards n64c_settings_load is false and the screen refuses every change. */
void n64c_settings_unbind(void);
/* The starting options: *o as the bound load callback leaves it. False when nothing is bound or it has no config. */
bool n64c_settings_load(N64cOptions *o);
/* Hands the realized options to the bound host's observe callback (none bound: no effect). */
void n64c_settings_observe(const N64cOptions *realized);

/* Start: the options now in force, whether the host
 * is a phone (render scale instead of window mode and resolution) and what the window can present (a row the window
 * cannot honour refuses to change). */
void n64c_menu_configure(const N64cOptions *now, int mobile,
                         const N64cPresentationCaps *caps);
/* The window reports actual drawable pixels after a resize. */
void n64c_menu_drawable_size(u32 width, u32 height);
/* The world attachment used by the latest presented picture. */
void n64c_menu_render_size(u32 width, u32 height);
void n64c_menu_get_render_size(u32 *width, u32 *height);
/* The screen's rows; the layout in force (desktop or phone) shows a subset in this order. */
typedef enum { N64C_ROW_RESUME, N64C_ROW_WINDOW, N64C_ROW_RESOLUTION, N64C_ROW_SCALE, N64C_ROW_UNLOCK, N64C_ROW_CAP, N64C_ROW_VSYNC,
               N64C_ROW_QUIT } N64cMenuRow;
/* Where a row sits in the layout in force: the downs from the first row that reach it, or -1 when this layout has no such row.
 * A scripted driver steps by this, never by a count of its own. */
int n64c_menu_position(N64cMenuRow row);
/* The port reports, every retrace, which game menu is up (N64C_MENU_*; 0 for neither) and the game's own screen index
 * (-1 for none). The options screen opens only inside a game menu. */
void n64c_menu_context(unsigned menus, int screen);
typedef struct {
    unsigned context;
    int owner;
    int enhanced;
    int remastered_look;
    int in_match, level;
    int screen_width, screen_height; /* the game's screen in its own pixels (n64c_menu_game_screen), 0 while unknown */
} N64cMenuPresentation;
void n64c_menu_context_with_owner(unsigned menus, int screen, int owner, int root_owner);
N64cMenuPresentation n64c_menu_presentation(void);
/* Whether a match is on, as the game reports it: its session is in the gameplay mode, the pause menu included. The game
 * side reports it at every retrace, next to the menu context; the input roster is fixed while it is on. */
void n64c_menu_match(int running, int level);
int n64c_menu_match_running(void);
/* The size of the game's screen in its own pixels, which its video mode sets (the cartridge's menus run in a smaller
 * mode than an Expansion Pak match). The game side reports it next to the menu context. */
void n64c_menu_game_screen(int width, int height);
int n64c_menu_pause_root(void);
int n64c_menu_title_rock_backdrop(void);
/* Enhanced Menus on a page whose rock covers everything drawn before it (N64C_NEEDS_SOLID_BACKDROP in n64c_screens.h). */
int n64c_menu_solid_backdrop(void);/* Whether the page being drawn is a pause menu page: the paused level is what the cartridge shows behind it. */
int n64c_menu_in_pause(void);
/* Enhanced Menus on any page whose zoomed rock fills the viewport (N64C_BACKDROP_ROCK in n64c_screens.h). */
int n64c_menu_rock_backdrop(void);
/* Active Container layout kind (N64C_SCREEN_CONTAINER_* in n64c_screens.h), or NONE outside menu rock screens. */
int n64c_menu_container_kind(void);
/* Match video mode restored when returning from Pause Tabbed Options (screen 22) to the live Pause menu:
 * mirrors the cartridge's Menu_FinishTabOptionsTransition rule so the match and Pause root never stay stuck in
 * low-resolution menu mode 0. */
int n64c_match_video_mode(int resolution, int human_players, int expansion_pak);
/* Uniform fit scale for the Pause Tabbed Options left-column header label so text scales proportionally without
 * horizontal squashing when the label exceeds the inset box width. */
static inline float n64c_tab_header_fit_scale(int box_w, int measured)
{
    if (box_w > 4 && measured > box_w - 4) return (float)(box_w - 4) / (float)measured;
    return 1.0f;
}
/* Whether Enhanced Menus suppresses in-match Team/Weapon wheel overlays while the game clock is paused so the
 * Pause menu renders cleanly without wheel overlap. */
int n64c_menu_suppress_team_wheels(int clock_paused);
unsigned n64c_menu_input_serial(void);
int n64c_menu_title_active(void);
/* Boot consumes a press for one visible session mode. A negative step closes the input window. */
void n64c_menu_boot_start(void);
int n64c_menu_boot_skip(void);
int n64c_menu_boot_take(int step);
/* Session input serves attract and arena sequences. The sequence has one owner, this module, and two events:
 *   begin: the game starts a stretch a press may skip (session threads, a configured match, the attract demo);
 *   end:   the stretch is over (the arena is ready, the title is reached, the attract demo is left).
 *   state       begin       end
 *   BOOTSTRAP   BOOT        INACTIVE
 *   BOOT        BOOT        INACTIVE
 *   ACTIVE      ACTIVE      INACTIVE
 *   INACTIVE    ACTIVE      INACTIVE
 * A change between active and inactive drops the press taken so far. */
void n64c_menu_sequence_begin(void);
void n64c_menu_sequence_end(void);
int n64c_menu_sequence_pending(void);
int n64c_menu_sequence_take(void);
/* A session mode that waits for the press while the sequence is not yet on: it joins the sequence if it is not in it,
 * then takes the press once. */
int n64c_menu_sequence_enter_take(void);
/* The SDL event thread posts one press. The frontend takes it once on the game thread. */
void n64c_menu_title_press(unsigned serial);
int n64c_menu_title_take(void);
/* A screen leaves the stack: the screen manager sends its focused widget the focus leave event, and the button and list
 * widgets answer that event with the cursor tick of a moved focus. Nothing moved, so that tick has no meaning and it
 * played beside the opening sound of the screen behind. The screen manager brackets the event with 1 and 0 (calls
 * nest), and a widget that would tick asks whether it may. */
void n64c_menu_screen_leave(int leaving);
int n64c_menu_focus_tick_audible(void);
/* One input sample (the window owner's cadence): pad as read from the devices, hotkey the keyboard's open key held.
 * Opens on hotkey or L+R inside a game menu; while open the pad is cleared and the keys steer the screen. */
void n64c_menu_filter(OSContPad *pad, int hotkey);
int n64c_menu_is_open(void);
/* True on mobile targets (always 1 on Android, else the phone flag passed to n64c_menu_configure). */
int n64c_menu_is_mobile(void);
/* The game menu the port last reported (N64C_MENU_*; 0 for neither). */
unsigned n64c_menu_current(void);
/* The game screen index the port last reported (-1 for none): a driver waits for it to change, never for a press count. */
int n64c_menu_screen(void);
/* The text the renderer draws (lines split by newlines) and the highlighted line, or 0 when nothing is shown; maximum
 * letter scale for the panel in *scale. A closed screen inside a game menu shows a one-line hint. */
size_t n64c_menu_text(char *buf, size_t cap, int *selected_line, int *scale);
/* What the screen changed since the last call (N64C_DO_*), with the options in force. A change is applied here (the host's
 * request) and only once that succeeds is it in force; a failed one is dropped from the result and its message
 * is shown on the screen. */
unsigned n64c_menu_take(N64cOptions *now);
/* A game that draws its own options pages changes the options without this screen. n64c_options_now gives the options
 * in force. n64c_options_ask posts a complete request (what: the N64C_DO_* bits of what it changes); the next
 * n64c_menu_take applies and saves it through the bound host exactly as a change made on the screen, so a request is
 * in force only once that take succeeded. n64c_options_answer says how the last request ended (N64C_ASK_*) and, for a
 * refused one, writes the host's message into error (capacity bytes; may be NULL with capacity 0). A request posted
 * while another is pending replaces it. In the native build a quit-only ask can pass NULL and queues quit independently. */
enum { N64C_ASK_NONE, N64C_ASK_PENDING, N64C_ASK_APPLIED, N64C_ASK_REFUSED };
void n64c_options_now(N64cOptions *now);
void n64c_options_ask(const N64cOptions *wanted, unsigned what);
int n64c_options_answer(char *error, size_t capacity);
/* The options the bound host loads from its settings are put in force at once through its request, as a change of
 * every setting. The window thread calls it after the settings were put back. False when the host loads or applies none. */
bool n64c_options_reload(void);
int n64c_hud_corners(void); /* committed r_hudCorners (Player 1): 1 CORNERS, 0 CENTRE */
int n64c_hud_corners_for(int player); /* committed per-player HUD layout (0..3): 1 CORNERS, 0 CENTRE */
int n64c_enhanced_menus(void); /* whether the current screen can use the committed ui_enhancedMenus setting */
int n64c_menu_cursor_stylized(void);
int n64c_show_fps(void);
int n64c_enable_all_cheats(void);
int n64c_enable_all_unlocks(void);
enum { N64C_WEAPON_MODELS_HIGH = 0, N64C_WEAPON_MODELS_ORIGINAL = 1, N64C_WEAPON_MODELS_LOW = 2,
       N64C_WEAPON_MODELS_MAX = N64C_WEAPON_MODELS_LOW };
int n64c_brightness(void);
int n64c_weapon_models(void);
int n64c_use_hd_weapon_models(int player_weapon_class_mode);
/* Three player split screen: CENTRE puts the third view in the middle of the bottom half, CLASSIC keeps the cartridge's
 * quadrant for each enabled slot (the third view bottom left, the bottom right quadrant empty). */
enum { N64C_THREE_PLAYER_CENTRE = 0, N64C_THREE_PLAYER_CLASSIC = 1, N64C_THREE_PLAYER_MAX = N64C_THREE_PLAYER_CLASSIC };
int n64c_three_player_layout(void);
int n64c_three_player_centred(void); /* 1 while the committed layout is CENTRE (the camera code reads only this) */
void n64c_frag_tag_fix_set(int available);
int n64c_frag_tag_fix_available(void);
/* The host sends the validated cvar and the guest applies it on its game thread. */
void n64c_control_scheme_set(int scheme);
int n64c_control_scheme(void); /* -1 without a host value, otherwise 0 to 2 */
enum { N64C_DO_ASPECT_RATIO = 32, N64C_DO_HUD = 64, N64C_DO_ADVANCED_VIDEO = 1u << 8,
       N64C_DO_UI_FILTER = 1u << 14,
       N64C_DO_FRAG_TAG_BUG = 1u << 9, N64C_DO_LANGUAGE = 1u << 10,
       N64C_DO_CENSORED_MODELS = 1u << 11, N64C_DO_ENHANCED_MENUS = 1u << 12, N64C_DO_REMASTERED_LOOK = 1u << 13,
       N64C_DO_MENU_CURSOR = 1u << 15, N64C_DO_SHOW_FPS = 1u << 16,
       N64C_DO_SKIP_INTRO = 1u << 17, N64C_DO_ENABLE_ALL_CHEATS = 1u << 18,
       N64C_DO_ENABLE_ALL_UNLOCKS = 1u << 19, N64C_DO_BASE_VERSION = 1u << 20,
       N64C_DO_BRIGHTNESS = 1u << 21, N64C_DO_OUTPUT = 1u << 22, N64C_DO_WEAPON_MODELS = 1u << 23,
       N64C_DO_THREE_PLAYER_LAYOUT = 1u << 24, N64C_DO_GAME_SETTINGS = 1u << 25,
       N64C_DO_PLAYER_FOV = 1u << 26, N64C_DO_FLYOVER_RUN = 1u << 27 };
/* HIDDEN: no cart pack. NEED_DE: shown locked off, no de cart. AVAILABLE: a de cart is present, the player switches it.
 * BASE: the de cart is the base version, whose models are the censored ones, shown locked on. */
enum { N64C_CENSORED_HIDDEN = -1, N64C_CENSORED_NEED_DE, N64C_CENSORED_AVAILABLE, N64C_CENSORED_BASE };
void n64c_censored_models_set(int capability);
/* The carts present, in catalogue order, as the options screen lists them: the id saved in g_baseVersion, the label
 * shown, and which one runs now. Fewer than two carts offer no choice. The strings are copied. */
enum { N64C_BASE_VERSIONS_MAX = 8 };
void n64c_base_versions_set(const char *const *ids, const char *const *labels, size_t count, size_t running);
size_t n64c_base_version_count(void);
const char *n64c_base_version_id(int index);              /* NULL out of range */
extern const char *n64c_base_version_labels[N64C_BASE_VERSIONS_MAX + 1]; /* NULL ended, filled by the set call */
int n64c_base_version_running(void);                      /* the index the game started with */
int n64c_base_version_index(const char *id);              /* the index of a saved id, the running one when absent */
int n64c_censored_models_capability(void);
int n64c_censored_models_active(void);
/* The languages the language row lists: one per i18n/<bcp47>.json the cartridges gave or a mod supplies, as the boot
 * names them in the order the row shows. None hides the row. The setting g_language holds the tag of the one chosen. */
enum { N64C_LANGUAGES_MAX = 64, N64C_LANGUAGE_NAME = 32, N64C_LANGUAGE_CODE = 16 };
extern const char *n64c_language_labels[N64C_LANGUAGES_MAX + 1]; /* NULL ended, filled by the set call */
void n64c_languages_set(const char *const *codes, const char *const *names, size_t count);
size_t n64c_language_count(void);
const char *n64c_language_code(int index);   /* NULL out of range */
int n64c_language_index(const char *code);   /* the index of a saved tag, English's (else the first) when absent */
const char *n64c_language_current(void);     /* the tag the menu shows now, "en" while no languages are set */
/* A string served in place of the running cart's, in the chosen language: its text, and the mark that goes with it
 * (n64c_prompt_marks.h) when has_mark. A text with no mark is drawn with none. */
typedef struct {
    const char *text;
    bool has_mark;
    N64cPromptMark mark;
} N64cTranslatedString;
/* Fills *out and returns true when the locale holds a text that differs from the running cart's own in the language (the
 * language's, else English's), false when the running cart's own text stands. A key, not NULL, names the string by its
 * English text for text the cart keeps outside its table, and string_id is then not read. */
typedef bool (*N64cFrontendTranslation)(const void *context, const char *language, int string_id, const char *key,
                                        N64cTranslatedString *out);
void n64c_frontend_translation_set(N64cFrontendTranslation translate, const void *context);
bool n64c_frontend_translation_available(void);
const char *n64c_frontend_translation(int string_id);
/* The cart whose strings the game reads: the id the boot names, so each of its own strings is marked in that cart's table. */
void n64c_frontend_cart_set(const char *cart);
/* The mark of the string the menu serves for string_id (n64c_prompt_marks.h): the one that came with the text served, else
 * the running cart's own. Returns 0 when the string has none. */
int n64c_frontend_mark(int string_id, N64cPromptMark *out);
/* The words of a prompt that takes any button, in the menu's language: the text the language file holds for "PRESS ANY
 * BUTTON", English's when it has none, else the English words. */
const char *n64c_frontend_any_button_prompt(void);
enum { N64C_VIDEO_FRAME_RATE = 1, N64C_VIDEO_VSYNC = 2, N64C_VIDEO_ASPECT_RATIO = 4,
       N64C_VIDEO_ADVANCED = 1u << 8, N64C_VIDEO_NO_DISPLAY_MODE = 1u << 15 };
enum { N64C_VIDEO_MSAA_2X = 1u << 12, N64C_VIDEO_MSAA_4X = 1u << 13, N64C_VIDEO_MSAA_8X = 1u << 14,
       N64C_VIDEO_MSAA_LEVELS = N64C_VIDEO_MSAA_2X | N64C_VIDEO_MSAA_4X | N64C_VIDEO_MSAA_8X };
unsigned n64c_options_video_features(void);
void n64c_settings_video_msaa_caps(unsigned levels);
/* The bound host advertises settings it can apply and save. Defaults to none on each bind. */
void n64c_settings_video_caps(unsigned available);
#if !defined(__cplusplus)
/* The native guest posts a slot edit to the window owner with N64C_DO_CONTROLS. */
enum { N64C_CONTROL_BIND, N64C_CONTROL_CLEAR, N64C_CONTROL_RESET, N64C_CONTROL_TUNE };
typedef struct {
    int kind, player, action, slot; /* TUNE uses action = N64cInputTuning, slot = value. */
    int has_replace, replace_slot;  /* Optional old slot to clear atomically when moving a KBM bind between devices. */
    N64cBind bind;
    char scheme[N64C_BIND_ID_MAX]; /* empty: legacy player-targeted edit; "kbm" or "pad:<guid>:<n>": scheme-targeted */
} N64cControlEdit;

unsigned n64c_native_menu_take(N64cOptions *now);
void n64c_native_controls_ask(const N64cControlEdit *edit, unsigned what);
#ifdef N64C_NATIVE_BINDING_TAKE
#define n64c_menu_take(now) n64c_native_menu_take(now)
#endif
#define n64c_options_ask(wanted, what) \
    _Generic((wanted), N64cControlEdit *: n64c_native_controls_ask, \
             const N64cControlEdit *: n64c_native_controls_ask, default: (n64c_options_ask))((wanted), (what))

/* The native page only accesses copies of the input state. Capture start,
 * polling and cancellation on the SDL adapter run on the window owner. */
unsigned In_NativeBindingMenuNow(N64cBinds *binds);
bool In_NativeBindingMenuCapture(int player, int action, int slot);
/* A capture runs for N64C_BINDING_CAPTURE_MS on the monotonic clock. Poll answers 1 with the captured input, -1 when
 * it was cancelled or failed, N64C_BINDING_CAPTURE_EXPIRED when the time ran out (the page then clears the slot), and
 * 0 while it waits. Countdown answers the whole seconds left (4 down to 1), 0 with no capture running. */
enum { N64C_BINDING_CAPTURE_MS = 4000, N64C_BINDING_CAPTURE_EXPIRED = -2 };
int In_NativeBindingMenuPoll(N64cBind *bind, char *error, size_t capacity);
int In_NativeBindingMenuCountdown(void);
void In_NativeBindingMenuCancel(void);
int In_NativeBindingMenuAnswer(char *error, size_t capacity);
void In_NativeBindingMenuLabel(const N64cBind *bind, char *label, size_t capacity);
void In_NativeBindingMenuView(bool open);
bool In_NativeBindingMenuTakeClear(void);

/* The Select Players page (Control Options, "SELECT PLAYERS") reads a copy of the connected inputs and posts its edits through a
 * mailbox that the window thread serves in n64c_native_menu_take, as the bindings page does. A row's player is 0 when the
 * input plays nobody and 1 to 4 otherwise. choices is the mask of players an input may take, bit p - 1 for player p.
 * Player 1 is always plugged in and players 2 to 4 are plugged in while a row plays them (n64c_assign_plugged_players).
 * in_match is 1 while a match runs or is paused: the roster is read only then. press counts the pad button presses and
 * focus is the id of the pad pressed last. The asks: SET (id, player, 0 is OFF), PLUG (id, player 1 is ON and 0 is OFF),
 * IDENTIFY (the test of a pad), DEFAULTS (SET DEFAULT BINDINGS of an input), REFRESH (rescan connected SDL3 gamepads),
 * PLAYER_ON and PLAYER_OFF (PLUGGED IN of PLAYER player) and GIVE (INPUT of PLAYER player set to id). AUTO stays for the
 * host. The page's edits play at once and stay in the Options session until Go Back keeps them (YES) or puts the
 * saved assignment back (NO). */
enum { N64C_ASSIGNVIEW_ROWS = 17, N64C_ASSIGNVIEW_ID = 96, N64C_ASSIGNVIEW_NAME = 64,
       N64C_ASSIGN_ASK_SET = 1, N64C_ASSIGN_ASK_AUTO, N64C_ASSIGN_ASK_IDENTIFY, N64C_ASSIGN_ASK_PLUG,
       N64C_ASSIGN_ASK_DEFAULTS, N64C_ASSIGN_ASK_REFRESH, N64C_ASSIGN_ASK_PLAYER_ON, N64C_ASSIGN_ASK_PLAYER_OFF,
       N64C_ASSIGN_ASK_GIVE };
typedef struct {
    char id[N64C_ASSIGNVIEW_ID];
    char name[N64C_ASSIGNVIEW_NAME];
    int player;
    unsigned choices; /* bit (p - 1): the row may show PLAYER p (n64c_assign_choices). NONE is always offered. */
} N64cAssignRow;
typedef struct {
    int count, automatic, in_match;
    unsigned press;
    char focus[N64C_ASSIGNVIEW_ID];
    N64cAssignRow row[N64C_ASSIGNVIEW_ROWS];
} N64cAssignView;
void In_NativeAssignNow(N64cAssignView *view);
void In_NativeAssignAsk(int kind, const char *id, int player);
/* N64C_ASK_NONE when nothing was asked, PENDING until the window thread has served it, then APPLIED or REFUSED. */
int In_NativeAssignAnswer(char *error, size_t capacity);
/* The input Select Players shows for PLAYER player: a gamepad id beats that player's cadence rumble and LED
 * identification (n64c_input_focus_heartbeat), NULL or "" stops it at once. */
void In_NativeAssignPulse(const char *id, int player);
/* The Options session. A page that opens stages: each change takes effect in memory and settings.json is not written,
 * and the window thread keeps the settings as saved. Each take says whether the settings differ from them (dirty) and
 * counts itself (serial), so a reader knows a take has passed since the changes it waited for. The page ends the session
 * when it is left: a commit (YES, or Go Back with nothing changed) queues the one save of the changes when there are
 * any, and a discard (NO) puts the saved settings back in force and writes nothing. The end is served at the next take,
 * after the requests posted before it, and answers N64C_ASK_* (NONE, PENDING, APPLIED or REFUSED). */
enum { N64C_SETTINGS_COMMIT = 1, N64C_SETTINGS_DISCARD = 2 };
void In_NativeSettingsStage(void);
int In_NativeSettingsDirty(unsigned *serial);
void In_NativeSettingsCommit(void);
void In_NativeSettingsDiscard(void);
int In_NativeSettingsAnswer(void);
#endif
#ifdef __cplusplus
}
#endif
#endif
