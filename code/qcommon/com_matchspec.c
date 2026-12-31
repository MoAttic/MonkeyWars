/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_matchspec.h"
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stddef.h>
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
/* Whether the cartridge's roster has a row for a character id. The ids 15 and 16 have none. */
static bool rostered(int number) {
    const bool gap = number == 15 || number == 16;
    return number >= 0 && number < COM_MATCH_CHARACTERS && !gap;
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
    if (!text || !out)
        return false;
    const bool digit = *text >= '0' && *text <= '9';
    if (!digit && *text != '-')
        return false;
    char *end;
    errno = 0;
    long n = strtol(text, &end, 10);
    const bool partial = end == text || *end;
    const bool outside = errno == ERANGE || n < lo || n > hi;
    if (partial || outside)
        return false;
    *out = (int)n;
    return true;
}
/* Whether strtol would read all of a non empty text as one decimal number, however large. */
static bool whole_number(const char *text) {
    const char *digits = text + strspn(text, " \t\n\v\f\r");
    if (*digits == '+' || *digits == '-')
        ++digits;
    return *digits && !digits[strspn(digits, "0123456789")];
}
int Com_MatchLevelFind(const char *text) {
    int id;
    if (!text || !*text)
        return -1;
    if (Com_MatchParseInt(text, 0, COM_MATCH_LEVELS - 1, &id))
        return id;
    if (whole_number(text))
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
    if (whole_number(text))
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
        return rostered(id) ? id : -1;
    return character_find ? character_find(text) : -1;
}
int Com_MatchModeFind(const char *text) {
    char slug[24];
    if (!text || !*text)
        return 0;
    slugify(text, slug, sizeof slug);
    if (!strcmp(slug, "1") || !strcmp(slug, "fragtag") || !strcmp(slug, "frag-tag"))
        return COM_MATCH_MODE_FRAG_TAG;
    const bool blood = !strcmp(slug, "2") || !strcmp(slug, "bloodlust");
    const bool lust = !strcmp(slug, "blood-lust") || !strcmp(slug, "individual");
    if (blood || lust)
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
    if (err && size) {
        if (snprintf(err, size, "%s: \"%s\"", what, value) < 0)
            err[0] = '\0';
    }
}
/* One seat of a list: "-" and "random" ask for the pick, anything else must be found. */
static bool parse_seat(const char *entry, int (*find)(const char *), int *out) {
    if (!strcmp(entry, "-") || !strcmp(entry, "random")) {
        *out = -1;
        return true;
    }
    *out = find(entry);
    return *out >= 0;
}
/* Copies the entry at *text up to its comma or end. False when it does not fit. */
static bool next_entry(const char **text, char *entry, size_t size) {
    const char *p = *text;
    size_t n = 0;
    while (*p && *p != ',' && n + 1 < size)
        entry[n++] = *p++;
    entry[n] = 0;
    *text = p;
    return !*p || *p == ',';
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
        if (!next_entry(&p, entry, sizeof entry) || count == COM_MATCH_SEATS ||
            !parse_seat(entry, find, &parsed[count])) {
            fail(err, err_size, what, value);
            return false;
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

/* The fields that hold one number from 0: the highest, the refusal and the member of the spec. */
typedef struct NumberField {
    int max;
    const char *refusal;
    size_t offset;
} NumberField;
static const NumberField number_fields[COM_MATCH_FIELDS] = {
    [COM_MATCH_FIELD_PLAYERS] = {COM_MATCH_HUMANS, "players take 0 to " COM_SEAT_LOCAL_MAX_TEXT,
                                 offsetof(Com_MatchSpec, players)},
    [COM_MATCH_FIELD_BOTS] = {COM_MATCH_SEATS, "bots take 0 to " COM_SEAT_MAX_TEXT, offsetof(Com_MatchSpec, bots)},
    [COM_MATCH_FIELD_DIFFICULTY] = {COM_MATCH_SKILL_MAX, "difficulty takes 0 to 4",
                                    offsetof(Com_MatchSpec, difficulty)},
    [COM_MATCH_FIELD_MINUTES] = {COM_MATCH_MINUTES_MAX, "minutes take 0 to 120", offsetof(Com_MatchSpec, minutes)},
    [COM_MATCH_FIELD_FRAGS] = {COM_MATCH_LIMIT_MAX, "limits take 0 to 999", offsetof(Com_MatchSpec, frag_limit)},
    [COM_MATCH_FIELD_TAGS] = {COM_MATCH_LIMIT_MAX, "limits take 0 to 999", offsetof(Com_MatchSpec, tag_limit)},
    [COM_MATCH_FIELD_VIEWPORTS] = {COM_MATCH_VIEWS, "viewports take 0 to " COM_SEAT_MAX_TEXT,
                                   offsetof(Com_MatchSpec, viewports)},
};

static bool set_number(Com_MatchSpec *spec, const NumberField *number, const char *value, char *err, size_t err_size) {
    int n;
    if (!Com_MatchParseInt(value, 0, number->max, &n)) {
        fail(err, err_size, number->refusal, value);
        return false;
    }
    memcpy((char *)spec + number->offset, &n, sizeof n);
    return true;
}
/* Takes a found id, or refuses the value where the find gave less than the least id. */
static bool set_found(int *member, int found, int least, const char *refusal, const char *value, char *err,
                      size_t err_size) {
    if (found < least) {
        fail(err, err_size, refusal, value);
        return false;
    }
    *member = found;
    return true;
}

bool Com_MatchSpecSet(Com_MatchSpec *spec, Com_MatchField field, const char *value, char *err, size_t err_size) {
    if (!spec || !value || !*value) {
        fail(err, err_size, "empty seed", value ? value : "");
        return false;
    }
    if ((unsigned)field < COM_MATCH_FIELDS && number_fields[field].refusal)
        return set_number(spec, &number_fields[field], value, err, err_size);
    switch (field) {
    case COM_MATCH_FIELD_MAP:
        return set_found(&spec->map, Com_MatchLevelFind(value), 0, "no such arena", value, err, err_size);
    case COM_MATCH_FIELD_MODE:
        return set_found(&spec->mode, Com_MatchModeFind(value), 1, "no such mode", value, err, err_size);
    case COM_MATCH_FIELD_CHARACTERS:
        return Com_MatchParseSeats(value, Com_MatchCharacterFind, spec->characters, "no such character list", err,
                                   err_size);
    case COM_MATCH_FIELD_WEAPONS:
        return Com_MatchParseSeats(value, Com_MatchWeaponFind, spec->weapons, "no such weapon list", err, err_size);
    default:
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
        if (vsnprintf(err, size, format, args) < 0)
            err[0] = '\0';
        va_end(args);
    }
    return false;
}
/* Whether a seat can hold a weapon number, -1 for its own weapons. */
static bool weapon_exists(int weapon) {
    const bool named = weapon < COM_MATCH_WEAPONS || source_weapon(weapon) != NULL;
    return weapon >= -1 && named;
}
static bool seats_valid(const Com_MatchSpec *spec, char *err, size_t err_size) {
    if (spec->players < 0 || spec->players > COM_MATCH_HUMANS)
        return refuse(err, err_size, "players %d is outside 0 to %d", spec->players, COM_MATCH_HUMANS);
    const bool demo_bots_off = spec->bots < COM_MATCH_BOTS_MIN || spec->bots > COM_MATCH_SEATS;
    if (spec->players == 0 && demo_bots_off)
        return refuse(err, err_size, "a demo seats %d to %d bots, not %d", COM_MATCH_BOTS_MIN, COM_MATCH_BOTS_MAX,
                      spec->bots);
    const bool match_bots_off = spec->bots < 0 || spec->bots > COM_MATCH_SEATS - spec->players;
    if (spec->players > 0 && match_bots_off)
        return refuse(err, err_size, "%d players seat 0 to %d bots, not %d", spec->players,
                      COM_MATCH_SEATS - spec->players, spec->bots);
    return true;
}
static bool rules_valid(const Com_MatchSpec *spec, char *err, size_t err_size) {
    if (spec->difficulty < 0 || spec->difficulty > COM_MATCH_SKILL_MAX)
        return refuse(err, err_size, "difficulty %d is outside 0 to 4", spec->difficulty);
    if (spec->minutes < 0 || spec->minutes > COM_MATCH_MINUTES_MAX)
        return refuse(err, err_size, "minutes %d is outside 0 to 120", spec->minutes);
    const bool frags_off = spec->frag_limit < 0 || spec->frag_limit > COM_MATCH_LIMIT_MAX;
    const bool tags_off = spec->tag_limit < 0 || spec->tag_limit > COM_MATCH_LIMIT_MAX;
    if (frags_off || tags_off)
        return refuse(err, err_size, "a limit is outside 0 to 999");
    return true;
}
static bool views_valid(const Com_MatchSpec *spec, char *err, size_t err_size) {
    if (spec->viewports < 0 || spec->viewports > COM_MATCH_VIEWS)
        return refuse(err, err_size, "viewports %d is outside 0 to %d", spec->viewports, COM_MATCH_VIEWS);
    if (spec->players == 0 && spec->viewports > spec->bots)
        return refuse(err, err_size, "%d cameras need %d bots, a demo has %d", spec->viewports, spec->viewports,
                      spec->bots);
    if (spec->players > 0 && spec->viewports > spec->players + spec->bots)
        return refuse(err, err_size, "%d views need %d fighters, the match has %d", spec->viewports, spec->viewports,
                      spec->players + spec->bots);
    return true;
}
static bool roster_valid(const Com_MatchSpec *spec, char *err, size_t err_size) {
    for (int i = 0; i < COM_MATCH_SEATS; ++i) {
        const int character = spec->characters[i];
        const bool absent = character != -1 && !rostered(character) && !source_character(character);
        if (absent)
            return refuse(err, err_size, "seat %d character %d does not exist", i + 1, spec->characters[i]);
        if (!weapon_exists(spec->weapons[i]))
            return refuse(err, err_size, "seat %d weapon %d does not exist", i + 1, spec->weapons[i]);
    }
    return true;
}
bool Com_MatchSpecValidate(const Com_MatchSpec *spec, char *err, size_t err_size) {
    if (!spec)
        return refuse(err, err_size, "no match spec");
    if (!Com_MatchLevelName(spec->map))
        return refuse(err, err_size, "arena %d is outside 0 to 35 and no pack holds it", spec->map);
    if (!Com_MatchModeName(spec->mode))
        return refuse(err, err_size, "no match plays mode %d", spec->mode);
    if (!seats_valid(spec, err, err_size))
        return false;
    if (!rules_valid(spec, err, err_size))
        return false;
    if (!views_valid(spec, err, err_size))
        return false;
    return roster_valid(spec, err, err_size);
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

static bool words_present(int argc, const char *const *argv) {
    for (int i = 0; i < argc; ++i)
        if (!argv[i])
            return false;
    return true;
}
/* The players and cameras words of the demo command. */
static bool demo_seats(Com_MatchSpec *work, int argc, const char *const *argv, char *err, size_t err_size) {
    int n;
    if (argc >= 1) {
        if (!Com_MatchParseInt(argv[0], COM_MATCH_BOTS_MIN, COM_MATCH_BOTS_MAX, &n))
            return refuse(err, err_size, "players take %d to %d: \"%s\"", COM_MATCH_BOTS_MIN, COM_MATCH_BOTS_MAX,
                          argv[0]);
        work->bots = n;
        work->viewports = 0; /* cameras left out: Com_MatchCameras counts them */
    } else if (work->bots < COM_MATCH_BOTS_MIN) {
        work->bots = COM_MATCH_FILL;
    }
    if (argc >= 2) {
        if (!Com_MatchParseInt(argv[1], COM_MATCH_CAMERAS_MIN, work->bots, &n))
            return refuse(err, err_size, "cameras take %d to %d: \"%s\"", COM_MATCH_CAMERAS_MIN, work->bots, argv[1]);
        work->viewports = n;
    }
    return true;
}
/* The arena and mode words of the demo command. */
static bool demo_place(Com_MatchSpec *work, int argc, const char *const *argv, char *err, size_t err_size) {
    if (argc >= 3) {
        work->map = Com_MatchLevelFind(argv[2]);
        if (work->map < 0)
            return refuse(err, err_size, "no such arena: \"%s\"", argv[2]);
    }
    if (argc >= 4) {
        work->mode = Com_MatchModeFind(argv[3]);
        if (!work->mode)
            return refuse(err, err_size, "no such mode: \"%s\"", argv[3]);
    }
    return true;
}
bool Com_MatchSpecDemoArgs(Com_MatchSpec *spec, int argc, const char *const *argv, char *err, size_t err_size) {
    Com_MatchSpec work;
    const bool bad_count = argc < 0 || argc > COM_MATCH_DEMO_ARGS;
    const bool no_words = argc && !argv;
    if (!spec || bad_count || no_words)
        return refuse(err, err_size, "usage: demo [players [cameras [arena [mode]]]]");
    if (!words_present(argc, argv))
        return refuse(err, err_size, "usage: demo [players [cameras [arena [mode]]]]");
    work = *spec;
    work.players = 0;
    if (!demo_seats(&work, argc, argv, err, err_size))
        return false;
    if (!demo_place(&work, argc, argv, err, err_size))
        return false;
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
        else if (snprintf(number, sizeof number, "%d", seats[i]) < 0)
            number[0] = '\0';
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
    } else if (snprintf(number, sizeof number, "%d", spec->map) < 0) {
        number[0] = '\0';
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

/* The index of the key, or KEYS for none. */
static size_t find_key(const char *key, size_t length) {
    size_t k = 0;
    while (k < KEYS && !(strlen(field_keys[k].key) == length && !memcmp(field_keys[k].key, key, length)))
        ++k;
    return k;
}
static bool set_copy(Com_MatchSpec *work, Com_MatchField field, const char *text, size_t length, char *err,
                     size_t err_size) {
    char *value = malloc(length + 1);
    if (!value)
        return refuse(err, err_size, "out of memory");
    memcpy(value, text, length);
    value[length] = '\0';
    bool ok = Com_MatchSpecSet(work, field, value, err, err_size);
    free(value);
    return ok;
}
/* One key=value word of a match text, from start up to end. */
static bool take_seed(Com_MatchSpec *work, bool *seen, const char *start, const char *end, char *err,
                      size_t err_size) {
    const char *equals = memchr(start, '=', (size_t)(end - start));
    const size_t k = equals ? find_key(start, (size_t)(equals - start)) : KEYS;
    if (k == KEYS || seen[k]) {
        const size_t token = (size_t)(end - start);
        const char *reason = k == KEYS ? "not a match seed" : "seed given twice";
        return refuse(err, err_size, "%s: \"%.*s\"", reason, token > INT_MAX ? INT_MAX : (int)token, start);
    }
    seen[k] = true;
    return set_copy(work, field_keys[k].field, equals + 1, (size_t)(end - equals) - 1, err, err_size);
}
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
        if (!take_seed(&work, seen, start, p, err, err_size))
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

/** Reads a boss of the cartridge or the number of a trial into a launch. */
static bool parse_cartridge_trial(Com_TrialSpec *work, const char *target, char *err, size_t err_size) {
    if (work->boss) {
        work->trial = Com_BossFind(target);
        return work->trial >= 0 || refuse(err, err_size, "no such boss: \"%s\"", target);
    }
    return Com_MatchParseInt(target, 0, COM_MATCH_LEVELS - 1, &work->trial) ||
           refuse(err, err_size, "no such trial: \"%s\"", target);
}

bool Com_TrialSpecParse(Com_TrialSpec *spec, bool boss, const char *target, const char *character, char *err,
                        size_t err_size) {
    Com_TrialSpec work = {.character = COM_TRIAL_CHARACTER_AUTO, .boss = boss};
    if (!spec || !target)
        return refuse(err, err_size, "no trial");
    if (!parse_cartridge_trial(&work, target, err, err_size))
        return false;
    if (character) {
        work.character = Com_MatchCharacterFind(character);
        const bool locked = work.character >= COM_TRIAL_LOCKED_FIRST && work.character <= COM_TRIAL_LOCKED_LAST;
        if (work.character < 0 || locked)
            return refuse(err, err_size, "no such trial character: \"%s\"", character);
    }
    *spec = work;
    return true;
}

