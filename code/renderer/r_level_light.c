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
    return light->bytes + light->wall_capacity * (sizeof *light->walls + sizeof *light->skins + sizeof *light->boxes);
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

/** Three times the middle of a wall along one axis. */
static float wall_middle(const R_LevelLight *light, size_t wall, int axis) {
    const float (*corner)[3] = (const float (*)[3])light->walls[wall];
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

/**
 * Orders the walls of a box so that no wall of its first half stands past one of the second along the longest side of the box.
 * @param light Light of the level.
 * @param box The box.
 */
static void box_halve(R_LevelLight *light, const R_WallBox *box) {
    int axis = 0;
    for (int k = 1; k < 3; ++k)
        axis = box->high[k] - box->low[k] > box->high[axis] - box->low[axis] ? k : axis;
    const ptrdiff_t half = (ptrdiff_t)box->wall + (ptrdiff_t)(box->count / 2u);
    ptrdiff_t low = (ptrdiff_t)box->wall, high = low + (ptrdiff_t)box->count - 1;
    while (low < high) {
        const float middle = wall_middle(light, (size_t)half, axis);
        ptrdiff_t up = low, down = high;
        while (up <= down) {
            while (wall_middle(light, (size_t)up, axis) < middle)
                ++up;
            while (wall_middle(light, (size_t)down, axis) > middle)
                --down;
            if (up <= down)
                walls_swap(light, (size_t)up++, (size_t)down--);
        }
        if (down < half)
            low = up;
        if (half < up)
            high = down;
    }
}

/** Sets the sides of a box around its walls. */
static void box_fit(const R_LevelLight *light, R_WallBox *box) {
    for (int k = 0; k < 3; ++k) {
        box->low[k] = INFINITY;
        box->high[k] = -INFINITY;
        for (uint32_t i = 0; i < box->count * 3u; ++i) {
            const float place = light->walls[box->wall + i / 3u][i % 3u][k];
            box->low[k] = fminf(box->low[k], place - BOX_ROOM);
            box->high[k] = fmaxf(box->high[k], place + BOX_ROOM);
        }
    }
}

/**
 * Builds the tree of the last walls. A box with halves holds more than BOX_WALLS walls, so there are never more boxes than walls.
 * @param light Light of the level.
 * @param wall The first of the walls.
 */
static void boxes_add(R_LevelLight *light, size_t wall) {
    R_WallBox later[32]; /* the second halves on the way down, one for each halving of a 32 bit count */
    size_t waiting = 0;
    const size_t begin = light->box_count;
    if (light->wall_count > wall)
        later[waiting++] = (R_WallBox){.wall = (uint32_t)wall, .count = (uint32_t)(light->wall_count - wall)};
    while (waiting > 0) {
        R_WallBox *box = &light->boxes[light->box_count++];
        *box = later[--waiting];
        box_fit(light, box);
        if (box->count <= BOX_WALLS)
            continue;
        box_halve(light, box);
        const uint32_t half = box->count / 2u;
        later[waiting++] = (R_WallBox){.wall = box->wall + half, .count = box->count - half};
        later[waiting++] = (R_WallBox){.wall = box->wall, .count = half};
    }
    for (size_t i = light->box_count; i-- > begin;) {
        R_WallBox *box = &light->boxes[i];
        box->next = box->count <= BOX_WALLS ? (uint32_t)i + 1u : light->boxes[light->boxes[i + 1u].next].next;
    }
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
    boxes_add(s_light, s_light->wall_count - count);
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
        const float a = (box->low[k] - from[k]) * pace[k], b = (box->high[k] - from[k]) * pace[k];
        first = fmaxf(first, fminf(a, b));
        last = fminf(last, fmaxf(a, b));
    }
    return first <= last;
}

/**
 * Finds the nearest wall of one box that a line crosses, from either side.
 * @param light Light of the level.
 * @param box The box.
 * @param from Start of the line.
 * @param along The whole line.
 * @param first Where to begin, as a share of the line.
 * @param last Where to end.
 * @param where Receives the wall when there is one.
 * @return The place of the wall as a share of the line, or last when there is none.
 */
static float walls_meet(const R_LevelLight *light, const R_WallBox *box, const float from[3], MoTechVec3 along, float first,
                        float last, Meeting *where) {
    float nearest = last;
    for (size_t i = box->wall; i < (size_t)box->wall + box->count; ++i) {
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
        const bool ahead = t > first && t < nearest;
        if (inside && ahead) {
            nearest = t;
            *where = (Meeting){.wall = i, .u = u, .v = v};
        }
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
    const float line[3] = {along.x, along.y, along.z};
    float pace[3], nearest = last;
    for (int k = 0; k < 3; ++k)
        pace[k] = 1.0f / (fabsf(line[k]) < STILL ? STILL : line[k]);
    for (size_t b = 0; b < light->box_count;) {
        const R_WallBox *box = &light->boxes[b];
        if (!box_met(box, from, pace, first, nearest)) {
            b = box->next;
            continue;
        }
        ++b;
        if (box->count <= BOX_WALLS)
            nearest = walls_meet(light, box, from, along, first, nearest, where);
        if (any && nearest < last)
            break;
    }
    return nearest;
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
        const R_WallBox before = {.wall = *wall - 1u, .count = 1};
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
