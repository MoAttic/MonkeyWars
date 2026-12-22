/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_events.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio/s_cues.h"
#include "audio/s_plugin.h"

constexpr char CUES_PATH[] = "data/audio/cues.json";
constexpr size_t VOICE_RECORDS = 64;

typedef struct Listener {
    bool set;
    float position[3];
    float forward[3];
} Listener;

typedef struct VoiceRecord {
    int id; /* 0 when free */
    float base_gain;
} VoiceRecord;

typedef struct EventState {
    const MoTechHost *host;
    bool loaded;
    S_CueTable table;
    Listener listeners[S_EVENT_PLAYERS];
    VoiceRecord voices[VOICE_RECORDS];
} EventState;

static EventState events;

/**
 * Sends one line to the host log.
 *
 * @param level The MoTechLogLevel.
 * @param text The message.
 */
static void log_line(int level, const char *text)
{
    if (events.host && events.host->log)
        events.host->log(events.host, level, text);
}

/**
 * Gives the event layer its host.
 *
 * @param host The engine host table.
 */
void S_EventsAttach(const MoTechHost *host)
{
    events.host = host;
}

/**
 * Drops the host, the table, the voice records and the listeners.
 */
void S_EventsDetach(void)
{
    S_CuesFree(&events.table);
    memset(&events, 0, sizeof events);
}

void S_EventsReload(void)
{
    S_CuesFree(&events.table);
    memset(&events.table, 0, sizeof events.table);
    events.loaded = false;
}

/**
 * Loads data/audio/cues.json once.
 *
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT without a host, or the failing status with a host log line.
 */
static int ensure_table(void)
{
    if (events.loaded)
        return MOTECH_OK;
    if (!events.host || !events.host->pack_read || !events.host->pack_free)
        return MOTECH_ERR_CONTRACT;
    void *data = nullptr;
    size_t size = 0;
    char line[320];
    int rc = events.host->pack_read(events.host, CUES_PATH, &data, &size);
    if (rc != MOTECH_OK) {
        (void)snprintf(line, sizeof line, "audio: %s: %s", CUES_PATH, motech_status_name(rc));
        log_line(MOTECH_LOG_ERROR, line);
        return rc;
    }
    char why[200];
    rc = S_CuesParse(data, size, &events.table, why, sizeof why);
    events.host->pack_free(events.host, data);
    if (rc != MOTECH_OK) {
        (void)snprintf(line, sizeof line, "audio: %s: %s", CUES_PATH, why);
        log_line(MOTECH_LOG_ERROR, line);
        return rc;
    }
    events.loaded = true;
    return MOTECH_OK;
}

/**
 * Sets one listener.
 *
 * @param player The player index.
 * @param position The listener position.
 * @param forward The listener forward direction.
 */
void S_ListenerSet(int player, const float position[3], const float forward[3])
{
    if (player < 0 || player >= S_EVENT_PLAYERS || !position || !forward) {
        log_line(MOTECH_LOG_ERROR, "audio: S_ListenerSet got a bad player or a null vector");
        return;
    }
    Listener *l = &events.listeners[player];
    memcpy(l->position, position, sizeof l->position);
    memcpy(l->forward, forward, sizeof l->forward);
    l->set = true;
}

/**
 * Computes the pan of a source.
 *
 * @param listener The listener position.
 * @param forward The listener forward direction.
 * @param position The source position.
 * @return The pan from -1 to 1.
 */
float S_EventPan(const float listener[3], const float forward[3], const float position[3])
{
    const float dx = position[0] - listener[0];
    const float dz = position[2] - listener[2];
    const float distance = sqrtf(dx * dx + dz * dz);
    const float fl = sqrtf(forward[0] * forward[0] + forward[2] * forward[2]);
    if (distance < 1e-3f || fl < 1e-6f)
        return 0.0f;
    /* right = forward x up with up = +Y gives (-fz, 0, fx) */
    const float pan = (dx * -forward[2] + dz * forward[0]) / (distance * fl);
    return pan < -1.0f ? -1.0f : (pan > 1.0f ? 1.0f : pan);
}

/**
 * Computes the distance falloff.
 *
 * @param distance The distance from the listener.
 * @return The linear factor.
 */
float S_EventFalloff(float distance)
{
    if (!(distance > 0.0f))
        return 1.0f;
    return distance >= S_EVENT_RANGE ? 0.0f : 1.0f - distance / S_EVENT_RANGE;
}

/**
 * Checks a source and computes its gain, pan and pitch.
 *
 * @param source The source.
 * @param gain Receives the gain factor of the source.
 * @param pan Receives the pan.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_CONTRACT for a spatial source of a listener never set.
 */
static int resolve(const S_EventSource *source, float *gain, float *pan)
{
    if (!source || !isfinite(source->gain) || source->gain < 0.0f || !isfinite(source->pitch) || !(source->pitch > 0.0f))
        return MOTECH_ERR_INVALID;
    *gain = source->gain;
    *pan = 0.0f;
    if (!source->spatial)
        return MOTECH_OK;
    if (source->player < 0 || source->player >= S_EVENT_PLAYERS || !isfinite(source->position[0]) ||
        !isfinite(source->position[1]) || !isfinite(source->position[2]))
        return MOTECH_ERR_INVALID;
    const Listener *l = &events.listeners[source->player];
    if (!l->set)
        return MOTECH_ERR_CONTRACT;
    const float dx = source->position[0] - l->position[0];
    const float dy = source->position[1] - l->position[1];
    const float dz = source->position[2] - l->position[2];
    *gain *= S_EventFalloff(sqrtf(dx * dx + dy * dy + dz * dz));
    *pan = S_EventPan(l->position, l->forward, source->position);
    return MOTECH_OK;
}

/**
 * Finds the record of a voice, freeing records of voices that ended.
 *
 * @param voice The voice id, 0 to take a free record.
 * @return The record or null.
 */
static VoiceRecord *record_of(int voice)
{
    VoiceRecord *free_slot = nullptr;
    for (size_t i = 0; i < VOICE_RECORDS; i++) {
        VoiceRecord *r = &events.voices[i];
        if (r->id != 0 && !S_VoiceActive(r->id))
            r->id = 0;
        if (r->id != 0 && r->id == voice)
            return r;
        if (r->id == 0 && !free_slot)
            free_slot = r;
    }
    return voice == 0 ? free_slot : nullptr;
}

/**
 * Starts one cue.
 *
 * @param cue The cue id.
 * @param source The source.
 * @param voice Receives the voice handle, may be null.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice)
{
    float gain;
    float pan;
    int rc = resolve(source, &gain, &pan);
    if (rc != MOTECH_OK)
        return rc;
    rc = ensure_table();
    if (rc != MOTECH_OK)
        return rc;
    const S_Cue *row = S_CuesCue(&events.table, cue);
    if (!row) {
        char line[96];
        (void)snprintf(line, sizeof line, "audio: cue %u is not in %s", (unsigned)cue, CUES_PATH);
        log_line(MOTECH_LOG_ERROR, line);
        return MOTECH_ERR_NOT_FOUND;
    }
    VoiceRecord *record = record_of(0);
    if (!record)
        return MOTECH_ERR_FULL;
    const int id = S_PlayFile(row->path, row->gain * gain, pan, row->loop);
    if (id < 0)
        return id;
    if (source->pitch != 1.0f) {
        rc = S_VoicePitch(id, source->pitch);
        if (rc != MOTECH_OK) {
            (void)S_VoiceStop(id);
            return rc;
        }
    }
    record->id = id;
    record->base_gain = row->gain;
    if (voice)
        *voice = (uint32_t)id;
    return MOTECH_OK;
}

/**
 * Starts the cue of one animation event with the event gain folded into the source gain.
 *
 * @param cue The Pack_AnimEvent cue.
 * @param event_gain The Pack_AnimEvent gain.
 * @param source The source.
 * @param voice Receives the voice handle, may be null.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_EventAnim(uint32_t cue, float event_gain, const S_EventSource *source, uint32_t *voice)
{
    if (!source || !isfinite(event_gain) || event_gain < 0.0f)
        return MOTECH_ERR_INVALID;
    S_EventSource scaled = *source;
    scaled.gain *= event_gain;
    return S_EventPlay(cue, &scaled, voice);
}

/**
 * Stops a voice.
 *
 * @param voice The voice handle.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND.
 */
int S_EventStop(uint32_t voice)
{
    if (voice == 0 || voice > INT32_MAX)
        return MOTECH_ERR_NOT_FOUND;
    VoiceRecord *record = record_of((int)voice);
    if (!record)
        return MOTECH_ERR_NOT_FOUND;
    record->id = 0;
    return S_VoiceStop((int)voice);
}

/**
 * Tells whether a voice is active.
 *
 * @param voice The voice handle.
 * @return Non-zero while it plays.
 */
int S_EventState(uint32_t voice)
{
    return voice != 0 && voice <= INT32_MAX && S_VoiceActive((int)voice);
}

/**
 * Updates one voice.
 *
 * @param voice The voice handle.
 * @param source The new source.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_EventSet(uint32_t voice, const S_EventSource *source)
{
    float gain;
    float pan;
    const int rc = resolve(source, &gain, &pan);
    if (rc != MOTECH_OK)
        return rc;
    if (voice == 0 || voice > INT32_MAX)
        return MOTECH_ERR_NOT_FOUND;
    const VoiceRecord *record = record_of((int)voice);
    if (!record)
        return MOTECH_ERR_NOT_FOUND;
    int set = S_VoiceGain((int)voice, record->base_gain * gain);
    if (set == MOTECH_OK)
        set = S_VoicePan((int)voice, pan);
    if (set == MOTECH_OK)
        set = S_VoicePitch((int)voice, source->pitch);
    return set;
}

/**
 * Starts a music track.
 *
 * @param track The track id.
 * @param gain The gain factor.
 * @param loop True to loop.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MusicTrack(uint32_t track, float gain, bool loop)
{
    if (!isfinite(gain) || gain < 0.0f || gain > 1.0f)
        return MOTECH_ERR_INVALID;
    const int rc = ensure_table();
    if (rc != MOTECH_OK)
        return rc;
    const S_Cue *row = S_CuesTrack(&events.table, track);
    if (!row) {
        char line[96];
        (void)snprintf(line, sizeof line, "audio: track %u is not in %s", (unsigned)track, CUES_PATH);
        log_line(MOTECH_LOG_ERROR, line);
        return MOTECH_ERR_NOT_FOUND;
    }
    return S_MusicPlay(row->path, row->gain * gain, loop || row->loop);
}
