/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "soft/soft_lanes.h"
#include "soft/soft_raster.h"

/* The fragment stage of code/sys/shaders/triangle.frag without its lights, for 16 pixels at once.
 * Each function has the name or the words of the part of the shader that it follows. A lane that
 * does not show is worked on with the others and is not written. */

/** One over the brightest channel. */
static constexpr float UNIT = 1.0f / 255.0f;

/** The color of every lane, straight alpha, one whole for each channel. */
typedef struct Color {
    Floats c[CHANNELS];
} Color;

/** A place in an image for every lane. */
typedef struct Place {
    Floats u, v;
} Place;

/** 16 pixels on their way to the picture. */
typedef struct Fragment {
    const Paint *paint;
    const Triangle *triangle;
    Words live;    /* all bits for a pixel that shows */
    Floats stored; /* the depth that the canvas has there */
    Floats depth, w;
    Place at; /* before the tile shift */
    Color shade;
    uint32_t x, y;
} Fragment;

SOFT_INLINED Floats pick(Words where, Floats yes, Floats no) {
    return (Floats)(((Words)yes & where) | ((Words)no & ~where));
}

SOFT_INLINED Floats all_of(float value) {
    return (Floats){0} + value;
}

SOFT_INLINED Floats least(Floats a, Floats b) {
    return pick((Words)(a < b), a, b);
}

SOFT_INLINED Floats most(Floats a, Floats b) {
    return pick((Words)(a > b), a, b);
}

/** Holds lanes from 0 to 1. A lane without a number becomes 0. */
SOFT_INLINED Floats hold(Floats a) {
    return least(most(a, all_of(0.0f)), all_of(1.0f));
}

SOFT_INLINED Floats mix(Floats a, Floats b, Floats share) {
    return a + (b - a) * share;
}

SOFT_INLINED Floats absolute(Floats a) {
    return (Floats)((Words)a & (uint32_t)INT32_MAX);
}

SOFT_INLINED Floats floor_of(Floats a) {
    return __builtin_elementwise_floor(a);
}

SOFT_INLINED Signs whole(Floats a) {
    return __builtin_convertvector(a, Signs);
}

/** The smooth step of the shading language between two edges. */
SOFT_INLINED Floats smooth_step(Floats low, Floats high, Floats a) {
    const Floats t = hold((a - low) / (high - low));
    return t * t * (3.0f - 2.0f * t);
}

/** Brings a coordinate near the image, where its texel has a small number. */
SOFT_INLINED Floats near_image(Floats at, uint32_t wrap) {
    if (wrap == R_WRAP_REPEAT)
        return at - floor_of(at);
    if (wrap == R_WRAP_MIRROR)
        return at - 2.0f * floor_of(at * 0.5f);
    return least(most(at, all_of(-1.0f)), all_of(2.0f));
}

/** The number of a texel inside an image side, for one that lies at most a texel outside of what
 * near_image gives. */
SOFT_INLINED Signs wrap_texel(Signs at, uint32_t size, uint32_t wrap) {
    const int32_t side = (int32_t)size;
    if (wrap == R_WRAP_REPEAT) {
        at += (at < 0) & side;
        at -= (at >= side) & side;
    } else if (wrap == R_WRAP_MIRROR) {
        const Signs over = at >= side;
        at = (at & ~over) | ((2 * side - 1 - at) & over);
        const Signs under = at < 0;
        at = (at & ~under) | ((-1 - at) & under);
    }
    at &= at > 0;
    const Signs past = at >= side;
    return (at & ~past) | ((side - 1) & past);
}

/** Reads one texel for every lane. */
SOFT_INLINED Color texel_at(const SoftLevel *level, const R_SamplerState *wraps, Signs x, Signs y) {
    const Signs column = wrap_texel(x, level->width, wraps->wrap_u);
    const Signs row = wrap_texel(y, level->height, wraps->wrap_v);
    uint32_t number[CHUNK];
    uint32_t texel[CHUNK];
    const Words at = (Words)row * level->width + (Words)column;
    memcpy(number, &at, sizeof number);
    for (size_t i = 0; i < CHUNK; i++)
        memcpy(&texel[i], level->texels + (size_t)number[i] * sizeof texel[i], sizeof texel[i]);
    Words bits;
    memcpy(&bits, texel, sizeof bits);
    Color out;
    for (uint32_t c = 0; c < CHANNELS; c++)
        out.c[c] = __builtin_convertvector((Signs)(bits >> (c * 8u) & BRIGHT), Floats) * UNIT;
    return out;
}

/** A place in texels, half a texel back: the texel up and left of it, and the way to the next. */
typedef struct Cell {
    Signs x, y;
    Floats across, down;
} Cell;

SOFT_INLINED Cell cell_at(const SoftLevel *level, const R_SamplerState *wraps, const Place *at) {
    const Floats x = near_image(at->u, wraps->wrap_u) * (float)level->width - 0.5f;
    const Floats y = near_image(at->v, wraps->wrap_v) * (float)level->height - 0.5f;
    const Floats left = floor_of(x);
    const Floats top = floor_of(y);
    return (Cell){.x = whole(left), .y = whole(top), .across = x - left, .down = y - top};
}

/** The mix of the four texels around a place. */
SOFT_INLINED Color sample_smooth(const SoftLevel *level, const R_SamplerState *wraps,
                                 const Place *at) {
    const Cell cell = cell_at(level, wraps, at);
    const Color taps[2][2] = {
        {texel_at(level, wraps, cell.x, cell.y), texel_at(level, wraps, cell.x + 1, cell.y)},
        {texel_at(level, wraps, cell.x, cell.y + 1),
         texel_at(level, wraps, cell.x + 1, cell.y + 1)}};
    Color out;
    for (size_t c = 0; c < CHANNELS; c++)
        out.c[c] = mix(mix(taps[0][0].c[c], taps[0][1].c[c], cell.across),
                       mix(taps[1][0].c[c], taps[1][1].c[c], cell.across), cell.down);
    return out;
}

/** The legacy three point filter (filter3point): the nearer half of the cell that a diagonal cuts,
 * from its corner along its two sides. */
SOFT_INLINED Color sample_three(const SoftLevel *level, const R_SamplerState *wraps,
                                const Place *at) {
    const Cell cell = cell_at(level, wraps, at);
    const Words far = (Words)(cell.across + cell.down >= 1.0f);
    const Signs one = (Signs)(far & 1u); /* 1 in the lower right half */
    const Color corner = texel_at(level, wraps, cell.x + one, cell.y + one);
    const Color beside = texel_at(level, wraps, cell.x + 1 - one, cell.y + one);
    const Color under = texel_at(level, wraps, cell.x + one, cell.y + 1 - one);
    const Floats across = pick(far, 1.0f - cell.across, cell.across);
    const Floats down = pick(far, 1.0f - cell.down, cell.down);
    Color out;
    for (size_t c = 0; c < CHANNELS; c++)
        out.c[c] =
            corner.c[c] + across * (beside.c[c] - corner.c[c]) + down * (under.c[c] - corner.c[c]);
    return out;
}

/** The texel of an image under the filter of the draw. */
SOFT_INLINED Color sample_image(const Fragment *f, const SoftImage *image, const Place *at) {
    const Paint *paint = f->paint;
    const R_SamplerState *wraps = &paint->state.sampler;
    if (paint->three_point)
        return sample_three(&image->level[0], wraps, at);
    const float here[3] = {f->w[CHUNK / 2], f->at.u[CHUNK / 2], f->at.v[CHUNK / 2]};
    const SoftLevel *level = level_near(f->triangle, paint, image, here);
    if (paint->smooth)
        return sample_smooth(level, wraps, at);
    const Floats x = near_image(at->u, wraps->wrap_u) * (float)level->width;
    const Floats y = near_image(at->v, wraps->wrap_v) * (float)level->height;
    return texel_at(level, wraps, whole(floor_of(x)), whole(floor_of(y)));
}

/** The texel of the surface, faded into that of the next image (surface_texel). */
SOFT_INLINED Color surface_texel(const Fragment *f) {
    const Paint *paint = f->paint;
    const Place at = {f->at.u * paint->shift[0], f->at.v * paint->shift[1]};
    Color here = sample_image(f, paint->image, &at);
    if (paint->share > 0.0f) {
        const Color next = sample_image(f, paint->next, &at);
        for (size_t c = 0; c < CHANNELS; c++)
            here.c[c] = mix(here.c[c], next.c[c], all_of(paint->share));
    }
    return here;
}

/** One input of the legacy combiner for a channel. An alpha input reads the alpha for any channel.
 */
SOFT_INLINED Floats combiner_input(const Fragment *f, uint32_t input, size_t channel,
                                   const Color *texel, const Color *last) {
    const R_DrawState *state = &f->paint->state;
    switch (input) {
    case R_CI_COMBINED:
        return last->c[channel];
    case R_CI_TEXEL:
        return texel->c[channel];
    case R_CI_PRIM:
        return all_of(state->prim_color[channel]);
    case R_CI_SHADE:
        return f->shade.c[channel];
    case R_CI_ENV:
        return all_of(state->env_color[channel]);
    case R_CI_ONE:
        return all_of(1.0f);
    case R_CI_TEXEL_ALPHA:
        return texel->c[ALPHA];
    case R_CI_SHADE_ALPHA:
        return f->shade.c[ALPHA];
    case R_CI_PRIM_ALPHA:
        return all_of(state->prim_color[ALPHA]);
    case R_CI_ENV_ALPHA:
        return all_of(state->env_color[ALPHA]);
    case R_CI_COMBINED_ALPHA:
        return last->c[ALPHA];
    default:
        return all_of(0.0f);
    }
}

/** One cycle of the legacy combiner: (A - B) * C + D for each channel. */
SOFT_INLINED Color combine_cycle(const Fragment *f, uint32_t cycle, const Color *texel,
                                 const Color *last) {
    enum { SLOTS = 4 };
    Color out;
    for (size_t c = 0; c < CHANNELS; c++) {
        const uint32_t *slots = f->paint->state.combine + R_COMBINE_SLOT(cycle, c == ALPHA, 0u);
        Floats in[SLOTS];
        for (size_t i = 0; i < SLOTS; i++)
            in[i] = combiner_input(f, slots[i], c, texel, last);
        out.c[c] = hold((in[0] - in[1]) * in[2] + in[3]);
    }
    return out;
}

/** The color of the surface before any fog. */
SOFT_INLINED Color surface_color(const Fragment *f) {
    const R_DrawState *state = &f->paint->state;
    if (state->combiner_mode == R_COMBINER_UNTEXTURED)
        return f->shade;
    const Color texel = surface_texel(f);
    Color out = texel;
    switch (state->combiner_mode) {
    case R_COMBINER_TEXTURE_ONLY:
        out.c[ALPHA] = texel.c[ALPHA] * f->shade.c[ALPHA];
        break;
    case R_COMBINER_DECAL:
        for (size_t c = RED; c <= BLUE; c++)
            out.c[c] = mix(f->shade.c[c], texel.c[c], texel.c[ALPHA]);
        out.c[ALPHA] = f->shade.c[ALPHA];
        break;
    case R_COMBINER_GUEST: {
        const Color none = {0};
        out = combine_cycle(f, 0, &texel, &none);
        if (state->two_cycle) {
            const Color last = out;
            out = combine_cycle(f, 1, &texel, &last);
        }
        break;
    }
    default:
        for (size_t c = 0; c < CHANNELS; c++)
            out.c[c] = texel.c[c] * f->shade.c[c];
        break;
    }
    return out;
}

/** The noise of every pixel from 0 to 1 (pixel_noise). */
SOFT_INLINED Floats pixel_noise(const Fragment *f) {
    const Words x = f->x + (Words)lane_numbers;
    Words h = x * 1973u + (f->y * 9277u + f->paint->noise * 26699u + 26699u);
    h = (h ^ (h >> 13u)) * 1274126177u;
    h ^= h >> 16u;
    return __builtin_convertvector((Signs)(h & BRIGHT), Floats) / 256.0f;
}

/** Takes the pixels out that the alpha compare drops. */
SOFT_INLINED void compare_alpha(Fragment *f, const Color *color) {
    const R_DrawState *state = &f->paint->state;
    const Floats alpha = color->c[ALPHA];
    switch (state->alpha_compare) {
    case R_ALPHA_COMPARE_THRESHOLD:
        f->live &= ~(Words)(alpha < state->alpha_cutoff);
        break;
    case R_ALPHA_COMPARE_LESS:
        f->live &= ~(Words)(alpha >= state->alpha_cutoff);
        break;
    case R_ALPHA_COMPARE_DITHER:
        f->live &= ~(Words)(alpha < pixel_noise(f));
        break;
    default:
        break;
    }
}

/** Mixes the fog in. fog_alpha is the alpha of the vertices. */
SOFT_INLINED void mix_fog(const Fragment *f, Color *color, Floats fog_alpha) {
    const Fog *fog = &f->paint->fog;
    Floats factor = hold(fog_alpha);
    if (!fog->by_vertex) {
        factor = hold((f->depth - fog->near_at) * fog->scale);
        if (fog->soft)
            factor = mix(factor, factor * factor * (3.0f - 2.0f * factor), all_of(SOFT_SHARE));
    }
    if (fog->mix == R_FOG_MIX_ALPHA) {
        color->c[ALPHA] *= 1.0f - factor;
        return;
    }
    for (size_t c = RED; c <= BLUE; c++)
        color->c[c] = mix(color->c[c], all_of(fog->tone[c]), factor);
}

/** How much of a clear surface shows near the scene behind it (soft_depth.glsl). */
SOFT_INLINED Floats soft_share(const Fragment *f) {
    const float *soft = f->paint->soft;
    const Floats scene = soft[2] / least(f->stored - soft[1], all_of(-1e-9f));
    return smooth_step(all_of(0.0f), all_of(1.0f), (scene - f->w) * soft[0]);
}

/** The alpha of a texel of a glyph, whose edge goes on outside of it. */
SOFT_INLINED Floats glyph_texel(const Fragment *f, Signs x, Signs y) {
    static const R_SamplerState edge = {.wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP};
    return texel_at(&f->paint->image->level[0], &edge, x, y).c[ALPHA];
}

/** The mix of the four alphas of a cell. */
SOFT_INLINED Floats glyph_cell(const Fragment *f, const Cell *cell, Floats across, Floats down) {
    return mix(
        mix(glyph_texel(f, cell->x, cell->y), glyph_texel(f, cell->x + 1, cell->y), across),
        mix(glyph_texel(f, cell->x, cell->y + 1), glyph_texel(f, cell->x + 1, cell->y + 1), across),
        down);
}

/** The cell of a glyph around a place. */
SOFT_INLINED Cell glyph_place(const Fragment *f, Floats u, Floats v) {
    const SoftLevel *level = &f->paint->image->level[0];
    const Floats x = hold(u) * (float)level->width - 0.5f;
    const Floats y = hold(v) * (float)level->height - 0.5f;
    const Floats left = floor_of(x);
    const Floats top = floor_of(y);
    return (Cell){.x = whole(left), .y = whole(top), .across = x - left, .down = y - top};
}

/** A softened alpha for the drop shadow (glyph_alpha_smooth). */
SOFT_INLINED Floats glyph_shadow(const Fragment *f, float reach) {
    const SoftLevel *level = &f->paint->image->level[0];
    const Floats low = all_of(0.16f);
    const Floats high = all_of(0.84f);
    const Cell cell = glyph_place(f, hold(f->at.u) - 0.85f * reach / (float)level->width,
                                  hold(f->at.v) - 0.95f * reach / (float)level->height);
    return glyph_cell(f, &cell, smooth_step(low, high, cell.across),
                      smooth_step(low, high, cell.down));
}

/** How many texels a pixel spans, for one coordinate. */
SOFT_INLINED Floats texel_span(const Fragment *f, size_t value, Floats at, uint32_t side) {
    const Triangle *t = f->triangle;
    const Floats right = (t->across[value] - at * t->across[AT_INVERSE]) * f->w;
    const Floats below = (t->down[value] - at * t->down[AT_INVERSE]) * f->w;
    return most((absolute(right) + absolute(below)) * (float)side, all_of(1e-4f));
}

/** The share of the way to the next texel, sharpened to the span of a pixel. */
SOFT_INLINED Floats sharp_share(Floats span, Floats part) {
    const Floats edge = least(most(span * 1.5f, all_of(0.22f)), all_of(0.5f));
    return smooth_step(0.5f - edge, 0.5f + edge, part);
}

/** A glyph over its drop shadow, premultiplied (glyph_color). */
SOFT_INLINED Color glyph_color(const Fragment *f) {
    const SoftLevel *level = &f->paint->image->level[0];
    const Cell cell = glyph_place(f, f->at.u, f->at.v);
    const Floats across = sharp_share(texel_span(f, AT_U, f->at.u, level->width), cell.across);
    const Floats down = sharp_share(texel_span(f, AT_V, f->at.v, level->height), cell.down);
    const Floats coverage = hold(glyph_cell(f, &cell, across, down));
    const float strength = f->paint->state.glyph_shadow_strength;
    Floats shadow = all_of(0.0f);
    if (strength > 0.001f) {
        const Floats fall = hold(glyph_shadow(f, 1.0f) * 0.65f + glyph_shadow(f, 1.55f) * 0.35f);
        shadow = pick((Words)(coverage < 0.999f), fall * strength * (1.0f - coverage), shadow);
    }
    const Floats ink = coverage * f->shade.c[ALPHA];
    return (Color){{f->shade.c[RED] * ink, f->shade.c[GREEN] * ink, f->shade.c[BLUE] * ink,
                    least(ink + shadow, all_of(1.0f))}};
}

/** What the edge smoothing works with. */
typedef struct Smoothing {
    const SoftLevel *level;
    Place at;
    float texel[2];
} Smoothing;

/** The world picture some texels away from the pixel. */
SOFT_INLINED Color smoothing_tap(const Smoothing *s, Floats across, Floats down) {
    static const R_SamplerState edge = {.wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP};
    const Place at = {s->at.u + across * s->texel[0], s->at.v + down * s->texel[1]};
    return sample_smooth(s->level, &edge, &at);
}

SOFT_INLINED Floats light_of(const Color *color) {
    return color->c[RED] * 0.299f + color->c[GREEN] * 0.587f + color->c[BLUE] * 0.114f;
}

/** The mean of two taps that lie the same way off on both sides. */
SOFT_INLINED Color smoothing_pair(const Smoothing *s, Floats across, Floats down) {
    const Color before = smoothing_tap(s, -across, -down);
    const Color after = smoothing_tap(s, across, down);
    Color out;
    for (size_t c = 0; c < CHANNELS; c++)
        out.c[c] = 0.5f * (before.c[c] + after.c[c]);
    return out;
}

/** The world picture with its edges smoothed (fxaa_color). */
SOFT_INLINED Color smoothed_color(const Fragment *f) {
    enum { NW, NE, SW, SE, DIAGONALS };
    const Floats none = all_of(0.0f);
    const Floats one = all_of(1.0f);
    Smoothing s = {.level = &f->paint->image->level[0], .at = f->at};
    s.texel[0] = 1.0f / (float)s.level->width;
    s.texel[1] = 1.0f / (float)s.level->height;
    if (f->paint->hard) {
        s.at.u = (floor_of(s.at.u * (float)s.level->width) + 0.5f) * s.texel[0];
        s.at.v = (floor_of(s.at.v * (float)s.level->height) + 0.5f) * s.texel[1];
    }
    const Color middle = smoothing_tap(&s, none, none);
    const Color corner[DIAGONALS] = {smoothing_tap(&s, -one, -one), smoothing_tap(&s, one, -one),
                                     smoothing_tap(&s, -one, one), smoothing_tap(&s, one, one)};
    Floats light[DIAGONALS];
    Floats low = light_of(&middle);
    Floats high = low;
    for (size_t i = 0; i < DIAGONALS; i++) {
        light[i] = light_of(&corner[i]);
        low = least(low, light[i]);
        high = most(high, light[i]);
    }
    const Words edge = ~(Words)(high - low < most(all_of(1.0f / 24.0f), high * 0.125f));
    if (__builtin_reduce_or(edge & f->live) == 0)
        return middle;
    Floats across = light[SW] + light[SE] - (light[NW] + light[NE]);
    Floats down = light[NW] + light[SW] - (light[NE] + light[SE]);
    const Floats sum = light[NW] + light[NE] + light[SW] + light[SE];
    const Floats soften = most(sum * (0.25f / 8.0f), all_of(1.0f / 128.0f));
    const Floats scale = 1.0f / (least(absolute(across), absolute(down)) + soften);
    across = least(most(across * scale, all_of(-8.0f)), all_of(8.0f));
    down = least(most(down * scale, all_of(-8.0f)), all_of(8.0f));
    const Color tight = smoothing_pair(&s, across / 6.0f, down / 6.0f);
    Color wide = smoothing_pair(&s, across * 0.5f, down * 0.5f);
    for (size_t c = 0; c < CHANNELS; c++)
        wide.c[c] = 0.5f * (tight.c[c] + wide.c[c]);
    const Floats reached = light_of(&wide);
    const Words past = (Words)(reached < low) | (Words)(reached > high);
    Color out = middle;
    for (size_t c = RED; c <= BLUE; c++)
        out.c[c] = pick(edge, pick(past, tight.c[c], wide.c[c]), middle.c[c]);
    return out;
}

/** The color that a pixel sends to the blend. */
SOFT_INLINED Color shade_fragment(Fragment *f) {
    const Paint *paint = f->paint;
    Color color;
    if (paint->state.combiner_mode == R_COMBINER_GLYPH) {
        color = glyph_color(f);
    } else if (paint->state.combiner_mode == R_COMBINER_FXAA) {
        color = smoothed_color(f);
    } else {
        const Floats fog_alpha = f->shade.c[ALPHA];
        if (paint->fog.on && paint->fog.by_vertex)
            f->shade.c[ALPHA] = all_of(1.0f);
        color = surface_color(f);
        for (size_t c = RED; c <= BLUE; c++)
            color.c[c] = mix(color.c[c], all_of(paint->state.tint_color[c]),
                             all_of(paint->state.tint_amount));
        compare_alpha(f, &color);
        if (paint->fog.on)
            mix_fog(f, &color, fog_alpha);
        if (paint->soft[0] > 0.0f)
            color.c[ALPHA] *= soft_share(f);
    }
    for (size_t c = RED; c <= BLUE; c++)
        color.c[c] *= paint->brightness;
    return color;
}

/** One channel of a pixel after the blend. */
SOFT_INLINED Floats blend_channel(uint32_t blend, Floats from, Floats alpha, Floats under) {
    switch (blend) {
    case R_BLEND_ALPHA:
        return from * alpha + under * (1.0f - alpha);
    case R_BLEND_ADDITIVE:
        return from * alpha + under;
    case R_BLEND_PREMULTIPLIED:
        return from + under * (1.0f - alpha);
    case R_BLEND_MULTIPLY:
        return from * under;
    case R_BLEND_MODULATE2X:
        return from * under * 2.0f;
    case R_BLEND_SCREEN:
        return from * (1.0f - under) + under;
    default:
        return from;
    }
}

/** Blends the pixels that show into the picture, which stays opaque. */
SOFT_INLINED void store_color(const Canvas *canvas, const Fragment *f, const Color *color,
                              size_t at, uint32_t count) {
    static constexpr uint32_t OPAQUE_ALPHA = 0xFF000000u;
    Words under = {0};
    copy_lanes(&under, canvas->pixels + at, count);
    Words pixels = (Words){0} + OPAQUE_ALPHA;
    const Floats alpha = hold(color->c[ALPHA]);
    for (uint32_t c = RED; c <= BLUE; c++) {
        const Floats below =
            __builtin_convertvector((Signs)(under >> (c * 8u) & BRIGHT), Floats) * UNIT;
        const Floats out =
            hold(blend_channel(f->paint->state.blend_mode, hold(color->c[c]), alpha, below));
        pixels |= (Words)whole(out * (float)BRIGHT + 0.5f) << (c * 8u);
    }
    pixels = (pixels & f->live) | (under & ~f->live);
    copy_lanes(canvas->pixels + at, &pixels, count);
}

/** Writes the depth of the pixels that show. */
SOFT_INLINED void store_depth(const Canvas *canvas, const Fragment *f, size_t at, uint32_t count) {
    const Floats depth = pick(f->live, f->depth, f->stored);
    copy_lanes(canvas->depth + at, &depth, count);
    for (uint32_t i = 0; f->paint->number != 0 && i < count; i++)
        if (f->live[i] != 0)
            canvas->owner[at + i] = f->paint->number;
}

/** Tests the depth of a chunk. False when no pixel of it shows. */
SOFT_INLINED bool test_depth(const Canvas *canvas, Fragment *f, size_t at, uint32_t count) {
    f->live = (Words)(lane_numbers < (int32_t)count);
    f->stored = all_of(1.0f);
    copy_lanes(&f->stored, canvas->depth + at, count);
    if (!f->paint->depth_test)
        return true;
    const Words tied = (Words)(f->depth == f->stored) & f->live;
    f->live &= (Words)(f->depth < f->stored);
    for (uint32_t i = 0; f->paint->number != 0 && i < count; i++)
        if (tied[i] != 0 && f->paint->number < canvas->owner[at + i])
            f->live[i] = UINT32_MAX;
    return __builtin_reduce_or(f->live) != 0;
}

/** Draws up to 16 pixels of a row. */
SOFT_INLINED void shade_chunk(const Canvas *canvas, Fragment *f, uint32_t count) {
    const Triangle *t = f->triangle;
    const Floats right = (float)f->x + 0.5f - t->from.x + lane_places;
    const float down = (float)f->y + 0.5f - t->from.y;
    Floats value[VALUES];
    for (size_t i = 0; i < VALUES; i++)
        value[i] = t->from.value[i] + t->down[i] * down + t->across[i] * right;
    const size_t pixel = (size_t)f->y * canvas->width + f->x;
    f->depth = value[AT_DEPTH];
    if (!test_depth(canvas, f, pixel - canvas->start, count))
        return;
    f->w = 1.0f / most(value[AT_INVERSE], all_of(LEAST_W));
    f->at = (Place){value[AT_U] * f->w, value[AT_V] * f->w};
    for (size_t c = 0; c < CHANNELS; c++)
        f->shade.c[c] = value[AT_RED + c] * f->w;
    const Color color = shade_fragment(f);
    store_color(canvas, f, &color, pixel, count);
    if (f->paint->depth_write)
        store_depth(canvas, f, pixel - canvas->start, count);
}

SOFT_VARIANTS
void Soft_ShadeRow(const Canvas *canvas, const Paint *paint, const Triangle *triangle,
                   const Span *span) {
    Fragment f = {.paint = paint, .triangle = triangle, .y = span->y};
    for (f.x = span->start; f.x < span->end; f.x += CHUNK)
        shade_chunk(canvas, &f, span->end - f.x < CHUNK ? span->end - f.x : CHUNK);
}
