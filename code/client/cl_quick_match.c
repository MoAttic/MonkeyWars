/* SPDX-License-Identifier: GPL-3.0-or-later */
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
/* The host clock. Strict ISO C declares both headers whole, so no feature macro is needed. */
#include <sys/times.h>
#include <unistd.h>
#endif
#include "cl_quick_match.h"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The fixed set of approved discrete Quickmatch presets: Blood Lust (10, 15 or 20 frags; 3, 5 or 10 minutes) and
 * Frag Tag (5 or 10 tags; 5 or 10 minutes). A limit of 0 is no limit. The team and capture the flag types are left
 * out until balanced 2v2 team seating is wired. Blood Lust presets carry weight 6 each (36 of 40, 90 percent total)
 * while Frag Tag (Monkey Tag) presets carry weight 1 each (4 of 40, 10 percent total) so Monkey Tag appears rarely
 * while keeping all presets within each mode balanced. */
const QuickMatchRule QuickMatch_Rules[QUICK_MATCH_RULES] = {
    {"individual 10 frags", QUICK_MATCH_KIND_INDIVIDUAL, 0, 10, 0, 6},
    {"individual 15 frags", QUICK_MATCH_KIND_INDIVIDUAL, 0, 15, 0, 6},
    {"individual 20 frags", QUICK_MATCH_KIND_INDIVIDUAL, 0, 20, 0, 6},
    {"individual 3 minutes", QUICK_MATCH_KIND_INDIVIDUAL, 3, 0, 0, 6},
    {"individual 5 minutes", QUICK_MATCH_KIND_INDIVIDUAL, 5, 0, 0, 6},
    {"individual 10 minutes", QUICK_MATCH_KIND_INDIVIDUAL, 10, 0, 0, 6},
    {"frag tag 5 tags", QUICK_MATCH_KIND_FRAG_TAG, 0, 0, 5, 1},
    {"frag tag 10 tags", QUICK_MATCH_KIND_FRAG_TAG, 0, 0, 10, 1},
    {"frag tag 5 minutes", QUICK_MATCH_KIND_FRAG_TAG, 5, 0, 0, 1},
    {"frag tag 10 minutes", QUICK_MATCH_KIND_FRAG_TAG, 10, 0, 0, 1},
};

/* All 17 playable cartridge characters from g_rewardItemTiers (0..14, 17, 18), ignoring profile unlock state. */
const int QuickMatch_Characters[QUICK_MATCH_CHARACTERS] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 17, 18,
};

static int (*character_melee_only)(int character);
static int (*pack_fighter_count)(void);
static int (*pack_fighter_number)(int place);

void CL_QuickMatch_SetCharacterData(int (*melee_only)(int character))
{
    character_melee_only = melee_only;
}

void CL_QuickMatch_SetPackFighters(int (*count)(void), int (*number)(int place))
{
    pack_fighter_count = count;
    pack_fighter_number = number;
}

void QuickMatch_CharacterWeights(int weights[QUICK_MATCH_CHARACTERS], int (*melee_only)(int character))
{
    int i;
    for (i = 0; i < QUICK_MATCH_CHARACTERS; ++i)
        weights[i] = melee_only && melee_only(QuickMatch_Characters[i]) ? QUICK_MATCH_WEIGHT_MELEE_ONLY
                                                                        : QUICK_MATCH_WEIGHT_FULL;
}

static CL_QuickMatchSetup active_intro_setup;
static bool active_intro_enabled;
static int active_humans = 1;

/* A number in 0 to count - 1. An empty range stops the program. */
static uint32_t draw_below(MoTechRng *random, uint32_t count)
{
    uint32_t ticket;
    if (motech_rng_range_u32(random, 0, count, &ticket) != MOTECH_OK) {
        (void)fprintf(stderr, "quick-match: no number can be drawn below %u\n", (unsigned)count);
        abort();
    }
    return ticket;
}

void QuickMatch_Defaults(QuickMatchChoices *choices)
{
    memset(choices, 0, sizeof *choices);
    choices->skill = 2;
}

bool QuickMatch_FromText(QuickMatchChoices *choices, const char *skill)
{
    int number = 0;
    if (!choices || !skill || !*skill) return false;
    for (; *skill; ++skill) {
        if (*skill < '0' || *skill > '9') return false;
        number = number * 10 + (*skill - '0');
        if (number > QUICK_MATCH_SKILL_MAX) return false;
    }
    if (number < QUICK_MATCH_SKILL_MIN) return false;
    choices->skill = number;
    return true;
}

static const QuickMatchRule *pick_weighted_rule(MoTechRng *random)
{
    uint32_t total = 0;
    uint32_t ticket;
    int i;
    for (i = 0; i < QUICK_MATCH_RULES; ++i) total += (uint32_t)QuickMatch_Rules[i].weight;
    ticket = draw_below(random, total);
    /* The ticket is below the total, so the last rule takes whatever the earlier ones leave. */
    for (i = 0; i < QUICK_MATCH_RULES - 1 && ticket >= (uint32_t)QuickMatch_Rules[i].weight; ++i)
        ticket -= (uint32_t)QuickMatch_Rules[i].weight;
    return &QuickMatch_Rules[i];
}

/* The number of the fighter at a place of the pool: the characters of the cartridge, then the pack fighters. -1 for a pack
 * fighter that did not load. */
static int fighter_at(int place)
{
    return place < QUICK_MATCH_CHARACTERS ? QuickMatch_Characters[place]
                                          : pack_fighter_number(place - QUICK_MATCH_CHARACTERS);
}

/* The weight of a place of the pool, 0 when its fighter did not load or is one of the fighters taken. */
static uint32_t fighter_weight(int place, const int *weights, const int *taken, int count)
{
    const int number = fighter_at(place);
    int i;
    if (number < 0) return 0;
    for (i = 0; i < count; ++i)
        if (taken[i] == number) return 0;
    return place < QUICK_MATCH_CHARACTERS ? (uint32_t)weights[place] : (uint32_t)QUICK_MATCH_WEIGHT_FULL;
}

/* A weighted draw without replacement over the whole pool of fighters. No seat gets one of the barred fighters, of which
 * there are QUICK_MATCH_COMBATANTS at most. */
static void draw_fighters(MoTechRng *random, int characters[QUICK_MATCH_COMBATANTS], const int *barred, int bars)
{
    const int places = QUICK_MATCH_CHARACTERS + (pack_fighter_count ? pack_fighter_count() : 0);
    int weights[QUICK_MATCH_CHARACTERS];
    int taken[2 * QUICK_MATCH_COMBATANTS];
    int seat, i, count = 0;
    QuickMatch_CharacterWeights(weights, character_melee_only);
    for (i = 0; i < bars; ++i) taken[count++] = barred[i];
    for (seat = 0; seat < QUICK_MATCH_COMBATANTS; ++seat) {
        uint32_t total = 0, ticket, weight;
        int place = 0;
        for (i = 0; i < places; ++i) total += fighter_weight(i, weights, taken, count);
        ticket = draw_below(random, total);
        /* The ticket is below the total, so it falls on a place of the pool. */
        weight = fighter_weight(place, weights, taken, count);
        while (ticket >= weight) {
            ticket -= weight;
            weight = fighter_weight(++place, weights, taken, count);
        }
        characters[seat] = fighter_at(place);
        taken[count++] = characters[seat];
    }
}

/* Two different numbers below count, every ordered pair equally likely. */
static void draw_pair(MoTechRng *random, uint32_t count, int pair[2])
{
    pair[0] = (int)draw_below(random, count);
    pair[1] = (int)draw_below(random, count - 1);
    if (pair[1] >= pair[0]) ++pair[1];
}

/* One loadout. Every one a player can build on the loadout page is equally likely. */
static void draw_rack(MoTechRng *random, int rack[CL_QUICK_RACK_COLUMNS])
{
    draw_pair(random, CL_QUICK_RACK_MAIN, &rack[0]);
    draw_pair(random, CL_QUICK_RACK_SPECIAL, &rack[2]);
    rack[4] = (int)draw_below(random, CL_QUICK_RACK_HEAVY);
}

/* Whether two pairs hold the same two numbers in either order. */
static bool same_pair(const int a[2], const int b[2])
{
    return (a[0] == b[0] && a[1] == b[1]) || (a[0] == b[1] && a[1] == b[0]);
}

/* Whether two loadouts hold the same five weapons, on whichever keys. */
static bool same_weapons(const int a[CL_QUICK_RACK_COLUMNS], const int b[CL_QUICK_RACK_COLUMNS])
{
    return same_pair(&a[0], &b[0]) && same_pair(&a[2], &b[2]) && a[4] == b[4];
}

/* Whether any seat holds the same five weapons in two setups. */
static bool any_seat_keeps_weapons(const CL_QuickMatchSetup *a, const CL_QuickMatchSetup *b)
{
    int i;
    for (i = 0; i < QUICK_MATCH_COMBATANTS; ++i)
        if (same_weapons(a->racks[i], b->racks[i])) return true;
    return false;
}

bool QuickMatch_Roll(MoTechRng *random, int *last_arena, const QuickMatchChoices *choices,
                     int (*arena_count)(int kind), CL_QuickMatchSetup *setup)
{
    const QuickMatchRule *rule;
    int arenas, arena, i;
    if (!random || !last_arena || !choices || !arena_count || !setup) return false;
    if (choices->skill < QUICK_MATCH_SKILL_MIN || choices->skill > QUICK_MATCH_SKILL_MAX) return false;
    rule = pick_weighted_rule(random);
    arenas = arena_count(rule->kind);
    if (arenas < 1) return false;
    if (arenas > 1 && *last_arena >= 1 && *last_arena <= arenas) {
        arena = 1 + (int)draw_below(random, (uint32_t)(arenas - 1));
        if (arena >= *last_arena) ++arena;
    } else {
        arena = 1 + (int)draw_below(random, (uint32_t)arenas);
    }
    *last_arena = arena;
    memset(setup, 0, sizeof *setup);
    setup->kind = rule->kind;
    setup->arena = arena;
    setup->minutes = rule->minutes;
    setup->frag_limit = rule->frag_limit;
    setup->tag_limit = rule->tag_limit;
    setup->bots = QUICK_MATCH_BOTS;
    setup->skill = choices->skill;
    draw_fighters(random, setup->characters, nullptr, 0);
    for (i = 0; i < QUICK_MATCH_COMBATANTS; ++i) draw_rack(random, setup->racks[i]);
    memset(setup->weapons, 1, sizeof setup->weapons);
    /* Every label is a string of the fixed rule table and shorter than the field. */
    (void)snprintf(setup->rule, sizeof setup->rule, "%s", rule->label);
    return true;
}

void CL_QuickMatch_LogPlayer(int character, int variant, const CL_QuickMatchSetup *setup)
{
    const int *rack;
    if (!setup) return;
    if (character < 0) {
        (void)fputs("quick-match: bots alone, screen 25 next\n", stderr);
        return;
    }
    rack = setup->racks[0];
    (void)fprintf(stderr, "quick-match: player character %d variant %d, rack %d %d %d %d %d, screen 25 next\n", character,
                  variant, rack[0], rack[1], rack[2], rack[3], rack[4]);
}

/* The arena of the process's last draw, 0 before the first. */
static int process_last_arena;

int CL_QuickMatch_Roll(CL_QuickMatchSetup *setup, int (*arena_count)(int kind))
{
    MoTechRng *random = Com_RngLocal(COM_RNG_QUICKMATCH);
    QuickMatchChoices now;
    int i;
    QuickMatch_Defaults(&now);
    if (!QuickMatch_Roll(random, &process_last_arena, &now, arena_count, setup)) return 0;
    /* Before the first setup the record is zeros, which no draw gives: a pair never repeats a number. */
    for (i = 0; i < QUICK_MATCH_COMBATANTS; ++i)
        while (same_weapons(setup->racks[i], active_intro_setup.racks[i])) draw_rack(random, setup->racks[i]);
    active_intro_setup = *setup;
    active_intro_enabled = true;
    (void)fprintf(stderr, "quick-match: rule '%s' kind %d arena %d bots %d skill %d\n", setup->rule, setup->kind,
                  setup->arena, setup->bots, setup->skill);
    return 1;
}

/* The demo's stream, the seed that started it and the demo drawn last. A kind below 0 stands for none. */
static MoTechRng attract_random;
static uint64_t attract_seed;
static bool attract_seeded;
static CL_AttractDraw attract_last;

/* One of the four match types, never the one before. */
static int draw_attract_kind(int before)
{
    const uint32_t kinds = QUICK_MATCH_KIND_TEAM + 1;
    if (before < 0) return (int)draw_below(&attract_random, kinds);
    const int kind = (int)draw_below(&attract_random, kinds - 1);
    return kind >= before ? kind + 1 : kind;
}

/* A level of the type's arenas, never the one before unless it is the only one. */
static int draw_attract_level(int kind, int arenas, int before, int (*arena_level)(int kind, int arena))
{
    int barred = 0;
    int arena;
    for (arena = 1; arena <= arenas && !barred; ++arena)
        if (arena_level(kind, arena) == before) barred = arena;
    if (!barred || arenas < 2) return arena_level(kind, 1 + (int)draw_below(&attract_random, (uint32_t)arenas));
    arena = 1 + (int)draw_below(&attract_random, (uint32_t)(arenas - 1));
    return arena_level(kind, arena >= barred ? arena + 1 : arena);
}

/* A set of weapon switches with CL_ATTRACT_WEAPONS_MIN on at least, never the set before. */
static void draw_attract_weapons(unsigned char weapons[CL_QUICK_WEAPON_BYTES],
                                 const unsigned char before[CL_QUICK_WEAPON_BYTES])
{
    int i, on;
    do {
        const uint32_t set = draw_below(&attract_random, 1U << (unsigned)CL_QUICK_WEAPON_BYTES);
        for (i = 0, on = 0; i < CL_QUICK_WEAPON_BYTES; ++i) {
            weapons[i] = (unsigned char)(set >> (unsigned)i & 1U);
            on += weapons[i];
        }
    } while (on < CL_ATTRACT_WEAPONS_MIN || memcmp(weapons, before, CL_QUICK_WEAPON_BYTES) == 0);
}

int CL_Attract_Roll(CL_AttractDraw *draw, uint64_t seed, int (*arena_count)(int kind),
                    int (*arena_level)(int kind, int arena))
{
    CL_AttractDraw next = {0};
    int i;
    if (!draw || !arena_count || !arena_level) return 0;
    for (i = 0; i <= QUICK_MATCH_KIND_TEAM; ++i)
        if (arena_count(i) < 1) return 0;
    if (!attract_seeded || seed != attract_seed) {
        motech_rng_seed(&attract_random, seed, motech_rng_key("monkeywars.attract"));
        attract_seed = seed;
        attract_seeded = true;
        attract_last = (CL_AttractDraw){.kind = -1, .level = -1};
    }
    next.kind = draw_attract_kind(attract_last.kind);
    next.level = draw_attract_level(next.kind, arena_count(next.kind), attract_last.level, arena_level);
    const bool teams = next.kind == QUICK_MATCH_KIND_CTF || next.kind == QUICK_MATCH_KIND_TEAM;
    next.bots = teams ? QUICK_MATCH_COMBATANTS
                      : CL_ATTRACT_BOTS_MIN +
                            (int)draw_below(&attract_random, QUICK_MATCH_COMBATANTS - CL_ATTRACT_BOTS_MIN + 1);
    next.views = 1 + (int)draw_below(&attract_random, CL_ATTRACT_VIEWS_MAX);
    /* The fighters the demo before showed sit this one out. */
    draw_fighters(&attract_random, next.characters, attract_last.characters, attract_last.bots);
    for (i = 0; i < QUICK_MATCH_COMBATANTS; ++i)
        next.costumes[i] = (int)draw_below(&attract_random, CL_ATTRACT_COSTUMES);
    draw_attract_weapons(next.weapons, attract_last.weapons);
    attract_last = next;
    *draw = next;
    (void)fprintf(stderr, "attract: kind %d level %d bots %d fighters %d %d %d %d\n", next.kind, next.level, next.bots,
                  next.characters[0], next.characters[1], next.characters[2], next.characters[3]);
    return 1;
}

static long long (*clock_ms)(void);
static bool countdown_running;
static long long countdown_start_ms;

static long long host_now_ms(void)
{
#if defined(_WIN32)
    return (long long)GetTickCount64();
#else
    /* times() counts clock ticks from an arbitrary point and never steps back. The count wraps, on 32 bit builds soon
     * after boot, so the ticks between two reads are added up unsigned. */
    static unsigned long last;
    static unsigned long long ticks;
    struct tms used;
    const unsigned long now = (unsigned long)times(&used);
    const long per_second = sysconf(_SC_CLK_TCK);
    if (per_second <= 0) {
        (void)fputs("quick-match: the clock tick rate cannot be read\n", stderr);
        abort();
    }
    ticks += now - last;
    last = now;
    return (long long)(ticks * 1000 / (unsigned long long)per_second);
#endif
}

static long long countdown_now(void)
{
    return clock_ms ? clock_ms() : host_now_ms();
}

void CL_QuickMatch_SetClock(long long (*now_ms)(void))
{
    clock_ms = now_ms;
}

void CL_QuickMatch_StartNextGameCountdown(void)
{
    countdown_start_ms = countdown_now();
    countdown_running = true;
}

void CL_QuickMatch_StopNextGameCountdown(void)
{
    countdown_running = false;
}

int CL_QuickMatch_NextGameStep(char *label, int capacity)
{
    long long left_ms;
    int seconds;
    if (!countdown_running || !label || capacity < NATIVE_QUICK_NEXT_GAME_LABEL_CAPACITY) return CL_QUICK_COUNTDOWN_IDLE;
    left_ms = CL_QUICK_NEXT_GAME_SECONDS * 1000LL - (countdown_now() - countdown_start_ms);
    if (left_ms < 0) left_ms = 0;
    if (left_ms > CL_QUICK_NEXT_GAME_SECONDS * 1000LL) left_ms = CL_QUICK_NEXT_GAME_SECONDS * 1000LL;
    seconds = (int)((left_ms + 999) / 1000);
    (void)snprintf(label, (size_t)capacity, "NEXT GAME (%d)", seconds); /* the capacity check covers every count */
    if (seconds > 0) return CL_QUICK_COUNTDOWN_RUNNING;
    countdown_running = false;
    return CL_QUICK_COUNTDOWN_LAUNCH;
}

void CL_QuickMatch_NoteHumans(int humans)
{
    if (humans >= 0 && humans <= QUICK_MATCH_COMBATANTS) active_humans = humans;
}

int CL_QuickMatch_Humans(void)
{
    return active_humans;
}

/* Redraws until the map or mode, the characters and the weapons of every seat differ from the running match, up to a fixed
 * count of draws. A draw never repeats the last arena or loadout, so the first draw nearly always lands. */
enum { QUICK_MATCH_SHUFFLE_DRAWS = 16 };
int CL_QuickMatch_Shuffle(CL_QuickMatchSetup *setup, int (*arena_count)(int kind), int *humans)
{
    const CL_QuickMatchSetup running = active_intro_setup;
    int draw;
    if (!active_intro_enabled || !setup || !humans) return 0;
    for (draw = 0; draw < QUICK_MATCH_SHUFFLE_DRAWS; ++draw) {
        if (!CL_QuickMatch_Roll(setup, arena_count)) {
            active_intro_setup = running;
            return 0;
        }
        if ((setup->kind != running.kind || setup->arena != running.arena) &&
            memcmp(setup->characters, running.characters, sizeof setup->characters) != 0 &&
            !any_seat_keeps_weapons(setup, &running))
            break;
    }
    setup->bots = QUICK_MATCH_COMBATANTS - active_humans;
    active_intro_setup = *setup;
    *humans = active_humans;
    return 1;
}

bool QuickMatch_FormatIntroLines(const CL_QuickMatchSetup *setup, char *mode_line, size_t mode_cap,
                                 char *desc_line, size_t desc_cap, char *limit_line, size_t limit_cap)
{
    const char *mode_name;
    const char *mode_desc;

    if (!setup || !mode_line || !desc_line || !limit_line || mode_cap < 2 || desc_cap < 2 || limit_cap < 2) {
        return false;
    }
    switch (setup->kind) {
    case QUICK_MATCH_KIND_CTF:
        mode_name = "CAPTURE THE FLAG";
        mode_desc = "CAPTURE THE ENEMY FLAG";
        break;
    case QUICK_MATCH_KIND_FRAG_TAG:
        mode_name = "FRAG TAG";
        mode_desc = "HUNT THE MONKEY TO SCORE";
        break;
    case QUICK_MATCH_KIND_INDIVIDUAL:
        mode_name = "BLOOD LUST";
        mode_desc = "FREE FOR ALL DEATHMATCH";
        break;
    case QUICK_MATCH_KIND_TEAM:
        mode_name = "TEAM BLOOD LUST";
        mode_desc = "TEAM DEATHMATCH";
        break;
    default:
        return false;
    }
    int limit_length;
    if (setup->frag_limit > 0 && setup->minutes > 0) {
        limit_length = snprintf(limit_line, limit_cap, "%d FRAGS OR %d MIN", setup->frag_limit, setup->minutes);
    } else if (setup->frag_limit > 0) {
        limit_length = snprintf(limit_line, limit_cap, "%d FRAG LIMIT", setup->frag_limit);
    } else if (setup->tag_limit > 0 && setup->minutes > 0) {
        limit_length = snprintf(limit_line, limit_cap, "%d TAGS OR %d MIN", setup->tag_limit, setup->minutes);
    } else if (setup->tag_limit > 0) {
        limit_length = snprintf(limit_line, limit_cap, "%d TAG LIMIT", setup->tag_limit);
    } else if (setup->minutes > 0) {
        limit_length = snprintf(limit_line, limit_cap, "%d MINUTE LIMIT", setup->minutes);
    } else {
        limit_length = snprintf(limit_line, limit_cap, "NO LIMIT");
    }
    const int mode_length = snprintf(mode_line, mode_cap, "%s", mode_name);
    const int desc_length = snprintf(desc_line, desc_cap, "%s", mode_desc);
    return limit_length >= 0 && (size_t)limit_length < limit_cap && mode_length >= 0 &&
           (size_t)mode_length < mode_cap && desc_length >= 0 && (size_t)desc_length < desc_cap;
}

void CL_QuickMatch_ClearIntroOverlay(void)
{
    active_intro_enabled = false;
}

int CL_QuickMatch_FormatIntroOverlay(char *mode_line, char *desc_line, char *limit_line, int capacity)
{
    if (!active_intro_enabled || capacity < 2) {
        return 0;
    }
    return QuickMatch_FormatIntroLines(&active_intro_setup, mode_line, (size_t)capacity, desc_line, (size_t)capacity,
                                       limit_line, (size_t)capacity)
               ? 1
               : 0;
}
