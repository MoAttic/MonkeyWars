/* SPDX-License-Identifier: GPL-3.0-or-later */
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L /* clock_gettime */
#endif
#include "cl_quick_match.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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

/* All 17 playable character ids from g_rewardItemTiers (0..14, 17, 18), ignoring profile unlock state. */
const int QuickMatch_Characters[QUICK_MATCH_CHARACTERS] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 17, 18,
};

static int (*character_melee_only)(int character);

void NativeQuickMatch_SetCharacterData(int (*melee_only)(int character))
{
    character_melee_only = melee_only;
}

void QuickMatch_CharacterWeights(int weights[QUICK_MATCH_CHARACTERS], int (*melee_only)(int character))
{
    int i;
    for (i = 0; i < QUICK_MATCH_CHARACTERS; ++i)
        weights[i] = melee_only && melee_only(QuickMatch_Characters[i]) ? QUICK_MATCH_WEIGHT_MELEE_ONLY
                                                                        : QUICK_MATCH_WEIGHT_FULL;
}

static QuickMatchChoices remembered;
static bool have_remembered;
static NativeQuickMatchSetup active_intro_setup;
static bool active_intro_enabled;
static int active_humans = 1;

void QuickMatchRandom_Seed(QuickMatchRandom *random, uint32_t seed)
{
    random->state = seed ? seed : 0x9e3779b9u; /* xorshift never leaves zero */
    random->last_arena = 0;
}

uint32_t QuickMatchRandom_Below(QuickMatchRandom *random, uint32_t count)
{
    uint32_t x = random->state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    random->state = x;
    return count ? x % count : 0;
}

void QuickMatch_Defaults(QuickMatchChoices *choices)
{
    memset(choices, 0, sizeof *choices);
    choices->skill = 2;
}

bool QuickMatch_ParseNumber(const char *text, int lo, int hi, int *value)
{
    long number = 0;
    if (!text || !*text) return false;
    for (; *text; ++text) {
        if (*text < '0' || *text > '9') return false;
        number = number * 10 + (*text - '0');
        if (number > hi) return false;
    }
    if (number < lo) return false;
    *value = (int)number;
    return true;
}

bool QuickMatch_SkillValid(const char *text)
{
    int ignored;
    return QuickMatch_ParseNumber(text, QUICK_MATCH_SKILL_MIN, QUICK_MATCH_SKILL_MAX, &ignored);
}

void QuickMatch_FromText(QuickMatchChoices *choices, const char *skill)
{
    QuickMatch_Defaults(choices);
    (void)QuickMatch_ParseNumber(skill, QUICK_MATCH_SKILL_MIN, QUICK_MATCH_SKILL_MAX, &choices->skill);
}

static const QuickMatchRule *pick_weighted_rule(QuickMatchRandom *random)
{
    uint32_t total = 0;
    uint32_t ticket;
    int i;
    for (i = 0; i < QUICK_MATCH_RULES; ++i) {
        if (QuickMatch_Rules[i].weight > 0) total += (uint32_t)QuickMatch_Rules[i].weight;
    }
    if (total == 0) return &QuickMatch_Rules[0];
    ticket = QuickMatchRandom_Below(random, total);
    for (i = 0; i < QUICK_MATCH_RULES; ++i) {
        const uint32_t weight = QuickMatch_Rules[i].weight > 0 ? (uint32_t)QuickMatch_Rules[i].weight : 0u;
        if (ticket < weight) return &QuickMatch_Rules[i];
        ticket -= weight;
    }
    return &QuickMatch_Rules[QUICK_MATCH_RULES - 1];
}

bool QuickMatch_Roll(QuickMatchRandom *random, const QuickMatchChoices *choices, int (*arena_count)(int kind),
                     NativeQuickMatchSetup *setup)
{
    const QuickMatchRule *rule = pick_weighted_rule(random);
    const int arenas = arena_count(rule->kind);
    int pool[QUICK_MATCH_CHARACTERS];
    int weights[QUICK_MATCH_CHARACTERS];
    int arena, i;
    if (arenas < 1) return false;
    if (arenas > 1 && random->last_arena >= 1 && random->last_arena <= arenas) {
        arena = 1 + (int)QuickMatchRandom_Below(random, (uint32_t)(arenas - 1));
        if (arena >= random->last_arena) ++arena;
    } else {
        arena = 1 + (int)QuickMatchRandom_Below(random, (uint32_t)arenas);
    }
    random->last_arena = arena;
    memset(setup, 0, sizeof *setup);
    setup->kind = rule->kind;
    setup->arena = arena;
    setup->minutes = rule->minutes;
    setup->frag_limit = rule->frag_limit;
    setup->tag_limit = rule->tag_limit;
    setup->bots = QUICK_MATCH_BOTS;
    setup->skill = choices->skill;
    memcpy(pool, QuickMatch_Characters, sizeof pool);
    QuickMatch_CharacterWeights(weights, character_melee_only);
    for (i = 0; i < QUICK_MATCH_COMBATANTS; ++i) {
        /* A weighted draw without replacement over the characters not yet seated. */
        uint32_t total = 0, ticket;
        int pick = i, k;
        for (k = i; k < QUICK_MATCH_CHARACTERS; ++k) total += (uint32_t)weights[k];
        ticket = QuickMatchRandom_Below(random, total);
        for (k = i; k < QUICK_MATCH_CHARACTERS; ++k) {
            if (ticket < (uint32_t)weights[k]) {
                pick = k;
                break;
            }
            ticket -= (uint32_t)weights[k];
        }
        {
            const int chosen = pool[pick];
            const int chosen_weight = weights[pick];
            pool[pick] = pool[i];
            weights[pick] = weights[i];
            weights[i] = chosen_weight;
            setup->characters[i] = chosen;
        }
    }
    memset(setup->weapons, 1, sizeof setup->weapons);
    snprintf(setup->rule, sizeof setup->rule, "%s", rule->label);
    return true;
}

void QuickMatch_Remember(const QuickMatchChoices *choices)
{
    remembered = *choices;
    have_remembered = true;
}

void NativeQuickMatch_LogPlayer(int character, int variant, const NativeQuickMatchSetup *setup)
{
    int on = 0, i;
    for (i = 0; i < NATIVE_QUICK_WEAPON_BYTES; ++i) on += setup->weapons[i] != 0;
    fprintf(stderr, "quick-match: player character %d variant %d, %d of %d weapon switches on, screen 25 next\n",
            character, variant, on, NATIVE_QUICK_WEAPON_BYTES);
}

/* One generator for the process. It is seeded from the clock at the first draw unless a seed was set before (a rig that needs
 * the starts to repeat from run to run). */
static QuickMatchRandom process_random;
static bool process_seeded;

void NativeQuickMatch_SetSeed(uint32_t seed)
{
    QuickMatchRandom_Seed(&process_random, seed);
    process_seeded = true;
}

int NativeQuickMatch_Roll(NativeQuickMatchSetup *setup, int (*arena_count)(int kind))
{
    QuickMatchRandom *random = &process_random;
    QuickMatchChoices now;
    if (!process_seeded) NativeQuickMatch_SetSeed((uint32_t)time(NULL) * 2654435761u ^ (uint32_t)clock());
    if (have_remembered) now = remembered;
    else QuickMatch_Defaults(&now);
    if (!QuickMatch_Roll(random, &now, arena_count, setup)) return 0;
    active_intro_setup = *setup;
    active_intro_enabled = true;
    fprintf(stderr, "quick-match: rule '%s' kind %d arena %d bots %d skill %d\n", setup->rule, setup->kind, setup->arena,
            setup->bots, setup->skill);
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
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) return 0;
    return (long long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
#endif
}

static long long countdown_now(void)
{
    return clock_ms ? clock_ms() : host_now_ms();
}

void NativeQuickMatch_SetClock(long long (*now_ms)(void))
{
    clock_ms = now_ms;
}

void NativeQuickMatch_StartNextGameCountdown(void)
{
    countdown_start_ms = countdown_now();
    countdown_running = true;
}

void NativeQuickMatch_StopNextGameCountdown(void)
{
    countdown_running = false;
}

int NativeQuickMatch_NextGameStep(char *label, int capacity)
{
    long long left_ms;
    int seconds;
    if (!countdown_running || !label || capacity < NATIVE_QUICK_NEXT_GAME_LABEL_CAPACITY) return NATIVE_QUICK_COUNTDOWN_IDLE;
    left_ms = NATIVE_QUICK_NEXT_GAME_SECONDS * 1000LL - (countdown_now() - countdown_start_ms);
    if (left_ms < 0) left_ms = 0;
    if (left_ms > NATIVE_QUICK_NEXT_GAME_SECONDS * 1000LL) left_ms = NATIVE_QUICK_NEXT_GAME_SECONDS * 1000LL;
    seconds = (int)((left_ms + 999) / 1000);
    snprintf(label, (size_t)capacity, "NEXT GAME (%d)", seconds);
    if (seconds > 0) return NATIVE_QUICK_COUNTDOWN_RUNNING;
    countdown_running = false;
    return NATIVE_QUICK_COUNTDOWN_LAUNCH;
}

void NativeQuickMatch_NoteHumans(int humans)
{
    if (humans >= 1 && humans <= QUICK_MATCH_COMBATANTS) active_humans = humans;
}

/* Redraws until the map or mode and the characters both differ from the running match, up to a fixed count of draws. A
 * draw never repeats the last arena, so a map change nearly always lands on the first draw. */
enum { QUICK_MATCH_SHUFFLE_DRAWS = 16 };
int NativeQuickMatch_Shuffle(NativeQuickMatchSetup *setup, int (*arena_count)(int kind), int *humans)
{
    const NativeQuickMatchSetup running = active_intro_setup;
    int draw;
    if (!active_intro_enabled) return 0;
    for (draw = 0; draw < QUICK_MATCH_SHUFFLE_DRAWS; ++draw) {
        if (!NativeQuickMatch_Roll(setup, arena_count)) return 0;
        if ((setup->kind != running.kind || setup->arena != running.arena) &&
            memcmp(setup->characters, running.characters, sizeof setup->characters) != 0)
            break;
    }
    setup->bots = QUICK_MATCH_COMBATANTS - active_humans;
    active_intro_setup = *setup;
    *humans = active_humans;
    return 1;
}

bool QuickMatch_FormatIntroLines(const NativeQuickMatchSetup *setup, char *mode_line, size_t mode_cap,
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
    snprintf(mode_line, mode_cap, "%s", mode_name);
    snprintf(desc_line, desc_cap, "%s", mode_desc);

    if (setup->frag_limit > 0 && setup->minutes > 0) {
        snprintf(limit_line, limit_cap, "%d FRAGS OR %d MIN", setup->frag_limit, setup->minutes);
    } else if (setup->frag_limit > 0) {
        snprintf(limit_line, limit_cap, "%d FRAG LIMIT", setup->frag_limit);
    } else if (setup->tag_limit > 0 && setup->minutes > 0) {
        snprintf(limit_line, limit_cap, "%d TAGS OR %d MIN", setup->tag_limit, setup->minutes);
    } else if (setup->tag_limit > 0) {
        snprintf(limit_line, limit_cap, "%d TAG LIMIT", setup->tag_limit);
    } else if (setup->minutes > 0) {
        snprintf(limit_line, limit_cap, "%d MINUTE LIMIT", setup->minutes);
    } else {
        snprintf(limit_line, limit_cap, "NO LIMIT");
    }
    return true;
}

void NativeQuickMatch_ClearIntroOverlay(void)
{
    active_intro_enabled = false;
}

int NativeQuickMatch_FormatIntroOverlay(char *mode_line, char *desc_line, char *limit_line, int capacity)
{
    if (!active_intro_enabled || capacity < 2) {
        return 0;
    }
    return QuickMatch_FormatIntroLines(&active_intro_setup, mode_line, (size_t)capacity, desc_line, (size_t)capacity,
                                       limit_line, (size_t)capacity)
               ? 1
               : 0;
}
