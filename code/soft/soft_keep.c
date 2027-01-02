/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "soft/soft_keep.h"

#include <math.h>
#include <sched.h>
#include <stdlib.h>
#include <string.h>

/** The first room of the table, a power of two. */
enum { FIRST_ROOM = 256 };
/** For how many pictures a triangle stays that is not seen, and how often that is looked at. */
enum { UNSEEN_MOST = 240, SWEEP_EACH = 64 };
/** The same for a tile, when fewer than a quarter of the pool is free, and when none is. */
enum { TILE_UNSEEN = 30, TILE_UNSEEN_FULL = 1, FEW = 4 };
/** The texels of the pool for each pixel of the picture, and its least tiles, since a small picture
 * shows many walls by a few texels each. A page of it takes memory once it is used. */
enum { TEXELS_A_PIXEL = 4, TILES_LEAST = 2048, PAGE = 4096 };
/** The longest side of a level in texels. Its places fit the fixed point of soft_raster.c. */
static constexpr float LEVEL_MOST = 4096.0f;
/** What stands in a tile list for a tile that is not made, and for one that a thread makes now. Any
 * other number is a place in the pool plus MADE. */
enum { MISSING = 0, MAKING = 1, MADE = 2 };

/** Takes eight bytes into a hash. */
static uint64_t stir(uint64_t hash, uint64_t value) {
    static constexpr uint64_t ODD = 0x9E3779B97F4A7C15u;
    const uint64_t mixed = (hash ^ value) * ODD;
    return mixed ^ mixed >> 32u;
}

/** Takes an even count of floats into a hash. */
static uint64_t stir_floats(uint64_t hash, const float *values, size_t count) {
    for (size_t i = 0; i + 1u < count; i += 2u) {
        uint64_t word = 0;
        memcpy(&word, &values[i], sizeof word);
        hash = stir(hash, word);
    }
    return hash;
}

/** Takes an image into a hash, by its place and its serial. */
static uint64_t stir_image(uint64_t hash, const SoftImage *image) {
    return stir(stir(hash, (uint64_t)(uintptr_t)image->level[0].texels), image->serial);
}

uint64_t Soft_KeepBatch(const Paint *paint, const Lighting *lighting) {
    const LitBlock *block = &lighting->block;
    uint64_t hash = stir_image(1u, paint->image);
    hash = stir_image(hash, lighting->normal);
    hash = stir_image(hash, lighting->bake_light);
    hash = stir_image(hash, lighting->bake_visibility);
    hash = stir(hash, (uint64_t)paint->state.sampler.wrap_u << 32u | paint->state.sampler.wrap_v);
    hash = stir(hash, paint->three_point);
    hash = stir_floats(hash, paint->shift, 2);
    hash = stir_floats(hash, block->combiner, 4);
    hash = stir_floats(hash, block->extra, 4);
    hash = stir_floats(hash, block->prim_color, 4);
    hash = stir_floats(hash, block->env_color, 4);
    hash = stir_floats(hash, block->comb[0], 16);
    hash = stir_floats(hash, block->tint, 4);
    /* The rest of both blocks is where the light lists of this picture stand, and light that no
     * wall takes. It changes with every shot and every body. */
    hash = stir_floats(hash, (const float[2]){block->rig_fog[3], block->rig_ground[3]}, 2);
    hash = stir_floats(hash, block->level, 4);
    hash = stir_floats(hash, block->room, 2);
    return stir_floats(hash, block->own_ambient, 4);
}

/** Names a triangle with its light. */
static uint64_t key_of(const KeepAsk *ask) {
    uint64_t hash = ask->batch;
    for (size_t i = 0; i < CORNERS; i++) {
        const Point *at = &ask->corner[i];
        hash = stir_floats(hash, at->lit, LIT_VALUES);
        hash = stir_floats(hash, at->uv, 2);
        hash = stir_floats(hash, at->color, CHANNELS);
    }
    const R_LightSet *set = ask->lighting->set;
    const uint32_t *marks = ask->lighting->marks + ask->face->marks;
    for (size_t word = 0; word < ask->lighting->mark_words; word++)
        for (uint32_t left = marks[word]; left != 0; left &= left - 1u) {
            const size_t light = Soft_MarkedLight(ask->lighting, word, left);
            if (light >= set->rig_count)
                continue; /* a shot, or a lamp that the bake holds */
            /* The place, the light and the way of the row. Its tiles change with every body. */
            hash = stir_floats(hash, set->lights[light].position, 12);
            hash = stir(hash, (uint64_t)(set->channels[light] * 8.0f));
        }
    return hash;
}

/** Lays one side of a level over the coordinates of the corners, with a texel to spare at each end.
 * own is how many texels the texture has for a coordinate of one. A level that is finer is moved by
 * half a texel. Every middle of a texel of the texture then has one of the level, and the mix
 * between them is the same on both. Gives the count of tiles. */
static uint32_t lay_side(KeptLevel *level, const Point *corner, size_t axis, float scale,
                         float own) {
    const float half = fabsf(scale) > fabsf(own) * 1.5f ? 0.5f : 0.0f;
    float low = INFINITY;
    float high = -INFINITY;
    for (size_t i = 0; i < CORNERS; i++) {
        low = fminf(low, corner[i].uv[axis] * scale);
        high = fmaxf(high, corner[i].uv[axis] * scale);
    }
    level->scale[axis] = scale;
    level->origin[axis] = floorf(low + half - 1.0f) - half;
    return (uint32_t)(ceilf(high + 1.0f - level->origin[axis]) / (float)TILE_OWN) + 1u;
}

/** The texels of the finest level for a coordinate of one: twice those of the texture or of its
 * normal map, since light shades between texels too, and fewer over a wall that repeats them often.
 * False for a triangle whose texture has no area. */
static bool finest_scale(const KeepAsk *ask, float scale[2]) {
    const SoftLevel *image = &ask->paint->image->level[0];
    const SoftLevel *map = &ask->lighting->normal->level[0];
    const uint32_t width = image->width > map->width ? image->width : map->width;
    const uint32_t height = image->height > map->height ? image->height : map->height;
    const float side[2] = {(float)width, (float)height};
    float longest = 0.0f;
    for (size_t axis = 0; axis < 2u; axis++) {
        scale[axis] = 2.0f * side[axis] * ask->paint->shift[axis];
        const float *a = ask->corner[0].uv;
        const float *b = ask->corner[1].uv;
        const float *c = ask->corner[2].uv;
        const float low = fminf(a[axis], fminf(b[axis], c[axis]));
        const float high = fmaxf(a[axis], fmaxf(b[axis], c[axis]));
        longest = fmaxf(longest, (high - low) * fabsf(scale[axis]));
    }
    const LitTriangle *face = ask->face;
    const float area = face->turn[0][0] * face->turn[1][1] - face->turn[0][1] * face->turn[1][0];
    if (!isfinite(longest) || !(fabsf(area) > 0.0f))
        return false;
    for (; longest > LEVEL_MOST; longest *= 0.5f)
        for (size_t axis = 0; axis < 2u; axis++)
            scale[axis] *= 0.5f;
    return true;
}

/** Lays the triangle over its texture as if it was seen straight on, in texels of the first level.
 */
static bool lay_triangle(Kept *kept, const KeepAsk *ask) {
    Corner corner[CORNERS] = {0};
    for (size_t i = 0; i < CORNERS; i++) {
        const Point *from = &ask->corner[i];
        corner[i].x = from->uv[0] * kept->level[0].scale[0];
        corner[i].y = from->uv[1] * kept->level[0].scale[1];
        corner[i].value[AT_INVERSE] = 1.0f;
        memcpy(&corner[i].value[AT_U], from->uv, sizeof from->uv);
        memcpy(&corner[i].value[AT_RED], from->color, sizeof from->color);
        memcpy(corner[i].lit, from->lit, sizeof from->lit);
    }
    const Paint both_sides = {.state = {.cull_mode = R_CULL_NONE}};
    kept->face = *ask->face;
    return Soft_SetTriangle(&both_sides,
                            (const Corner *const[CORNERS]){&corner[0], &corner[1], &corner[2]},
                            &kept->laid, &kept->face);
}

/** Gives a triangle that is seen again its levels and an empty list of tiles. */
static bool lay_levels(Kept *kept, const KeepAsk *ask) {
    const SoftLevel *image = &ask->paint->image->level[0];
    const float own[2] = {(float)image->width * ask->paint->shift[0],
                          (float)image->height * ask->paint->shift[1]};
    float scale[2];
    if (!finest_scale(ask, scale))
        return false;
    uint32_t count = 0;
    bool more = true;
    for (kept->levels = 0; more && kept->levels < KEPT_LEVELS; kept->levels++) {
        KeptLevel *level = &kept->level[kept->levels];
        level->columns = lay_side(level, ask->corner, 0, scale[0], own[0]);
        level->rows = lay_side(level, ask->corner, 1, scale[1], own[1]);
        level->first = count;
        count += level->columns * level->rows;
        more = level->columns * level->rows > 1u;
        scale[0] *= 0.5f;
        scale[1] *= 0.5f;
    }
    if (!lay_triangle(kept, ask))
        return false;
    kept->tiles = calloc(count, sizeof *kept->tiles);
    kept->tile_count = kept->tiles != nullptr ? count : 0;
    return kept->tiles != nullptr;
}

/** The slot of a key in the table: its own, or the empty one where it belongs. */
static Kept **slot_of(const SoftKeep *keep, uint64_t key) {
    size_t at = (size_t)key & (keep->room - 1u);
    while (keep->table[at] != nullptr && keep->table[at]->key != key)
        at = (at + 1u) & (keep->room - 1u);
    return &keep->table[at];
}

/** Gives a place back to the pool. No picture is drawn now. */
static void free_tile(SoftKeep *keep, uint32_t place) {
    atomic_store(keep->tiles[place].owner, MISSING);
    keep->tiles[place].owner = nullptr;
    keep->free_tiles[atomic_fetch_add(&keep->free_count, 1)] = place;
}

/** Frees a triangle with its tiles. */
static void free_kept(SoftKeep *keep, Kept *kept) {
    for (uint32_t i = 0; i < kept->tile_count; i++) {
        const uint32_t tile = atomic_load(&kept->tiles[i]);
        if (tile >= MADE)
            free_tile(keep, tile - MADE);
    }
    free(kept->tiles);
    free(kept);
}

/** Moves the triangles that were seen lately into a table of a size, and frees the others. */
static bool move_table(SoftKeep *keep, size_t room, uint32_t unseen_most) {
    Kept **old = keep->table;
    const size_t old_room = keep->room;
    Kept **table = calloc(room, sizeof(Kept *));
    if (table == nullptr)
        return false;
    keep->table = table;
    keep->room = room;
    keep->count = 0;
    for (size_t i = 0; i < old_room; i++) {
        Kept *kept = old[i];
        if (kept == nullptr)
            continue;
        if (keep->frame - kept->seen > unseen_most) {
            free_kept(keep, kept);
            continue;
        }
        *slot_of(keep, kept->key) = kept;
        keep->count++;
    }
    free((void *)old);
    return true;
}

/** Makes the pool for a size of the picture. Without memory there is none, and no wall is kept. */
static void make_pool(SoftKeep *keep, size_t pixels) {
    Soft_KeepFree(keep);
    keep->pixels = pixels;
    const size_t tiles = pixels * TEXELS_A_PIXEL / TILE_TEXELS + TILES_LEAST;
    keep->pool = aligned_alloc(PAGE, tiles * TILE_TEXELS * sizeof *keep->pool);
    keep->tiles = calloc(tiles, sizeof *keep->tiles);
    keep->free_tiles = calloc(tiles, sizeof *keep->free_tiles);
    if (keep->pool == nullptr || keep->tiles == nullptr || keep->free_tiles == nullptr)
        return;
    keep->tile_count = (uint32_t)tiles;
    /* The last one is taken first, so the pool is filled from its start. */
    for (uint32_t i = 0; i < keep->tile_count; i++)
        keep->free_tiles[i] = keep->tile_count - 1u - i;
    atomic_store(&keep->free_count, (int)keep->tile_count);
}

/** Takes the tiles back that were not read for some pictures. */
static void drop_tiles(SoftKeep *keep, uint32_t unseen_most) {
    for (uint32_t i = 0; i < keep->tile_count; i++)
        if (keep->tiles[i].owner != nullptr &&
            keep->frame - atomic_load(&keep->tiles[i].seen) > unseen_most)
            free_tile(keep, i);
}

void Soft_KeepFrame(SoftKeep *keep, size_t pixels) {
    if (pixels != keep->pixels)
        make_pool(keep, pixels);
    keep->frame++;
    const int left = atomic_load(&keep->free_count);
    if (left < (int)keep->tile_count / FEW)
        drop_tiles(keep, left == 0 ? (uint32_t)TILE_UNSEEN_FULL : (uint32_t)TILE_UNSEEN);
    /* Without memory for the new table the old one stays, and the next sweep tries again. */
    if (keep->room > 0 && keep->frame % SWEEP_EACH == 0)
        (void)move_table(keep, keep->room, UNSEEN_MOST);
}

/** Gives the table room for one more. */
static bool fit_table(SoftKeep *keep) {
    if (keep->room == 0)
        return move_table(keep, FIRST_ROOM, UINT32_MAX);
    return (keep->count + 1u) * 2u <= keep->room || move_table(keep, keep->room * 2u, UINT32_MAX);
}

/** Notes a triangle that is seen for the first time. */
static void note_first(SoftKeep *keep, Kept **slot, uint64_t key) {
    Kept *kept = calloc(1, sizeof *kept);
    if (kept == nullptr)
        return;
    kept->key = key;
    kept->seen = keep->frame;
    *slot = kept;
    keep->count++;
}

Kept *Soft_KeepFind(SoftKeep *keep, const KeepAsk *ask) {
    if (keep->tile_count == 0 || !fit_table(keep))
        return nullptr;
    const uint64_t key = key_of(ask);
    Kept **slot = slot_of(keep, key);
    Kept *kept = *slot;
    if (kept == nullptr) {
        note_first(keep, slot, key);
        return nullptr;
    }
    kept->seen = keep->frame;
    if (kept->tiles == nullptr && !lay_levels(kept, ask))
        return nullptr;
    return kept;
}

/** Moves the triangle over its texture so that the first texel of a tile lies at 0. step is how
 * many texels of the first level one of this level has on a side. */
static void lay_tile(Triangle *laid, LitTriangle *face, const KeptLevel *level, uint32_t tile,
                     float step) {
    const uint32_t column = tile % level->columns;
    const uint32_t row = tile / level->columns;
    laid->from.x = laid->from.x / step - level->origin[0] - (float)(column * TILE_OWN);
    laid->from.y = laid->from.y / step - level->origin[1] - (float)(row * TILE_OWN);
    for (size_t i = 0; i < VALUES; i++) {
        laid->across[i] *= step;
        laid->down[i] *= step;
    }
    for (size_t i = 0; i < LIT_VALUES; i++) {
        face->across[i] *= step;
        face->down[i] *= step;
    }
}

/** Lights the texels of a tile: the triangle is drawn over its own texture, with no shadow. */
static void make_tile(const Canvas *canvas, const Triangle *triangle, uint32_t number, uint32_t at,
                      uint32_t *texels) {
    const Kept *kept = triangle->kept;
    Paint paint = *triangle->whole;
    Lighting lighting = canvas->lightings[paint.lighting - 1u];
    lighting.shadows = nullptr;
    lighting.still = true;
    Triangle laid = kept->laid;
    LitTriangle face = kept->face;
    face.marks = canvas->faces[triangle->face].marks;
    face.reached = canvas->faces[triangle->face].reached;
    const KeptLevel *level = &kept->level[at];
    lay_tile(&laid, &face, level, number - level->first, ldexpf(1.0f, (int)at));
    paint.depth_test = paint.depth_write = paint.found = paint.sorted = false;
    paint.fog.on = false;
    paint.lighting = 1;
    const Canvas sheet = {
        .width = TILE_SIDE, .pixels = texels, .lightings = &lighting, .faces = &face};
    for (uint32_t y = 0; y < TILE_SIDE; y++)
        Soft_ShadeRow(&sheet, &paint, &laid, &(Span){.y = y, .end = TILE_SIDE});
}

/** Takes a free place of the pool. */
static int32_t take_place(SoftKeep *keep) {
    const int left = atomic_fetch_sub(&keep->free_count, 1);
    if (left > 0)
        return (int32_t)keep->free_tiles[left - 1];
    (void)atomic_fetch_add(&keep->free_count, 1);
    return NO_TILE;
}

int32_t Soft_KeepTile(const Canvas *canvas, const Triangle *triangle, uint32_t number,
                      uint32_t level) {
    SoftKeep *keep = canvas->keep;
    atomic_uint *tile = &triangle->kept->tiles[number];
    unsigned held = atomic_load_explicit(tile, memory_order_acquire);
    while (held < MADE) {
        if (held == MAKING) { /* another band makes it, and every band shows the same pixels */
            (void)sched_yield();
            held = atomic_load_explicit(tile, memory_order_acquire);
            continue;
        }
        if (!atomic_compare_exchange_strong(tile, &held, MAKING))
            continue;
        const int32_t place = take_place(keep);
        if (place == NO_TILE) {
            atomic_store(tile, MISSING);
            return NO_TILE;
        }
        make_tile(canvas, triangle, number, level, keep->pool + (size_t)place * TILE_TEXELS);
        keep->tiles[place].owner = tile;
        held = (unsigned)place + MADE;
        atomic_store_explicit(tile, held, memory_order_release);
    }
    atomic_store_explicit(&keep->tiles[held - MADE].seen, keep->frame, memory_order_relaxed);
    return (int32_t)(held - MADE);
}

void Soft_KeepFree(SoftKeep *keep) {
    for (size_t i = 0; i < keep->room; i++)
        if (keep->table[i] != nullptr)
            free_kept(keep, keep->table[i]);
    free((void *)keep->table);
    free(keep->pool);
    free(keep->tiles);
    free(keep->free_tiles);
    *keep = (SoftKeep){0};
}
