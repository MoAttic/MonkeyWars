/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The cue and track table read from data/audio/cues.json of the imported pack.
 */
#ifndef S_CUES_H
#define S_CUES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

constexpr size_t S_CUE_PATH = 128;
/** The room for the id of a pack or of an owner of its cues. */
constexpr size_t S_CUE_PACK_ID = 65;
/** The first number of a pack cue and of a pack track. The cues and tracks of the cartridge stand below it. */
constexpr uint32_t S_CUE_PACK_FIRST = 0x10000;
/** The longest release time of a cue, in microseconds. */
constexpr uint32_t S_CUE_RELEASE_MOST_US = 10'000'000;

/** How a positioned sound fades with distance, the kinds of the cartridge's sound records. */
typedef enum S_CueFalloff : uint8_t {
    S_FALLOFF_STEEP = 0, /* the eighth power of the closeness */
    S_FALLOFF_SQUARE,    /* its square, heard a quarter further */
    S_FALLOFF_PLAIN,     /* the closeness itself, heard half further */
    S_FALLOFF_NONE,      /* the same everywhere */
    S_FALLOFF_SILENT,    /* never heard as a positioned sound */
    S_FALLOFF_COUNT
} S_CueFalloff;

/**
 * One sound cue or music track row.
 * @invariant id is unique inside its array, path is non empty and gain is finite and not negative. loop_start is under
 * loop_end when a cue loops.
 */
typedef struct S_Cue {
    uint32_t id;
    char path[S_CUE_PATH];
    float gain;
    bool loop;
    uint32_t loop_start, loop_end;    /* cues: the frames a loop repeats */
    int32_t cents;                    /* cues: the pitch, 0 the recorded one */
    int32_t swing_base, swing_reach;  /* cues: the cents each start adds at random, see S_EventCents */
    S_CueFalloff falloff;             /* cues */
    uint32_t release_us;              /* cartridge cues: how long a stopped voice falls at pitch 1, 0 for a pack cue */
    uint8_t priority;                 /* cartridge cues: a higher one is stolen later. 0, the lowest, for a pack cue */
    uint32_t fade_ms;                 /* tracks: how long the song fades out when another one follows */
} S_Cue;

/**
 * The parsed table. Both arrays are sorted by id.
 */
typedef struct S_CueTable {
    S_Cue *cues;
    size_t cue_count;
    S_Cue *tracks;
    size_t track_count;
} S_CueTable;

/**
 * Parses the text of data/audio/cues.json. Every field is required and every error is fatal to the parse.
 * @param json The document bytes.
 * @param length The byte count.
 * @param out Receives the table, zeroed on failure.
 * @param why Receives the first problem as text, may be null.
 * @param capacity The size of why.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a null argument, MOTECH_ERR_FORMAT for bad JSON, a missing field,
 * a wrong type, a duplicate id or a path that does not fit, or MOTECH_ERR_NOMEM.
 */
int S_CuesParse(const char *json, size_t length, S_CueTable *out, char *why, size_t capacity);

/**
 * Finds a sound cue.
 * @param table The table.
 * @param id The cue id.
 * @return The row, or null when the id is unknown.
 */
const S_Cue *S_CuesCue(const S_CueTable *table, uint32_t id);

/**
 * Tells whether the game asks for a sound id that no cartridge has. A match reads the ids 1, 416,
 * 1610 and 1622 from its data and asks for them in combat, the flight of the Cerebral Bore asks for
 * 1840, the options slider and a held weapon ask for 1120, a weapon's charge asks for 1930, and
 * gameplay capture reported 0 and 1032. The random power pickup asks for 350 to 358 and 360 to 362.
 * Particle effects ask for 420, 454, 513, 552, 905, 2524, 2960 and 2995, model animations ask for
 * 810 and 2510, a weapon's trigger release asks for 2622 and a thrown Sentry Turret for 3130. The
 * sound bank of every edition holds the same ids and none of these, nor 359 inside the pickup's
 * block, so the cartridge starts nothing for them. The importer never writes a row for one, and a pack may add one.
 * @param id The cue id.
 * @return True for an id whose missing row is no fault of the pack.
 */
bool S_CuesAbsent(uint32_t id);

/**
 * Tells whether a sound id is a character's voice line, which s_voicevolume scales. The cartridge gives each character a
 * block of a hundred ids from 5000 on: the game adds the character's block to 5005 for a cry of pain and to 5015 for the
 * death cry, and asks for the 6305, 6405 and 6505 calls of the frag tag skins.
 * @param id The cue id.
 * @return True for an id of the voice blocks, 5000 to 6999. A pack cue is judged by S_PackCueVoice.
 */
bool S_CuesVoice(uint32_t id);

/**
 * Finds a music track.
 * @param table The table.
 * @param id The track id.
 * @return The row, or null when the id is unknown.
 */
const S_Cue *S_CuesTrack(const S_CueTable *table, uint32_t id);

/**
 * Releases a table and zeros it.
 * @param table The table, may be null.
 */
void S_CuesFree(S_CueTable *table);

struct Com_Json;

/**
 * Reads the path, gain and loop flag of a row.
 * @param row The row object.
 * @param out Receives the three members.
 * @return Null, or the name of the first member that is missing or out of range.
 */
const char *S_CuesReadSound(const struct Com_Json *row, S_Cue *out);

/**
 * Reads the loop points, pitch and falloff of a sound cue, after S_CuesReadSound.
 * @param row The row object.
 * @param out Receives the members.
 * @return Null, or the name of the first member that is missing or out of range.
 */
const char *S_CuesReadCue(const struct Com_Json *row, S_Cue *out);

/** Who a pack cue belongs to. */
typedef enum S_CueOwner : uint8_t { S_OWNER_CHARACTER, S_OWNER_LEVEL, S_OWNER_PICKUP, S_OWNER_WEAPON } S_CueOwner;

/** One character, arena or weapon that pack.json names, or one look of a pickup that pickups.json names. */
typedef struct S_PackOwner {
    S_CueOwner kind;
    const char *id;
    bool hidden; /* it is left out of the game, so what the table says about it is read over */
} S_PackOwner;

/** One music track of an arena. Its instruments are data/<pack>/music.bin, in the form of data/music/bank.bin. */
typedef struct S_PackSong {
    const char *arena; /* the id of the arena */
    const char *path;  /* the MIDI file */
    float gain;        /* 0 to 1 */
    uint32_t fade_ms;  /* how long the song fades out when another one follows */
} S_PackSong;

/** One pack, the owners its cue table must cover and the music of its arenas. */
typedef struct S_PackSource {
    const char *id;
    const S_PackOwner *owners;
    size_t owner_count;
    const S_PackSong *songs;
    size_t song_count;
} S_PackSource;

/** Tells whether the pack holds a file. */
typedef bool (*S_PackHasFn)(void *user, const char *path);

/** How often a character speaks, which the owner entry of the cue table holds. It governs the cues quip and enemy_spot. */
typedef struct S_PackQuip {
    float chance;   /* over 0 to 1, the share of the occasions that it speaks at */
    float cooldown; /* seconds from one line to the next, 0 to 3600 */
} S_PackQuip;

/** One row of a pack cue table. cue.id is S_CUE_PACK_FIRST plus the index of the row. */
typedef struct S_PackRow {
    S_Cue cue;
    char pack[S_CUE_PACK_ID], owner[S_CUE_PACK_ID];
    S_CueOwner kind;
    const char *name; /* the cue name, static */
    bool cycle;       /* the pick rule: in turn, else at random */
    uint32_t turn;    /* counted on the first row of an owner and cue */
    S_PackQuip quip;  /* of the owner, on a row of the cues quip and enemy_spot */
} S_PackRow;

/** The rows of every pack table read so far. */
typedef struct S_PackTable {
    S_PackRow *rows;
    size_t count;
} S_PackTable;

/**
 * Checks one cues.json against the owners that pack.json names and drops the rows.
 * @param json The document bytes.
 * @param size The byte count.
 * @param pack The pack and its owners.
 * @param has Tells whether a WAV is there.
 * @param user Passed to has.
 * @param why Receives the file and the reason as one line, may be null.
 * @param capacity The size of why.
 * @param fault Receives the place of the one owner a refusal is about, -1 when it is about the table as a whole.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a null argument, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
int S_PackCuesCheck(const char *json, size_t size, const S_PackSource *pack, S_PackHasFn has, void *user, char *why,
                    size_t capacity, int *fault);

/**
 * Checks one cues.json and appends its rows in file order.
 * @param has As for S_PackCuesCheck, or null when the files were checked at the mount.
 * @param table The table, unchanged on failure.
 * @return The codes of S_PackCuesCheck.
 */
int S_PackCuesAdd(const char *json, size_t size, const S_PackSource *pack, S_PackHasFn has, void *user, S_PackTable *table,
                  char *why, size_t capacity);

/**
 * Tells whether owners of a kind have a cue of this name.
 * @param kind The owner kind.
 * @param name The cue name.
 * @return True for a name of the list.
 */
bool S_PackCueNamed(S_CueOwner kind, const char *name);

/**
 * Tells whether a pack cue is a character's voice line, which s_voicevolume scales: the cries of pain and death and the line at
 * the sight of an enemy.
 * @param kind The owner kind.
 * @param name The cue name.
 * @return True for pain, death or enemy_spot of a character.
 */
bool S_PackCueVoice(S_CueOwner kind, const char *name);

/**
 * Releases the rows and zeros the table.
 * @param table The table.
 */
void S_PackCuesFree(S_PackTable *table);

#endif
