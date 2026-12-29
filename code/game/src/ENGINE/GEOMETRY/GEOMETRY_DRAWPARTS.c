/**
 * @module Part sweeps over Geometry_ModelDrawPart and the tint and blend taken from the game's global colour state.
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "PORT/GAME_FAIL.H"
#include "assets/pack_model.h"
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
 * Reads what the global game state asks of every part.
 * @param tint Receives it.
 */
void Geometry_TintCurrent(GeometryTint *tint) {
    *tint = (GeometryTint){.fill = g_menuModelFillEnabled,
                           .monochrome = g_geometryViewEffect != 0,
                           .color_override = g_primitiveColorOverrideEnabled != 0,
                           .color = {g_primitiveColorOverrideRed, g_primitiveColorOverrideGreen,
                                     g_primitiveColorOverrideBlue},
                           .alpha_override = g_primitiveAlphaOverrideEnabled != 0,
                           .alpha = g_primitiveAlphaOverride};
    memcpy(tint->fill_color, g_menuModelFillColor, sizeof tint->fill_color);
}

/**
 * Sets the blend and the depth test the global game state asks for.
 * @param draw Draw to fill. The other fields are left alone.
 */
void Geometry_BlendCurrent(GeometryDraw *draw) {
    draw->zbuffer = true;
    draw->blend_forced = g_menuModelFillEnabled != 0;
    draw->blend = draw->blend_forced ? R_BLEND_ALPHA : R_BLEND_NONE;
}

/**
 * Tells which sweep a part belongs to.
 * @param flags Flag word of the part.
 * @param solid True when nothing shows through the draw.
 * @return 1 for an intensity part, 2 for a translucent part of a draw that is not solid, 0 otherwise.
 */
static int sweep_of(uint32_t flags, bool solid) {
    if (flags & (uint32_t)GEOMETRY_PART_INTENSITY)
        return 1;
    if (!solid && (flags & (uint32_t)GEOMETRY_PART_TRANSLUCENT))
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
    const Pack_Model *pack = Geometry_ModelPack(key);
    GeometryDraw local = *draw;
    if (sweep == 1) {
        local.blend = R_BLEND_ALPHA;
        local.blend_forced = true;
    }
    for (uint32_t part = 0; part < pack->part_count; ++part) {
        if (sweep_of(pack->parts[part].flags, draw->solid) != sweep)
            continue;
        if (filter != NULL && !filter(pack->parts[part].mode, part, context))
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
 * @param variation Texture variation: from 0 up, or R_VARIATION_CYCLE or GEOMETRY_VARIATION_FLICKER.
 * @param look One look for every part, or null to give each part the look of its material.
 * @param filter Part filter, or null to draw every part.
 * @param context Filter context.
 */
void Geometry_DrawResourceParts(void **resource, void *matrix, int segment, void *lights, int32_t variation,
                                const GeometryLook *look, GeometryPartFilter filter, void *context) {
    if (matrix == NULL)
        return;
    const uint32_t key = Geometry_ModelBlockKey(*resource);
    GeometryDraw draw = {.matrix = matrix, .bones = segment != 0, .lights = lights, .variation = variation,
                         .look = look, .caster = (uint64_t)(uintptr_t)matrix};
    Geometry_BlendCurrent(&draw);
    for (int sweep = 0; sweep < 3; ++sweep)
        Geometry_DrawKeySweep(key, &draw, sweep, filter, context);
}
