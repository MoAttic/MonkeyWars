/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The byte writers, the open and close of a pack arena and the sections that are not zones, actors
 * or nav graph. */
#include "level/level_build.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <motech/status.h>

#include "assets/pack_overlay.h"
#include "level/level_draw.h"
#include "level/level_mesh.h"
#include "level/level_nav.h"
#include "level/level_things.h"
#include "level/level_zone.h"

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "the level sections are little endian");

struct Level {
    const Pack_Arena *arena;
    Pack_ArenaFile file;
    R_Rig rig;
    LevelMesh *mesh;
    MoTechNavMesh *nav;
    LevelBytes sections[LEVEL_PARTS];
};

static const Level *s_in_play;

/**
 * Makes room for size more bytes.
 * @param out The buffer.
 * @param size The bytes to come.
 * @return False once memory ran out.
 */
static bool reserve(LevelBytes *out, size_t size) {
    if (out->failed || size > SIZE_MAX / 2 - out->size) {
        out->failed = true;
        return false;
    }
    if (out->size + size <= out->capacity)
        return true;
    size_t capacity = out->capacity ? out->capacity : 64;
    while (capacity < out->size + size)
        capacity *= 2;
    uint8_t *data = realloc(out->data, capacity);
    if (!data) {
        out->failed = true;
        return false;
    }
    out->data = data;
    out->capacity = capacity;
    return true;
}

/**
 * Appends bytes, or zeros for a null source. See level_build.h.
 * @param out The buffer.
 * @param bytes The bytes or null.
 * @param size Their count.
 */
void Level_Put(LevelBytes *out, const void *bytes, size_t size) {
    if (size == 0 || !reserve(out, size))
        return;
    if (bytes)
        memcpy(out->data + out->size, bytes, size);
    else
        memset(out->data + out->size, 0, size);
    out->size += size;
}

/**
 * Appends one little endian word.
 * @param out The buffer.
 * @param value The word.
 */
static void put_u32(LevelBytes *out, uint32_t value) {
    Level_Put(out, &value, sizeof value);
}

/**
 * Writes a leaf. See level_build.h.
 * @param out The buffer.
 * @param rows The rows.
 * @param row_size Bytes of one row.
 * @param count Number of rows.
 * @param planes True to store byte planes.
 */
void Level_Leaf(LevelBytes *out, const void *rows, uint32_t row_size, uint32_t count, bool planes) {
    put_u32(out, row_size);
    put_u32(out, count);
    const size_t size = (size_t)row_size * count;
    if (!planes) {
        Level_Put(out, rows, size);
        return;
    }
    if (size == 0 || !reserve(out, size))
        return;
    const uint8_t *from = rows;
    for (size_t byte = 0; byte < row_size; ++byte)
        for (size_t row = 0; row < count; ++row)
            out->data[out->size++] = from[row * row_size + byte];
}

/**
 * Rounds a size up to 8 bytes.
 * @param size The size.
 * @return The rounded size.
 */
static size_t align8(size_t size) {
    return (size + 7) & ~(size_t)7;
}

/**
 * Writes a directory. See level_build.h.
 * @param out The buffer.
 * @param children The children.
 * @param count Their number.
 */
void Level_Directory(LevelBytes *out, const LevelBytes *children, uint32_t count) {
    const size_t head = 4 * ((size_t)count + 2);
    size_t at = align8(head);
    put_u32(out, count);
    for (uint32_t i = 0; i < count; ++i) {
        put_u32(out, (uint32_t)at);
        at += align8(children[i].size);
        out->failed = out->failed || children[i].failed;
    }
    put_u32(out, (uint32_t)at);
    Level_Put(out, nullptr, align8(head) - head);
    for (uint32_t i = 0; i < count; ++i) {
        Level_Put(out, children[i].data, children[i].size);
        Level_Put(out, nullptr, align8(children[i].size) - children[i].size);
    }
}

/**
 * Frees a buffer and zeros it.
 * @param bytes The buffer.
 */
void Level_BytesFree(LevelBytes *bytes) {
    free(bytes->data);
    *bytes = (LevelBytes){0};
}

/**
 * Writes a directory of leaves that hold no row, one for each row size.
 * @param out The buffer.
 * @param row_sizes Bytes of one row of each leaf.
 * @param count Number of leaves, at most 8.
 */
static void put_empty_leaves(LevelBytes *out, const uint32_t *row_sizes, uint32_t count) {
    LevelBytes leaves[8] = {0};
    for (uint32_t i = 0; i < count; ++i)
        Level_Leaf(&leaves[i], nullptr, row_sizes[i], 0, false);
    Level_Directory(out, leaves, count);
    for (uint32_t i = 0; i < count; ++i)
        Level_BytesFree(&leaves[i]);
}

/**
 * A colour channel of the level record from a channel of the rig.
 * @param value 1 is full.
 * @return The channel, 0 to 255.
 */
static uint8_t channel(float value) {
    return (uint8_t)lroundf(fminf(fmaxf(value, 0.0f), 1.0f) * 255.0f);
}

/**
 * Writes section 0 from the authentic rig: its ambient colour and its first directional light. The
 * game's direction points at the light, the rig states the way the light travels. A rig with no
 * directional light has a black one.
 * @param out The section.
 * @param rig The authentic rig.
 */
static void put_info(LevelBytes *out, const R_Rig *rig) {
    uint8_t record[24] = {0};
    const float grid_distance = 25.6f; /* the value of the cartridge arenas */
    memcpy(record, &grid_distance, sizeof grid_distance);
    memset(record + 4, 0xFF, 6);
    record[0x10] = 0x04; /* the level has distance fog */
    record[0x12] = 127;  /* straight up, for the black light */
    for (uint32_t i = 0; i < rig->light_count; ++i) {
        const R_RigLight *light = &rig->lights[i];
        if (light->type != R_RIG_DIRECTIONAL)
            continue;
        /* Against the way the light travels, and x over for the mirror. */
        const float toward[3] = {light->direction[0], -light->direction[1], -light->direction[2]};
        for (int k = 0; k < 3; ++k) {
            record[0x0A + k] = channel(light->color[k] * light->intensity);
            record[0x11 + k] = (uint8_t)(int8_t)lroundf(toward[k] * 127.0f);
        }
        break;
    }
    for (int k = 0; k < 3; ++k)
        record[0x0D + k] = channel(rig->ambient[k]);
    Level_Put(out, record, sizeof record);
}

/**
 * Mirrors the rig of a pack arena. See level_build.h.
 * @param id Level id.
 * @param rig The rig.
 */
void Level_MirrorRig(uint32_t id, R_Rig *rig) {
    for (uint32_t i = 0; id >= PACK_LEVEL_FIRST && i < rig->light_count; ++i) {
        rig->lights[i].position[0] = -rig->lights[i].position[0];
        rig->lights[i].direction[0] = -rig->lights[i].direction[0];
    }
}

/**
 * Writes section 4: one cell over the bounds of the arena.
 * @param out The section.
 * @param source The arena.
 */
static void put_grid(LevelBytes *out, const LevelSource *source) {
    float low[3], high[3];
    Level_BoxToUnits(source->low, source->high, low, high);
    const float edges[4] = {low[0], high[0], low[2], high[2]};
    const struct {
        float min_x, min_z, max_x, max_z;
        int32_t occupied;
    } cell = {low[0], low[2], high[0], high[2], 0};
    static_assert(sizeof cell == 20, "grid cell row");
    LevelBytes children[5] = {0};
    for (int i = 0; i < 4; ++i)
        Level_Leaf(&children[i], &edges[i], sizeof edges[i], 1, false);
    Level_Leaf(&children[4], &cell, sizeof cell, 1, false);
    Level_Directory(out, children, 5);
    for (int i = 0; i < 5; ++i)
        Level_BytesFree(&children[i]);
}

/**
 * Writes the sections that hold nothing of the arena but its title and light.
 * @param level The arena.
 * @param source The arena as the builders read it.
 * @param authentic The authentic rig.
 */
static void put_sections(Level *level, const LevelSource *source, const R_Rig *authentic) {
    LevelBytes *sections = level->sections;
    put_info(&sections[LEVEL_INFO], authentic);
    put_grid(&sections[LEVEL_GRID], source);

    Level_Directory(&sections[LEVEL_PATHS], nullptr, 0);

    /* One cell with one empty prop set: efficient, static and simple instances, light volumes and
     * bit words. */
    static const uint32_t props[] = {28, 52, 32, 76, 4};
    LevelBytes set = {0};
    put_empty_leaves(&set, props, 5);
    Level_Directory(&sections[LEVEL_SCENE], &set, 1);
    Level_BytesFree(&set);

    Level_Leaf(&sections[LEVEL_SKY], nullptr, 44, 0, false);

    static const uint32_t links[] = {4, 20, 4, 20};
    put_empty_leaves(&sections[LEVEL_LINKS], links, 4);

    char title[sizeof level->arena->title] = {0};
    say(title, sizeof title, "%s", level->arena->title);
    Level_Put(&sections[LEVEL_TITLE], title, sizeof title);

    uint32_t zeros[6] = {0};
    LevelBytes header = {0};
    Level_Put(&header, zeros, sizeof zeros);
    Level_Directory(&sections[LEVEL_VISIBILITY], &header, 1);
    Level_BytesFree(&header);
}

/** Formats a text into a buffer of the caller, cut where it does not fit. */
[[gnu::format(printf, 3, 4)]] static void say(char *out, size_t capacity, const char *format, ...);

static void say(char *out, size_t capacity, const char *format, ...) {
    va_list args;
    va_start(args, format);
    if (vsnprintf(out, capacity, format, args) < 0 && capacity)
        out[0] = '\0';
    va_end(args);
}

/**
 * Reads the files of the arena and runs the builders.
 * @param level The arena, with its catalog entry set.
 * @param vfs The mounted pack.
 * @param why Receives the reason of a failure.
 * @param capacity Size of why.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int build(Level *level, MoTechVfs *vfs, char *why, size_t capacity) {
    const char *directory = level->arena->directory;
    int status = Pack_ArenaLoad(vfs, directory, &level->file, why, capacity);
    if (status != MOTECH_OK)
        return status;
    R_Rig authentic;
    status = Pack_OverlayLoad(vfs, level->arena->level, &level->rig);
    if (status == MOTECH_OK)
        status = Pack_OverlayLoadAuthentic(vfs, level->arena->level, &authentic);
    if (status != MOTECH_OK) {
        say(why, capacity, "%s: lights.json and atmosphere.json did not load, status %d",
                       directory, status);
        return status;
    }
    LevelSource source = {
        .vfs = vfs, .arena = level->arena, .file = &level->file, .rig = &level->rig};
    status = LevelThings_Bounds(vfs, directory, source.low, source.high, why, capacity);
    if (status != MOTECH_OK)
        return status;
    status = LevelMesh_Create(&level->file, &level->mesh);
    if (status != MOTECH_OK) {
        say(why, capacity, "%s: the collision mesh did not build, status %d", directory,
                       status);
        return status;
    }
    status = LevelZone_Build(&source, &level->sections[LEVEL_COLLISION], why, capacity);
    if (status == MOTECH_OK)
        status = LevelThings_Build(&source, &level->sections[LEVEL_ACTORS], why, capacity);
    if (status == MOTECH_OK)
        status =
            LevelNav_Build(&source, level->mesh, &level->sections[LEVEL_NAV_POINTS], &level->nav, why, capacity);
    if (status != MOTECH_OK)
        return status;
    put_sections(level, &source, &authentic);
    for (int i = 0; i < LEVEL_PARTS; ++i)
        if (level->sections[i].failed) {
            say(why, capacity, "%s: no memory for section %d", directory, i);
            return MOTECH_ERR_NOMEM;
        }
    return MOTECH_OK;
}

/**
 * Reads and builds a pack arena. See level_build.h.
 * @param vfs The mounted pack.
 * @param id Level id.
 * @param out The arena.
 * @param why Receives the reason of a refusal.
 * @param capacity Size of why.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int Level_Open(MoTechVfs *vfs, uint32_t id, Level **out, char *why, size_t capacity) {
    *out = nullptr;
    const Pack_Arena *arena = Pack_ArenaByLevel(id);
    if (!arena || arena->hidden) {
        say(why, capacity, "level %u: %s", (unsigned)id,
                       arena ? "the arena is hidden, it did not load" : "no pack holds this arena");
        return MOTECH_ERR_NOT_FOUND;
    }
    Level *level = calloc(1, sizeof *level);
    if (!level) {
        say(why, capacity, "%s: no memory for the arena", arena->directory);
        return MOTECH_ERR_NOMEM;
    }
    level->arena = arena;
    const int status = build(level, vfs, why, capacity);
    if (status != MOTECH_OK) {
        Level_Close(level);
        return status;
    }
    *out = level;
    return MOTECH_OK;
}

/**
 * Releases an arena.
 * @param level The arena, or null.
 */
void Level_Close(Level *level) {
    if (!level)
        return;
    if (s_in_play == level)
        s_in_play = nullptr;
    for (int i = 0; i < LEVEL_PARTS; ++i)
        Level_BytesFree(&level->sections[i]);
    motech_nav_destroy(level->nav);
    LevelMesh_Destroy(level->mesh);
    Pack_ArenaFree(&level->file);
    free(level);
}

/**
 * Gives the bytes of a section.
 * @param level The arena.
 * @param section Section number.
 * @return The bytes, or null outside the sections.
 */
const LevelBytes *Level_Section(const Level *level, int section) {
    return section >= 0 && section < LEVEL_PARTS ? &level->sections[section] : nullptr;
}

/**
 * Gives the catalog entry of an arena.
 * @param level The arena.
 * @return The entry.
 */
const Pack_Arena *Level_ArenaOf(const Level *level) {
    return level->arena;
}

/**
 * Gives the solid mesh of an arena.
 * @param level The arena.
 * @return The mesh.
 */
const LevelMesh *Level_Mesh(const Level *level) {
    return level->mesh;
}

/**
 * Gives the navmesh of an arena.
 * @param level The arena.
 * @return The navmesh.
 */
const MoTechNavMesh *Level_Nav(const Level *level) {
    return level->nav;
}

/**
 * Gives the files an arena was built from.
 * @param level The arena.
 * @return The files.
 */
const Pack_ArenaFile *Level_FileOf(const Level *level) {
    return &level->file;
}

/**
 * Gives the pack arena the game runs.
 * @return The arena, or null on a cartridge level.
 */
const Level *Level_InPlay(void) {
    return s_in_play;
}

/**
 * States the pack arena the game runs.
 * @param level The arena, or null.
 */
void Level_SetInPlay(const Level *level) {
    s_in_play = level;
}
