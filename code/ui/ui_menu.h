/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The port's options screen: a presentation-layer overlay (window mode, resolution or render scale, frame-rate unlock, frame cap, vsync,
 * quit) opened from the game's main and pause menus and driven by the same pad and keyboard. It lives wholly in the
 * host layer: while it is open the game reads a neutral pad; nothing in the guest's code, clock or memory changes.
 * No SDL here: the host reports the display's sizes and applies what the screen asks for (UI_MenuTake). */
#ifndef MENU_H
#define MENU_H
#include "input/in_cont.h"
#include "prompt_marks.h"
#include <stdbool.h>
#include <stddef.h>
#ifndef __cplusplus
#include "input/in_control_labels.h"
static inline const char *binding_action_label(int layout, int action)
{
    static const char *const menu[] = {
        "MENU UP", "MENU DOWN", "MENU LEFT", "MENU RIGHT", "MENU CONFIRM", "MENU BACK", "MENU PAUSE",
    };
    if (action >= NATIVE_ACT_MENU_UP && action < NATIVE_ALL_ACT_COUNT) return menu[action - NATIVE_ACT_MENU_UP];
    if (action == NATIVE_ACT_DUP && layout != BIND_PC) return "TOGGLE AIM";
    if (action == NATIVE_ACT_DDOWN && layout != BIND_PC) return "GAME MENU DOWN";
    if (layout == BIND_PC) {
        if (action == NATIVE_ACT_DLEFT) return "PREVIOUS WEAPON";
        if (action == NATIVE_ACT_DRIGHT) return "NEXT WEAPON";
    }
    return UI_ControlActionLabel(layout, action);
}
/* The labelled actions of one category, in display order. Returns how many, or -1 when the page holds fewer than the
 * category lists: a page never drops an action. */
static inline int binding_page(int layout, int category, int *actions, int capacity)
{
    int count = 0;
    for (size_t i = 0; i < sizeof IN_BindingDisplayOrder; ++i) {
        const int action = IN_BindingDisplayOrder[i];
        if (UI_BindingCategory(layout, action) != category || !binding_action_label(layout, action)) continue;
        if (count == capacity) return -1;
        actions[count++] = action;
    }
    return count;
}
static inline void binding_hide_inactive(NativePlayerBinds *binds, int layout)
{
    const NativeBind empty = {0};
    for (int action = 0; action < NATIVE_ALL_ACT_COUNT; ++action)
        if (!binding_action_label(layout, action))
            for (int slot = 0; slot < NATIVE_SLOT_COUNT; ++slot)
                binds->slot[action][slot] = empty;
}
#endif
#ifdef __cplusplus
extern "C" {
#endif
enum { WIN_WINDOWED, UI_WIN_BORDERLESS, WIN_FULLSCREEN };
enum { MENU_MAIN = 1, MENU_PAUSE = 2 };                   /* UI_MenuContext: which game menu is up */
enum { DO_WINDOW = 1, DO_PRESENTATION = 2, DO_SCALE = 4, DO_QUIT = 8, DO_CONTROLS = 16 }; /* UI_MenuTake */
enum {
    ASPECT_AUTO = 0,
    ASPECT_4_3 = 1,
    ASPECT_16_9 = 2,
    ASPECT_16_10 = 3,
    ASPECT_21_9 = 4,
    ASPECT_MAX = ASPECT_21_9
};
/* The display half of the options: what the host program applies to its window and renderer. */
typedef struct {
    int fullscreen;      /* UI_WIN_*: 0 windowed, 1 borderless, 2 fullscreen */
    u32 width, height;   /* the current drawable size in pixels */
    int render_scale;    /* render scale percent, or 0 for the fixed original world target */
    int aspect_ratio;    /* ASPECT_*: 0 AUTO, 1 4:3, 2 16:9, 3 16:10, 4 21:9 */
} DisplaySettings;
/* The presentation half: how the window shows pictures, never what the guest does (its clock, VI, audio and input polls
 * run as without it). cap_policy picks the rate an unlocked run presents at: AUTO the display's refresh rate or 120,
 * whichever is more (the shim's existing policy), MAX no limit, FIXED cap_hz pictures a second (2..100000). In an
 * effective result cap_hz is the rate the policy resolved to (0 for MAX); a request ignores it unless the policy is FIXED. */
enum { CAP_AUTO, UI_CAP_MAX, CAP_FIXED, UI_CAP_HZ_MIN = 2, CAP_HZ_MAX = 100000 };
typedef struct {
    int unlock;          /* 0/1: draw extra pictures between game frames */
    int vsync;           /* 0/1: the window's buffer swap waits for the display */
    int vrr;             /* 0/1: with vsync, the display is variable refresh: adaptive swap, pictures paced on real frame times */
    int cap_policy;      /* UI_CAP_* */
    u32 cap_hz;
} PresentationSettings;
/* What the host window and renderer can apply (n64c_presentation_caps). */
typedef struct {
    int unlock_available, vsync_available;
    u32 refresh_hz;      /* the display's rate (the AUTO policy's base) */
    int vrr_available;   /* the swap can be adaptive (a variable refresh display's) */
} PresentationCaps;
typedef enum { TEXTURE_FILTER, UI_MSAA, MWUI_FOV, UI_WORLD_SMOOTH, DYNAMIC_LIGHTING,
               UI_LIGHTING_MODE, SHADOW_QUALITY, UI_VIDEO_ADVANCED_FIELDS } AdvancedVideoField;
/* Lighting Mode (r_lightingMode) and Shadow Quality (r_shadowQuality). A settings file without them reads the defaults
 * (Hybrid and Off), so an older settings.json loads unchanged. shim/renderer/r_lights.h holds the same values. */
enum { LIGHTING_CLASSIC, UI_LIGHTING_HYBRID, LIGHTING_ENHANCED, UI_LIGHTING_MODES };
enum { SHADOW_QUALITY_OFF, UI_SHADOW_QUALITY_LOW, SHADOW_QUALITY_MEDIUM, UI_SHADOW_QUALITY_HIGH,
       SHADOW_QUALITIES };
enum { MWUI_FILTER_THREE_POINT, UI_FILTER_BILINEAR, FILTER_NEAREST };
enum { FOV_ORIGINAL = 0, FOV_MIN = 60, FOV_MAX = 110, FOV_STEP = 1 };
typedef struct {
    int value[UI_VIDEO_ADVANCED_FIELDS];
} AdvancedVideoSettings;
/* Where the picture and sound go: renderer, graphics adapter, monitor (r_renderer, r_adapter, r_display), and audio
 * playback device, speaker layout, spatial mode (s_device, s_channels, s_spatial). Device and adapter names are empty
 * for auto, so saved choices survive hardware changes. */
enum { RENDERER_AUTO, UI_RENDERER_OPENGL, RENDERER_VULKAN, UI_RENDERER_SOFTWARE, RENDERERS };
enum { LAYOUT_AUTO, UI_LAYOUT_MONO, LAYOUT_STEREO, UI_LAYOUT_5_1, LAYOUT_7_1, UI_LAYOUTS };
enum { SPATIAL_OFF, UI_SPATIAL_HRTF, SPATIAL_SURROUND, UI_SPATIALS };
enum { TOPOLOGY_MAX = 16, TOPOLOGY_NAME = 96 };
typedef struct {
    int renderer, monitor;
    char adapter[TOPOLOGY_NAME];
    int speaker_layout, spatial;
    char audio_device[TOPOLOGY_NAME];
} OutputSettings;
/* The settings the cartridge keeps in its own options record (g_gameSettings): the music and sound effects volume
 * bytes, the blood colour and the two player split (s_musicVolume, s_soundVolume, g_bloodColor, g_twoPlayerLayout).
 * The host archives each one the player chose and a start puts it back into the game. A setting the player never chose
 * is not archived and the game keeps the cartridge's own value, so its bit in chosen is clear. */
enum { GAME_MUSIC_VOLUME, UI_GAME_SOUND_VOLUME, GAME_BLOOD_COLOR, UI_GAME_TWO_PLAYER_LAYOUT,
       GAME_SETTINGS };
enum { GAME_VOLUME_MAX = 255, BLOOD_COLOR_MAX = 2, TWO_PLAYER_LAYOUT_MAX = 1 };
typedef struct {
    int value[GAME_SETTINGS];
    unsigned chosen; /* bit (1 << UI_GAME_*) per setting the player chose */
} GameSettings;
static inline int game_setting_max(int setting)
{
    return setting == GAME_BLOOD_COLOR ? BLOOD_COLOR_MAX
         : setting == UI_GAME_TWO_PLAYER_LAYOUT ? TWO_PLAYER_LAYOUT_MAX
                                                  : GAME_VOLUME_MAX;
}
/* What the host machine offers, for the rows that list it. Names are copied by the set call. */
typedef struct {
    int monitors;
    int primary_monitor; /* the index a saved monitor that is no longer connected falls back to */
    char monitor[TOPOLOGY_MAX][TOPOLOGY_NAME];
    int monitor_select; /* the host can move the window between monitors (not on Android) */
    unsigned renderers; /* bit per UI_RENDERER_* the machine offers */
    int adapters;
    char adapter[TOPOLOGY_MAX][TOPOLOGY_NAME];
    int audio_devices;
    char audio_device[TOPOLOGY_MAX][TOPOLOGY_NAME];
} OutputTopology;
void settings_output_topology(const OutputTopology *topology);
void options_output_topology(OutputTopology *topology);
/* Signed decimal config values. Invalid text uses the original value (0). */
int advanced_video_parse(AdvancedVideoField field, const char *text);
int advanced_video_clamp(AdvancedVideoField field, long value);
enum { MWUI_PLAYER_SLOTS = 4 };
typedef struct {
    DisplaySettings display;
    PresentationSettings presentation;
    int hud_corners, show_fps;
    int player_fov[MWUI_PLAYER_SLOTS];         /* r_fov1..4: per-player Field of View (0 = ORIGINAL, 60..110 step 5) */
    int player_hud_corners[MWUI_PLAYER_SLOTS]; /* r_hudCorners1..4: per-player HUD layout (1 CORNERS, 0 CENTRE) */
    int frag_tag_bug;
    int flyover_run;     /* g_flyoverRun: 1 keeps the N64 run in place during the arena intro flyover, 0 stands idle */
    int skip_intro;
    int language;        /* g_language: index into the languages present (languages_set), the menu's text live */
    int censored_models;
    int base_version;    /* g_baseVersion: index into the carts present (base_versions_set) that the next start runs */
    int enhanced_menus;  /* ui_enhancedMenus: present menus at the display rate */
    int remastered_look; /* r_menuRemasteredLook: show the inner console */
    int menu_cursor;
    int ui_smooth;       /* ui_smoothFilter: 2D interface textures (HUD, text, menus) sample 1 smooth linear, 0 sharp nearest */    int enable_all_cheats;
    int enable_all_unlocks;
    int brightness;      /* r_brightness: 0 to 100 percent, 50 is neutral 1.0x picture */
    int weapon_models;   /* g_weaponModels: UI_WEAPON_MODELS_* (HIGH, ORIGINAL, LOW) */
    int three_player_layout; /* g_threePlayerLayout: UI_THREE_PLAYER_* (CENTRE, CLASSIC) */
    AdvancedVideoSettings advanced_video;
    OutputSettings output;
    GameSettings game;
} MwuiOptions;

void options_default(MwuiOptions *o); /* windowed 640x480 at 100%; aspect AUTO, unlock on, vsync on, cap AUTO, dynamic lighting on */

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
 *            never call back into it. Called from the thread that calls UI_MenuTake, with no shim lock held.
 *   observe: once at startup, when the window exists (n64c_boot_frame_options): the options as the window and the frame
 *            module realized them, display and presentation, never defaults. The host keeps them as observed state.
 * The context is borrowed: the host keeps it alive from bind until settings_unbind.
 * The registration is the host's and outlives Sys_GameMain: the host binds before calling it, the game's boot binds its
 * own flags-only host only when none is bound, and only settings_unbind removes a binding (the one who bound it
 * unbinds it). There is one public name for it, this one; no other store is consulted. */
typedef bool (*SettingsLoadFn)(void *context, MwuiOptions *options);
typedef bool (*SettingsRequestFn)(void *context, const MwuiOptions *requested, MwuiOptions *effective, char *error,
                                      size_t capacity);
typedef void (*SettingsObserveFn)(void *context, const MwuiOptions *realized);
/* Binds the host. False, with nothing changed, when a callback is missing or a host is already bound: a binding is never
 * replaced, it is removed by settings_unbind first. */
bool settings_bind(void *context, SettingsLoadFn load, SettingsRequestFn request, SettingsObserveFn observe);
/* Removes the binding (none: no effect). Afterwards settings_load is false and the screen refuses every change. */
void settings_unbind(void);
/* The starting options: *o as the bound load callback leaves it. False when nothing is bound or it has no config. */
bool settings_load(MwuiOptions *o);
/* Hands the realized options to the bound host's observe callback (none bound: no effect). */
void settings_observe(const MwuiOptions *realized);

/* Start: the options now in force, whether the host
 * is a phone (render scale instead of window mode and resolution) and what the window can present (a row the window
 * cannot honour refuses to change). */
void UI_MenuConfigure(const MwuiOptions *now, int mobile,
                         const PresentationCaps *caps);
/* The window reports actual drawable pixels after a resize. */
void UI_MenuDrawableSize(u32 width, u32 height);
/* The world attachment used by the latest presented picture. */
void UI_MenuRenderSize(u32 width, u32 height);
void UI_MenuGetRenderSize(u32 *width, u32 *height);
/* The screen's rows; the layout in force (desktop or phone) shows a subset in this order. */
typedef enum { ROW_RESUME, UI_ROW_WINDOW, MWUI_ROW_RESOLUTION, UI_ROW_SCALE, ROW_UNLOCK, UI_ROW_CAP, ROW_VSYNC,
               UI_ROW_QUIT } MenuRow;
/* Where a row sits in the layout in force: the downs from the first row that reach it, or -1 when this layout has no such row.
 * A scripted driver steps by this, never by a count of its own. */
int UI_MenuPosition(MenuRow row);
/* The port reports, every retrace, which game menu is up (UI_MENU_*; 0 for neither) and the game's own screen index
 * (-1 for none). The options screen opens only inside a game menu. */
void UI_MenuContext(unsigned menus, int screen);
typedef struct {
    unsigned context;
    int owner;
    int enhanced;
    int remastered_look;
    int in_match, level;
    int screen_width, screen_height; /* the game's screen in its own pixels (UI_MenuGameScreen), 0 while unknown */
} MenuPresentation;
void UI_MenuContextWithOwner(unsigned menus, int screen, int owner, int root_owner);
MenuPresentation UI_MenuPresentation(void);
/* Whether a match is on, as the game reports it: its session is in the gameplay mode, the pause menu included. The game
 * side reports it at every retrace, next to the menu context; the input roster is fixed while it is on. */
void UI_MenuMatch(int running, int level);
int UI_MenuMatchRunning(void);
/* The size of the game's screen in its own pixels, which its video mode sets (the cartridge's menus run in a smaller
 * mode than an Expansion Pak match). The game side reports it next to the menu context. */
void UI_MenuGameScreen(int width, int height);
int UI_MenuPauseRoot(void);
int UI_TitleRockBackdrop(void);
/* Enhanced Menus on a page whose rock covers everything drawn before it (NEEDS_SOLID_BACKDROP in screens.h). */
int UI_MenuSolidBackdrop(void);/* Whether the page being drawn is a pause menu page: the paused level is what the cartridge shows behind it. */
int UI_MenuInPause(void);
/* Enhanced Menus on any page whose zoomed rock fills the viewport (BACKDROP_ROCK in screens.h). */
int UI_MenuRockBackdrop(void);
/* Active Container layout kind (UI_SCREEN_CONTAINER_* in screens.h), or NONE outside menu rock screens. */
int UI_MenuContainerKind(void);
/* Match video mode restored when returning from Pause Tabbed Options (screen 22) to the live Pause menu:
 * mirrors the cartridge's Menu_FinishTabOptionsTransition rule so the match and Pause root never stay stuck in
 * low-resolution menu mode 0. */
int match_video_mode(int resolution, int human_players, int expansion_pak);
/* Uniform fit scale for the Pause Tabbed Options left-column header label so text scales proportionally without
 * horizontal squashing when the label exceeds the inset box width. */
static inline float tab_header_fit_scale(int box_w, int measured)
{
    if (box_w > 4 && measured > box_w - 4) return (float)(box_w - 4) / (float)measured;
    return 1.0f;
}
/* Whether Enhanced Menus suppresses in-match Team/Weapon wheel overlays while the game clock is paused so the
 * Pause menu renders cleanly without wheel overlap. */
int UI_MenuSuppressTeamWheels(int clock_paused);
unsigned UI_MenuInputSerial(void);
int UI_TitleActive(void);
/* Boot consumes a press for one visible session mode. A negative step closes the input window. */
void UI_BootStart(void);
int UI_BootSkip(void);
int UI_BootTake(int step);
/* Session input serves attract and arena sequences. The sequence has one owner, this module, and two events:
 *   begin: the game starts a stretch a press may skip (session threads, a configured match, the attract demo);
 *   end:   the stretch is over (the arena is ready, the title is reached, the attract demo is left).
 *   state       begin       end
 *   BOOTSTRAP   BOOT        INACTIVE
 *   BOOT        BOOT        INACTIVE
 *   ACTIVE      ACTIVE      INACTIVE
 *   INACTIVE    ACTIVE      INACTIVE
 * A change between active and inactive drops the press taken so far. */
void UI_SequenceBegin(void);
void UI_SequenceEnd(void);
int UI_SequencePending(void);
int UI_SequenceTake(void);
/* A session mode that waits for the press while the sequence is not yet on: it joins the sequence if it is not in it,
 * then takes the press once. */
int UI_SequenceEnterTake(void);
/* The SDL event thread posts one press. The frontend takes it once on the game thread. */
void UI_TitlePress(unsigned serial);
int UI_TitleTake(void);
/* A screen leaves the stack: the screen manager sends its focused widget the focus leave event, and the button and list
 * widgets answer that event with the cursor tick of a moved focus. Nothing moved, so that tick has no meaning and it
 * played beside the opening sound of the screen behind. The screen manager brackets the event with 1 and 0 (calls
 * nest), and a widget that would tick asks whether it may. */
void UI_MenuScreenLeave(int leaving);
int UI_MenuFocusTickAudible(void);
/* One input sample (the window owner's cadence): pad as read from the devices, hotkey the keyboard's open key held.
 * Opens on hotkey or L+R inside a game menu; while open the pad is cleared and the keys steer the screen. */
void UI_MenuFilter(IN_PadState *pad, int hotkey);
int UI_MenuIsOpen(void);
/* True on mobile targets (always 1 on Android, else the phone flag passed to UI_MenuConfigure). */
int UI_MenuIsMobile(void);
/* The game menu the port last reported (UI_MENU_*; 0 for neither). */
unsigned UI_MenuCurrent(void);
/* The game screen index the port last reported (-1 for none): a driver waits for it to change, never for a press count. */
int UI_MenuScreen(void);
/* The text the renderer draws (lines split by newlines) and the highlighted line, or 0 when nothing is shown; maximum
 * letter scale for the panel in *scale. A closed screen inside a game menu shows a one-line hint. */
size_t UI_MenuText(char *buf, size_t cap, int *selected_line, int *scale);
/* What the screen changed since the last call (DO_*), with the options in force. A change is applied here (the host's
 * request) and only once that succeeds is it in force; a failed one is dropped from the result and its message
 * is shown on the screen. */
unsigned UI_MenuTake(MwuiOptions *now);
/* A game that draws its own options pages changes the options without this screen. options_now gives the options
 * in force. options_ask posts a complete request (what: the DO_* bits of what it changes); the next
 * UI_MenuTake applies and saves it through the bound host exactly as a change made on the screen, so a request is
 * in force only once that take succeeded. options_answer says how the last request ended (IN_ASK_*) and, for a
 * refused one, writes the host's message into error (capacity bytes; may be NULL with capacity 0). A request posted
 * while another is pending replaces it. In the native build a quit-only ask can pass NULL and queues quit independently. */
enum { ASK_NONE, IN_ASK_PENDING, ASK_APPLIED, IN_ASK_REFUSED };
void options_now(MwuiOptions *now);
void options_ask(const MwuiOptions *wanted, unsigned what);
int options_answer(char *error, size_t capacity);
/* The options the bound host loads from its settings are put in force at once through its request, as a change of
 * every setting. The window thread calls it after the settings were put back. False when the host loads or applies none. */
bool options_reload(void);
int mwui_hud_corners(void); /* committed r_hudCorners (Player 1): 1 CORNERS, 0 CENTRE */
int hud_corners_for(int player); /* committed per-player HUD layout (0..3): 1 CORNERS, 0 CENTRE */
int mwui_enhanced_menus(void); /* whether the current screen can use the committed ui_enhancedMenus setting */
int UI_MenuCursorStylized(void);
int mwui_show_fps(void);
int mwui_enable_all_cheats(void);
int mwui_enable_all_unlocks(void);
enum { WEAPON_MODELS_HIGH = 0, WEAPON_MODELS_ORIGINAL = 1, WEAPON_MODELS_LOW = 2,
       WEAPON_MODELS_MAX = WEAPON_MODELS_LOW };
int mwui_brightness(void);
int mwui_weapon_models(void);
int use_hd_weapon_models(int player_weapon_class_mode);
/* The same decision for one actor. A human follows use_hd_weapon_models. A bot (computer nonzero) gets the high detail model and
 * effects only when Weapon Detail is High: Original and Low keep the cartridge's low poly bots in every split screen. */
int use_hd_actor_weapon_models(int computer, int player_weapon_class_mode);
/* Three player split screen: CENTRE puts the third view in the middle of the bottom half, CLASSIC keeps the cartridge's
 * quadrant for each enabled slot (the third view bottom left, the bottom right quadrant empty). */
enum { THREE_PLAYER_CENTRE = 0, THREE_PLAYER_CLASSIC = 1, THREE_PLAYER_MAX = THREE_PLAYER_CLASSIC };
int mwui_three_player_layout(void);
int mwui_three_player_centred(void); /* 1 while the committed layout is CENTRE (the camera code reads only this) */
void frag_tag_fix_set(int available);
int mwui_frag_tag_fix_available(void);
/* The host sends the validated cvar and the guest applies it on its game thread. */
void control_scheme_set(int scheme);
int mwui_control_scheme(void); /* -1 without a host value, otherwise 0 to 2 */
enum { DO_ASPECT_RATIO = 32, DO_HUD = 64, DO_ADVANCED_VIDEO = 1u << 8,
       DO_UI_FILTER = 1u << 14,
       DO_FRAG_TAG_BUG = 1u << 9, DO_LANGUAGE = 1u << 10,
       DO_CENSORED_MODELS = 1u << 11, DO_ENHANCED_MENUS = 1u << 12, DO_REMASTERED_LOOK = 1u << 13,
       DO_MENU_CURSOR = 1u << 15, DO_SHOW_FPS = 1u << 16,
       DO_SKIP_INTRO = 1u << 17, DO_ENABLE_ALL_CHEATS = 1u << 18,
       DO_ENABLE_ALL_UNLOCKS = 1u << 19, DO_BASE_VERSION = 1u << 20,
       DO_BRIGHTNESS = 1u << 21, DO_OUTPUT = 1u << 22, DO_WEAPON_MODELS = 1u << 23,
       DO_THREE_PLAYER_LAYOUT = 1u << 24, DO_GAME_SETTINGS = 1u << 25,
       DO_PLAYER_FOV = 1u << 26, DO_FLYOVER_RUN = 1u << 27 };
/* HIDDEN: no cart pack. NEED_DE: shown locked off, no de cart. AVAILABLE: a de cart is present, the player switches it.
 * BASE: the de cart is the base version, whose models are the censored ones, shown locked on. */
enum { CENSORED_HIDDEN = -1, CENSORED_NEED_DE, UI_CENSORED_AVAILABLE, CENSORED_BASE };
void censored_models_set(int capability);
/* The carts present, in catalogue order, as the options screen lists them: the id saved in g_baseVersion, the label
 * shown, and which one runs now. Fewer than two carts offer no choice. The strings are copied. */
enum { BASE_VERSIONS_MAX = 8 };
void base_versions_set(const char *const *ids, const char *const *labels, size_t count, size_t running);
size_t base_version_count(void);
const char *base_version_id(int index);              /* NULL out of range */
extern const char *base_version_labels[BASE_VERSIONS_MAX + 1]; /* NULL ended, filled by the set call */
int base_version_running(void);                      /* the index the game started with */
int base_version_index(const char *id);              /* the index of a saved id, the running one when absent */
int mwui_censored_models_capability(void);
int censored_models_active(void);
/* The languages the language row lists: one per i18n/<bcp47>.json the cartridges gave or a mod supplies, as the boot
 * names them in the order the row shows. None hides the row. The setting g_language holds the tag of the one chosen. */
enum { LANGUAGES_MAX = 64, LANGUAGE_NAME = 32, LANGUAGE_CODE = 16 };
extern const char *language_labels[LANGUAGES_MAX + 1]; /* NULL ended, filled by the set call */
void languages_set(const char *const *codes, const char *const *names, size_t count);
size_t language_count(void);
const char *language_code(int index);   /* NULL out of range */
int language_index(const char *code);   /* the index of a saved tag, English's (else the first) when absent */
const char *language_current(void);     /* the tag the menu shows now, "en" while no languages are set */
/* A string served in place of the running cart's, in the chosen language: its text, and the mark that goes with it
 * (prompt_marks.h) when has_mark. A text with no mark is drawn with none. */
typedef struct {
    const char *text;
    bool has_mark;
    PromptMark mark;
} TranslatedString;
/* Fills *out and returns true when the locale holds a text that differs from the running cart's own in the language (the
 * language's, else English's), false when the running cart's own text stands. A key, not NULL, names the string by its
 * English text for text the cart keeps outside its table, and string_id is then not read. */
typedef bool (*FrontendTranslation)(const void *context, const char *language, int string_id, const char *key,
                                        TranslatedString *out);
void frontend_translation_set(FrontendTranslation translate, const void *context);
bool frontend_translation_available(void);
const char *frontend_translation(int string_id);
/* The cart whose strings the game reads: the id the boot names, so each of its own strings is marked in that cart's table. */
void frontend_cart_set(const char *cart);
/* The mark of the string the menu serves for string_id (prompt_marks.h): the one that came with the text served, else
 * the running cart's own. Returns 0 when the string has none. */
int frontend_mark(int string_id, PromptMark *out);
/* The words of a prompt that takes any button, in the menu's language: the text the language file holds for "PRESS ANY
 * BUTTON", English's when it has none, else the English words. */
const char *frontend_any_button_prompt(void);
enum { VIDEO_FRAME_RATE = 1, MWUI_VIDEO_VSYNC = 2, VIDEO_ASPECT_RATIO = 4,
       VIDEO_ADVANCED = 1u << 8, VIDEO_NO_DISPLAY_MODE = 1u << 15 };
enum { VIDEO_MSAA_2X = 1u << 12, VIDEO_MSAA_4X = 1u << 13, VIDEO_MSAA_8X = 1u << 14,
       VIDEO_MSAA_LEVELS = VIDEO_MSAA_2X | VIDEO_MSAA_4X | VIDEO_MSAA_8X };
unsigned options_video_features(void);
void settings_video_msaa_caps(unsigned levels);
/* The bound host advertises settings it can apply and save. Defaults to none on each bind. */
void settings_video_caps(unsigned available);
#if !defined(__cplusplus)
/* The native guest posts a slot edit to the window owner with DO_CONTROLS. */
enum { CONTROL_BIND, CONTROL_CLEAR, CONTROL_RESET, IN_CONTROL_TUNE };
typedef struct {
    int kind, player, action, slot; /* TUNE uses action = NativeInputTuning, slot = value. */
    int has_replace, replace_slot;  /* Optional old slot to clear atomically when moving a KBM bind between devices. */
    NativeBind bind;
    char scheme[NATIVE_BIND_ID_MAX]; /* empty: legacy player-targeted edit; "kbm" or "pad:<guid>:<n>": scheme-targeted */
} ControlEdit;

unsigned UI_BindingTake(MwuiOptions *now);
void UI_ControlsAsk(const ControlEdit *edit, unsigned what);
#ifdef UI_BINDING_TAKE
#define UI_MenuTake(now) UI_BindingTake(now)
#endif
#define options_ask(wanted, what) \
    _Generic((wanted), ControlEdit *: UI_ControlsAsk, \
             const ControlEdit *: UI_ControlsAsk, default: (options_ask))((wanted), (what))

/* The native page only accesses copies of the input state. Capture start,
 * polling and cancellation on the SDL adapter run on the window owner. */
unsigned In_NativeBindingMenuNow(NativeBinds *binds);
bool In_NativeBindingMenuCapture(int player, int action, int slot);
/* A capture runs for BINDING_CAPTURE_MS on the monotonic clock. Poll answers 1 with the captured input, -1 when
 * it was cancelled or failed, BINDING_CAPTURE_EXPIRED when the time ran out (the page then clears the slot), and
 * 0 while it waits. Countdown answers the whole seconds left (4 down to 1), 0 with no capture running. */
enum { BINDING_CAPTURE_MS = 4000, BINDING_CAPTURE_EXPIRED = -2 };
int In_NativeBindingMenuPoll(NativeBind *bind, char *error, size_t capacity);
int In_NativeBindingMenuCountdown(void);
void In_NativeBindingMenuCancel(void);
int In_NativeBindingMenuAnswer(char *error, size_t capacity);
void In_NativeBindingMenuLabel(const NativeBind *bind, char *label, size_t capacity);
void In_NativeBindingMenuView(bool open);
bool In_NativeBindingMenuTakeClear(void);

/* The Select Players page (Control Options, "SELECT PLAYERS") reads a copy of the connected inputs and posts its edits through a
 * mailbox that the window thread serves in UI_BindingTake, as the bindings page does. A row's player is 0 when the
 * input plays nobody and 1 to 4 otherwise. choices is the mask of players an input may take, bit p - 1 for player p.
 * Player 1 is always plugged in and players 2 to 4 are plugged in while a row plays them (IN_AssignPluggedPlayers).
 * in_match is 1 while a match runs or is paused: the roster is read only then. press counts the pad button presses and
 * focus is the id of the pad pressed last. The asks: SET (id, player, 0 is OFF), PLUG (id, player 1 is ON and 0 is OFF),
 * IDENTIFY (the test of a pad), DEFAULTS (SET DEFAULT BINDINGS of an input), REFRESH (rescan connected SDL3 gamepads),
 * PLAYER_ON and PLAYER_OFF (PLUGGED IN of PLAYER player) and GIVE (INPUT of PLAYER player set to id). AUTO stays for the
 * host. The page's edits play at once and stay in the Options session until Go Back keeps them (YES) or puts the
 * saved assignment back (NO). */
enum { ASSIGNVIEW_ROWS = 17, ASSIGNVIEW_ID = 96, ASSIGNVIEW_NAME = 64,
       ASSIGN_ASK_SET = 1, ASSIGN_ASK_AUTO, IN_ASSIGN_ASK_IDENTIFY, ASSIGN_ASK_PLUG,
       IN_ASSIGN_ASK_DEFAULTS, ASSIGN_ASK_REFRESH, IN_ASSIGN_ASK_PLAYER_ON, ASSIGN_ASK_PLAYER_OFF,
       IN_ASSIGN_ASK_GIVE };
typedef struct {
    char id[ASSIGNVIEW_ID];
    char name[ASSIGNVIEW_NAME];
    int player;
    unsigned choices; /* bit (p - 1): the row may show PLAYER p (IN_AssignChoices). NONE is always offered. */
} AssignRow;
typedef struct {
    int count, automatic, in_match;
    unsigned press;
    char focus[ASSIGNVIEW_ID];
    AssignRow row[ASSIGNVIEW_ROWS];
} AssignView;
void In_NativeAssignNow(AssignView *view);
void In_NativeAssignAsk(int kind, const char *id, int player);
/* ASK_NONE when nothing was asked, PENDING until the window thread has served it, then APPLIED or REFUSED. */
int In_NativeAssignAnswer(char *error, size_t capacity);
/* The input Select Players shows for PLAYER player: a gamepad id beats that player's cadence rumble and LED
 * identification (IN_FocusHeartbeat), NULL or "" stops it at once. */
void In_NativeAssignPulse(const char *id, int player);
/* The Options session. A page that opens stages: each change takes effect in memory and settings.json is not written,
 * and the window thread keeps the settings as saved. Each take says whether the settings differ from them (dirty) and
 * counts itself (serial), so a reader knows a take has passed since the changes it waited for. The page ends the session
 * when it is left: a commit (YES, or Go Back with nothing changed) queues the one save of the changes when there are
 * any, and a discard (NO) puts the saved settings back in force and writes nothing. The end is served at the next take,
 * after the requests posted before it, and answers IN_ASK_* (NONE, PENDING, APPLIED or REFUSED). */
enum { SETTINGS_COMMIT = 1, SETTINGS_DISCARD = 2 };
void In_ConfigStage(void);
int In_ConfigDirty(unsigned *serial);
void In_ConfigCommit(void);
void In_ConfigDiscard(void);
int In_ConfigAnswer(void);
#endif
#ifdef __cplusplus
}
#endif
#endif
