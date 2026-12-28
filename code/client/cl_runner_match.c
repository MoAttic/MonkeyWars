/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one pending match request of the console commands, the pending round end and the match spec conversions.
 */
#include "cl_runner_match.h"

#include <limits.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "cl_runner_catalog.h"

static_assert(sizeof((RunnerMatch){0}.pack_boss) == sizeof((Com_TrialSpec){0}.pack_boss), "a name fits the request of the game");

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static RunnerMatch pending;
static bool waiting;
static atomic_bool round_end_waiting; /* asked every tick of a round, so it stays outside the lock */

/**
 * Converts a match spec to the match request the game takes.
 * @param match Receives the request.
 * @param spec The spec.
 */
void Runner_MatchFromSpec(RunnerMatch *match, const Com_MatchSpec *spec)
{
    *match = (RunnerMatch){
        .start = spec->players ? RUNNER_QUICKMATCH : RUNNER_ATTRACT,
        .humans = spec->players,
        .bots = spec->bots,
        .level = spec->map,
        .kind = spec->mode,
        .minutes = spec->minutes,
        .frag_limit = spec->frag_limit,
        .tag_limit = spec->tag_limit,
        .skill = spec->difficulty,
        .viewports = spec->viewports,
        .boss = 0,
        .pack_boss = {0},
    };
    for (int i = 0; i < RUNNER_SEATS; ++i) {
        match->characters[i] = spec->characters[i];
        match->loadouts[i] = spec->weapons[i];
    }
}

/**
 * Converts a match request back to a spec.
 * @param spec Receives the spec.
 * @param match The request.
 */
void Runner_MatchToSpec(Com_MatchSpec *spec, const RunnerMatch *match)
{
    *spec = (Com_MatchSpec){
        .map = match->level,
        .mode = match->kind,
        .players = match->humans,
        .bots = match->bots,
        .difficulty = match->skill,
        .minutes = match->minutes,
        .frag_limit = match->frag_limit,
        .tag_limit = match->tag_limit,
        .viewports = match->viewports,
    };
    for (int i = 0; i < RUNNER_SEATS; ++i) {
        spec->characters[i] = match->characters[i];
        spec->weapons[i] = match->loadouts[i];
    }
}

/**
 * A console command asks for a match. The spec is validated and kept as the one pending request, replacing an older
 * one that has not started. Any thread.
 * @param spec The match.
 * @param err Receives the reason of a refusal.
 * @param err_size Size of err.
 * @return True when the request is pending, false with the reason in err for an invalid spec.
 */
bool Runner_RequestMatch(const Com_MatchSpec *spec, char *err, size_t err_size)
{
    if (!Com_MatchSpecValidate(spec, err, err_size))
        return false;
    pthread_mutex_lock(&lock);
    Runner_MatchFromSpec(&pending, spec);
    waiting = true;
    pthread_mutex_unlock(&lock);
    return true;
}

/**
 * A network match asks for its Quickmatch. Unlike the match of a console command it may hold bots alone, which is no demo:
 * it neither ends on a press nor on the clock of the title. Any thread.
 * @param spec The match, whose views are taken as they stand.
 * @param err Receives the reason of a refusal.
 * @param err_size Size of err.
 * @return True when the request is pending, false with the reason in err for an invalid spec.
 */
bool Runner_RequestNetMatch(const Com_MatchSpec *spec, char *err, size_t err_size)
{
    if (!Com_MatchSpecValidate(spec, err, err_size))
        return false;
    pthread_mutex_lock(&lock);
    Runner_MatchFromSpec(&pending, spec);
    pending.start = RUNNER_QUICKMATCH;
    waiting = true;
    pthread_mutex_unlock(&lock);
    return true;
}

/**
 * A console command or a launch cvar asks for a one player trial. It replaces an older request. Any thread.
 * @param spec The launch.
 * @param err Receives the reason of a refusal.
 * @param err_size Size of err.
 * @return True when the request is pending, false with the reason in err for a trial outside the arenas.
 */
bool Runner_RequestTrial(const Com_TrialSpec *spec, char *err, size_t err_size)
{
    /* A pack boss fights in an arena of a pack, which has a number past those of the cartridge. */
    const int levels = spec && spec->pack_boss[0] ? INT_MAX : COM_MATCH_LEVELS;
    if (!spec || spec->trial < 0 || spec->trial >= levels) {
        (void)snprintf(err, err_size, "no such trial");
        return false;
    }
    pthread_mutex_lock(&lock);
    pending = (RunnerMatch){.start = RUNNER_TRIAL, .humans = 1, .level = spec->trial, .boss = spec->boss, .pack_boss = {0}};
    pending.characters[0] = spec->character;
    if (spec->pack_boss[0]) {
        pending.start = RUNNER_BOSS;
        pending.kind = COM_MATCH_TEAMS;
        pending.humans = spec->partner == COM_PARTNER_HUMAN ? 2 : 1;
        pending.bots = spec->partner == COM_PARTNER_BOT ? 1 : 0;
        pending.skill = COM_MATCH_SKILL_MIDDLE;
        for (int i = 1; i < RUNNER_SEATS; ++i)
            pending.characters[i] = i == 1 ? spec->partner_character : COM_TRIAL_CHARACTER_AUTO;
        for (int i = 0; i < RUNNER_SEATS; ++i)
            pending.loadouts[i] = -1;
        memcpy(pending.pack_boss, spec->pack_boss, sizeof pending.pack_boss);
    }
    waiting = true;
    pthread_mutex_unlock(&lock);
    return true;
}

/**
 * Tests for a console request the frontend has not taken.
 * @return True while a request waits.
 */
bool Runner_MatchPending(void)
{
    pthread_mutex_lock(&lock);
    const bool result = waiting;
    pthread_mutex_unlock(&lock);
    return result;
}

/**
 * Drops a waiting console request.
 */
void Runner_CancelMatch(void)
{
    pthread_mutex_lock(&lock);
    waiting = false;
    pthread_mutex_unlock(&lock);
}

/**
 * The endmatch command asks the running round to end as its time limit does. Any thread.
 * @param in_play True while a match is in play.
 * @param err Receives the reason of a refusal.
 * @param err_size Size of err.
 * @return True when the request is pending, false with the reason in err outside a match.
 */
bool Runner_RequestRoundEnd(bool in_play, char *err, size_t err_size)
{
    if (!in_play) {
        (void)snprintf(err, err_size, "no match is in play");
        return false;
    }
    atomic_store(&round_end_waiting, true);
    return true;
}

/**
 * The round's side of the endmatch request.
 * @return 1 once per request, else 0.
 */
int Runner_TakeConsoleRoundEnd(void)
{
    return atomic_exchange(&round_end_waiting, false);
}

/**
 * Tells whether a round was asked to end and has not ended yet. Any thread.
 * @return True while the request waits.
 */
bool Runner_RoundEndWaiting(void)
{
    return atomic_load(&round_end_waiting);
}

/**
 * Drops an endmatch request no round took.
 */
void Runner_CancelRoundEnd(void)
{
    atomic_store(&round_end_waiting, false);
}

/**
 * The frontend's side of a console request: the idle demo starts from the main menu or Press Any Button, and a
 * Quickmatch match from the main menu.
 * @param owner The screen owner the frontend shows.
 * @param match Receives the request when it starts from this owner.
 * @return 1 once per request when it was taken, else 0.
 */
int Runner_TakeConsoleMatch(int owner, RunnerMatch *match)
{
    int taken = 0;
    if (!match)
        return 0;
    pthread_mutex_lock(&lock);
    if (waiting) {
        const bool ready = pending.start == RUNNER_QUICKMATCH
                               ? owner == RUNNER_OWNER_MAIN_MENU
                               : owner == RUNNER_OWNER_MAIN_MENU || owner == RUNNER_OWNER_PRESS_ANY_BUTTON;
        if (ready) {
            *match = pending;
            waiting = false;
            taken = 1;
        }
    }
    pthread_mutex_unlock(&lock);
    return taken;
}
