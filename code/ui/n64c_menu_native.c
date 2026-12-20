/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native options screen (n64c_menu_edition.h): the game's own menu pages, the pause session, the
 * title press, the frontend translation and the PC settings the host applies. */
#include "n64c_menu_edition.h"
#include "core/n64c_ranges.h"
#include "n64c_button_icons.h"
#include "n64c_hud.h"
#include "input/n64c_look.h"
#include "n64c_menu_pointer.h"
#include "n64c_pak_part.h"
#include "n64c_screens.h"
#include "debug/n64c_tas.h"
#include "gfx/n64c_world_scale.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

N64cOptions n64c_menu_committed = {.hud_corners = 1, .show_fps = 0, .enhanced_menus = 1, .remastered_look = 1,
                                   .menu_cursor = 1, .ui_smooth = 1, .brightness = N64C_BRIGHTNESS_DEFAULT,
                                   .weapon_models = N64C_WEAPON_MODELS_HIGH,
                                   .three_player_layout = N64C_THREE_PLAYER_CENTRE};
static atomic_int control_scheme = -1;
static atomic_uint input_serial;
static unsigned host_video_caps; /* native video settings the bound host can apply */
static N64cOutputTopology host_topology; /* the monitors, adapters and playback devices the host machine offers */
static int screen_owner = -1;
static unsigned render_menu_context;
static int pause_session_active;
static int pause_bay_open; /* the Pause Bay page is under the page being drawn */
static int match_running; /* the game's session is in play: reported by n64c_menu_match */
static int match_level = -1;
static int game_screen_width, game_screen_height; /* reported by n64c_menu_game_screen */
/* The live pause picture, stored relative to the fitted 4:3 frame. */
static N64cMenuRect pointer_pause_frame;
static float pointer_pak_extend;
static float wide_pak_extend;
static float pak_window_w, pak_window_h; /* the window a nine rect page covers, zero off such a page */
static N64cFrontendTranslation frontend_translate;
static const void *frontend_translation_context;

void n64c_frontend_translation_set(N64cFrontendTranslation translate, const void *context)
{
    frontend_translation_context = context;
    frontend_translate = translate;
}

bool n64c_frontend_translation_available(void)
{
    return frontend_translate != NULL;
}

static bool frontend_translated(int string_id, const char *key, N64cTranslatedString *out)
{
    if (!frontend_translate) return false;
    const char *language = n64c_language_current();
    memset(out, 0, sizeof *out);
    return frontend_translate(frontend_translation_context, language, string_id, key, out) && out->text;
}

const char *n64c_frontend_translation(int string_id)
{
    N64cTranslatedString served;
    return frontend_translated(string_id, NULL, &served) ? served.text : NULL;
}

static char frontend_cart[16];

void n64c_frontend_cart_set(const char *cart)
{
    pthread_mutex_lock(&n64c_menu_lock);
    snprintf(frontend_cart, sizeof frontend_cart, "%s", cart ? cart : "");
    pthread_mutex_unlock(&n64c_menu_lock);
}

int n64c_frontend_mark(int string_id, N64cPromptMark *out)
{
    N64cTranslatedString served;
    if (frontend_translated(string_id, NULL, &served)) {
        if (served.has_mark && out) *out = served.mark;
        return served.has_mark;
    }
    char cart[sizeof frontend_cart];
    pthread_mutex_lock(&n64c_menu_lock);
    memcpy(cart, frontend_cart, sizeof cart);
    pthread_mutex_unlock(&n64c_menu_lock);
    return n64c_prompt_mark_find(n64c_prompt_mark_sets, cart, 0, string_id, out);
}

/* The Expansion Pak screen's "press any button" in the language of the language row. The carts keep the text outside
 * their string table, so the language files hold it under its English words, and the menu font draws it as it stands. */
const char *n64c_frontend_any_button_prompt(void)
{
    static const char english[] = "PRESS ANY BUTTON";
    N64cTranslatedString served;
    return frontend_translated(-1, english, &served) ? served.text : english;
}

/* The scheme the host plays by default. A change is the layout of every player: the look module holds each player's
 * layout from there, the game reads it there, and a player's own choice in Control Options changes only that player. */
void n64c_control_scheme_set(int scheme)
{
    if (atomic_exchange_explicit(&control_scheme, scheme, memory_order_relaxed) == scheme) return;
    for (int player = 0; player < N64C_PLAYERS; ++player) n64c_look_scheme(player, scheme);
}

int n64c_control_scheme(void)
{
    return atomic_load_explicit(&control_scheme, memory_order_relaxed);
}

unsigned n64c_menu_input_serial(void)
{
    return atomic_load(&input_serial);
}
static int pause_has_role(int owner, int role)
{
    const N64cScreen *screen = n64c_screen_find(owner);
    return screen && screen->pause == role;
}

/* The pause menu or one of its confirmations: the screens a pause session starts from. */
static int is_pause_session_root(int owner)
{
    return pause_has_role(owner, N64C_PAUSE_ROOT) || pause_has_role(owner, N64C_PAUSE_CONFIRM);
}

/* Any screen a pause session opens, the archive options pages and the native ones alike. */
static int is_pause_session_screen(int owner)
{
    const N64cScreen *screen = n64c_screen_find(owner);
    return screen && screen->pause != N64C_PAUSE_NONE;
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
    const N64cScreen *screen = n64c_screen_find(screen_owner);
    return n64c_menu_menus == N64C_MENU_MAIN && screen && (screen->needs & N64C_NEEDS_TITLE_PRESS);
}

/* The transition table of the session's sequence (n64c_menu.h): begin and end are the only two events, and a change
 * of active-ness drops the press taken so far and starts a new input window. */
static void sequence_move(int begin)
{
    pthread_mutex_lock(&n64c_menu_lock);
    if (begin && sequence_context == SEQUENCE_BOOTSTRAP) {
        sequence_context = SEQUENCE_BOOT;
    } else if (begin != sequence_active()) {
        sequence_context = begin ? SEQUENCE_ACTIVE : SEQUENCE_INACTIVE;
        title_input = TITLE_IDLE;
        atomic_fetch_add(&input_serial, 1);
    }
    pthread_mutex_unlock(&n64c_menu_lock);
}

void n64c_menu_sequence_begin(void) { sequence_move(1); }
void n64c_menu_sequence_end(void) { sequence_move(0); }

void n64c_menu_boot_start(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    sequence_context = SEQUENCE_BOOT;
    boot_step = -1;
    title_input = TITLE_IDLE;
    atomic_fetch_add(&input_serial, 1);
    pthread_mutex_unlock(&n64c_menu_lock);
}

static int boot_skip(void)
{
    return sequence_context == SEQUENCE_BOOT && n64c_menu_committed.skip_intro;
}

int n64c_menu_boot_skip(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int skip = boot_skip();
    pthread_mutex_unlock(&n64c_menu_lock);
    return skip;
}

static int take_press(void)
{
    const int pending = title_input == TITLE_PENDING;
    if (pending) title_input = TITLE_TAKEN;
    return pending;
}

int n64c_menu_boot_take(int step)
{
    pthread_mutex_lock(&n64c_menu_lock);
    int pending = 0;
    if (sequence_context == SEQUENCE_BOOT) {
        if (boot_step != step) {
            boot_step = step;
            title_input = TITLE_IDLE;
            atomic_fetch_add(&input_serial, 1);
        }
        if (step >= 0) pending = take_press();
    }
    pthread_mutex_unlock(&n64c_menu_lock);
    return pending;
}

int n64c_menu_sequence_pending(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int pending = sequence_context == SEQUENCE_ACTIVE && title_input == TITLE_PENDING;
    pthread_mutex_unlock(&n64c_menu_lock);
    return pending;
}

int n64c_menu_sequence_take(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int pending = sequence_context == SEQUENCE_ACTIVE && take_press();
    pthread_mutex_unlock(&n64c_menu_lock);
    return pending;
}

int n64c_menu_sequence_enter_take(void)
{
    n64c_menu_sequence_begin();
    return n64c_menu_sequence_take();
}

int n64c_menu_title_active(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int active = sequence_active() || is_title_prompt();
    pthread_mutex_unlock(&n64c_menu_lock);
    return active;
}

void n64c_menu_title_press(unsigned serial)
{
    pthread_mutex_lock(&n64c_menu_lock);
    if (serial == atomic_load(&input_serial) && title_input == TITLE_IDLE &&
        (sequence_context == SEQUENCE_ACTIVE ||
         (sequence_context == SEQUENCE_BOOT && boot_step >= 0) ||
         (sequence_context == SEQUENCE_INACTIVE && is_title_prompt()))) title_input = TITLE_PENDING;
    pthread_mutex_unlock(&n64c_menu_lock);
}

int n64c_menu_title_take(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    int pending = 0;
    if (is_title_prompt()) {
        if (boot_skip() && title_input != TITLE_TAKEN) {
            title_input = TITLE_TAKEN;
            pending = 1;
        } else if (sequence_context == SEQUENCE_INACTIVE) {
            pending = take_press();
        }
    }
    pthread_mutex_unlock(&n64c_menu_lock);
    return pending;
}

static atomic_int screen_leaving;

void n64c_menu_screen_leave(int leaving)
{
    if (leaving) {
        atomic_fetch_add(&screen_leaving, 1);
    } else if (atomic_load(&screen_leaving) > 0) {
        atomic_fetch_sub(&screen_leaving, 1);
    }
}

int n64c_menu_focus_tick_audible(void)
{
    return atomic_load(&screen_leaving) == 0;
}

void n64c_menu_ed_default_options(N64cOptions *o)
{
    o->hud_corners = 1;
    for (int p = 0; p < N64C_PLAYER_SLOTS; ++p) {
        o->player_fov[p] = N64C_FOV_ORIGINAL;
        o->player_hud_corners[p] = 1;
    }
    o->show_fps = 0;
    o->enhanced_menus = 1;
    o->remastered_look = 1;
    o->menu_cursor = 1;
    o->ui_smooth = 1;
    o->brightness = N64C_BRIGHTNESS_DEFAULT;
    o->weapon_models = N64C_WEAPON_MODELS_HIGH;
    o->advanced_video.value[N64C_DYNAMIC_LIGHTING] = 1;
    o->advanced_video.value[N64C_LIGHTING_MODE] = N64C_LIGHTING_HYBRID;
    o->advanced_video.value[N64C_SHADOW_QUALITY] = N64C_SHADOW_QUALITY_OFF;
    o->three_player_layout = N64C_THREE_PLAYER_CENTRE;
    o->base_version = n64c_base_version_running();
}

void n64c_menu_ed_unbound_locked(void)
{
    host_video_caps = 0;
    memset(&host_topology, 0, sizeof host_topology);
}

void n64c_menu_ed_configure_locked(void)
{
    if (n64c_menu_menus) atomic_fetch_add(&input_serial, 1);
    title_input = TITLE_IDLE;
    screen_owner = -1;
    render_menu_context = 0;
    pause_session_active = 0;
    pause_bay_open = 0;
    pointer_pause_frame = (N64cMenuRect){0};
    pointer_pak_extend = 0.0f;
    wide_pak_extend = 0.0f;
    pak_window_w = pak_window_h = 0.0f;
}

int n64c_menu_ed_ask_defers_all(unsigned *what, unsigned *todo)
{
    *todo |= *what & N64C_DO_QUIT;
    *what &= ~(unsigned)N64C_DO_QUIT;
    return !*what;
}

static int frag_tag_fix_available = 1;
static int censored_models_capability = N64C_CENSORED_HIDDEN;

void n64c_censored_models_set(int capability)
{
    pthread_mutex_lock(&n64c_menu_lock);
    censored_models_capability = capability;
    pthread_mutex_unlock(&n64c_menu_lock);
}

int n64c_censored_models_capability(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int capability = censored_models_capability;
    pthread_mutex_unlock(&n64c_menu_lock);
    return capability;
}

int n64c_censored_models_active(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int active = censored_models_capability == N64C_CENSORED_BASE ||
        (censored_models_capability == N64C_CENSORED_AVAILABLE && n64c_menu_committed.censored_models);
    pthread_mutex_unlock(&n64c_menu_lock);
    return active;
}

static char language_codes[N64C_LANGUAGES_MAX][N64C_LANGUAGE_CODE];
static char language_text[N64C_LANGUAGES_MAX][N64C_LANGUAGE_NAME];
const char *n64c_language_labels[N64C_LANGUAGES_MAX + 1];
static size_t language_total;

void n64c_languages_set(const char *const *codes, const char *const *names, size_t count)
{
    pthread_mutex_lock(&n64c_menu_lock);
    if (count > N64C_LANGUAGES_MAX) count = N64C_LANGUAGES_MAX;
    for (size_t i = 0; i < count; ++i) {
        snprintf(language_codes[i], sizeof language_codes[i], "%s", codes[i]);
        snprintf(language_text[i], sizeof language_text[i], "%s", names && names[i] ? names[i] : codes[i]);
        n64c_language_labels[i] = language_text[i];
    }
    n64c_language_labels[count] = NULL;
    language_total = count;
    pthread_mutex_unlock(&n64c_menu_lock);
}

size_t n64c_language_count(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const size_t count = language_total;
    pthread_mutex_unlock(&n64c_menu_lock);
    return count;
}

const char *n64c_language_code(int index)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const char *code = index >= 0 && (size_t)index < language_total ? language_codes[index] : NULL;
    pthread_mutex_unlock(&n64c_menu_lock);
    return code;
}

int n64c_language_index(const char *code)
{
    pthread_mutex_lock(&n64c_menu_lock);
    int found = -1, english = 0;
    for (size_t i = 0; i < language_total; ++i) {
        if (code && !strcmp(code, language_codes[i])) found = (int)i;
        if (!strcmp("en", language_codes[i])) english = (int)i;
    }
    pthread_mutex_unlock(&n64c_menu_lock);
    return found >= 0 ? found : english;
}

const char *n64c_language_current(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int index = n64c_menu_committed.language;
    const char *code = index >= 0 && (size_t)index < language_total ? language_codes[index] : "en";
    pthread_mutex_unlock(&n64c_menu_lock);
    return code;
}

static char base_version_ids[N64C_BASE_VERSIONS_MAX][16];
static char base_version_text[N64C_BASE_VERSIONS_MAX][24];
const char *n64c_base_version_labels[N64C_BASE_VERSIONS_MAX + 1];
static size_t base_version_total;
static int base_version_started;

void n64c_base_versions_set(const char *const *ids, const char *const *labels, size_t count, size_t running)
{
    pthread_mutex_lock(&n64c_menu_lock);
    if (count > N64C_BASE_VERSIONS_MAX) count = N64C_BASE_VERSIONS_MAX;
    for (size_t i = 0; i < count; ++i) {
        snprintf(base_version_ids[i], sizeof base_version_ids[i], "%s", ids[i]);
        snprintf(base_version_text[i], sizeof base_version_text[i], "%s", labels[i]);
        n64c_base_version_labels[i] = base_version_text[i];
    }
    n64c_base_version_labels[count] = NULL;
    base_version_total = count;
    base_version_started = running < count ? (int)running : 0;
    pthread_mutex_unlock(&n64c_menu_lock);
}

size_t n64c_base_version_count(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const size_t count = base_version_total;
    pthread_mutex_unlock(&n64c_menu_lock);
    return count;
}

const char *n64c_base_version_id(int index)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const char *id = index >= 0 && (size_t)index < base_version_total ? base_version_ids[index] : NULL;
    pthread_mutex_unlock(&n64c_menu_lock);
    return id;
}

int n64c_base_version_running(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int running = base_version_started;
    pthread_mutex_unlock(&n64c_menu_lock);
    return running;
}

int n64c_base_version_index(const char *id)
{
    pthread_mutex_lock(&n64c_menu_lock);
    int found = base_version_started;
    for (size_t i = 0; id && id[0] && i < base_version_total; ++i)
        if (!strcmp(id, base_version_ids[i])) found = (int)i;
    pthread_mutex_unlock(&n64c_menu_lock);
    return found;
}

void n64c_frag_tag_fix_set(int available)
{
    pthread_mutex_lock(&n64c_menu_lock);
    frag_tag_fix_available = available != 0;
    pthread_mutex_unlock(&n64c_menu_lock);
}

int n64c_frag_tag_fix_available(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int available = frag_tag_fix_available;
    pthread_mutex_unlock(&n64c_menu_lock);
    return available;
}

int n64c_hud_corners_for(int player)
{
    const int slot = player >= 0 && player < N64C_PLAYER_SLOTS ? player : 0;
    pthread_mutex_lock(&n64c_menu_lock);
    const int corners = n64c_menu_committed.player_hud_corners[slot];
    pthread_mutex_unlock(&n64c_menu_lock);
    return corners;
}

int n64c_hud_corners(void)
{
    return n64c_hud_corners_for(0);
}

int n64c_show_fps(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int enabled = n64c_menu_committed.show_fps;
    pthread_mutex_unlock(&n64c_menu_lock);
    return enabled;
}

int n64c_enable_all_cheats(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int enabled = n64c_menu_committed.enable_all_cheats;
    pthread_mutex_unlock(&n64c_menu_lock);
    return enabled;
}

int n64c_enable_all_unlocks(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int enabled = n64c_menu_committed.enable_all_unlocks;
    pthread_mutex_unlock(&n64c_menu_lock);
    return enabled;
}

int n64c_brightness(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int level = n64c_menu_committed.brightness;
    pthread_mutex_unlock(&n64c_menu_lock);
    return level;
}

int n64c_weapon_models(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int mode = n64c_menu_committed.weapon_models;
    pthread_mutex_unlock(&n64c_menu_lock);
    return mode;
}

int n64c_use_hd_weapon_models(int player_weapon_class_mode)
{
    const int mode = n64c_weapon_models();
    if (mode == N64C_WEAPON_MODELS_HIGH) return 1;
    if (mode == N64C_WEAPON_MODELS_LOW) return 0;
    return player_weapon_class_mode == 1;
}

int n64c_three_player_layout(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int layout = n64c_menu_committed.three_player_layout;
    pthread_mutex_unlock(&n64c_menu_lock);
    return layout;
}

int n64c_three_player_centred(void) { return n64c_three_player_layout() == N64C_THREE_PLAYER_CENTRE; }

static atomic_int hud_frame_rate = -1;

void n64c_hud_frame_rate_sample(int rate)
{
    atomic_store(&hud_frame_rate, rate);
}

int n64c_hud_frame_rate(void)
{
    return n64c_show_fps() ? n64c_hud_frame_rate_for(atomic_load(&hud_frame_rate), n64c_tas_playing()) : -1;
}

int n64c_enhanced_menus(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    /* Intro frames use the cartridge's render cadence while it drives the sequence. */
    const int on = sequence_context == SEQUENCE_BOOTSTRAP || (!sequence_active() && !is_title_prompt());
    pthread_mutex_unlock(&n64c_menu_lock);
    return on;
}

int n64c_menu_cursor_stylized(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int stylized = n64c_menu_committed.menu_cursor != 0;
    pthread_mutex_unlock(&n64c_menu_lock);
    return stylized;
}

int NativeOptions_FragTagBug(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int enabled = !frag_tag_fix_available || n64c_menu_committed.frag_tag_bug;
    pthread_mutex_unlock(&n64c_menu_lock);
    return enabled;
}

int NativeOptions_FlyoverRun(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int enabled = n64c_menu_committed.flyover_run != 0;
    pthread_mutex_unlock(&n64c_menu_lock);
    return enabled;
}

int n64c_advanced_video_clamp(N64cAdvancedVideoField field, long value)
{
    if (value <= 0) return 0;
    switch (field) {
    case N64C_TEXTURE_FILTER:
        return value > N64C_FILTER_NEAREST ? N64C_FILTER_NEAREST : (int)value;
    case N64C_MSAA:
        if (value > 6) return 8;
        if (value > 3) return 4;
        return value > 1 ? 2 : 0;
    case N64C_WORLD_SMOOTH:
    case N64C_DYNAMIC_LIGHTING:
        return 1;
    case N64C_LIGHTING_MODE:
        return value >= N64C_LIGHTING_MODES ? N64C_LIGHTING_MODES - 1 : (int)value;
    case N64C_SHADOW_QUALITY:
        return value >= N64C_SHADOW_QUALITIES ? N64C_SHADOW_QUALITIES - 1 : (int)value;
    case N64C_FOV:
        if (value < N64C_FOV_MIN) return N64C_FOV_MIN;
        if (value > N64C_FOV_MAX) return N64C_FOV_MAX;
        return N64C_FOV_MIN + ((int)value - N64C_FOV_MIN + N64C_FOV_STEP / 2) / N64C_FOV_STEP * N64C_FOV_STEP;
    default:
        return 0;
    }
}

int n64c_advanced_video_parse(N64cAdvancedVideoField field, const char *text)
{
    if (!text) return 0;
    const char *digit = text;
    if (*digit == '+' || *digit == '-') digit++;
    if (!*digit) return 0;
    for (; *digit; digit++)
        if (*digit < '0' || *digit > '9') return 0;
    return n64c_advanced_video_clamp(field, strtol(text, NULL, 10));
}

void n64c_settings_video_caps(unsigned available)
{
    pthread_mutex_lock(&n64c_menu_lock);
    if (n64c_menu_host_bound_locked()) host_video_caps = available;
    pthread_mutex_unlock(&n64c_menu_lock);
}

void n64c_settings_video_msaa_caps(unsigned levels)
{
    pthread_mutex_lock(&n64c_menu_lock);
    if (host_video_caps & N64C_VIDEO_ADVANCED)
        host_video_caps = (host_video_caps & ~N64C_VIDEO_MSAA_LEVELS) | (levels & N64C_VIDEO_MSAA_LEVELS);
    pthread_mutex_unlock(&n64c_menu_lock);
}

unsigned n64c_options_video_features(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const N64cPresentationCaps window = n64c_menu_window_caps_locked();
    unsigned available = host_video_caps;
    if (!window.unlock_available) available &= ~N64C_VIDEO_FRAME_RATE;
    if (!window.vsync_available) available &= ~N64C_VIDEO_VSYNC;
#ifdef __ANDROID__
    available |= N64C_VIDEO_NO_DISPLAY_MODE;
#endif
    pthread_mutex_unlock(&n64c_menu_lock);
    return available;
}

void n64c_settings_output_topology(const N64cOutputTopology *topology)
{
    pthread_mutex_lock(&n64c_menu_lock);
    if (n64c_menu_host_bound_locked()) host_topology = *topology;
    pthread_mutex_unlock(&n64c_menu_lock);
}

void n64c_options_output_topology(N64cOutputTopology *topology)
{
    pthread_mutex_lock(&n64c_menu_lock);
    *topology = host_topology;
    pthread_mutex_unlock(&n64c_menu_lock);
}

static N64cMenuRect pause_pointer_view(N64cMenuRect rect, int width, int height, enum N64cPointerRaster raster)
{
    const float fit_width = width < height * N64C_DESIGN_ASPECT ? width : height * N64C_DESIGN_ASPECT;
    const float fit_height = fit_width / N64C_DESIGN_ASPECT;
    const float left = (width - fit_width) * 0.5f;
    const float top = (height - fit_height) * 0.5f;
    pthread_mutex_lock(&n64c_menu_lock);
    if (n64c_menu_menus == N64C_MENU_PAUSE && raster == N64C_RASTER_PICTURE) {
        pointer_pause_frame = (N64cMenuRect){(rect.x - left) / fit_width, (rect.y - top) / fit_height,
                                           rect.width / fit_width, rect.height / fit_height};
    } else if (render_menu_context == N64C_MENU_PAUSE && n64c_menu_menus == N64C_MENU_MAIN && raster == N64C_RASTER_FRONTEND) {
        /* The tab switches the guest to a frontend raster while the paused
         * output keeps its live VI frame. The renderer says it presented the
         * frontend raster, which cannot locate the pause picture. */
        if (pointer_pause_frame.width > 0) {
            rect = (N64cMenuRect){left + pointer_pause_frame.x * fit_width,
                                top + pointer_pause_frame.y * fit_height,
                                pointer_pause_frame.width * fit_width,
                                pointer_pause_frame.height * fit_height};
        } else {
            rect = (N64cMenuRect){left, top, fit_width, fit_height};
        }
    }
    pthread_mutex_unlock(&n64c_menu_lock);
    return rect;
}

static float pointer_zoom = 1.0f;

void n64c_menu_pointer_zoom(float zoom)
{
    pointer_zoom = zoom > 0 ? zoom : 1.0f;
}

void n64c_menu_pointer_pak_extend(float extend)
{
    pthread_mutex_lock(&n64c_menu_lock);
    pointer_pak_extend = extend > 0.0f ? extend : 0.0f;
    pthread_mutex_unlock(&n64c_menu_lock);
}

float n64c_menu_pointer_pak_extend_get(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const float extend = pointer_pak_extend;
    pthread_mutex_unlock(&n64c_menu_lock);
    return extend;
}

void n64c_menu_wide_pak_extend(float extend)
{
    pthread_mutex_lock(&n64c_menu_lock);
    wide_pak_extend = extend > 0.0f ? extend : 0.0f;
    pthread_mutex_unlock(&n64c_menu_lock);
}

float n64c_menu_wide_pak_extend_get(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const float extend = wide_pak_extend;
    pthread_mutex_unlock(&n64c_menu_lock);
    return extend;
}

float n64c_menu_ed_pointer_x_margin(void)
{
    const float extend = n64c_menu_pointer_pak_extend_get();
    return extend > 0.0f ? extend / N64C_PAK_FRAME_W : 0.0f;
}

N64cMenuRect n64c_menu_pointer_zoomed(N64cMenuRect rect, float zoom)
{
    const float cx = rect.x + rect.width * 0.5f, cy = rect.y + rect.height * 0.5f;
    return (N64cMenuRect){cx - (cx - rect.x) * zoom, cy - (cy - rect.y) * zoom, rect.width * zoom, rect.height * zoom};
}

int n64c_menu_pak_window_get(float *width, float *height)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const float w = pak_window_w, h = pak_window_h;
    pthread_mutex_unlock(&n64c_menu_lock);
    if (!(w > 0.0f) || !(h > 0.0f)) return 0;
    *width = w;
    *height = h;
    return 1;
}

/* A nine rect page (the Controller Pak) fills the whole window, so its pointer view is the window and the window's size is
 * kept for the widget bounds' placement. Any other page clears it. */
static int pak_pointer_view(int width, int height)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const N64cScreen *screen = n64c_screen_find(screen_owner);
    const int nine = render_menu_context != 0 && screen && screen->backdrop == N64C_BACKDROP_ROCK &&
                     screen->container == N64C_SCREEN_CONTAINER_NINE_PAGE;
    pak_window_w = nine ? (float)width : 0.0f;
    pak_window_h = nine ? (float)height : 0.0f;
    pthread_mutex_unlock(&n64c_menu_lock);
    return nine;
}

N64cMenuRect n64c_menu_ed_pointer_view(enum N64cPointerPage page, N64cMenuRect rect, int width, int height,
                                       enum N64cPointerRaster raster)
{
    if (page == N64C_POINTER_GAME && pak_pointer_view(width, height)) return (N64cMenuRect){0, 0, width, height};
    if (page == N64C_POINTER_GAME && rect.width > 0 && rect.height > 0) {
        rect = pause_pointer_view(rect, width, height, raster);
        /* The zoom is the picture's, set per presented surface. It never reaches the tab pages' stored frame. */
        if (pointer_zoom != 1.0f) rect = n64c_menu_pointer_zoomed(rect, pointer_zoom);
    }
    return rect;
}

int n64c_menu_pointer_hit(float x, float y, N64cMenuRect widget, N64cMenuRect clip, float *across)
{
    if (!(x >= widget.x && x < widget.x + widget.width && y >= widget.y && y < widget.y + widget.height &&
          x >= clip.x && x < clip.x + clip.width && y >= clip.y && y < clip.y + clip.height))
        return 0;
    *across = (x - widget.x) / widget.width;
    return 1;
}

enum N64cPointerAction n64c_menu_pointer_value_click(float across)
{
    (void)across;
    return N64C_POINTER_STEP_RIGHT;
}

/* Feel kept: the level is the nearest whole step to the pointer. The outermost unit of the track at each end counts as
 * the end itself, so a click on the bar's last pixel is 100 percent and one on its first is 0, whatever a drawn pixel
 * does to the fraction. N64 quirk erased: the cart only stepped a bar with left and right (A wrapped full to empty), so
 * a click never could jump and never wrapped. */
int n64c_menu_pointer_slide_level(float x, float track_x, float track_w, int max)
{
    enum { END_UNITS = 1 };
    if (max < 1 || !(track_w > 2.0f * END_UNITS)) return 0;
    const float fraction = (x - track_x - END_UNITS) / (track_w - 2.0f * END_UNITS);
    if (!(fraction > 0.0f)) return 0;
    if (fraction >= 1.0f) return max;
    return (int)(fraction * (float)max + 0.5f);
}

int n64c_menu_pointer_direction(enum N64cPointerAction action, enum N64cPointerAxis axis)
{
    switch (action) {
    case N64C_POINTER_STEP_LEFT: return N64C_MENU_LEFT;
    case N64C_POINTER_STEP_RIGHT: return N64C_MENU_RIGHT;
    case N64C_POINTER_STEP_UP: return axis == N64C_POINTER_HORIZONTAL ? 0 : N64C_MENU_UP;
    case N64C_POINTER_STEP_DOWN: return axis == N64C_POINTER_HORIZONTAL ? 0 : N64C_MENU_DOWN;
    case N64C_POINTER_WHEEL_UP: return axis == N64C_POINTER_HORIZONTAL ? N64C_MENU_RIGHT : N64C_MENU_UP;
    case N64C_POINTER_WHEEL_DOWN: return axis == N64C_POINTER_HORIZONTAL ? N64C_MENU_LEFT : N64C_MENU_DOWN;
    default: return 0;
    }
}

void n64c_menu_pointer_dispatch(enum N64cPointerAction action, int hit, int focused, enum N64cPointerAxis axis,
                                N64cPointerFocus focus, N64cPointerRoute route, void *target)
{
    int event;
    if (action == N64C_POINTER_BACK) event = N64C_MENU_BACK;
    else {
        if (hit < 0 && action == N64C_POINTER_CONFIRM && focused >= 0) hit = focused;
        if (hit < 0) return;
        event = n64c_menu_pointer_direction(action, axis);
        if (hit != focused && (action == N64C_POINTER_HOVER || action == N64C_POINTER_CONFIRM ||
                               (event && (axis != N64C_POINTER_LIST || focused < 0))))
            focus(hit);
        if (action == N64C_POINTER_CONFIRM) event = N64C_MENU_CONFIRM;
        if (!event) return;
    }
    route(target, event, 1);
    route(target, event, 0);
}

int n64c_menu_ed_pointer_step_delta(enum N64cPointerAction action)
{
    if (action == N64C_POINTER_STEP_UP) return 1;
    if (action == N64C_POINTER_STEP_DOWN) return -1;
    return 0;
}

void n64c_menu_ed_pointer_retargeted_locked(void)
{
    atomic_fetch_add(&input_serial, 1);
}

int n64c_menu_ed_keeps_hover_after_click(void)
{
    return 1;
}

void n64c_menu_context_with_owner(unsigned flags, int screen, int owner, int root_owner)
{
    pthread_mutex_lock(&n64c_menu_lock);
    if (n64c_menu_menus != flags || n64c_menu_screen_index != screen || screen_owner != owner) {
        n64c_menu_invalidate_pointer_locked();
        title_input = TITLE_IDLE;
        atomic_fetch_add(&input_serial, 1);
        if (!n64c_screen_find(owner))
            fprintf(stderr, "screens: owner %d is not in the screen registry (shim/n64c_screens.h)\n", owner);
    }
    screen_owner = owner;
    // Tabbed options and pause confirmation submenus destroy the pause root's
    // widgets while sharing the game target. Once the player quits back to a
    // frontend screen (such as Scenario Setup or Main Menu), the stale pause
    // root may still sit at entries[0]; clear the pause session so frontend
    // pages and options opened from them render as N64C_MENU_MAIN.
    if (flags == N64C_MENU_PAUSE) {
        pause_session_active = 1;
        render_menu_context = N64C_MENU_PAUSE;
    } else if (flags == N64C_MENU_MAIN && is_pause_session_root(root_owner) && is_pause_session_screen(owner) &&
               (pause_session_active || is_pause_session_root(owner))) {
        pause_session_active = 1;
        render_menu_context = N64C_MENU_PAUSE;
    } else {
        pause_session_active = 0;
        render_menu_context = flags;
    }
    if (render_menu_context != N64C_MENU_PAUSE) pointer_pause_frame = (N64cMenuRect){0};
    /* The Pause Bay (the Tabbed options page, owner 22) stays open under the pages and confirmations drawn over it until
     * the session ends or comes back to its root. */
    if (!pause_session_active || pause_has_role(owner, N64C_PAUSE_ROOT) || pause_has_role(owner, N64C_PAUSE_UNATTACHED))
        pause_bay_open = 0;
    else if (owner == 22)
        pause_bay_open = 1;
    if (sequence_context == SEQUENCE_BOOTSTRAP) sequence_context = SEQUENCE_INACTIVE;
    n64c_menu_menus = flags;
    n64c_menu_screen_index = screen;
    pthread_mutex_unlock(&n64c_menu_lock);
}

void n64c_menu_context(unsigned flags, int screen)
{
    n64c_menu_context_with_owner(flags, screen, -1, -1);
}

N64cMenuPresentation n64c_menu_presentation(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const N64cMenuPresentation result = {render_menu_context, screen_owner, 1,
                                         n64c_menu_committed.remastered_look, match_running, match_level,
                                         game_screen_width, game_screen_height};
    pthread_mutex_unlock(&n64c_menu_lock);
    return result;
}

/* The pause panel's zoom (the screen registry's pause_zoom) for the page being drawn, or 1. Only a pause page the registry
 * knows is zoomed, as the interpreter's menu config reads it (its MenuConfig and PauseRootZoom). */
float n64c_native_menu_zoom(void)
{
    const N64cMenuPresentation menu = n64c_menu_presentation();
    if (menu.context != N64C_MENU_PAUSE || !menu.enhanced)
        return 1.0f;
    const N64cScreen *screen = n64c_screen_find(menu.owner);
    if (!screen || screen->pause == N64C_PAUSE_NONE || !(screen->pause_zoom > 0.0f))
        return 1.0f;
    return screen->pause_zoom;
}

/* A pause page draws one world picture into its door window: that is no split screen panel
 * (n64c_native_panel_begin_player skips it), so its span is not written. */
int n64c_native_span_panel_skipped(void)
{
    const N64cMenuPresentation menu = n64c_menu_presentation();
    const N64cScreen *page = n64c_screen_find(menu.owner);
    return menu.context == N64C_MENU_PAUSE && page && page->pause == N64C_PAUSE_PAGE;
}

void n64c_menu_game_screen(int width, int height)
{
    pthread_mutex_lock(&n64c_menu_lock);
    game_screen_width = width;
    game_screen_height = height;
    pthread_mutex_unlock(&n64c_menu_lock);
}

void n64c_menu_match(int running, int level)
{
    pthread_mutex_lock(&n64c_menu_lock);
    match_running = running != 0;
    match_level = level;
    pthread_mutex_unlock(&n64c_menu_lock);
}

int n64c_menu_match_running(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int running = match_running;
    pthread_mutex_unlock(&n64c_menu_lock);
    return running;
}

int n64c_menu_pause_root(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int pause_root = render_menu_context == N64C_MENU_PAUSE &&
                           (pause_has_role(screen_owner, N64C_PAUSE_ROOT) ||
                            pause_has_role(screen_owner, N64C_PAUSE_UNATTACHED));
    pthread_mutex_unlock(&n64c_menu_lock);
    return pause_root;
}

int n64c_menu_title_rock_backdrop(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const N64cScreen *screen = n64c_screen_find(screen_owner);
    const int on = render_menu_context == N64C_MENU_MAIN && screen &&
                   screen->backdrop == N64C_BACKDROP_ORIGINAL && (screen->needs & N64C_NEEDS_BORDER_CROP);
    pthread_mutex_unlock(&n64c_menu_lock);
    return on;
}

int n64c_menu_solid_backdrop(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const N64cScreen *screen = n64c_screen_find(screen_owner);
    const int on = render_menu_context == N64C_MENU_MAIN && screen &&
                   screen->backdrop == N64C_BACKDROP_ROCK && (screen->needs & N64C_NEEDS_SOLID_BACKDROP);
    pthread_mutex_unlock(&n64c_menu_lock);
    return on;
}

int n64c_menu_in_pause(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const int on = render_menu_context == N64C_MENU_PAUSE;
    pthread_mutex_unlock(&n64c_menu_lock);
    return on;
}

int n64c_menu_rock_backdrop(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const N64cScreen *screen = n64c_screen_find(screen_owner);
    const int on = render_menu_context != 0 && screen &&
                   screen->backdrop == N64C_BACKDROP_ROCK;
    pthread_mutex_unlock(&n64c_menu_lock);
    return on;
}

int n64c_menu_container_kind(void)
{
    pthread_mutex_lock(&n64c_menu_lock);
    const N64cScreen *screen = n64c_screen_find(screen_owner);
    int kind = render_menu_context != 0 && screen &&
               screen->backdrop == N64C_BACKDROP_ROCK
                   ? (int)screen->container
                   : N64C_SCREEN_CONTAINER_NONE;
    /* What a pause session opens over the Pause Bay (its Quit and Restart confirmations and the cartridge pages) takes the
     * bay's rails and glass, the Trial Catalog family, instead of a bare rock page with the bay's art loose behind it. */
    if (render_menu_context != 0)
        kind = n64c_screen_pause_bay_container(screen, kind, pause_session_active, pause_bay_open);
    pthread_mutex_unlock(&n64c_menu_lock);
    return kind;
}

int n64c_match_video_mode(int resolution, int human_players, int expansion_pak)
{
    if (!expansion_pak) return 0;
    int mode = (resolution == 2 && human_players >= 2) ? 1 : resolution;
    if (mode < 0) return 0;
    if (mode > 2) return 2;
    return mode;
}

int n64c_menu_suppress_team_wheels(int clock_paused)
{
    return n64c_enhanced_menus() && clock_paused != 0;
}

int n64c_menu_ed_row_at(int mobile, int index)
{
    static const int desktop[] = {N64C_ROW_RESUME, N64C_ROW_WINDOW, N64C_ROW_RESOLUTION, N64C_ROW_SCALE, N64C_ROW_UNLOCK, N64C_ROW_CAP, N64C_ROW_VSYNC, N64C_ROW_QUIT};
    static const int phone[] = {N64C_ROW_RESUME, N64C_ROW_SCALE, N64C_ROW_UNLOCK, N64C_ROW_CAP, N64C_ROW_VSYNC, N64C_ROW_QUIT};
    return mobile ? phone[index] : desktop[index];
}

int n64c_menu_ed_row_count(int mobile)
{
    return mobile ? 6 : 8;
}

int n64c_menu_ed_scale_top(void)
{
    return N64C_WORLD_SCALE_CHOICES - 1;
}

const char *n64c_menu_ed_row_label(int row, int quit_armed)
{
    (void)row;
    static char quit_label[48];
    if (quit_armed) {
        snprintf(quit_label, sizeof quit_label, "PRESS %s AGAIN TO QUIT",
                 n64c_button_icon_label(n64c_input_menu_family(), N64C_PROMPT_CONFIRM));
        return quit_label;
    }
    return "QUIT GAME";
}

size_t n64c_menu_ed_footer(char *buf, size_t cap)
{
    const N64cInputFamily fam = n64c_input_menu_family();
    return (size_t)snprintf(buf, cap, "\nUP/DOWN SELECT  LEFT/RIGHT CHANGE\n%s OK  %s GO BACK",
                            n64c_button_icon_label(fam, N64C_PROMPT_CONFIRM),
                            n64c_button_icon_label(fam, N64C_PROMPT_BACK));
}
