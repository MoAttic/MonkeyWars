/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The light of the level on screen, held between the level loader and the model renderer. */
#include "renderer/r_level_light.h"

#include "renderer/r_level_hang.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static R_LevelLight *s_light; /* of the level on screen, null when it has none */
static R_LevelLight *s_kept;  /* left the screen, the last one first. The open frame may still hold one of them */
static uint64_t s_serial;
static size_t s_budget;

/**
 * Tells whether a grid can be read: it has probes on every axis.
 * @param air The grid.
 * @return True for one that Pack_LightAirAt finds light in.
 */
static bool air_whole(const Pack_LightProbes *air) {
    const bool counted = air->count[0] > 0 && air->count[1] > 0 && air->count[2] > 0;
    return air->probes && counted;
}

int R_LevelLightMake(uint32_t level, const Pack_LightProfile *profile, Pack_BakedLight *bake, R_LevelLight **out) {
    if (!profile || !bake || !out)
        return MOTECH_ERR_INVALID;
    const bool images = bake->light.rgba && bake->visibility.rgba;
    if (!images || !air_whole(&bake->air))
        return MOTECH_ERR_INVALID;
    if (strcmp(profile->digest, bake->profile) != 0)
        return MOTECH_ERR_FORMAT;
    uint32_t channels[PACK_LIGHT_NAMED_MAX] = {0};
    for (uint32_t i = 0; i < profile->light_count; ++i) {
        const int channel = Pack_BakedLightChannel(bake, profile->names[i]);
        if (channel < 0)
            return MOTECH_ERR_FORMAT;
        channels[i] = (uint32_t)channel;
    }
    R_LevelLight *light = calloc(1, sizeof *light);
    if (!light)
        return MOTECH_ERR_NOMEM;
    light->walled = calloc(bake->piece_count, sizeof *light->walled);
    light->light_texture = R_RegisterTexture(bake->light.width, bake->light.height, bake->light.rgba);
    light->visibility_texture = R_RegisterTexture(bake->visibility.width, bake->visibility.height, bake->visibility.rgba);
    if (!light->walled || light->light_texture == R_TEXTURE_NONE || light->visibility_texture == R_TEXTURE_NONE) {
        R_LevelLightFree(light);
        return MOTECH_ERR_NOMEM;
    }
    /* The registry holds the pixels, and the GPU holds them again with a third more for the mip levels. */
    const size_t texels = (size_t)bake->light.width * bake->light.height + (size_t)bake->visibility.width * bake->visibility.height;
    light->bytes = texels * 4u * 7u / 3u + (size_t)bake->corner_count * sizeof *bake->corners +
                   (size_t)bake->piece_count * sizeof *bake->pieces;
    Pack_ImageFree(&bake->light);
    Pack_ImageFree(&bake->visibility);
    light->level = level;
    light->profile = *profile;
    light->profile.level.exposure = bake->exposure;
    light->profile.level.ceiling = bake->ceiling;
    light->bake = *bake;
    memcpy(light->channels, channels, sizeof light->channels);
    *bake = (Pack_BakedLight){0};
    *out = light;
    return MOTECH_OK;
}

void R_LevelLightFree(R_LevelLight *light) {
    if (!light)
        return;
    R_ReleaseTexture(light->light_texture);
    R_ReleaseTexture(light->visibility_texture);
    Pack_BakedLightFree(&light->bake);
    free(light->walls);
    free(light->skins);
    free(light->boxes);
    free(light->tops);
    free(light->roots);
    free(light->walled);
    R_LevelHangsFree(&light->hangs);
    free(light);
}

void R_LevelLightShow(R_LevelLight *light) {
    R_LevelLightClear();
    light->serial = ++s_serial;
    s_light = light;
}

/** Marks a light that fits no budget, since its files may have changed. */
static constexpr size_t FORGOTTEN = SIZE_MAX;

/** Tells whether a light is the current one of a level. */
static bool light_of(const R_LevelLight *light, uint32_t level) {
    return light->level == level && light->bytes != FORGOTTEN;
}

/** Finds the link that holds the kept light of a level, or the null link at the end. */
static R_LevelLight **kept_link(uint32_t level) {
    R_LevelLight **link = &s_kept;
    while (*link && !light_of(*link, level))
        link = &(*link)->next;
    return link;
}

bool R_LevelLightShowKept(uint32_t level) {
    R_LevelLightClear();
    R_LevelLight **link = kept_link(level);
    R_LevelLight *light = *link;
    if (!light)
        return false;
    *link = light->next;
    light->next = nullptr;
    R_LevelLightShow(light);
    return true;
}

bool R_LevelLightHeld(uint32_t level) {
    if (s_light && light_of(s_light, level))
        return true;
    return *kept_link(level) != nullptr;
}

void R_LevelLightClear(void) {
    if (!s_light)
        return;
    s_light->next = s_kept;
    s_kept = s_light;
    s_light = nullptr;
}

void R_LevelLightBudget(size_t bytes) { s_budget = bytes; }

void R_LevelLightForget(void) {
    if (s_light)
        s_light->bytes = FORGOTTEN;
    for (R_LevelLight *light = s_kept; light; light = light->next)
        light->bytes = FORGOTTEN;
}

/** What a kept light takes with the walls that were handed over while it was on screen. */
static size_t light_bytes(const R_LevelLight *light) {
    return light->bytes + light->wall_capacity * (sizeof *light->walls + sizeof *light->skins + sizeof *light->boxes) +
           light->top_capacity * (sizeof *light->tops + sizeof *light->roots);
}

void R_LevelLightSweep(void) {
    size_t left = s_budget;
    for (R_LevelLight **link = &s_kept; *link;) {
        R_LevelLight *light = *link;
        if (light->bytes != FORGOTTEN && light_bytes(light) <= left) {
            left -= light_bytes(light);
            link = &light->next;
            continue;
        }
        left = light->bytes == FORGOTTEN ? left : 0; /* an older one is not kept in place of a newer one */
        *link = light->next;
        R_LevelLightFree(light);
    }
}

const R_LevelLight *R_LevelLightGet(void) { return s_light; }

uint32_t R_LevelLightPiece(uint32_t sector, uint32_t prop) {
    const Pack_LightPiece *piece = s_light ? Pack_BakedLightPiece(&s_light->bake, sector, prop) : nullptr;
    return piece ? (uint32_t)(piece - s_light->bake.pieces) + 1u : 0u;
}

bool R_LevelLightWallsWanted(uint32_t piece) {
    if (!s_light || piece == 0)
        return false;
    return piece <= s_light->bake.piece_count && !s_light->walled[piece - 1u];
}

size_t R_LevelLightWallsLeft(size_t *all) {
    const size_t pieces = s_light ? s_light->bake.piece_count : 0u;
    if (all)
        *all = pieces;
    return pieces - (s_light ? s_light->walled_count : 0u);
}

/** The most walls of a box that has no halves. */
static constexpr uint32_t BOX_WALLS = 4;
/** World units that a box is wider than its walls, more than the rounding of a line from a sun. */
static constexpr float BOX_ROOM = 0.05f;

/** What a tree is built over: the walls of a piece, or all pieces by their first boxes. */
typedef struct Rows {
    R_LevelLight *light;
    bool pieces;
} Rows;

/** A measure along one axis that orders the rows by their middles. */
static float row_middle(const Rows *rows, size_t row, int axis) {
    if (rows->pieces) {
        const R_WallBox *box = &rows->light->boxes[rows->light->roots[row]];
        return box->low[axis] + box->high[axis];
    }
    const float (*corner)[3] = (const float (*)[3])rows->light->walls[row];
    return corner[0][axis] + corner[1][axis] + corner[2][axis];
}

/** Changes the places of two walls. */
static void walls_swap(R_LevelLight *light, size_t a, size_t b) {
    float corners[3][3];
    memcpy(corners, light->walls[a], sizeof corners);
    memcpy(light->walls[a], light->walls[b], sizeof corners);
    memcpy(light->walls[b], corners, sizeof corners);
    const R_WallSkin skin = light->skins[a];
    light->skins[a] = light->skins[b];
    light->skins[b] = skin;
}

/** Changes the places of two rows. */
static void rows_swap(const Rows *rows, size_t a, size_t b) {
    if (!rows->pieces) {
        walls_swap(rows->light, a, b);
        return;
    }
    const uint32_t root = rows->light->roots[a];
    rows->light->roots[a] = rows->light->roots[b];
    rows->light->roots[b] = root;
}

/**
 * Orders the rows of a box so that no row of its first half stands past one of the second along the longest side of the box.
 * @param rows The walls or the pieces.
 * @param box The box.
 */
static void box_halve(const Rows *rows, const R_WallBox *box) {
    int axis = 0;
    for (int k = 1; k < 3; ++k)
        axis = box->high[k] - box->low[k] > box->high[axis] - box->low[axis] ? k : axis;
    const ptrdiff_t half = (ptrdiff_t)box->first + (ptrdiff_t)(box->count / 2u);
    ptrdiff_t low = (ptrdiff_t)box->first, high = low + (ptrdiff_t)box->count - 1;
    while (low < high) {
        const float middle = row_middle(rows, (size_t)half, axis);
        ptrdiff_t up = low, down = high;
        while (up <= down) {
            while (row_middle(rows, (size_t)up, axis) < middle)
                ++up;
            while (row_middle(rows, (size_t)down, axis) > middle)
                --down;
            if (up <= down)
                rows_swap(rows, (size_t)up++, (size_t)down--);
        }
        if (down < half)
            low = up;
        if (half < up)
            high = down;
    }
}

/** Sets the sides of a box around its rows. */
static void box_fit(const Rows *rows, R_WallBox *box) {
    const R_LevelLight *light = rows->light;
    for (int k = 0; k < 3; ++k) {
        box->low[k] = INFINITY;
        box->high[k] = -INFINITY;
        for (uint32_t i = 0; rows->pieces && i < box->count; ++i) {
            const R_WallBox *piece = &light->boxes[light->roots[box->first + i]];
            box->low[k] = fminf(box->low[k], piece->low[k]);
            box->high[k] = fmaxf(box->high[k], piece->high[k]);
        }
        for (uint32_t i = 0; !rows->pieces && i < box->count * 3u; ++i) {
            const float place = light->walls[box->first + i / 3u][i % 3u][k];
            box->low[k] = fminf(box->low[k], place - BOX_ROOM);
            box->high[k] = fmaxf(box->high[k], place + BOX_ROOM);
        }
    }
}

/**
 * Builds a tree behind the boxes that are there. A box with halves holds more than least rows, so a tree over walls has no more
 * boxes than walls, and one over pieces has fewer than two for each piece.
 * @param rows The walls or the pieces.
 * @param boxes Where the boxes stand, with room for the tree.
 * @param count How many of them there are. Receives the new number.
 * @param first The first of the rows.
 * @param number How many rows there are.
 * @param least The most rows of a box that has no halves.
 */
static void tree_add(const Rows *rows, R_WallBox *boxes, size_t *count, size_t first, size_t number, uint32_t least) {
    R_WallBox later[33]; /* the second halves on the way down, one for each halving of a 32 bit count, and the next box */
    size_t waiting = 0;
    const size_t begin = *count;
    if (number > 0)
        later[waiting++] = (R_WallBox){.first = (uint32_t)first, .count = (uint32_t)number};
    while (waiting > 0) {
        R_WallBox *box = &boxes[(*count)++];
        *box = later[--waiting];
        box_fit(rows, box);
        if (box->count <= least)
            continue;
        box_halve(rows, box);
        const uint32_t half = box->count / 2u;
        later[waiting++] = (R_WallBox){.first = box->first + half, .count = box->count - half};
        later[waiting++] = (R_WallBox){.first = box->first, .count = half};
    }
    for (size_t i = *count; i-- > begin;)
        boxes[i].next = boxes[i].count <= least ? (uint32_t)i + 1u : boxes[boxes[i + 1u].next].next;
}

int R_LevelLightWallsFollow(void) {
    if (!s_light || s_light->topped == s_light->box_count)
        return MOTECH_OK;
    size_t pieces = 0;
    for (size_t b = 0; b < s_light->box_count; b = s_light->boxes[b].next)
        ++pieces;
    if (pieces * 2u > s_light->top_capacity) {
        R_WallBox *tops = realloc(s_light->tops, pieces * 2u * sizeof *tops);
        if (!tops)
            return MOTECH_ERR_NOMEM;
        s_light->tops = tops;
        uint32_t *roots = realloc(s_light->roots, pieces * 2u * sizeof *roots);
        if (!roots)
            return MOTECH_ERR_NOMEM;
        s_light->roots = roots;
        s_light->top_capacity = pieces * 2u;
    }
    size_t at = 0;
    for (size_t b = 0; b < s_light->box_count; b = s_light->boxes[b].next)
        s_light->roots[at++] = (uint32_t)b;
    s_light->top_count = 0;
    tree_add(&(Rows){.light = s_light, .pieces = true}, s_light->tops, &s_light->top_count, 0, pieces, 1u);
    s_light->topped = s_light->box_count;
    return MOTECH_OK;
}

int R_LevelLightWallsAdd(uint32_t piece, const float (*triangles)[3][3], const R_WallSkin *skins, size_t count) {
    if (!R_LevelLightWallsWanted(piece) || !triangles || !skins)
        return MOTECH_ERR_INVALID;
    if (count > s_light->wall_capacity - s_light->wall_count) {
        size_t next = s_light->wall_capacity ? s_light->wall_capacity : 1024u;
        while (next - s_light->wall_count < count)
            next *= 2u;
        float (*bigger)[3][3] = realloc(s_light->walls, next * sizeof *bigger);
        if (!bigger)
            return MOTECH_ERR_NOMEM;
        s_light->walls = bigger;
        R_WallSkin *wider = realloc(s_light->skins, next * sizeof *wider);
        if (!wider)
            return MOTECH_ERR_NOMEM;
        s_light->skins = wider;
        R_WallBox *more = realloc(s_light->boxes, next * sizeof *more);
        if (!more)
            return MOTECH_ERR_NOMEM;
        s_light->boxes = more;
        s_light->wall_capacity = next;
    }
    memcpy(s_light->walls + s_light->wall_count, triangles, count * sizeof *triangles);
    memcpy(s_light->skins + s_light->wall_count, skins, count * sizeof *skins);
    for (size_t i = 0; i < count; ++i)
        s_light->skins[s_light->wall_count + i].piece = piece;
    s_light->wall_count += count;
    tree_add(&(Rows){.light = s_light}, s_light->boxes, &s_light->box_count, s_light->wall_count - count, count, BOX_WALLS);
    s_light->walled[piece - 1u] = 1u;
    ++s_light->walled_count;
    return MOTECH_OK;
}

/** Subtracts b from a. */
static MoTechVec3 between(const float a[3], const float b[3]) {
    return (MoTechVec3){a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

/** The wall that a line crosses first, and where on it. */
typedef struct Meeting {
    size_t wall;
    float u, v; /* the shares of the second and the third corner */
} Meeting;

/**
 * Tells whether a part of a line runs through a box.
 * @param box The box.
 * @param from Start of the line.
 * @param pace One over the line along each axis.
 * @param first Where the part begins, as a share of the line.
 * @param last Where it ends.
 * @return True when they meet.
 */
static bool box_met(const R_WallBox *box, const float from[3], const float pace[3], float first, float last) {
    for (int k = 0; k < 3; ++k) {
        /* No number here is ever NaN, so a plain choice does, which is one step of the processor where fminf takes several. */
        const float a = (box->low[k] - from[k]) * pace[k], b = (box->high[k] - from[k]) * pace[k];
        const float enters = a < b ? a : b;
        const float leaves = a < b ? b : a;
        first = first > enters ? first : enters;
        last = last < leaves ? last : leaves;
    }
    return first <= last;
}

/**
 * Finds the nearest wall of one box that a line crosses, from either side. Of two walls at one place the one that was handed over
 * first counts, in whatever order the boxes are walked.
 * @param light Light of the level.
 * @param box The box.
 * @param from Start of the line.
 * @param along The whole line.
 * @param first Where to begin, as a share of the line.
 * @param last Where to end.
 * @param where The wall found before at last, if any. Receives the wall when there is one.
 * @return The place of the wall as a share of the line, or last when there is none.
 */
static float walls_meet(const R_LevelLight *light, const R_WallBox *box, const float from[3], MoTechVec3 along, float first,
                        float last, Meeting *where) {
    float nearest = last;
    for (size_t i = box->first; i < (size_t)box->first + box->count; ++i) {
        const float (*corner)[3] = (const float (*)[3])light->walls[i];
        const MoTechVec3 e1 = between(corner[1], corner[0]), e2 = between(corner[2], corner[0]);
        const MoTechVec3 p = motech_vec3_cross(along, e2);
        const float det = motech_vec3_dot(e1, p);
        if (fabsf(det) < 1e-6f)
            continue; /* the line runs along the wall, or the wall has no area */
        const MoTechVec3 s = between(from, corner[0]);
        const float u = motech_vec3_dot(s, p) / det;
        if (u < 0.0f || u > 1.0f)
            continue;
        const MoTechVec3 q = motech_vec3_cross(s, e1);
        const float v = motech_vec3_dot(along, q) / det, t = motech_vec3_dot(e2, q) / det;
        const bool inside = v >= 0.0f && u + v <= 1.0f;
        const bool tied = t == nearest && i < where->wall;
        const bool sooner = t < nearest || tied;
        if (inside && sooner && t > first) {
            nearest = t;
            *where = (Meeting){.wall = i, .u = u, .v = v};
        }
    }
    return nearest;
}

/** A line through the level. */
typedef struct Line {
    const float *from;
    MoTechVec3 along; /* the whole line */
    float pace[3];    /* one over the line along each axis */
    float first;      /* where to begin, as a share of the line */
    bool any;         /* any wall will do, and then the first one found ends the search */
} Line;

/**
 * Finds the nearest wall in a row of trees.
 * @param light Light of the level.
 * @param line The line.
 * @param begin The first box of the first tree.
 * @param end The box after the last tree.
 * @param last Where the line ends, or the place of the nearest wall so far.
 * @param where The wall found before, if any. Receives the wall when there is a nearer one.
 * @return The place of the wall as a share of the line, or last when there is none.
 */
static float boxes_meet(const R_LevelLight *light, const Line *line, size_t begin, size_t end, float last, Meeting *where) {
    float nearest = last;
    for (size_t b = begin; b < end && !(line->any && nearest < last);) {
        const R_WallBox *box = &light->boxes[b];
        if (!box_met(box, line->from, line->pace, line->first, nearest)) {
            b = box->next;
            continue;
        }
        ++b;
        if (box->count <= BOX_WALLS)
            nearest = walls_meet(light, box, line->from, line->along, line->first, nearest, where);
    }
    return nearest;
}

/**
 * Finds the nearest wall that a line crosses, from either side.
 * @param light Light of the level.
 * @param from Start of the line.
 * @param along The whole line.
 * @param first Where to begin, as a share of the line.
 * @param last Where to end.
 * @param any True when any wall will do, and then the first one found ends the search.
 * @param where Receives the wall when there is one.
 * @return The place of the wall as a share of the line, or last when there is none.
 */
static float wall_meet(const R_LevelLight *light, const float from[3], MoTechVec3 along, float first, float last, bool any,
                       Meeting *where) {
    /* A line that stands still along an axis gets a pace so high that only a box around it holds it. */
    static constexpr float STILL = 1.0e-20f;
    const float ways[3] = {along.x, along.y, along.z};
    Line line = {.from = from, .along = along, .first = first, .any = any};
    for (int k = 0; k < 3; ++k)
        line.pace[k] = 1.0f / (fabsf(ways[k]) < STILL ? STILL : ways[k]);
    float nearest = last;
    for (size_t t = 0; t < light->top_count && !(any && nearest < last);) {
        const R_WallBox *top = &light->tops[t];
        if (!box_met(top, from, line.pace, first, nearest)) {
            t = top->next;
            continue;
        }
        ++t;
        if (top->count == 1u) {
            const uint32_t root = light->roots[top->first];
            nearest = boxes_meet(light, &line, root, light->boxes[root].next, nearest, where);
        }
    }
    if (any && nearest < last)
        return nearest;
    return boxes_meet(light, &line, light->topped, light->box_count, nearest, where);
}

int R_LevelLightHangsFollow(void) {
    if (!s_light || s_light->hangs_walls == s_light->wall_count)
        return MOTECH_OK;
    const bool whole = s_light->walled_count == s_light->bake.piece_count, still = s_light->frame_walls == s_light->wall_count;
    s_light->frame_walls = s_light->wall_count;
    if (!whole && !still)
        return MOTECH_OK;
    R_LevelHangsFree(&s_light->hangs);
    s_light->hangs_walls = s_light->wall_count;
    return R_LevelHangsFind(s_light, &s_light->hangs);
}

float R_LevelLightMeet(const R_LevelLight *light, const float from[3], const float to[3], uint32_t *wall) {
    Meeting where = {0};
    const float share = wall_meet(light, from, between(to, from), 0.0f, 1.0f, false, &where);
    *wall = share < 1.0f ? (uint32_t)where.wall + 1u : 0u;
    return share;
}

bool R_LevelLightBlockedAgain(const R_LevelLight *light, const float from[3], const float to[3], uint32_t *wall) {
    /* 5 units are 10 centimetres. */
    static constexpr float NEAR_UNITS = 5.0f;
    const MoTechVec3 along = between(to, from);
    const float length = motech_vec3_length(along);
    if (!light || !(length > NEAR_UNITS * 2.0f))
        return false;
    const float first = NEAR_UNITS / length, last = 1.0f - first;
    Meeting where = {0};
    if (*wall > 0 && *wall <= light->wall_count) {
        const R_WallBox before = {.first = *wall - 1u, .count = 1};
        if (walls_meet(light, &before, from, along, first, last, &where) < last)
            return true;
    }
    if (!(wall_meet(light, from, along, first, last, true, &where) < last))
        return false;
    *wall = (uint32_t)where.wall + 1u;
    return true;
}

bool R_LevelLightBlocked(const R_LevelLight *light, const float from[3], const float to[3]) {
    uint32_t wall = 0;
    return R_LevelLightBlockedAgain(light, from, to, &wall);
}

/**
 * Finds the texel of an image under a place.
 * @param texture Registered image.
 * @param x Place across it, from 0 to 1.
 * @param y Place down it.
 * @return Its four bytes, or null without the image.
 */
static const uint8_t *texel_at(R_TextureHandle texture, float x, float y) {
    const R_Texture *image = R_TextureFromHandle(texture);
    if (!image || !image->rgba8)
        return nullptr;
    if (image->width == 0 || image->height == 0)
        return nullptr;
    const float across = fminf(fmaxf(x, 0.0f), 1.0f) * (float)image->width;
    const float down = fminf(fmaxf(y, 0.0f), 1.0f) * (float)image->height;
    const size_t column = across < (float)image->width ? (size_t)across : image->width - 1u;
    const size_t row = down < (float)image->height ? (size_t)down : image->height - 1u;
    return image->rgba8 + (row * image->width + column) * 4u;
}

R_LevelLook R_LevelLightLook(const R_LevelLight *light, const float from[3], const float way[3], float limit) {
    R_LevelLook look = {.distance = limit};
    if (!light)
        return look;
    const MoTechVec3 along = {way[0] * limit, way[1] * limit, way[2] * limit};
    Meeting where = {0};
    const float share = wall_meet(light, from, along, 0.0f, 1.0f, false, &where);
    if (share >= 1.0f)
        return look;
    look.distance = limit * share;
    const R_WallSkin *skin = &light->skins[where.wall];
    if (!skin->known)
        return look;
    float at[2];
    for (int k = 0; k < 2; ++k)
        at[k] = skin->places[0][k] + where.u * (skin->places[1][k] - skin->places[0][k]) +
                where.v * (skin->places[2][k] - skin->places[0][k]);
    const uint8_t *baked = texel_at(light->light_texture, at[0], at[1]);
    const uint8_t *open = texel_at(light->visibility_texture, at[0], at[1]);
    if (!baked || !open)
        return look;
    const float (*corner)[3] = (const float (*)[3])light->walls[where.wall];
    MoTechVec3 normal =
        motech_vec3_normalize(motech_vec3_cross(between(corner[1], corner[0]), between(corner[2], corner[0])));
    if (motech_vec3_dot(normal, along) > 0.0f)
        normal = motech_vec3_scale(normal, -1.0f);
    look.met = true;
    look.normal[0] = normal.x;
    look.normal[1] = normal.y;
    look.normal[2] = normal.z;
    for (int k = 0; k < 3; ++k) {
        const float root = (float)baked[k] / 255.0f;
        look.place[k] = from[k] + way[k] * look.distance;
        look.baked[k] = light->bake.light_scale * root * root;
        look.paint[k] = skin->paint[k];
    }
    for (int k = 0; k < 4; ++k)
        look.open[k] = (float)open[k] / 255.0f;
    return look;
}
