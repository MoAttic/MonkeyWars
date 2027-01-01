/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module One run through a Trials map for one or two players: the lives, the weapons, the items and the score.
 *
 * It is plain data and pure steps. It draws no screen, starts no match and reads no file, so a test plays a whole run.
 *
 *   MAP --Enter--> MATCH --Finish(won)---> MAP, or DONE after a finish room
 *                        --Finish(lost)--> MAP with one life less, or OVER with none
 *
 * A won weapon joins the arsenal of the run, and each player carries six of what is there. An item that is won, or found in the arena of
 * an endless map, waits in the bag until it is brought along to a match. A call that the phase does not allow answers MOTECH_ERR_CONTRACT and changes nothing.
 */
#ifndef TRIALS_RUN_H
#define TRIALS_RUN_H

#include "trials/trials_graph.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    TRIALS_RUN_SEATS = 2,
    TRIALS_WEAPON_SLOTS = 6, /* slot 0 is the melee weapon of the fighter, which stays */
    TRIALS_WEAPONS = 16,     /* weapon ids 0 to 15, 0 is the Warhammer */
    TRIALS_LIFELINES_MOST = 2,
    TRIALS_ITEMS_MOST = 9, /* of one kind */
    TRIALS_BAG_PLACES = 4, /* of an endless run, which its players share. An item of any kind takes one */
    TRIALS_DROP_SHARE = 4, /* one of so many drops of an endless run is an item to carry */
    TRIALS_LIVES_MOST = 5,
    TRIALS_NO_WEAPON = -1
};

typedef enum TrialsPhase {
    TRIALS_PHASE_NONE, /* no run has started */
    TRIALS_PHASE_MAP,
    TRIALS_PHASE_MATCH,
    TRIALS_PHASE_OVER, /* no life left, or the player gave up */
    TRIALS_PHASE_DONE  /* a finish room is won */
} TrialsPhase;

/** What the bag holds. The first three are the lifelines, of which a run carries TRIALS_LIFELINES_MOST together. */
typedef enum TrialsItem {
    TRIALS_NO_ITEM = -1,
    TRIALS_ITEM_ALLY,   /* a fighter on the side of the players for one match */
    TRIALS_ITEM_SUPPLY, /* full ammunition and a shield for one match */
    TRIALS_ITEM_REROLL, /* new arenas, bots and rewards for the open rooms, at once */
    TRIALS_ITEM_BULLETS,
    TRIALS_ITEM_ENERGY,
    TRIALS_ITEM_EXPLOSIVES,
    TRIALS_ITEM_ULTRA_HEALTH,
    TRIALS_ITEMS
} TrialsItem;
enum { TRIALS_LIFELINES = TRIALS_ITEM_REROLL + 1 };

/** Medals show on the board. They give nothing. */
typedef enum TrialsMedal { TRIALS_NO_MEDAL, TRIALS_BRONZE, TRIALS_SILVER, TRIALS_GOLD, TRIALS_PLATINUM } TrialsMedal;

/** A fighter as the run starts. */
typedef struct TrialsKit {
    char fighter[TRIALS_KEY_BYTES]; /* "base:<number>" or "<pack>:<character>", the key of the score board */
    int8_t melee, ranged;           /* weapon ids. ranged is TRIALS_NO_WEAPON for none and where a climb drew the first weapon */
    bool fixed;                     /* Tal Set, Raptor and Mantid Mites keep their own weapons */
    bool bot;                       /* a bot plays the seat. The first seat is always a human */
} TrialsKit;

typedef struct TrialsSeat {
    TrialsKit kit;
    int8_t weapon[TRIALS_WEAPON_SLOTS]; /* weapon ids, TRIALS_NO_WEAPON for an empty slot */
} TrialsSeat;

/** What the last won room gave, for the page of the results. */
typedef struct TrialsSpoils {
    TrialsReward reward; /* TRIALS_REWARD_NONE for a lost match */
    int8_t weapon;       /* with TRIALS_REWARD_WEAPON */
    TrialsItem item;     /* with TRIALS_REWARD_LIFELINE: a lifeline, or a health item for a full bag */
    TrialsItem ammunition; /* the ammunition a won room gives, TRIALS_NO_ITEM for a full bag */
} TrialsSpoils;

typedef struct TrialsRun {
    const TrialsProvider *provider;
    uint64_t seed;
    TrialsPhase phase;
    TrialsPage page;
    TrialsRerolls rerolls;    /* of the page the players stand on */
    uint64_t opened, cleared; /* one bit for each cell of the page. A page turn clears both */
    uint64_t passed;          /* the cleared cells of the page before, which the map still shows below */
    TrialsRoomId at;          /* the room under the cursor, and the one that is played */
    int lives, wins, floor;   /* floor is the highest floor of a won room */
    int64_t score;
    uint32_t match;           /* the matches started, which seeds the next one */
    int seats;                /* 1 or 2 */
    TrialsSeat seat[TRIALS_RUN_SEATS];
    uint16_t arsenal;         /* one bit for each weapon won or drawn at the start, which every seat may carry */
    uint8_t bag[TRIALS_ITEMS];
    uint8_t brought[TRIALS_ITEMS]; /* how many of the bag the next match uses */
    TrialsSpoils spoils;
} TrialsRun;

typedef struct TrialsResult {
    bool won;
    int seconds_left; /* on the match clock */
} TrialsResult;

/**
 * Starts a run on the first page. Each seat carries the melee and the first ranged weapon of its fighter. On an endless map the
 * seed draws another weapon in place of the ranged one for every fighter whose weapons are not fixed, and one item of any kind
 * for the bag of the run.
 * @param run Receives the run. A refusal leaves it with no phase.
 * @param provider The map.
 * @param seed The seed.
 * @param kits The fighters.
 * @param seats How many there are, 1 or 2.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or the refusal of the provider or of TrialsPage_Check.
 */
int TrialsRun_Start(TrialsRun *run, const TrialsProvider *provider, uint64_t seed, const TrialsKit *kits, int seats);

/**
 * Loads the page a saved run stands on. For the save, which has set every other member.
 * @param run The run, with its provider, its seed and its rerolls.
 * @param number The page.
 * @return MOTECH_OK or the refusal of the provider or of TrialsPage_Check.
 */
int TrialsRun_LoadPage(TrialsRun *run, int number);

/** The cells that take the cursor: open and not cleared. */
uint64_t TrialsRun_Choices(const TrialsRun *run);

/** How a room shows on the map, dimmest first. */
typedef enum TrialsSight {
    TRIALS_SIGHT_FOG,     /* past the edge of the fog: not drawn */
    TRIALS_SIGHT_LOST,    /* left behind before it was won: its links are broken and nobody can go back */
    TRIALS_SIGHT_DIM,     /* ahead */
    TRIALS_SIGHT_OPEN,    /* it takes the cursor */
    TRIALS_SIGHT_CLEARED
} TrialsSight;
/** The floors over the frontier that show through the fog. */
enum { TRIALS_SIGHT_FLOORS = 2 };

/** The frontier of the climb: the highest floor with a room that takes the cursor, from 1. */
int TrialsRun_Frontier(const TrialsRun *run);

/** The floor the run counts up to, from 1: the frontier, or the highest floor of a won room where a dead end lies over it. It never
 * sinks, and a climb has no last one. */
int TrialsRun_Counter(const TrialsRun *run);

/**
 * Tells how a room shows. The one rule of the fog: what is open or cleared shows whole, the next TRIALS_SIGHT_FLOORS floors over the
 * frontier show dim, so forks and bosses are seen ahead, a room that a page turn left behind unwon is lost, and the rest is hidden.
 * @param run The run, on its map.
 * @param id A room of the page of the run, of the one before or of a later one.
 * @return Its tier.
 */
TrialsSight TrialsRun_Sight(const TrialsRun *run, TrialsRoomId id);

/** MAP: puts the cursor on an open room. @return MOTECH_OK, MOTECH_ERR_INVALID for a shut or cleared room. */
int TrialsRun_Focus(TrialsRun *run, TrialsRoomId id);

/** MAP to MATCH: enters the room under the cursor. */
int TrialsRun_Enter(TrialsRun *run);

/** The seed of the match in play, so the same run seed and the same choices start the same matches. */
uint64_t TrialsRun_MatchSeed(const TrialsRun *run);

/**
 * MATCH: takes the result and uses up what was brought.
 * A win scores, opens the rooms of its links and gives the reward of the room and one pack of ammunition. A reward the players
 * have no use for, such as a third lifeline, turns into health. An item that finds no place in the bag is lost, and the
 * ammunition takes its place after the reward. When a won room opens a room of the next page, the page turns and
 * the rooms left behind close. A loss takes one life. The room stays open, so the players try it again or take another one.
 */
int TrialsRun_Finish(TrialsRun *run, const TrialsResult *result);

/** MAP: gives the run up. It goes to OVER and its score counts. */
int TrialsRun_GiveUp(TrialsRun *run);

/**
 * Tells whether a weapon fits a slot, by the columns of the weapon chooser: slots 1 and 2 take the Mag 60, the Shotgun, the Assault
 * Rifle and the Minigun, slot 5 the Grenades, the Scorpion and the Napalm Gel, slots 3 and 4 every other one.
 */
bool TrialsRun_Fits(int slot, int weapon);

/** Tells whether a seat may carry a weapon: its own two, and every weapon of the arsenal. */
bool TrialsRun_Owns(const TrialsRun *run, int seat, int weapon);

/**
 * MAP: gives a seat the weapons that were chosen for it.
 * @param run The run.
 * @param seat The seat, not one with fixed weapons.
 * @param weapon The six slots. Slot 0 is the melee weapon.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a weapon that is not owned, stands twice or does not fit its slot.
 */
int TrialsRun_Arm(TrialsRun *run, int seat, const int8_t weapon[TRIALS_WEAPON_SLOTS]);

/** MAP: tells whether an item can be used now: one is left that is not brought yet, and a reroll needs a map that rerolls. A
 * match takes one ally and one supply. */
bool TrialsRun_CanUse(const TrialsRun *run, TrialsItem item);

/**
 * MAP: uses an item. A reroll works at once: every open room that is not cleared gets a new arena, new bots and a new reward and keeps
 * its links. Any other item is brought along to the next match.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT when TrialsRun_CanUse is false, or the refusal of the new page, which changes nothing.
 */
int TrialsRun_Use(TrialsRun *run, TrialsItem item);

/**
 * MAP: takes back one of an item that is brought along. A reroll has worked at once, so there is none to take back.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT when none is brought or off the map, which changes nothing.
 */
int TrialsRun_TakeBack(TrialsRun *run, TrialsItem item);

/**
 * Tells how many of an item the room under the cursor uses. An ally stays in the bag for a room of Frag Tag, where everyone plays
 * alone, and for one with no seat left.
 */
int TrialsRun_Brings(const TrialsRun *run, TrialsItem item);

/**
 * Counts the free places of the TRIALS_BAG_PLACES in the bag of an endless run. During a match, what it uses has left its place.
 * @return The places, below 0 for a bag that holds too much.
 */
int TrialsRun_Places(const TrialsRun *run);

/** MATCH: tells whether the players of an endless run can pick an item up: a place is free, and a lifeline is not the third one. */
bool TrialsRun_CanPick(const TrialsRun *run, TrialsItem item);

/** MATCH: puts an item found in the arena into the bag. @return MOTECH_OK, or MOTECH_ERR_CONTRACT when TrialsRun_CanPick is false. */
int TrialsRun_Pick(TrialsRun *run, TrialsItem item);

/**
 * MATCH: draws whether a drop of the arena is an item to carry. One of TRIALS_DROP_SHARE is, of any kind that can be picked up now.
 * @param run The run.
 * @param number How many drops of this match were drawn before, so each one has a draw of its own.
 * @return The item, or TRIALS_NO_ITEM for a plain drop, as every one is outside an endless run.
 */
TrialsItem TrialsRun_DrawDrop(const TrialsRun *run, uint32_t number);

/**
 * The points of a won room: match 100, bonus 150, challenge 300, mini-boss 400, story boss 500, gate boss 1000, times the
 * page number plus one, plus one for each second left up to 300. A gate boss is a boss whose win turns the page or finishes the graph.
 */
int64_t TrialsRun_Points(const TrialsRun *run, const TrialsRoom *room, int seconds_left);

/** Bronze from floor 6, silver from 12, gold from 24, platinum from 48. A finished authored graph gives gold. */
TrialsMedal TrialsRun_Medal(int floor, bool done);

#ifdef __cplusplus
}
#endif

#endif
