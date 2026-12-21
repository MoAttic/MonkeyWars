/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native options screen (ui_edition.h): the game's own menu pages, the pause session, the
 * title press, the frontend translation and the PC settings the host applies. */
#include "ui_edition.h"
#include "input/in_ranges.h"
#include "button_icons.h"
#include "hud.h"
#include "input/in_look.h"
#include "ui_pointer.h"
#include "pak_part.h"
#include "screens.h"
#include "debug/dbg_tas.h"
#include "renderer/r_world_scale.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

MwuiOptions UI_MenuCommitted = {.hud_corners = 1, .show_fps = 0, .enhanced_menus = 1, .remastered_look = 1,
                                   .menu_cursor = 1, .ui_smooth = 1, .render_thread = 0, .brightness = IN_BRIGHTNESS_DEFAULT,
                                   .weapon_models = WEAPON_MODELS_HIGH,
                                   .three_player_layout = THREE_PLAYER_CENTRE};
static atomic_int control_scheme = -1;
static atomic_uint input_serial;
static unsigned host_video_caps; /* native video settings the bound host can apply */
static OutputTopology host_topology; /* the monitors, adapters and playback devices the host machine offers */
static int screen_owner = -1;
static unsigned render_menu_context;
static int pause_session_active;
static int pause_bay_open; /* the Pause Bay page is under the page being drawn */
static int match_running; /* the game's session is in play: reported by UI_MenuMatch */
static int match_level = -1;
static int game_screen_width, game_screen_height; /* reported by UI_MenuGameScreen */
/* The live pause picture, stored relative to the fitted 4:3 frame. */
static MenuRect pointer_pause_frame;
static float pointer_pak_extend;
static float wide_pak_extend;
static float pak_window_w, pak_window_h; /* the window a nine rect page covers, zero off such a page */
static FrontendTranslation frontend_translate;
static const void *frontend_translation_context;

void frontend_translation_set(FrontendTranslation translate, const void *context)
{
    frontend_translation_context = context;
    frontend_translate = translate;
}

bool frontend_translation_available(void)
{
    return frontend_translate != NULL;
}

static bool frontend_translated(int string_id, const char *key, TranslatedString *out)
{
    if (!frontend_translate) return false;
    const char *language = language_current();
    memset(out, 0, sizeof *out);
    return frontend_translate(frontend_translation_context, language, string_id, key, out) && out->text;
}

const char *frontend_translation(int string_id)
{
    TranslatedString served;
    return frontend_translated(string_id, NULL, &served) ? served.text : NULL;
}

static char frontend_cart[16];

void frontend_cart_set(const char *cart)
{
    pthread_mutex_lock(&menu_lock);
    snprintf(frontend_cart, sizeof frontend_cart, "%s", cart ? cart : "");
    pthread_mutex_unlock(&menu_lock);
}

int frontend_mark(int string_id, PromptMark *out)
{
    TranslatedString served;
    if (frontend_translated(string_id, NULL, &served)) {
        if (served.has_mark && out) *out = served.mark;
        return served.has_mark;
    }
    char cart[sizeof frontend_cart];
    pthread_mutex_lock(&menu_lock);
    memcpy(cart, frontend_cart, sizeof cart);
    pthread_mutex_unlock(&menu_lock);
    return prompt_mark_find(prompt_mark_sets, cart, 0, string_id, out);
}

/* The Expansion Pak screen's "press any button" in the language of the language row. The carts keep the text outside
 * their string table, so the language files hold it under its English words, and the menu font draws it as it stands. */
const char *frontend_any_button_prompt(void)
{
    static const char english[] = "PRESS ANY BUTTON";
    TranslatedString served;
    return frontend_translated(-1, english, &served) ? served.text : english;
}

/* The scheme the host plays by default. A change is the layout of every player: the look module holds each player's
 * layout from there, the game reads it there, and a player's own choice in Control Options changes only that player. */
void control_scheme_set(int scheme)
{
    if (atomic_exchange_explicit(&control_scheme, scheme, memory_order_relaxed) == scheme) return;
    for (int player = 0; player < NATIVE_PLAYERS; ++player) IN_LookScheme(player, scheme);
}

int mwui_control_scheme(void)
{
    return atomic_load_explicit(&control_scheme, memory_order_relaxed);
}

unsigned UI_MenuInputSerial(void)
{
    return atomic_load(&input_serial);
}
static int pause_has_role(int owner, int role)
{
    const MwuiScreen *screen = screen_find(owner);
    return screen && screen->pause == role;
}

/* The pause menu or one of its confirmations: the screens a pause session starts from. */
static int is_pause_session_root(int owner)
{
    return pause_has_role(owner, PAUSE_ROOT) || pause_has_role(owner, PAUSE_CONFIRM);
}

/* Any screen a pause session opens, the archive options pages and the native ones alike. */
static int is_pause_session_screen(int owner)
{
    const MwuiScreen *screen = screen_find(owner);
    return screen && screen->pause != PAUSE_NONE;
}
static enum { TITLE_IDLE, TITLE_PENDING, TITLE_TAKEN } title_input;
static enum { SEQUENCE_BOOTSTRAP, SEQUENCE_BOOT, SEQUENCE_ACTIVE, SEQUENCE_INACTIVE } sequence_context;
static int boot_step = -1;

static int sequence_active(void)
{
    return sequence_context != SEQUENCE_INACTIVE;
}

static int is_title_prompt(void)
{
    const MwuiScreen *screen = screen_find(screen_owner);
    return menu_menus == MENU_MAIN && screen && (screen->needs & NEEDS_TITLE_PRESS);
}

/* The transition table of the session's sequence (ui_menu.h): begin and end are the only two events, and a change
 * of active-ness drops the press taken so far and starts a new input window. */
static void sequence_move(int begin)
{
    pthread_mutex_lock(&menu_lock);
    if (begin && sequence_context == SEQUENCE_BOOTSTRAP) {
        sequence_context = SEQUENCE_BOOT;
    } else if (begin != sequence_active()) {
        sequence_context = begin ? SEQUENCE_ACTIVE : SEQUENCE_INACTIVE;
        title_input = TITLE_IDLE;
        atomic_fetch_add(&input_serial, 1);
    }
    pthread_mutex_unlock(&menu_lock);
}

void UI_SequenceBegin(void) { sequence_move(1); }
void UI_SequenceEnd(void) { sequence_move(0); }

void UI_BootStart(void)
{
    pthread_mutex_lock(&menu_lock);
    sequence_context = SEQUENCE_BOOT;
    boot_step = -1;
    title_input = TITLE_IDLE;
    atomic_fetch_add(&input_serial, 1);
    pthread_mutex_unlock(&menu_lock);
}

static int boot_skip(void)
{
    return sequence_context == SEQUENCE_BOOT && UI_MenuCommitted.skip_intro;
}

int UI_BootSkip(void)
{
    pthread_mutex_lock(&menu_lock);
    const int skip = boot_skip();
    pthread_mutex_unlock(&menu_lock);
    return skip;
}

static int take_press(void)
{
    const int pending = title_input == TITLE_PENDING;
    if (pending) title_input = TITLE_TAKEN;
    return pending;
}

int UI_BootTake(int step)
{
    pthread_mutex_lock(&menu_lock);
    int pending = 0;
    if (sequence_context == SEQUENCE_BOOT) {
        if (boot_step != step) {
            boot_step = step;
            title_input = TITLE_IDLE;
            atomic_fetch_add(&input_serial, 1);
        }
        if (step >= 0) pending = take_press();
    }
    pthread_mutex_unlock(&menu_lock);
    return pending;
}

int UI_SequencePending(void)
{
    pthread_mutex_lock(&menu_lock);
    const int pending = sequence_context == SEQUENCE_ACTIVE && title_input == TITLE_PENDING;
    pthread_mutex_unlock(&menu_lock);
    return pending;
}

int UI_SequenceTake(void)
{
    pthread_mutex_lock(&menu_lock);
    const int pending = sequence_context == SEQUENCE_ACTIVE && take_press();
    pthread_mutex_unlock(&menu_lock);
    return pending;
}

int UI_SequenceEnterTake(void)
{
    UI_SequenceBegin();
    return UI_SequenceTake();
}

int UI_TitleActive(void)
{
    pthread_mutex_lock(&menu_lock);
    const int active = sequence_active() || is_title_prompt();
    pthread_mutex_unlock(&menu_lock);
    return active;
}

void UI_TitlePress(unsigned serial)
{
    pthread_mutex_lock(&menu_lock);
    if (serial == atomic_load(&input_serial) && title_input == TITLE_IDLE &&
        (sequence_context == SEQUENCE_ACTIVE ||
         (sequence_context == SEQUENCE_BOOT && boot_step >= 0) ||
         (sequence_context == SEQUENCE_INACTIVE && is_title_prompt()))) title_input = TITLE_PENDING;
    pthread_mutex_unlock(&menu_lock);
}

int UI_TitleTake(void)
{
    pthread_mutex_lock(&menu_lock);
    int pending = 0;
    if (is_title_prompt()) {
        if (boot_skip() && title_input != TITLE_TAKEN) {
            title_input = TITLE_TAKEN;
            pending = 1;
        } else if (sequence_context == SEQUENCE_INACTIVE) {
            pending = take_press();
        }
    }
    pthread_mutex_unlock(&menu_lock);
    return pending;
}

static atomic_int screen_leaving;

void UI_MenuScreenLeave(int leaving)
{
    if (leaving) {
        atomic_fetch_add(&screen_leaving, 1);
    } else if (atomic_load(&screen_leaving) > 0) {
        atomic_fetch_sub(&screen_leaving, 1);
    }
}

int UI_MenuFocusTickAudible(void)
{
    return atomic_load(&screen_leaving) == 0;
}

void UI_EditionDefaultOptions(MwuiOptions *o)
{
    o->hud_corners = 1;
    for (int p = 0; p < MWUI_PLAYER_SLOTS; ++p) {
        o->player_fov[p] = FOV_ORIGINAL;
        o->player_hud_corners[p] = 1;
    }
    o->show_fps = 0;
    o->enhanced_menus = 1;
    o->remastered_look = 1;
    o->menu_cursor = 1;
    o->ui_smooth = 1;
    o->brightness = IN_BRIGHTNESS_DEFAULT;
    o->weapon_models = WEAPON_MODELS_HIGH;
    o->advanced_video.value[DYNAMIC_LIGHTING] = 1;
    o->advanced_video.value[UI_LIGHTING_MODE] = UI_LIGHTING_HYBRID;
    o->advanced_video.value[SHADOW_QUALITY] = SHADOW_QUALITY_OFF;
    o->three_player_layout = THREE_PLAYER_CENTRE;
    o->base_version = base_version_running();
}

void UI_EditionUnboundLocked(void)
{
    host_video_caps = 0;
    memset(&host_topology, 0, sizeof host_topology);
}

void UI_EditionConfigureLocked(void)
{
    if (menu_menus) atomic_fetch_add(&input_serial, 1);
    title_input = TITLE_IDLE;
    screen_owner = -1;
    render_menu_context = 0;
    pause_session_active = 0;
    pause_bay_open = 0;
    pointer_pause_frame = (MenuRect){0};
    pointer_pak_extend = 0.0f;
    wide_pak_extend = 0.0f;
    pak_window_w = pak_window_h = 0.0f;
}

int UI_EditionAskDefersAll(unsigned *what, unsigned *todo)
{
    *todo |= *what & DO_QUIT;
    *what &= ~(unsigned)DO_QUIT;
    return !*what;
}

static int frag_tag_fix_available = 1;
static int censored_models_capability = CENSORED_HIDDEN;

void censored_models_set(int capability)
{
    pthread_mutex_lock(&menu_lock);
    censored_models_capability = capability;
    pthread_mutex_unlock(&menu_lock);
}

int mwui_censored_models_capability(void)
{
    pthread_mutex_lock(&menu_lock);
    const int capability = censored_models_capability;
    pthread_mutex_unlock(&menu_lock);
    return capability;
}

int censored_models_active(void)
{
    pthread_mutex_lock(&menu_lock);
    const int active = censored_models_capability == CENSORED_BASE ||
        (censored_models_capability == UI_CENSORED_AVAILABLE && UI_MenuCommitted.censored_models);
    pthread_mutex_unlock(&menu_lock);
    return active;
}

static char language_codes[LANGUAGES_MAX][LANGUAGE_CODE];
static char language_text[LANGUAGES_MAX][LANGUAGE_NAME];
const char *language_labels[LANGUAGES_MAX + 1];
static size_t language_total;

void languages_set(const char *const *codes, const char *const *names, size_t count)
{
    pthread_mutex_lock(&menu_lock);
    if (count > LANGUAGES_MAX) count = LANGUAGES_MAX;
    for (size_t i = 0; i < count; ++i) {
        snprintf(language_codes[i], sizeof language_codes[i], "%s", codes[i]);
        snprintf(language_text[i], sizeof language_text[i], "%s", names && names[i] ? names[i] : codes[i]);
        language_labels[i] = language_text[i];
    }
    language_labels[count] = NULL;
    language_total = count;
    pthread_mutex_unlock(&menu_lock);
}

size_t language_count(void)
{
    pthread_mutex_lock(&menu_lock);
    const size_t count = language_total;
    pthread_mutex_unlock(&menu_lock);
    return count;
}

const char *language_code(int index)
{
    pthread_mutex_lock(&menu_lock);
    const char *code = index >= 0 && (size_t)index < language_total ? language_codes[index] : NULL;
    pthread_mutex_unlock(&menu_lock);
    return code;
}

int language_index(const char *code)
{
    pthread_mutex_lock(&menu_lock);
    int found = -1, english = 0;
    for (size_t i = 0; i < language_total; ++i) {
        if (code && !strcmp(code, language_codes[i])) found = (int)i;
        if (!strcmp("en", language_codes[i])) english = (int)i;
    }
    pthread_mutex_unlock(&menu_lock);
    return found >= 0 ? found : english;
}

const char *language_current(void)
{
    pthread_mutex_lock(&menu_lock);
    const int index = UI_MenuCommitted.language;
    const char *code = index >= 0 && (size_t)index < language_total ? language_codes[index] : "en";
    pthread_mutex_unlock(&menu_lock);
    return code;
}

static char base_version_ids[BASE_VERSIONS_MAX][16];
static char base_version_text[BASE_VERSIONS_MAX][24];
const char *base_version_labels[BASE_VERSIONS_MAX + 1];
static size_t base_version_total;
static int base_version_started;

void base_versions_set(const char *const *ids, const char *const *labels, size_t count, size_t running)
{
    pthread_mutex_lock(&menu_lock);
    if (count > BASE_VERSIONS_MAX) count = BASE_VERSIONS_MAX;
    for (size_t i = 0; i < count; ++i) {
        snprintf(base_version_ids[i], sizeof base_version_ids[i], "%s", ids[i]);
        snprintf(base_version_text[i], sizeof base_version_text[i], "%s", labels[i]);
        base_version_labels[i] = base_version_text[i];
    }
    base_version_labels[count] = NULL;
    base_version_total = count;
    base_version_started = running < count ? (int)running : 0;
    pthread_mutex_unlock(&menu_lock);
}

size_t base_version_count(void)
{
    pthread_mutex_lock(&menu_lock);
    const size_t count = base_version_total;
    pthread_mutex_unlock(&menu_lock);
    return count;
}

const char *base_version_id(int index)
{
    pthread_mutex_lock(&menu_lock);
    const char *id = index >= 0 && (size_t)index < base_version_total ? base_version_ids[index] : NULL;
    pthread_mutex_unlock(&menu_lock);
    return id;
}

int base_version_running(void)
{
    pthread_mutex_lock(&menu_lock);
    const int running = base_version_started;
    pthread_mutex_unlock(&menu_lock);
    return running;
}

int base_version_index(const char *id)
{
    pthread_mutex_lock(&menu_lock);
    int found = base_version_started;
    for (size_t i = 0; id && id[0] && i < base_version_total; ++i)
        if (!strcmp(id, base_version_ids[i])) found = (int)i;
    pthread_mutex_unlock(&menu_lock);
    return found;
}

void frag_tag_fix_set(int available)
{
    pthread_mutex_lock(&menu_lock);
    frag_tag_fix_available = available != 0;
    pthread_mutex_unlock(&menu_lock);
}

int mwui_frag_tag_fix_available(void)
{
    pthread_mutex_lock(&menu_lock);
    const int available = frag_tag_fix_available;
    pthread_mutex_unlock(&menu_lock);
    return available;
}

int hud_corners_for(int player)
{
    const int slot = player >= 0 && player < MWUI_PLAYER_SLOTS ? player : 0;
    pthread_mutex_lock(&menu_lock);
    const int corners = UI_MenuCommitted.player_hud_corners[slot];
    pthread_mutex_unlock(&menu_lock);
    return corners;
}

int mwui_hud_corners(void)
{
    return hud_corners_for(0);
}

int mwui_show_fps(void)
{
    pthread_mutex_lock(&menu_lock);
    const int enabled = UI_MenuCommitted.show_fps;
    pthread_mutex_unlock(&menu_lock);
    return enabled;
}

int mwui_enable_all_cheats(void)
{
    pthread_mutex_lock(&menu_lock);
    const int enabled = UI_MenuCommitted.enable_all_cheats;
    pthread_mutex_unlock(&menu_lock);
    return enabled;
}

int mwui_enable_all_unlocks(void)
{
    pthread_mutex_lock(&menu_lock);
    const int enabled = UI_MenuCommitted.enable_all_unlocks;
    pthread_mutex_unlock(&menu_lock);
    return enabled;
}

int mwui_brightness(void)
{
    pthread_mutex_lock(&menu_lock);
    const int level = UI_MenuCommitted.brightness;
    pthread_mutex_unlock(&menu_lock);
    return level;
}

int mwui_weapon_models(void)
{
    pthread_mutex_lock(&menu_lock);
    const int mode = UI_MenuCommitted.weapon_models;
    pthread_mutex_unlock(&menu_lock);
    return mode;
}

int use_hd_weapon_models(int player_weapon_class_mode)
{
    const int mode = mwui_weapon_models();
    if (mode == WEAPON_MODELS_HIGH) return 1;
    if (mode == WEAPON_MODELS_LOW) return 0;
    return player_weapon_class_mode == 1;
}

int use_hd_actor_weapon_models(int computer, int player_weapon_class_mode)
{
    if (!computer) return use_hd_weapon_models(player_weapon_class_mode);
    return mwui_weapon_models() == WEAPON_MODELS_HIGH;
}

int mwui_three_player_layout(void)
{
    pthread_mutex_lock(&menu_lock);
    const int layout = UI_MenuCommitted.three_player_layout;
    pthread_mutex_unlock(&menu_lock);
    return layout;
}

int mwui_three_player_centred(void) { return mwui_three_player_layout() == THREE_PLAYER_CENTRE; }

static atomic_int hud_frame_rate = -1;

void hud_frame_rate_sample(int rate)
{
    atomic_store(&hud_frame_rate, rate);
}

int mwui_hud_frame_rate(void)
{
    return mwui_show_fps() ? hud_frame_rate_for(atomic_load(&hud_frame_rate), Dbg_TasPlaying()) : -1;
}

int mwui_enhanced_menus(void)
{
    pthread_mutex_lock(&menu_lock);
    /* Intro frames use the cartridge's render cadence while it drives the sequence. */
    const int on = sequence_context == SEQUENCE_BOOTSTRAP || (!sequence_active() && !is_title_prompt());
    pthread_mutex_unlock(&menu_lock);
    return on;
}

int UI_MenuCursorStylized(void)
{
    pthread_mutex_lock(&menu_lock);
    const int stylized = UI_MenuCommitted.menu_cursor != 0;
    pthread_mutex_unlock(&menu_lock);
    return stylized;
}

int UI_Options_FragTagBug(void)
{
    pthread_mutex_lock(&menu_lock);
    const int enabled = !frag_tag_fix_available || UI_MenuCommitted.frag_tag_bug;
    pthread_mutex_unlock(&menu_lock);
    return enabled;
}

int UI_Options_FlyoverRun(void)
{
    pthread_mutex_lock(&menu_lock);
    const int enabled = UI_MenuCommitted.flyover_run != 0;
    pthread_mutex_unlock(&menu_lock);
    return enabled;
}

int advanced_video_clamp(AdvancedVideoField field, long value)
{
    if (value <= 0) return 0;
    switch (field) {
    case TEXTURE_FILTER:
        return value > FILTER_NEAREST ? FILTER_NEAREST : (int)value;
    case UI_MSAA:
        if (value > 6) return 8;
        if (value > 3) return 4;
        return value > 1 ? 2 : 0;
    case UI_WORLD_SMOOTH:
    case DYNAMIC_LIGHTING:
        return 1;
    case UI_LIGHTING_MODE:
        return value >= UI_LIGHTING_MODES ? UI_LIGHTING_MODES - 1 : (int)value;
    case SHADOW_QUALITY:
        return value >= SHADOW_QUALITIES ? SHADOW_QUALITIES - 1 : (int)value;
    case MWUI_FOV:
        if (value < FOV_MIN) return FOV_MIN;
        if (value > FOV_MAX) return FOV_MAX;
        return FOV_MIN + ((int)value - FOV_MIN + FOV_STEP / 2) / FOV_STEP * FOV_STEP;
    default:
        return 0;
    }
}

int advanced_video_parse(AdvancedVideoField field, const char *text)
{
    if (!text) return 0;
    const char *digit = text;
    if (*digit == '+' || *digit == '-') digit++;
    if (!*digit) return 0;
    for (; *digit; digit++)
        if (*digit < '0' || *digit > '9') return 0;
    return advanced_video_clamp(field, strtol(text, NULL, 10));
}

void settings_video_caps(unsigned available)
{
    pthread_mutex_lock(&menu_lock);
    if (UI_MenuHostBoundLocked()) host_video_caps = available;
    pthread_mutex_unlock(&menu_lock);
}

void settings_video_msaa_caps(unsigned levels)
{
    pthread_mutex_lock(&menu_lock);
    if (host_video_caps & VIDEO_ADVANCED)
        host_video_caps = (host_video_caps & ~VIDEO_MSAA_LEVELS) | (levels & VIDEO_MSAA_LEVELS);
    pthread_mutex_unlock(&menu_lock);
}

unsigned options_video_features(void)
{
    pthread_mutex_lock(&menu_lock);
    const PresentationCaps window = UI_MenuWindowCapsLocked();
    unsigned available = host_video_caps;
    if (!window.unlock_available) available &= ~VIDEO_FRAME_RATE;
    if (!window.vsync_available) available &= ~MWUI_VIDEO_VSYNC;
#ifdef __ANDROID__
    available |= VIDEO_NO_DISPLAY_MODE;
#endif
    pthread_mutex_unlock(&menu_lock);
    return available;
}

void settings_output_topology(const OutputTopology *topology)
{
    pthread_mutex_lock(&menu_lock);
    if (UI_MenuHostBoundLocked()) host_topology = *topology;
    pthread_mutex_unlock(&menu_lock);
}

void options_output_topology(OutputTopology *topology)
{
    pthread_mutex_lock(&menu_lock);
    *topology = host_topology;
    pthread_mutex_unlock(&menu_lock);
}

static MenuRect pause_pointer_view(MenuRect rect, int width, int height, enum PointerRaster raster)
{
    const float fit_width = width < height * DESIGN_ASPECT ? width : height * DESIGN_ASPECT;
    const float fit_height = fit_width / DESIGN_ASPECT;
    const float left = (width - fit_width) * 0.5f;
    const float top = (height - fit_height) * 0.5f;
    pthread_mutex_lock(&menu_lock);
    if (menu_menus == MENU_PAUSE && raster == RASTER_PICTURE) {
        pointer_pause_frame = (MenuRect){(rect.x - left) / fit_width, (rect.y - top) / fit_height,
                                           rect.width / fit_width, rect.height / fit_height};
    } else if (render_menu_context == MENU_PAUSE && menu_menus == MENU_MAIN && raster == RASTER_FRONTEND) {
        /* The tab switches the guest to a frontend raster while the paused
         * output keeps its live VI frame. The renderer says it presented the
         * frontend raster, which cannot locate the pause picture. */
        if (pointer_pause_frame.width > 0) {
            rect = (MenuRect){left + pointer_pause_frame.x * fit_width,
                                top + pointer_pause_frame.y * fit_height,
                                pointer_pause_frame.width * fit_width,
                                pointer_pause_frame.height * fit_height};
        } else {
            rect = (MenuRect){left, top, fit_width, fit_height};
        }
    }
    pthread_mutex_unlock(&menu_lock);
    return rect;
}

static float pointer_zoom = 1.0f;

void UI_PointerZoom(float zoom)
{
    pointer_zoom = zoom > 0 ? zoom : 1.0f;
}

void UI_PointerPakExtend(float extend)
{
    pthread_mutex_lock(&menu_lock);
    pointer_pak_extend = extend > 0.0f ? extend : 0.0f;
    pthread_mutex_unlock(&menu_lock);
}

float UI_PointerPakExtendGet(void)
{
    pthread_mutex_lock(&menu_lock);
    const float extend = pointer_pak_extend;
    pthread_mutex_unlock(&menu_lock);
    return extend;
}

void UI_MenuWidePakExtend(float extend)
{
    pthread_mutex_lock(&menu_lock);
    wide_pak_extend = extend > 0.0f ? extend : 0.0f;
    pthread_mutex_unlock(&menu_lock);
}

float UI_MenuWidePakExtendGet(void)
{
    pthread_mutex_lock(&menu_lock);
    const float extend = wide_pak_extend;
    pthread_mutex_unlock(&menu_lock);
    return extend;
}

float UI_EditionPointerXMargin(void)
{
    const float extend = UI_PointerPakExtendGet();
    return extend > 0.0f ? extend / PAK_FRAME_W : 0.0f;
}

MenuRect UI_PointerZoomed(MenuRect rect, float zoom)
{
    const float cx = rect.x + rect.width * 0.5f, cy = rect.y + rect.height * 0.5f;
    return (MenuRect){cx - (cx - rect.x) * zoom, cy - (cy - rect.y) * zoom, rect.width * zoom, rect.height * zoom};
}

int UI_MenuPakWindowGet(float *width, float *height)
{
    pthread_mutex_lock(&menu_lock);
    const float w = pak_window_w, h = pak_window_h;
    pthread_mutex_unlock(&menu_lock);
    if (!(w > 0.0f) || !(h > 0.0f)) return 0;
    *width = w;
    *height = h;
    return 1;
}

/* A nine rect page (the Controller Pak) fills the whole window, so its pointer view is the window and the window's size is
 * kept for the widget bounds' placement. Any other page clears it. */
static int pak_pointer_view(int width, int height)
{
    pthread_mutex_lock(&menu_lock);
    const MwuiScreen *screen = screen_find(screen_owner);
    const int nine = render_menu_context != 0 && screen && screen->backdrop == BACKDROP_ROCK &&
                     screen->container == SCREEN_CONTAINER_NINE_PAGE;
    pak_window_w = nine ? (float)width : 0.0f;
    pak_window_h = nine ? (float)height : 0.0f;
    pthread_mutex_unlock(&menu_lock);
    return nine;
}

MenuRect UI_EditionPointerView(enum PointerPage page, MenuRect rect, int width, int height,
                                       enum PointerRaster raster)
{
    if (page == POINTER_GAME && pak_pointer_view(width, height)) return (MenuRect){0, 0, width, height};
    if (page == POINTER_GAME && rect.width > 0 && rect.height > 0) {
        rect = pause_pointer_view(rect, width, height, raster);
        /* The zoom is the picture's, set per presented surface. It never reaches the tab pages' stored frame. */
        if (pointer_zoom != 1.0f) rect = UI_PointerZoomed(rect, pointer_zoom);
    }
    return rect;
}

int UI_PointerHit(float x, float y, MenuRect widget, MenuRect clip, float *across)
{
    if (!(x >= widget.x && x < widget.x + widget.width && y >= widget.y && y < widget.y + widget.height &&
          x >= clip.x && x < clip.x + clip.width && y >= clip.y && y < clip.y + clip.height))
        return 0;
    *across = (x - widget.x) / widget.width;
    return 1;
}

enum PointerAction UI_PointerValueClick(float across)
{
    (void)across;
    return POINTER_STEP_RIGHT;
}

/* Feel kept: the level is the nearest whole step to the pointer. The outermost unit of the track at each end counts as
 * the end itself, so a click on the bar's last pixel is 100 percent and one on its first is 0, whatever a drawn pixel
 * does to the fraction. Cartridge quirk erased: the cart only stepped a bar with left and right (A wrapped full to empty), so
 * a click never could jump and never wrapped. */
int UI_PointerSlideLevel(float x, float track_x, float track_w, int max)
{
    enum { END_UNITS = 1 };
    if (max < 1 || !(track_w > 2.0f * END_UNITS)) return 0;
    const float fraction = (x - track_x - END_UNITS) / (track_w - 2.0f * END_UNITS);
    if (!(fraction > 0.0f)) return 0;
    if (fraction >= 1.0f) return max;
    return (int)(fraction * (float)max + 0.5f);
}

int UI_PointerDirection(enum PointerAction action, enum PointerAxis axis)
{
    switch (action) {
    case POINTER_STEP_LEFT: return UI_MENU_LEFT;
    case POINTER_STEP_RIGHT: return MENU_RIGHT;
    case POINTER_STEP_UP: return axis == POINTER_HORIZONTAL ? 0 : MENU_UP;
    case POINTER_STEP_DOWN: return axis == POINTER_HORIZONTAL ? 0 : MENU_DOWN;
    case POINTER_WHEEL_UP: return axis == POINTER_HORIZONTAL ? MENU_RIGHT : MENU_UP;
    case POINTER_WHEEL_DOWN: return axis == POINTER_HORIZONTAL ? UI_MENU_LEFT : MENU_DOWN;
    default: return 0;
    }
}

void UI_PointerDispatch(enum PointerAction action, int hit, int focused, enum PointerAxis axis,
                                PointerFocus focus, PointerRoute route, void *target)
{
    int event;
    if (action == POINTER_BACK) event = MENU_BACK;
    else {
        if (hit < 0 && action == POINTER_CONFIRM && focused >= 0) hit = focused;
        if (hit < 0) return;
        event = UI_PointerDirection(action, axis);
        if (hit != focused && (action == POINTER_HOVER || action == POINTER_CONFIRM ||
                               (event && (axis != POINTER_LIST || focused < 0))))
            focus(hit);
        if (action == POINTER_CONFIRM) event = MENU_CONFIRM;
        if (!event) return;
    }
    route(target, event, 1);
    route(target, event, 0);
}

int UI_EditionPointerStepDelta(enum PointerAction action)
{
    if (action == POINTER_STEP_UP) return 1;
    if (action == POINTER_STEP_DOWN) return -1;
    return 0;
}

void UI_EditionPointerRetargetedLocked(void)
{
    atomic_fetch_add(&input_serial, 1);
}

int UI_EditionKeepsHoverAfterClick(void)
{
    return 1;
}

void UI_MenuContextWithOwner(unsigned flags, int screen, int owner, int root_owner)
{
    pthread_mutex_lock(&menu_lock);
    if (menu_menus != flags || menu_screen_index != screen || screen_owner != owner) {
        UI_MenuInvalidatePointerLocked();
        title_input = TITLE_IDLE;
        atomic_fetch_add(&input_serial, 1);
        if (!screen_find(owner))
            fprintf(stderr, "screens: owner %d is not in the screen registry (shim/screens.h)\n", owner);
    }
    screen_owner = owner;
    // Tabbed options and pause confirmation submenus destroy the pause root's
    // widgets while sharing the game target. Once the player quits back to a
    // frontend screen (such as Scenario Setup or Main Menu), the stale pause
    // root may still sit at entries[0]; clear the pause session so frontend
    // pages and options opened from them render as MENU_MAIN.
    if (flags == MENU_PAUSE) {
        pause_session_active = 1;
        render_menu_context = MENU_PAUSE;
    } else if (flags == MENU_MAIN && is_pause_session_root(root_owner) && is_pause_session_screen(owner) &&
               (pause_session_active || is_pause_session_root(owner))) {
        pause_session_active = 1;
        render_menu_context = MENU_PAUSE;
    } else {
        pause_session_active = 0;
        render_menu_context = flags;
    }
    if (render_menu_context != MENU_PAUSE) pointer_pause_frame = (MenuRect){0};
    /* The Pause Bay (the Tabbed options page, owner 22) stays open under the pages and confirmations drawn over it until
     * the session ends or comes back to its root. */
    if (!pause_session_active || pause_has_role(owner, PAUSE_ROOT) || pause_has_role(owner, PAUSE_UNATTACHED))
        pause_bay_open = 0;
    else if (owner == 22)
        pause_bay_open = 1;
    if (sequence_context == SEQUENCE_BOOTSTRAP) sequence_context = SEQUENCE_INACTIVE;
    menu_menus = flags;
    menu_screen_index = screen;
    pthread_mutex_unlock(&menu_lock);
}

void UI_MenuContext(unsigned flags, int screen)
{
    UI_MenuContextWithOwner(flags, screen, -1, -1);
}

MenuPresentation UI_MenuPresentation(void)
{
    pthread_mutex_lock(&menu_lock);
    const MenuPresentation result = {render_menu_context, screen_owner, 1,
                                         UI_MenuCommitted.remastered_look, match_running, match_level,
                                         game_screen_width, game_screen_height};
    pthread_mutex_unlock(&menu_lock);
    return result;
}

/* The pause panel's zoom (the screen registry's pause_zoom) for the page being drawn, or 1. Only a pause page the registry
 * knows is zoomed, as the interpreter's menu config reads it (its MenuConfig and PauseRootZoom). */
float UI_MenuZoom(void)
{
    const MenuPresentation menu = UI_MenuPresentation();
    if (menu.context != MENU_PAUSE || !menu.enhanced)
        return 1.0f;
    const MwuiScreen *screen = screen_find(menu.owner);
    if (!screen || screen->pause == PAUSE_NONE || !(screen->pause_zoom > 0.0f))
        return 1.0f;
    return screen->pause_zoom;
}

/* A pause page draws one world picture into its door window: that is no split screen panel
 * (R_MarkPanelBeginPlayer skips it), so its span is not written. */
int UI_SpanPanelSkipped(void)
{
    const MenuPresentation menu = UI_MenuPresentation();
    const MwuiScreen *page = screen_find(menu.owner);
    return menu.context == MENU_PAUSE && page && page->pause == PAUSE_PAGE;
}

void UI_MenuGameScreen(int width, int height)
{
    pthread_mutex_lock(&menu_lock);
    game_screen_width = width;
    game_screen_height = height;
    pthread_mutex_unlock(&menu_lock);
}

void UI_MenuMatch(int running, int level)
{
    pthread_mutex_lock(&menu_lock);
    match_running = running != 0;
    match_level = level;
    pthread_mutex_unlock(&menu_lock);
}

int UI_MenuMatchRunning(void)
{
    pthread_mutex_lock(&menu_lock);
    const int running = match_running;
    pthread_mutex_unlock(&menu_lock);
    return running;
}

int UI_MenuPauseRoot(void)
{
    pthread_mutex_lock(&menu_lock);
    const int pause_root = render_menu_context == MENU_PAUSE &&
                           (pause_has_role(screen_owner, PAUSE_ROOT) ||
                            pause_has_role(screen_owner, PAUSE_UNATTACHED));
    pthread_mutex_unlock(&menu_lock);
    return pause_root;
}

int UI_TitleRockBackdrop(void)
{
    pthread_mutex_lock(&menu_lock);
    const MwuiScreen *screen = screen_find(screen_owner);
    const int on = render_menu_context == MENU_MAIN && screen &&
                   screen->backdrop == BACKDROP_ORIGINAL && (screen->needs & NEEDS_BORDER_CROP);
    pthread_mutex_unlock(&menu_lock);
    return on;
}

int UI_MenuSolidBackdrop(void)
{
    pthread_mutex_lock(&menu_lock);
    const MwuiScreen *screen = screen_find(screen_owner);
    const int on = render_menu_context == MENU_MAIN && screen &&
                   screen->backdrop == BACKDROP_ROCK && (screen->needs & NEEDS_SOLID_BACKDROP);
    pthread_mutex_unlock(&menu_lock);
    return on;
}

int UI_MenuInPause(void)
{
    pthread_mutex_lock(&menu_lock);
    const int on = render_menu_context == MENU_PAUSE;
    pthread_mutex_unlock(&menu_lock);
    return on;
}

int UI_MenuRockBackdrop(void)
{
    pthread_mutex_lock(&menu_lock);
    const MwuiScreen *screen = screen_find(screen_owner);
    const int on = render_menu_context != 0 && screen &&
                   screen->backdrop == BACKDROP_ROCK;
    pthread_mutex_unlock(&menu_lock);
    return on;
}

int UI_MenuContainerKind(void)
{
    pthread_mutex_lock(&menu_lock);
    const MwuiScreen *screen = screen_find(screen_owner);
    int kind = render_menu_context != 0 && screen &&
               screen->backdrop == BACKDROP_ROCK
                   ? (int)screen->container
                   : SCREEN_CONTAINER_NONE;
    /* What a pause session opens over the Pause Bay (its Quit and Restart confirmations and the cartridge pages) takes the
     * bay's rails and glass, the Trial Catalog family, instead of a bare rock page with the bay's art loose behind it. */
    if (render_menu_context != 0)
        kind = screen_pause_bay_container(screen, kind, pause_session_active, pause_bay_open);
    pthread_mutex_unlock(&menu_lock);
    return kind;
}

int match_video_mode(int resolution, int human_players, int expansion_pak)
{
    if (!expansion_pak) return 0;
    int mode = (resolution == 2 && human_players >= 2) ? 1 : resolution;
    if (mode < 0) return 0;
    if (mode > 2) return 2;
    return mode;
}

int UI_MenuSuppressTeamWheels(int clock_paused)
{
    return mwui_enhanced_menus() && clock_paused != 0;
}

int UI_EditionRowAt(int mobile, int index)
{
    static const int desktop[] = {ROW_RESUME, UI_ROW_WINDOW, MWUI_ROW_RESOLUTION, UI_ROW_SCALE, ROW_UNLOCK, UI_ROW_CAP, ROW_VSYNC, UI_ROW_QUIT};
    static const int phone[] = {ROW_RESUME, UI_ROW_SCALE, ROW_UNLOCK, UI_ROW_CAP, ROW_VSYNC, UI_ROW_QUIT};
    return mobile ? phone[index] : desktop[index];
}

int UI_EditionRowCount(int mobile)
{
    return mobile ? 6 : 8;
}

int UI_EditionScaleTop(void)
{
    return R_WORLD_SCALE_CHOICES - 1;
}

const char *UI_EditionRowLabel(int row, int quit_armed)
{
    (void)row;
    static char quit_label[48];
    if (quit_armed) {
        snprintf(quit_label, sizeof quit_label, "PRESS %s AGAIN TO QUIT",
                 button_icon_label(input_menu_family(), PROMPT_CONFIRM));
        return quit_label;
    }
    return "QUIT GAME";
}

size_t UI_EditionFooter(char *buf, size_t cap)
{
    const InputFamily fam = input_menu_family();
    return (size_t)snprintf(buf, cap, "\nUP/DOWN SELECT  LEFT/RIGHT CHANGE\n%s OK  %s GO BACK",
                            button_icon_label(fam, PROMPT_CONFIRM),
                            button_icon_label(fam, PROMPT_BACK));
}
