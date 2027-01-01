/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RWE_QUICK_MATCH_H
#define RWE_QUICK_MATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "motech/rng.h"
#include "qcommon/com_seat.h"

/* One Quickmatch match, drawn fresh on every start by code/client/cl_quick_match.c. The game side only reads it. */
enum {
    CL_QUICK_WEAPON_BYTES = 10,
    CL_QUICK_RACK_WEAPONS = 5, /* the weapons of a drawn loadout, the first of them in hand */
    CL_QUICK_RACK_POOL = 15,   /* the weapons of the cartridge it is drawn from: every item of the loadout page */
    CL_QUICK_COMBATANTS = COM_SEAT_MAX, /* the most fighters of a match, so many are drawn each time */
    CL_QUICK_CHARACTER_ROSTER = 17,
    NATIVE_QUICK_RULE_CAPACITY = 24,
    NATIVE_QUICK_INTRO_LINE_CAPACITY = 40
};
typedef struct CL_QuickMatchSetup {
    int kind;       /* the match type as g_currentResultMode.kind: 1 frag tag, 2 individual deathmatch */
    int arena;      /* the one based place of the arena among those the match type plays on */
    int minutes;    /* the time limit in minutes, 0 for none */
    int frag_limit; /* frags that win an individual match, 0 for none */
    int tag_limit;  /* tags that win a frag tag match, 0 for none */
    int bots;       /* the bots beside the humans */
    int skill;      /* the bot rank, 0 easiest to 4 hardest */
    int characters[CL_QUICK_COMBATANTS]; /* fighter numbers, cartridge and pack: the humans, then the bots. None twice while another is free */
    /* The drawn loadout of each seat: different places, from 0, in the order Equip_ArmDrawn counts the loadout page. */
    int racks[CL_QUICK_COMBATANTS][CL_QUICK_RACK_WEAPONS];
    unsigned char weapons[CL_QUICK_WEAPON_BYTES]; /* the multiplayer weapon switches, all on */
    char rule[NATIVE_QUICK_RULE_CAPACITY]; /* the win condition as the log names it */
} CL_QuickMatchSetup;

/* Draws a setup at the default bot skill. arena_count(kind) is the number of arenas the kind may play. No seat gets the
 * same five weapons as in the setup before. Returns 0, with the setup untouched, without a setup or a reader and when the
 * drawn kind has no arena. */
int CL_QuickMatch_Roll(CL_QuickMatchSetup *setup, int (*arena_count)(int kind));
/* Registers the reader of the level of a one based arena of a match type. Each type numbers its own arenas, so the draw compares
 * levels to keep an arena from coming twice in a row. Without a reader it compares the numbers. */
void CL_QuickMatch_SetArenaLevels(int (*level)(int kind, int arena));
/* Registers the reader of the character data the draw weighs: nonzero for a character whose weapon slots hold melee
 * weapons alone. A melee only character is drawn less often. */
void CL_QuickMatch_SetCharacterData(int (*melee_only)(int character));
/* Registers the pack fighters the draw takes beside the 17 of the cartridge: how many the packs bring, and the number of
 * one by its place from 0, -1 for one that did not load and is never drawn. NULL readers leave the cartridge alone. */
void CL_QuickMatch_SetPackFighters(int (*count)(void), int (*number)(int place));
/* Registers how many open pack weapons a loadout is drawn from beside the CL_QUICK_RACK_POOL items of the loadout page. Their
 * places follow the last item. A NULL reader leaves the page alone. */
void CL_QuickMatch_SetPackWeapons(int (*count)(void));
/* Records the humans and the bots of the running Quickmatch match, so Shuffle Match and the next match keep them. Counts below
 * zero and more than CL_QUICK_COMBATANTS together are ignored. */
void CL_QuickMatch_NoteFighters(int humans, int bots);
/* The humans of the running Quickmatch match as last recorded, 1 before the first record. */
int CL_QuickMatch_Humans(void);
/* The bots of that match, QUICK_MATCH_BOTS before the first record. */
int CL_QuickMatch_Bots(void);
/* Skip Map on the pause menu: draws a whole new setup (map, mode, characters, bots and loadouts), redrawing up to 16
 * times for one that differs from the running Quickmatch match in its map or mode, in its characters and in the weapons of
 * every seat, and keeps the humans and the bots it was told. Returns 1 with the setup and the human
 * count, 0 when no Quickmatch match runs or a draw is refused; the running match then stays the one recorded. */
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
/* Records the player's character and variant of the seated Quickmatch match in the log. A character of -1 records a match
 * of bots alone. */
void CL_QuickMatch_LogPlayer(int character, int variant, const CL_QuickMatchSetup *setup);
/* Clears the active Quickmatch intro overlay state when starting a non-Quickmatch match. */
void CL_QuickMatch_ClearIntroOverlay(void);
/* Formats the three intro lines (mode name, short description, frag/tag/time limit) for the active Quickmatch match.
 * Returns 1 when a Quickmatch match is active and all three lines were written whole, 0 otherwise. */
int CL_QuickMatch_FormatIntroOverlay(char *mode_line, char *desc_line, char *limit_line, int capacity);

/* The multiplayer rows' QUICKMATCH starts one player against three of the cartridge's bots in a match drawn at random.
 * The one choice is the bot skill rank. Everything else is drawn from the fixed set in QuickMatch_Rules. */
enum {
    QUICK_MATCH_BOTS = 3, /* beside one human, until a match is set up with others */
    QUICK_MATCH_COMBATANTS = CL_QUICK_COMBATANTS,
    QUICK_MATCH_CHARACTERS = CL_QUICK_CHARACTER_ROSTER,
    QUICK_MATCH_SKILL_MIN = 0, /* the five ranks the match options page offers, easiest first */
    QUICK_MATCH_SKILL_MAX = 4,
    QUICK_MATCH_KIND_CTF = 0,
    QUICK_MATCH_KIND_FRAG_TAG = 1, /* g_currentResultMode.kind, as Modes_Cartridge numbers it */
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
/* All 17 playable cartridge characters, eligible in Quickmatch regardless of profile unlock state. */
extern const int QuickMatch_Characters[QUICK_MATCH_CHARACTERS];

/* The weight table, one entry per QuickMatch_Characters entry, read from the character data through melee_only (nonzero
 * for a character whose weapon slots hold melee weapons alone). A NULL reader weighs every character the same. There is
 * no cap: a weight only sets how often the character is drawn. */
void QuickMatch_CharacterWeights(int weights[QUICK_MATCH_CHARACTERS], int (*melee_only)(int character));

void QuickMatch_Defaults(QuickMatchChoices *choices);
/* Builds the choices from a skill rank text, a whole decimal number from QUICK_MATCH_SKILL_MIN to QUICK_MATCH_SKILL_MAX.
 * False for a missing or invalid text, and the choices stay untouched. */
bool QuickMatch_FromText(QuickMatchChoices *choices, const char *skill);

/* Draws one match: a rule from the fixed set, a random arena, three bots at the chosen skill, a different fighter for each seat, a
 * loadout for each seat and every weapon switch on. A loadout is five different weapons of the whole loadout page, and
 * every one is equally likely in every order. arena_count(kind) is any positive int. False, with
 * last_arena and the setup untouched, for a missing argument, a skill outside the ranks or an empty list.
 * last_arena holds the arena of the draw before, 0 for none, so an arena does not come twice in a row: its level plus 1 with a
 * reader of the levels, else its number. */
bool QuickMatch_Roll(MoTechRng *random, int *last_arena, const QuickMatchChoices *choices,
                     int (*arena_count)(int kind), CL_QuickMatchSetup *setup);

/* Formats the three intro fly-through overlay lines beneath the arena name:
 * mode_line: game mode name, desc_line: short mode description, limit_line: frag, tag or time limit. */
bool QuickMatch_FormatIntroLines(const CL_QuickMatchSetup *setup, char *mode_line, size_t mode_cap,
                                 char *desc_line, size_t desc_cap, char *limit_line, size_t limit_cap);

/* The idle title's demo. It draws apart from Quickmatch, with its own random stream and its own history, so a match, the
 * pause menu's Skip Map and the reseed a pinned seed makes at every match start leave it alone. */
enum {
    CL_ATTRACT_BOTS_MIN = 2,   /* the bots of the cartridge's idle demo */
    CL_ATTRACT_BOTS_MAX = 4,
    CL_ATTRACT_VIEWS_MAX = 2,  /* and the views it follows them with */
    CL_ATTRACT_COSTUMES = 3,
    CL_ATTRACT_WEAPONS_MIN = 4 /* switches on at least, so a demo always has guns to pick up */
};
typedef struct CL_AttractDraw {
    int kind;  /* QUICK_MATCH_KIND_* */
    int level; /* a level id of the cartridge or of a pack */
    int bots;  /* CL_ATTRACT_BOTS_MIN to CL_ATTRACT_BOTS_MAX, and the most in the team types: two a side */
    int views; /* 1 to CL_ATTRACT_VIEWS_MAX */
    int characters[CL_ATTRACT_BOTS_MAX]; /* deduplicated fighter numbers, cartridge and pack */
    int costumes[CL_ATTRACT_BOTS_MAX];
    unsigned char weapons[CL_QUICK_WEAPON_BYTES]; /* the multiplayer weapon switches, 1 for on */
} CL_AttractDraw;
/* Draws the next demo of the run of a seed. Equal seeds give equal demos in equal order, and another seed starts its own
 * run. The type, the level, every fighter shown and the weapon set differ from the demo before. arena_count(kind) is the
 * number of arenas the type may play and arena_level(kind, arena) the level id of its one based entry, no level twice.
 * Fighters come from the pool of Quickmatch. Returns 0, with the draw untouched, for a missing argument or a type with no
 * arena. */
int CL_Attract_Roll(CL_AttractDraw *draw, uint64_t seed, int (*arena_count)(int kind),
                    int (*arena_level)(int kind, int arena));

#endif
