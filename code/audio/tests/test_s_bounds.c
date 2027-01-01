/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the audio refusals at their bounds: rates of 984 and 37 Hz as output rates, a pitch past any step,
 * a released ring, a cue gain no float holds and a listener that is not finite.
 */
#include <float.h>
#include <math.h>
#include <string.h>

#include "audio/s_cues.h"
#include "audio/s_events.h"
#include "audio/s_midi.h"
#include "audio/s_mixer.h"
#include "audio/s_reverb.h"
#include "audio/s_thread.h"
#include "check.h"
#include "motech/cvar.h"
#include "motech/status.h"
#include "test_mixer.h"
#include "qcommon/com_seat.h"

/**
 * Checks that no part of the audio runs at a rate under or over its range.
 *
 * @param volume The master volume cvar.
 * @param music The music volume cvar.
 */
static void check_rates(const MoTechCvar *volume, const MoTechCvar *music)
{
    static const uint32_t refused[] = {0, 37, 984, 7999, 192001};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; i++) {
        CHECK(test_mixer(refused[i], volume, music) == nullptr);
        CHECK(S_MidiPlayerCreate(refused[i]) == nullptr);
        CHECK(S_ReverbCreate(refused[i]) == nullptr);
        CHECK(S_MidiPitchStep(22050, refused[i], 0) == 0);
    }
    CHECK(S_MidiPitchStep(37, 48000, 0) == 0);
    CHECK(S_MidiPitchStep(984, 48000, 0) == 0);
    static const uint32_t taken[] = {8000, 192000};
    for (size_t i = 0; i < sizeof taken / sizeof taken[0]; i++) {
        S_Reverb *reverb = S_ReverbCreate(taken[i]);
        CHECK(reverb != nullptr);
        S_ReverbDestroy(reverb);
        CHECK(S_MidiPitchStep(22050, taken[i], 0) > 0);
    }
}

/**
 * Checks that a pitch far past the range of the step is held: the one shot runs out at once and the loop goes on.
 *
 * @param volume The master volume cvar.
 * @param music The music volume cvar.
 */
static void check_pitch(const MoTechCvar *volume, const MoTechCvar *music)
{
    static int16_t wave[64];
    for (size_t i = 0; i < 64; i++)
        wave[i] = 1000;
    const MoTechPcm pcm = {wave, 64, 1, 192000};
    const MoTechPlayDesc loop = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
    const MoTechPlayDesc once = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
    S_Mixer *m = test_mixer(8000, volume, music);
    CHECK(m != nullptr);
    const int held = S_MixerPlay(m, &loop);
    const int shot = S_MixerPlay(m, &once);
    CHECK(held > 0 && shot > 0);
    CHECK(S_MixerSetPitch(m, held, FLT_MAX) == MOTECH_OK);
    CHECK(S_MixerSetPitch(m, shot, FLT_MAX) == MOTECH_OK);
    CHECK(S_MixerSetPitch(m, held, INFINITY) == MOTECH_ERR_INVALID);
    CHECK(S_MixerSetPitch(m, held, -1.0f) == MOTECH_ERR_INVALID);
    int16_t out[2 * 32];
    CHECK(S_MixerMix(m, out, 32) == 32);
    CHECK(out[62] == 1000 && out[63] == 1000);
    CHECK(S_MixerVoiceActive(m, held));
    CHECK(!S_MixerVoiceActive(m, shot));
    S_MixerDestroy(m);
}

/**
 * Checks that a send that is not finite leaves no trace in the effect bus.
 */
static void check_reverb_send(void)
{
    S_Reverb *reverb = S_ReverbCreate(8000);
    CHECK(reverb != nullptr);
    CHECK(S_ReverbSample(reverb, NAN) == 0.0f);
    CHECK(S_ReverbSample(reverb, INFINITY) == 0.0f);
    float heard = 0.0f;
    for (size_t i = 0; i < 4000; i++) {
        const float wet = S_ReverbSample(reverb, i == 0 ? 1000.0f : 0.0f);
        CHECK(isfinite(wet));
        heard += fabsf(wet);
    }
    CHECK(heard > 0.0f);
    S_ReverbDestroy(reverb);
}

/**
 * Checks that an echo that died away leaves no trace: a later sound is heard as in a reverb that never held one, sample for
 * sample, however long the silence before it was.
 */
static void check_reverb_rest(void)
{
    static const size_t silences[] = {130000, 130001, 133000}; /* a loud echo takes 14 seconds to end */
    for (size_t s = 0; s < sizeof silences / sizeof silences[0]; s++) {
        S_Reverb *used = S_ReverbCreate(8000), *fresh = S_ReverbCreate(8000);
        CHECK(used != nullptr && fresh != nullptr);
        for (size_t i = 0; i < 3000; i++)
            (void)S_ReverbSample(used, 9000.0f * sinf((float)i * 0.37f));
        float last = 1.0f;
        for (size_t i = 0; i < silences[s]; i++)
            last = S_ReverbSample(used, 0.0f);
        CHECK(last == 0.0f);
        float heard = 0.0f;
        for (size_t i = 0; i < 6000; i++) {
            const float send = i < 500 ? 7000.0f * sinf((float)i * 0.21f) : 0.0f;
            const float wet = S_ReverbSample(used, send);
            CHECK(wet == S_ReverbSample(fresh, send));
            heard = fmaxf(heard, fabsf(wet));
        }
        CHECK(heard > 100.0f);
        S_ReverbDestroy(used);
        S_ReverbDestroy(fresh);
    }
}

/**
 * Checks that a ring that is null, released or too large to hold answers without reading anything.
 */
static void check_ring(void)
{
    S_CommandRing ring;
    CHECK(S_CommandRingInit(&ring, SIZE_MAX) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingInit(&ring, 0) == MOTECH_OK);
    S_CommandRingFree(&ring);
    S_Command command = {0};
    CHECK(S_CommandRingPush(&ring, &command) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingPop(&ring, &command) == MOTECH_ERR_INVALID);
}

/**
 * Checks that a gain that would become infinite as a float is refused.
 */
static void check_cue_gain(void)
{
    static const char text[] = "{\"cues\":[],\"tracks\":[{\"id\":1,\"path\":\"a\",\"gain\":1e39,\"loop\":false,"
                               "\"fade_ms\":0}]}";
    char why[160];
    S_CueTable table;
    CHECK(S_CuesParse(text, strlen(text), &table, why, sizeof why) == MOTECH_ERR_FORMAT);
    CHECK(strstr(why, "gain") != nullptr && table.tracks == nullptr);
}

static int errors; /* the error lines the event layer logged */

/**
 * Counts an error line.
 *
 * @param host The host.
 * @param level The severity.
 * @param message The line.
 */
static void count_error(const MoTechHost *host, int level, const char *message)
{
    (void)host;
    (void)message;
    errors += level == MOTECH_LOG_ERROR;
}

/**
 * Checks that a listener with a vector that is not finite is refused with a log line and leaves no listener behind.
 */
static void check_listener(void)
{
    static const MoTechHost host = {.log = count_error};
    const float origin[3] = {0, 0, 0};
    const float forward[3] = {0, 0, 1};
    const float lost[3] = {0, NAN, 0};
    const float far_off[3] = {INFINITY, 0, 0};
    CHECK(S_EventsAttach(&host, COM_SEAT_MAX) == MOTECH_OK);
    S_ListenerSet(0, lost, forward);
    S_ListenerSet(0, origin, far_off);
    CHECK(errors == 2);
    S_ListenerSet(0, origin, forward);
    CHECK(errors == 2);
    S_EventsDetach();
}

/**
 * Runs the bound checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    CHECK(cvars != nullptr);
    const MoTechCvar *volume = motech_cvar_register(cvars, MOTECH_CVAR_S_VOLUME, "1", MOTECH_CVAR_ARCHIVE);
    const MoTechCvar *music = motech_cvar_register(cvars, MOTECH_CVAR_S_MUSICVOLUME, "1", MOTECH_CVAR_ARCHIVE);
    CHECK(volume && music);
    check_rates(volume, music);
    check_pitch(volume, music);
    check_ring();
    check_reverb_send();
    check_reverb_rest();
    check_cue_gain();
    check_listener();
    motech_cvar_registry_destroy(cvars);
    return 0;
}
