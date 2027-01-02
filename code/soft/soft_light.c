/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "soft/soft_light.h"

#include "soft/soft_float.h"
#include "soft/soft_sample.h"

/* The lit half of code/sys/shaders/triangle.frag for 16 pixels at once, with its names. What is the
 * same for a whole batch is asked once for a chunk and not for each pixel. The ways along the
 * screen that the shader measures between its pixels come from the triangle itself, since a flat
 * triangle has one face and one turn of its texture. */

/** How a lit draw takes its light. */
typedef enum LitPath {
    LIT_BAKED, /* it keeps its baked shade, and the lights of the frame add to that */
    LIT_RIG,   /* a surface under the rig of a level without a light profile */
    LIT_SELF,  /* a self lit surface under the rig: no light adds to it */
    LIT_LEVEL, /* a surface of a level with a light profile */
    LIT_WALL   /* a baked wall of such a level */
} LitPath;

static constexpr float MOTECH_PI = 3.14159265f;
/** The limits of the weapon in the hand, in linear light. */
static constexpr float WEAPON_CEILING = 0.72f;
static constexpr float WEAPON_SHOTS = 0.35f;
/** The most that one lamp of the level gives a wall that faces it, as a share of full light. */
static constexpr float LAMP_NEAR = 0.72f;
/** The most light of one lamp. */
static constexpr float LIGHT_MOST = 600.0f;
/** What a pickup takes of a light that is not of the level. */
static constexpr float PICKUP_SHOTS = 0.5f;
static constexpr float PICKUP_FLOOR = 0.051f;
static constexpr float PICKUP_TURN = 0.012f;
static constexpr float PICKUP_RIM = 0.18f;
/** The most that the light on a surface with a strong hue is lifted to keep its brightness. */
static constexpr float HUE_GAIN = 1.6f;
static constexpr float SHADOW_REST = 0.65f;
static constexpr float SHADOW_MOST = 0.55f;
/** A normal whose square is less than this is none. */
static constexpr float NO_NORMAL = 0.01f;
/** How bright the eye sees linear red, green and blue, and the same of the colors of the screen. */
static constexpr float EYE[3] = {0.2126f, 0.7152f, 0.0722f};
static constexpr float SCREEN_EYE[3] = {0.299f, 0.587f, 0.114f};

/** 16 points of a surface that is lit. */
typedef struct Surface {
    const Lighting *lighting;
    const LitBlock *block;
    const Fragment *f;
    const LitTriangle *face;
    LitPath path;
    bool weapon, body, pickup; /* a pickup is a body too */
    bool reached;              /* by any light */
    Words on;                  /* the pixels that show and have a normal */
    float ends[2][3];          /* the places of the first and the last of them */
    Lanes3 world;
    Lanes3 given;  /* the normal of the vertices, of any length */
    Lanes3 smooth; /* the side that it shows, without the relief of a map */
    Lanes3 normal; /* with it */
    Lanes3 flat;   /* the flat normal of the face, zero on a body */
    Lanes3 around; /* the baked light of a wall */
    Color open;    /* the share of each light of the level that the walls let through */
} Surface;

/** The light of the lights of a draw on a white surface. */
typedef struct Gathered {
    Lanes3 own;   /* of the lights of the level */
    Lanes3 shots; /* of the others */
    Lanes3 held;  /* what bodies take of the lamps that the bake of a wall holds */
    Floats dark;  /* what bodies hold off a wall of the light that has no tile of its own */
    Floats open;  /* how much of the light of the draw passes the preview itself */
} Gathered;

SOFT_INLINED Lanes3 rgb_of(const Color *color) {
    return (Lanes3){color->c[RED], color->c[GREEN], color->c[BLUE]};
}

SOFT_INLINED Floats seen3(Lanes3 a, const float eye[3]) {
    return a.x * eye[0] + a.y * eye[1] + a.z * eye[2];
}

/** One channel of the piecewise sRGB curve, to linear light. The curve is a fit from 0 to 1, where
 * every color lies. It is at most a hundredth of a step of the screen off. */
SOFT_INLINED Floats to_linear(Floats c) {
    const Floats at = least(c, all_of(1.0f));
    const Floats bent =
        0.000916889519f +
        at *
            (0.0327461027f +
             at * (0.519381821f + at * (0.667160869f + at * (-0.307377756f + at * 0.0872823671f))));
    return pick((Words)(c >= 0.04045f), bent, c * (1.0f / 12.92f));
}

SOFT_INLINED Lanes3 to_linear3(Lanes3 c) {
    return (Lanes3){to_linear(c.x), to_linear(c.y), to_linear(c.z)};
}

/** One channel of that curve, to the screen: a fit over the root, at most a tenth of a step off. */
SOFT_INLINED Floats to_screen(Floats c) {
    const Floats held = hold(c);
    const Floats at = root_of(held);
    const Floats bent =
        -0.0401096642f +
        at * (1.51795173f +
              at * (-1.40274179f + at * (2.0315876f + at * (-1.62367201f + at * 0.517307818f))));
    return pick((Words)(held >= 0.0031308f), bent, held * 12.92f);
}

SOFT_INLINED Lanes3 to_screen3(Lanes3 c) {
    return (Lanes3){to_screen(c.x), to_screen(c.y), to_screen(c.z)};
}

/** Bends bright light under the ceiling and keeps its hue (motech_light_bend). */
SOFT_INLINED Lanes3 light_bend(Lanes3 color, float ceiling) {
    static constexpr float TO_TWO = 1.44269504f; /* e to the power of x is two to that times x */
    const float knee = ceiling * 0.6f;
    const float room = ceiling - knee;
    const Floats peak = peak3(color);
    const Words over = (Words)(peak > knee);
    if (!any_of(over))
        return color;
    const Floats fall = power_of_two((knee - peak) / room * TO_TWO);
    const Floats scale = (knee + room * (1.0f - fall)) / most(peak, all_of(1e-12f));
    return scale3(color, pick(over, scale, all_of(1.0f)));
}

/** One over the length of a vector of this square. */
SOFT_INLINED Floats inverse_root(Floats square) {
    return 1.0f / root_of(most(square, all_of(1e-30f)));
}

/** The lights that a level has of its own, with the lamps of its bake. */
SOFT_INLINED int level_total(const LitBlock *block) {
    return (int)block->rig_sky[3] + (int)block->room[0];
}

SOFT_INLINED int light_total(const LitBlock *block) {
    return (int)block->counts[1] * 65536 + (int)block->counts[0];
}

/** True for the last light of a level with a light profile, which gives no light itself. */
SOFT_INLINED bool is_rest(const LitBlock *block, int light) {
    return block->room[0] > 0.5f && light == level_total(block) - 1;
}

/** What the body of a pass takes of a light (own_share). */
SOFT_INLINED float own_share(const Surface *s, int light) {
    const LitBlock *block = s->block;
    if (s->pickup)
        return light < level_total(block) ? 1.0f : PICKUP_SHOTS;
    const int turn = light - (int)block->counts[3];
    if (turn < 0 || turn > 15)
        return 1.0f;
    return ((uint32_t)block->counts[2] >> (uint32_t)turn & 1u) != 0 ? block->rig_range[1] : 1.0f;
}

/** The share of a light that the walls of the level let through (motech_light_visibility). */
SOFT_INLINED Floats light_visibility(const Surface *s, int light, Lanes3 toward) {
    const LitBlock *block = s->block;
    const Floats faced =
        s->body || s->weapon
            ? all_of(1.0f)
            : pick((Words)(dot3(s->flat, toward) > 0.0f) | (Words)(dot3(s->flat, s->flat) <= 0.0f),
                   all_of(1.0f), all_of(0.0f));
    if (block->level[3] < 0.5f || light >= level_total(block))
        return faced;
    const float share = s->lighting->shares[light];
    if (block->level[3] >= 1.5f)
        return faced * share;
    const uint32_t channel = (uint32_t)(share + 0.5f);
    return channel < CHANNELS ? faced * s->open.c[channel] : all_of(0.0f);
}

/** What a light sends to every point before any shadow. */
typedef struct Reach {
    Words on;
    Lanes3 toward;
    Floats share; /* of the light of its row */
} Reach;

/** Finds where a light reaches (motech_light_reach). */
SOFT_INLINED Reach light_reach(const MoTechLightRow *row, Lanes3 world, Words on) {
    if (row->inverse_range <= 0.0f)
        return (Reach){.on = on,
                       .toward = scale3(lanes3(row->direction), all_of(-1.0f)),
                       .share = all_of(1.0f)};
    const Lanes3 offset = less3(lanes3(row->position), world);
    const Floats square = dot3(offset, offset);
    const Floats far = square * (row->inverse_range * row->inverse_range);
    Reach out = {.on = on & (Words)(far < 1.0f) & (Words)(square > 0.0f)};
    if (!any_of(out.on))
        return out;
    out.toward = scale3(offset, inverse_root(square));
    const Floats window = 1.0f - far * far;
    out.share = window * window;
    if (((uint32_t)row->flags & MOTECH_LIGHT_ROW_CONSTANT_FALLOFF) == 0)
        out.share /= most(square + row->source_radius * row->source_radius, all_of(1e-4f));
    if (row->outer_cosine > -1.5f) {
        const Floats along = -dot3(out.toward, lanes3(row->direction));
        const Floats t =
            hold((along - row->outer_cosine) / fmaxf(row->inner_cosine - row->outer_cosine, 1e-6f));
        out.share *= t * t * (3.0f - 2.0f * t);
    }
    return out;
}

/** The texels of the shadow atlas that one tile covers. */
typedef struct TileTexels {
    const float *depth;
    uint32_t side;
    Floats low[2], high[2];
} TileTexels;

/** One where the atlas holds nothing nearer than a depth. A texel outside the tile is its edge. */
SOFT_INLINED Floats shadow_tap(const TileTexels *texels, Floats x, Floats y, Floats depth) {
    const Words column = (Words)whole(least(most(x, texels->low[0]), texels->high[0]));
    const Words row = (Words)whole(least(most(y, texels->low[1]), texels->high[1]));
    const Words at = row * texels->side + column;
    uint32_t number[CHUNK];
    float stored[CHUNK];
    memcpy(number, &at, sizeof number);
    for (size_t i = 0; i < CHUNK; i++)
        stored[i] = texels->depth[number[i]];
    Floats there;
    memcpy(&there, stored, sizeof there);
    return pick((Words)(there >= depth), all_of(1.0f), all_of(0.0f));
}

/** The share of the taps of an edge that see the light. */
SOFT_INLINED Floats shadow_taps(const TileTexels *texels, uint32_t taps, Floats x, Floats y,
                                Floats depth, float spread) {
    enum { SIDE = 3, NINE = SIDE * SIDE };
    if (taps == 1u)
        return shadow_tap(texels, floor_of(x), floor_of(y), depth);
    if (taps == NINE) {
        Floats lit = all_of(0.0f);
        for (int tap = 0; tap < NINE; tap++)
            lit += shadow_tap(texels, floor_of(x + (float)(tap % SIDE - 1) * spread),
                              floor_of(y + (float)(tap / SIDE - 1) * spread), depth);
        return lit / (float)NINE;
    }
    const Floats left = floor_of(x - 0.5f);
    const Floats top = floor_of(y - 0.5f);
    const Floats across = x - 0.5f - left;
    const Floats down = y - 0.5f - top;
    const Floats over = mix(shadow_tap(texels, left, top, depth),
                            shadow_tap(texels, left + 1.0f, top, depth), across);
    const Floats under = mix(shadow_tap(texels, left, top + 1.0f, depth),
                             shadow_tap(texels, left + 1.0f, top + 1.0f, depth), across);
    return mix(over, under, down);
}

/** The share of its light that one tile lets through (motech_shadow_tile). */
SOFT_INLINED Floats shadow_tile(const Lighting *lighting, const MoTechShadowTile *tile, bool sun,
                                Lanes3 world, Lanes3 normal, Words on) {
    enum { X, Y, Z, W, AXES };
    const float *m = tile->world_to_clip;
    Floats clip[AXES];
    Floats along_normal[AXES];
    for (size_t i = 0; i < AXES; i++) {
        clip[i] = m[i] * world.x + m[4u + i] * world.y + m[8u + i] * world.z + m[12u + i];
        along_normal[i] = m[i] * normal.x + m[4u + i] * normal.y + m[8u + i] * normal.z;
    }
    const Floats w = clip[W];
    for (size_t i = 0; i < AXES; i++)
        clip[i] += along_normal[i] * (tile->normal_offset * w);
    const Floats inverse = 1.0f / most(clip[W], all_of(1e-12f));
    const Floats x = clip[X] * inverse;
    const Floats y = clip[Y] * inverse;
    const Floats z = clip[Z] * inverse;
    const Words held = on & (Words)(w > 0.0f) & (Words)(clip[W] > 0.0f) &
                       (Words)(absolute(x) < 1.0f) & (Words)(absolute(y) < 1.0f) &
                       (Words)(z > 0.0f) & (Words)(z < 1.0f);
    if (!any_of(held))
        return all_of(1.0f);
    const Floats along = sun ? mix(all_of(tile->near_plane), all_of(tile->far_plane), z) : clip[W];
    const Floats strength =
        hold((tile->far_plane - along) / (tile->throw_length * 0.25f)) * tile->strength;
    const float side = (float)lighting->shadows->side;
    const float width = floorf(tile->scale * side + 0.5f);
    TileTexels texels = {.depth = lighting->shadows->depth, .side = lighting->shadows->side};
    for (size_t i = 0; i < 2u; i++) {
        const float low = floorf(tile->offset[i] * side + 0.5f);
        texels.low[i] = all_of(low);
        texels.high[i] = all_of(low + width - 1.0f);
    }
    const Floats at_x = ((x * 0.5f + 0.5f) * tile->scale + tile->offset[0]) * side;
    const Floats at_y = ((y * -0.5f + 0.5f) * tile->scale + tile->offset[1]) * side;
    const Floats lit =
        shadow_taps(&texels, lighting->taps, at_x, at_y, z - tile->depth_bias, tile->softness);
    return pick(held, mix(all_of(1.0f), lit, strength), all_of(1.0f));
}

/** How much of a light passes the casters of its tiles (motech_shadow). */
SOFT_INLINED Floats light_shadow(const Surface *s, const MoTechLightRow *row, Lanes3 normal,
                                 Words on) {
    Floats visible = all_of(1.0f);
    if (s->lighting->shadows == nullptr)
        return visible;
    const size_t first = (size_t)row->first_tile;
    for (size_t t = first; t < first + (size_t)row->tile_count; t++) {
        const MoTechShadowTile *tile = &s->lighting->set->tiles[t];
        const Lanes3 away = less3(s->world, lanes3(tile->ball));
        const Words inside = on & (Words)(dot3(away, away) < tile->ball_square);
        if (any_of(inside) &&
            Soft_ShadowFalls(s->lighting->shadows, tile, t, s->ends[0], s->ends[1]))
            visible *= shadow_tile(s->lighting, tile, row->inverse_range <= 0.0f, s->world, normal,
                                   inside);
    }
    return visible;
}

/** What a wall takes of the light that a light of the level sends it (lamp_share). */
SOFT_INLINED Floats lamp_share(const Surface *s, int light, const MoTechLightRow *row,
                               Lanes3 reach) {
    const LitBlock *block = s->block;
    const bool lamp = light < level_total(block) && row->inverse_range > 0.0f;
    const bool carried = s->body || s->weapon;
    if (!lamp || carried)
        return all_of(1.0f);
    float exposure = 1.0f;
    if (s->path != LIT_RIG)
        exposure = block->level[1] * (s->path == LIT_WALL ? 1.0f : block->room[1]);
    const Floats brightest = peak3(reach) * (exposure / MOTECH_PI);
    return least(LAMP_NEAR / most(brightest, all_of(1e-6f)), all_of(1.0f));
}

/** A wall nearer than a metre, 50 units, takes a shot as if it were a metre away. */
SOFT_INLINED Floats shot_share(const Surface *s, const MoTechLightRow *row) {
    static constexpr float METRE = 2500.0f;
    const Lanes3 offset = less3(lanes3(row->position), s->world);
    const float size = row->source_radius * row->source_radius;
    return least((dot3(offset, offset) + size) / (METRE + size), all_of(1.0f));
}

/** Which of the lights of a draw a light is. */
typedef struct LightKind {
    int light;
    bool shot, own;
} LightKind;

/** Adds the light of one light that reaches the surface. facing is the cosine of its angle. */
SOFT_INLINED void add_light(const Surface *s, LightKind kind, const MoTechLightRow *row,
                            const Reach *reach, Floats facing, Gathered *sum) {
    const Lanes3 arrives = scale3(lanes3(row->radiance), reach->share);
    Lanes3 whole_light = scale3(arrives, facing * own_share(s, kind.light));
    Words on = reach->on;
    Floats reaches;
    bool sun = false;
    if (kind.shot || kind.own) {
        reaches = light_visibility(s, kind.light, reach->toward);
        if (!kind.shot) {
            whole_light = scale3(whole_light, lamp_share(s, kind.light, row, arrives));
            sun = row->inverse_range <= 0.0f;
        } else if (s->path == LIT_WALL && !s->weapon) {
            whole_light = scale3(whole_light, shot_share(s, row));
        }
    } else {
        /* The bake holds no visibility of its lamps. Where it is darker than the lamp alone would
         * make it, a wall is between. */
        on &= ~(Words)(dot3(s->flat, reach->toward) < 0.0f);
        reaches = smooth_step(all_of(0.4f), all_of(0.8f),
                              seen3(s->around, EYE) / most(seen3(whole_light, EYE), all_of(1e-7f)));
    }
    if (!sun)
        on &= (Words)(reaches > 0.0f);
    if (!any_of(on))
        return;
    /* A body looks the shadows of its own lights up along its smooth side, or each bump would push
     * its lookup another way. */
    const bool smooth = !kind.shot && s->path != LIT_WALL && s->path != LIT_BAKED;
    const Floats visible = light_shadow(s, row, smooth ? s->smooth : s->normal, on);
    const Floats shown = pick(on, visible, all_of(0.0f));
    const Floats hidden = pick(on, 1.0f - visible, all_of(0.0f));
    const Floats top = all_of(LIGHT_MOST);
    const Lanes3 given = {least(whole_light.x * reaches, top), least(whole_light.y * reaches, top),
                          least(whole_light.z * reaches, top)};
    if (kind.shot) {
        sum->shots = add3(sum->shots, scale3(given, shown));
    } else if (kind.own) {
        sum->own = add3(sum->own, scale3(given, shown));
        if (sun)
            sum->own = add3(sum->own, scale3(lanes3(s->block->rig_tint), facing * hidden));
    } else if (is_rest(s->block, kind.light)) {
        sum->dark = pick(on, hidden * reaches, sum->dark);
    } else {
        sum->held = add3(sum->held, scale3(given, hidden));
    }
}

/** True for a light that gives the surface nothing, whatever its pixels are. */
SOFT_INLINED bool gives_nothing(const Surface *s, LightKind kind, const MoTechLightRow *row) {
    if (s->lighting->still && (size_t)kind.light >= s->lighting->set->rig_count)
        return true;
    if (s->path == LIT_BAKED)
        return !kind.shot;
    if (s->path != LIT_WALL && is_rest(s->block, kind.light))
        return true;
    /* A lamp of the bake changes a wall only where a body casts from it. */
    const bool held = !kind.shot && !kind.own;
    return held && row->tile_count < 0.5f;
}

/** How much of the light of the draw passes a preview that shades itself. Its tile holds that light
 * off the preview. */
SOFT_INLINED Floats preview_open(const Surface *s) {
    const LitBlock *block = s->block;
    const int row = (int)block->own_direction[3];
    const Floats open = all_of(1.0f);
    if (block->own_diffuse[3] <= 0.5f || row <= 0)
        return open;
    const Words on = s->on & (Words)(dot3(s->given, lanes3(block->own_direction)) > 0.0f);
    if (!any_of(on))
        return open;
    const Lanes3 along = scale3(s->given, inverse_root(dot3(s->given, s->given)));
    return pick(on, light_shadow(s, &s->lighting->set->lights[row - 1], along, on), open);
}

/** Adds the light of one light, when it reaches the surface. */
SOFT_INLINED void gather_light(const Surface *s, LightKind kind, Gathered *sum) {
    const MoTechLightRow *row = &s->lighting->set->lights[kind.light];
    if (gives_nothing(s, kind, row))
        return;
    if (!(fmaxf(row->radiance[0], fmaxf(row->radiance[1], row->radiance[2])) > 0.0f))
        return;
    Reach reach = light_reach(row, s->world, s->on);
    const Floats facing = dot3(s->normal, reach.toward);
    reach.on &= (Words)(facing > 0.0f) & (Words)(reach.share > 0.0f);
    if (any_of(reach.on))
        add_light(s, kind, row, &reach, facing / MOTECH_PI, sum);
}

/** Adds up the lights that reach the surface: as own up to own_end, and as shots from shots_first
 * on (gather_lights). */
SOFT_INLINED Gathered gather_lights(const Surface *s, int own_end, int shots_first) {
    const LitBlock *block = s->block;
    Gathered sum = {.open = preview_open(s)};
    const int lights = light_total(block);
    const Lighting *lighting = s->lighting;
    for (size_t word = 0; word < lighting->mark_words; word++)
        for (uint32_t left = lighting->marks[s->face->marks + word]; left != 0; left &= left - 1u) {
            const int light = (int)Soft_MarkedLight(lighting, word, left);
            const LightKind kind = {.light = light,
                                    .shot = light >= shots_first && light < lights,
                                    .own = light < own_end};
            gather_light(s, kind, &sum);
        }
    return sum;
}

/** The texels of a normal map under the filter that every normal map has. */
SOFT_INLINED Lanes3 relief_texel(const Surface *s, const SoftImage *image, const Place *at) {
    const Fragment *f = s->f;
    const float here[3] = {f->w[CHUNK / 2], f->at.u[CHUNK / 2], f->at.v[CHUNK / 2]};
    const Color texel = sample_smooth(level_near(f->triangle, image, f->paint->shift, here),
                                      &f->paint->state.sampler, at);
    return rgb_of(&texel);
}

/** The normal that the map gives a surface with the normal N (surface_normal). */
SOFT_INLINED Lanes3 surface_normal(const Surface *s, Lanes3 N) {
    const Lighting *lighting = s->lighting;
    if (s->block->own_ambient[3] < 0.5f)
        return N;
    const Paint *paint = s->f->paint;
    const Place at = {s->f->at.u * paint->shift[0], s->f->at.v * paint->shift[1]};
    Lanes3 texel = relief_texel(s, lighting->normal, &at);
    if (paint->share > 0.0f)
        texel = mix3(texel, relief_texel(s, lighting->next_normal, &at), all_of(paint->share));
    const Lanes3 tilt = {(texel.x * 255.0f - 128.0f) / 127.0f, (texel.y * 255.0f - 128.0f) / 127.0f,
                         (texel.z * 255.0f - 128.0f) / 127.0f};
    const LitTriangle *face = s->face;
    const Lanes3 first = lanes3(face->edge[0]);
    const Lanes3 r1 = cross3(lanes3(face->edge[1]), N);
    const Lanes3 r2 = cross3(N, first);
    const Floats turned = dot3(first, r1);
    const Floats side = pick((Words)(turned < 0.0f), all_of(-1.0f), all_of(1.0f));
    const float u = paint->shift[0];
    const float v = paint->shift[1];
    const Lanes3 right = scale3(
        add3(scale3(r1, all_of(face->turn[0][0] * u)), scale3(r2, all_of(face->turn[1][0] * u))),
        side);
    const Lanes3 up = scale3(
        add3(scale3(r1, all_of(face->turn[0][1] * v)), scale3(r2, all_of(face->turn[1][1] * v))),
        -side);
    const Floats longest = most(dot3(right, right), dot3(up, up));
    const Floats scale = inverse_root(longest);
    const Lanes3 mapped =
        add3(scale3(right, tilt.x * scale), add3(scale3(up, tilt.y * scale), scale3(N, tilt.z)));
    const Floats square = dot3(mapped, mapped);
    const Words holds = (Words)(longest >= 1e-24f) & (Words)(square > 1e-6f);
    return pick3(holds, scale3(mapped, inverse_root(square)), N);
}

/** What a pixel beside each lane holds: its place, and the brightness of its texel. */
typedef struct Beside {
    Lanes3 world;
    Floats height;
} Beside;

/** Reads the pixels a step away, by lane across or for all of them down. */
SOFT_INLINED Beside read_beside(const Surface *s, Floats across, float down) {
    const Triangle *t = s->f->triangle;
    const LitTriangle *face = s->face;
    Fragment f = *s->f;
    const Floats inverse = 1.0f / f.w;
    const Floats next = inverse + t->across[AT_INVERSE] * across + t->down[AT_INVERSE] * down;
    f.w = 1.0f / most(next, all_of(LEAST_W));
    f.at.u = (f.at.u * inverse + t->across[AT_U] * across + t->down[AT_U] * down) * f.w;
    f.at.v = (f.at.v * inverse + t->across[AT_V] * across + t->down[AT_V] * down) * f.w;
    const Color texel = surface_texel(&f);
    const Floats here[3] = {s->world.x, s->world.y, s->world.z};
    Floats there[3];
    for (size_t i = 0; i < 3u; i++)
        there[i] = (here[i] * inverse + face->across[i] * across + face->down[i] * down) * f.w;
    return (Beside){{there[0], there[1], there[2]}, seen3(rgb_of(&texel), SCREEN_EYE)};
}

/** Tilts the normal as if the brightness of the texture were height (bump_normal). The shader
 * measures between the two pixels of a pair, so these are the same pairs. */
SOFT_INLINED Lanes3 bump_normal(const Surface *s, Lanes3 N, Floats height) {
    const Words odd = (s->f->x + (Words)lane_numbers) & 1u;
    const Floats across = pick((Words)(odd == 0u), all_of(1.0f), all_of(-1.0f));
    const float down = (s->f->y & 1u) == 0 ? 1.0f : -1.0f;
    const Beside right = read_beside(s, across, 0.0f);
    const Beside below = read_beside(s, all_of(0.0f), down);
    const Lanes3 dpdx = scale3(less3(right.world, s->world), across);
    const Lanes3 dpdy = scale3(less3(below.world, s->world), all_of(down));
    const Lanes3 r1 = cross3(dpdy, N);
    const Lanes3 r2 = cross3(N, dpdx);
    const Floats det = dot3(dpdx, r1);
    const Floats side = pick((Words)(det < 0.0f), all_of(-4.0f), all_of(4.0f));
    const Lanes3 gradient = add3(scale3(r1, (right.height - height) * across * side),
                                 scale3(r2, (below.height - height) * down * side));
    const Lanes3 bumped = less3(scale3(N, absolute(det)), gradient);
    const Floats square = dot3(bumped, bumped);
    return pick3((Words)(square > 1e-12f), scale3(bumped, inverse_root(square)), N);
}

/** The light of the draw on a surface with the normal N, of whose light from one side a share
 * arrives (own_light). */
SOFT_INLINED Lanes3 own_light(const LitBlock *block, Lanes3 N, Floats open) {
    const Floats facing = most(dot3(N, lanes3(block->own_direction)), all_of(0.0f)) * open;
    const Floats one = all_of(1.0f);
    return (Lanes3){least(block->own_ambient[0] + block->own_diffuse[0] * facing, one),
                    least(block->own_ambient[1] + block->own_diffuse[1] * facing, one),
                    least(block->own_ambient[2] + block->own_diffuse[2] * facing, one)};
}

/** The relief of a surface whose light is in its color already, and the shadow that a preview casts
 * on itself (relief). */
SOFT_INLINED Lanes3 relief(const Surface *s, Lanes3 shaded, Floats open) {
    static constexpr float LEAST = 0.02f;
    const Lanes3 N = scale3(s->given, inverse_root(dot3(s->given, s->given)));
    const Lanes3 mapped = own_light(s->block, surface_normal(s, N), open);
    const Lanes3 plain = own_light(s->block, N, all_of(1.0f));
    return (Lanes3){shaded.x * (mapped.x + LEAST) / (plain.x + LEAST),
                    shaded.y * (mapped.y + LEAST) / (plain.y + LEAST),
                    shaded.z * (mapped.z + LEAST) / (plain.z + LEAST)};
}

/** How much of a cell of the outline of a preview its body covers (outline_cell). */
SOFT_INLINED Floats outline_cell(const float *cells, Floats x, Floats y) {
    enum { SIDE = 64 };
    const Floats last = all_of((float)(SIDE - 1));
    const Words column = (Words)whole(least(most(x, all_of(0.0f)), last));
    const Words row = (Words)whole(least(most(y, all_of(0.0f)), last));
    const Words at = row * SIDE + column;
    Floats out;
    for (size_t i = 0; i < CHUNK; i++)
        out[i] = cells[at[i]];
    return out;
}

/** The same at any place, softly between the cells (outline_covered). */
SOFT_INLINED Floats outline_covered(const float *cells, Floats x, Floats y) {
    const Floats left = floor_of(x - 0.5f);
    const Floats top = floor_of(y - 0.5f);
    const Floats across = x - 0.5f - left;
    return mix(mix(outline_cell(cells, left, top), outline_cell(cells, left + 1.0f, top), across),
               mix(outline_cell(cells, left, top + 1.0f),
                   outline_cell(cells, left + 1.0f, top + 1.0f), across),
               y - 0.5f - top);
}

/** How open the background is beside a surface with the normal N (outline_open). */
SOFT_INLINED Floats outline_open(const Surface *s, Lanes3 N, Lanes3 V) {
    enum { ACROSS = 0, UP = 4, DEPTH = 8, STEP = 12, CELLS = 16, PLACES = 3 };
    const float *rows = (const float *)&s->lighting->set->lights[(size_t)s->block->fade[1]];
    const Floats depth = dot3(lanes3(rows + DEPTH), s->world) + rows[DEPTH + 3];
    const Floats x = (dot3(lanes3(rows + ACROSS), s->world) + rows[ACROSS + 3]) / depth;
    const Floats y = (dot3(lanes3(rows + UP), s->world) + rows[UP + 3]) / depth;
    const Lanes3 side = less3(N, scale3(V, dot3(N, V)));
    const Floats turned = dot3(lanes3(rows + DEPTH), side);
    Floats way_x = dot3(lanes3(rows + ACROSS), side) - x * turned;
    Floats way_y = dot3(lanes3(rows + UP), side) - y * turned;
    const Floats square = way_x * way_x + way_y * way_y;
    const Floats scale = inverse_root(square) * rows[STEP];
    way_x *= scale;
    way_y *= scale;
    Floats covered = all_of(0.0f);
    for (int far = 1; far <= PLACES; far++)
        covered = most(
            covered, outline_covered(rows + CELLS, x + way_x * (float)far, y + way_y * (float)far));
    const Floats open = 1.0f - smooth_step(all_of(0.15f), all_of(0.6f), covered);
    return pick((Words)(square < 1e-12f), all_of(0.0f), open);
}

/** The light behind a preview on a surface that is shaded already (behind_light). */
SOFT_INLINED Lanes3 behind_light(const Surface *s, Lanes3 shaded, Lanes3 tex, Lanes3 N, Lanes3 V) {
    static constexpr float COOL_EDGE[3] = {0.70f, 0.86f, 1.0f};
    const Floats edge = 1.0f - absolute(dot3(N, V));
    const Floats behind = dot3(N, lanes3(s->block->own_behind));
    Floats amount =
        s->block->own_behind[3] * edge * edge * smooth_step(all_of(0.0f), all_of(0.5f), behind);
    const Words shows = s->on & (Words)(amount > 0.0f);
    if (!any_of(shows))
        return shaded;
    amount = pick(shows, amount * outline_open(s, N, V), all_of(0.0f));
    const Lanes3 tone = mix3(tex, lanes3(COOL_EDGE), all_of(0.7f));
    return (Lanes3){shaded.x + (1.0f - shaded.x) * tone.x * amount,
                    shaded.y + (1.0f - shaded.y) * tone.y * amount,
                    shaded.z + (1.0f - shaded.z) * tone.z * amount};
}

/** The most light of shots on the weapon in the hand. */
SOFT_INLINED float weapon_shots_most(const LitBlock *block) {
    return WEAPON_SHOTS + block->rig_range[0];
}

/** What the shots leave on the weapon in a level without a light profile (weapon_shots). */
SOFT_INLINED Lanes3 weapon_shots(const LitBlock *block, Lanes3 light, Lanes3 albedo) {
    return by3(albedo, light_bend(light, weapon_shots_most(block)));
}

/** What the shots leave on the weapon in a level with one (weapon_flash.glsl). */
SOFT_INLINED Lanes3 weapon_flash(Lanes3 room, Lanes3 shots, float top) {
    static constexpr float SHARE = 0.4f;
    static constexpr float LEAST = 0.02f;
    static constexpr float NO_HUE = 0.0001f;
    const Floats flash = seen3(shots, EYE);
    const Floats limit = least(most(SHARE * seen3(room, EYE), all_of(LEAST)), all_of(top));
    const Lanes3 hue = by3(add3(room, gray3(all_of(NO_HUE))), shots);
    const Floats lift = limit * flash / most((limit + flash) * seen3(hue, EYE), all_of(1e-12f));
    return scale3(hue, lift);
}

/** The least that the weapon in the hand shows (weapon_floor). */
SOFT_INLINED Lanes3 weapon_floor(const Surface *s, Lanes3 color, Lanes3 tex) {
    const Floats square = dot3(s->given, s->given);
    const Lanes3 to_eye = less3(lanes3(s->block->camera_pos), s->world);
    const Floats turned = absolute(dot3(s->given, to_eye)) * inverse_root(square) *
                          inverse_root(dot3(to_eye, to_eye));
    const Floats facing = pick((Words)(square > NO_NORMAL), turned, all_of(1.0f));
    const Floats away = 1.0f - facing;
    const Floats rim = 0.26f + 0.30f * (away * away * away);
    const Lanes3 vertex = rgb_of(&s->f->vertex);
    const Floats peak = peak3(vertex) + 0.01f;
    const Floats from[3] = {vertex.x, vertex.y, vertex.z};
    const Floats texel[3] = {tex.x, tex.y, tex.z};
    const Floats in[3] = {color.x, color.y, color.z};
    Floats out[3];
    for (size_t c = 0; c < 3u; c++) {
        const Floats room = mix(all_of(1.0f), (from[c] + 0.01f) / peak, all_of(0.45f));
        const Floats floor = mix(texel[c], all_of(1.0f), all_of(0.3f)) * room * rim;
        out[c] =
            pick((Words)(in[c] >= 2.0f * floor), in[c], floor + in[c] * in[c] / (4.0f * floor));
    }
    return (Lanes3){out[0], out[1], out[2]};
}

/** The tint of the light around a pickup, at one brightness for every tint (pickup_tint). */
SOFT_INLINED Lanes3 pickup_tint(const float light[3]) {
    const float top = fmaxf(light[0], fmaxf(light[1], light[2])) + 1e-4f;
    float tint[3];
    for (size_t c = 0; c < 3u; c++)
        tint[c] = 1.0f + ((light[c] + 1e-4f) / top - 1.0f) * 0.6f;
    const float seen = tint[0] * EYE[0] + tint[1] * EYE[1] + tint[2] * EYE[2];
    return scale3(lanes3(tint), all_of(1.0f / seen));
}

/** The light from all sides on a pickup, which has a floor (pickup_floor). */
SOFT_INLINED Lanes3 pickup_floor(Lanes3 light, Lanes3 N, Lanes3 tint) {
    const Floats lacks = most(PICKUP_FLOOR + PICKUP_TURN * N.y - seen3(light, EYE), all_of(0.0f));
    return add3(light, scale3(tint, lacks));
}

/** The weak light around a body on a surface with the normal N (air_light). */
SOFT_INLINED Lanes3 air_light(const LitBlock *block, Lanes3 N) {
    const Floats side[3] = {N.x, N.y, N.z};
    Lanes3 sum = gray3(all_of(0.0f));
    for (size_t axis = 0; axis < 3u; axis++) {
        const Words back = (Words)(side[axis] < 0.0f);
        const Lanes3 air =
            pick3(back, lanes3(block->air[axis * 2u + 1u]), lanes3(block->air[axis * 2u]));
        sum = add3(sum, scale3(air, side[axis] * side[axis]));
    }
    return sum;
}

/** The light from all sides of the rig (motech_light_ambient). */
SOFT_INLINED Lanes3 rig_ambient(const LitBlock *block, Lanes3 N) {
    return mix3(lanes3(block->rig_ground), lanes3(block->rig_sky), N.y * 0.5f + 0.5f);
}

/** The lamps and the baked light on a wall, with the shadows of the bodies (wall_light). */
SOFT_INLINED Lanes3 wall_light(const Gathered *light, Lanes3 around) {
    const Lanes3 left = {around.x - least(light->held.x, around.x * SHADOW_MOST),
                         around.y - least(light->held.y, around.y * SHADOW_MOST),
                         around.z - least(light->held.z, around.z * SHADOW_MOST)};
    return scale3(add3(left, light->own), 1.0f - SHADOW_REST * light->dark);
}

/** The brightest that a lit surface shows (surface_ceiling). */
SOFT_INLINED float surface_ceiling(const Surface *s) {
    const float ceiling = s->block->rig_ground[3];
    return s->weapon || s->pickup ? fminf(ceiling, WEAPON_CEILING) : ceiling;
}

/** The light that the outline of a body or of a pickup takes, before its texture. */
SOFT_INLINED Lanes3 rim_light(const Surface *s, Lanes3 N, Lanes3 V, Lanes3 tint) {
    const LitBlock *block = s->block;
    if (s->pickup) {
        const Floats side = 1.0f - most(dot3(N, V), all_of(0.0f));
        return scale3(tint, PICKUP_RIM * side * side * side);
    }
    const Floats edge = 1.0f - hold(dot3(N, V));
    const Floats facing = most(-dot3(N, lanes3(block->rig_rim_aim)), all_of(0.0f));
    return scale3(lanes3(block->rig_rim), 0.5f * edge * edge * edge * facing);
}

/** The color of a surface on its way through the light. */
typedef struct Paints {
    Lanes3 albedo, around, tint, rim;
} Paints;

/** The own color of a surface under the rig, and the light around it. */
SOFT_INLINED void paint_rig(const Surface *s, bool textured, Lanes3 tex, Paints *out) {
    const LitBlock *block = s->block;
    Floats open = all_of(1.0f);
    if (textured) {
        const Lanes3 vertex = rgb_of(&s->f->vertex);
        const Floats peak = peak3(vertex);
        /* A near black color states no hue, so the hue fades to white. */
        Lanes3 hue = scale3(add3(vertex, gray3(all_of(0.04f))), 1.0f / (peak + 0.04f));
        if (s->weapon)
            hue = mix3(hue, gray3(seen3(hue, SCREEN_EYE)), all_of(0.5f));
        else
            hue = scale3(hue, least(1.0f / seen3(hue, EYE), all_of(HUE_GAIN)));
        out->albedo = mix3(by3(tex, hue), lanes3(block->tint), all_of(block->tint[3]));
        if (!s->weapon)
            open = mix(all_of(0.3f), all_of(1.0f), smooth_step(all_of(0.0f), all_of(0.4f), peak));
    }
    out->around = scale3(rig_ambient(block, s->normal), open);
    if (!s->pickup)
        return;
    /* This light is added as the screen has it, so the floor goes there and back. */
    const Lanes3 sides =
        add3(to_linear3(lanes3(block->rig_sky)), to_linear3(lanes3(block->rig_ground)));
    out->tint = pickup_tint((const float[3]){sides.x[0], sides.y[0], sides.z[0]});
    out->around = to_screen3(pickup_floor(to_linear3(out->around), s->normal, out->tint));
}

/** The light around a body of a level with a light profile. */
SOFT_INLINED void paint_level(const Surface *s, float exposure, Paints *out) {
    const LitBlock *block = s->block;
    out->around = air_light(block, s->normal);
    if (!s->pickup)
        return;
    float sides[3] = {0};
    for (size_t i = 0; i < 6u; i++)
        for (size_t c = 0; c < 3u; c++)
            sides[c] += block->air[i][c];
    out->tint = pickup_tint(sides);
    out->around = scale3(pickup_floor(scale3(out->around, all_of(exposure)), s->normal, out->tint),
                         all_of(1.0f / fmaxf(exposure, 1e-6f)));
}

/** All light on a surface under the rig, which the screen has as it is. */
SOFT_INLINED Lanes3 show_rig(const Surface *s, const Gathered *light, const Paints *paints) {
    Lanes3 color = by3(paints->albedo, add3(paints->around, light->own));
    if (s->weapon)
        color =
            scale3(add3(color, weapon_shots(s->block, light->shots, paints->albedo)), all_of(0.7f));
    if (s->pickup) {
        color = scale3(color, 1.0f / most(peak3(color), all_of(1.0f)));
        color = to_screen3(add3(to_linear3(color), by3(paints->rim, to_linear3(paints->albedo))));
    } else {
        color = add3(color, by3(paints->rim, paints->albedo));
    }
    return light_bend(color, surface_ceiling(s));
}

/** All light on a surface of a level with a light profile, under the exposure. */
SOFT_INLINED Lanes3 show_level(const Surface *s, const Gathered *light, const Paints *paints,
                               float exposure) {
    const Lanes3 around =
        s->path == LIT_WALL ? wall_light(light, paints->around) : add3(paints->around, light->own);
    Lanes3 sum = around;
    Lanes3 beside = gray3(all_of(0.0f)); /* what the exposure leaves alone */
    if (s->weapon)
        beside = weapon_flash(scale3(around, all_of(exposure)),
                              scale3(light->shots, all_of(s->block->level[1])),
                              weapon_shots_most(s->block));
    else
        sum = add3(sum, light->shots);
    if (s->pickup)
        beside = paints->rim;
    else
        sum = add3(sum, paints->rim);
    const Lanes3 whole_light = add3(scale3(sum, all_of(exposure)), beside);
    return to_screen3(light_bend(by3(paints->albedo, whole_light), surface_ceiling(s)));
}

/** The color of a lit surface (lit_surface). tex is its texel and shaded its color before any
 * light.
 */
SOFT_INLINED Lanes3 lit_surface(const Surface *s, const Gathered *light, Lanes3 tex,
                                Lanes3 shaded) {
    const LitBlock *block = s->block;
    const bool textured = block->combiner[0] < 0.5f;
    const float exposure = block->level[1] * (s->path == LIT_WALL ? 1.0f : block->room[1]);
    const Lanes3 to_eye = less3(lanes3(block->camera_pos), s->world);
    const Floats away = dot3(to_eye, to_eye);
    const Lanes3 up = {all_of(0.0f), all_of(1.0f), all_of(0.0f)};
    const Lanes3 V = pick3((Words)(away > 1e-6f), scale3(to_eye, inverse_root(away)), up);
    if (block->own_diffuse[3] > 0.5f)
        shaded = pick3(s->on, relief(s, shaded, light->open), shaded);
    if (block->own_behind[3] > 0.0f)
        shaded = behind_light(s, shaded, tex, s->normal, V);
    if (s->path == LIT_SELF)
        return shaded;
    Paints paints = {.albedo = tex, .around = s->around, .tint = gray3(all_of(1.0f))};
    if (s->path == LIT_RIG)
        paint_rig(s, textured, tex, &paints);
    else if (s->path == LIT_LEVEL)
        paint_level(s, exposure, &paints);
    if (!textured)
        paints.albedo = shaded;
    if (s->path == LIT_BAKED) {
        /* The sum bends toward white and never reaches it, so no pool of light goes flat. */
        const Lanes3 added = s->weapon ? weapon_shots(block, light->shots, paints.albedo)
                                       : light_bend(by3(paints.albedo, light->shots), 0.9f);
        return add3(shaded, by3(added, less3(gray3(all_of(1.0f)), shaded)));
    }
    if (s->path >= LIT_LEVEL) {
        if (textured && s->path != LIT_WALL)
            paints.albedo = by3(paints.albedo, rgb_of(&s->f->vertex));
        paints.albedo =
            to_linear3(mix3(paints.albedo, lanes3(block->tint), all_of(block->tint[3])));
    }
    if (s->body)
        paints.rim = pick3(s->on, rim_light(s, s->normal, V, paints.tint), gray3(all_of(0.0f)));
    return s->path == LIT_RIG ? show_rig(s, light, &paints)
                              : show_level(s, light, &paints, exposure);
}

/** Reads the baked light of a wall, and the share of each light when any light reaches it. */
SOFT_INLINED void read_bake(Surface *s) {
    static const R_SamplerState edge = {.wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP};
    const Place at = {s->f->vertex.c[RED], s->f->vertex.c[GREEN]};
    const Color stored = sample_smooth(&s->lighting->bake_light->level[0], &edge, &at);
    const Lanes3 root = rgb_of(&stored);
    s->around = scale3(by3(root, root), all_of(s->block->level[2]));
    if (s->reached)
        s->open = sample_smooth(&s->lighting->bake_visibility->level[0], &edge, &at);
}

/** Places the pixels of a chunk in the space of the lights. */
SOFT_INLINED void place_surface(Surface *s) {
    const Fragment *f = s->f;
    const LitTriangle *face = s->face;
    const Floats right = (float)f->x + 0.5f - f->triangle->from.x + lane_places;
    const float down = (float)f->y + 0.5f - f->triangle->from.y;
    Floats value[LIT_VALUES];
    for (size_t i = 0; i < LIT_VALUES; i++)
        value[i] = (face->from[i] + face->down[i] * down + face->across[i] * right) * f->w;
    s->world = (Lanes3){value[AT_WORLD], value[AT_WORLD + 1], value[AT_WORLD + 2]};
    s->given = (Lanes3){value[AT_NORMAL], value[AT_NORMAL + 1], value[AT_NORMAL + 2]};
}

/** Finds the places of the first and of the last pixel that is lit. All others lie between them, as
 * the pixels of a row do in the world too. */
SOFT_INLINED void find_ends(Surface *s) {
    uint32_t first = CHUNK - 1u;
    uint32_t last = 0;
    for (uint32_t i = 0; i < CHUNK; i++)
        if (s->on[i] != 0) {
            first = i < first ? i : first;
            last = i;
        }
    const uint32_t at[2] = {first, last};
    for (size_t end = 0; end < 2u; end++) {
        s->ends[end][0] = s->world.x[at[end]];
        s->ends[end][1] = s->world.y[at[end]];
        s->ends[end][2] = s->world.z[at[end]];
    }
}

/** Finds the normals of the surface: the smooth one, that of its face and that of its map. */
SOFT_INLINED void turn_surface(Surface *s, Lanes3 tex) {
    const LitBlock *block = s->block;
    const Floats square = dot3(s->given, s->given);
    s->on = s->f->live & (Words)(square >= NO_NORMAL);
    if (s->lighting->shadows != nullptr)
        find_ends(s);
    const bool turned = s->path >= LIT_LEVEL || s->path == LIT_RIG;
    s->smooth = scale3(s->given, inverse_root(square) * (turned ? block->rig_fog[3] : 1.0f));
    if (!s->body && !s->weapon) {
        const Lanes3 flat = lanes3(s->face->side);
        const Floats side =
            pick((Words)(dot3(flat, s->smooth) < 0.0f), all_of(-1.0f), all_of(1.0f));
        s->flat = scale3(flat, side);
    }
    Lanes3 N = s->smooth;
    /* A wall that no light reaches shows its bake alone, whatever its normal is. */
    if (s->path != LIT_WALL || s->reached)
        N = surface_normal(s, N);
    const bool bumped = block->rig_range[2] > 0.5f && !s->weapon;
    const bool textured = block->combiner[0] < 0.5f && block->own_ambient[3] < 0.5f;
    if (s->path == LIT_RIG && bumped && textured)
        N = bump_normal(s, N, seen3(tex, SCREEN_EYE));
    const Lanes3 up = {all_of(0.0f), all_of(1.0f), all_of(0.0f)};
    s->normal = pick3(s->on, N, up);
}

/** The place of a pixel of a row in the space of the lights. */
static void place_pixel(const Triangle *triangle, const LitTriangle *face, uint32_t x, uint32_t y,
                        float out[3]) {
    const float right = (float)x + 0.5f - triangle->from.x;
    const float down = (float)y + 0.5f - triangle->from.y;
    const float inverse = triangle->from.value[AT_INVERSE] + triangle->across[AT_INVERSE] * right +
                          triangle->down[AT_INVERSE] * down;
    const float w = 1.0f / fmaxf(inverse, LEAST_W);
    for (size_t i = 0; i < 3u; i++)
        out[i] = (face->from[i] + face->across[i] * right + face->down[i] * down) * w;
}

/** True when a box comes into the ball around what a square of the atlas shades. */
static bool ball_meets(const MoTechShadowTile *tile, const MoTechLightBox *box) {
    const float low[3] = {box->low.x, box->low.y, box->low.z};
    const float high[3] = {box->high.x, box->high.y, box->high.z};
    float square = 0.0f;
    for (size_t axis = 0; axis < 3u; axis++) {
        const float middle = tile->ball[axis];
        const float off = fmaxf(fmaxf(low[axis] - middle, middle - high[axis]), 0.0f);
        square += off * off;
    }
    return square < tile->ball_square;
}

/** True when the shadow of any square of a light can fall on the stretch from a to b. */
static bool light_falls(const Lighting *lighting, const MoTechLightRow *row,
                        const MoTechLightBox *box, const float a[3], const float b[3]) {
    const size_t first = (size_t)row->first_tile;
    for (size_t t = first; t < first + (size_t)row->tile_count; t++) {
        const MoTechShadowTile *tile = &lighting->set->tiles[t];
        if (tile->strength > 0.0f && ball_meets(tile, box) &&
            Soft_ShadowFalls(lighting->shadows, tile, t, a, b))
            return true;
    }
    return false;
}

bool Soft_IsStirred(const Canvas *canvas, const Triangle *triangle, const Span *span) {
    const LitTriangle *face = &canvas->faces[triangle->face];
    const Lighting *lighting = &canvas->lightings[triangle->whole->lighting - 1u];
    float a[3];
    float b[3];
    /* The pixels lie on a straight line in the world too, so its ends bound them. */
    place_pixel(triangle, face, span->start, span->y, a);
    place_pixel(triangle, face, span->end - 1u, span->y, b);
    const MoTechLightBox box = {.low = {fminf(a[0], b[0]), fminf(a[1], b[1]), fminf(a[2], b[2])},
                                .high = {fmaxf(a[0], b[0]), fmaxf(a[1], b[1]), fmaxf(a[2], b[2])}};
    const size_t level = (size_t)level_total(&lighting->block);
    const uint32_t *stirs = lighting->marks + face->marks + lighting->mark_words;
    for (size_t word = 0; word < lighting->mark_words; word++)
        for (uint32_t left = stirs[word]; left != 0; left &= left - 1u) {
            const size_t light = Soft_MarkedLight(lighting, word, left);
            const MoTechLightRow *row = &lighting->set->lights[light];
            if (light >= level ? motech_light_row_reaches(row, &box)
                               : light_falls(lighting, row, &box, a, b))
                return true;
        }
    return false;
}

/** How a batch takes its light. */
SOFT_INLINED LitPath path_of(const LitBlock *block) {
    if (block->rig_fog[3] > 1.5f)
        return LIT_SELF;
    if (fabsf(block->rig_fog[3]) < 0.5f)
        return LIT_BAKED;
    if (block->level[0] < 0.5f)
        return LIT_RIG;
    return block->level[3] < 1.5f ? LIT_WALL : LIT_LEVEL;
}

/** The lights that the surface gets, by how it takes them (lit_gather). */
SOFT_INLINED Gathered surface_lights(const Surface *s) {
    const LitBlock *block = s->block;
    int own_end = (int)block->rig_sky[3];
    int shots_first = own_end;
    if (s->path == LIT_RIG && !s->weapon)
        own_end = shots_first = light_total(block);
    else if (s->path == LIT_WALL)
        shots_first = level_total(block);
    else if (s->path == LIT_LEVEL)
        own_end = shots_first = s->weapon ? level_total(block) : light_total(block);
    return gather_lights(s, own_end, shots_first);
}

/** Gives the pixels of a surface their light. tex is the texel, and color comes in as it is before
 * any light. */
SOFT_INLINED void light_points(Surface *s, const Lanes3 *tex, Lanes3 *color) {
    const Lanes3 shaded = *color;
    if (s->path == LIT_WALL)
        read_bake(s);
    turn_surface(s, *tex);
    const Gathered light = surface_lights(s);
    const Lanes3 lit = lit_surface(s, &light, *tex, shaded);
    /* Without the light of a level a pixel that has no normal keeps its own color. */
    *color = s->path < LIT_LEVEL ? pick3(s->on, lit, shaded) : lit;
}

SOFT_VARIANTS
void Soft_LightChunk(const Lighting *lighting, const Fragment *f, const LitTriangle *face,
                     const Color *texel, Color *color) {
    const LitBlock *block = &lighting->block;
    Surface s = {.lighting = lighting,
                 .block = block,
                 .f = f,
                 .face = face,
                 .path = path_of(block),
                 .reached = face->reached,
                 .weapon = block->light_info[3] > 0.5f,
                 .body = block->light_info[2] > 0.5f,
                 .pickup = block->light_info[2] > 1.5f};
    const Lanes3 tex = rgb_of(texel);
    Lanes3 out = rgb_of(color);
    place_surface(&s);
    if (s.path != LIT_SELF || block->own_diffuse[3] > 0.5f)
        light_points(&s, &tex, &out);
    /* A part that adds its light onto the frame keeps its black clear. */
    if (s.weapon && block->camera_pos[3] < 0.5f && s.path == LIT_BAKED)
        out = weapon_floor(&s, out, tex);
    color->c[RED] = out.x;
    color->c[GREEN] = out.y;
    color->c[BLUE] = out.z;
}
