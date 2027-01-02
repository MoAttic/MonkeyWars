/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_events.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio/s_cues.h"
#include "audio/s_log.h"
#include "audio/s_plugin.h"
#include "qcommon/com_format.h"
#include "qcommon/com_opaque.h"

constexpr char CUES_PATH[] = "data/audio/cues.json";
constexpr size_t S_PACK_SONG_PATH = 160; /* the room pack.json gives a path */
constexpr float HEADING_MIN = 1e-6f;
constexpr float CENTS_MAX = 1200.0f;
constexpr float CENTS_MIN = -6000.0f;
constexpr float RELEASE_MOST_US = 60e6f; /* a voice pitched far down still ends in a minute */
/* How far around a sound its body reaches, in world units. A sound this near the axis of the head narrows to the middle,
 * so the feet of the player who hears them do not jump to one side. A player's own weapon does not rely on it, see
 * S_EventSource.body. */
constexpr float BODY_RADIUS = 64.0f;
constexpr float PLACE_STEP = 1.0f / 1024.0f; /* a smaller change of gain or pan is not heard and not posted */
constexpr uint64_t SWING_KEY = 0x5377696e67u; /* the pitch swing's own stream: what it draws is heard and never played on */

typedef struct VoiceRecord {
    int id;        /* 0 when free */
    bool stopping; /* its owner let it go and the ring had no room for the stop, which stays due */
    float base_gain;
    float base_pitch;
    float pitch; /* what the voice plays at now */
    uint32_t release_us;
    S_CueFalloff falloff;
    S_EventSource source; /* where the sound is now, which S_EventsUpdate places again */
    float gain, pan;      /* what the mixer was last told */
} VoiceRecord;

typedef enum DueKind : uint8_t {
    DUE_NOTHING = 0,
    DUE_TRACK,
    DUE_END,
    DUE_STOP
} DueKind;

/* The music change that found no room, which S_EventsUpdate asks for again. The latest one is the one that counts. */
typedef struct DueMusic {
    DueKind kind;
    bool loop;
    uint32_t track;
    float gain;
} DueMusic;

typedef struct EventState {
    const MoTechHost *host;
    bool loaded;
    S_CueTable table;
    int seat_count;            /* the seats that may listen, 0 while the layer is detached */
    MoTechSpatialSeats *seats; /* the listeners as the picture shows them, see as_drawn */
    intptr_t *bodies;          /* the body each seat listens from, 0 for none */
    VoiceRecord *voices; /* one for each voice slot of the mixer */
    size_t voice_count;
    MoTechRng swing;
    bool have_track; /* a numbered track is in force */
    uint32_t track;
    uint32_t track_fade_ms; /* of the last numbered track, 0 before the first */
    DueMusic due;
    bool packs_loaded;
    S_PackTable pack_table;
} EventState;

static EventState events;

/* The packs of this run. They are mounted once at start, so closing the audio keeps them. */
static S_PackSource *packs;
static size_t pack_count;

/** Releases the listeners and the voice records, so no seat is left. */
static void seats_forget(void)
{
    motech_spatial_seats_destroy(events.seats);
    free(events.bodies);
    free(events.voices);
    events.voices = nullptr;
    events.voice_count = 0;
    events.seats = nullptr;
    events.bodies = nullptr;
    events.seat_count = 0;
}

int S_EventsAttach(const MoTechHost *host, int seats)
{
    if (seats < 1)
        return MOTECH_ERR_INVALID;
    seats_forget();
    const int status = motech_spatial_seats_create((size_t)seats, &events.seats);
    if (status != MOTECH_OK)
        return status;
    events.bodies = calloc((size_t)seats, sizeof *events.bodies);
    events.voices = calloc(S_EventsVoices(seats), sizeof *events.voices);
    if (!events.bodies || !events.voices) {
        seats_forget();
        return MOTECH_ERR_NOMEM;
    }
    events.voice_count = S_EventsVoices(seats);
    events.seat_count = seats;
    events.host = host;
    motech_rng_seed(&events.swing, 0, SWING_KEY);
    return MOTECH_OK;
}

/**
 * Drops the host, the table, the voice records and the listeners.
 */
void S_EventsDetach(void)
{
    S_EventsReload();
    seats_forget();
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
        for (size_t j = 0; j < packs[i].song_count; j++) {
            free(Com_Opaque(packs[i].songs[j].arena));
            free(Com_Opaque(packs[i].songs[j].path));
        }
        free(Com_Opaque(packs[i].songs));
        for (size_t j = 0; j < packs[i].owner_count; j++)
            free(Com_Opaque(packs[i].owners[j].id));
        free(Com_Opaque(packs[i].owners));
        free(Com_Opaque(packs[i].id));
    }
    free(packs);
    packs = nullptr;
    pack_count = 0;
}

/** Copies a text of a pack. Without memory or with a text that does not fit, the run stops: no pack is dropped in silence. */
static char *copy_text(const char *text, size_t capacity)
{
    char *copy = strlen(text) < capacity ? strdup(text) : nullptr;
    if (!copy) {
        (void)fprintf(stderr, "audio: the pack text %s cannot be kept\n", text);
        abort();
    }
    return copy;
}

/** Copies an id of a pack. */
static char *copy_id(const char *id)
{
    return copy_text(id, S_CUE_PACK_ID);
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
        S_PackSong *songs = copy_room(list[i].song_count + 1, sizeof *songs);
        for (size_t j = 0; j < list[i].song_count; j++) {
            songs[j] = list[i].songs[j];
            songs[j].arena = copy_id(list[i].songs[j].arena);
            songs[j].path = copy_text(list[i].songs[j].path, S_PACK_SONG_PATH);
        }
        packs[i] = (S_PackSource){copy_id(list[i].id), owners, list[i].owner_count, songs, list[i].song_count};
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
        char path[sizeof "data//cues.json" + S_CUE_PACK_ID];
        Com_Text(path, sizeof path, "data/%s/cues.json", packs[i].id);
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
            Com_Text(line, sizeof line, "audio: %s: %s", path, why[0] ? why : motech_status_name(rc));
            S_HostLog(events.host, MOTECH_LOG_ERROR, line);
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

/** Tells whether a row is one of the cue of an owner. */
static bool row_of_cue(const S_PackRow *row, const char *pack, S_CueOwner kind, const char *owner, const char *cue)
{
    if (row->kind != kind || strcmp(row->name, cue) != 0)
        return false;
    return strcmp(row->owner, owner) == 0 && strcmp(row->pack, pack) == 0;
}

/** Logs a cue that was asked for and that no declared owner or known name covers. */
static void report_no_cue(const char *pack, S_CueOwner kind, const char *owner, const char *cue)
{
    if (declared(pack, kind, owner) && S_PackCueNamed(kind, cue))
        return;
    char line[256];
    Com_Text(line, sizeof line, "audio: pack %s has no owner %s with a cue %s", pack, owner, cue);
    S_HostLog(events.host, MOTECH_LOG_ERROR, line);
}

uint32_t S_PackCue(const char *pack, S_CueOwner kind, const char *owner, const char *cue)
{
    const bool named = pack && owner && cue;
    if (!named || ensure_packs() != MOTECH_OK)
        return 0;
    S_PackRow *first = nullptr;
    uint32_t matches = 0;
    uint32_t chosen = 0;
    /* count the rows of the cue, then walk to the one the rule picks */
    for (size_t i = 0; i < events.pack_table.count; i++) {
        S_PackRow *row = &events.pack_table.rows[i];
        if (row_of_cue(row, pack, kind, owner, cue)) {
            first = first ? first : row;
            matches++;
        }
    }
    if (!first) {
        report_no_cue(pack, kind, owner, cue);
        return 0;
    }
    uint32_t skip = (first->cycle ? first->turn++ : motech_rng_next_u32(&events.swing)) % matches;
    for (const S_PackRow *row = first; !chosen; row++) {
        if (row_of_cue(row, pack, kind, owner, cue) && skip-- == 0)
            chosen = row->cue.id;
    }
    return chosen;
}

bool S_PackQuipOf(const char *pack, const char *owner, const char *cue, S_PackQuip *out)
{
    const bool named = pack && owner && cue;
    if (!named || !out || ensure_packs() != MOTECH_OK)
        return false;
    for (size_t i = 0; i < events.pack_table.count; i++) {
        const S_PackRow *row = &events.pack_table.rows[i];
        const bool spoken = row->quip.chance > 0.0f && strcmp(row->name, cue) == 0;
        if (spoken && strcmp(row->owner, owner) == 0 && strcmp(row->pack, pack) == 0) {
            *out = row->quip;
            return true;
        }
    }
    return false;
}

uint32_t S_PackTrack(const char *pack, const char *arena, uint32_t draw)
{
    if (!pack || !arena)
        return 0;
    uint32_t number = S_CUE_PACK_FIRST;
    for (size_t i = 0; i < pack_count; number += (uint32_t)packs[i++].song_count) {
        if (strcmp(packs[i].id, pack) != 0)
            continue;
        uint32_t count = 0;
        for (size_t j = 0; j < packs[i].song_count; j++)
            count += strcmp(packs[i].songs[j].arena, arena) == 0;
        uint32_t skip = count ? draw % count : 0;
        for (size_t j = 0; count && j < packs[i].song_count; j++) {
            if (strcmp(packs[i].songs[j].arena, arena) == 0 && skip-- == 0)
                return number + (uint32_t)j;
        }
        return 0;
    }
    return 0;
}

/**
 * Finds the song of a pack track number.
 *
 * @param track The number.
 * @param pack Receives the id of its pack.
 * @return The song, or null for a number that no pack has.
 */
static const S_PackSong *pack_song(uint32_t track, const char **pack)
{
    size_t at = track - S_CUE_PACK_FIRST;
    for (size_t i = 0; i < pack_count; at -= packs[i++].song_count) {
        if (at < packs[i].song_count) {
            *pack = packs[i].id;
            return &packs[i].songs[at];
        }
    }
    return nullptr;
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
        Com_Text(line, sizeof line, "audio: %s: %s", CUES_PATH, motech_status_name(rc));
        S_HostLog(events.host, MOTECH_LOG_ERROR, line);
        return rc;
    }
    char why[200];
    rc = S_CuesParse(data, size, &events.table, why, sizeof why);
    events.host->pack_free(events.host, data);
    if (rc != MOTECH_OK) {
        Com_Text(line, sizeof line, "audio: %s: %s", CUES_PATH, why);
        S_HostLog(events.host, MOTECH_LOG_ERROR, line);
        return rc;
    }
    events.loaded = true;
    return MOTECH_OK;
}

/**
 * Takes a vector of the game world to the world of the picture. The camera draws the game world mirrored in X, and MoTech
 * takes forward cross up for the right side, which is the right side of the picture in the mirrored world only.
 *
 * @param v A place or a direction of the game world.
 * @return The same place or direction as the picture shows it.
 */
static MoTechVec3 as_drawn(MoTechVec3 v)
{
    return (MoTechVec3){-v.x, v.y, v.z};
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
    const bool seated = player >= 0 && player < events.seat_count;
    if (!seated || !position || !forward) {
        S_HostLog(events.host, MOTECH_LOG_ERROR, "audio: S_ListenerSet got a bad player or a null vector");
        return;
    }
    for (size_t i = 0; i < 3; i++) {
        if (!isfinite(position[i]) || !isfinite(forward[i])) {
            S_HostLog(events.host, MOTECH_LOG_ERROR, "audio: S_ListenerSet got a vector that is not finite");
            return;
        }
    }
    /* a sound pans by heading alone, so the listener is level however the camera tilts */
    const float level = hypotf(forward[0], forward[2]);
    if (!(level >= HEADING_MIN)) {
        S_HostLog(events.host, MOTECH_LOG_ERROR, "audio: S_ListenerSet got a forward with no heading");
        return;
    }
    const MoTechSpatialListener ears = {.position = as_drawn((MoTechVec3){position[0], position[1], position[2]}),
                                        .forward = as_drawn((MoTechVec3){forward[0] / level, 0.0f, forward[2] / level}),
                                        .up = {0.0f, 1.0f, 0.0f}};
    if (motech_spatial_seat_set(events.seats, (uint32_t)player, &ears) != MOTECH_OK)
        S_HostLog(events.host, MOTECH_LOG_ERROR, "audio: S_ListenerSet got a forward too long to turn into a heading");
}

void S_ListenerBody(int player, intptr_t body)
{
    if (player < 0 || player >= events.seat_count) {
        S_HostLog(events.host, MOTECH_LOG_ERROR, "audio: S_ListenerBody got a bad player");
        return;
    }
    events.bodies[player] = body;
}

/**
 * Drops every listener. A positioned sound has no one to hear it until S_ListenerSet names a seat again.
 */
void S_ListenersClear(void)
{
    motech_spatial_seats_clear(events.seats);
    for (int seat = 0; seat < events.seat_count; seat++)
        events.bodies[seat] = 0;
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
    const float span = (float)(abs(cue->swing_base - cue->swing_reach));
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
    if (!source)
        return false;
    const bool gained = isfinite(source->gain) && source->gain >= 0.0f;
    const bool pitched = isfinite(source->pitch) && source->pitch > 0.0f;
    if (!gained || !pitched)
        return false;
    if (!source->spatial)
        return true;
    const bool heard = source->player >= S_EVENT_NEAREST && source->player < events.seat_count;
    const bool placed = isfinite(source->position[0]) && isfinite(source->position[1]) && isfinite(source->position[2]);
    return heard && placed;
}

int S_EventPlace(const MoTechSpatialListener *listeners, size_t count, const float position[3], float volume,
                 S_CueFalloff falloff, float *gain, float *pan)
{
    /* The cartridge takes each kind's power of the closeness and stretches its range. MoTech takes the square of the
     * distance over the range, so the stretch is applied by its root. */
    static const struct {
        float stretch;
        float power;
    } fades[] = {
        [S_FALLOFF_STEEP] = {1.0f, 8.0f},
        [S_FALLOFF_SQUARE] = {1.11803398875f, 2.0f},
        [S_FALLOFF_PLAIN] = {1.22474487139f, 1.0f},
    };
    if (!position || !gain || !pan)
        return MOTECH_ERR_INVALID;
    MoTechSpatialEmitter emitter = {.position = {position[0], position[1], position[2]},
                                    .radius = BODY_RADIUS,
                                    .gain = volume,
                                    .curve = MOTECH_SPATIAL_CURVE_NONE};
    if (falloff < S_FALLOFF_NONE) {
        emitter.curve = MOTECH_SPATIAL_CURVE_RANGE;
        emitter.distance = S_EVENT_RANGE * fades[falloff].stretch;
        emitter.power = fades[falloff].power;
    }
    const MoTechSpatialScene scene = {.listeners = listeners, .count = count};
    MoTechSpatialPlacement placed;
    const int rc = motech_spatial_place(&scene, &emitter, &placed);
    if (rc != MOTECH_OK)
        return rc;
    const float heard = falloff > S_FALLOFF_NONE ? 0.0f : placed.attenuation;
    *gain = fmaxf(placed.left, placed.right) * heard * heard;
    *pan = placed.pan;
    return MOTECH_OK;
}

/**
 * Finds who hears a positioned sound.
 *
 * @param player The seat, or S_EVENT_NEAREST for all of them.
 * @param count Receives how many listeners there are, 0 when no one hears it.
 * @return The first of them.
 */
static const MoTechSpatialListener *hearing(int player, size_t *count)
{
    const MoTechSpatialListener *listeners = motech_spatial_seats_listeners(events.seats);
    const uint32_t *seats = motech_spatial_seats_indices(events.seats);
    const size_t seated = motech_spatial_seats_count(events.seats);
    *count = seated;
    if (player == S_EVENT_NEAREST)
        return listeners;
    size_t at = 0;
    while (at < seated && seats[at] != (uint32_t)player)
        at++;
    *count = at < seated;
    return *count ? &listeners[at] : nullptr;
}

/**
 * Tells whether one of the listeners who hear a sound listens from the body that makes it.
 *
 * @param ears The first of them, as hearing gave it.
 * @param count How many.
 * @param body The body, 0 for a sound of the world.
 * @return True for a sound a listener makes itself.
 */
static bool own_sound(const MoTechSpatialListener *ears, size_t count, intptr_t body)
{
    const size_t first = (size_t)(ears - motech_spatial_seats_listeners(events.seats));
    const uint32_t *seats = motech_spatial_seats_indices(events.seats);
    for (size_t i = 0; body != 0 && i < count; i++) {
        if (events.bodies[seats[first + i]] == body)
            return true;
    }
    return false;
}

/**
 * Computes the voice gain and pan of a source. A sound with no place, and a sound a listener makes itself, is heard dead
 * ahead. The source is kept in the game world and goes to MoTech as the picture shows it.
 *
 * @param source A valid source.
 * @param base The gain of the cue.
 * @param falloff The falloff of the cue.
 * @param gain Receives the voice gain.
 * @param pan Receives the mixer pan.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT for a positioned sound with no listener set, or the refusal of S_EventPlace.
 */
static int resolve(const S_EventSource *source, float base, S_CueFalloff falloff, float *gain, float *pan)
{
    MoTechVec3 place = {0.0f, 0.0f, 0.0f};
    static const MoTechSpatialListener ahead = {.forward = {0.0f, 0.0f, 1.0f}, .up = {0.0f, 1.0f, 0.0f}};
    const MoTechSpatialListener *ears = &ahead;
    size_t count = 1;
    S_CueFalloff fade = S_FALLOFF_NONE;
    if (source->spatial) {
        size_t seated;
        const MoTechSpatialListener *heard_by = hearing(source->player, &seated);
        if (seated == 0)
            return MOTECH_ERR_CONTRACT;
        if (own_sound(heard_by, seated, source->body)) {
            fade = falloff > S_FALLOFF_NONE ? falloff : S_FALLOFF_NONE; /* a silent cue stays silent */
        } else {
            place = as_drawn((MoTechVec3){source->position[0], source->position[1], source->position[2]});
            fade = falloff;
            ears = heard_by;
            count = seated;
        }
    }
    const float position[3] = {place.x, place.y, place.z};
    float loud;
    const int rc = S_EventPlace(ears, count, position, source->gain, fade, &loud, pan);
    if (rc == MOTECH_OK)
        *gain = base * loud;
    return rc;
}

/**
 * Finds the record of a live voice and frees one of a voice that ended.
 *
 * @param voice The voice id, above 0.
 * @return The record or null, also for a voice whose stop is due.
 */
static VoiceRecord *record_of(int voice)
{
    for (size_t i = 0; i < events.voice_count; i++) {
        VoiceRecord *r = &events.voices[i];
        if (r->id != voice)
            continue;
        if (!S_VoiceActive(r->id)) {
            r->id = 0;
            return nullptr;
        }
        return r->stopping ? nullptr : r;
    }
    return nullptr;
}

/**
 * Finds a record for a new voice: a free one, else that of a voice that ended or gave way.
 *
 * @return The record, null when every record holds a live voice.
 */
static VoiceRecord *record_free(void)
{
    for (size_t i = 0; i < events.voice_count; i++) {
        if (events.voices[i].id == 0)
            return &events.voices[i];
    }
    for (size_t i = 0; i < events.voice_count; i++) {
        if (!S_VoiceActive(events.voices[i].id)) {
            events.voices[i].id = 0;
            return &events.voices[i];
        }
    }
    return nullptr;
}

/** Reads one sound of the preload into the cache and keeps the first failure. */
static void preload_wav(const char *path, int *first)
{
    const int rc = S_CacheLoad(path);
    if (rc == MOTECH_OK)
        return;
    char line[96 + S_CUE_PATH];
    if (!Com_Format(line, sizeof line, "audio: preload of %s failed: %s", path, motech_status_name(rc)))
        S_HostLog(events.host, MOTECH_LOG_ERROR, "audio: the next line is cut short");
    S_HostLog(events.host, MOTECH_LOG_ERROR, line);
    *first = *first == MOTECH_OK ? rc : *first;
}

/** Reads one music bank of the preload and keeps the first failure. */
static void preload_bank(const char *pack, int *first)
{
    const int rc = S_MusicLoad(pack);
    if (rc == MOTECH_OK)
        return;
    char line[96 + S_CUE_PACK_ID];
    const char *owner = pack ? pack : "the game";
    if (!Com_Format(line, sizeof line, "audio: preload of the music bank of %s failed: %s", owner, motech_status_name(rc)))
        S_HostLog(events.host, MOTECH_LOG_ERROR, "audio: the next line is cut short");
    S_HostLog(events.host, MOTECH_LOG_ERROR, line);
    *first = *first == MOTECH_OK ? rc : *first;
}

int S_EventsPreload(void)
{
    int status = ensure_table();
    if (status == MOTECH_OK)
        status = ensure_packs();
    if (status != MOTECH_OK)
        return status;
    for (size_t i = 0; i < events.table.cue_count; i++)
        preload_wav(events.table.cues[i].path, &status);
    for (size_t i = 0; i < events.pack_table.count; i++)
        preload_wav(events.pack_table.rows[i].cue.path, &status);
    if (events.table.track_count)
        preload_bank(nullptr, &status);
    for (size_t i = 0; i < pack_count; i++)
        if (packs[i].song_count)
            preload_bank(packs[i].id, &status);
    return status;
}

/**
 * Gives the class of a cue, which decides its volume cvar and whether a pause holds it.
 *
 * @param source The source.
 * @param cue A cue id that has a row.
 * @return The MoTechAudioClass.
 */
static uint32_t voice_class(const S_EventSource *source, uint32_t cue)
{
    if (source->ui)
        return MOTECH_AUDIO_UI;
    bool voiced = S_CuesVoice(cue);
    if (cue >= S_CUE_PACK_FIRST) {
        const S_PackRow *spoken = &events.pack_table.rows[cue - S_CUE_PACK_FIRST];
        voiced = S_PackCueVoice(spoken->kind, spoken->name);
    }
    return voiced ? MOTECH_AUDIO_VOICE : MOTECH_AUDIO_SFX;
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
        Com_Text(line, sizeof line, "audio: cue %u is not in %s", (unsigned)cue,
                 packed ? "a pack cue table" : CUES_PATH);
        S_HostLog(events.host, MOTECH_LOG_ERROR, line);
        return MOTECH_ERR_NOT_FOUND;
    }
    float gain;
    float pan;
    rc = resolve(source, row->gain, row->falloff, &gain, &pan);
    if (rc != MOTECH_OK)
        return rc;
    const float base_pitch = exp2f(S_EventCents(row, &events.swing) / 1200.0f);
    const uint32_t class = voice_class(source, cue);
    const float pitch = base_pitch * source->pitch;
    const S_VoiceStart start = {.loop_start = row->loop_start,
                                .loop_end = row->loop_end,
                                .pitch = pitch,
                                .priority = row->priority,
                                .release_us = row->release_us,
                                .emitter = {.owner = source->emitter,
                                            .placed = source->spatial,
                                            .position = {source->position[0], source->position[1], source->position[2]}}};
    const int id = S_PlayCue(row->path, class, gain, pan, row->loop, &start);
    if (id < 0) {
        char line[96 + S_CUE_PATH];
        Com_Text(line, sizeof line, "audio: cue %u (%s) did not start: %s", (unsigned)cue, row->path,
                 motech_status_name(id));
        S_HostLog(events.host, MOTECH_LOG_ERROR, line);
        return id;
    }
    /* Looked for after the start, so the record of a voice that just gave way is free. An id of 0 started no voice. */
    VoiceRecord *record = id > 0 ? record_free() : nullptr;
    if (record) {
        *record = (VoiceRecord){.id = id,
                                .base_gain = row->gain,
                                .base_pitch = base_pitch,
                                .pitch = pitch,
                                .release_us = row->release_us,
                                .falloff = row->falloff,
                                .source = *source,
                                .gain = gain,
                                .pan = pan};
    }
    if (voice)
        *voice = (uint32_t)id;
    return MOTECH_OK;
}

/**
 * Posts the stop of a voice and frees its record, unless the ring has no room. Then the record stays and the stop is due.
 *
 * @param record The record of a voice.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int post_stop(VoiceRecord *record)
{
    const float release_us = (float)record->release_us / record->pitch;
    const int rc = S_VoiceStop(record->id, (uint32_t)(fminf(release_us, RELEASE_MOST_US)));
    record->stopping = rc == MOTECH_ERR_FULL;
    if (!record->stopping)
        record->id = 0;
    return rc;
}

/**
 * Stops a voice: it falls to silence over the release time of its cue, which the cartridge divides by the pitch.
 *
 * @param voice The voice handle.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND, or MOTECH_ERR_FULL when S_EventsUpdate posts the stop later.
 */
int S_EventStop(uint32_t voice)
{
    if (voice == 0 || voice > INT32_MAX)
        return MOTECH_ERR_NOT_FOUND;
    VoiceRecord *record = record_of((int)voice);
    return record ? post_stop(record) : MOTECH_ERR_NOT_FOUND;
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
 * Tells whether a gain or a pan moved far enough to post. Silence and the middle are always reached.
 *
 * @param from What the mixer has.
 * @param to The new value.
 * @return True when the mixer must hear of it.
 */
static bool step_heard(float from, float to)
{
    const bool near_enough = fabsf(to - from) < PLACE_STEP;
    const bool ends = to == 0.0f && from != 0.0f;
    return !near_enough || ends;
}

/**
 * Places a voice for the listeners of now and posts the gain and the pan that changed. A value the full ring refuses
 * stays due, so the next call posts it.
 *
 * @param record The record of a live voice.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int place_voice(VoiceRecord *record)
{
    float gain;
    float pan;
    int rc = resolve(&record->source, record->base_gain, record->falloff, &gain, &pan);
    if (rc == MOTECH_OK && step_heard(record->gain, gain)) {
        rc = S_VoiceGain(record->id, gain);
        if (rc == MOTECH_OK)
            record->gain = gain;
    }
    if (rc == MOTECH_OK && step_heard(record->pan, pan)) {
        rc = S_VoicePan(record->id, pan);
        if (rc == MOTECH_OK)
            record->pan = pan;
    }
    return rc;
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
    VoiceRecord *record = record_of((int)voice);
    if (!record)
        return MOTECH_ERR_NOT_FOUND;
    const float asked = record->source.pitch;
    record->source = *source;
    int set = place_voice(record);
    if (set == MOTECH_OK && source->pitch != asked) {
        const float pitch = record->base_pitch * source->pitch;
        set = S_VoicePitch((int)voice, pitch);
        if (set == MOTECH_OK)
            record->pitch = pitch;
    }
    if (set != MOTECH_OK)
        record->source.pitch = asked; /* the mixer still plays the old one */
    return set;
}

void S_EventsTrackLost(bool stop_due)
{
    events.have_track = false;
    events.due = (DueMusic){.kind = stop_due ? DUE_STOP : DUE_NOTHING};
}

bool S_MusicOver(void)
{
    return events.have_track && events.due.kind == DUE_NOTHING && !S_MusicLives();
}

/**
 * Fades out the numbered track in force and forgets it.
 *
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MusicEnd(void)
{
    if (!events.have_track && events.due.kind == DUE_STOP)
        return MOTECH_OK; /* the stop that is due ends the song */
    events.due = (DueMusic){0};
    if (!events.have_track)
        return MOTECH_OK;
    const int faded = S_MusicFade(0.0f, events.track_fade_ms);
    if (faded == MOTECH_ERR_FULL) {
        events.due.kind = DUE_END; /* the track is in force until its fade is posted */
        return faded;
    }
    events.have_track = false;
    return faded == MOTECH_ERR_NOT_FOUND ? MOTECH_OK : faded; /* a track that ended needs no fade */
}

/**
 * Notes a track that has no row.
 *
 * @param track The track id.
 * @param where The table that lacks it.
 * @return MOTECH_ERR_NOT_FOUND.
 */
static int track_missing(uint32_t track, const char *where)
{
    char line[96];
    Com_Text(line, sizeof line, "audio: track %u is not in %s", (unsigned)track, where);
    S_HostLog(events.host, MOTECH_LOG_ERROR, line);
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Starts a music track, or gives the one in force a new gain.
 *
 * @param track The track id.
 * @param gain The gain factor, 0 to 1.
 * @param loop True to loop.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int start_track(uint32_t track, float gain, bool loop)
{
    if (events.have_track && events.track == track) {
        const int faded = S_MusicFade(gain, 0);
        if (faded != MOTECH_ERR_NOT_FOUND)
            return faded;
        if (gain == 0.0f)
            return MOTECH_OK; /* it is over and stays silent */
    }
    int rc;
    uint32_t fade_ms;
    /* the last track may still be fading after S_MusicEnd: its fade is waited for too, and the mixer skips a silent one */
    if (track >= S_CUE_PACK_FIRST) {
        const char *pack = nullptr;
        const S_PackSong *song = pack_song(track, &pack);
        if (!song)
            return track_missing(track, "a pack");
        fade_ms = song->fade_ms;
        rc = S_PackMusicPlay(pack, song->path, song->gain, loop, events.track_fade_ms);
    } else {
        rc = ensure_table();
        if (rc != MOTECH_OK)
            return rc;
        const S_Cue *row = S_CuesTrack(&events.table, track);
        if (!row)
            return track_missing(track, CUES_PATH);
        fade_ms = row->fade_ms;
        rc = S_MusicPlay(row->path, row->gain, loop || row->loop, events.track_fade_ms);
    }
    if (rc != MOTECH_OK)
        return rc;
    events.have_track = true;
    events.track = track;
    events.track_fade_ms = fade_ms;
    return gain == 1.0f ? MOTECH_OK : S_MusicFade(gain, 0);
}

/**
 * Starts a music track.
 *
 * @param track The track id.
 * @param gain The gain factor.
 * @param loop True to loop.
 * @return MOTECH_OK or a negative MoTechStatus. After MOTECH_ERR_FULL S_EventsUpdate starts it.
 */
int S_MusicTrack(uint32_t track, float gain, bool loop)
{
    if (!isfinite(gain) || gain < 0.0f || gain > 1.0f)
        return MOTECH_ERR_INVALID;
    const int rc = start_track(track, gain, loop);
    if (rc == MOTECH_ERR_FULL)
        events.due = (DueMusic){.kind = DUE_TRACK, .loop = loop, .track = track, .gain = gain};
    else if (rc == MOTECH_OK)
        events.due = (DueMusic){0};
    return rc;
}

/**
 * Makes the music change that is due.
 *
 * @param due The change.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int make_due(const DueMusic *due)
{
    switch (due->kind) {
    case DUE_TRACK:
        return S_MusicTrack(due->track, due->gain, due->loop);
    case DUE_END:
        return S_MusicEnd();
    case DUE_STOP:
        return S_MusicStop();
    case DUE_NOTHING:
        break;
    }
    return MOTECH_OK;
}

/**
 * Asks again for the music change that found no room. One that fails for another reason now is logged and given up.
 */
static void retry_music(void)
{
    const DueMusic due = events.due;
    const int rc = make_due(&due);
    if (rc == MOTECH_OK || rc == MOTECH_ERR_FULL)
        return;
    events.due = (DueMusic){0};
    const char *failed = due.kind == DUE_TRACK ? "start" : "end";
    char line[96];
    if (Com_Format(line, sizeof line, "audio: track %u did not %s: %s", (unsigned)due.track, failed, motech_status_name(rc)))
        S_HostLog(events.host, MOTECH_LOG_ERROR, line);
}

/**
 * Brings one voice up to date: it posts a stop that is due, else places a positioned voice again.
 *
 * @param record The record of a voice.
 */
static void update_voice(VoiceRecord *record)
{
    if (!S_VoiceActive(record->id))
        record->id = 0;
    else if (record->stopping)
        (void)post_stop(record); /* still refused, it stays due */
    else if (record->source.spatial)
        (void)place_voice(record); /* a voice whose listener is gone keeps its place, and a full ring is tried again */
}

/**
 * Places every live positioned voice again and posts the stops and the music change that found no room.
 */
void S_EventsUpdate(void)
{
    for (size_t i = 0; i < events.voice_count; i++) {
        if (events.voices[i].id != 0)
            update_voice(&events.voices[i]);
    }
    retry_music();
}
