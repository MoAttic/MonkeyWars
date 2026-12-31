/**
 * @module Effect state and draws over R_RibbonDraw and R_ViewSet.
 *
 * Vertices are placed by the effect matrix on the CPU into view space, given final normalized float UVs, and
 * submitted as one triangle strip. The matrix of the active R_ViewSet modelview must be the identity while effects draw.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "CAMERA/CAMERA_VIEW.H"
#include "RENDER/NATIVE_EFFECT.H"
#include "RENDER/EFFECT_MATERIAL.H"
#include "RENDER/EFFECT_UV.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "PORT/GAME_FAIL.H"
#include "motech/status.h"
#include "renderer/r_draw.h"
#include "renderer/r_model.h"
#include "qcommon/com_opaque.h"

/** Unpacks one packed matrix record into 16 floats. Defined by the matrix code of the game. */
extern void Graphu64_UnpackFixedMatrix(float *matrix, void *record);

/** One vertex record as the game stores it. */
typedef struct EffectRecord {
    int16_t x, y, z;
    uint16_t flag;
    int16_t s, t;
    uint8_t r, g, b, a;
} EffectRecord;

_Static_assert(sizeof(EffectRecord) == EFFECT_VERTEX_BYTES, "an effect vertex record is 16 bytes");

/** The one effect state of the simulation thread. */
static struct {
    R_ModelState model;
    uint32_t material; /* R_MATERIAL_NONE without a texture */
    bool vertex_color;
    float matrix[16];
    uint32_t width;
    uint32_t height;
    uint32_t scale_s; /* u0.16 gSPTexture scale, 65536 is one */
    uint32_t scale_t;
} s_effect;

static R_Vertex *s_vertices;
static size_t s_vertex_capacity;
static R_Vertex *s_strip;
static size_t s_strip_capacity;

/**
 * Grows a vertex scratch array to hold at least count entries.
 * @param array Scratch array pointer to grow.
 * @param capacity Current capacity, updated.
 * @param count Entries needed.
 */
static void reserve(R_Vertex **array, size_t *capacity, size_t count) {
    if (count <= *capacity)
        return;
    size_t grown = *capacity ? *capacity : 256u;
    while (grown < count)
        grown *= 2u;
    R_Vertex *moved = realloc(*array, grown * sizeof **array);
    if (moved == NULL)
        G_Fatal("Effect: out of memory for %zu vertices", grown);
    *array = moved;
    *capacity = grown;
}

/**
 * Resets the effect state: no blend, depth tested, white colours, R_MIX_MODULATE, no texture, identity matrix.
 */
void Effect_Begin(void) {
    memset(&s_effect, 0, sizeof s_effect);
    s_effect.model.blend = R_BLEND_NONE;
    s_effect.model.zbuffer = true;
    memset(s_effect.model.prim, 255, sizeof s_effect.model.prim);
    memset(s_effect.model.env, 255, sizeof s_effect.model.env);
    s_effect.material = R_MATERIAL_NONE;
    s_effect.width = 1;
    s_effect.height = 1;
    s_effect.scale_s = 65536u;
    s_effect.scale_t = 65536u;
    s_effect.matrix[0] = s_effect.matrix[5] = s_effect.matrix[10] = s_effect.matrix[15] = 1.0f;
}

/**
 * Sets the blend of the following draws.
 * @param blend One of the R_BlendMode values.
 */
void Effect_SetBlend(R_BlendMode blend) {
    s_effect.model.blend = blend;
}

/**
 * Makes the following draws fade before they touch a solid surface of the scene.
 * @param range How far before the surface the fade starts, in world units, 0 for a hard end.
 */
void Effect_SetSoft(float range) {
    s_effect.model.soft = range;
}

/**
 * Turns depth testing of the following draws on or off.
 * @param on True to depth test.
 */
void Effect_SetZbuffer(bool on) {
    s_effect.model.zbuffer = on;
}

/**
 * Sets how the following draws mix the texel, the vertex colour and the two colours.
 * @param mix One of the R_ColorMix values.
 */
void Effect_SetMix(R_ColorMix mix) {
    s_effect.model.mix = mix;
}

/**
 * Sets the primitive colour.
 * @param r Red byte.
 * @param g Green byte.
 * @param b Blue byte.
 * @param a Alpha byte.
 */
void Effect_SetPrim(unsigned int r, unsigned int g, unsigned int b, unsigned int a) {
    const uint8_t color[4] = {(uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a};
    memcpy(s_effect.model.prim, color, sizeof color);
}

/**
 * Sets the environment colour.
 * @param r Red byte.
 * @param g Green byte.
 * @param b Blue byte.
 * @param a Alpha byte.
 */
void Effect_SetEnv(unsigned int r, unsigned int g, unsigned int b, unsigned int a) {
    const uint8_t color[4] = {(uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a};
    memcpy(s_effect.model.env, color, sizeof color);
}

/**
 * Chooses where vertex colour comes from.
 * @param vertex True for the colour of each vertex record, false for white.
 */
void Effect_SetVertexColor(bool vertex) {
    s_effect.vertex_color = vertex;
}

/**
 * Sets the interpolation owner of the following draws.
 * @param owner Stable key of the thing drawn.
 */
void Effect_SetOwner(uint64_t owner) {
    s_effect.model.owner = owner;
}

/**
 * Sets the model view matrix the following draws are placed by.
 * @param matrix One packed matrix record, 64 bytes.
 */
void Effect_SetModelview(const void *matrix) {
    Graphu64_UnpackFixedMatrix(s_effect.matrix, Com_Opaque(matrix));
}

/**
 * Selects the material of the following draws, which play no animation until Effect_SetPlay.
 * @param material Registered material, or R_MATERIAL_NONE for none.
 */
static void select_material(uint32_t material) {
    s_effect.material = material;
    s_effect.model.play = (R_ImagePlay){0};
}

void Effect_SetPlay(const R_ImagePlay *play) {
    s_effect.model.play = *play;
}

/**
 * Selects no texture for the following draws.
 */
void Effect_SetUntextured(void) {
    select_material(R_MATERIAL_NONE);
    s_effect.width = 1;
    s_effect.height = 1;
}

/**
 * Selects an intensity texture as the effect texture.
 * @param texels Intensity bytes, row 0 on top.
 * @param width Width in texels.
 * @param height Height in texels.
 */
void Effect_SetIntensity(const uint8_t *texels, uint32_t width, uint32_t height) {
    select_material(Effect_MaterialIntensity(texels, width, height));
    s_effect.width = width;
    s_effect.height = height;
}

/**
 * Selects a texture frame by its pack keys as the effect texture.
 * @param frame_key Frame key of the world texture.
 * @param palette_key Palette key, 0 for a texture without a palette.
 * @param wrapS Wrap bits of s.
 * @param wrapT Wrap bits of t.
 * @param scaleS The gSPTexture scale of s, u0.16 with 65536 as one, that the game sends with the texture.
 * @param scaleT The gSPTexture scale of t.
 */
void Effect_SetTextureKeys(uint64_t frame_key, uint64_t palette_key, unsigned int wrapS, unsigned int wrapT,
                           unsigned int scaleS, unsigned int scaleT) {
    select_material(Effect_MaterialTexture(frame_key, palette_key, wrapS, wrapT, &s_effect.width, &s_effect.height));
    s_effect.scale_s = scaleS;
    s_effect.scale_t = scaleT;
}

/**
 * Sets a factor applied to the vertex texture coordinates.
 * @param scaleS Factor in s, 65536 is one.
 * @param scaleT Factor in t, 65536 is one.
 */
void Effect_SetUvScale(unsigned int scaleS, unsigned int scaleT) {
    s_effect.scale_s = scaleS;
    s_effect.scale_t = scaleT;
}

/**
 * Converts one vertex record into a placed renderer vertex.
 * @param record The record, 16 bytes in host order.
 * @param matrix Matrix placing the vertex, row vector convention with the translation in the last row.
 * @param out Receives the vertex.
 */
static void convert(const void *record, const float *matrix, R_Vertex *out) {
    EffectRecord v;
    memcpy(&v, record, sizeof v);
    const float x = (float)v.x, y = (float)v.y, z = (float)v.z;
    out->position[0] = x * matrix[0] + y * matrix[4] + z * matrix[8] + matrix[12];
    out->position[1] = x * matrix[1] + y * matrix[5] + z * matrix[9] + matrix[13];
    out->position[2] = x * matrix[2] + y * matrix[6] + z * matrix[10] + matrix[14];
    if (s_effect.vertex_color) {
        out->color[0] = (float)v.r / 255.0f;
        out->color[1] = (float)v.g / 255.0f;
        out->color[2] = (float)v.b / 255.0f;
        out->color[3] = (float)v.a / 255.0f;
    } else {
        for (int k = 0; k < 4; ++k)
            out->color[k] = 1.0f;
    }
    out->uv[0] = Effect_UvCoord(v.s, s_effect.scale_s, s_effect.width);
    out->uv[1] = Effect_UvCoord(v.t, s_effect.scale_t, s_effect.height);
}

/**
 * Appends one triangle to the strip scratch with degenerate joins so strips of separate triangles stay in order.
 * @param strip Strip scratch array.
 * @param length Current strip length, updated.
 * @param a First vertex.
 * @param b Second vertex.
 * @param c Third vertex.
 */
static void strip_triangle(R_Vertex *strip, size_t *length, const R_Vertex *a, const R_Vertex *b, const R_Vertex *c) {
    size_t n = *length;
    if (n != 0) {
        strip[n] = strip[n - 1];
        strip[n + 1] = *a;
        n += 2;
        if (n & 1u)
            strip[n++] = *a;
    }
    strip[n++] = *a;
    strip[n++] = *b;
    strip[n++] = *c;
    *length = n;
}

/**
 * Submits the strip scratch as one ribbon draw.
 * @param length Strip length in vertices.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int submit(size_t length) {
    /* Vertices are already transformed into world space by convert(), so pass owner = 0 to R_RibbonDraw
       rather than asking R_RibbonDraw to look up and reapply an R_INTERP_RIBBON pose. */
    R_ModelState state = s_effect.model;
    const CameraViewState *active = Camera_ActiveViewState();
    if (active != NULL) {
        state.view = active->viewport;
        state.scissor = active->scissor;
    }
    state.owner = 0;
    Geometry_StepGet(state.step);
    const uint32_t material = s_effect.material == R_MATERIAL_NONE ? Effect_MaterialUntextured() : s_effect.material;
    return R_RibbonDraw(s_strip, (uint32_t)length, material, &state);
}

/**
 * Draws indexed triangles of vertex records.
 * @param records Vertex records, EFFECT_VERTEX_BYTES each.
 * @param count Number of records.
 * @param indices Triangle list into records.
 * @param index_count Number of indices, a multiple of three.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Effect_DrawTriangles(const void *records, uint32_t count, const uint16_t *indices, uint32_t index_count) {
    const bool missing = records == NULL || indices == NULL;
    const bool malformed = count == 0 || index_count == 0 || index_count % 3u != 0;
    if (missing || malformed)
        return MOTECH_ERR_INVALID;
    reserve(&s_vertices, &s_vertex_capacity, count);
    for (uint32_t i = 0; i < count; ++i)
        convert((const uint8_t *)records + (size_t)i * EFFECT_VERTEX_BYTES, s_effect.matrix, &s_vertices[i]);
    const uint32_t triangles = index_count / 3u;
    reserve(&s_strip, &s_strip_capacity, (size_t)triangles * 6u);
    size_t length = 0;
    for (uint32_t t = 0; t < triangles; ++t) {
        const size_t first = (size_t)t * 3u;
        const uint16_t a = indices[first], b = indices[first + 1u], c = indices[first + 2u];
        if (a >= count || b >= count || c >= count)
            return MOTECH_ERR_INVALID;
        strip_triangle(s_strip, &length, &s_vertices[a], &s_vertices[b], &s_vertices[c]);
    }
    return submit(length);
}

/**
 * Draws the shared four vertex quad of a particle or marker as two triangles.
 * @param records Four vertex records.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Effect_DrawQuad(const void *records) {
    static const uint16_t indices[] = {0, 1, 2, 2, 3, 0};
    return Effect_DrawTriangles(records, 4, indices, 6);
}

/**
 * Draws one ribbon segment between two rows of vertex records.
 * @param first First row of count records.
 * @param second Second row of count records.
 * @param matrix_first Packed matrix record placing the first row.
 * @param matrix_second Packed matrix record placing the second row.
 * @param count Records per row.
 * @param closed True when the last record of a row joins the first.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Effect_DrawRibbon(const void *first, const void *second, const void *matrix_first, const void *matrix_second,
                      uint32_t count, bool closed) {
    const bool no_rows = first == NULL || second == NULL;
    const bool no_matrices = matrix_first == NULL || matrix_second == NULL;
    if (no_rows || no_matrices || count < 2)
        return MOTECH_ERR_INVALID;
    float m0[16], m1[16];
    Graphu64_UnpackFixedMatrix(m0, Com_Opaque(matrix_first));
    Graphu64_UnpackFixedMatrix(m1, Com_Opaque(matrix_second));
    const uint32_t points = closed ? count + 1u : count;
    reserve(&s_strip, &s_strip_capacity, (size_t)points * 2u);
    for (uint32_t i = 0; i < points; ++i) {
        const uint32_t at = i % count;
        const size_t pair = (size_t)i * 2u;
        convert((const uint8_t *)first + (size_t)at * EFFECT_VERTEX_BYTES, m0, &s_strip[pair]);
        convert((const uint8_t *)second + (size_t)at * EFFECT_VERTEX_BYTES, m1, &s_strip[pair + 1u]);
    }
    return submit((size_t)points * 2u);
}

/**
 * Sets the projection of one player view with an identity model view.
 * @param player Zero based player view.
 * @param projection 16 floats, the projection with any model transform folded in.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Effect_ViewSet(int player, const float *projection) {
    static const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    return R_ViewSet(player, projection, identity);
}
