#ifndef RENDER_GEOMETRY_PART_LOOK_H
#define RENDER_GEOMETRY_PART_LOOK_H
/**
 * @module The look of one model part: how its texel, its shade and the two colours of its material mix, and what the fill,
 * the colour overrides and the monochrome view of the moment make of it.
 *
 * A duotone part (PACK_PART_DUOTONE) runs from its env colour to its prim colour by the texel and takes no fill. Any other
 * textured part shows its texel, and its material only gives an alpha. A part with no texture shows its prim colour, and
 * only such a part takes the colour and alpha overrides.
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "assets/pack_model.h"
#include "renderer/r_model.h"

/** The fills the game sets (g_menuModelFillEnabled). */
enum {
    GEOMETRY_FILL_OFF = 0,
    GEOMETRY_FILL_FADE = 1,
    GEOMETRY_FILL_TINT = 3,
    GEOMETRY_FILL_TINT_FADE = 6
};

/** What a part is made of. */
typedef struct GeometrySurface {
    uint32_t flags; /* material flag word, PACK_PART_* */
    bool textured;
    uint8_t prim[4];
    uint8_t env[4];
} GeometrySurface;

/** What the game asks of every part at the moment of the draw. */
typedef struct GeometryTint {
    int fill;            /* GEOMETRY_FILL_* */
    float fill_color[5]; /* red, green, blue and alpha of the fill, then the alpha GEOMETRY_FILL_TINT_FADE draws with */
    bool monochrome;     /* the view is the monochrome one */
    bool color_override;
    uint8_t color[3];
    bool alpha_override;
    uint8_t alpha;
} GeometryTint;

/** How to draw the part. */
typedef struct GeometryLook {
    R_ColorMix mix;
    R_ColorFill fill;
    uint8_t prim[4];
    uint8_t env[4];
} GeometryLook;

/** What Geometry_PartLook answers. */
typedef enum GeometryLookResult {
    GEOMETRY_LOOK_DRAW,    /* draw the part with the look */
    GEOMETRY_LOOK_SKIP,    /* the part faded out, draw nothing */
    GEOMETRY_LOOK_REFUSED, /* the fill is none of GEOMETRY_FILL_* */
} GeometryLookResult;

/**
 * Clamps a float colour channel into a byte.
 * @param value Channel value, 0 to 255.
 * @return The byte.
 */
static inline uint8_t Geometry_ColorByte(float value) {
    return value < 0.0f ? 0u : value > 255.0f ? 255u : (uint8_t)value;
}

/**
 * Turns a colour into the blue of the monochrome view, as bright as the mean of its channels.
 * @param color Red, green and blue, replaced.
 */
static inline void Geometry_ColorMonochrome(uint8_t color[3]) {
    const uint8_t mean = (uint8_t)(((unsigned int)color[0] + color[1] + color[2]) / 3u);
    color[0] = 0;
    color[1] = 0;
    color[2] = mean;
}

/**
 * Applies the fill of the moment to a look whose mix leaves env free.
 * @param tint What the game asks for.
 * @param look Look to change.
 * @return GEOMETRY_LOOK_DRAW, or GEOMETRY_LOOK_REFUSED for an unknown fill.
 */
static inline GeometryLookResult Geometry_LookFill(const GeometryTint *tint, GeometryLook *look) {
    switch (tint->fill) {
    case GEOMETRY_FILL_OFF:
        return GEOMETRY_LOOK_DRAW;
    case GEOMETRY_FILL_FADE:
        look->fill = R_FILL_FADE;
        break;
    case GEOMETRY_FILL_TINT:
        look->fill = R_FILL_TINT;
        break;
    case GEOMETRY_FILL_TINT_FADE:
        look->fill = R_FILL_TINT_FADE;
        look->prim[3] = Geometry_ColorByte(tint->fill_color[4]);
        break;
    default:
        return GEOMETRY_LOOK_REFUSED;
    }
    for (int k = 0; k < 4; ++k)
        look->env[k] = Geometry_ColorByte(tint->fill_color[k]);
    return GEOMETRY_LOOK_DRAW;
}

/**
 * Finds the look of one part.
 * @param surface What the part is made of.
 * @param tint What the game asks for at the moment.
 * @param look Receives the look. Holds nothing useful unless the result is GEOMETRY_LOOK_DRAW.
 * @return Whether to draw the part.
 */
static inline GeometryLookResult Geometry_PartLook(const GeometrySurface *surface, const GeometryTint *tint,
                                                   GeometryLook *look) {
    static const uint8_t signal[3] = {255, 255, 0}, signal_lit[3] = {255, 0, 0};
    const bool lit_signal = (surface->flags & ((uint32_t)PACK_PART_SIGNAL | (uint32_t)PACK_PART_CPU_LIT)) == (uint32_t)PACK_PART_SIGNAL;
    const bool shaded = !(surface->flags & (uint32_t)PACK_PART_UNSHADED) && (!tint->monochrome || lit_signal);
    const bool textured = surface->textured && !(tint->monochrome && (surface->flags & (uint32_t)PACK_PART_SIGNAL));
    memset(look, 0, sizeof *look);
    memcpy(look->prim, surface->prim, sizeof look->prim);
    if ((surface->flags & (uint32_t)PACK_PART_FADES) && surface->prim[3] == 0)
        return GEOMETRY_LOOK_SKIP;
    if (textured) {
        if (tint->monochrome)
            Geometry_ColorMonochrome(look->prim);
        if (surface->flags & (uint32_t)PACK_PART_DUOTONE) {
            memcpy(look->env, surface->env, sizeof look->env);
            if (tint->monochrome)
                Geometry_ColorMonochrome(look->env);
            look->mix = shaded ? R_MIX_DUOTONE_LIT : R_MIX_DUOTONE;
            return GEOMETRY_LOOK_DRAW;
        }
        look->mix = shaded ? R_MIX_TEXEL_LIT : R_MIX_TEXEL;
        return Geometry_LookFill(tint, look);
    }
    if (tint->color_override)
        memcpy(look->prim, tint->color, sizeof tint->color);
    else if (!tint->alpha_override && (surface->flags & (uint32_t)PACK_PART_SIGNAL))
        memcpy(look->prim, surface->flags & (uint32_t)PACK_PART_CPU_LIT ? signal_lit : signal, sizeof signal);
    if (tint->alpha_override)
        look->prim[3] = tint->alpha;
    look->mix = shaded ? R_MIX_FLAT_LIT : R_MIX_FLAT;
    return shaded ? Geometry_LookFill(tint, look) : GEOMETRY_LOOK_DRAW;
}

#endif
