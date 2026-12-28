/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one pending match request of the console commands, and the match spec conversions.
 *
 * A console command (map, demo) asks for a match here. The frontend takes it once per frame through Runner_TakeMatch
 * (PORT/RUNNER_MATCH.H), which asks Runner_TakeConsoleMatch before the scenario runner's own request. The endmatch
 * command asks for the end of the round here, and the round takes it through Runner_TakeRoundEnd.
 */
#ifndef RAGE_RUNNER_MATCH_H
#define RAGE_RUNNER_MATCH_H

#include <stdbool.h>
#include <stddef.h>

#include "../game/include/PORT/RUNNER_MATCH.H"
#include "../qcommon/com_matchspec.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Converts a match spec to the match request the game takes.
 * @param match Receives the request.
 * @param spec The spec.
 */
void Runner_MatchFromSpec(RunnerMatch *match, const Com_MatchSpec *spec);

/**
 * Converts a match request back to a spec.
 * @param spec Receives the spec.
 * @param match The request.
 */
void Runner_MatchToSpec(Com_MatchSpec *spec, const RunnerMatch *match);

/**
 * A console command asks for a match. The spec is validated and kept as the one pending request, replacing an older
 * one that has not started. Any thread.
 * @param spec The match.
 * @param err Receives the reason of a refusal.
 * @param err_size Size of err.
 * @return True when the request is pending, false with the reason in err for an invalid spec.
 */
bool Runner_RequestMatch(const Com_MatchSpec *spec, char *err, size_t err_size);

/**
 * Asks for the Quickmatch of a network match, which may hold bots alone. It replaces an older request. Any thread.
 * @param spec The match, whose views are taken as they stand.
 * @param err Receives the reason of a refusal.
 * @param err_size Size of err.
 * @return True when the request is pending.
 */
bool Runner_RequestNetMatch(const Com_MatchSpec *spec, char *err, size_t err_size);

/**
 * A console command or a launch cvar asks for a one player trial. It replaces an older request. Any thread.
 * @param spec The launch.
 * @param err Receives the reason of a refusal.
 * @param err_size Size of err.
 * @return True when the request is pending, false with the reason in err for a trial outside the arenas.
 */
bool Runner_RequestTrial(const Com_TrialSpec *spec, char *err, size_t err_size);

/**
 * Tests for a console request the frontend has not taken.
 * @return True while a request waits.
 */
bool Runner_MatchPending(void);

/**
 * Drops a waiting console request.
 */
void Runner_CancelMatch(void);

/**
 * The frontend's side of a console request: the idle demo starts from the main menu or Press Any Button, and a
 * Quickmatch match from the main menu. A trial starts from either.
 * @param owner The screen owner the frontend shows.
 * @param match Receives the request when it starts from this owner.
 * @return 1 once per request when it was taken, else 0.
 */
int Runner_TakeConsoleMatch(int owner, RunnerMatch *match);

/**
 * The endmatch command asks the running round to end as its time limit does. Any thread.
 * @param in_play True while a match is in play.
 * @param err Receives the reason of a refusal.
 * @param err_size Size of err.
 * @return True when the request is pending, false with the reason in err outside a match.
 */
bool Runner_RequestRoundEnd(bool in_play, char *err, size_t err_size);

/**
 * The round's side of the endmatch request.
 * @return 1 once per request, else 0.
 */
int Runner_TakeConsoleRoundEnd(void);

/**
 * Tells whether a round was asked to end and has not ended yet. Any thread.
 * @return True while the request waits.
 */
bool Runner_RoundEndWaiting(void);

#ifdef __cplusplus
}
#endif

#endif
