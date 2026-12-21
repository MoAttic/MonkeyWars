/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cl_match_bridge.h"
#include <pthread.h>
#include <string.h>

void NativeMatch_FromSpec(NativeRunnerMatch *match, const Com_MatchSpec *spec)
{
    *match = (NativeRunnerMatch){
        .start = spec->players ? NATIVE_RUNNER_QUICKMATCH : NATIVE_RUNNER_ATTRACT,
        .humans = spec->players,
        .bots = spec->bots,
        .level = spec->map,
        .kind = spec->mode,
        .minutes = spec->minutes,
        .frag_limit = spec->frag_limit,
        .tag_limit = spec->tag_limit,
        .skill = spec->difficulty,
        .viewports = spec->viewports,
    };
    for (int i = 0; i < NATIVE_RUNNER_SEATS; ++i) {
        match->characters[i] = spec->characters[i];
        match->loadouts[i] = spec->weapons[i];
    }
}

void NativeMatch_ToSpec(Com_MatchSpec *spec, const NativeRunnerMatch *match)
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
    for (int i = 0; i < NATIVE_RUNNER_SEATS; ++i) {
        spec->characters[i] = match->characters[i];
        spec->weapons[i] = match->loadouts[i];
    }
}

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static NativeRunnerMatch pending;
static bool waiting;

bool NativeConsole_RequestMatch(const Com_MatchSpec *spec, char *err, size_t err_size)
{
    if (!Com_MatchSpecValidate(spec, err, err_size)) return false;
    pthread_mutex_lock(&lock);
    NativeMatch_FromSpec(&pending, spec);
    waiting = true;
    pthread_mutex_unlock(&lock);
    return true;
}

bool NativeConsole_MatchPending(void)
{
    pthread_mutex_lock(&lock);
    const bool result = waiting;
    pthread_mutex_unlock(&lock);
    return result;
}

void NativeConsole_CancelMatch(void)
{
    pthread_mutex_lock(&lock);
    waiting = false;
    pthread_mutex_unlock(&lock);
}

int NativeConsole_TakeMatch(int owner, NativeRunnerMatch *match)
{
    int taken = 0;
    pthread_mutex_lock(&lock);
    if (waiting) {
        const bool ready = pending.start == NATIVE_RUNNER_ATTRACT
                               ? owner == NATIVE_MATCH_OWNER_MAIN_MENU || owner == NATIVE_MATCH_OWNER_PRESS_ANY_BUTTON
                               : owner == NATIVE_MATCH_OWNER_MAIN_MENU;
        if (ready) {
            *match = pending;
            waiting = false;
            taken = 1;
        }
    }
    pthread_mutex_unlock(&lock);
    return taken;
}
