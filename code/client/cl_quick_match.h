/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RWE_QUICK_MATCH_H
#define RWE_QUICK_MATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* One Quickmatch match, drawn fresh on every start by code/client/cl_quick_match.c. The game side only reads it. */
enum {
    CL_QUICK_WEAPON_BYTES = 10,
    CL_QUICK_COMBATANTS = 4,
    CL_QUICK_CHARACTER_ROSTER = 17,
    NATIVE_QUICK_RULE_CAPACITY = 24,
    NATIVE_QUICK_INTRO_LINE_CAPACITY = 40
};
typedef struct CL_QuickMatchSetup {
    int kind;       /* the match type as g_currentResultMode.kind: 1 frag tag, 2 individual deathmatch */
    int arena;      /* the one based entry of that type's arena list */
    int minutes;    /* the time limit in minutes, 0 for none */
    int frag_limit; /* frags that win an individual match, 0 for none */
    int tag_limit;  /* tags that win a frag tag match, 0 for none */
    int bots;       /* 4 minus human players, 0 to 3 */
    int skill;      /* the bot rank, 0 easiest to 4 hardest */
    int characters[CL_QUICK_COMBATANTS]; /* deduplicated character ids from all 17: slot 0 human, 1..3 bots */
    unsigned char weapons[CL_QUICK_WEAPON_BYTES]; /* the multiplayer weapon switches, all on */
    char rule[NATIVE_QUICK_RULE_CAPACITY]; /* the win condition as the log names it */
} CL_QuickMatchSetup;

/* Draws a setup. arena_count(kind) is the number of entries in the kind's arena list. Returns 0 when it is refused. */
int CL_QuickMatch_Roll(CL_QuickMatchSetup *setup, int (*arena_count)(int kind));
/* Registers the reader of the character data the draw weighs: nonzero for a character whose weapon slots hold melee
 * weapons alone. A melee only character is drawn less often. */
void CL_QuickMatch_SetCharacterData(int (*melee_only)(int character));
/* Records how many humans play the running Quickmatch match, so Shuffle Match keeps them. */
void CL_QuickMatch_NoteHumans(int humans);
/* Next Match on the pause menu: draws a whole new setup (map, mode, characters, bots and loadouts) that differs from the
 * running Quickmatch match in its map or mode and in its characters, keeps the human count it was told, and gives the
 * other seats to bots. Returns 1 with the setup and the human count, 0 when no Quickmatch match runs. */
int CL_QuickMatch_Shuffle(CL_QuickMatchSetup *setup, int (*arena_count)(int kind), int *humans);
/* The results screen's NEXT GAME countdown: it starts at 15 and reaches 0 after 15 whole seconds read from the clock
 * (a function of milliseconds, the host's monotonic clock when NULL). Each step writes the row's label, "NEXT GAME (15)"
 * down to "NEXT GAME (0)", and reports CL_QUICK_COUNTDOWN_LAUNCH once, at 0, for the caller to start the next match. */
enum {
    CL_QUICK_NEXT_GAME_SECONDS = 15,
    NATIVE_QUICK_NEXT_GAME_LABEL_CAPACITY = 24,
    CL_QUICK_COUNTDOWN_IDLE = 0,
    CL_QUICK_COUNTDOWN_RUNNING = 1,
    CL_QUICK_COUNTDOWN_LAUNCH = 2
};
void CL_QuickMatch_SetClock(long long (*now_ms)(void));
void CL_QuickMatch_StartNextGameCountdown(void);
void CL_QuickMatch_StopNextGameCountdown(void);
int CL_QuickMatch_NextGameStep(char *label, int capacity);
/* Records the player's character and variant of the seated Quickmatch match in the log. */
void CL_QuickMatch_LogPlayer(int character, int variant, const CL_QuickMatchSetup *setup);
/* Clears the active Quickmatch intro overlay state when starting a non-Quickmatch match. */
void CL_QuickMatch_ClearIntroOverlay(void);
/* Formats the three intro lines (mode name, short description, frag/tag/time limit) for the active Quickmatch match.
 * Returns 1 when a Quickmatch match is active and all three lines were written, 0 otherwise. */
int CL_QuickMatch_FormatIntroOverlay(char *mode_line, char *desc_line, char *limit_line, int capacity);

/* The multiplayer rows' QUICKMATCH starts one player against three of the cartridge's bots in a match drawn at random.
 * The one remembered choice is the bot skill rank, an archived cvar (quick_match_cvars.h). Everything else is drawn
 * from the fixed set in QuickMatch_Rules. */
enum {
    QUICK_MATCH_BOTS = 3,
    QUICK_MATCH_COMBATANTS = CL_QUICK_COMBATANTS,
    QUICK_MATCH_CHARACTERS = CL_QUICK_CHARACTER_ROSTER,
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

void QuickMatch_Defaults(QuickMatchChoices *choices);
/* Whole decimal numbers only, inside lo..hi. */
bool QuickMatch_ParseNumber(const char *text, int lo, int hi, int *value);
bool QuickMatch_SkillValid(const char *text);
/* Builds the choices from the cvar text. False for a missing or invalid text, and the choices stay untouched. */
bool QuickMatch_FromText(QuickMatchChoices *choices, const char *skill);

/* Draws one match: a rule from the fixed set, a random arena of that rule's type, three bots at the remembered skill and
 * every weapon switch on. arena_count(kind) is the size of the type's arena list. False when the list is empty. */
bool QuickMatch_Roll(QuickMatchRandom *random, const QuickMatchChoices *choices, int (*arena_count)(int kind),
                     CL_QuickMatchSetup *setup);

/* Seeds the generator Quickmatch draws from, so the starts repeat from run to run. Without it the first draw seeds from the
 * clock. Only a rig sets one (debug_boot.c). */
void Dbg_QuickMatch_SetSeed(uint32_t seed);

/* The process copy the game side reads. The entry stores it once at startup. */
void QuickMatch_Remember(const QuickMatchChoices *choices);

/* Formats the three intro fly-through overlay lines beneath the arena name:
 * mode_line: game mode name, desc_line: short mode description, limit_line: frag, tag or time limit. */
bool QuickMatch_FormatIntroLines(const CL_QuickMatchSetup *setup, char *mode_line, size_t mode_cap,
                                 char *desc_line, size_t desc_cap, char *limit_line, size_t limit_cap);

#endif
