/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The platforms of r_level_hang.h. Lengths are world units, 50 a metre. */
#include "renderer/r_level_hang.h"

#include <math.h>
#include <stdlib.h>

#include <motech/status.h>

/** The least cosine between a bottom and straight down. A ramp of 45 degrees is a platform too. */
static constexpr float LOOKS_DOWN = 0.7f;
/** The most that a top may lie over its bottom, the least air under a bottom, and the farthest floor that takes a shadow. */
static constexpr float THICKEST = 150.0f, LEAST_AIR = 75.0f, DEEPEST = 1000.0f;
/** The least share of the bottom of a piece that hangs. One of two halves may lie on something. */
static constexpr float HANGING_SHARE = 0.4f;
/** The least share of the outline of a platform that no wall closes. In the arenas of the cartridge a ceiling has none at all, and a
 * walkway along a wall, which is open on one side, has a quarter or more. */
static constexpr float OPEN_SHARE = 0.2f;

/** What is known of one piece. */
typedef struct Piece {
    float bottom, hanging; /* twice the area that looks down, and of it what hangs */
    float drop;
    float outline, open; /* lengths, of the whole platform at its first piece */
    uint32_t parent;     /* a piece of the same platform, itself at its first piece */
} Piece;

/** One search. */
typedef struct Search {
    const R_LevelLight *light;
    Piece *pieces;
    uint8_t *hanging; /* one mark for each wall that is a hanging bottom */
} Search;

/** Gives the corner of a wall. */
static MoTechVec3 corner_of(const R_LevelLight *light, size_t wall, size_t corner) {
    const float *at = light->walls[wall][corner];
    return (MoTechVec3){at[0], at[1], at[2]};
}

/** Gives the way a wall faces, as long as twice its area. */
static MoTechVec3 facing_of(const R_LevelLight *light, size_t wall) {
    const MoTechVec3 first = corner_of(light, wall, 0);
    return motech_vec3_cross(motech_vec3_sub(corner_of(light, wall, 1), first), motech_vec3_sub(corner_of(light, wall, 2), first));
}

/** Tells whether a wall looks down. */
static bool looks_down(const R_LevelLight *light, size_t wall) {
    const MoTechVec3 facing = facing_of(light, wall);
    return -facing.y > LOOKS_DOWN * motech_vec3_length(facing);
}

/**
 * Finds the first wall straight above or below a place.
 * @param light Light of the level.
 * @param at The place.
 * @param reach How far to look, below 0 to look down.
 * @param wall Receives the wall, or stays as it is.
 * @return How far away it is, or INFINITY without one.
 */
static float wall_along(const R_LevelLight *light, MoTechVec3 at, float reach, size_t *wall) {
    uint32_t met = 0;
    const float share =
        R_LevelLightMeet(light, (const float[3]){at.x, at.y, at.z}, (const float[3]){at.x, at.y + reach, at.z}, &met);
    if (met == 0)
        return INFINITY;
    *wall = met - 1u;
    return share * fabsf(reach);
}

/** Notes what a wall that looks down adds to its piece, and marks it when it hangs over a floor with a top close above. */
static void bottom_note(const Search *search, size_t wall) {
    static constexpr float STEP = 1.0f; /* off the bottom itself */
    const R_LevelLight *light = search->light;
    Piece *piece = &search->pieces[light->skins[wall].piece - 1u];
    const float area = motech_vec3_length(facing_of(light, wall));
    const MoTechVec3 sum = motech_vec3_add(motech_vec3_add(corner_of(light, wall, 0), corner_of(light, wall, 1)), corner_of(light, wall, 2));
    const MoTechVec3 middle = motech_vec3_scale(sum, 1.0f / 3.0f);
    piece->bottom += area;
    size_t top = 0, floor = 0;
    const float thick = wall_along(light, (MoTechVec3){middle.x, middle.y + STEP, middle.z}, THICKEST, &top);
    if (!isfinite(thick) || !(facing_of(light, top).y > 0.0f))
        return;
    const float drop = wall_along(light, (MoTechVec3){middle.x, middle.y - STEP, middle.z}, -DEEPEST, &floor);
    if (!isfinite(drop) || drop < LEAST_AIR || !(facing_of(light, floor).y > 0.0f))
        return;
    piece->hanging += area;
    piece->drop = fmaxf(piece->drop, drop + STEP);
    search->hanging[wall] = 1u;
}

/** Tells whether enough of the bottom of a piece hangs. */
static bool piece_hangs(const Piece *piece) { return piece->hanging > 0.0f && piece->hanging >= HANGING_SHARE * piece->bottom; }

/** Finds the first piece of the platform that a piece belongs to. Its number is the lowest one there, as pieces_join has it. */
static uint32_t first_of(Piece *pieces, uint32_t piece) {
    while (pieces[piece].parent != piece) {
        pieces[piece].parent = pieces[pieces[piece].parent].parent;
        piece = pieces[piece].parent;
    }
    return piece;
}

/** Makes two pieces one platform. */
static void pieces_join(Piece *pieces, uint32_t one, uint32_t other) {
    const uint32_t a = first_of(pieces, one), b = first_of(pieces, other);
    if (a > b)
        pieces[a].parent = b;
    else
        pieces[b].parent = a;
}

/**
 * Follows one edge of a hanging bottom. Past an edge inside the platform the bottom goes on, and past one of its outline is air or a
 * wall.
 * @param search The search.
 * @param wall The bottom.
 * @param corner The corner where the edge begins.
 */
static void edge_follow(const Search *search, size_t wall, size_t corner) {
    /* How far past the edge to look, how far a ramp may rise or fall on that way, and how far under the edge a wall closes it. */
    static constexpr float PAST = 15.0f, RISE = 25.0f, UNDER = 10.0f;
    const R_LevelLight *light = search->light;
    const MoTechVec3 from = corner_of(light, wall, corner), to = corner_of(light, wall, (corner + 1u) % 3u);
    const MoTechVec3 along = motech_vec3_sub(to, from), middle = motech_vec3_scale(motech_vec3_add(from, to), 0.5f);
    const MoTechVec3 inward = motech_vec3_sub(corner_of(light, wall, (corner + 2u) % 3u), middle);
    MoTechVec3 out = motech_vec3_normalize((MoTechVec3){along.z, 0.0f, -along.x});
    if (motech_vec3_dot(out, inward) > 0.0f)
        out = motech_vec3_scale(out, -1.0f);
    const uint32_t own = light->skins[wall].piece - 1u;
    const MoTechVec3 past = motech_vec3_add(middle, motech_vec3_scale(out, PAST));
    size_t next = 0;
    const float met = wall_along(light, (MoTechVec3){past.x, past.y - RISE, past.z}, 2.0f * RISE, &next);
    if (isfinite(met) && looks_down(light, next)) {
        const uint32_t other = light->skins[next].piece - 1u;
        if (search->hanging[next] && piece_hangs(&search->pieces[other]))
            pieces_join(search->pieces, own, other);
        return;
    }
    const float length = motech_vec3_length(along);
    uint32_t closing = 0;
    const MoTechVec3 inside = motech_vec3_sub(middle, motech_vec3_scale(out, UNDER));
    (void)R_LevelLightMeet(light, (const float[3]){inside.x, inside.y - UNDER, inside.z},
                           (const float[3]){past.x, past.y - UNDER, past.z}, &closing);
    search->pieces[own].outline += length;
    search->pieces[own].open += closing == 0 ? length : 0.0f;
}

/** Adds what each piece knows of the outline to the first piece of its platform. */
static void outlines_add(Piece *pieces, size_t count) {
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t first = first_of(pieces, i);
        if (first >= i)
            continue;
        pieces[first].outline += pieces[i].outline;
        pieces[first].open += pieces[i].open;
        pieces[first].drop = fmaxf(pieces[first].drop, pieces[i].drop);
    }
}

/** Numbers the platforms whose outline is open. A piece before its first one never comes up, so each number is there in time. */
static void hangs_number(Piece *pieces, size_t count, R_LevelHangs *out) {
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t first = first_of(pieces, i);
        if (first < i) {
            out->of[i] = out->of[first];
            continue;
        }
        const bool open = pieces[i].open > 0.0f && pieces[i].open >= OPEN_SHARE * pieces[i].outline;
        if (!open || !piece_hangs(&pieces[i]))
            continue;
        out->drops[out->count] = pieces[i].drop;
        out->of[i] = (uint32_t)++out->count;
    }
}

/**
 * Searches the walls. Everything has its room already.
 * @param search The search.
 * @param out Receives the platforms.
 */
static void search_run(const Search *search, R_LevelHangs *out) {
    const R_LevelLight *light = search->light;
    const size_t count = light->bake.piece_count, walls = light->wall_count;
    for (uint32_t i = 0; i < count; ++i)
        search->pieces[i].parent = i;
    for (size_t w = 0; w < walls; ++w)
        if (looks_down(light, w))
            bottom_note(search, w);
    for (size_t w = 0; w < walls; ++w) {
        if (!search->hanging[w] || !piece_hangs(&search->pieces[light->skins[w].piece - 1u]))
            continue;
        for (size_t corner = 0; corner < 3u; ++corner)
            edge_follow(search, w, corner);
    }
    outlines_add(search->pieces, count);
    hangs_number(search->pieces, count, out);
}

int R_LevelHangsFind(const R_LevelLight *light, R_LevelHangs *out) {
    *out = (R_LevelHangs){0};
    const size_t count = light->bake.piece_count, walls = light->wall_count;
    if (count == 0 || walls == 0)
        return MOTECH_OK;
    Piece *pieces = calloc(count, sizeof *pieces);
    uint8_t *hanging = calloc(walls, sizeof *hanging);
    out->of = calloc(count, sizeof *out->of);
    out->drops = calloc(count, sizeof *out->drops);
    const bool searches = pieces && hanging;
    const bool ready = searches && out->of && out->drops;
    if (ready)
        search_run(&(const Search){.light = light, .pieces = pieces, .hanging = hanging}, out);
    else
        R_LevelHangsFree(out);
    free(pieces);
    free(hanging);
    return ready ? MOTECH_OK : MOTECH_ERR_NOMEM;
}

void R_LevelHangsFree(R_LevelHangs *hangs) {
    free(hangs->of);
    free(hangs->drops);
    *hangs = (R_LevelHangs){0};
}
