/**
 * @module Game side audio calls over audio/s_events.h and the voice handles gameplay owners keep.
 */
#include "PORT/GAME_AUDIO.H"

#include "audio/s_events.h"
#include "audio/s_plugin.h"
#include "PORT/GAME_FAIL.H"
#include "PORT/MUSIC_TRACKS.H"
#include "qcommon/com_seat.h"
#include "motech/status.h"

constexpr size_t VOICE_SLOTS = COM_SEAT_MAX * S_VOICES_PER_SEAT; /* every voice the mixer can hold */

typedef struct VoiceSlot {
    uint32_t voice;
    uint32_t cue;
    intptr_t owner;
    S_EventSource source;
} VoiceSlot;

static VoiceSlot s_slots[VOICE_SLOTS];

/** One song the game asks for. */
typedef struct Song {
    uint32_t track; /* 0 for silence */
    bool loops;     /* it repeats, whatever its own row says */
} Song;

/** The one record of what the music is and what it goes back to. */
static struct {
    Song asked;      /* what the title, a menu, the match or a trigger asked for last */
    Song returns;    /* what the running retaliation gives back */
    bool retaliates; /* a retaliation runs, and returns holds its song */
    bool options;    /* the Options of a paused match play the menu music, and asked waits for them to close */
} s_music;

/**
 * Remembers one started voice, reusing a slot whose voice ended.
 * @param voice Handle from S_EventPlay.
 * @param cue Cue the voice plays.
 * @param owner Owner key.
 * @param source Where and how it plays.
 */
static void slot_keep(uint32_t voice, uint32_t cue, intptr_t owner, const S_EventSource *source) {
    VoiceSlot *free_slot = nullptr;

    for (size_t i = 0; i < VOICE_SLOTS; ++i) {
        VoiceSlot *slot = &s_slots[i];
        if (slot->voice != 0 && !S_EventState(slot->voice)) {
            *slot = (VoiceSlot){};
        }
        if (slot->voice == 0 && free_slot == nullptr) {
            free_slot = slot;
        }
    }
    if (free_slot != nullptr) {
        *free_slot = (VoiceSlot){voice, cue, owner, *source};
    }
}

/**
 * Starts a cue and keeps its handle.
 * @param cue Cue id.
 * @param source Source parameters.
 * @param owner Owner key.
 * @return The voice handle, 0 when the cue did not start.
 */
static uint32_t play(uint32_t cue, const S_EventSource *source, intptr_t owner) {
    uint32_t voice = 0;

    /* A signed sound field of the game data holds -1 where there is no sound. */
    if (cue == UINT32_MAX) {
        return 0;
    }
    if (S_EventPlay(cue, source, &voice) != MOTECH_OK || voice == 0) {
        return 0;
    }
    slot_keep(voice, cue, owner, source);
    return voice;
}

void G_SoundPreload(void) {
    /* The event layer logs each failure, and the play of a sound that failed reports it again. */
    (void)S_EventsPreload();
}

uint32_t G_SoundFlat(uint32_t cue) {
    const S_EventSource source = {.gain = 1.0f, .pitch = 1.0f, .player = -1, .spatial = false};

    return play(cue, &source, -1);
}

uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    return G_SoundAtGain(cue, position, owner, 1.0f);
}

uint32_t G_SoundAtGain(uint32_t cue, CVector3 position, intptr_t owner, float gain) {
    return G_SoundShotGain(cue, position, owner, nullptr, gain);
}

uint32_t G_SoundShot(uint32_t cue, CVector3 position, intptr_t owner, const void *shooter) {
    return G_SoundShotGain(cue, position, owner, shooter, 1.0f);
}

uint32_t G_SoundShotGain(uint32_t cue, CVector3 position, intptr_t owner, const void *shooter, float gain) {
    const S_EventSource source = {
        .position = {position.x, position.y, position.z}, .gain = gain, .pitch = 1.0f, .player = -1, .spatial = true,
        .emitter = owner == -1 ? 0 : owner, .body = (intptr_t)shooter};

    return play(cue, &source, owner);
}

void G_SoundMove(uint32_t voice, CVector3 position) {
    if (voice == 0) {
        return;
    }
    for (size_t i = 0; i < VOICE_SLOTS; ++i) {
        VoiceSlot *slot = &s_slots[i];
        if (slot->voice != voice || !slot->source.spatial) {
            continue;
        }
        S_EventSource moved = slot->source;
        moved.position[0] = position.x;
        moved.position[1] = position.y;
        moved.position[2] = position.z;
        /* An owner at no place and a voice that ended are refused, and the sound stays where it was. */
        if (S_EventSet(voice, &moved) == MOTECH_OK) {
            slot->source = moved;
        }
        return;
    }
}

void G_SoundStop(uint32_t voice) {
    if (voice == 0) {
        return;
    }
    (void)S_EventStop(voice);
    for (size_t i = 0; i < VOICE_SLOTS; ++i) {
        if (s_slots[i].voice == voice) {
            s_slots[i] = (VoiceSlot){};
        }
    }
}

void G_SoundStopOwner(intptr_t owner) {
    for (size_t i = 0; i < VOICE_SLOTS; ++i) {
        if (s_slots[i].voice != 0 && s_slots[i].owner == owner) {
            G_SoundStop(s_slots[i].voice);
        }
    }
}

void G_SoundStopExcept(intptr_t owner) {
    for (size_t i = 0; i < VOICE_SLOTS; ++i) {
        if (s_slots[i].voice != 0 && s_slots[i].owner != owner) {
            G_SoundStop(s_slots[i].voice);
        }
    }
}

void G_SoundStopAll(void) {
    for (size_t i = 0; i < VOICE_SLOTS; ++i) {
        if (s_slots[i].voice != 0) {
            G_SoundStop(s_slots[i].voice);
        }
    }
}

bool G_SoundPlaying(uint32_t cue) {
    for (size_t i = 0; i < VOICE_SLOTS; ++i) {
        if (s_slots[i].voice != 0 && s_slots[i].cue == cue && S_EventState(s_slots[i].voice)) {
            return true;
        }
    }
    return false;
}

bool G_SoundVoicePlays(uint32_t voice, uint32_t cue) {
    if (voice == 0) {
        return false;
    }
    for (size_t i = 0; i < VOICE_SLOTS; ++i) {
        if (s_slots[i].voice == voice) {
            return s_slots[i].cue == cue && S_EventState(voice);
        }
    }
    return false;
}

/**
 * Hands a song to the mixer.
 * @param song The song, silence included.
 * @return MOTECH_OK, also when it waits for room in the mixer or no audio device opened, which the open named. Any other
 * status is a broken install: a track missing from the cue table or the pack, or a song that does not parse.
 */
static int song_start(Song song) {
    const int status = song.track == 0 ? S_MusicEnd() : S_MusicTrack(song.track, 1.0f, song.loops);
    return status == MOTECH_ERR_FULL || status == MOTECH_ERR_CONTRACT ? MOTECH_OK : status;
}

/** Hands a song to the mixer that the game cannot do without. */
static void song_need(Song song) {
    const int status = song_start(song);
    if (status != MOTECH_OK) {
        G_Fatal("music track %u did not start: %s", (unsigned)song.track, motech_status_name(status));
    }
}

/** Stops the mixer's song at once. A full ring and a run with no audio device are no failure. */
static void song_cut(void) {
    const int status = S_MusicStop();
    if (status != MOTECH_OK && status != MOTECH_ERR_CONTRACT && status != MOTECH_ERR_FULL) {
        G_Fatal("the music did not stop: %s", motech_status_name(status));
    }
}

/** Makes a song the one in force. It waits while the Options play their own. */
static void song_ask(Song song) {
    s_music.asked = song;
    if (!s_music.options) {
        song_need(song);
    }
}

/** Forgets a song that played to its end, as the cartridge does, so nothing brings it back. */
static void song_settle(void) {
    if (!s_music.options && S_MusicOver()) {
        s_music.asked = (Song){};
    }
}

void G_MusicPlay(uint32_t track) {
    const bool same = track == s_music.asked.track;

    song_ask((Song){.track = track, .loops = same && s_music.asked.loops});
}

void G_MusicStep(void) {
    if (s_music.asked.track == MUSIC_TRACK_VICTORY && !s_music.options && S_MusicOver()) {
        G_MusicPlay(MUSIC_TRACK_MENU);
    }
}

void G_MusicCut(void) {
    s_music.asked = (Song){};
    s_music.retaliates = false;
    s_music.options = false;
    song_cut();
}

int G_MusicArena(uint32_t track) {
    const Song arena = {.track = track, .loops = true};
    const int status = song_start(arena);

    s_music.retaliates = false;
    if (status == MOTECH_OK) {
        s_music.asked = arena;
        s_music.options = false;
    }
    return status;
}

void G_MusicRoundEnd(void) {
    s_music.retaliates = false;
    G_MusicPlay(MUSIC_TRACK_MENU);
}

void G_MusicRetaliation(void) {
    song_settle();
    if (!s_music.retaliates) {
        if (s_music.asked.track == 0) {
            return;
        }
        s_music.returns = s_music.asked;
        s_music.retaliates = true;
    }
    G_MusicPlay(MUSIC_TRACK_RETALIATION);
}

void G_MusicRetaliationEnd(void) {
    if (s_music.retaliates) {
        s_music.retaliates = false;
        song_ask(s_music.returns);
    }
}

void G_MusicOptions(bool open) {
    if (open == s_music.options) {
        return;
    }
    song_settle();
    s_music.options = open;
    if (s_music.asked.track != MUSIC_TRACK_MENU) {
        song_cut();
        song_need(open ? (Song){.track = MUSIC_TRACK_MENU} : s_music.asked);
    }
}

void G_EffectMix(float level) {
    /* the cartridge adds 40 of the 127 steps of a sound's effect mix at the full level (0x800C3E24) */
    constexpr float FULL_LEVEL = 40.0f / 127.0f;
    const float nonnegative = level < 0.0f ? 0.0f : level;
    const float clamped = nonnegative > 1.0f ? 1.0f : nonnegative;

    (void)S_EffectMix(clamped * FULL_LEVEL);
}
