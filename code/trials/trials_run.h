/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module One run through a Trials map: the lives, the six weapon slots, the two lifelines, the offers and the score.
 *
 * It is plain data and pure steps. It draws no screen, starts no match and reads no file, so a test plays a whole run.
 *
 *   MAP --Choose--> MATCH --Finish(won)--> OFFER --Take--> MAP, or SWAP --Drop--> MAP
 *                         --Finish(lost)-> MAP with one life less, or OVER with none
 *                         --Finish(won) in a finish room--> DONE, after its offer is settled
 *
 * A call that the phase does not allow answers MOTECH_ERR_CONTRACT and changes nothing.
 */
#ifndef TRIALS_RUN_H
#define TRIALS_RUN_H

#include "trials/trials_graph.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    TRIALS_WEAPON_SLOTS = 6, /* slot 0 is the melee weapon of the fighter, which no offer replaces */
    TRIALS_LIFELINE_SLOTS = 2,
    TRIALS_OFFERS = 2,
    TRIALS_LIVES_MOST = 5,
    TRIALS_NO_WEAPON = -1,
    TRIALS_KEY_BYTES = 136
};

typedef enum TrialsPhase {
    TRIALS_PHASE_NONE, /* no run has started */
    TRIALS_PHASE_MAP,
    TRIALS_PHASE_MATCH,
    TRIALS_PHASE_OFFER,
    TRIALS_PHASE_SWAP,
    TRIALS_PHASE_OVER, /* no life left, or the player gave up */
    TRIALS_PHASE_DONE  /* a finish room is won */
} TrialsPhase;

typedef enum TrialsLifeline { TRIALS_NO_LIFELINE, TRIALS_ALLY, TRIALS_SUPPLY, TRIALS_REROLL } TrialsLifeline;

/** Medals show on the board. They give nothing. */
typedef enum TrialsMedal { TRIALS_NO_MEDAL, TRIALS_BRONZE, TRIALS_SILVER, TRIALS_GOLD, TRIALS_PLATINUM } TrialsMedal;

/** The fighter as the run starts. */
typedef struct TrialsKit {
    char fighter[TRIALS_KEY_BYTES]; /* "base:<number>" or "<pack>:<character>", the key of the score board */
    int8_t melee, ranged;           /* weapon ids. ranged is TRIALS_NO_WEAPON for a fighter without one */
    bool fixed;                     /* Tal Set, Raptor and Mantid Mites keep their own weapons. A weapon reward offers them
                                       lifelines instead */
} TrialsKit;

typedef struct TrialsRun {
    const TrialsProvider *provider;
    uint64_t seed;
    TrialsKit kit;
    TrialsPhase phase;
    TrialsPage page;
    TrialsRerolls rerolls;  /* of the page the player stands on */
    uint64_t opened, cleared; /* one bit for each cell of the page. A page turn clears both */
    TrialsRoomId at;        /* the room under the cursor, and the one that is played */
    int lives, wins, floor; /* floor is the highest floor of a won room */
    int64_t score;
    uint32_t match;         /* the matches started, which seeds the next one */
    int8_t weapon[TRIALS_WEAPON_SLOTS]; /* weapon ids, TRIALS_NO_WEAPON for an empty slot. Filled from slot 0 up */
    TrialsLifeline lifeline[TRIALS_LIFELINE_SLOTS];
    TrialsReward offered;   /* in OFFER and SWAP: weapons or lifelines */
    int8_t offer[TRIALS_OFFERS]; /* weapon ids or TrialsLifeline values */
    int taken;              /* in SWAP: the offer that waits for a slot */
} TrialsRun;

typedef struct TrialsResult {
    bool won;
    int seconds_left; /* on the match clock */
} TrialsResult;

/**
 * Starts a run on the first page with the melee and the first ranged weapon of the fighter and no lifeline.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or the refusal of the provider or of TrialsPage_Check.
 */
int TrialsRun_Start(TrialsRun *run, const TrialsProvider *provider, uint64_t seed, const TrialsKit *kit);

/** The cells that take the cursor: open and not cleared. */
uint64_t TrialsRun_Choices(const TrialsRun *run);

/** MAP: puts the cursor on an open room. @return MOTECH_OK, MOTECH_ERR_INVALID for a shut or cleared room. */
int TrialsRun_Focus(TrialsRun *run, TrialsRoomId id);

/** MAP to MATCH: enters the room under the cursor. */
int TrialsRun_Enter(TrialsRun *run);

/** The seed of the match in play, so the same run seed and the same choices start the same matches. */
uint64_t TrialsRun_MatchSeed(const TrialsRun *run);

/**
 * MATCH: takes the result.
 * A win scores, opens the rooms of its links and makes the offer. A life reward adds one up to TRIALS_LIVES_MOST. When a won
 * room opens a room of the next page, the page turns after the offer is settled and the rooms left behind close.
 * A loss takes one life. The room stays open, so the player tries it again or takes any other open room.
 */
int TrialsRun_Finish(TrialsRun *run, const TrialsResult *result);

/** MATCH: leaves the match. It costs a life, as a loss does, so a quit is no free retry. */
int TrialsRun_Leave(TrialsRun *run);

/** MAP: gives the run up. It goes to OVER and its score counts. */
int TrialsRun_GiveUp(TrialsRun *run);

/** OFFER: takes offer 0 or 1. It fills the next free slot, or goes to SWAP when none is free. */
int TrialsRun_Take(TrialsRun *run, int offer);

/** SWAP: drops the item of a slot for the offer. Weapon slot 0 answers MOTECH_ERR_INVALID. */
int TrialsRun_Drop(TrialsRun *run, int slot);

/** OFFER and SWAP: leaves the offer and keeps every slot. */
int TrialsRun_Pass(TrialsRun *run);

/**
 * Tells whether a lifeline works now. The ally and the supply work in MATCH, the reroll in MAP on a provider that rerolls.
 * The ally does not work in Frag Tag, where every seat plays for itself.
 */
bool TrialsRun_CanUse(const TrialsRun *run, int slot);

/**
 * Spends a lifeline. A reroll gives every open room that is not cleared a new arena, new bots and a new reward and keeps the
 * links. The caller carries out an ally or a supply first and spends it only when that worked.
 * @param used Receives the lifeline.
 * @return MOTECH_OK or MOTECH_ERR_CONTRACT when TrialsRun_CanUse is false.
 */
int TrialsRun_Spend(TrialsRun *run, int slot, TrialsLifeline *used);

/**
 * The points of a won room: match 100, bonus 150, challenge 300, side boss 500, gate boss 1000, times the page number plus
 * one, plus one for each second left up to 300. A gate boss is a boss whose win turns the page or finishes the graph.
 */
int64_t TrialsRun_Points(const TrialsRun *run, const TrialsRoom *room, int seconds_left);

/** Bronze from floor 6, silver from 12, gold from 24, platinum from 48. A finished authored graph gives gold. */
TrialsMedal TrialsRun_Medal(int floor, bool done);

/** The loadout value of a slot for Shared_PlayerSettingsRecord.loadout: the wheel places a standard loadout uses. */
static inline int TrialsRun_WheelPlace(int slot) {
    static const uint8_t place[TRIALS_WEAPON_SLOTS] = {0, 1, 2, 4, 5, 6};
    return place[slot];
}

/* ---- the save, trials_store.c ---- */

/** One line of a board. The board of a fighter holds the best TRIALS_BOARD_ROWS of one provider key, best first: the higher
 * score, then the higher floor, then the older entry. */
typedef struct TrialsScore {
    int64_t score;
    int floor;
    bool done;
    uint64_t seed;
    int64_t when; /* seconds since 1970, UTC */
} TrialsScore;
enum { TRIALS_BOARD_ROWS = 10 };

/**
 * Opens the store in a folder: run.json (motech.trials_run.v1), scores.json (motech.trials_scores.v1), steps.json
 * (motech.trials_steps.v1) and fighters.json (motech.trials_fighters.v1). A missing file is an empty one. A file that cannot
 * be read is an error that names it: it is never replaced by an empty one.
 * @param folder <data folder>/trials.
 */
int TrialsStore_Open(const char *folder);
void TrialsStore_Close(void);

/** Writes the run through a temporary file and a rename. Called on every arrival at the map and at every start of a match. */
int TrialsStore_SaveRun(const TrialsRun *run);
/**
 * Reads the run back. A run that stood in MATCH comes back on the map with its room open and no life lost, because a crash is
 * not the player's fault.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for none, or MOTECH_ERR_VERSION for another TRIALS_GENERATOR or a graph that is
 * gone. The caller then tells the player and drops the run.
 */
int TrialsStore_LoadRun(TrialsRun *run);
int TrialsStore_DropRun(void);

/** Adds the score of a run in OVER or DONE. @param rank Receives the place from 0, or -1 below the board. */
int TrialsStore_AddScore(const TrialsRun *run, int64_t when, int *rank);
/** @return The rows written, 0 for a fighter with no score. */
int TrialsStore_Board(const char *key, const char *fighter, TrialsScore out[TRIALS_BOARD_ROWS]);

/**
 * What a mod fighter won in the one player Trials of Rage Wars, kept under the name of the fighter in fighters.json
 * (motech.trials_fighters.v1). The profile of the player holds no row for a mod fighter: the character number its body plays as
 * belongs to a Rage Wars fighter, whose record a mod fighter never touches.
 */
typedef struct TrialsFighter {
    uint64_t won;  /* one bit for each of the 36 Trials that gave its reward to this fighter */
    int progress;  /* steps of the life bar: a life for every two, as Player_GetLevelProgress counts them */
    int completed; /* how often it won the last Trial */
} TrialsFighter;

/** Reads the record of a mod fighter. A fighter with none gets an empty one. @param fighter "<pack>:<character>". */
int TrialsStore_Fighter(const char *fighter, TrialsFighter *out);
/** Writes the record of a mod fighter. @return MOTECH_OK, or MOTECH_ERR_INVALID for a name that is no pack character. */
int TrialsStore_SetFighter(const char *fighter, const TrialsFighter *record);

/**
 * Keeps an unlock step as finished for good, after the first win of a room that names it.
 * @param pack The id of the pack that holds the graph.
 * @param step The step of the room.
 * @return MOTECH_OK, also for a step that is finished already, or the status of the refused write.
 */
int TrialsStore_FinishStep(const char *pack, const char *step);

/**
 * Tells whether a room of a Trial finished an unlock step. It is a Pack_StepDoneFn (assets/pack_unlock.h). The progress of the
 * packs asks it beside its own counts of wins, frags and matches, and no menu asks it: a menu asks Pack_EntryOpen.
 * @param user Unused.
 * @param pack The id of a pack.
 * @param step The id of one of its steps.
 */
bool TrialsStore_StepDone(void *user, const char *pack, const char *step);

#ifdef __cplusplus
}
#endif

#endif
