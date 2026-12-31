/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What the dedicated server has in place of the scenario runner and the still capture. A
 * match comes from the console alone (client/cl_runner_match.c), no scenario plays and no picture
 * is ever due.
 */
#include <stdio.h>

#include "client/cl_runner_match.h"
#include "game/include/PORT/CAPTURE.H"
#include "game/include/PORT/RUNNER_MATCH.H"
#include "qcommon/com_matchspec.h"

/**
 * Takes the match the console asked for.
 *
 * @param owner The screen the frontend shows.
 * @param match Receives the match.
 * @return 1 once per request, else 0.
 */
int Runner_TakeMatch(int owner, RunnerMatch *match) {
    return Runner_TakeConsoleMatch(owner, match);
}

/**
 * Takes the round end the console asked for.
 *
 * @param kind RUNNER_END_TIME_UP, the only end the console asks for, or RUNNER_END_WIN.
 * @return 1 once per request, else 0.
 */
int Runner_TakeRoundEnd(int kind) {
    return kind == RUNNER_END_TIME_UP && Runner_TakeConsoleRoundEnd();
}

/**
 * Tells that no scenario drives a seat.
 *
 * @return 0.
 */
int Runner_BotPilot(void) {
    return 0;
}

/**
 * Tells that no scenario enters the cheat codes.
 *
 * @return 0.
 */
int Runner_TakeCheats(void) {
    return 0;
}

/**
 * Tells that no scenario moves a cursor over the previews.
 *
 * @param owner Not read.
 * @param count Not read.
 * @param shown Not read.
 * @param place Not written.
 * @return 0.
 */
int Runner_TakePreview(int owner, int count, int shown, int *place) {
    (void)owner;
    (void)count;
    (void)shown;
    (void)place;
    return 0;
}

/**
 * Tells the operator which match the game seated.
 *
 * @param seated The match.
 */
void Runner_NoteMatch(const RunnerMatch *seated) {
    const char *level = Com_MatchLevelName(seated->level);
    (void)printf("match: %d players and %d bots on %s\n", seated->humans, seated->bots,
                 level ? level : "an unnamed arena");
    if (fflush(stdout) != 0)
        (void)fputs("server: the standard output cannot be flushed\n", stderr);
}

/**
 * Takes the opponent a trial seats.
 *
 * @param kind Not read.
 * @param control_mode Not read.
 * @param shield Not read.
 */
void Runner_NoteStageOpponent(int kind, int control_mode, int shield) {
    (void)kind;
    (void)control_mode;
    (void)shield;
}

/**
 * Takes the weapon of a pinned seat, of which there is none.
 *
 * @param seat Not read.
 * @param pinned Not read.
 * @param selected Not read.
 * @param name Not read.
 */
void Runner_NoteWeapon(int seat, int pinned, int selected, const char *name) {
    (void)seat;
    (void)pinned;
    (void)selected;
    (void)name;
}

/**
 * Takes the outcome of the cheat codes.
 *
 * @param matched Not read.
 * @param flags Not read.
 */
void Runner_NoteCheats(int matched, int flags) {
    (void)matched;
    (void)flags;
}

/**
 * Tells the game that its flyover steps by the frame time.
 *
 * @return 0.
 */
int Capture_FixedStep(void) {
    return 0;
}

/**
 * Takes the end of a built frame.
 *
 * @param flyover Not read.
 * @param seconds Not read.
 * @param playing Not read.
 * @param drawn Not read.
 */
/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the seam takes the game's own signature. */
void Capture_FrameBuilt(int flyover, float seconds, int playing, int drawn) {
    (void)flyover;
    (void)seconds;
    (void)playing;
    (void)drawn;
}

/**
 * Tells that no still is due.
 *
 * @return 0.
 */
int Capture_StillDue(void) {
    return 0;
}

/**
 * Leaves a new player profile empty.
 *
 * @param slot Not read.
 * @param profile Not written.
 */
void Capture_SeedProfile(int slot, void *profile) {
    (void)slot;
    (void)profile;
}
