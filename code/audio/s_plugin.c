/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_plugin.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio/s_events.h"
#include "audio/s_log.h"
#include "audio/s_midi.h"
#include "audio/s_mixer.h"
#include "audio/s_output.h"
#include "audio/s_resample.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_seat.h"

/* The mixer runs at the cartridge synth's own rate, and the SDL stream resamples to the device. Each
 * cartridge sample then plays one frame for one frame at its recorded pitch, with no image of it above its own band. */
constexpr uint32_t OUTPUT_RATE = 22050;
constexpr size_t CACHE_FIRST_ROOM = 256;
constexpr size_t CACHE_PATH = 128;
constexpr uint32_t OUTPUT_QUIET_TICKS = 60; /* the output plays again once it went this long without a failure */

typedef struct CachedSound {
    char path[CACHE_PATH];
    MoTechPcm pcm;
    size_t source_frames; /* of the file, which loop points count in */
    uint32_t source_rate;
} CachedSound;

/* A growing list of sounds. Each sound is a heap entry of its own, so its address holds while the list grows. */
typedef struct SoundList {
    CachedSound **items;
    size_t count, room;
} SoundList;

/* The instruments of one additive pack. */
typedef struct PackBank {
    char pack[S_CUE_PACK_ID];
    S_MidiBank *bank;
} PackBank;

/* The sounds are heap entries so a voice that borrows one keeps a stable address while the cache is flushed. */
typedef struct AudioState {
    const MoTechHost *host;
    S_Mixer *mixer;
    S_Output *output;
    int output_failure;    /* the failure of the output that was logged and is not over, MOTECH_OK for none */
    uint32_t output_quiet; /* the ticks since it was last seen */
    MoTechAudioOptions *options;
    S_MidiBank *music_bank; /* the cartridge instruments, loaded when the first song plays */
    size_t pack_bank_count;
    PackBank *pack_banks; /* one for each pack whose music played */
    SoundList cache;
    SoundList retired; /* flushed sounds that voices may still play, freed once the mixer borrows none */
} AudioState;

static AudioState state;

/**
 * Resolves the mixer of a table call.
 *
 * @param self The table self pointer.
 * @return The mixer, or null while the plugin is closed.
 */
static S_Mixer *mixer_of(void *self)
{
    AudioState *s = self;
    return s ? s->mixer : nullptr;
}

/**
 * MoTechAudioApi play_pcm.
 *
 * @param self The plugin state.
 * @param desc The voice description.
 * @return A voice id or a negative MoTechStatus.
 */
static int api_play_pcm(void *self, const MoTechPlayDesc *desc)
{
    S_Mixer *m = mixer_of(self);
    return m ? S_MixerPlay(m, desc) : MOTECH_ERR_CONTRACT;
}

/**
 * MoTechAudioApi stop_voice.
 *
 * @param self The plugin state.
 * @param voice The voice id.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int api_stop_voice(void *self, int voice)
{
    S_Mixer *m = mixer_of(self);
    return m ? S_MixerStop(m, voice) : MOTECH_ERR_CONTRACT;
}

/**
 * MoTechAudioApi set_gain.
 *
 * @param self The plugin state.
 * @param voice The voice id.
 * @param gain The linear gain.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int api_set_gain(void *self, int voice, float gain)
{
    S_Mixer *m = mixer_of(self);
    return m ? S_MixerSetGain(m, voice, gain) : MOTECH_ERR_CONTRACT;
}

/**
 * MoTechAudioApi mix_frames, for a host that drives the clock itself. The device pulls through pull_mix, and the mixer
 * takes one mixing thread, so the first such call stops the device until the plugin closes. Such a host sets the volume
 * cvars on the thread that mixes, so they are read here and the block has them as they are now.
 *
 * @param self The plugin state.
 * @param out Receives 2 * frames samples.
 * @param frames The frame count.
 * @return The frame count or a negative MoTechStatus.
 */
static int api_mix_frames(void *self, int16_t *out, size_t frames)
{
    S_Mixer *m = mixer_of(self);
    if (!m)
        return MOTECH_ERR_CONTRACT;
    const int rc = S_OutputHostClock(state.output);
    if (rc != MOTECH_OK)
        return rc;
    S_MixerReadVolumes(m);
    return S_MixerMix(m, out, frames);
}

/**
 * Gives the device both buses of the mix on the audio thread, whole and in floats, so the output stage and the limiter come
 * after them.
 *
 * @param self The plugin state.
 * @param out Receives 2 * frames samples in each bus.
 * @param frames The frame count.
 * @return The frame count or a negative MoTechStatus.
 */
static int pull_mix(void *self, const S_Buses *out, size_t frames)
{
    S_Mixer *m = mixer_of(self);
    return m ? S_MixerMixFloat(m, out, frames) : MOTECH_ERR_CONTRACT;
}

/**
 * MoTechAudioApi set_gameplay_hold.
 *
 * @param self The plugin state.
 * @param held True to hold the effects and the voice lines.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int api_set_gameplay_hold(void *self, bool held)
{
    S_Mixer *m = mixer_of(self);
    return m ? S_MixerGameplayHold(m, held) : MOTECH_ERR_CONTRACT;
}

static const MoTechAudioApi audio_api = {&state,       api_play_pcm,   api_stop_voice,
                                         api_set_gain, api_mix_frames, api_set_gameplay_hold};

/**
 * Builds the plugin descriptor.
 *
 * @return The descriptor for motech_engine_register_plugin.
 */
MoTechPluginInfo S_Plugin(void)
{
    return (MoTechPluginInfo){.table = {(uint32_t)sizeof(MoTechPluginInfo),
                                        ((uint32_t)MOTECH_ABI_MAJOR << 16u) | (uint32_t)MOTECH_ABI_MINOR},
                              .kind = MOTECH_PLUGIN_AUDIO,
                              .api_size = sizeof audio_api,
                              .name = "monkeywars.audio",
                              .api = &audio_api};
}

/**
 * Makes room in a list.
 *
 * @param list The list.
 * @param count The entries it has to hold.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int list_reserve(SoundList *list, size_t count)
{
    if (count <= list->room)
        return MOTECH_OK;
    size_t room = list->room ? list->room : CACHE_FIRST_ROOM;
    while (room < count)
        room *= 2;
    CachedSound **items = (CachedSound **)realloc((void *)list->items, room * sizeof *items);
    if (!items)
        return MOTECH_ERR_NOMEM;
    list->items = items;
    list->room = room;
    return MOTECH_OK;
}

/** Releases every sound of a list and keeps its room. */
static void list_clear(SoundList *list)
{
    for (size_t i = 0; i < list->count; i++) {
        motech_pcm_release(&list->items[i]->pcm);
        free(list->items[i]);
    }
    list->count = 0;
}

/** Releases a list and its sounds. */
static void list_free(SoundList *list)
{
    list_clear(list);
    free((void *)list->items);
    *list = (SoundList){0};
}

/**
 * Reads and decodes a WAV of the pack, taking a sound above the mixer rate down to it.
 *
 * @param path The virtual pack path.
 * @param slot Receives the sound.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int load_wav(const char *path, CachedSound *slot)
{
    void *data = nullptr;
    size_t size = 0;
    int rc = state.host->pack_read(state.host, path, &data, &size);
    if (rc != MOTECH_OK)
        return rc;
    rc = motech_audio_wav_load(data, size, &slot->pcm);
    state.host->pack_free(state.host, data);
    if (rc != MOTECH_OK)
        return rc;
    slot->source_frames = slot->pcm.frames;
    slot->source_rate = slot->pcm.sample_rate;
    if (slot->pcm.sample_rate > OUTPUT_RATE)
        rc = S_ResampleDown(&slot->pcm, OUTPUT_RATE);
    return rc;
}

/**
 * Looks up or loads a WAV into the cache.
 *
 * @param path The virtual pack path.
 * @param out Receives the cached sound.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int cache_wav(const char *path, const CachedSound **out)
{
    for (size_t i = 0; i < state.cache.count; i++) {
        if (strcmp(state.cache.items[i]->path, path) == 0) {
            *out = state.cache.items[i];
            return MOTECH_OK;
        }
    }
    if (strlen(path) >= CACHE_PATH)
        return MOTECH_ERR_INVALID;
    int rc = list_reserve(&state.cache, state.cache.count + 1);
    if (rc != MOTECH_OK)
        return rc;
    CachedSound *slot = calloc(1, sizeof *slot);
    if (!slot)
        return MOTECH_ERR_NOMEM;
    rc = load_wav(path, slot);
    if (rc != MOTECH_OK) {
        motech_pcm_release(&slot->pcm);
        free(slot);
        return rc;
    }
    memcpy(slot->path, path, strlen(path) + 1); /* its length was checked above */
    state.cache.items[state.cache.count++] = slot;
    *out = slot;
    return MOTECH_OK;
}

int S_CacheLoad(const char *wav_path)
{
    if (!state.mixer)
        return MOTECH_ERR_CONTRACT;
    if (!wav_path || !wav_path[0])
        return MOTECH_ERR_INVALID;
    const CachedSound *sound = nullptr;
    return cache_wav(wav_path, &sound);
}

/**
 * Plays a WAV from the pack.
 *
 * @param wav_path The virtual path.
 * @param audio_class The MoTechAudioClass.
 * @param gain The linear gain.
 * @param pan The pan.
 * @param loop True to loop.
 * @return A voice id or a negative MoTechStatus.
 */
int S_PlayFile(const char *wav_path, uint32_t audio_class, float gain, float pan, bool loop)
{
    if (!state.mixer)
        return MOTECH_ERR_CONTRACT;
    if (!wav_path || !wav_path[0])
        return MOTECH_ERR_INVALID;
    const CachedSound *sound = nullptr;
    const int rc = cache_wav(wav_path, &sound);
    if (rc != MOTECH_OK)
        return rc;
    const MoTechPlayDesc desc = {
        .pcm = &sound->pcm, .audio_class = audio_class, .gain = gain, .pan = pan, .loop = loop};
    return S_MixerPlay(state.mixer, &desc);
}

/**
 * Plays a WAV from the pack as a cue of a table asks.
 *
 * @param wav_path The virtual path.
 * @param audio_class The MoTechAudioClass.
 * @param gain The linear gain.
 * @param pan The pan.
 * @param loop True to loop.
 * @param start The loop, its points at the rate of the file, pitch, priority, release time and emitter.
 * @return A voice id or a negative MoTechStatus.
 */
int S_PlayCue(const char *wav_path, uint32_t audio_class, float gain, float pan, bool loop, const S_VoiceStart *start)
{
    if (!state.mixer)
        return MOTECH_ERR_CONTRACT;
    if (!wav_path || !wav_path[0])
        return MOTECH_ERR_INVALID;
    const CachedSound *sound = nullptr;
    const int rc = cache_wav(wav_path, &sound);
    if (rc != MOTECH_OK)
        return rc;
    S_VoiceStart mixed = *start;
    if (loop) {
        if (start->loop_end > sound->source_frames)
            return MOTECH_ERR_INVALID;
        mixed.loop_start = (uint32_t)S_ResampleFrame(start->loop_start, sound->source_rate, sound->pcm.sample_rate);
        mixed.loop_end = (uint32_t)S_ResampleFrame(start->loop_end, sound->source_rate, sound->pcm.sample_rate);
    }
    const MoTechPlayDesc desc = {.pcm = &sound->pcm, .audio_class = audio_class, .gain = gain, .pan = pan, .loop = loop};
    return S_MixerStart(state.mixer, &desc, &mixed);
}

/**
 * Releases a live voice.
 *
 * @param voice The voice id.
 * @param release_us The release time in microseconds.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_VoiceStop(int voice, uint32_t release_us)
{
    return state.mixer ? S_MixerRelease(state.mixer, voice, release_us) : MOTECH_ERR_CONTRACT;
}

/**
 * Holds or releases the effects and voice lines. Music and menu cues play on.
 *
 * @param held True to hold.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_GameplayHold(bool held)
{
    return state.mixer ? S_MixerGameplayHold(state.mixer, held) : MOTECH_ERR_CONTRACT;
}

/**
 * Sets the share of the sound effects that goes to the effect bus.
 *
 * @param mix 0 for none to 1 for all.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_EffectMix(float mix)
{
    return state.mixer ? S_MixerSetEffect(state.mixer, mix) : MOTECH_ERR_CONTRACT;
}

/**
 * Sets the gain of a live voice.
 *
 * @param voice The voice id.
 * @param gain The linear gain.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_VoiceGain(int voice, float gain)
{
    return state.mixer ? S_MixerGlideGain(state.mixer, voice, gain) : MOTECH_ERR_CONTRACT;
}

/**
 * Sets the pan of a live voice.
 *
 * @param voice The voice id.
 * @param pan The pan.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_VoicePan(int voice, float pan)
{
    return state.mixer ? S_MixerSetPan(state.mixer, voice, pan) : MOTECH_ERR_CONTRACT;
}

/**
 * Sets the playback rate of a live voice.
 *
 * @param voice The voice id.
 * @param pitch The rate multiplier.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_VoicePitch(int voice, float pitch)
{
    return state.mixer ? S_MixerSetPitch(state.mixer, voice, pitch) : MOTECH_ERR_CONTRACT;
}

/**
 * Tells whether a voice plays.
 *
 * @param voice The voice id.
 * @return True while the voice plays.
 */
bool S_VoiceActive(int voice)
{
    return state.mixer && S_MixerVoiceActive(state.mixer, voice);
}

/**
 * Ramps the music gain.
 *
 * @param gain The target gain.
 * @param milliseconds The ramp time.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MusicFade(float gain, uint32_t milliseconds)
{
    return state.mixer ? S_MixerMusicFade(state.mixer, gain, milliseconds) : MOTECH_ERR_CONTRACT;
}

/**
 * Ramps the gain of the music as a whole.
 *
 * @param gain The target gain.
 * @param milliseconds The ramp time.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MusicGain(float gain, uint32_t milliseconds)
{
    return state.mixer ? S_MixerMusicGain(state.mixer, gain, milliseconds) : MOTECH_ERR_CONTRACT;
}

/**
 * Logs a failure of the audio side.
 *
 * @param what What failed.
 * @param status Its status.
 */
static void log_failure(const char *what, int status)
{
    char line[96];
    if (Com_Format(line, sizeof line, "audio: %s: %s", what, motech_status_name(status)))
        S_HostLog(state.host, MOTECH_LOG_ERROR, line);
}

/**
 * Logs a failure of the output once, however many callbacks it takes, and once more when the output plays again. The game
 * goes on meanwhile.
 */
static void watch_output(void)
{
    const int status = S_OutputStatus(state.output);
    if (status != MOTECH_OK) {
        if (state.output_failure == MOTECH_OK) {
            log_failure("the output failed and is tried again", status);
            state.output_failure = status;
        }
        state.output_quiet = 0;
        return;
    }
    if (state.output_failure == MOTECH_OK || ++state.output_quiet < OUTPUT_QUIET_TICKS)
        return;
    state.output_failure = MOTECH_OK;
    S_HostLog(state.host, MOTECH_LOG_INFO, "audio: the output plays again");
}

/**
 * Hands the volumes to the audio side, frees the songs that are over and logs what failed there.
 */
void S_Frame(void)
{
    if (!state.mixer)
        return;
    S_MixerReadVolumes(state.mixer);
    const int song = S_MixerMusicDrain(state.mixer);
    if (song != MOTECH_OK)
        log_failure("a song was cut", song);
    watch_output();
}

/**
 * Reads one sample of a music bank from the pack: the WAV the importer wrote for the sample.
 *
 * @param user The id of the additive pack that owns the bank, null for the bank of the cartridge.
 * @param sample_id The sample id the bank file names, the sample's offset in the audio slice.
 * @param pcm Receives the PCM.
 * @param frames Receives the sample count.
 * @param rate Receives the rate of the WAV header, the cartridge synth's output rate.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int load_bank_sample(void *user, uint32_t sample_id, int16_t **pcm, size_t *frames, uint32_t *rate)
{
    const char *pack = user;
    char path[CACHE_PATH];
    const int length = pack ? snprintf(path, sizeof path, "audio/%s/music/%08x.wav", pack, sample_id)
                            : snprintf(path, sizeof path, "audio/sfx/%08x.wav", sample_id);
    if (length >= (int)sizeof path)
        return MOTECH_ERR_INVALID;
    void *data = nullptr;
    size_t size = 0;
    int rc = state.host->pack_read(state.host, path, &data, &size);
    if (rc != MOTECH_OK)
        return rc;
    MoTechPcm wav;
    rc = motech_audio_wav_load(data, size, &wav);
    state.host->pack_free(state.host, data);
    if (rc != MOTECH_OK)
        return rc;
    if (wav.channels != 1) {
        motech_pcm_release(&wav);
        return MOTECH_ERR_FORMAT;
    }
    *pcm = wav.samples; /* the bank takes the buffer and frees it */
    *frames = wav.frames;
    *rate = wav.sample_rate;
    return MOTECH_OK;
}

/**
 * Loads a music bank with its samples.
 *
 * @param path The virtual path of the bank.
 * @param pack The id of the additive pack that owns it, null for the bank of the cartridge.
 * @param bank Receives the bank.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int load_music_bank(const char *path, char *pack, S_MidiBank **bank)
{
    void *data = nullptr;
    size_t size = 0;
    int rc = state.host->pack_read(state.host, path, &data, &size);
    if (rc != MOTECH_OK)
        return rc;
    rc = S_MidiBankLoad(data, size, load_bank_sample, pack, bank);
    state.host->pack_free(state.host, data);
    return rc;
}

/**
 * Finds the bank of an additive pack, loading it when it is new.
 *
 * @param pack The pack id.
 * @param bank Receives the bank, owned by the plugin.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int pack_bank(const char *pack, const S_MidiBank **bank)
{
    for (size_t i = 0; i < state.pack_bank_count; i++) {
        if (strcmp(state.pack_banks[i].pack, pack) == 0) {
            *bank = state.pack_banks[i].bank;
            return MOTECH_OK;
        }
    }
    PackBank made = {0};
    if (strlen(pack) >= sizeof made.pack)
        return MOTECH_ERR_INVALID;
    memcpy(made.pack, pack, strlen(pack) + 1);
    PackBank *grown = realloc(state.pack_banks, (state.pack_bank_count + 1) * sizeof *grown);
    if (!grown)
        return MOTECH_ERR_NOMEM;
    state.pack_banks = grown;
    char path[CACHE_PATH];
    if (!Com_Format(path, sizeof path, "data/%s/music.bin", made.pack))
        return MOTECH_ERR_INVALID;
    const int rc = load_music_bank(path, made.pack, &made.bank);
    if (rc != MOTECH_OK)
        return rc;
    state.pack_banks[state.pack_bank_count++] = made;
    *bank = made.bank;
    return MOTECH_OK;
}

/** Loads the bank of the cartridge's music when it is not there yet. */
static int cartridge_bank(void)
{
    return state.music_bank ? MOTECH_OK : load_music_bank("data/music/bank.bin", nullptr, &state.music_bank);
}

int S_MusicLoad(const char *pack)
{
    if (!state.mixer)
        return MOTECH_ERR_CONTRACT;
    if (!pack)
        return cartridge_bank();
    const S_MidiBank *bank = nullptr;
    return pack_bank(pack, &bank);
}

/**
 * Starts a MIDI song on a bank.
 *
 * @param bank The bank.
 * @param midi_path The virtual path of the song.
 * @param gain The linear gain.
 * @param loop True to loop.
 * @param fade_ms How long a song still playing fades out first.
 * @return MOTECH_OK or a negative MoTechStatus. MOTECH_ERR_FULL comes before the song is read.
 */
static int play_song(const S_MidiBank *bank, const char *midi_path, float gain, bool loop, uint32_t fade_ms)
{
    if (!isfinite(gain))
        return MOTECH_ERR_INVALID; /* a wait for room would not mend it */
    if (!S_MixerMusicRoom(state.mixer))
        return MOTECH_ERR_FULL;
    void *data = nullptr;
    size_t size = 0;
    int rc = state.host->pack_read(state.host, midi_path, &data, &size);
    if (rc != MOTECH_OK)
        return rc;
    S_MidiSong *song = nullptr;
    rc = S_MidiParse(data, size, &song);
    state.host->pack_free(state.host, data);
    if (rc != MOTECH_OK)
        return rc;
    S_MidiSongSetBank(song, bank);
    rc = S_MixerMusicPlay(state.mixer, song, gain, loop, fade_ms);
    if (rc != MOTECH_OK)
        S_MidiFree(song);
    else
        S_EventsTrackLost(false); /* the song in force is no longer the numbered track the event layer started */
    return rc;
}

/**
 * Starts a MIDI song of the cartridge.
 *
 * @param midi_path The virtual path, for example music/title.mid.
 * @param gain The linear gain.
 * @param loop True to loop.
 * @param fade_ms How long a song still playing fades out first.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MusicPlay(const char *midi_path, float gain, bool loop, uint32_t fade_ms)
{
    if (!state.mixer)
        return MOTECH_ERR_CONTRACT;
    if (!midi_path || !midi_path[0])
        return MOTECH_ERR_INVALID;
    const int rc = cartridge_bank();
    if (rc != MOTECH_OK)
        return rc;
    return play_song(state.music_bank, midi_path, gain, loop, fade_ms);
}

/**
 * Starts a MIDI song of an additive pack.
 *
 * @param pack The pack id.
 * @param midi_path The virtual path.
 * @param gain The linear gain.
 * @param loop True to loop.
 * @param fade_ms How long a song still playing fades out first.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_PackMusicPlay(const char *pack, const char *midi_path, float gain, bool loop, uint32_t fade_ms)
{
    if (!state.mixer)
        return MOTECH_ERR_CONTRACT;
    const bool packed = pack && pack[0];
    const bool pathed = midi_path && midi_path[0];
    if (!packed || !pathed)
        return MOTECH_ERR_INVALID;
    const S_MidiBank *bank = nullptr;
    const int rc = pack_bank(pack, &bank);
    return rc == MOTECH_OK ? play_song(bank, midi_path, gain, loop, fade_ms) : rc;
}

/**
 * Stops the song.
 *
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MusicStop(void)
{
    const int rc = state.mixer ? S_MixerMusicStop(state.mixer) : MOTECH_ERR_CONTRACT;
    S_EventsTrackLost(rc == MOTECH_ERR_FULL);
    return rc;
}

/**
 * Tells whether the song asked for last still waits or plays.
 *
 * @return False once it ended, was stopped or faded to silence, and while the plugin is closed.
 */
bool S_MusicLives(void)
{
    return state.mixer && S_MixerMusicLives(state.mixer);
}

/**
 * Prints a failure of a console command.
 *
 * @param console The console.
 * @param name The command name.
 * @param status The failing status.
 */
static void print_failure(MoTechConsole *console, const char *name, int status)
{
    char line[96];
    if (!Com_Format(line, sizeof line, "%s: %s", name, motech_status_name(status)))
        motech_console_print(console, "audio: the next line is cut short");
    motech_console_print(console, line);
}

/**
 * Parses a float argument.
 *
 * @param text The argument.
 * @param out Receives the value.
 * @return True when the whole text is a number.
 */
static bool parse_float(const char *text, float *out)
{
    char *end = nullptr;
    const float v = strtof(text, &end);
    if (end == text || *end != '\0')
        return false;
    *out = v;
    return true;
}

/**
 * The music command: music path [gain] [loop].
 *
 * @param console The console.
 * @param user Unused.
 * @param argc The argument count.
 * @param argv The arguments.
 */
static void cmd_music(MoTechConsole *console, void *user, int argc, const char *const *argv)
{
    (void)user;
    float gain = 1.0f;
    bool usable = argc >= 2 && argc <= 4;
    if (usable && argc >= 3)
        usable = parse_float(argv[2], &gain);
    if (!usable) {
        motech_console_print(console, "usage: music <path.mid> [gain] [loop]");
        return;
    }
    const bool loop = argc == 4 && strcmp(argv[3], "loop") == 0;
    if (argc == 4 && !loop) {
        motech_console_print(console, "usage: music <path.mid> [gain] [loop]");
        return;
    }
    const int rc = S_MusicPlay(argv[1], gain, loop, 0);
    if (rc != MOTECH_OK)
        print_failure(console, argv[0], rc);
}

/**
 * The stopmusic command.
 *
 * @param console The console.
 * @param user Unused.
 * @param argc Unused.
 * @param argv The arguments.
 */
static void cmd_stopmusic(MoTechConsole *console, void *user, int argc, const char *const *argv)
{
    (void)user;
    (void)argc;
    const int rc = S_MusicStop();
    if (rc != MOTECH_OK)
        print_failure(console, argv[0], rc);
}

/**
 * The playsound command: playsound path [gain] [pan].
 *
 * @param console The console.
 * @param user Unused.
 * @param argc The argument count.
 * @param argv The arguments.
 */
static void cmd_playsound(MoTechConsole *console, void *user, int argc, const char *const *argv)
{
    (void)user;
    float gain = 1.0f;
    float pan = 0.0f;
    bool usable = argc >= 2 && argc <= 4;
    if (usable && argc >= 3)
        usable = parse_float(argv[2], &gain);
    if (usable && argc == 4)
        usable = parse_float(argv[3], &pan);
    if (!usable) {
        motech_console_print(console, "usage: playsound <path.wav> [gain] [pan]");
        return;
    }
    const int rc = S_PlayFile(argv[1], MOTECH_AUDIO_SFX, gain, pan, false);
    if (rc < 0)
        print_failure(console, argv[0], rc);
}

/** Tells whether a host has every call the plugin makes. */
static bool host_serves(const MoTechHost *host)
{
    if (!host->log || !host->cvar_register || !host->cmd_register)
        return false;
    return host->pack_read && host->pack_free;
}

/** Tells whether the host gave every volume cvar. */
static bool volumes_ready(const S_MixerVolumes *volumes)
{
    const bool loud = volumes->master && volumes->sfx;
    return loud && volumes->music && volumes->voice;
}

/** Registers the console commands, stopping at the first the host refuses. */
static int register_commands(const MoTechHost *host)
{
    int rc = host->cmd_register(host, "music", cmd_music, nullptr, "music <path.mid> [gain] [loop]: play a song");
    if (rc == MOTECH_OK)
        rc = host->cmd_register(host, "stopmusic", cmd_stopmusic, nullptr, "stopmusic: stop the song");
    if (rc == MOTECH_OK)
        rc = host->cmd_register(host, "playsound", cmd_playsound, nullptr,
                                "playsound <path.wav> [gain] [pan]: play a sound");
    return rc;
}

/**
 * Opens the plugin.
 *
 * @param host The engine host table.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_Open(const MoTechHost *host)
{
    if (!host)
        return MOTECH_ERR_INVALID;
    if (state.mixer)
        return MOTECH_ERR_EXISTS;
    if (!host_serves(host))
        return MOTECH_ERR_CONTRACT;
    const int attached = S_EventsAttach(host, COM_SEAT_MAX);
    if (attached != MOTECH_OK)
        return attached;
    state.host = host;
    const S_MixerVolumes volumes = {
        .master = host->cvar_register(host, MOTECH_CVAR_S_VOLUME, S_MIXER_DEFAULT_VOLUME, MOTECH_CVAR_ARCHIVE),
        .sfx = host->cvar_register(host, MOTECH_CVAR_S_SFXVOLUME, S_MIXER_DEFAULT_SFX_VOLUME, MOTECH_CVAR_ARCHIVE),
        .music =
            host->cvar_register(host, MOTECH_CVAR_S_MUSICVOLUME, S_MIXER_DEFAULT_MUSIC_VOLUME, MOTECH_CVAR_ARCHIVE),
        .voice =
            host->cvar_register(host, MOTECH_CVAR_S_VOICEVOLUME, S_MIXER_DEFAULT_VOICE_VOLUME, MOTECH_CVAR_ARCHIVE),
    };
    if (!volumes_ready(&volumes)) {
        S_EventsDetach();
        state.host = nullptr;
        return MOTECH_ERR_CONTRACT;
    }
    state.mixer = S_MixerCreate(OUTPUT_RATE, &volumes, S_EventsVoices(COM_SEAT_MAX));
    if (!state.mixer) {
        S_EventsDetach();
        state.host = nullptr;
        return MOTECH_ERR_NOMEM;
    }
    /* The first open takes the default device and layout. S_OptionsOpen puts the saved output live. */
    int rc = S_OutputOpen(&state.output, OUTPUT_RATE, pull_mix, &state);
    if (rc != MOTECH_OK) {
        char line[320];
        if (!Com_Format(line, sizeof line, "audio: playback device failed: %s", S_OutSdlError()))
            S_HostLog(host, MOTECH_LOG_ERROR, "audio: the next line is cut short");
        S_HostLog(host, MOTECH_LOG_ERROR, line);
        S_Close();
        return rc;
    }
    rc = register_commands(host);
    if (rc != MOTECH_OK) {
        S_Close();
        return rc;
    }
    return MOTECH_OK;
}

/**
 * Builds the audio options table over the stream and puts the saved values live.
 *
 * @param cvars The registry of the host.
 * @param focused Whether the window has the focus now.
 * @param refused Hears of a refused value.
 * @param user Context of refused.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_OptionsOpen(MoTechCvarRegistry *cvars, bool focused, MoTechAudioRefusedFn refused, void *user)
{
    if (!state.mixer)
        return MOTECH_ERR_CONTRACT;
    if (state.options)
        return MOTECH_ERR_EXISTS;
    const MoTechAudioOptionsDesc desc = {.cvars = cvars,
                                         .output = S_OutputApi(state.output),
                                         .opened = S_OutputConfig(state.output),
                                         .focused = focused,
                                         .mute_unfocused = true,
                                         .refused = refused,
                                         .refused_user = user};
    int status = motech_audio_options_create(&desc, &state.options);
    if (status != MOTECH_OK)
        return status;
    /* Every refusal reaches the refused callback, so the count says nothing new. */
    status = motech_audio_options_load(state.options);
    return status < 0 ? status : MOTECH_OK;
}

/**
 * Gives the table.
 *
 * @return The table or null.
 */
MoTechAudioOptions *S_Options(void)
{
    return state.options;
}

/**
 * Frees the retired sounds once the mixer borrows none, since a voice reads its sound until its fade is over.
 */
static void release_retired(void)
{
    if (!state.retired.count || S_MixerBorrows(state.mixer))
        return;
    list_clear(&state.retired);
}

/**
 * Flushes the decoded sound cache so the next play reads the sound from the mounted packs again. A voice that is playing
 * keeps its old sound until it ends: the sound is retired and freed once the mixer borrows none.
 *
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT when the plugin is closed, or MOTECH_ERR_NOMEM with the cache unchanged.
 */
int S_CacheFlush(void)
{
    if (!state.mixer)
        return MOTECH_ERR_CONTRACT;
    release_retired();
    const int rc = list_reserve(&state.retired, state.retired.count + state.cache.count);
    if (rc != MOTECH_OK)
        return rc;
    for (size_t i = 0; i < state.cache.count; i++)
        state.retired.items[state.retired.count++] = state.cache.items[i];
    state.cache.count = 0;
    release_retired();
    return MOTECH_OK;
}

/**
 * Closes the plugin.
 */
void S_Close(void)
{
    S_EventsDetach();
    motech_audio_options_destroy(state.options);
    state.options = nullptr;
    S_OutputClose(state.output);
    state.output = nullptr;
    state.output_failure = MOTECH_OK;
    state.output_quiet = 0;
    S_MixerDestroy(state.mixer);
    state.mixer = nullptr;
    S_MidiBankFree(state.music_bank);
    state.music_bank = nullptr;
    for (size_t i = 0; i < state.pack_bank_count; i++)
        S_MidiBankFree(state.pack_banks[i].bank);
    free(state.pack_banks);
    state.pack_banks = nullptr;
    state.pack_bank_count = 0;
    list_free(&state.cache);
    list_free(&state.retired);
    state.host = nullptr;
}
