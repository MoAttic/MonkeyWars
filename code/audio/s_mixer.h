/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The MonkeyWars pull mixer: PCM voices and the songs of a MoTech music transport mixed into 16 bit stereo, fed by a
 * command ring.
 */
#ifndef S_MIXER_H
#define S_MIXER_H

#include <stddef.h>
#include <stdint.h>

#include "audio/s_midi.h"
#include "audio/s_sample.h"
#include "motech/audio.h"
#include "motech/cvar.h"

/** The default of the archived master volume cvar s_volume, as the cvar text. */
#define S_MIXER_DEFAULT_VOLUME "0.8"
/** The default of the archived music volume cvar s_musicvolume, as the cvar text. */
#define S_MIXER_DEFAULT_MUSIC_VOLUME "0.5"
/** The default of the archived effects volume cvar s_sfxvolume, as the cvar text. */
#define S_MIXER_DEFAULT_SFX_VOLUME "1"
/** The default of the archived voice volume cvar s_voicevolume, as the cvar text. */
#define S_MIXER_DEFAULT_VOICE_VOLUME "1"

/**
 * The live volume cvars. The master scales every voice, the others one class each.
 * @behavior S_MixerReadVolumes reads them on the thread that sets them, and the audio side hears its last reading.
 * @invariant No member is null.
 */
typedef struct S_MixerVolumes {
    const MoTechCvar *master; /* s_volume */
    const MoTechCvar *sfx;    /* s_sfxvolume */
    const MoTechCvar *music;  /* s_musicvolume */
    const MoTechCvar *voice;  /* s_voicevolume */
} S_MixerVolumes;

/**
 * The mixer.
 * @behavior Answers play, stop and gain calls at once from shared voice slots and applies the data on the audio side
 * through the S_CommandRing at the start of each mix.
 * @invariant The producer calls play, stop, gain and music from one thread, and one other thread calls S_MixerMix.
 */
typedef struct S_Mixer S_Mixer;

/** The commands the ring holds for each voice slot, and never fewer than S_COMMAND_RING_DEFAULT in all. */
constexpr size_t S_MIXER_RING_PER_VOICE = 8;

/** How near two placed starts with no owner lie to count as one emitter, in world units. */
constexpr float S_EMITTER_RADIUS = 64.0f;

/** Who starts a sound, as far as the restart guard tells two starts apart. */
typedef struct S_Emitter {
    intptr_t owner;    /* 0 for none */
    bool placed;       /* position holds the place of the sound */
    float position[3]; /* read only without an owner */
} S_Emitter;

/** The start of a voice past what MoTechPlayDesc says. S_MixerStart takes the priority and the release time from here. */
typedef struct S_VoiceStart {
    uint32_t loop_start, loop_end; /* the frames a loop repeats, read only when the voice loops */
    float pitch;                   /* rate multiplier above 0, 1 is the recorded pitch */
    uint32_t priority;             /* a voice of a higher one is stolen later, 0 is the lowest */
    uint32_t release_us;           /* how long a stolen voice falls at pitch 1, under five milliseconds takes five */
    S_Emitter emitter;
} S_VoiceStart;

/**
 * Creates a mixer.
 * @param sample_rate The output rate in Hz, 8000 to 192000.
 * @param volumes The live volume cvars, copied. They outlive the mixer.
 * @param voices The voice slots, 1 or more. The command ring grows with them.
 * @return The mixer, or null on bad input or no memory.
 */
[[nodiscard]] S_Mixer *S_MixerCreate(uint32_t sample_rate, const S_MixerVolumes *volumes, size_t voices);

/**
 * Reads the volume cvars for the audio side. The producer calls it once a tick, so a cvar is never read while another
 * thread writes it. S_MixerCreate reads them the first time.
 * @param mixer The mixer, may be null.
 */
void S_MixerReadVolumes(S_Mixer *mixer);

/**
 * Destroys a mixer and every song it took. No thread mixes any more.
 * @param mixer The mixer, may be null.
 */
void S_MixerDestroy(S_Mixer *mixer);

/**
 * Starts a voice over the whole sound, at its own pitch and of no emitter, see S_MixerStart. It takes the priority and
 * the release time of the description.
 * @param mixer The mixer.
 * @param desc The voice description, its pcm is borrowed and must outlive the voice.
 * @return The answers of S_MixerStart, with MOTECH_ERR_FULL in place of 0.
 */
int S_MixerPlay(S_Mixer *mixer, const MoTechPlayDesc *desc);

/**
 * Starts a voice. A one shot that nobody would hear takes an id and no voice: one of gain 0, one that starts during a
 * gameplay hold, and one whose emitter started the same sound within 60 ms. With every voice in use a releasing voice
 * gives its slot first, else the quietest voice of the lowest priority, the oldest of equal ones, as motech_audio_steal
 * ranks them. The voice that gives way falls to silence over its release time.
 * @param mixer The mixer.
 * @param desc The voice description, its pcm is borrowed and must outlive the voice.
 * @param start The loop, pitch, priority, release time and emitter.
 * @return A positive voice id, 0 when every voice is in use and the new one is of a lower priority than each, or of the
 * same and quieter, so it starts no voice, MOTECH_ERR_INVALID, also for a loop outside the sound, or MOTECH_ERR_FULL
 * when the ring is full.
 */
int S_MixerStart(S_Mixer *mixer, const MoTechPlayDesc *desc, const S_VoiceStart *start);

/**
 * Stops a voice. Its id is stale and its slot free at once, and the voice falls to silence over its own release time.
 * @param mixer The mixer.
 * @param voice The voice id.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a stale id or MOTECH_ERR_FULL when the ring is full.
 */
int S_MixerStop(S_Mixer *mixer, int voice);

/**
 * Releases a voice: it falls to silence over its release time and then frees its slot. The level falls as the cartridge's
 * envelope mixer lets it, by one factor a frame, and the last five milliseconds glide to nothing, so the end makes no click.
 * A voice already in a release goes on with it.
 * @param mixer The mixer.
 * @param voice The voice id.
 * @param release_us The release time in microseconds. A time under five milliseconds takes five.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a stale id or MOTECH_ERR_FULL when the ring is full.
 */
int S_MixerRelease(S_Mixer *mixer, int voice, uint32_t release_us);

/**
 * Sets how much of every sound effect goes to the effect bus instead of the direct mix. Music carries its own sends.
 * @param mixer The mixer.
 * @param mix 0 for none to 1 for all.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_FULL when the ring is full.
 */
int S_MixerSetEffect(S_Mixer *mixer, float mix);

/**
 * Holds or releases the gameplay voices, the effects and the voice lines. A held voice falls silent over 64 frames, keeps its
 * place and its slot, and goes on from there. One that is stopped or released ends in silence. Music and menu cues play on. A
 * one shot that starts during a hold is over at once, a loop plays from its start on the release.
 * @param mixer The mixer.
 * @param held True to hold.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no mixer or MOTECH_ERR_FULL when the ring is full.
 */
int S_MixerGameplayHold(S_Mixer *mixer, bool held);

/**
 * Sets the gain of a voice. The voice glides there over a few milliseconds, and a gain of 0 is silent at once.
 * @param mixer The mixer.
 * @param voice The voice id.
 * @param gain The linear gain, 0 to 1.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_NOT_FOUND.
 */
int S_MixerSetGain(S_Mixer *mixer, int voice, float gain);

/**
 * Sets the gain of a voice as S_MixerSetGain does, except that a gain of 0 is reached over a short glide and not at once,
 * so a sound that falls silent does not click.
 * @param mixer The mixer.
 * @param voice The voice id.
 * @param gain Linear gain, 0 to 1.
 * @return The codes of S_MixerSetGain.
 */
int S_MixerGlideGain(S_Mixer *mixer, int voice, float gain);

/**
 * Sets the pan of a voice.
 * @param mixer The mixer.
 * @param voice The voice id.
 * @param pan Pan from -1 left to 1 right.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_NOT_FOUND.
 */
int S_MixerSetPan(S_Mixer *mixer, int voice, float pan);

/**
 * Sets the playback rate of a voice.
 * @param mixer The mixer.
 * @param voice The voice id.
 * @param pitch Rate multiplier above 0, 1 is the recorded pitch.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_NOT_FOUND.
 */
int S_MixerSetPitch(S_Mixer *mixer, int voice, float pitch);

/**
 * Tells whether a voice id is live.
 * @param mixer The mixer.
 * @param voice The voice id.
 * @return True while the voice plays.
 */
bool S_MixerVoiceActive(const S_Mixer *mixer, int voice);

/**
 * Fades the song asked for last to a level, over its own gain. At 0 the song is over and nothing renders it, so only a play
 * is heard again. While the song waits for the one before it to fade out, the level is the one it starts at.
 * @param mixer The mixer.
 * @param gain Target linear level, 0 to 1.
 * @param milliseconds Ramp time, 0 for the few milliseconds that keep the change free of a pop.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOT_FOUND once the song ended, was stopped or was faded to 0, or
 * MOTECH_ERR_FULL when the ring is full.
 */
int S_MixerMusicFade(S_Mixer *mixer, float gain, uint32_t milliseconds);

/**
 * Sets the gain of the music as a whole, on top of every fade. It stays for every later song, and at 0 the song plays on
 * unheard and keeps its place.
 * @param mixer The mixer.
 * @param gain Target linear gain, 0 to 1.
 * @param milliseconds Ramp time, 0 for the few milliseconds that keep the change free of a pop.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_FULL when the ring is full.
 */
int S_MixerMusicGain(S_Mixer *mixer, float gain, uint32_t milliseconds);

/**
 * Starts a song once the one still playing has faded to silence. The mixer takes the song and frees it on the thread of
 * the producer after it ended, was replaced or was stopped.
 * @param mixer The mixer.
 * @param midi The parsed song.
 * @param gain The linear gain, 0 to 1.
 * @param loop True to loop.
 * @param fade_ms How long a song still playing fades out before this one starts, 0 for the few milliseconds that keep the
 * change free of a pop. A song that already fades out for another one keeps its fade.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a null argument or a gain that is not finite,
 * MOTECH_ERR_CONTRACT when the song has no instrument bank, MOTECH_ERR_NOMEM, or MOTECH_ERR_FULL when the ring is full or
 * MOTECH_MUSIC_DRAIN_SONGS songs are not over yet. On a failure the caller keeps the song.
 */
int S_MixerMusicPlay(S_Mixer *mixer, S_MidiSong *midi, float gain, bool loop, uint32_t fade_ms);

/**
 * Tells whether S_MixerMusicPlay has room for one more song, so a caller need not load one for nothing. Only the producer
 * takes room, so the answer holds until its next call.
 * @param mixer The mixer.
 * @return False when the ring is full, MOTECH_MUSIC_DRAIN_SONGS songs are not over yet or there is no mixer.
 */
bool S_MixerMusicRoom(S_Mixer *mixer);

/**
 * Stops the song over a few milliseconds and drops one that waits. A song that already fades out for the waiting one keeps
 * its fade.
 * @param mixer The mixer.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no mixer or MOTECH_ERR_FULL when the ring is full.
 */
int S_MixerMusicStop(S_Mixer *mixer);

/**
 * Tells whether the song asked for last still waits or plays.
 * @param mixer The mixer.
 * @return False once it ended, was stopped or faded to silence, and for no mixer.
 */
bool S_MixerMusicLives(S_Mixer *mixer);

/**
 * Frees the songs the audio side has let go. The producer calls it once a tick, so no song is freed inside a mix.
 * @param mixer The mixer.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no mixer, or the first failure of a song since the last call. A song that
 * fails is cut and the mix goes on.
 */
int S_MixerMusicDrain(S_Mixer *mixer);

/**
 * Mixes interleaved stereo frames into two buses. Applies every posted command first, then mixes the songs and the voices of
 * the music class into the music bus and every other voice into the game bus. Nothing is limited, so the output stage and the
 * limiter after it see the whole mix.
 * @param mixer The mixer.
 * @param out Receives 2 * frames samples in each bus. A loud mix passes full scale.
 * @param frames The frame count.
 * @return The frame count or a negative MoTechStatus.
 */
int S_MixerMixFloat(S_Mixer *mixer, const S_Buses *out, size_t frames);

/**
 * Mixes interleaved stereo frames as S_MixerMixFloat does, limits the sum of both buses and gives it in 16 bit.
 * @param mixer The mixer.
 * @param out Receives 2 * frames samples.
 * @param frames The frame count.
 * @return The frame count or a negative MoTechStatus.
 */
int S_MixerMix(S_Mixer *mixer, int16_t *out, size_t frames);

/**
 * Counts the voices that still play.
 * @param mixer The mixer.
 * @return The number of live voice slots.
 */
size_t S_MixerActiveVoices(const S_Mixer *mixer);

/**
 * Tells whether the audio side may still read a sound: a voice plays, one that was stopped or stolen fades, or a command
 * waits. The producer frees sounds only once this is false.
 * @param mixer The mixer.
 * @return True while a sound is borrowed, false for no mixer.
 */
bool S_MixerBorrows(const S_Mixer *mixer);

#endif
