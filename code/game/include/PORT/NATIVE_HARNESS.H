#ifndef PORT_NATIVE_HARNESS_H
#define PORT_NATIVE_HARNESS_H

/* The round end the harness asks for, each through the cartridge's own path: the clock runs out (the time limit path of
 * Playerai_UpdateRoundLimits), or the first human reaches the score limit (Player_CheckScoreLimit, the win a trial needs). */
enum { NATIVE_HARNESS_END_NONE, NATIVE_HARNESS_END_TIME_UP, NATIVE_HARNESS_END_WIN };
int NativeHarness_TakeRoundEnd(int kind);
/* One statement each, so a call sits on an existing source line. */
#define NATIVE_HARNESS_ROUND_CLOCK(time_limit) \
    do { \
        if ((time_limit) > 0.0f && NativeHarness_TakeRoundEnd(NATIVE_HARNESS_END_TIME_UP)) (time_limit) = 0.001f; \
    } while (0)
#define NATIVE_HARNESS_SCORE_WIN(human_won) \
    do { \
        if (NativeHarness_TakeRoundEnd(NATIVE_HARNESS_END_WIN)) { \
            (human_won) = 1; \
            return 1; \
        } \
    } while (0)

/* Stage_PlaceStageOpponents tells the harness each stage opponent it places: the preset's opponent kind (12 Bastille
 * shield, 13 Mantid, 14 boss, 15 Tal Set escort, 16 and others), the control mode it gave the slot and the Bastille
 * shield the match counters hold after it. The harness answers nothing: it records what the trial's boss encounter was. */
void NativeHarness_NoteStageOpponent(int kind, int control_mode, int shield);

/* The scenario harness (code/sys/n64/harness) asks the game for a match
 * through these calls, and the game answers them at the points where the cartridge itself starts one. The harness
 * variant of the program links harness.c; every other program links harness_off.c, whose calls answer 0, so a shipped
 * game never starts a match the player did not ask for. Plain ints only:
 * the game's units and the host's read the same struct. */

enum {
    NATIVE_HARNESS_SEATS = 4,
    /* The two ways the cartridge starts a match without a player building it. */
    NATIVE_HARNESS_ATTRACT = 0,  /* Random_SetupRandomTeams then Stage_StartConfiguredMatch: bots only, the title demo */
    NATIVE_HARNESS_QUICKPLAY = 1 /* Frontend_StartQuickplayPlayers: humans first, bots in the other seats */
};

typedef struct NativeHarnessMatch {
    int start;   /* NATIVE_HARNESS_ATTRACT or NATIVE_HARNESS_QUICKPLAY */
    int humans;  /* 0 for the attract demo, 1 to 4 for Quickplay */
    int bots;    /* attract: 2 to 4 seated bots. Quickplay: 4 minus humans */
    int level;   /* the level id g_selectedLevelId holds (0 PROVING GROUNDS to 35 STARLIGHT) */
    int kind;    /* g_currentResultMode.kind: 1 frag tag, 2 individual (Blood Lust) */
    int minutes; /* the time limit, 0 for none */
    int frag_limit, tag_limit; /* 0 for none */
    int skill;   /* the Quickplay bot rank, 0 easiest to 4 hardest */
    int characters[NATIVE_HARNESS_SEATS]; /* one per seat, humans first; -1 asks the cartridge's random pick */
    int viewports; /* attract: how many seats get their own split screen view, 0 keeps the cartridge's draw */
    int loadouts[NATIVE_HARNESS_SEATS]; /* one per seat: the weapon id the seat starts with and keeps, -1 for the cartridge's own */
} NativeHarnessMatch;

/* The weapon id a harness match pins the player settings slot 0 to 7 to, or -1 for none. The attract demo seats its bots
 * in slots 4 to 7, so loadouts[i] pins slot 4 + i. A Quickplay match seats its humans first in slots 0 to humans - 1, so
 * loadouts[i] pins human seat i (seat 0 is the player a promo capture follows, which then holds the weapon on screen). A
 * Quickplay bot seat is never pinned. */
static inline int NativeHarness_SeatWeapon(const NativeHarnessMatch *match, int slot)
{
    int seat;

    if (!match || slot < 0 || slot >= 2 * NATIVE_HARNESS_SEATS) {
        return -1;
    }
    if (match->start == NATIVE_HARNESS_QUICKPLAY) {
        seat = slot < match->humans && slot < NATIVE_HARNESS_SEATS ? slot : -1;
    } else {
        seat = slot >= NATIVE_HARNESS_SEATS ? slot - NATIVE_HARNESS_SEATS : -1;
    }
    return seat >= 0 && match->loadouts[seat] >= 0 ? match->loadouts[seat] : -1;
}

/* Game side (RANDOM_SETUPRANDOMTEAMS.c): pins every player settings slot as NativeHarness_SeatWeapon answers. */
void Random_PinHarnessWeapons(const NativeHarnessMatch *match);

/* The weapon id a computer seat is pinned to, or -1. record is the seat's player settings record. Only a harness match
 * pins a seat, so every other program answers -1. */
int NativeHarness_PinnedWeapon(const void *record);
/* Game side (WEAPONSELECT.c): for a pinned player (a Shared_ActorView) owns the pinned weapon, keeps its ammunition up
 * and makes it the next weapon. Answers 1 for a pinned player, 0 for every other. */
int Weapon_HoldPinned(void *player);
/* Game side (RANDOM_SETUPRANDOMTEAMS.c): tells the harness which weapon a pinned seat holds. */
void Random_NoteHarnessWeapon(const void *record, int selected, const char *name);
/* The harness records it (seat 0..7 of the player settings, the pinned weapon with the name the cartridge gives it, and
 * the weapon the seat has selected). */
void NativeHarness_NoteWeapon(int seat, int pinned, int selected, const char *name);

/* The frontend (Tsmos_UpdateFrontend) asks once per frame while the screen owner is one an idle attract demo may start
 * from. Answers 1 once per request with the match to start and fills *match. */
int NativeHarness_TakeMatch(int owner, NativeHarnessMatch *match);
/* The console's loader (code/sys/n64/match_bridge.c, in every program): the frontend asks beside NativeHarness_TakeMatch.
 * Answers 1 once per request a console command made (map, demo) when the owner can start it, and fills *match. */
int NativeConsole_TakeMatch(int owner, NativeHarnessMatch *match);
/* Answers 1 once per request: the frontend then enters every cartridge cheat code through Encoded_ApplyCheatCode. */
int NativeHarness_TakeCheats(void);
/* The game tells the harness what it did: the match it seated (characters as seated, after any random pick), and the
 * cheat word after it entered every code with how many of the codes matched. */
void NativeHarness_NoteMatch(const NativeHarnessMatch *seated);
void NativeHarness_NoteCheats(int matched, int flags);

/* Game side (TSMOS_UPDATEFRONTEND.c): runs a pending harness request at the attract demo's own start point. Answers 1
 * when it started a match, so the caller resets the idle timer as after the cartridge's own demo. */
int Frontend_RunHarnessRequest(int owner);
/* Game side (RANDOM_SETUPRANDOMTEAMS.c): the attract demo's own seating with the bot count, characters and level of the
 * request in place of the draws. Fills seated with what it seated. */
void Random_SetupHarnessTeams(const NativeHarnessMatch *match, NativeHarnessMatch *seated);
/* Game side (ENCODED_APPLYCHEATCODE.c): enters each of the twelve cartridge codes in turn through the code check of the
 * cheat entry screen. Answers how many codes matched and leaves the cheat word in *flags. */
int Encoded_ApplyEveryCheatCode(int *flags);

#endif
