/**
 * @module Part sweeps over Geometry_ModelDrawPart and the look taken from the game's global colour state.
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "PORT/GAME_FAIL.H"
#include "motech/status.h"

extern int g_geometryViewEffect;
extern int g_menuModelFillEnabled;
extern float g_menuModelFillColor[5];
extern unsigned char g_primitiveColorOverrideEnabled;
extern unsigned char g_primitiveColorOverrideRed;
extern unsigned char g_primitiveColorOverrideGreen;
extern unsigned char g_primitiveColorOverrideBlue;
extern unsigned char g_primitiveAlphaOverrideEnabled;
extern unsigned char g_primitiveAlphaOverride;

/**
 * Clamps a float colour channel into a byte.
 * @param value Channel value, 0 to 255.
 * @return The byte.
 */
static uint8_t channel(float value) {
    return value < 0.0f ? 0u : value > 255.0f ? 255u : (uint8_t)value;
}

/**
 * Fills a draw with the look the global game state asks for.
 * @param draw Draw to fill. Placement fields are left alone.
 * @param prim Primitive colour of a shared material, or null for white.
 * @param env Environment colour of a shared material, or null for white.
 */
void Geometry_LookCurrent(GeometryDraw *draw, const uint8_t *prim, const uint8_t *env) {
    static const uint8_t white[4] = {255, 255, 255, 255};
    const uint8_t *base = prim != NULL ? prim : white;
    uint8_t p[4];
    memcpy(p, base, sizeof p);
    if (g_primitiveColorOverrideEnabled != 0) {
        p[0] = g_primitiveColorOverrideRed;
        p[1] = g_primitiveColorOverrideGreen;
        p[2] = g_primitiveColorOverrideBlue;
    }
    if (g_primitiveAlphaOverrideEnabled != 0)
        p[3] = g_primitiveAlphaOverride;
    if (g_geometryViewEffect != 0) {
        const uint8_t grey = (uint8_t)(((unsigned int)p[0] + p[1] + p[2]) / 3u);
        p[0] = 0;
        p[1] = 0;
        p[2] = grey;
    }
    memcpy(draw->prim, p, sizeof p);
    memcpy(draw->env, env != NULL ? env : white, sizeof draw->env);
    draw->zbuffer = true;
    draw->blend_forced = false;
    draw->blend = R_BLEND_NONE;
    if (g_menuModelFillEnabled != 0) {
        draw->env[0] = channel(g_menuModelFillColor[0]);
        draw->env[1] = channel(g_menuModelFillColor[1]);
        draw->env[2] = channel(g_menuModelFillColor[2]);
        draw->env[3] = channel(g_menuModelFillColor[3]);
        if (g_menuModelFillEnabled == 6)
            draw->prim[3] = channel(g_menuModelFillColor[4]);
        draw->blend = R_BLEND_ALPHA;
        draw->blend_forced = true;
    }
}

/**
 * Tells which sweep a part belongs to.
 * @param flags Flag word of the part.
 * @return 1 for an intensity part, 2 for a translucent part, 0 otherwise.
 */
static int sweep_of(uint32_t flags) {
    if (flags & GEOMETRY_PART_INTENSITY)
        return 1;
    if (flags & GEOMETRY_PART_TRANSLUCENT)
        return 2;
    return 0;
}

/**
 * Draws one sweep of the parts of a model key.
 * @param key Cartridge source key of a loaded model.
 * @param draw Look and placement of the draw.
 * @param sweep 0 opaque, 1 intensity, 2 translucent.
 * @param filter Part filter, or null to draw every part.
 * @param context Filter context.
 */
void Geometry_DrawKeySweep(uint32_t key, const GeometryDraw *draw, int sweep, GeometryPartFilter filter, void *context) {
    const uint32_t count = Geometry_ModelPartCount(key);
    GeometryDraw local = *draw;
    if (sweep == 1) {
        local.blend = R_BLEND_ALPHA;
        local.blend_forced = true;
    }
    for (uint32_t part = 0; part < count; ++part) {
        const uint32_t flags = Geometry_ModelPartFlags(key, part);
        if (sweep_of(flags) != sweep)
            continue;
        const uint32_t mode = Geometry_ModelPartMode(key, part);
        if (filter != NULL && !filter(mode, part, context))
            continue;
        if (Geometry_ModelDrawPart(key, part, &local) < 0)
            G_Fatal("Geometry: R_ModelDraw refused part %u of model key %u", part, key);
    }
}

/**
 * Draws the parts of a model resource that pass a filter, opaque first, then intensity, then translucent.
 * @param resource Cache handle of a model resource.
 * @param matrix Packed matrix record, or the bone records when segment is non zero.
 * @param segment Non zero when matrix is the array of bone records.
 * @param lights Light record or null.
 * @param variation Texture variation: from 0 up, or R_VARIATION_CYCLE or R_VARIATION_FLICKER.
 * @param prim Primitive colour of a shared material, or null.
 * @param env Environment colour of a shared material, or null.
 * @param filter Part filter, or null to draw every part.
 * @param context Filter context.
 */
void Geometry_DrawResourceParts(void **resource, void *matrix, int segment, void *lights, int32_t variation,
                                const uint8_t *prim, const uint8_t *env, GeometryPartFilter filter, void *context) {
    if (matrix == NULL)
        return;
    const uint32_t key = Geometry_ModelBlockKey(*resource);
    GeometryDraw draw = {.matrix = matrix, .bones = segment != 0, .lights = lights, .variation = variation,
                         .owner = 0};
    Geometry_LookCurrent(&draw, prim, env);
    for (int sweep = 0; sweep < 3; ++sweep)
        Geometry_DrawKeySweep(key, &draw, sweep, filter, context);
}
