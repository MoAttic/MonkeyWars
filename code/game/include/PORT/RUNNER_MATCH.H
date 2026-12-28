#ifndef PORT_RUNNER_MATCH_H
#define PORT_RUNNER_MATCH_H

#include <stdint.h>

#include "qcommon/com_seat.h"

/* The round end the runner asks for, each through the cartridge's own path: the clock runs out (the time limit path of
 * Playerai_UpdateRoundLimits), or the first human reaches the score limit (Player_CheckScoreLimit, the win a trial needs). */
enum { RUNNER_END_NONE, RUNNER_END_TIME_UP, RUNNER_END_WIN };
int Runner_TakeRoundEnd(int kind);
/* Drops an endmatch request no round took, so it cannot end the next match (STAGE.c, at every match start). */
void Runner_CancelRoundEnd(void);
/* One statement each, so a call sits on an existing source line. A match with no time limit has a clock of 0, so the
 * taken request sets the clock whatever it held and the round ends through Playerai_EndRound. */
#define RUNNER_ROUND_CLOCK(time_limit) \
    do { \
        if (Runner_TakeRoundEnd(RUNNER_END_TIME_UP)) (time_limit) = 0.001f; \
    } while (0)
#define RUNNER_SCORE_WIN(human_won) \
    do { \
        if (Runner_TakeRoundEnd(RUNNER_END_WIN)) { \
            (human_won) = 1; \
            return 1; \
        } \
    } while (0)

/* Answers 1 while a match is in play, the round session of the cartridge (UPDATEFADETRANSITION.c). */
int Runner_MatchInPlay(void);
/* The level id of the match in play, whoever started it, or -1 with no match (UPDATEFADETRANSITION.c). */
int Runner_LevelInPlay(void);
/* The bots the player settings seat. */
int Runner_BotsSeated(void);

/* Stage_PlaceStageOpponents tells the runner each stage opponent it places: the preset's opponent kind (12 Bastille
 * shield, 13 Mantid, 14 boss, 15 Tal Set escort, 16 and others), the control mode it gave the slot and the Bastille
 * shield the match counters hold after it. The runner answers nothing: it records what the trial's boss encounter was. */
void Runner_NoteStageOpponent(int kind, int control_mode, int shield);

/* The scenario runner (code/client/cl_runner) asks the game for a match
 * through these calls, and the game answers them at the points where the cartridge itself starts one. Every program
 * links cl_runner.c, whose calls answer 0 while no scenario runs and no console command asked for a match, so a shipped
 * game never starts a match the player did not ask for. Plain values only:
 * the game's units and the host's read the same struct. */

enum {
    RUNNER_SEATS = COM_SEAT_MAX, /* fighters of a match */
    RUNNER_HUMANS = 4,
    /* The ways a match starts without a player building it. */
    RUNNER_ATTRACT = 0,  /* Random_SetupRandomTeams then Stage_StartConfiguredMatch: bots only, the runner's demo */
    RUNNER_QUICKMATCH = 1, /* Frontend_StartQuickmatchPlayers: humans first, bots in the other seats */
    RUNNER_TRIAL = 2, /* Frontend_StartTrial: the one player trial of level, characters[0] or -1 for auto */
    RUNNER_BOSS_BYTES = 136, /* the name of a pack boss with its end */
    RUNNER_BOSS = 3 /* a fight against pack_boss: 1 or 2 humans, or 1 human and 1 bot, seated as Quickmatch seats them */
};

typedef struct RunnerMatch {
    int start;   /* RUNNER_ATTRACT, RUNNER_QUICKMATCH or RUNNER_TRIAL */
    int humans;  /* 0 for the attract demo, 1 to 4 for Quickmatch */
    int bots;    /* attract: 2 to RUNNER_SEATS seated bots. Quickmatch: 0 to RUNNER_SEATS minus humans */
    int level;   /* the level id g_selectedLevelId holds (0 PROVING GROUNDS to 35 STARLIGHT, or a pack arena) */
    int kind;    /* g_currentResultMode.kind: 1 frag tag, 2 individual (Blood Lust) */
    int minutes; /* the time limit, 0 for none */
    int frag_limit, tag_limit; /* 0 for none */
    int skill;   /* the Quickmatch bot rank, 0 easiest to 4 hardest */
    int characters[RUNNER_SEATS]; /* one per seat, humans first; -1 asks the cartridge's random pick */
    int viewports; /* the split screen views: attract gives them to its first bots, 0 keeps the cartridge's draw;
                    * Quickmatch gives the ones past the humans to its first bots */
    int loadouts[RUNNER_SEATS]; /* one per seat: the weapon id the seat starts with and keeps, -1 for the cartridge's own */
    int boss; /* RUNNER_TRIAL: 1 refuses a character whose preset seats no boss */
    char pack_boss[RUNNER_BOSS_BYTES]; /* RUNNER_BOSS: "<pack>:<boss>" */
} RunnerMatch;

/* Game side (TRIAL_START.c): seats a new player and starts the one player trial of the arena id as the cartridge does.
 * character is a roster id or -1 for the first one whose trial tree holds the trial and, for a boss launch, meets it.
 * Answers 1 when the trial started, 0 after saying why not. */
int Frontend_StartTrial(int trial, int character, int boss);

/* The player settings slots, how many of them the cartridge has, the slot of the first attract seat, and the seats of the
 * cartridge's own demo. */
enum {
    RUNNER_SLOTS = COM_SEAT_MAX,
    RUNNER_CARTRIDGE_SLOTS = 8,
    RUNNER_ATTRACT_SLOT = 4,
    RUNNER_ATTRACT_SEATS = RUNNER_CARTRIDGE_SLOTS - RUNNER_ATTRACT_SLOT
};

/* The order in which bots take the player settings slots: the cartridge's own from 7 down to 0, then the ones past them
 * upward, so a match the cartridge could seat keeps the slots it always had. */
static inline int Runner_JoinSlot(int order)
{
    return order < RUNNER_CARTRIDGE_SLOTS ? RUNNER_CARTRIDGE_SLOTS - 1 - order : order;
}

/* The player settings slot of an attract seat: seats 0 to 3 are the cartridge's demo slots 4 to 7, and every later seat
 * takes the next free slot of the join order, 3 for seat 4. */
static inline int Runner_AttractSlot(int seat)
{
    return seat < RUNNER_ATTRACT_SEATS ? RUNNER_ATTRACT_SLOT + seat : Runner_JoinSlot(seat);
}

/* The weapon id a runner match pins a player settings slot to, or -1 for none. The attract demo seats its bots
 * as Runner_AttractSlot says, so loadouts[i] pins that slot. A Quickmatch match seats its humans first in slots 0 to
 * humans - 1, so loadouts[i] pins human seat i (seat 0 is the player a promo capture follows, which then holds the
 * weapon on screen). A Quickmatch bot seat is never pinned. */
static inline int Runner_SeatWeapon(const RunnerMatch *match, int slot)
{
    int seat = -1;

    if (!match || slot < 0 || slot >= RUNNER_SLOTS) {
        return -1;
    }
    if (match->start == RUNNER_QUICKMATCH) {
        seat = slot < match->humans && slot < RUNNER_HUMANS ? slot : -1;
    } else {
        for (int i = 0; i < RUNNER_SEATS; i++) {
            if (Runner_AttractSlot(i) == slot) {
                seat = i;
            }
        }
    }
    return seat >= 0 && match->loadouts[seat] >= 0 ? match->loadouts[seat] : -1;
}

/* Game side (RANDOM_SETUPRANDOMTEAMS.c): pins every player settings slot as Runner_SeatWeapon answers. */
void Random_PinRunnerWeapons(const RunnerMatch *match);

/* The weapon id a computer seat is pinned to, or -1. record is the seat's player settings record. Only a runner match
 * pins a seat, so every other program answers -1. */
int Runner_PinnedWeapon(const void *record);
/* Game side (WEAPONSELECT.c): for a pinned player (a SharedPlayer) owns the pinned weapon, keeps its ammunition up
 * and makes it the next weapon. Answers 1 for a pinned player, 0 for every other. */
int Weapon_HoldPinned(void *player);
/* Game side (RANDOM_SETUPRANDOMTEAMS.c): tells the runner which weapon a pinned seat holds. */
void Random_NoteRunnerWeapon(const void *record, int selected, const char *name);
/* The runner records it (a slot of the player settings, the pinned weapon with the name the cartridge gives it, and
 * the weapon the seat has selected). */
void Runner_NoteWeapon(int seat, int pinned, int selected, const char *name);

/* The weapon check: a scenario puts every pinned human seat in one of these conditions, presses fire and weapon mode on
 * the pads, then reads which modes the weapons ran. */
enum {
    RUNNER_ARMS_NONE,     /* no check: a pinned seat is only kept supplied */
    RUNNER_ARMS_SUPPLIED, /* full ammunition and an unlocked alternate mode */
    RUNNER_ARMS_EMPTY,    /* no ammunition of any class */
    RUNNER_ARMS_SHORT,    /* one round less than one alternate use takes, the rest supplied */
    RUNNER_ARMS_LOCKED    /* full ammunition under the one player trial rule, whose profile has not unlocked the mode */
};
/* What the modes of a weapon need, for the weapon check. */
enum {
    RUNNER_PRIMARY_AMMO = 1,    /* the primary mode spends ammunition */
    RUNNER_PRIMARY_TARGET = 2,  /* the primary mode waits for a locked target, which a check may or may not offer */
    RUNNER_ALTERNATE = 4,       /* the weapon has an alternate mode, which a one player trial locks until it is unlocked */
    RUNNER_ALTERNATE_AMMO = 8,  /* the alternate mode needs ammunition */
    RUNNER_ALTERNATE_OPEN = 16, /* and no trial locks that mode, as with every pack weapon */
};
typedef struct RunnerArms {
    int seated;    /* 1 while the seat has a player pinned to a weapon */
    int ready;     /* ticks that player lived with the arena flyover over and the weapon raised and idle */
    int held;      /* ticks the seat held its pinned weapon */
    int primary;   /* ticks in the primary firing state */
    int alternate; /* ticks in an alternate mode: its wind up, its firing state, its held state, its marker or its shield */
    int spent;     /* ticks that left less ammunition than the tick before */
    int unlocked;  /* 1 when the profile of the seat holds the alternate mode of the weapon */
    int down;      /* ticks the player was dead or stunned, which says nothing about its weapon */
    unsigned needs; /* what the modes of a pinned pack weapon need, 0 for a weapon of the cartridge */
} RunnerArms;
/* Game side (WEAPONSELECT.c), once per tick of a check: counts what every pinned seat did since the last tick, then gives
 * it the ammunition of the condition and, while it lives, full health. restart clears the counts and puts each weapon back in its primary mode, out
 * of a wind up that waits for the trigger. RUNNER_ARMS_NONE ends the check and restores the play mode. */
void Weapon_CheckArms(int condition, int restart, RunnerArms arms[RUNNER_SEATS]);

/* The frontend (G_MenuFrameTick) asks once per frame while the screen owner is one an idle attract demo may start
 * from. Answers 1 once per request with the match to start and fills *match. The request is a scenario step or a
 * console command (Runner_RequestMatch in code/client/cl_runner.h): one queue serves both. */
int Runner_TakeMatch(int owner, RunnerMatch *match);
/* 1 while a runner scenario with one human runs: the bot AI then drives the human's seat (PORT/HUMAN_SEAT.H) and no pad
 * script plays it. Every other program and every other scenario answers 0. */
int Runner_BotPilot(void);
/* Answers 1 once per request: the frontend then enters every cartridge cheat code through Encoded_ApplyCheatCode. */
int Runner_TakeCheats(void);
/* Character select and the arena page ask once a tick, each with how many previews the cursor can reach and whether the page
 * shows the one it stands on. Answers 1 once per request with the place of the preview the cursor goes to, from 0. */
int Runner_TakePreview(int owner, int count, int shown, int *place);
/* The game tells the runner what it did: the match it seated (characters as seated, after any random pick), and the
 * cheat word after it entered every code with how many of the codes matched. */
void Runner_NoteMatch(const RunnerMatch *seated);
void Runner_NoteCheats(int matched, int flags);

/* Game side (TSMOS_UPDATEFRONTEND.c): runs a pending runner request at the attract demo's own start point. Answers 1
 * when it started a match, so the caller resets the idle timer as after the cartridge's own demo. */
int Frontend_RunRunnerRequest(int owner);
/* Game side (PREVIEW_SWEEP.c): moves the cursor of the first player to the preview a running sweep asks for, as the pointer
 * does when it crosses the squares. Does nothing on a page with no previews. */
void Preview_RunSweep(int owner);
/* Game side (RANDOM_SETUPRANDOMTEAMS.c): the attract demo's own seating with the bot count, characters and level of the
 * request in place of the draws. Fills seated with what it seated. */
void Random_SetupRunnerTeams(const RunnerMatch *match, RunnerMatch *seated);
/* Game side (ENCODED_APPLYCHEATCODE.c): enters each of the twelve cartridge codes in turn through the code check of the
 * cheat entry screen. Answers how many codes matched and leaves the cheat word in *flags. */
int Encoded_ApplyEveryCheatCode(int *flags);

#endif
