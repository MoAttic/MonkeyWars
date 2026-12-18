/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RWE_QUICK_MATCH_H
#define RWE_QUICK_MATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "../../game/include/PORT/NATIVE_OPTIONS.H"

/* The multiplayer rows' QUICKPLAY starts one player against three of the cartridge's bots in a match drawn at random.
 * The one remembered choice is the bot skill rank, an archived cvar (quick_match_cvars.h). Everything else is drawn
 * from the fixed set in QuickMatch_Rules. */
enum {
    QUICK_MATCH_BOTS = 3,
    QUICK_MATCH_COMBATANTS = NATIVE_QUICK_COMBATANTS,
    QUICK_MATCH_CHARACTERS = NATIVE_QUICK_CHARACTER_ROSTER,
    QUICK_MATCH_SKILL_MIN = 0, /* the five ranks the match options page offers, easiest first */
    QUICK_MATCH_SKILL_MAX = 4,
    QUICK_MATCH_KIND_CTF = 0,
    QUICK_MATCH_KIND_FRAG_TAG = 1, /* g_currentResultMode.kind, as Stage_StartConfiguredMatch switches on it */
    QUICK_MATCH_KIND_INDIVIDUAL = 2,
    QUICK_MATCH_KIND_TEAM = 3,
    QUICK_MATCH_RULES = 10,
    QUICK_MATCH_WEIGHT_FULL = 4,      /* a character that carries a ranged weapon */
    QUICK_MATCH_WEIGHT_MELEE_ONLY = 1 /* a character whose weapon slots hold melee weapons alone */
};

typedef struct QuickMatchChoices {
    int skill;
} QuickMatchChoices;

/* One entry of the fixed set: a match type, one of its win conditions, and its relative selection weight. */
typedef struct QuickMatchRule {
    const char *label;
    int kind;
    int minutes;
    int frag_limit;
    int tag_limit;
    int weight;
} QuickMatchRule;
extern const QuickMatchRule QuickMatch_Rules[QUICK_MATCH_RULES];
/* All 17 playable character ids, eligible in Quickmatch regardless of profile unlock state. */
extern const int QuickMatch_Characters[QUICK_MATCH_CHARACTERS];

/* A small seeded generator so a start can be repeated. */
typedef struct QuickMatchRandom {
    uint32_t state;
    int last_arena;
} QuickMatchRandom;
void QuickMatchRandom_Seed(QuickMatchRandom *random, uint32_t seed);
/* A number in 0 to count - 1. */
uint32_t QuickMatchRandom_Below(QuickMatchRandom *random, uint32_t count);

/* The weight table, one entry per QuickMatch_Characters entry, read from the character data through melee_only (nonzero
 * for a character whose weapon slots hold melee weapons alone). A NULL reader weighs every character the same. There is
 * no cap: a weight only sets how often the character is drawn. */
void QuickMatch_CharacterWeights(int weights[QUICK_MATCH_CHARACTERS], int (*melee_only)(int character));
/* The map after arena in the type's series of count arenas, wrapping to the first. 0 when the series is empty. */
int QuickMatch_NextArena(int arena, int count);

void QuickMatch_Defaults(QuickMatchChoices *choices);
/* Whole decimal numbers only, inside lo..hi. */
bool QuickMatch_ParseNumber(const char *text, int lo, int hi, int *value);
bool QuickMatch_SkillValid(const char *text);
/* Builds the choices from the cvar text. A missing or invalid text keeps its default. */
void QuickMatch_FromText(QuickMatchChoices *choices, const char *skill);

/* Draws one match: a rule from the fixed set, a random arena of that rule's type, three bots at the remembered skill and
 * every weapon switch on. arena_count(kind) is the size of the type's arena list. False when the list is empty. */
bool QuickMatch_Roll(QuickMatchRandom *random, const QuickMatchChoices *choices, int (*arena_count)(int kind),
                     NativeQuickMatchSetup *setup);

/* Seeds the generator Quickplay draws from, so the starts repeat from run to run. Without it the first draw seeds from the
 * clock. Only a rig sets one (debug_boot.c). */
void NativeQuickMatch_SetSeed(uint32_t seed);

/* The process copy the game side reads. The entry stores it once at startup. */
void QuickMatch_Remember(const QuickMatchChoices *choices);

/* Formats the three intro fly-through overlay lines beneath the arena name:
 * mode_line: game mode name, desc_line: short mode description, limit_line: frag, tag or time limit. */
bool QuickMatch_FormatIntroLines(const NativeQuickMatchSetup *setup, char *mode_line, size_t mode_cap,
                                 char *desc_line, size_t desc_cap, char *limit_line, size_t limit_cap);

#endif
