/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "soft/soft_keep.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { TEXEL_BYTES = 4 };
/** The sides of an image are a multiple of this, so its first smaller levels lie true over it. */
enum { SIDE_STEP = 8 };
/** The first room of the table, a power of two. */
enum { FIRST_ROOM = 256 };
/** For how many pictures an image stays that is not seen, and how often that is looked at. */
enum { UNSEEN_MOST = 240, SWEEP_EACH = 64 };
/** The bytes of all images for each pixel of the picture, past which those out of sight go. */
enum { BYTES_A_PIXEL = 16 };

struct Kept {
    uint64_t key;
    uint32_t seen;    /* the picture that asked for it last */
    uint32_t *texels; /* nullptr for one that was asked for once */
    size_t bytes;
    SoftImage image;
};

struct KeepJob {
    Kept *kept;
    Paint paint;
    LitTriangle face;
    Point corner[CORNERS];
    float scale[2], origin[2]; /* texel = coordinate * scale - origin */
};

/** Where an image lies over the texture of a triangle. */
typedef struct Sheet {
    float scale[2], origin[2];
    uint32_t width, height;
    int32_t level;
} Sheet;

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
    hash = stir_floats(hash, paint->shift, 2);
    hash = stir_floats(hash, block->combiner, 4);
    hash = stir_floats(hash, block->extra, 4);
    hash = stir_floats(hash, block->prim_color, 4);
    hash = stir_floats(hash, block->env_color, 4);
    hash = stir_floats(hash, block->comb[0], 16);
    hash = stir_floats(hash, block->tint, 4);
    hash = stir_floats(hash, block->rig_fog, 4);
    hash = stir_floats(hash, block->rig_ground, 4);
    hash = stir_floats(hash, block->level, 4);
    hash = stir_floats(hash, block->room, 2);
    return stir_floats(hash, block->own_ambient, 4);
}

/** Names a triangle with its light. */
static uint64_t key_of(const KeepAsk *ask, int32_t level) {
    uint64_t hash = stir(ask->batch, (uint64_t)(uint32_t)level);
    for (size_t i = 0; i < CORNERS; i++) {
        const Point *at = &ask->corner[i];
        hash = stir_floats(hash, at->lit, LIT_VALUES);
        hash = stir_floats(hash, at->uv, 2);
        hash = stir_floats(hash, at->color, CHANNELS);
    }
    const LitBlock *block = &ask->lighting->block;
    for (size_t word = 0; word < LIGHT_WORDS; word++)
        for (uint32_t left = ask->face->lights[word]; left != 0; left &= left - 1u) {
            const size_t light =
                (size_t)block->reaching[word * LIGHTS_A_WORD + (uint32_t)__builtin_ctz(left)];
            const MoTechLightRow *row = &ask->lighting->set->lights[light];
            /* The place, the light and the way of the row. Its tiles change with every body. */
            hash = stir_floats(hash, row->position, 12);
            hash = stir(hash, (uint64_t)(ask->lighting->set->channels[light] * 8.0f));
        }
    return hash;
}

/** The side of the texture and of its normal map, whichever has more texels. */
static float side_of(uint32_t texture, uint32_t map) {
    return (float)(texture > map ? texture : map);
}

/** Finds how many texels the sheet has for each of the texture: as many as the nearest corner shows
 * pixels, in steps of two. */
static int32_t level_of(const KeepAsk *ask, const float side[2]) {
    /* One step finer than the texture, since light shades between its texels too. A second step
     * shows no gain in the picture and takes four times the memory. */
    static constexpr float FINEST = -1.0f;
    const LitTriangle *face = ask->face;
    const float turned =
        (face->turn[0][0] * face->turn[1][1] - face->turn[0][1] * face->turn[1][0]) * side[0] *
        side[1];
    const float *n = face->side;
    const float area = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    float nearest = ask->corner[0].clip[3];
    for (size_t i = 1; i < CORNERS; i++)
        nearest = fminf(nearest, ask->corner[i].clip[3]);
    const float texels = sqrtf(fabsf(turned) / fmaxf(area, 1e-12f)) * fmaxf(nearest, LEAST_W);
    const float level = floorf(log2f(fmaxf(texels / ask->focal, 1e-6f)));
    return (int32_t)(level > FINEST ? level : FINEST);
}

/** Lays a side of the sheet over the coordinates of the corners, with a texel to spare at each end.
 * A sheet that is finer than the texture is moved by half a texel. Every middle of a texel of the
 * texture then has one of the sheet, and the mix between them is the same on both. */
static float lay_side(Sheet *sheet, const KeepAsk *ask, size_t axis, float side) {
    const SoftLevel *image = &ask->paint->image->level[0];
    const float texels = ldexpf(side, -sheet->level);
    const uint32_t own = axis == 0 ? image->width : image->height;
    const float half = texels > (float)own ? 0.5f : 0.0f;
    const float scale = ldexpf(side * ask->paint->shift[axis], -sheet->level);
    float low = INFINITY;
    float high = -INFINITY;
    for (size_t i = 0; i < CORNERS; i++) {
        const float at = ask->corner[i].uv[axis] * scale + half;
        low = fminf(low, at);
        high = fmaxf(high, at);
    }
    sheet->scale[axis] = scale;
    const float first = floorf((low - 1.0f) / (float)SIDE_STEP) * (float)SIDE_STEP;
    sheet->origin[axis] = first - half;
    return ceilf((high + 1.0f - first) / (float)SIDE_STEP) * (float)SIDE_STEP;
}

/** Plans the sheet of a triangle. False for one whose texture has no area on it. */
static bool lay_sheet(const SoftKeep *keep, const KeepAsk *ask, Sheet *sheet) {
    const SoftLevel *image = &ask->paint->image->level[0];
    const SoftLevel *map = &ask->lighting->normal->level[0];
    const float side[2] = {side_of(image->width, map->width), side_of(image->height, map->height)};
    sheet->level = level_of(ask, side);
    const float *shift = ask->paint->shift;
    const LitTriangle *face = ask->face;
    const float turned = face->turn[0][0] * face->turn[1][1] - face->turn[0][1] * face->turn[1][0];
    if (!(fabsf(turned * shift[0] * shift[1]) > 0.0f))
        return false;
    for (;;) {
        const float width = lay_side(sheet, ask, 0, side[0]);
        const float height = lay_side(sheet, ask, 1, side[1]);
        if (!isfinite(width) || !isfinite(height))
            return false;
        if (width * height <= (float)keep->pixels) {
            sheet->width = (uint32_t)width;
            sheet->height = (uint32_t)height;
            return true;
        }
        /* A wall over which its texture repeats so often is seen from far away at most places. */
        if (width * height <= (float)(SIDE_STEP * SIDE_STEP * 4))
            return false;
        sheet->level++;
    }
}

/** The slot of a key in the table: its own, or the empty one where it belongs. */
static Kept **slot_of(const SoftKeep *keep, uint64_t key) {
    size_t at = (size_t)key & (keep->room - 1u);
    while (keep->table[at] != nullptr && keep->table[at]->key != key)
        at = (at + 1u) & (keep->room - 1u);
    return &keep->table[at];
}

/** Moves the surfaces that pass a test into a table of a size, and frees the others. */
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
        if (keep->frame - kept->seen <= unseen_most) {
            *slot_of(keep, kept->key) = kept;
            keep->count++;
            continue;
        }
        keep->bytes -= kept->bytes;
        free(kept->texels);
        free(kept->image.smaller);
        free(kept);
    }
    free(old);
    return true;
}

void Soft_KeepFrame(SoftKeep *keep, size_t pixels) {
    keep->frame++;
    keep->pixels = pixels;
    keep->job_count = 0;
    if (keep->room == 0)
        return;
    const bool full = keep->bytes > pixels * BYTES_A_PIXEL;
    if (!full && keep->frame % SWEEP_EACH != 0)
        return;
    /* Without memory for the new table the old one stays, and the next sweep tries again. */
    (void)move_table(keep, keep->room, full ? 1u : (uint32_t)UNSEEN_MOST);
}

/** Gives the table room for one more. */
static bool fit_table(SoftKeep *keep) {
    if (keep->room == 0)
        return move_table(keep, FIRST_ROOM, UINT32_MAX);
    return (keep->count + 1u) * 2u <= keep->room || move_table(keep, keep->room * 2u, UINT32_MAX);
}

/** Notes a triangle that was asked for the first time. */
static void note_first(SoftKeep *keep, Kept **slot, uint64_t key) {
    Kept *kept = calloc(1, sizeof *kept);
    if (kept == nullptr)
        return;
    *kept = (Kept){.key = key, .seen = keep->frame};
    *slot = kept;
    keep->count++;
}

/** Plans the image of a triangle that was asked for before. */
static bool plan_image(SoftKeep *keep, Kept *kept, const KeepAsk *ask, const Sheet *sheet) {
    if (keep->job_count == keep->job_room) {
        const size_t room = keep->job_room > 0 ? keep->job_room * 2u : 16u;
        KeepJob *jobs = realloc(keep->jobs, room * sizeof *jobs);
        if (jobs == nullptr)
            return false;
        keep->jobs = jobs;
        keep->job_room = room;
    }
    const size_t bytes = (size_t)sheet->width * sheet->height * TEXEL_BYTES;
    kept->texels = calloc(1, bytes);
    if (kept->texels == nullptr)
        return false;
    kept->bytes = bytes + bytes / 3u; /* with its smaller levels */
    keep->bytes += kept->bytes;
    kept->image = Soft_ImageOver((const uint8_t *)kept->texels, sheet->width, sheet->height);
    KeepJob *job = &keep->jobs[keep->job_count++];
    *job = (KeepJob){.kept = kept, .paint = *ask->paint, .face = *ask->face};
    memcpy(job->corner, ask->corner, sizeof job->corner);
    memcpy(job->scale, sheet->scale, sizeof job->scale);
    memcpy(job->origin, sheet->origin, sizeof job->origin);
    return true;
}

bool Soft_KeepFind(SoftKeep *keep, const KeepAsk *ask, KeptPlace *out) {
    Sheet sheet = {0};
    if (!lay_sheet(keep, ask, &sheet) || !fit_table(keep))
        return false;
    const uint64_t key = key_of(ask, sheet.level);
    Kept **slot = slot_of(keep, key);
    Kept *kept = *slot;
    if (kept == nullptr) {
        note_first(keep, slot, key);
        return false;
    }
    kept->seen = keep->frame;
    if (kept->texels == nullptr && !plan_image(keep, kept, ask, &sheet))
        return false;
    out->image = &kept->image;
    const float side[2] = {(float)sheet.width, (float)sheet.height};
    for (size_t i = 0; i < CORNERS; i++)
        for (size_t axis = 0; axis < 2u; axis++)
            out->uv[i][axis] =
                (ask->corner[i].uv[axis] * sheet.scale[axis] - sheet.origin[axis]) / side[axis];
    return true;
}

/** What the threads share. */
typedef struct Making {
    const SoftKeep *keep;
    const Lighting *lightings;
} Making;

/** Lights the texels of one image: its triangle is drawn over its own texture, seen straight on. */
static void make_image(void *context, uint32_t part) {
    const Making *making = context;
    KeepJob *job = &making->keep->jobs[part];
    SoftImage *image = &job->kept->image;
    const uint32_t width = image->level[0].width;
    const uint32_t height = image->level[0].height;
    Paint paint = job->paint;
    paint.depth_test = paint.depth_write = paint.found = paint.sorted = false;
    paint.fog.on = false;
    paint.state.cull_mode = R_CULL_NONE;
    paint.top = 0;
    paint.bottom = height;
    Corner corner[CORNERS] = {0};
    for (size_t i = 0; i < CORNERS; i++) {
        const Point *from = &job->corner[i];
        corner[i].x = from->uv[0] * job->scale[0] - job->origin[0];
        corner[i].y = from->uv[1] * job->scale[1] - job->origin[1];
        corner[i].value[AT_INVERSE] = 1.0f;
        memcpy(&corner[i].value[AT_U], from->uv, sizeof from->uv);
        memcpy(&corner[i].value[AT_RED], from->color, sizeof from->color);
        memcpy(corner[i].lit, from->lit, sizeof from->lit);
    }
    const Corner *const ends[CORNERS] = {&corner[0], &corner[1], &corner[2]};
    Triangle triangle;
    if (Soft_SetTriangle(&paint, ends, &triangle, &job->face)) {
        const Canvas canvas = {.width = width,
                               .pixels = job->kept->texels,
                               .lightings = making->lightings,
                               .faces = &job->face};
        for (uint32_t y = 0; y < height; y++)
            Soft_ShadeRow(&canvas, &paint, &triangle, &(Span){.y = y, .end = width});
    }
    Soft_ImageAddLevels(image);
}

void Soft_KeepMake(SoftKeep *keep, const Lighting *lightings, const MoTechWorkers *workers,
                   bool alone) {
    Making making = {.keep = keep, .lightings = lightings};
    const uint32_t jobs = (uint32_t)keep->job_count;
    if (jobs > 0 && !alone)
        workers->run(workers->self, make_image, &making, jobs);
    for (uint32_t i = 0; alone && i < jobs; i++)
        make_image(&making, i);
    keep->job_count = 0;
}

void Soft_KeepFree(SoftKeep *keep) {
    for (size_t i = 0; i < keep->room; i++) {
        Kept *kept = keep->table[i];
        if (kept == nullptr)
            continue;
        free(kept->texels);
        free(kept->image.smaller);
        free(kept);
    }
    free((void *)keep->table);
    free(keep->jobs);
    *keep = (SoftKeep){0};
}
