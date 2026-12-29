/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_matchspec.h"
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The level ids in the cartridge's own order: the order of its "ACHIEVEMENT ON <level>" lines, which the results screen
 * indexes by g_selectedLevelId. */
static const char *const level_names[COM_MATCH_LEVELS] = {
    "PROVING GROUNDS", "BASIC TRAINING", "CROSSROADS", "GRIM RETREAT", "CATHEDRAL", "FALLOUT", "BOXED SET",
    "DIRE STRAIGHT", "PREY", "WAREHOUSE", "WATER TEMPLE", "BOMB SHELTER", "TEMPERED", "EARTH TEMPLE", "FIRE TEMPLE",
    "MYSTIC", "BOTTLENECK", "TIGHTROPE", "THE PIT", "LEAP OF FAITH", "WICKED DANCE", "BUNKER", "AMPHITHEATER",
    "FIRE WALKER", "CRYPTS", "BREAKDOWN", "RETALIATION", "HOPELESS", "MATRIX", "FATHOM", "THE PEDESTAL", "DEFCON 5",
    "SPIRIT TEMPLE", "STRONGHOLD", "COURTYARD", "STARLIGHT",
};
static const char *const weapon_names[COM_MATCH_WEAPONS] = {
    "Warhammer", "Razor Wind", "Tek Crossbow", "Mag 60", "Shotgun", "Assault Rifle", "Minigun", "Plasma Rifle",
    "Freeze Gun", "Flare Gun", "Grenade Launcher", "Scorpion", "Napalm Gel", "Emaciator", "Inflator", "Chest Burster",
    "Raptor Claw", "Mite Bite", "Cerebral Bore", "PFM Mine", "Iron Claw", "Sentry Turret",
};
/* Other names the cartridge uses for a weapon. */
static const struct {
    const char *slug;
    int weapon;
} weapon_aliases[] = {{"boomerang", 1}, {"grenades", 10}, {"tek-bow", 2}, {"crossbow", 2}};

/* Quirks, authentic cartridge feel kept: a demo always plays Blood Lust, and the players command fills 4 seats.
 * A seat list entry of COM_MATCH_NAME_BYTES or more is refused, not cut.
 * Random_SetupRandomTeams: characters {0, 3, 8, 5}, levels {0, 3, 27, 1}, 2 + rand % 3 bots. */
static const int demo_levels[COM_MATCH_DEMO_LEVELS] = {0, 3, 27, 1};
static const int demo_characters[COM_MATCH_DEMO_CHARACTERS] = {0, 3, 8, 5};

static int (*arena_find)(const char *name);
static const char *(*arena_name)(int level);

void Com_MatchArenasSet(int (*find)(const char *name), const char *(*name)(int level)) {
    arena_find = find;
    arena_name = name;
}
static int (*character_find)(const char *name);
static const char *(*character_name)(int number);

void Com_MatchCharactersSet(int (*find)(const char *name), const char *(*name)(int number)) {
    character_find = find;
    character_name = name;
}
static const char *source_character(int number) {
    return number >= COM_MATCH_CHARACTERS && character_name ? character_name(number) : NULL;
}
const char *Com_MatchLevelName(int level) {
    if (level >= 0 && level < COM_MATCH_LEVELS)
        return level_names[level];
    return level >= COM_MATCH_LEVELS && arena_name ? arena_name(level) : NULL;
}
static int (*weapon_find)(const char *name);
static const char *(*weapon_source)(int number);

void Com_MatchWeaponsSet(int (*find)(const char *name), const char *(*name)(int number)) {
    weapon_find = find;
    weapon_source = name;
}
static const char *source_weapon(int number) {
    return number >= COM_MATCH_WEAPONS && weapon_source ? weapon_source(number) : NULL;
}
const char *Com_MatchWeaponName(int weapon) {
    return weapon >= 0 && weapon < COM_MATCH_WEAPONS ? weapon_names[weapon] : source_weapon(weapon);
}
int Com_MatchDemoCharacter(int index) {
    return index >= 0 && index < COM_MATCH_DEMO_CHARACTERS ? demo_characters[index] : -1;
}

/* Lower case, with runs of spaces and underscores as one dash: "Cerebral Bore" is "cerebral-bore". */
static void slugify(const char *text, char *out, size_t size) {
    size_t n = 0;
    for (; *text && n + 1 < size; ++text) {
        char c = *text;
        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
        if (c == ' ' || c == '_')
            c = '-';
        if (c == '-' && n > 0 && out[n - 1] == '-')
            continue;
        out[n++] = c;
    }
    out[n] = 0;
}

bool Com_MatchParseInt(const char *text, int lo, int hi, int *out) {
    /* strtol also skips blanks and takes a plus sign, neither is part of a whole decimal number here. */
    if (!text || !out || !(*text == '-' || (*text >= '0' && *text <= '9')))
        return false;
    char *end;
    errno = 0;
    long n = strtol(text, &end, 10);
    if (end == text || *end || errno == ERANGE || n < lo || n > hi)
        return false;
    *out = (int)n;
    return true;
}
int Com_MatchLevelFind(const char *text) {
    int id;
    if (!text || !*text)
        return -1;
    if (Com_MatchParseInt(text, 0, COM_MATCH_LEVELS - 1, &id))
        return id;
    char *end;
    (void)strtol(text, &end, 10);
    if (!*end)
        return -1; /* a number outside the arenas */
    char slug[48], other[48];
    slugify(text, slug, sizeof slug);
    for (int i = 0; i < COM_MATCH_LEVELS; ++i) {
        slugify(level_names[i], other, sizeof other);
        if (!strcmp(slug, other))
            return i;
    }
    return arena_find ? arena_find(text) : -1;
}
int Com_MatchWeaponFind(const char *text) {
    int id;
    char slug[48], other[48];
    if (!text || !*text)
        return -1;
    if (Com_MatchParseInt(text, 0, COM_MATCH_WEAPONS - 1, &id))
        return id;
    char *end;
    (void)strtol(text, &end, 10);
    if (!*end)
        return -1;
    slugify(text, slug, sizeof slug);
    for (int i = 0; i < COM_MATCH_WEAPONS; ++i) {
        slugify(weapon_names[i], other, sizeof other);
        if (!strcmp(slug, other))
            return i;
    }
    for (size_t i = 0; i < sizeof weapon_aliases / sizeof weapon_aliases[0]; ++i)
        if (!strcmp(slug, weapon_aliases[i].slug))
            return weapon_aliases[i].weapon;
    return weapon_find ? weapon_find(text) : -1;
}
int Com_MatchCharacterFind(const char *text) {
    int id;
    if (!text || !*text)
        return -1;
    if (Com_MatchParseInt(text, 0, COM_MATCH_CHARACTERS - 1, &id))
        return id;
    return character_find ? character_find(text) : -1;
}
int Com_MatchModeFind(const char *text) {
    char slug[24];
    if (!text || !*text)
        return 0;
    slugify(text, slug, sizeof slug);
    if (!strcmp(slug, "1") || !strcmp(slug, "fragtag") || !strcmp(slug, "frag-tag"))
        return COM_MATCH_MODE_FRAG_TAG;
    if (!strcmp(slug, "2") || !strcmp(slug, "bloodlust") || !strcmp(slug, "blood-lust") ||
        !strcmp(slug, "individual"))
        return COM_MATCH_MODE_INDIVIDUAL;
    for (int mode = COM_MATCH_MODE_GOLDEN_ARROW; mode <= COM_MATCH_MODE_ARSENAL_OF_WAR; ++mode) {
        if (!strcmp(slug, Com_MatchModeName(mode)))
            return mode;
    }
    return 0;
}
const char *Com_MatchModeName(int mode) {
    switch (mode) {
    case COM_MATCH_MODE_FRAG_TAG:
        return "fragtag";
    case COM_MATCH_MODE_INDIVIDUAL:
        return "bloodlust";
    case COM_MATCH_MODE_GOLDEN_ARROW:
        return "golden-arrow";
    case COM_MATCH_MODE_LAST_STAND:
        return "last-stand";
    case COM_MATCH_MODE_COLOR_TAG:
        return "color-tag";
    case COM_MATCH_MODE_ARSENAL_OF_WAR:
        return "arsenal-of-war";
    default:
        return NULL;
    }
}

static void fail(char *err, size_t size, const char *what, const char *value) {
    if (err && size)
        (void)snprintf(err, size, "%s: \"%s\"", what, value);
}
bool Com_MatchParseSeats(const char *value, int (*find)(const char *), int *out, const char *what, char *err,
                         size_t err_size) {
    int parsed[COM_MATCH_SEATS];
    int count = 0;
    const char *p = value;
    if (!what)
        what = "no such list";
    if (!value || !find || !out) {
        fail(err, err_size, what, value ? value : "");
        return false;
    }
    while (1) {
        char entry[COM_MATCH_NAME_BYTES];
        size_t n = 0;
        while (*p && *p != ',' && n + 1 < sizeof entry)
            entry[n++] = *p++;
        entry[n] = 0;
        if (*p && *p != ',') {
            fail(err, err_size, what, value);
            return false;
        }
        if (count == COM_MATCH_SEATS) {
            fail(err, err_size, what, value);
            return false;
        }
        if (!strcmp(entry, "-") || !strcmp(entry, "random")) {
            parsed[count] = -1;
        } else {
            parsed[count] = find(entry);
            if (parsed[count] < 0) {
                fail(err, err_size, what, value);
                return false;
            }
        }
        ++count;
        if (!*p)
            break;
        ++p;
    }
    for (int i = 0; i < count; ++i)
        out[i] = parsed[i];
    return true;
}

void Com_MatchSpecDefault(Com_MatchSpec *spec) {
    if (!spec)
        return;
    *spec = (Com_MatchSpec){.map = 0, .mode = COM_MATCH_MODE_INDIVIDUAL, .players = 1, .bots = 3, .difficulty = 2};
    for (int i = 0; i < COM_MATCH_SEATS; ++i)
        spec->characters[i] = spec->weapons[i] = -1;
}
bool Com_MatchSpecDemo(size_t index, Com_MatchSpec *spec) {
    if (!spec || index >= COM_MATCH_DEMOS)
        return false;
    Com_MatchSpecDefault(spec);
    spec->map = demo_levels[index % COM_MATCH_DEMO_LEVELS];
    spec->mode = COM_MATCH_MODE_INDIVIDUAL;
    spec->players = 0;
    spec->bots = COM_MATCH_BOTS_MIN + (int)(index / COM_MATCH_DEMO_LEVELS);
    return true;
}

bool Com_MatchSpecSet(Com_MatchSpec *spec, Com_MatchField field, const char *value, char *err, size_t err_size) {
    int n;
    if (!spec || !value || !*value) {
        fail(err, err_size, "empty seed", value ? value : "");
        return false;
    }
    switch (field) {
    case COM_MATCH_FIELD_MAP:
        n = Com_MatchLevelFind(value);
        if (n < 0) {
            fail(err, err_size, "no such arena", value);
            return false;
        }
        spec->map = n;
        return true;
    case COM_MATCH_FIELD_MODE:
        n = Com_MatchModeFind(value);
        if (!n) {
            fail(err, err_size, "no such mode", value);
            return false;
        }
        spec->mode = n;
        return true;
    case COM_MATCH_FIELD_PLAYERS:
        if (!Com_MatchParseInt(value, 0, COM_MATCH_HUMANS, &n)) {
            fail(err, err_size, "players take 0 to 4", value);
            return false;
        }
        spec->players = n;
        return true;
    case COM_MATCH_FIELD_BOTS:
        if (!Com_MatchParseInt(value, 0, COM_MATCH_SEATS, &n)) {
            fail(err, err_size, "bots take 0 to " COM_SEAT_MAX_TEXT, value);
            return false;
        }
        spec->bots = n;
        return true;
    case COM_MATCH_FIELD_DIFFICULTY:
        if (!Com_MatchParseInt(value, 0, COM_MATCH_SKILL_MAX, &n)) {
            fail(err, err_size, "difficulty takes 0 to 4", value);
            return false;
        }
        spec->difficulty = n;
        return true;
    case COM_MATCH_FIELD_MINUTES:
        if (!Com_MatchParseInt(value, 0, COM_MATCH_MINUTES_MAX, &n)) {
            fail(err, err_size, "minutes take 0 to 120", value);
            return false;
        }
        spec->minutes = n;
        return true;
    case COM_MATCH_FIELD_FRAGS:
    case COM_MATCH_FIELD_TAGS:
        if (!Com_MatchParseInt(value, 0, COM_MATCH_LIMIT_MAX, &n)) {
            fail(err, err_size, "limits take 0 to 999", value);
            return false;
        }
        if (field == COM_MATCH_FIELD_FRAGS)
            spec->frag_limit = n;
        else
            spec->tag_limit = n;
        return true;
    case COM_MATCH_FIELD_VIEWPORTS:
        if (!Com_MatchParseInt(value, 0, COM_MATCH_VIEWS, &n)) {
            fail(err, err_size, "viewports take 0 to " COM_SEAT_MAX_TEXT, value);
            return false;
        }
        spec->viewports = n;
        return true;
    case COM_MATCH_FIELD_CHARACTERS:
        return Com_MatchParseSeats(value, Com_MatchCharacterFind, spec->characters, "no such character list", err,
                                   err_size);
    case COM_MATCH_FIELD_WEAPONS:
        return Com_MatchParseSeats(value, Com_MatchWeaponFind, spec->weapons, "no such weapon list", err, err_size);
    case COM_MATCH_FIELDS:
        break;
    }
    fail(err, err_size, "no such match field", value);
    return false;
}

#if defined(__GNUC__)
__attribute__((format(printf, 3, 4)))
#endif
static bool refuse(char *err, size_t size, const char *format, ...) {
    if (err && size) {
        va_list args;
        va_start(args, format);
        (void)vsnprintf(err, size, format, args);
        va_end(args);
    }
    return false;
}
/* Whether a seat can hold a weapon number, -1 for its own weapons. */
static bool weapon_exists(int weapon) {
    const bool named = weapon < COM_MATCH_WEAPONS || source_weapon(weapon) != NULL;
    return weapon >= -1 && named;
}
bool Com_MatchSpecValidate(const Com_MatchSpec *spec, char *err, size_t err_size) {
    if (!spec)
        return refuse(err, err_size, "no match spec");
    if (!Com_MatchLevelName(spec->map))
        return refuse(err, err_size, "arena %d is outside 0 to 35 and no pack holds it", spec->map);
    if (!Com_MatchModeName(spec->mode))
        return refuse(err, err_size, "no match plays mode %d", spec->mode);
    if (spec->players < 0 || spec->players > COM_MATCH_HUMANS)
        return refuse(err, err_size, "players %d is outside 0 to 4", spec->players);
    if (spec->players == 0 && (spec->bots < COM_MATCH_BOTS_MIN || spec->bots > COM_MATCH_SEATS))
        return refuse(err, err_size, "a demo seats %d to %d bots, not %d", COM_MATCH_BOTS_MIN, COM_MATCH_BOTS_MAX,
                      spec->bots);
    if (spec->players > 0 && (spec->bots < 0 || spec->bots > COM_MATCH_SEATS - spec->players))
        return refuse(err, err_size, "%d players seat 0 to %d bots, not %d", spec->players,
                      COM_MATCH_SEATS - spec->players, spec->bots);
    if (spec->difficulty < 0 || spec->difficulty > COM_MATCH_SKILL_MAX)
        return refuse(err, err_size, "difficulty %d is outside 0 to 4", spec->difficulty);
    if (spec->minutes < 0 || spec->minutes > COM_MATCH_MINUTES_MAX)
        return refuse(err, err_size, "minutes %d is outside 0 to 120", spec->minutes);
    if (spec->frag_limit < 0 || spec->frag_limit > COM_MATCH_LIMIT_MAX || spec->tag_limit < 0 ||
        spec->tag_limit > COM_MATCH_LIMIT_MAX)
        return refuse(err, err_size, "a limit is outside 0 to 999");
    if (spec->viewports < 0 || spec->viewports > COM_MATCH_VIEWS)
        return refuse(err, err_size, "viewports %d is outside 0 to %d", spec->viewports, COM_MATCH_VIEWS);
    if (spec->players == 0 && spec->viewports > spec->bots)
        return refuse(err, err_size, "%d cameras need %d bots, a demo has %d", spec->viewports, spec->viewports,
                      spec->bots);
    if (spec->players > 0 && spec->viewports > spec->players + spec->bots)
        return refuse(err, err_size, "%d views need %d fighters, the match has %d", spec->viewports, spec->viewports,
                      spec->players + spec->bots);
    for (int i = 0; i < COM_MATCH_SEATS; ++i) {
        if (spec->characters[i] < -1 ||
            (spec->characters[i] >= COM_MATCH_CHARACTERS && !source_character(spec->characters[i])))
            return refuse(err, err_size, "seat %d character %d does not exist", i + 1, spec->characters[i]);
        if (!weapon_exists(spec->weapons[i]))
            return refuse(err, err_size, "seat %d weapon %d does not exist", i + 1, spec->weapons[i]);
    }
    return true;
}

int Com_MatchCameras(const Com_MatchSpec *spec) {
    if (!spec)
        return 0;
    if (spec->viewports > 0)
        return spec->viewports;
    if (spec->bots <= 0)
        return COM_MATCH_CAMERAS_MIN;
    return spec->bots < COM_MATCH_VIEWS_UNASKED ? spec->bots : COM_MATCH_VIEWS_UNASKED;
}

bool Com_MatchSpecDemoArgs(Com_MatchSpec *spec, int argc, const char *const *argv, char *err, size_t err_size) {
    Com_MatchSpec work;
    int n;
    if (!spec || argc < 0 || argc > COM_MATCH_DEMO_ARGS || (argc && !argv))
        return refuse(err, err_size, "usage: demo [players [cameras [arena [mode]]]]");
    for (int i = 0; i < argc; ++i)
        if (!argv[i])
            return refuse(err, err_size, "usage: demo [players [cameras [arena [mode]]]]");
    work = *spec;
    work.players = 0;
    if (argc >= 1) {
        if (!Com_MatchParseInt(argv[0], COM_MATCH_BOTS_MIN, COM_MATCH_BOTS_MAX, &n))
            return refuse(err, err_size, "players take %d to %d: \"%s\"", COM_MATCH_BOTS_MIN, COM_MATCH_BOTS_MAX,
                          argv[0]);
        work.bots = n;
        work.viewports = 0; /* cameras left out: Com_MatchCameras counts them */
    } else if (work.bots < COM_MATCH_BOTS_MIN) {
        work.bots = COM_MATCH_FILL;
    }
    if (argc >= 2) {
        if (!Com_MatchParseInt(argv[1], COM_MATCH_CAMERAS_MIN, work.bots, &n))
            return refuse(err, err_size, "cameras take %d to %d: \"%s\"", COM_MATCH_CAMERAS_MIN, work.bots, argv[1]);
        work.viewports = n;
    }
    if (argc >= 3) {
        work.map = Com_MatchLevelFind(argv[2]);
        if (work.map < 0)
            return refuse(err, err_size, "no such arena: \"%s\"", argv[2]);
    }
    if (argc >= 4) {
        work.mode = Com_MatchModeFind(argv[3]);
        if (!work.mode)
            return refuse(err, err_size, "no such mode: \"%s\"", argv[3]);
    }
    work.viewports = Com_MatchCameras(&work);
    if (!Com_MatchSpecValidate(&work, err, err_size))
        return false;
    *spec = work;
    return true;
}

/* Seat ids as text, "-" for -1: "0,3,8,5". A character past the cartridge is written by the name of the source.
 * Returns the bytes written or 0 when they do not fit or a name is missing. */
static size_t seats_format(const int *seats, int numbers, const char *(*source)(int number), char *out, size_t capacity) {
    size_t used = 0;
    if (!out || !capacity)
        return 0;
    out[0] = '\0';
    if (!seats)
        return 0;
    for (int i = 0; i < COM_MATCH_SEATS; ++i) {
        char number[16];
        const char *piece = number;
        if (seats[i] < 0)
            piece = "-";
        else if (seats[i] >= numbers)
            piece = source(seats[i]);
        else
            (void)snprintf(number, sizeof number, "%d", seats[i]);
        const size_t length = piece ? strlen(piece) : 0;
        if (!piece || used + length + (i ? 1 : 0) + 1 > capacity) {
            out[0] = '\0';
            return 0;
        }
        if (i)
            out[used++] = ',';
        memcpy(out + used, piece, length + 1);
        used += length;
    }
    return used;
}
size_t Com_MatchWeaponsFormat(const int *seats, char *out, size_t capacity) {
    return seats_format(seats, COM_MATCH_WEAPONS, source_weapon, out, capacity);
}
size_t Com_MatchCharactersFormat(const int *characters, char *out, size_t capacity) {
    return seats_format(characters, COM_MATCH_CHARACTERS, source_character, out, capacity);
}
size_t Com_MatchSpecFormat(const Com_MatchSpec *spec, char *out, size_t capacity) {
    char chars[COM_MATCH_SEATS * COM_MATCH_NAME_BYTES], weapons[COM_MATCH_SEATS * COM_MATCH_NAME_BYTES];
    if (!out || !capacity)
        return 0;
    out[0] = '\0';
    if (!spec || !Com_MatchCharactersFormat(spec->characters, chars, sizeof chars) ||
               !Com_MatchWeaponsFormat(spec->weapons, weapons, sizeof weapons))
        return 0;
    /* A cartridge arena is written by its number, any other by its name. */
    char number[16];
    const char *map = number;
    if (spec->map >= COM_MATCH_LEVELS) {
        map = Com_MatchLevelName(spec->map);
        if (!map)
            return 0;
    } else {
        (void)snprintf(number, sizeof number, "%d", spec->map);
    }
    int length = snprintf(out, capacity, "map=%s mode=%d players=%d bots=%d skill=%d min=%d frags=%d tags=%d views=%d chars=%s weapons=%s",
                          map, spec->mode, spec->players, spec->bots, spec->difficulty, spec->minutes,
                          spec->frag_limit, spec->tag_limit, spec->viewports, chars, weapons);
    if (length < 0 || (size_t)length >= capacity) {
        out[0] = '\0';
        return 0;
    }
    return (size_t)length;
}

static const struct {
    const char *key;
    Com_MatchField field;
} field_keys[] = {{"map", COM_MATCH_FIELD_MAP},        {"mode", COM_MATCH_FIELD_MODE},
                  {"players", COM_MATCH_FIELD_PLAYERS}, {"bots", COM_MATCH_FIELD_BOTS},
                  {"skill", COM_MATCH_FIELD_DIFFICULTY}, {"min", COM_MATCH_FIELD_MINUTES},
                  {"frags", COM_MATCH_FIELD_FRAGS},     {"tags", COM_MATCH_FIELD_TAGS},
                  {"views", COM_MATCH_FIELD_VIEWPORTS}, {"chars", COM_MATCH_FIELD_CHARACTERS},
                  {"weapons", COM_MATCH_FIELD_WEAPONS}};
#define KEYS (sizeof field_keys / sizeof field_keys[0])

bool Com_MatchSpecParse(Com_MatchSpec *spec, const char *text, char *err, size_t err_size) {
    Com_MatchSpec work;
    bool seen[KEYS] = {false};
    Com_MatchSpecDefault(&work);
    if (!spec || !text) {
        fail(err, err_size, "no match text", "");
        return false;
    }
    const char *p = text;
    while (*p) {
        while (*p == ' ')
            ++p;
        if (!*p)
            break;
        const char *start = p;
        while (*p && *p != ' ')
            ++p;
        const char *equals = memchr(start, '=', (size_t)(p - start));
        size_t key_length = equals ? (size_t)(equals - start) : 0;
        size_t k = 0;
        while (equals && k < KEYS && !(strlen(field_keys[k].key) == key_length && !memcmp(field_keys[k].key, start, key_length)))
            ++k;
        if (!equals || k == KEYS || seen[k]) {
            const size_t token = (size_t)(p - start);
            const char *reason = !equals || k == KEYS ? "not a match seed" : "seed given twice";
            return refuse(err, err_size, "%s: \"%.*s\"", reason,
                          token > INT_MAX ? INT_MAX : (int)token, start);
        }
        seen[k] = true;
        size_t length = (size_t)(p - equals) - 1;
        char *value = malloc(length + 1);
        if (!value)
            return refuse(err, err_size, "out of memory");
        memcpy(value, equals + 1, length);
        value[length] = '\0';
        bool ok = Com_MatchSpecSet(&work, field_keys[k].field, value, err, err_size);
        free(value);
        if (!ok)
            return false;
    }
    if (!Com_MatchSpecValidate(&work, err, err_size))
        return false;
    *spec = work;
    return true;
}

static const struct {
    const char *name;
    int trial;
} bosses[] = {{"bastille", 4}, {"mantid", 9}, {"symbiont", 22}, {"talset", 35}};

int Com_BossFind(const char *name) {
    for (size_t i = 0; name && i < sizeof bosses / sizeof bosses[0]; ++i)
        if (!strcmp(name, bosses[i].name))
            return bosses[i].trial;
    return -1;
}

static int (*boss_level)(const char *name);

void Com_MatchBossesSet(int (*level)(const char *name)) {
    boss_level = level;
}

/* Reads "human" or "bot", either with ":<character>". */
static bool parse_partner(Com_TrialSpec *spec, const char *text) {
    static const struct {
        const char *word;
        Com_Partner partner;
    } words[] = {{"human", COM_PARTNER_HUMAN}, {"bot", COM_PARTNER_BOT}};
    spec->partner_character = COM_TRIAL_CHARACTER_AUTO;
    for (size_t i = 0; i < sizeof words / sizeof words[0]; ++i) {
        const size_t length = strlen(words[i].word);
        if (strncmp(text, words[i].word, length) != 0)
            continue;
        if (text[length] && text[length] != ':')
            continue;
        spec->partner = words[i].partner;
        if (text[length])
            spec->partner_character = Com_MatchCharacterFind(text + length + 1);
        return !text[length] || spec->partner_character >= 0;
    }
    return false;
}

/** Reads "<pack>:<boss>" and its second player into a launch. */
static bool parse_pack_boss(Com_TrialSpec *work, const char *target, const char *partner, char *err, size_t err_size) {
    const size_t length = strlen(target);
    work->trial = boss_level ? boss_level(target) : -1;
    if (work->trial < 0 || length >= sizeof work->pack_boss)
        return refuse(err, err_size, "no pack has the boss \"%s\"", target);
    memcpy(work->pack_boss, target, length + 1);
    if (partner && !parse_partner(work, partner))
        return refuse(err, err_size, "no such partner: \"%s\"", partner);
    return true;
}

/** Reads a boss of the cartridge or the number of a trial into a launch. */
static bool parse_cartridge_trial(Com_TrialSpec *work, const char *target, char *err, size_t err_size) {
    if (work->boss) {
        work->trial = Com_BossFind(target);
        return work->trial >= 0 || refuse(err, err_size, "no such boss: \"%s\"", target);
    }
    return Com_MatchParseInt(target, 0, COM_MATCH_LEVELS - 1, &work->trial) ||
           refuse(err, err_size, "no such trial: \"%s\"", target);
}

bool Com_TrialSpecParse(Com_TrialSpec *spec, bool boss, const char *target, const char *character, const char *partner,
                        char *err, size_t err_size) {
    Com_TrialSpec work = {.character = COM_TRIAL_CHARACTER_AUTO, .boss = boss};
    if (!spec || !target)
        return refuse(err, err_size, "no trial");
    if (boss && strchr(target, ':')) {
        if (!parse_pack_boss(&work, target, partner, err, err_size))
            return false;
    } else if (partner) {
        return refuse(err, err_size, "only a pack boss takes a second player");
    } else if (!parse_cartridge_trial(&work, target, err, err_size)) {
        return false;
    }
    if (character) {
        work.character = Com_MatchCharacterFind(character);
        if (work.character < 0 ||
            (work.character >= COM_TRIAL_LOCKED_FIRST && work.character <= COM_TRIAL_LOCKED_LAST))
            return refuse(err, err_size, "no such trial character: \"%s\"", character);
    }
    *spec = work;
    return true;
}

