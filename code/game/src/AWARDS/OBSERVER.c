/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The place of an achievement service that judges the game by its memory. See PORT/OBSERVER.H.
 */
#include <stddef.h>
#include <stdio.h>

#include "PORT/CARTRIDGE_MEMORY.H"
#include "PORT/CHEATS.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/OBSERVER.H"
#include "PORT/PAUSE_STATE.H"
#include "ui/ui_message.h"

static MoTechAchievementObserver s_observer;
static bool s_open;
static bool s_cheats;                /* what the service was told last */
static MoTechObserverState s_state;  /* what the log was told last */

/**
 * Tells whether a cheat is on: one of the four of the cartridge, or a switch of the Cheats page that opens what the cartridge opens
 * with one. The switches of a pack open the pack alone, so they are none.
 * @return True for any.
 */
static bool cheat_active(void) {
    static const char *const switches[] = {"g_unlockAllCharacters", "g_unlockAllWeapons", "g_unlockAllTrials"};
    for (int i = 0; i < CHEAT_COUNT; i++) {
        if (Cheat_IsOn(i)) {
            return true;
        }
    }
    for (size_t i = 0; i < sizeof switches / sizeof switches[0]; i++) {
        if (G_OptionToggle(switches[i])) {
            return true;
        }
    }
    return false;
}

/** Tells the service about the cheats when that changed. */
static void tell_cheats(void) {
    const bool active = cheat_active();
    if (active != s_cheats) {
        s_cheats = active;
        s_observer.cheats(s_observer.self, active);
    }
}

/** Names on stderr what a loaded set asks for and the game does not have. */
static void log_state(void) {
    MoTechObserverStatus status;
    uint32_t address = 0;
    s_observer.status(s_observer.self, &status);
    if (status.state == s_state) {
        return;
    }
    s_state = status.state;
    if (status.state != MOTECH_OBSERVER_WATCHING) {
        return;
    }
    (void)fprintf(stderr, "observer: %u achievements, %u done, %u not covered\n", status.total, status.unlocked, status.unsupported);
    for (size_t i = 0; s_observer.missing_at(s_observer.self, i, &address); i++) {
        (void)fprintf(stderr, "observer: address 0x%06x is not covered\n", address);
    }
}

/** Shows the next message of the service once the last one is gone. */
static void show_notice(void) {
    MoTechObserverNotice notice;
    if (!UI_MessageBusy() && s_observer.take_notice(s_observer.self, &notice)) {
        UI_MessageShow(notice.title, notice.text);
    }
}

/**
 * Opens a service over the memory of the game.
 * @param open The function of the plugin.
 * @param setup What the program tells the plugin.
 * @return MOTECH_OK, MOTECH_ERR_EXISTS while one is open, or the refusal of the plugin.
 */
int Observer_Open(MoTechObserverOpen open, const MoTechObserverSetup *setup) {
    if (s_open) {
        return MOTECH_ERR_EXISTS;
    }
    const MoTechMemoryPeek memory = CartridgeMemory_Peek();
    MoTechObserverSetup full = *setup;
    full.memory = &memory;
    const int status = open(&full, &s_observer);
    s_open = status == MOTECH_OK;
    s_cheats = false;
    s_state = MOTECH_OBSERVER_SIGNED_OUT;
    return status;
}

/**
 * Lets the service judge the game after a tick and shows its next message.
 * @param ran True when the tick ran the game.
 */
void Observer_Tick(bool ran) {
    if (!s_open) {
        return;
    }
    tell_cheats();
    if (ran && !G_PauseStands()) {
        s_observer.frame(s_observer.self);
    } else {
        s_observer.idle(s_observer.self);
    }
    log_state();
    show_notice();
}

/** Closes the service. */
void Observer_Close(void) {
    if (s_open) {
        s_observer.close(s_observer.self);
        s_open = false;
    }
}
