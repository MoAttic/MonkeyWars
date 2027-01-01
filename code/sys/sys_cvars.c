/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_cvars.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "audio/s_mixer.h"
#include "motech/audio_options.h"
#include "motech/session.h"
#include "motech/status.h"
#include "net/net_match.h"
#include "qcommon/com_opaque.h"
#include "qcommon/com_seat.h"

static_assert(SYS_NET_NAME_MAX < MOTECH_SESSION_NAME_BYTES, "a session carries every accepted player name");
static_assert(SYS_NET_PEERS_MAX == NET_PEERS_MAX, "a match holds every accepted peer limit");
static_assert(COM_SEAT_LOCAL_MAX == 8, "every local player has an in_pak row");
static_assert(SYS_NET_PLAYERS_MAX == NET_PLAYERS_MAX, "a match holds every accepted player limit");

/** How a cvar value is checked before it is stored. */
typedef enum SysCvarKind {
    SYS_KIND_ANY,
    SYS_KIND_TOGGLE,
    SYS_KIND_RANGE,
    SYS_KIND_CHOICE,
    SYS_KIND_HARDWARE,
    SYS_KIND_LANGUAGE,
    SYS_KIND_BASE_VERSION,
    SYS_KIND_MOD_NAME,
    SYS_KIND_FPS_CAP,
    SYS_KIND_PLAYER_NAME
} SysCvarKind;

/** One row of the cvar table: the name, the default and the check its value passes. */
typedef struct SysCvarRow {
    const char *name;
    const char *def;
    uint32_t flags;
    SysCvarKind kind;
    long min;
    long max;
    const char *const *choices;
} SysCvarRow;

static const char *const renderer_choices[] = {"auto", "opengl", "vulkan", "software", nullptr};
static const char *const speaker_choices[] = {"auto", "headphones", "stereo", "surround51", "surround71", nullptr};
static const char *const latency_choices[] = {"low", "balanced", "safe", nullptr};
static const char *const scope_choices[] = {"lan", "direct", nullptr};
/* The lines the picture is rendered at, 0 for the window's own size. */
static const char *const render_lines_choices[] = {"0", "240", "480", "720", "1080", nullptr};
/* The antialiasing method: 0 off, a pass over the drawn picture, or samples of each pixel in one of two ways. */
static const char *const aa_method_choices[] = {"0", "fxaa", "msaa", "ssaa", nullptr};
/* The samples of each pixel under the last two methods, 0 for none. */
static const char *const aa_level_choices[] = {"0", "2", "4", "8", nullptr};

#define TOGGLE(name, def) {name, def, MOTECH_CVAR_ARCHIVE, SYS_KIND_TOGGLE, 0, 1, nullptr}
#define RANGE(name, def, lo, hi) {name, def, MOTECH_CVAR_ARCHIVE, SYS_KIND_RANGE, lo, hi, nullptr}
/* A setting of one run, never saved: off again at the next start. */
#define SESSION_RANGE(name, hi) {name, "0", 0, SYS_KIND_RANGE, 0, hi, nullptr}
#define CHOICE(name, def, list) {name, def, MOTECH_CVAR_ARCHIVE, SYS_KIND_CHOICE, 0, 0, list}

/* The picture that a new player starts with. VideoCore IV draws no dynamic lights, and the three point filter costs it eight
 * times the shader cycles of the bilinear one for each pixel, so the Tiny target starts without either. */
#ifdef RAGE_TINY
#define START_LEVEL_LIGHTS "0"
#define START_TEXTURE_FILTER "1"
#else
#define START_LEVEL_LIGHTS "1"
#define START_TEXTURE_FILTER "0"
#endif

/* The table lists every setting the options pages and config.cfg name. Registration runs before config.cfg loads, so a
 * missing cvar after that point is a defect that is named, never defaulted. */
static const SysCvarRow table[] = {
    /* 0 by 0 is the automatic window size (Sys_WindowAutoSize). */
    RANGE(SYS_CVAR_WINDOW_WIDTH, "0", 0, 100000),
    RANGE(SYS_CVAR_WINDOW_HEIGHT, "0", 0, 100000),
    RANGE(SYS_CVAR_FULLSCREEN, "1", 0, 2),
    RANGE(SYS_CVAR_ASPECT_RATIO, "0", 0, 4),
    RANGE(SYS_CVAR_SIM_HZ, "60", SYS_SIM_HZ_MIN, SYS_SIM_HZ_MAX),
    TOGGLE(SYS_CVAR_FPS_UNLOCK, "1"),
    {SYS_CVAR_FPS_CAP, "max", MOTECH_CVAR_ARCHIVE, SYS_KIND_FPS_CAP, 0, 0, nullptr},
    TOGGLE(SYS_CVAR_VSYNC, "1"),
    TOGGLE(SYS_CVAR_VRR, "0"),
    CHOICE(SYS_CVAR_RENDERER, "auto", renderer_choices),
    {SYS_CVAR_ADAPTER, "auto", MOTECH_CVAR_ARCHIVE, SYS_KIND_HARDWARE, 0, 0, nullptr},
    RANGE(SYS_CVAR_DISPLAY, "0", 0, SYS_DISPLAY_MAX),
    /* The audio settings of MoTech's options table, which adopts them once the audio plugin is open. They are registered
     * here so config.cfg finds them, also in a run that never opens audio. */
    {MOTECH_CVAR_S_DEVICE, "auto", MOTECH_CVAR_ARCHIVE, SYS_KIND_HARDWARE, 0, 0, nullptr},
    CHOICE(MOTECH_CVAR_S_SPEAKERS, "auto", speaker_choices),
    TOGGLE(MOTECH_CVAR_S_SPATIAL, "1"),
    TOGGLE(MOTECH_CVAR_S_MUTEUNFOCUSED, "1"),
    CHOICE(MOTECH_CVAR_S_LATENCY, "balanced", latency_choices),
    {MOTECH_CVAR_S_VOLUME, S_MIXER_DEFAULT_VOLUME, MOTECH_CVAR_ARCHIVE, SYS_KIND_ANY, 0, 0, nullptr},
    {MOTECH_CVAR_S_SFXVOLUME, S_MIXER_DEFAULT_SFX_VOLUME, MOTECH_CVAR_ARCHIVE, SYS_KIND_ANY, 0, 0, nullptr},
    {MOTECH_CVAR_S_MUSICVOLUME, S_MIXER_DEFAULT_MUSIC_VOLUME, MOTECH_CVAR_ARCHIVE, SYS_KIND_ANY, 0, 0, nullptr},
    {MOTECH_CVAR_S_VOICEVOLUME, S_MIXER_DEFAULT_VOICE_VOLUME, MOTECH_CVAR_ARCHIVE, SYS_KIND_ANY, 0, 0, nullptr},
    RANGE("r_brightness", "50", 0, 100),
    RANGE("r_textureFilter", START_TEXTURE_FILTER, 0, 2),
    /* The numbers of Sys_OledCare: off, gentle, strong. */
    RANGE("r_oledCare", "0", 0, 2),
    TOGGLE("r_crt", "0"),
    CHOICE("r_msaa", "0", aa_level_choices),
    CHOICE("r_aaMethod", "0", aa_method_choices),
    CHOICE("r_renderLines", "0", render_lines_choices),
    /* SYS_FOV_N64 is the lens of the cartridge. A player's own field of view of 0 follows this one. */
    RANGE("r_fov", "75", SYS_FOV_MIN, SYS_FOV_MAX),
    RANGE("r_fov1", "0", 0, SYS_FOV_MAX),
    RANGE("r_fov2", "0", 0, SYS_FOV_MAX),
    RANGE("r_fov3", "0", 0, SYS_FOV_MAX),
    RANGE("r_fov4", "0", 0, SYS_FOV_MAX),
    RANGE("r_fov5", "0", 0, SYS_FOV_MAX),
    RANGE("r_fov6", "0", 0, SYS_FOV_MAX),
    RANGE("r_fov7", "0", 0, SYS_FOV_MAX),
    RANGE("r_fov8", "0", 0, SYS_FOV_MAX),
    RANGE("r_fov9", "0", 0, SYS_FOV_MAX),
    RANGE("r_fov10", "0", 0, SYS_FOV_MAX),
    RANGE("r_fov11", "0", 0, SYS_FOV_MAX),
    RANGE("r_fov12", "0", 0, SYS_FOV_MAX),
    RANGE("r_fov13", "0", 0, SYS_FOV_MAX),
    RANGE("r_fov14", "0", 0, SYS_FOV_MAX),
    RANGE("r_fov15", "0", 0, SYS_FOV_MAX),
    RANGE("r_fov16", "0", 0, SYS_FOV_MAX),
    TOGGLE("r_renderScaleSmooth", "0"),
    TOGGLE("r_levelDynamicLighting", START_LEVEL_LIGHTS),
    TOGGLE("r_weaponDynamicLighting", "1"),
    TOGGLE("r_propDynamicLighting", "1"),
    TOGGLE("r_bumpMaps", "1"),
    RANGE("r_shadowQuality", "3", 0, 3),
    RANGE("r_fog", "2", 0, 2),
    /* 0 draws original cartridge particles alone, 1 adds per-weapon smoke, wisps, impact dust and vapors. */
    RANGE("r_particles", "1", 0, 1),
    /* 1 fades each image of an animated texture into the next, 0 steps through them as the original does. */
    TOGGLE("r_texAnimInterp", "1"),
    TOGGLE("r_showFps", "0"),
    TOGGLE("r_hudCorners", "1"),
    TOGGLE("r_hudCorners1", "1"),
    TOGGLE("r_hudCorners2", "1"),
    TOGGLE("r_hudCorners3", "1"),
    TOGGLE("r_hudCorners4", "1"),
    TOGGLE("r_hudCorners5", "1"),
    TOGGLE("r_hudCorners6", "1"),
    TOGGLE("r_hudCorners7", "1"),
    TOGGLE("r_hudCorners8", "1"),
    TOGGLE("r_hudCorners9", "1"),
    TOGGLE("r_hudCorners10", "1"),
    TOGGLE("r_hudCorners11", "1"),
    TOGGLE("r_hudCorners12", "1"),
    TOGGLE("r_hudCorners13", "1"),
    TOGGLE("r_hudCorners14", "1"),
    TOGGLE("r_hudCorners15", "1"),
    TOGGLE("r_hudCorners16", "1"),
    TOGGLE("r_menuRemasteredLook", "1"),
    /* The menu cursor: 0 variant 1, 1 variant 2, 2 off (ui/ui_cursor.h UiCursorStyle). */
    RANGE("ui_cursorStyle", "0", 0, 2),
    /* PLAYER AWARDS shows the awards of MonkeyWars, the packs and the mods beside the medals of the cartridge. */
    TOGGLE("ui_awardsExpanded", "0"),
    RANGE("in_controlScheme", "2", 0, 2),
    TOGGLE("g_fragTagBug", "0"),
    TOGGLE("g_flyoverRun", "0"),
    /* Bots swap a loaded weapon as often as on the console (game AI/NAV/SWAPRATE.H). */
    TOGGLE("g_botRapidSwap", "0"),
    /* The bodies of the dead (game PORT/FIGHTER_FALLEN.H), by the names DutyFree2000 has for them: ragdolls on or off,
     * and the seconds a body lies (0 until its player comes back, -1 for ever). */
    TOGGLE("g_ragdoll", "1"),
    /* The gore of a death: 0 off, 1 original, 2 high, 3 extreme. */
    RANGE("g_gibs", "3", 0, 3),
    RANGE("g_corpsefade", "10", -1, 86400),
    /* The showcase controls (game PORT/SHOWCASE.H): hold the intro, cycle the lighting and the view in seconds, and
     * set the length of a bots only demo. g_deathStage plays one death animation (PORT/DEATH_STAGE.H). */
    SESSION_RANGE("g_introLoop", 1),
    SESSION_RANGE("g_lightingCycle", 60),
    SESSION_RANGE("g_viewCycle", 60),
    SESSION_RANGE("g_demoSeconds", 3600),
    SESSION_RANGE("g_deathStage", 10),
    /* Chickens In The Mist: how many chickens wander the arena of the next match (game PORT/CHICKEN.H). */
    SESSION_RANGE("g_chickens", 16),
    TOGGLE("g_skipIntro", "0"),
    {"g_language", "en", MOTECH_CVAR_ARCHIVE, SYS_KIND_LANGUAGE, 0, 0, nullptr},
    TOGGLE("g_censoredModels", "0"),
    {"g_baseVersion", "", MOTECH_CVAR_ARCHIVE, SYS_KIND_BASE_VERSION, 0, 0, nullptr},
    TOGGLE("g_enableAllCheats", "0"),
    /* Unlock All of the cartridge. Each additive pack has switches of its own (assets/pack_cheats.h). */
    TOGGLE("g_unlockAllCharacters", "0"),
    TOGGLE("g_unlockAllWeapons", "0"),
    TOGGLE("g_unlockAllTrials", "0"),
    RANGE("g_weaponModels", "0", 0, 2),
    RANGE("g_threePlayerLayout", "1", 0, 2),
    RANGE("g_bloodColor", "0", 0, 2),
    /* The amount of blood: 0 off, 1 original, 2 high, where a shot into a fighter also marks the level around it. */
    RANGE("g_blood", "1", 0, 2),
    RANGE("g_twoPlayerLayout", "0", 0, 1),
    /* The most warriors of Quickmatch and Create Match, humans and bots together (ui/screens/headcount.h). */
    RANGE("g_maxWarriors", "4", 2, COM_SEAT_MAX),
    /* The most bots on the side of the people that are shown in a split screen beside them, 0 for none. */
    RANGE("g_allyBotSplit", "1", 0, COM_SEAT_MAX),
    /* The colour of the arrow over a teammate: 0 the green of the cartridge, 1 its team, 2 the player of the view
     * (game PORT/MATE_ARROW.H). */
    RANGE("g_mateArrow", "0", 0, 2),
    {SYS_CVAR_CONTROLLER_PAK, "default", MOTECH_CVAR_ARCHIVE, SYS_KIND_ANY, 0, 0, nullptr},
    {SYS_CVAR_FS_GAME, "", MOTECH_CVAR_ARCHIVE, SYS_KIND_MOD_NAME, 0, 0, nullptr},
    RANGE(SYS_CVAR_WORKER_THREADS, "-1", -1, 16),
    TOGGLE(SYS_CVAR_SMP, "0"),
    {SYS_CVAR_HANG_SECONDS, "30", 0, SYS_KIND_RANGE, 0, 3600, nullptr},
    /* A run that must never open a native file dialog sets this, so a picker refuses at once instead of waiting. */
    {SYS_CVAR_NO_DIALOG, "0", 0, SYS_KIND_TOGGLE, 0, 1, nullptr},
    {SYS_CVAR_PERF_LOG, "0", 0, SYS_KIND_TOGGLE, 0, 1, nullptr},
    /* A comparison run sets these. client/cl_capture.c checks the lists when the run starts. */
    {SYS_CVAR_FLYOVER_SHOTS, "", 0, SYS_KIND_ANY, 0, 0, nullptr},
    {SYS_CVAR_MATCH_SHOTS, "", 0, SYS_KIND_ANY, 0, 0, nullptr},
    {SYS_CVAR_SHOT_DIR, "", 0, SYS_KIND_ANY, 0, 0, nullptr},
    {SYS_CVAR_BADGE_SEED, "0", 0, SYS_KIND_RANGE, 0, 2147483647, nullptr},
    /* The Controller Pak card of each player. The Input plugin binds them later, but a +set line runs first. */
    {"in_pak1", "", MOTECH_CVAR_ARCHIVE, SYS_KIND_ANY, 0, 0, nullptr},
    {"in_pak2", "", MOTECH_CVAR_ARCHIVE, SYS_KIND_ANY, 0, 0, nullptr},
    {"in_pak3", "", MOTECH_CVAR_ARCHIVE, SYS_KIND_ANY, 0, 0, nullptr},
    {"in_pak4", "", MOTECH_CVAR_ARCHIVE, SYS_KIND_ANY, 0, 0, nullptr},
    {"in_pak5", "", MOTECH_CVAR_ARCHIVE, SYS_KIND_ANY, 0, 0, nullptr},
    {"in_pak6", "", MOTECH_CVAR_ARCHIVE, SYS_KIND_ANY, 0, 0, nullptr},
    {"in_pak7", "", MOTECH_CVAR_ARCHIVE, SYS_KIND_ANY, 0, 0, nullptr},
    {"in_pak8", "", MOTECH_CVAR_ARCHIVE, SYS_KIND_ANY, 0, 0, nullptr},
    RANGE(SYS_CVAR_NET_PORT, "27960", 1, 65535),
    CHOICE(SYS_CVAR_NET_SCOPE, "lan", scope_choices),
    {SYS_CVAR_NET_NAME, "Player", MOTECH_CVAR_ARCHIVE, SYS_KIND_PLAYER_NAME, 0, 0, nullptr},
    RANGE(SYS_CVAR_NET_MAX_PEERS, "7", 1, SYS_NET_PEERS_MAX),
    RANGE(SYS_CVAR_NET_MAX_PLAYERS, "8", 2, SYS_NET_PLAYERS_MAX),
    RANGE(SYS_CVAR_NET_RATE, "30", 1, SYS_NET_RATE_MAX),
    TOGGLE(SYS_CVAR_NET_PREDICT, "1"),
};

/**
 * Checks a whole decimal number: digits alone, no leading zero, an optional leading minus when the range allows it.
 *
 * @param text Value text.
 * @param min Lowest accepted number.
 * @param max Highest accepted number.
 * @return True when the text is a number inside the range.
 */
static bool number_in_range(const char *text, long min, long max) {
    const char *at = text;
    bool negative = false;
    if (*at == '-' && min < 0) {
        negative = true;
        ++at;
    }
    size_t digits = 0;
    long long number = 0; /* ten digits do not fit a 32 bit long */
    for (; at[digits]; ++digits) {
        if (at[digits] < '0' || at[digits] > '9' || digits >= 10)
            return false;
        number = number * 10 + (at[digits] - '0');
    }
    const bool padded = digits > 1 && at[0] == '0';
    if (!digits || padded)
        return false;
    const long long value = negative ? -number : number;
    return value >= min && value <= max;
}

/**
 * Tests a device or adapter name: auto, or printable text that fits one cvar value.
 *
 * @param text Value text.
 * @return True when the text is a hardware name.
 */
static bool hardware_name(const char *text) {
    size_t length = 0;
    for (; text[length]; ++length)
        if ((unsigned char)text[length] < ' ' || text[length] == 127 || length >= 127)
            return false;
    return length > 0;
}

/**
 * Tests a player name: one to SYS_NET_NAME_MAX bytes of printable text without a double quote, which would end the
 * value on its config.cfg line.
 *
 * @param text Value text.
 * @return True when the text is a player name.
 */
static bool player_name(const char *text) {
    size_t length = 0;
    for (; text[length]; ++length)
        if ((unsigned char)text[length] < ' ' || text[length] == 127 || text[length] == '"')
            return false;
    return length > 0 && length <= SYS_NET_NAME_MAX;
}

/** Tells whether a byte is a lowercase letter of ASCII, whatever the locale. */
static bool lower_case(char c) {
    return c >= 'a' && c <= 'z';
}

/** Tells whether a byte is a digit of ASCII, whatever the locale. */
static bool digit(char c) {
    return c >= '0' && c <= '9';
}

/** Tells whether a byte is a letter or a digit of ASCII, whatever the locale. */
static bool letter_or_digit(char c) {
    const bool upper_case = c >= 'A' && c <= 'Z';
    return lower_case(c) || upper_case || digit(c);
}

/**
 * Tests a BCP 47 language tag such as en, fr or pt-BR: groups of one to eight letters or digits joined by minus.
 *
 * @param text Value text.
 * @return True when the text is a tag. The word auto is not a tag.
 */
static bool language_tag(const char *text) {
    if (!strcasecmp(text, "auto"))
        return false;
    const unsigned first = (unsigned char)text[0] | 0x20u;
    if (first < 'a' || first > 'z')
        return false;
    size_t length = 0, group = 0;
    for (; text[length]; ++length) {
        const char c = text[length];
        if (letter_or_digit(c)) {
            if (++group > 8)
                return false;
        } else if (c == '-' && group) {
            group = 0;
        } else {
            return false;
        }
    }
    return length > 0 && length < 16 && group > 0;
}

/**
 * Tests a cart id or mod folder name: empty, or lowercase letters, digits and minus under 16 characters.
 *
 * @param text Value text.
 * @return True when the text is such a name.
 */
static bool base_version_name(const char *text) {
    size_t length = 0;
    for (; text[length]; ++length) {
        const bool allowed = lower_case(text[length]) || digit(text[length]) || text[length] == '-';
        if (!allowed || length >= 15)
            return false;
    }
    return true;
}

/**
 * Tests a mod folder name: empty, or letters, digits, minus, underscore and dot, without a dot start, under 64 bytes.
 *
 * @param text Value text.
 * @return True when the text can be one folder name below mods.
 */
static bool mod_name(const char *text) {
    if (!text[0])
        return true;
    if (text[0] == '.' || strlen(text) >= 64)
        return false;
    for (const char *at = text; *at; ++at)
        if (!letter_or_digit(*at) && !strchr("-_.", *at))
            return false;
    return true;
}

/**
 * Tests a frame cap text.
 *
 * @param text Cap text: auto, max, 0 (no cap, the same as max) or a whole rate in Hz.
 * @param hz Receives the fixed rate, or 0 for auto, max and 0.
 * @return True when the text is a cap.
 */
bool Sys_FpsCapParse(const char *text, unsigned *hz) {
    *hz = 0;
    if (!text || !*text)
        return false;
    if (!strcmp(text, "auto") || !strcmp(text, "max") || !strcmp(text, "0"))
        return true;
    if (text[strspn(text, "0123456789")])
        return false;
    const unsigned long value = strtoul(text, nullptr, 10);
    if (value < SYS_FPS_CAP_HZ_MIN || value > SYS_FPS_CAP_HZ_MAX)
        return false;
    *hz = (unsigned)value;
    return true;
}

/**
 * The validator every registered cvar carries: passes the value to the check its row names.
 *
 * @param user The table row of the cvar.
 * @param value Offered text.
 * @return True when the cvar may take the value.
 */
static bool validate(void *user, const char *value) {
    const SysCvarRow *row = user;
    switch (row->kind) {
    case SYS_KIND_ANY:
        return true;
    case SYS_KIND_TOGGLE:
        return !strcmp(value, "0") || !strcmp(value, "1");
    case SYS_KIND_RANGE:
        return number_in_range(value, row->min, row->max);
    case SYS_KIND_CHOICE:
        for (const char *const *choice = row->choices; *choice; ++choice)
            if (!strcmp(*choice, value))
                return true;
        return false;
    case SYS_KIND_HARDWARE:
        return hardware_name(value);
    case SYS_KIND_LANGUAGE:
        return language_tag(value);
    case SYS_KIND_BASE_VERSION:
        return base_version_name(value);
    case SYS_KIND_MOD_NAME:
        return mod_name(value);
    case SYS_KIND_FPS_CAP: {
        unsigned hz;
        return Sys_FpsCapParse(value, &hz);
    }
    case SYS_KIND_PLAYER_NAME:
        return player_name(value);
    }
    return false;
}

/**
 * Registers every cvar of the table with its default, flags and validator.
 *
 * @param registry Registry owned by the engine.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when a cvar or its validator is refused.
 */
int Sys_CvarsRegister(MoTechCvarRegistry *registry) {
    if (!registry)
        return MOTECH_ERR_INVALID;
    for (size_t i = 0; i < sizeof table / sizeof *table; ++i) {
        const SysCvarRow *row = &table[i];
        if (!motech_cvar_register(registry, row->name, row->def, row->flags)) {
            (void)fprintf(stderr, "cvars: cannot register %s\n", row->name);
            return MOTECH_ERR_INVALID;
        }
        if (motech_cvar_set_validator(registry, row->name, validate, Com_Opaque(row)) != MOTECH_OK) {
            (void)fprintf(stderr, "cvars: the default of %s fails its own check\n", row->name);
            return MOTECH_ERR_INVALID;
        }
    }
    return MOTECH_OK;
}

/**
 * Reads the text of a registered cvar.
 *
 * @param registry Registry owned by the engine.
 * @param name Cvar name.
 * @return The cvar text, or nullptr after naming the missing cvar on stderr.
 */
const char *Sys_CvarText(const MoTechCvarRegistry *registry, const char *name) {
    const MoTechCvar *cvar = motech_cvar_find(registry, name);
    if (!cvar)
        (void)fprintf(stderr, "cvars: %s is not registered\n", name);
    return cvar ? cvar->string : nullptr;
}

/**
 * Reads a registered cvar as a whole number.
 *
 * @param registry Registry owned by the engine.
 * @param name Cvar name.
 * @param value Receives the integer value.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when the cvar was never registered.
 */
int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    const MoTechCvar *cvar = motech_cvar_find(registry, name);
    if (!cvar) {
        (void)fprintf(stderr, "cvars: %s is not registered\n", name);
        return MOTECH_ERR_NOT_FOUND;
    }
    *value = cvar->integer;
    return MOTECH_OK;
}
