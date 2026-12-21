#ifndef PORT_NATIVE_RUNNER_H
#define PORT_NATIVE_RUNNER_H

/* The round end the runner asks for, each through the cartridge's own path: the clock runs out (the time limit path of
 * Playerai_UpdateRoundLimits), or the first human reaches the score limit (Player_CheckScoreLimit, the win a trial needs). */
enum { NATIVE_RUNNER_END_NONE, NATIVE_RUNNER_END_TIME_UP, NATIVE_RUNNER_END_WIN };
int NativeRunner_TakeRoundEnd(int kind);
/* One statement each, so a call sits on an existing source line. */
#define NATIVE_RUNNER_ROUND_CLOCK(time_limit) \
    do { \
        if ((time_limit) > 0.0f && NativeRunner_TakeRoundEnd(NATIVE_RUNNER_END_TIME_UP)) (time_limit) = 0.001f; \
    } while (0)
#define NATIVE_RUNNER_SCORE_WIN(human_won) \
    do { \
        if (NativeRunner_TakeRoundEnd(NATIVE_RUNNER_END_WIN)) { \
            (human_won) = 1; \
            return 1; \
        } \
    } while (0)

/* Stage_PlaceStageOpponents tells the runner each stage opponent it places: the preset's opponent kind (12 Bastille
 * shield, 13 Mantid, 14 boss, 15 Tal Set escort, 16 and others), the control mode it gave the slot and the Bastille
 * shield the match counters hold after it. The runner answers nothing: it records what the trial's boss encounter was. */
void NativeRunner_NoteStageOpponent(int kind, int control_mode, int shield);

/* The scenario runner (code/sys/n64/runner) asks the game for a match
 * through these calls, and the game answers them at the points where the cartridge itself starts one. The runner
 * variant of the program links runner.c; every other program links runner_off.c, whose calls answer 0, so a shipped
 * game never starts a match the player did not ask for. Plain ints only:
 * the game's units and the host's read the same struct. */

enum {
    NATIVE_RUNNER_SEATS = 4,
    /* The two ways the cartridge starts a match without a player building it. */
    NATIVE_RUNNER_ATTRACT = 0,  /* Random_SetupRandomTeams then Stage_StartConfiguredMatch: bots only, the title demo */
    NATIVE_RUNNER_QUICKMATCH = 1 /* Frontend_StartQuickmatchPlayers: humans first, bots in the other seats */
};

typedef struct NativeRunnerMatch {
    int start;   /* NATIVE_RUNNER_ATTRACT or NATIVE_RUNNER_QUICKMATCH */
    int humans;  /* 0 for the attract demo, 1 to 4 for Quickmatch */
    int bots;    /* attract: 2 to 4 seated bots. Quickmatch: 4 minus humans */
    int level;   /* the level id g_selectedLevelId holds (0 PROVING GROUNDS to 35 STARLIGHT) */
    int kind;    /* g_currentResultMode.kind: 1 frag tag, 2 individual (Blood Lust) */
    int minutes; /* the time limit, 0 for none */
    int frag_limit, tag_limit; /* 0 for none */
    int skill;   /* the Quickmatch bot rank, 0 easiest to 4 hardest */
    int characters[NATIVE_RUNNER_SEATS]; /* one per seat, humans first; -1 asks the cartridge's random pick */
    int viewports; /* attract: how many seats get their own split screen view, 0 keeps the cartridge's draw */
    int loadouts[NATIVE_RUNNER_SEATS]; /* one per seat: the weapon id the seat starts with and keeps, -1 for the cartridge's own */
} NativeRunnerMatch;

/* The weapon id a runner match pins the player settings slot 0 to 7 to, or -1 for none. The attract demo seats its bots
 * in slots 4 to 7, so loadouts[i] pins slot 4 + i. A Quickmatch match seats its humans first in slots 0 to humans - 1, so
 * loadouts[i] pins human seat i (seat 0 is the player a promo capture follows, which then holds the weapon on screen). A
 * Quickmatch bot seat is never pinned. */
static inline int NativeRunner_SeatWeapon(const NativeRunnerMatch *match, int slot)
{
    int seat;

    if (!match || slot < 0 || slot >= 2 * NATIVE_RUNNER_SEATS) {
        return -1;
    }
    if (match->start == NATIVE_RUNNER_QUICKMATCH) {
        seat = slot < match->humans && slot < NATIVE_RUNNER_SEATS ? slot : -1;
    } else {
        seat = slot >= NATIVE_RUNNER_SEATS ? slot - NATIVE_RUNNER_SEATS : -1;
    }
    return seat >= 0 && match->loadouts[seat] >= 0 ? match->loadouts[seat] : -1;
}

/* Game side (RANDOM_SETUPRANDOMTEAMS.c): pins every player settings slot as NativeRunner_SeatWeapon answers. */
void Random_PinRunnerWeapons(const NativeRunnerMatch *match);

/* The weapon id a computer seat is pinned to, or -1. record is the seat's player settings record. Only a runner match
 * pins a seat, so every other program answers -1. */
int NativeRunner_PinnedWeapon(const void *record);
/* Game side (WEAPONSELECT.c): for a pinned player (a Shared_ActorView) owns the pinned weapon, keeps its ammunition up
 * and makes it the next weapon. Answers 1 for a pinned player, 0 for every other. */
int Weapon_HoldPinned(void *player);
/* Game side (RANDOM_SETUPRANDOMTEAMS.c): tells the runner which weapon a pinned seat holds. */
void Random_NoteRunnerWeapon(const void *record, int selected, const char *name);
/* The runner records it (seat 0..7 of the player settings, the pinned weapon with the name the cartridge gives it, and
 * the weapon the seat has selected). */
void NativeRunner_NoteWeapon(int seat, int pinned, int selected, const char *name);

/* The frontend (Tsmos_UpdateFrontend) asks once per frame while the screen owner is one an idle attract demo may start
 * from. Answers 1 once per request with the match to start and fills *match. */
int NativeRunner_TakeMatch(int owner, NativeRunnerMatch *match);
/* The console's loader (code/client/cl_match_bridge.c, in every program): the frontend asks beside NativeRunner_TakeMatch.
 * Answers 1 once per request a console command made (map, demo) when the owner can start it, and fills *match. */
int NativeConsole_TakeMatch(int owner, NativeRunnerMatch *match);
/* Answers 1 once per request: the frontend then enters every cartridge cheat code through Encoded_ApplyCheatCode. */
int NativeRunner_TakeCheats(void);
/* The game tells the runner what it did: the match it seated (characters as seated, after any random pick), and the
 * cheat word after it entered every code with how many of the codes matched. */
void NativeRunner_NoteMatch(const NativeRunnerMatch *seated);
void NativeRunner_NoteCheats(int matched, int flags);

/* Game side (TSMOS_UPDATEFRONTEND.c): runs a pending runner request at the attract demo's own start point. Answers 1
 * when it started a match, so the caller resets the idle timer as after the cartridge's own demo. */
int Frontend_RunRunnerRequest(int owner);
/* Game side (RANDOM_SETUPRANDOMTEAMS.c): the attract demo's own seating with the bot count, characters and level of the
 * request in place of the draws. Fills seated with what it seated. */
void Random_SetupRunnerTeams(const NativeRunnerMatch *match, NativeRunnerMatch *seated);
/* Game side (ENCODED_APPLYCHEATCODE.c): enters each of the twelve cartridge codes in turn through the code check of the
 * cheat entry screen. Answers how many codes matched and leaves the cheat word in *flags. */
int Encoded_ApplyEveryCheatCode(int *flags);

#endif
