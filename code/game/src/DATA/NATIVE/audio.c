/**
 * @module Game side audio calls over audio/s_events.h and the voice handles gameplay owners keep.
 */
#include "PORT/GAME_AUDIO.H"

#include "audio/s_events.h"
#include "audio/s_plugin.h"
#include "PORT/GAME_FAIL.H"
#include "motech/status.h"

enum { VOICE_SLOTS = 128 };

typedef struct VoiceSlot {
    uint32_t voice;
    uint32_t cue;
    intptr_t owner;
    S_EventSource source;
} VoiceSlot;

static VoiceSlot s_slots[VOICE_SLOTS];
static uint32_t s_music;
static uint32_t s_arena_music; /* the track the match loops, 0 before the first match */

/**
 * Remembers one started voice, reusing a slot whose voice ended.
 * @param voice Handle from S_EventPlay.
 * @param cue Cue the voice plays.
 * @param owner Owner key.
 * @param source Where and how it plays.
 */
static void slot_keep(uint32_t voice, uint32_t cue, intptr_t owner, const S_EventSource *source) {
    VoiceSlot *free_slot = nullptr;

    for (int i = 0; i < VOICE_SLOTS; ++i) {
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
    for (int i = 0; i < VOICE_SLOTS; ++i) {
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
    for (int i = 0; i < VOICE_SLOTS; ++i) {
        if (s_slots[i].voice == voice) {
            s_slots[i] = (VoiceSlot){};
        }
    }
}

void G_SoundStopOwner(intptr_t owner) {
    for (int i = 0; i < VOICE_SLOTS; ++i) {
        if (s_slots[i].voice != 0 && s_slots[i].owner == owner) {
            G_SoundStop(s_slots[i].voice);
        }
    }
}

void G_SoundStopExcept(intptr_t owner) {
    for (int i = 0; i < VOICE_SLOTS; ++i) {
        if (s_slots[i].voice != 0 && s_slots[i].owner != owner) {
            G_SoundStop(s_slots[i].voice);
        }
    }
}

void G_SoundStopAll(void) {
    for (int i = 0; i < VOICE_SLOTS; ++i) {
        if (s_slots[i].voice != 0) {
            G_SoundStop(s_slots[i].voice);
        }
    }
}

bool G_SoundPlaying(uint32_t cue) {
    for (int i = 0; i < VOICE_SLOTS; ++i) {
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
    for (int i = 0; i < VOICE_SLOTS; ++i) {
        if (s_slots[i].voice == voice) {
            return s_slots[i].cue == cue && S_EventState(voice);
        }
    }
    return false;
}

void G_MusicPlay(uint32_t track) {
    s_music = track;
    if (track == 0) {
        (void)S_MusicEnd();
        return;
    }
    /* A run whose audio device did not open has no mixer and answers MOTECH_ERR_CONTRACT, and the open named why. A mixer
     * with no room answers MOTECH_ERR_FULL, and the event layer starts the track once there is some. Any other refusal is
     * a broken install: a track missing from the cue table or the pack, or a song that does not parse. */
    const int status = S_MusicTrack(track, 1.0f, track == s_arena_music);
    if (status != MOTECH_OK && status != MOTECH_ERR_CONTRACT && status != MOTECH_ERR_FULL) {
        G_Fatal("music track %u did not start: %s", (unsigned)track, motech_status_name(status));
    }
}

void G_MusicCut(void) {
    s_music = 0;
    const int status = S_MusicStop();
    /* A full ring leaves the song to the fade of the next track. */
    if (status != MOTECH_OK && status != MOTECH_ERR_CONTRACT && status != MOTECH_ERR_FULL) {
        G_Fatal("the music did not stop: %s", motech_status_name(status));
    }
}

int G_MusicArena(uint32_t track) {
    const int asked = S_MusicTrack(track, 1.0f, true);
    const int status = asked == MOTECH_ERR_FULL ? MOTECH_OK : asked; /* it starts once the mixer has room */
    if (status == MOTECH_OK || status == MOTECH_ERR_CONTRACT) {
        s_music = track;
        s_arena_music = track;
    }
    return status;
}

uint32_t G_MusicCurrent(void) {
    return s_music;
}

void G_EffectMix(float level) {
    /* the cartridge adds 40 of the 127 steps of a sound's effect mix at the full level (0x800C3E24) */
    constexpr float FULL_LEVEL = 40.0f / 127.0f;
    const float nonnegative = level < 0.0f ? 0.0f : level;
    const float clamped = nonnegative > 1.0f ? 1.0f : nonnegative;

    (void)S_EffectMix(clamped * FULL_LEVEL);
}
