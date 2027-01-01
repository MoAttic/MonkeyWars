/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The audio of the dedicated server. Every cue and song is accepted and none starts, so the
 * game holds no voice and no device opens.
 */
#include "audio/s_events.h"
#include "audio/s_plugin.h"
#include "motech/audio.h"
#include "motech/plugin.h"
#include "motech/status.h"

#include <string.h>

/**
 * Refuses a voice, since nothing plays.
 *
 * @param self Not read.
 * @param desc Not read.
 * @return MOTECH_ERR_FULL, the answer of a mixer with no free voice.
 */
static int api_play_pcm(void *self, const MoTechPlayDesc *desc) {
    (void)self;
    (void)desc;
    return MOTECH_ERR_FULL;
}

/**
 * Tells that no voice plays.
 *
 * @param self Not read.
 * @param voice Not read.
 * @return MOTECH_ERR_NOT_FOUND.
 */
static int api_stop_voice(void *self, int voice) {
    (void)self;
    (void)voice;
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Tells that no voice plays.
 *
 * @param self Not read.
 * @param voice Not read.
 * @param gain Not read.
 * @return MOTECH_ERR_NOT_FOUND.
 */
static int api_set_gain(void *self, int voice, float gain) {
    (void)self;
    (void)voice;
    (void)gain;
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Writes silence.
 *
 * @param self Not read.
 * @param out Receives the stereo frames.
 * @param frames Number of frames.
 * @return The frames written, or MOTECH_ERR_INVALID without a buffer.
 */
static int api_mix_frames(void *self, int16_t *out, size_t frames) {
    (void)self;
    if (!out && frames)
        return MOTECH_ERR_INVALID;
    if (frames)
        memset(out, 0, frames * 2 * sizeof *out);
    return (int)frames;
}

/**
 * Takes a hold of the gameplay voices.
 *
 * @param self Not read.
 * @param held Not read.
 * @return MOTECH_OK.
 */
static int api_set_hold(void *self, bool held) {
    (void)self;
    (void)held;
    return MOTECH_OK;
}

static const MoTechAudioApi null_api = {
    .play_pcm = api_play_pcm,
    .stop_voice = api_stop_voice,
    .set_gain = api_set_gain,
    .mix_frames = api_mix_frames,
    .set_gameplay_hold = api_set_hold,
};

/**
 * Describes the null audio to the engine.
 *
 * @return The descriptor for motech_engine_register_plugin.
 */
MoTechPluginInfo S_Plugin(void) {
    return (MoTechPluginInfo){.table = MOTECH_TABLE_HEADER(MoTechPluginInfo),
                              .kind = MOTECH_PLUGIN_AUDIO,
                              .api_size = sizeof null_api,
                              .name = "monkeywars.audio.null",
                              .api = &null_api};
}

/**
 * Has no sound to read.
 *
 * @return MOTECH_OK.
 */
int S_EventsPreload(void) {
    return MOTECH_OK;
}

/**
 * Takes a cue and starts no voice.
 *
 * @param cue Not read.
 * @param source Not read.
 * @param voice Receives 0, may be null.
 * @return MOTECH_OK.
 */
int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)cue;
    (void)source;
    if (voice)
        *voice = 0;
    return MOTECH_OK;
}

/**
 * Tells that no voice plays.
 *
 * @param voice Not read.
 * @return MOTECH_ERR_NOT_FOUND.
 */
int S_EventStop(uint32_t voice) {
    (void)voice;
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Tells that no voice plays.
 *
 * @param voice Not read.
 * @return 0.
 */
int S_EventState(uint32_t voice) {
    (void)voice;
    return 0;
}

/**
 * Tells that no voice plays.
 *
 * @param voice Not read.
 * @param source Not read.
 * @return MOTECH_ERR_NOT_FOUND.
 */
int S_EventSet(uint32_t voice, const S_EventSource *source) {
    (void)voice;
    (void)source;
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Places the voices again, of which there are none.
 */
void S_EventsUpdate(void) {
}

/**
 * Takes a song and plays none.
 *
 * @param track Not read.
 * @param gain Not read.
 * @param loop Not read.
 * @return MOTECH_OK.
 */
int S_MusicTrack(uint32_t track, float gain, bool loop) {
    (void)track;
    (void)gain;
    (void)loop;
    return MOTECH_OK;
}

/**
 * Ends the song, of which there is none.
 *
 * @return MOTECH_OK.
 */
int S_MusicEnd(void) {
    return MOTECH_OK;
}

/**
 * Takes the echo of a room.
 *
 * @param mix Not read.
 * @return MOTECH_OK.
 */
int S_EffectMix(float mix) {
    (void)mix;
    return MOTECH_OK;
}

/**
 * Takes a hold of the gameplay sounds.
 *
 * @param held Not read.
 * @return MOTECH_OK.
 */
int S_GameplayHold(bool held) {
    (void)held;
    return MOTECH_OK;
}

int S_MusicGain(float gain, uint32_t milliseconds) {
    (void)gain;
    (void)milliseconds;
    return MOTECH_OK;
}

int S_MusicStop(void) {
    return MOTECH_OK;
}

bool S_MusicOver(void) {
    return false;
}

/**
 * Takes the ears of a player.
 *
 * @param player Not read.
 * @param position Not read.
 * @param forward Not read.
 */
void S_ListenerSet(int player, const float position[3], const float forward[3]) {
    (void)player;
    (void)position;
    (void)forward;
}

/**
 * Takes the body of a player's ears.
 *
 * @param player Not read.
 * @param body Not read.
 */
void S_ListenerBody(int player, intptr_t body) {
    (void)player;
    (void)body;
}

/**
 * Drops the ears of every player, of which there are none.
 */
void S_ListenersClear(void) {
}

/**
 * Finds the cue of a pack owner, which is silent.
 *
 * @param pack Not read.
 * @param kind Not read.
 * @param owner Not read.
 * @param cue Not read.
 * @return 0, the answer for a cue that is silent.
 */
uint32_t S_PackCue(const char *pack, S_CueOwner kind, const char *owner, const char *cue) {
    (void)pack;
    (void)kind;
    (void)owner;
    (void)cue;
    return 0;
}

/**
 * Finds the quip of a pack character, which no one hears here.
 *
 * @param pack Not read.
 * @param owner Not read.
 * @param cue Not read.
 * @param out Left alone.
 * @return False, the answer for a character without one.
 */
bool S_PackQuipOf(const char *pack, const char *owner, const char *cue, S_PackQuip *out) {
    (void)pack;
    (void)owner;
    (void)cue;
    (void)out;
    return false;
}

/**
 * Finds a song of a pack arena, which has none.
 *
 * @param pack Not read.
 * @param arena Not read.
 * @param draw Not read.
 * @return 0, the answer for an arena without music.
 */
uint32_t S_PackTrack(const char *pack, const char *arena, uint32_t draw) {
    (void)pack;
    (void)arena;
    (void)draw;
    return 0;
}
