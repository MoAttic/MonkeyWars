/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one pending match request of the console commands, and the match spec conversions.
 *
 * A console command (map, demo) asks for a match here. The frontend takes it once per frame through Runner_TakeMatch
 * (PORT/RUNNER_MATCH.H), which asks Runner_TakeConsoleMatch before the scenario runner's own request.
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
 * Quickmatch match from the main menu.
 * @param owner The screen owner the frontend shows.
 * @param match Receives the request when it starts from this owner.
 * @return 1 once per request when it was taken, else 0.
 */
int Runner_TakeConsoleMatch(int owner, RunnerMatch *match);

#ifdef __cplusplus
}
#endif

#endif
