// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @module The one pause of the game. See PORT/PAUSE_STATE.H.
 */
#include <stdint.h>

#include "COMMON/GAME_SESSION.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/MUSIC_TRACKS.H"
#include "PORT/PAUSE_STATE.H"
#include "audio/s_events.h"
#include "input/in_players.h"
#include "input/in_plugin.h"
#include "motech/status.h"

/** The ramp of the match music down and back up, one second as on the cartridge. */
enum { PAUSE_MUSIC_RAMP_MS = 1000 };

/** The ramp that gives the menu music of a quit or of the Options its full gain. The stopped match song is gone before. */
enum { PAUSE_MUSIC_LEAVE_MS = 50 };

/** Whose music a pause has. */
typedef enum PauseMusic {
    PAUSE_MUSIC_MATCH = 0, /* the match's own track, muted under the bay */
    PAUSE_MUSIC_OPTIONS,   /* the menu music, heard over the Options */
    PAUSE_MUSIC_FADES      /* the menu music on its way out, and the track of the match still waits */
} PauseMusic;

static MoTechPause s_pause;
static bool s_world_hold;
static bool s_world_hidden;
static bool s_audio_held;
static bool s_music_muted;
static bool s_music_left; /* a confirmed quit: the bay still stands and no longer mutes the music */
static PauseMusic s_music;
static uint32_t s_match_track; /* the track the Options took the place of */
static uint64_t s_rumble_cuts_seen;

/**
 * Holds or releases the gameplay sounds. A run with no audio device has nothing to hold. A mixer with no room is asked
 * again at the next change of a reason, and the game tells its reasons on every tick.
 */
static void pause_hold_audio(bool held) {
    const int status = S_GameplayHold(held);
    if (status == MOTECH_ERR_FULL) {
        return;
    }
    if (status != MOTECH_OK && status != MOTECH_ERR_CONTRACT) {
        G_Fatal("pause: the gameplay audio hold %d failed with status %d", (int)held, status);
    }
    s_audio_held = held;
}

/** Ramps the music out or back in. A run with no device or a full mixer is treated as the gameplay hold treats it. */
static void pause_mute_music(bool muted, uint32_t milliseconds) {
    const int status = S_MusicGain(muted ? 0.0f : 1.0f, milliseconds);
    if (status == MOTECH_ERR_FULL) {
        return;
    }
    if (status != MOTECH_OK && status != MOTECH_ERR_CONTRACT) {
        G_Fatal("pause: the music mute %d failed with status %d", (int)muted, status);
    }
    s_music_muted = muted;
}

/** Stops every motor. A port with no pad or no motor has none to stop. */
static void pause_stop_motors(void) {
    for (int port = 0; port < IN_PLAYERS; ++port) {
        const int status = IN_Rumble(port, 0.0f, 0u);
        if (status != MOTECH_OK && status != MOTECH_ERR_UNSUPPORTED &&
            status != MOTECH_ERR_NOT_FOUND) {
            G_Fatal("pause: stopping the motor of port %d failed with status %d", port, status);
        }
    }
}

/** Starts a track in place of the one in force, which stops at once. */
static void pause_swap_track(uint32_t track) {
    G_MusicCut();
    G_MusicPlay(track);
}

void G_PauseMusicMatch(void) {
    if (s_music == PAUSE_MUSIC_MATCH) {
        return;
    }
    s_music = PAUSE_MUSIC_MATCH;
    if (G_MusicCurrent() == MUSIC_TRACK_MENU) {
        pause_swap_track(s_match_track);
    }
}

/** Gives every part of the game what the pause now asks of it. */
static void pause_apply(void) {
    const MoTechPauseOutputs outputs = motech_pause_outputs(&s_pause);
    g_gameSession.simFrozen = s_world_hold || outputs.sim_frozen;
    g_gameSession.matchPaused = (s_pause.reasons & (uint32_t)MOTECH_PAUSE_MENU) != 0u;
    g_gameSession.rumbleHeld = !outputs.rumble_allowed;
    const bool quiet = s_world_hidden || outputs.gameplay_audio_hold;
    if (quiet != s_audio_held) {
        pause_hold_audio(quiet);
    }
    if (!g_gameSession.matchPaused) {
        G_PauseMusicMatch();
    }
    s_music_left = s_music_left && g_gameSession.matchPaused;
    const bool mute = g_gameSession.matchPaused && !s_music_left && s_music != PAUSE_MUSIC_OPTIONS;
    if (mute != s_music_muted) {
        pause_mute_music(mute, PAUSE_MUSIC_RAMP_MS);
    }
    if (motech_pause_take_rumble_cut(&s_pause, &s_rumble_cuts_seen)) {
        pause_stop_motors();
    }
}

void G_PauseStateReset(void) {
    const int status = motech_pause_init(&s_pause, MOTECH_PAUSE_SOLO);
    if (status != MOTECH_OK) {
        G_Fatal("pause: motech_pause_init failed with status %d", status);
    }
    s_world_hold = false;
    s_world_hidden = false;
    s_rumble_cuts_seen = 0u;
    s_music = PAUSE_MUSIC_MATCH; /* a new session starts its own music */
    pause_apply();
}

void G_PauseReason(MoTechPauseReason reason, bool active) {
    const int status = motech_pause_set(&s_pause, reason, active);
    if (status != MOTECH_OK) {
        G_Fatal("pause: reason %d was refused with status %d", (int)reason, status);
    }
    pause_apply();
}

void G_PauseSession(MoTechPauseSession session) {
    const int status = motech_pause_set_session(&s_pause, session);
    if (status != MOTECH_OK) {
        G_Fatal("pause: session %d was refused with status %d", (int)session, status);
    }
    pause_apply();
}

void G_PauseWorldHold(bool held) {
    s_world_hold = held;
    pause_apply();
}

void G_PauseWorldHidden(bool hidden) {
    s_world_hidden = hidden;
    pause_apply();
}

void G_PauseMusicLeave(void) {
    s_music_left = true;
    pause_mute_music(false, PAUSE_MUSIC_LEAVE_MS);
}

void G_PauseMusicOptions(void) {
    if (!g_gameSession.matchPaused || s_music == PAUSE_MUSIC_OPTIONS) {
        return;
    }
    if (s_music == PAUSE_MUSIC_MATCH) {
        s_match_track = G_MusicCurrent();
        pause_swap_track(MUSIC_TRACK_MENU);
    }
    s_music = PAUSE_MUSIC_OPTIONS;
    pause_mute_music(false, PAUSE_MUSIC_LEAVE_MS);
}

void G_PauseMusicFade(void) {
    if (s_music == PAUSE_MUSIC_OPTIONS) {
        s_music = PAUSE_MUSIC_FADES;
        pause_apply();
    }
}

bool G_PauseStands(void) {
    return motech_pause_outputs(&s_pause).sim_frozen;
}

bool G_MatchPaused(void) {
    return g_gameSession.matchPaused != 0;
}
