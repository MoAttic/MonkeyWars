/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The match of one mode as the game plays it. See mode_host.h.
 */
#include "modes/mode_host.h"

static_assert(MODE_HOST_SEATS <= 32, "enter has a bit for each seat");

/** States one fact about one seat. */
typedef int (*StateFact)(ModeHost *host, const ModeHostSeat *now, uint32_t seat);

/**
 * Makes the step for one call into MoTech, with no effect in it.
 * @param host The host.
 * @return The step.
 */
static MoTechGameStep step_of(ModeHost *host) {
    return (MoTechGameStep){.match = &host->match,
                            .random = &host->random,
                            .effects = host->effects,
                            .effect_capacity = MODE_HOST_EFFECTS};
}

/**
 * Carries out what a mode asked for in one call.
 * @param host The host.
 * @param step The step of the call.
 * @param status What the call returned.
 * @return The status, or MOTECH_ERR_UNSUPPORTED for an effect the game does not have.
 */
static int carry_out(ModeHost *host, const MoTechGameStep *step, int status) {
    for (uint32_t i = 0; status == MOTECH_OK && i < step->effect_count; i++) {
        if (step->effects[i].kind != MOTECH_GAME_EFFECT_RESPAWN) {
            return MOTECH_ERR_UNSUPPORTED;
        }
        host->enter |= 1u << step->effects[i].seat;
    }
    return status;
}

/**
 * Tells whether a seat holds one of some flags.
 * @param host The host.
 * @param seat The seat.
 * @param flags The flags.
 * @return True when it does.
 */
static bool seat_is(const ModeHost *host, uint32_t seat, uint32_t flags) {
    return (host->seats[seat].flags & flags) != 0;
}

/**
 * Starts a match.
 * @param host Receives the match.
 * @param setup What it starts from.
 * @return MOTECH_OK or the refusal of MoTech.
 */
int ModeHost_Start(ModeHost *host, const ModeHostSetup *setup) {
    *host = (ModeHost){0};
    if (setup->teams > MODE_HOST_SEATS) {
        return MOTECH_ERR_INVALID;
    }
    motech_shared_random_start(&host->random, setup->seed);
    for (uint32_t i = 0; i < MODE_HOST_SEATS; i++) {
        host->seats[i].flags = setup->seated[i] ? MOTECH_GAME_SEAT_PRESENT : 0;
        host->seats[i].team = setup->seated[i] ? setup->team[i] : MOTECH_GAME_TEAM_NONE;
    }
    const MoTechGameSetup match = {.mode = setup->mode,
                                   .seats = host->seats,
                                   .teams = host->teams,
                                   .values = setup->values,
                                   .seat_count = MODE_HOST_SEATS,
                                   .team_count = setup->teams,
                                   .value_count = setup->mode->rule_count,
                                   .ticks_per_second = MODE_HOST_TICKS,
                                   .markers = setup->markers};
    MoTechGameStep step = step_of(host);
    return carry_out(host, &step, motech_game_match_start(&step, &match));
}

/**
 * Tells whether a match runs.
 * @param host The host.
 * @return True in a round and between two.
 */
bool ModeHost_Runs(const ModeHost *host) {
    return host->match.phase == MOTECH_GAME_PHASE_PLAY || host->match.phase == MOTECH_GAME_PHASE_ROUND_OVER;
}

/**
 * Tells whether the game may place a seat.
 * @param host The host.
 * @param seat The seat.
 * @return True for a seat that takes part in the round and does not stand.
 */
bool ModeHost_MayEnter(const ModeHost *host, uint32_t seat) {
    return host->match.phase == MOTECH_GAME_PHASE_PLAY && seat < MODE_HOST_SEATS &&
           seat_is(host, seat, MOTECH_GAME_SEAT_PRESENT) &&
           !seat_is(host, seat, MOTECH_GAME_SEAT_ALIVE | MOTECH_GAME_SEAT_OUT);
}

/**
 * States that a seat left when it does not sit any more.
 * @param host The host.
 * @param now What the game sees.
 * @param seat The seat.
 * @return MOTECH_OK or the refusal.
 */
static int state_left(ModeHost *host, const ModeHostSeat *now, uint32_t seat) {
    if (now[seat].seated || !seat_is(host, seat, MOTECH_GAME_SEAT_PRESENT)) {
        return MOTECH_OK;
    }
    MoTechGameStep step = step_of(host);
    return carry_out(host, &step, motech_game_match_left(&step, seat));
}

/**
 * States that a seat fell when it stood before and does not stand now.
 * @param host The host.
 * @param now What the game sees.
 * @param seat The seat.
 * @return MOTECH_OK or the refusal.
 */
static int state_fall(ModeHost *host, const ModeHostSeat *now, uint32_t seat) {
    if (now[seat].standing || !seat_is(host, seat, MOTECH_GAME_SEAT_ALIVE)) {
        return MOTECH_OK;
    }
    uint32_t credited = now[seat].credited;
    if (credited >= MODE_HOST_SEATS || !seat_is(host, credited, MOTECH_GAME_SEAT_PRESENT)) {
        credited = MOTECH_GAME_SEAT_NONE; /* nobody, or one that has left */
    }
    MoTechGameStep step = step_of(host);
    return carry_out(host, &step, motech_game_match_eliminated(&step, seat, credited));
}

/**
 * States that a seat entered the world when it stands now and did not before.
 * @param host The host.
 * @param now What the game sees.
 * @param seat The seat.
 * @return MOTECH_OK or the refusal.
 */
static int state_entry(ModeHost *host, const ModeHostSeat *now, uint32_t seat) {
    if (!now[seat].standing || !ModeHost_MayEnter(host, seat)) {
        return MOTECH_OK;
    }
    MoTechGameStep step = step_of(host);
    return carry_out(host, &step, motech_game_match_spawned(&step, seat));
}

/**
 * States one kind of fact for every seat while the round runs. The first seat turns with the ticks, so no seat always falls
 * first when two fall in one frame.
 * @param host The host.
 * @param now What the game sees.
 * @param state States the fact for one seat.
 * @return MOTECH_OK or the first refusal.
 */
static int state_all(ModeHost *host, const ModeHostSeat *now, StateFact state) {
    const uint32_t first = (uint32_t)(host->match.tick % MODE_HOST_SEATS);
    int status = MOTECH_OK;
    for (uint32_t i = 0; i < MODE_HOST_SEATS; i++) {
        if (status != MOTECH_OK || host->match.phase != MOTECH_GAME_PHASE_PLAY) {
            break;
        }
        status = state(host, now, (first + i) % MODE_HOST_SEATS);
    }
    return status;
}

/**
 * Waits between two rounds, then starts the next and lets every seat enter.
 * @param host The host.
 * @param now What the game sees.
 * @param elapsed The time of the frame in ticks.
 * @return MOTECH_OK or the refusal.
 */
static int wait_for_round(ModeHost *host, const ModeHostSeat *now, float elapsed) {
    host->pause += elapsed;
    if (host->pause < (float)MODE_HOST_PAUSE) {
        return MOTECH_OK;
    }
    host->pause = 0.0f;
    host->clock = 0.0f;
    MoTechGameStep step = step_of(host);
    int status = carry_out(host, &step, motech_game_match_next_round(&step));
    if (status == MOTECH_OK) {
        status = state_all(host, now, state_left);
    }
    for (uint32_t i = 0; status == MOTECH_OK && i < MODE_HOST_SEATS; i++) {
        host->enter |= ModeHost_MayEnter(host, i) ? 1u << i : 0u;
    }
    return status;
}

/**
 * Runs one frame.
 * @param host The host.
 * @param seats What the game sees.
 * @param elapsed The time of the frame in ticks.
 * @return MOTECH_OK or the refusal.
 */
int ModeHost_Frame(ModeHost *host, const ModeHostSeat seats[MODE_HOST_SEATS], float elapsed) {
    static const StateFact facts[] = {state_left, state_fall, state_entry};
    int status = MOTECH_OK;

    host->enter = 0;
    if (host->match.phase == MOTECH_GAME_PHASE_ROUND_OVER) {
        return wait_for_round(host, seats, elapsed);
    }
    for (uint32_t i = 0; status == MOTECH_OK && i < sizeof facts / sizeof facts[0]; i++) {
        status = state_all(host, seats, facts[i]);
    }
    host->clock += elapsed;
    while (status == MOTECH_OK && host->clock >= 1.0f && host->match.phase == MOTECH_GAME_PHASE_PLAY) {
        host->clock -= 1.0f;
        MoTechGameStep step = step_of(host);
        status = carry_out(host, &step, motech_game_match_tick(&step));
    }
    return status;
}

/**
 * Reads what a seat is shown.
 * @param host The host.
 * @param seat The seat.
 * @param out Receives the numbers.
 * @return MOTECH_OK or the refusal of the mode.
 */
int ModeHost_Display(const ModeHost *host, uint32_t seat, ModeHostDisplay *out) {
    MoTechGameHudItem items[MOTECH_GAME_HUD_MAX];
    uint32_t count = 0;
    const int status = motech_game_match_hud(&host->match, seat, items, MOTECH_GAME_HUD_MAX, &count);
    if (status != MOTECH_OK) {
        return status;
    }
    *out = (ModeHostDisplay){.time = -1.0f};
    for (uint32_t i = 0; i < count; i++) {
        if (items[i].kind == MOTECH_GAME_HUD_SCORE) {
            out->score = items[i].value;
        } else if (items[i].kind == MOTECH_GAME_HUD_CLOCK && items[i].limit > 0) {
            out->time = (float)items[i].value;
        }
    }
    return MOTECH_OK;
}
