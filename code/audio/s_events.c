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
constexpr float CENTS_MAX = 1200.0f;
constexpr float CENTS_MIN = -6000.0f;
constexpr uint64_t SWING_KEY = 0x5377696e67u; /* the pitch swing's own stream: what it draws is heard and never played on */

typedef struct Listener {
    bool set;
    float position[3];
    float forward[3];
} Listener;

typedef struct VoiceRecord {
    int id; /* 0 when free */
    float base_gain;
    float base_pitch;
    S_CueFalloff falloff;
} VoiceRecord;

typedef struct EventState {
    const MoTechHost *host;
    bool loaded;
    S_CueTable table;
    Listener listeners[S_EVENT_PLAYERS];
    VoiceRecord voices[VOICE_RECORDS];
    MoTechRng swing;
    bool have_track; /* a numbered track is in force */
    uint32_t track;
    uint32_t track_fade_ms; /* of the last numbered track, 0 before the first */
    bool packs_loaded;
    S_PackTable pack_table;
} EventState;

static EventState events;

/* The packs of this run. They are mounted once at start, so closing the audio keeps them. */
static S_PackSource *packs;
static size_t pack_count;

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
    motech_rng_seed(&events.swing, 0, SWING_KEY);
}

/**
 * Drops the host, the table, the voice records and the listeners.
 */
void S_EventsDetach(void)
{
    S_EventsReload();
    memset(&events, 0, sizeof events);
}

void S_EventsReload(void)
{
    S_CuesFree(&events.table);
    events.loaded = false;
    S_PackCuesFree(&events.pack_table);
    events.packs_loaded = false;
}

/** Releases the copy S_EventsPacks made. */
static void packs_forget(void)
{
    for (size_t i = 0; i < pack_count; i++) {
        for (size_t j = 0; j < packs[i].owner_count; j++)
            free((char *)packs[i].owners[j].id);
        free((S_PackOwner *)packs[i].owners);
        free((char *)packs[i].id);
    }
    free(packs);
    packs = nullptr;
    pack_count = 0;
}

/** Copies an id. Without memory or with an id that does not fit, the run stops: no pack is dropped in silence. */
static char *copy_id(const char *id)
{
    char *copy = strlen(id) < S_CUE_PACK_ID ? strdup(id) : nullptr;
    if (!copy) {
        (void)fprintf(stderr, "audio: the pack id %s cannot be kept\n", id);
        abort();
    }
    return copy;
}

/** Allocates or stops the run. */
static void *copy_room(size_t count, size_t size)
{
    void *room = calloc(count, size);
    if (!room) {
        (void)fprintf(stderr, "audio: no memory for the pack list\n");
        abort();
    }
    return room;
}

void S_EventsPacks(const S_PackSource *list, size_t count)
{
    S_PackCuesFree(&events.pack_table);
    events.packs_loaded = false;
    packs_forget();
    if (count == 0)
        return;
    packs = copy_room(count, sizeof *packs);
    for (size_t i = 0; i < count; i++) {
        S_PackOwner *owners = copy_room(list[i].owner_count + 1, sizeof *owners);
        for (size_t j = 0; j < list[i].owner_count; j++)
            owners[j] = (S_PackOwner){list[i].owners[j].kind, copy_id(list[i].owners[j].id), list[i].owners[j].hidden};
        packs[i] = (S_PackSource){copy_id(list[i].id), owners, list[i].owner_count};
    }
    pack_count = count;
}

/**
 * Loads the cue tables of the packs once, all or none, since the numbers run through them.
 *
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT without a host, or the failing status with a host log line.
 */
static int ensure_packs(void)
{
    if (events.packs_loaded)
        return MOTECH_OK;
    if (!events.host || !events.host->pack_read || !events.host->pack_free)
        return MOTECH_ERR_CONTRACT;
    for (size_t i = 0; i < pack_count; i++) {
        if (packs[i].owner_count == 0)
            continue; /* nothing can ask for a cue of this pack */
        char path[sizeof "data//cue-table.json" + S_CUE_PACK_ID];
        (void)snprintf(path, sizeof path, "data/%s/cue-table.json", packs[i].id);
        void *data = nullptr;
        size_t size = 0;
        char why[320] = "";
        int rc = events.host->pack_read(events.host, path, &data, &size);
        if (rc == MOTECH_OK) {
            /* the mount checked that each WAV is there */
            rc = S_PackCuesAdd(data, size, &packs[i], nullptr, nullptr, &events.pack_table, why, sizeof why);
            events.host->pack_free(events.host, data);
        }
        if (rc != MOTECH_OK) {
            char line[480];
            (void)snprintf(line, sizeof line, "audio: %s: %s", path, why[0] ? why : motech_status_name(rc));
            log_line(MOTECH_LOG_ERROR, line);
            S_PackCuesFree(&events.pack_table);
            return rc;
        }
    }
    events.packs_loaded = true;
    return MOTECH_OK;
}

/** Tells whether S_EventsPacks named this owner. */
static bool declared(const char *pack, S_CueOwner kind, const char *owner)
{
    for (size_t i = 0; i < pack_count; i++) {
        for (size_t j = 0; strcmp(packs[i].id, pack) == 0 && j < packs[i].owner_count; j++) {
            if (packs[i].owners[j].kind == kind && strcmp(packs[i].owners[j].id, owner) == 0)
                return true;
        }
    }
    return false;
}

uint32_t S_PackCue(const char *pack, S_CueOwner kind, const char *owner, const char *cue)
{
    if (!pack || !owner || !cue || ensure_packs() != MOTECH_OK)
        return 0;
    S_PackRow *first = nullptr;
    uint32_t matches = 0;
    uint32_t chosen = 0;
    /* count the rows of the cue, then walk to the one the rule picks */
    for (size_t i = 0; i < events.pack_table.count; i++) {
        S_PackRow *row = &events.pack_table.rows[i];
        if (row->kind == kind && strcmp(row->name, cue) == 0 && strcmp(row->owner, owner) == 0 &&
            strcmp(row->pack, pack) == 0) {
            first = first ? first : row;
            matches++;
        }
    }
    if (!first) {
        if (!declared(pack, kind, owner) || !S_PackCueNamed(kind, cue)) {
            char line[256];
            (void)snprintf(line, sizeof line, "audio: pack %s has no owner %s with a cue %s", pack, owner, cue);
            log_line(MOTECH_LOG_ERROR, line);
        }
        return 0;
    }
    uint32_t skip = (first->cycle ? first->turn++ : motech_rng_next_u32(&events.swing)) % matches;
    for (const S_PackRow *row = first; !chosen; row++) {
        if (row->kind == kind && strcmp(row->name, cue) == 0 && strcmp(row->owner, owner) == 0 &&
            strcmp(row->pack, pack) == 0 && skip-- == 0)
            chosen = row->cue.id;
    }
    return chosen;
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
    for (size_t i = 0; i < 3; i++) {
        if (!isfinite(position[i]) || !isfinite(forward[i])) {
            log_line(MOTECH_LOG_ERROR, "audio: S_ListenerSet got a vector that is not finite");
            return;
        }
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
    /* vectors that are not finite, or so far apart that the sums overflow, leave no side */
    if (isnan(pan))
        return 0.0f;
    if (pan < -1.0f)
        return -1.0f;
    return pan > 1.0f ? 1.0f : pan;
}

/**
 * Computes the distance falloff.
 *
 * @param distance The distance from the listener.
 * @param kind The falloff of the cue.
 * @return The factor, 0 to 1.
 */
float S_EventFalloff(float distance, S_CueFalloff kind)
{
    if (kind == S_FALLOFF_NONE)
        return 1.0f;
    if (kind >= S_FALLOFF_SILENT || isnan(distance))
        return 0.0f;
    float range = S_EVENT_RANGE * S_EVENT_RANGE;
    float scale = 1.5f;
    if (kind != S_FALLOFF_PLAIN)
        scale = kind == S_FALLOFF_SQUARE ? 1.25f : 1.0f;
    range *= scale;
    const float squared = distance > 0.0f ? distance * distance : 0.0f;
    float closeness = squared < range ? 1.0f - squared / range : 0.0f;
    if (kind == S_FALLOFF_STEEP) {
        closeness *= closeness;
        closeness *= closeness;
    }
    return kind == S_FALLOFF_PLAIN ? closeness : closeness * closeness;
}

/**
 * Splits a pan between the channels along a quarter circle.
 *
 * @param pan The pan from -1 to 1.
 * @param gain Receives the gain of the louder channel.
 * @param balance Receives the mixer pan.
 */
void S_EventBalance(float pan, float *gain, float *balance)
{
    constexpr float EIGHTH_TURN = 0.78539816340f;
    /* fminf takes the number over a NaN, so the NaN is named first: it is the centre, not a side */
    const float side = isnan(pan) ? 0.0f : fminf(fabsf(pan), 1.0f);
    const float loud = sinf((1.0f + side) * EIGHTH_TURN);
    const float quiet = side == 1.0f ? 0.0f : cosf((1.0f + side) * EIGHTH_TURN);
    *gain = loud;
    *balance = side == 0.0f ? 0.0f : copysignf(1.0f - quiet / loud, pan);
}

/**
 * Draws the pitch of one start of a cue.
 *
 * @param cue The cue.
 * @param rng The generator.
 * @return The pitch in cents.
 */
float S_EventCents(const S_Cue *cue, MoTechRng *rng)
{
    const float low = (float)(cue->swing_reach < cue->swing_base ? cue->swing_reach : cue->swing_base);
    const float span = (float)abs(cue->swing_base - cue->swing_reach);
    float draw[3];
    for (size_t i = 0; i < 3; i++)
        draw[i] = low + span * ((float)(motech_rng_next_u32(rng) >> 8u) / 16777216.0f);
    /* the cartridge draws once for the sign and again for the size, so the size may keep a sign of its own */
    const float swing = truncf((float)cue->swing_base + (draw[0] < 0.0f ? -draw[1] : draw[2]));
    const float cents = (float)cue->cents + swing;
    if (cents > CENTS_MAX)
        return CENTS_MAX;
    return cents < CENTS_MIN ? CENTS_MIN : cents;
}

/**
 * Tells whether a source is well formed.
 *
 * @param source The source.
 * @return True for finite controls and, for a positioned sound, a listener index and a finite position.
 */
static bool source_valid(const S_EventSource *source)
{
    if (!source || !isfinite(source->gain) || source->gain < 0.0f || !isfinite(source->pitch) || !(source->pitch > 0.0f))
        return false;
    return !source->spatial ||
           (source->player >= S_EVENT_NEAREST && source->player < S_EVENT_PLAYERS && isfinite(source->position[0]) &&
            isfinite(source->position[1]) && isfinite(source->position[2]));
}

/**
 * Finds the listener that hears a positioned sound.
 *
 * @param source The source.
 * @param distance Receives how far the sound is from it.
 * @return The listener, or null when the one named, or every one, was never set.
 */
static const Listener *hearer(const S_EventSource *source, float *distance)
{
    const Listener *best = nullptr;
    for (int i = 0; i < S_EVENT_PLAYERS; i++) {
        const Listener *l = &events.listeners[i];
        if (!l->set || (source->player != S_EVENT_NEAREST && source->player != i))
            continue;
        const float dx = source->position[0] - l->position[0];
        const float dy = source->position[1] - l->position[1];
        const float dz = source->position[2] - l->position[2];
        const float away = sqrtf(dx * dx + dy * dy + dz * dz);
        if (!best || away < *distance) {
            best = l;
            *distance = away;
        }
    }
    return best;
}

/**
 * Computes the voice gain and pan of a source.
 *
 * @param source A valid source.
 * @param base The gain of the cue.
 * @param falloff The falloff of the cue.
 * @param gain Receives the voice gain.
 * @param pan Receives the mixer pan.
 * @return MOTECH_OK or MOTECH_ERR_CONTRACT for a positioned sound with no listener set.
 */
static int resolve(const S_EventSource *source, float base, S_CueFalloff falloff, float *gain, float *pan)
{
    float volume = source->gain;
    float side = 0.0f;
    if (source->spatial) {
        float distance = 0.0f;
        const Listener *l = hearer(source, &distance);
        if (!l)
            return MOTECH_ERR_CONTRACT;
        volume *= S_EventFalloff(distance, falloff);
        side = S_EventPan(l->position, l->forward, source->position);
    }
    float loud;
    S_EventBalance(side, &loud, pan);
    *gain = base * volume * volume * loud;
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
    if (!source_valid(source))
        return MOTECH_ERR_INVALID;
    const bool packed = cue >= S_CUE_PACK_FIRST;
    int rc = packed ? ensure_packs() : ensure_table();
    if (rc != MOTECH_OK)
        return rc;
    const S_Cue *row = nullptr;
    if (!packed)
        row = S_CuesCue(&events.table, cue);
    else if (cue - S_CUE_PACK_FIRST < events.pack_table.count)
        row = &events.pack_table.rows[cue - S_CUE_PACK_FIRST].cue;
    if (!row) {
        /* the cartridge starts nothing for these, and a screen must not take that for a failure */
        if (S_CuesAbsent(cue)) {
            if (voice)
                *voice = 0;
            return MOTECH_OK;
        }
        char line[96];
        (void)snprintf(line, sizeof line, "audio: cue %u is not in %s", (unsigned)cue,
                       packed ? "a pack cue table" : CUES_PATH);
        log_line(MOTECH_LOG_ERROR, line);
        return MOTECH_ERR_NOT_FOUND;
    }
    float gain;
    float pan;
    rc = resolve(source, row->gain, row->falloff, &gain, &pan);
    if (rc != MOTECH_OK)
        return rc;
    VoiceRecord *record = record_of(0);
    if (!record)
        return MOTECH_ERR_FULL;
    const float base_pitch = exp2f(S_EventCents(row, &events.swing) / 1200.0f);
    const uint32_t class = S_CuesVoice(cue) ? MOTECH_AUDIO_VOICE : MOTECH_AUDIO_SFX;
    const int id = row->loop ? S_PlayFileLoop(row->path, class, gain, pan, row->loop_start, row->loop_end)
                             : S_PlayFile(row->path, class, gain, pan, false);
    if (id < 0) {
        char line[96 + S_CUE_PATH];
        (void)snprintf(line, sizeof line, "audio: cue %u (%s) did not start: %s", (unsigned)cue, row->path,
                       motech_status_name(id));
        log_line(MOTECH_LOG_ERROR, line);
        return id;
    }
    rc = S_VoicePitch(id, base_pitch * source->pitch);
    if (rc != MOTECH_OK) {
        (void)S_VoiceStop(id);
        return rc;
    }
    *record = (VoiceRecord){.id = id, .base_gain = row->gain, .base_pitch = base_pitch, .falloff = row->falloff};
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
    if (!source_valid(source))
        return MOTECH_ERR_INVALID;
    if (voice == 0 || voice > INT32_MAX)
        return MOTECH_ERR_NOT_FOUND;
    const VoiceRecord *record = record_of((int)voice);
    if (!record)
        return MOTECH_ERR_NOT_FOUND;
    float gain;
    float pan;
    int set = resolve(source, record->base_gain, record->falloff, &gain, &pan);
    if (set == MOTECH_OK)
        set = S_VoiceGain((int)voice, gain);
    if (set == MOTECH_OK)
        set = S_VoicePan((int)voice, pan);
    if (set == MOTECH_OK)
        set = S_VoicePitch((int)voice, record->base_pitch * source->pitch);
    return set;
}

void S_EventsTrackLost(void)
{
    events.have_track = false;
}

/**
 * Fades out the numbered track in force and forgets it.
 *
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MusicEnd(void)
{
    if (!events.have_track)
        return MOTECH_OK;
    events.have_track = false;
    return S_MusicFade(0.0f, events.track_fade_ms);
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
    if (events.have_track && events.track == track)
        return S_MusicFade(gain, 0);
    int rc = ensure_table();
    if (rc != MOTECH_OK)
        return rc;
    const S_Cue *row = S_CuesTrack(&events.table, track);
    if (!row) {
        char line[96];
        (void)snprintf(line, sizeof line, "audio: track %u is not in %s", (unsigned)track, CUES_PATH);
        log_line(MOTECH_LOG_ERROR, line);
        return MOTECH_ERR_NOT_FOUND;
    }
    /* the last track may still be fading after S_MusicEnd: its fade is waited for too, and the mixer skips a silent one */
    rc = S_MusicPlay(row->path, row->gain, loop || row->loop, events.track_fade_ms);
    if (rc != MOTECH_OK)
        return rc;
    events.have_track = true;
    events.track = track;
    events.track_fade_ms = row->fade_ms;
    return gain == 1.0f ? MOTECH_OK : S_MusicFade(gain, 0);
}
