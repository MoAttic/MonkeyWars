/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The audio options table over the real plugin and SDL's dummy driver: every engine option changes the stream
 * while it plays, saved values go live at once and a value the device cannot play is refused and keeps its text.
 */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio/s_cues.h"
#include "audio/s_output.h"
#include "audio/s_plugin.h"
#include "check.h"
#include "motech/audio_options.h"
#include "motech/status.h"
#include "qcommon/com_format.h"

static MoTechCvarRegistry *s_cvars;
static int s_refusals;
static char s_refused_id[64];

static void host_log(const MoTechHost *host, int level, const char *message)
{
    (void)host;
    (void)level;
    (void)fprintf(stderr, "%s\n", message);
}

static const MoTechCvar *host_cvar(const MoTechHost *host, const char *name, const char *def, uint32_t flags)
{
    (void)host;
    return motech_cvar_register(s_cvars, name, def, flags);
}

static int host_cmd(const MoTechHost *host, const char *name, MoTechCmdFn fn, void *user, const char *help)
{
    (void)host;
    (void)name;
    (void)fn;
    (void)user;
    (void)help;
    return MOTECH_OK;
}

static int host_read(const MoTechHost *host, const char *path, void **data, size_t *size)
{
    (void)host;
    (void)path;
    (void)data;
    (void)size;
    return MOTECH_ERR_NOT_FOUND;
}

static void host_free(const MoTechHost *host, void *data)
{
    (void)host;
    free(data);
}

static const MoTechHost host = {.log = host_log,
                                .cvar_register = host_cvar,
                                .cmd_register = host_cmd,
                                .pack_read = host_read,
                                .pack_free = host_free};

static void refused(void *user, const char *id, const char *text, int status)
{
    (void)user;
    (void)text;
    (void)status;
    s_refusals++;
    Com_Text(s_refused_id, sizeof s_refused_id, "%s", id);
}

static const char *text_of(const char *name)
{
    const MoTechCvar *cvar = motech_cvar_find(s_cvars, name);
    CHECK(cvar != nullptr);
    return cvar->string;
}

/** A pull of silence. */
static int silence(void *self, const S_Buses *out, size_t frames)
{
    (void)self;
    memset(out->game, 0, frames * 2 * sizeof *out->game);
    memset(out->music, 0, frames * 2 * sizeof *out->music);
    return (int)frames;
}

static void check_layouts(void)
{
    const uint32_t stereo = (1u << (unsigned)MOTECH_SPEAKERS_AUTO) | (1u << (unsigned)MOTECH_SPEAKERS_HEADPHONES) |
                            (1u << (unsigned)MOTECH_SPEAKERS_STEREO);
    CHECK(S_OutputLayouts(1) == 1u << (unsigned)MOTECH_SPEAKERS_AUTO);
    CHECK(S_OutputLayouts(2) == stereo);
    CHECK(S_OutputLayouts(6) == (stereo | (1u << (unsigned)MOTECH_SPEAKERS_SURROUND51)));
    CHECK(S_OutputLayouts(8) == (stereo | (1u << (unsigned)MOTECH_SPEAKERS_SURROUND51) |
                                 (1u << (unsigned)MOTECH_SPEAKERS_SURROUND71)));
    CHECK(S_OutputFrames(MOTECH_AUDIO_LATENCY_LOW) < S_OutputFrames(MOTECH_AUDIO_LATENCY_BALANCED));
    CHECK(S_OutputFrames(MOTECH_AUDIO_LATENCY_BALANCED) < S_OutputFrames(MOTECH_AUDIO_LATENCY_SAFE));
    CHECK(S_OutputFrames(MOTECH_AUDIO_LATENCY_COUNT) == 0);
}

static void check_voice_ids(void)
{
    CHECK(!S_CuesVoice(1120) && !S_CuesVoice(4999) && S_CuesVoice(5005) && S_CuesVoice(6505) && S_CuesVoice(6999) &&
          !S_CuesVoice(7000) && !S_CuesVoice(S_CUE_PACK_FIRST + 5005));
}

int main(void)
{
    (void)SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
    check_layouts();
    check_voice_ids();
    s_cvars = motech_cvar_registry_create();
    CHECK(s_cvars != nullptr);
    CHECK(S_OptionsOpen(s_cvars, true, refused, nullptr) == MOTECH_ERR_CONTRACT);
    /* A saved value from before the table exists goes live when it opens. */
    CHECK(motech_cvar_register(s_cvars, MOTECH_CVAR_S_SPEAKERS, "headphones", MOTECH_CVAR_ARCHIVE) != nullptr);
    CHECK(S_Open(&host) == MOTECH_OK);
    CHECK(S_Options() == nullptr);
    CHECK(S_OptionsOpen(s_cvars, true, refused, nullptr) == MOTECH_OK);
    CHECK(S_OptionsOpen(s_cvars, true, refused, nullptr) == MOTECH_ERR_EXISTS);
    MoTechAudioOptions *options = S_Options();
    CHECK(options != nullptr && motech_audio_options_count(options) == 9 && s_refusals == 0);

    static const char *const volumes[] = {MOTECH_CVAR_S_VOLUME, MOTECH_CVAR_S_SFXVOLUME, MOTECH_CVAR_S_MUSICVOLUME,
                                          MOTECH_CVAR_S_VOICEVOLUME};
    for (size_t i = 0; i < 4; i++) {
        float value = -1.0f;
        CHECK(motech_audio_options_set(options, volumes[i], 0.25f) == MOTECH_OK);
        CHECK(motech_audio_options_value(options, volumes[i], &value) == MOTECH_OK && value == 0.25f);
        CHECK(strcmp(text_of(volumes[i]), "0.25") == 0);
    }

    float picked = -1.0f;
    CHECK(motech_audio_options_value(options, MOTECH_CVAR_S_SPEAKERS, &picked) == MOTECH_OK && picked == 1.0f);
    /* The dummy device is stereo, so no surround layout is listed and a saved one is refused and keeps its text. */
    const MoTechAudioOptionDesc *speakers = motech_audio_options_find(options, MOTECH_CVAR_S_SPEAKERS);
    CHECK(speakers && speakers->choice.count(speakers->user) == 3);
    CHECK(motech_cvar_set(s_cvars, MOTECH_CVAR_S_SPEAKERS, "surround51") == MOTECH_OK);
    CHECK(s_refusals == 1 && strcmp(s_refused_id, MOTECH_CVAR_S_SPEAKERS) == 0);
    CHECK(strcmp(text_of(MOTECH_CVAR_S_SPEAKERS), "headphones") == 0);

    CHECK(motech_audio_options_set(options, MOTECH_CVAR_S_SPATIAL, 1.0f) == MOTECH_OK);
    CHECK(strcmp(text_of(MOTECH_CVAR_S_SPATIAL), "1") == 0);
    CHECK(motech_audio_options_nudge(options, MOTECH_CVAR_S_SPEAKERS, 1) == MOTECH_OK);
    CHECK(strcmp(text_of(MOTECH_CVAR_S_SPEAKERS), "stereo") == 0);
    CHECK(motech_audio_options_nudge(options, MOTECH_CVAR_S_LATENCY, 1) == MOTECH_OK);
    CHECK(strcmp(text_of(MOTECH_CVAR_S_LATENCY), "safe") == 0);
    CHECK(motech_cvar_set(s_cvars, MOTECH_CVAR_S_LATENCY, "low") == MOTECH_OK);
    CHECK(motech_audio_options_value(options, MOTECH_CVAR_S_LATENCY, &picked) == MOTECH_OK && picked == 0.0f);

    const MoTechAudioOptionDesc *device = motech_audio_options_find(options, MOTECH_CVAR_S_DEVICE);
    CHECK(device && device->choice.count(device->user) >= 1);
    CHECK(strcmp(device->choice.key(device->user, 0), S_OUTPUT_DEFAULT_DEVICE) == 0);
    CHECK(motech_cvar_set(s_cvars, MOTECH_CVAR_S_DEVICE, "No Such Device") == MOTECH_OK);
    CHECK(s_refusals == 2 && strcmp(text_of(MOTECH_CVAR_S_DEVICE), "auto") == 0);

    CHECK(motech_audio_options_set(options, MOTECH_CVAR_S_MUTEUNFOCUSED, 1.0f) == MOTECH_OK);
    CHECK(motech_audio_options_set_focus(options, false) == MOTECH_OK);
    CHECK(motech_audio_options_set_focus(options, true) == MOTECH_OK);
    CHECK(motech_audio_options_set_focus(options, false) == MOTECH_OK);
    S_Close();
    CHECK(S_Options() == nullptr);

    /* The mute is the stream's gain and it survives a reopen. */
    S_Output *output = nullptr;
    CHECK(S_OutputOpen(&output, 22050, silence, nullptr) == MOTECH_OK);
    const MoTechAudioOutputApi *api = S_OutputApi(output);
    CHECK(api->set_muted(api->self, true) == MOTECH_OK);
    MoTechAudioOutputConfig config = S_OutputConfig(output);
    config.latency = MOTECH_AUDIO_LATENCY_SAFE;
    CHECK(api->apply(api->self, &config) == MOTECH_OK);
    config.device = "No Such Device";
    CHECK(api->apply(api->self, &config) != MOTECH_OK);
    CHECK(strcmp(S_OutputConfig(output).device, "auto") == 0);
    CHECK(api->set_muted(api->self, false) == MOTECH_OK);
    S_OutputClose(output);
    motech_cvar_registry_destroy(s_cvars);
    return 0;
}
