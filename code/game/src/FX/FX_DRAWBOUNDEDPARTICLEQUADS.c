/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The draw of the impact marks, the blast smoke and the glow of level features, the per frame upkeep of the
 * effect lists, and the ribbon vertex and segment pools with the samples that feed them.
 */
#include <math.h>
#include <string.h>
#include "CAMERA/CAMERA_VIEW.H"
#include "COMMON/FIXED_STEP.H"
#include "qcommon/com_seat.h"
#include "renderer/r_decals.h"
#include "renderer/r_prop_glow.h"
#include "renderer/r_smoke.h"
#include "renderer/r_soft.h"
#include "ENGINE/GRAPHU64_MATH.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/GAME_SESSION.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "abi.h"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "FX/FX_LINE.H"
#include "FX/FX_DRAWBOUNDEDPARTICLEQUADS.H"
extern Box g_cameraVolumeBounds;
#include "RENDER/NATIVE_EFFECT.H"
#include "COMMON/S1.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/FRUSTUM.H"
#include "COMMON/OBJRECAT18V6.H"
#include "TYPES.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "SYSTEM/TEXTLOAD_RESETTEXTURECACHE.H"
#include "LISTS/LISTS.H"
#include "SYSTEM/LIST.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "RENDER/EFFECT_MATERIAL.H"
#include "SCENE/MATCH_TEXTURES.H"
#include "ANIM/ANIMATION_FRAME.H"
#include "COMMON/WORLD.H"
#include "FX/FX_BLOODPICTURE.H"
#include "PORT/GAME_FAIL.H"
#include "TEXTURE/TEXTURE_PALETTE.H"
#include "particle/PARTICLE_BINDFRAME.H"

/* The vertices of one frame buffer, and the number of mark records of a scene that holds no effect yet. */
enum { FX_MARK_RECORDS = 100, FX_RIBBON_VERTICES = 300 };
/* Vertex records hold positions in this share of a game unit, around the place of the thing drawn. */
enum { FX_MARK_STEPS = 64, FX_SMOKE_STEPS = 16, FX_UV_ONE = 32 };
/* The side of the impact mark of the cartridge, in texels. */
enum { FX_IMPACT_SIDE = 16 };

void Fx_ResetImpactEffects(void);

void Fx_UpdateAttachedEffects(void *);
extern void Fx_UpdateTimedCallbacks(void *owner);
extern void Textload_LocateTextureResource(s32 *resource, s32 texture);
extern void *Textload_RequestTextureVariation(s32 *resource, s32 variation, s32 palette);
extern void Cache_UnlockResource(void *cache, void *resource);
extern float g_frameElapsedTime;
extern void Graphu64_ConvertMatrixToFixed(f32 *, PackedMatrixWords *);
extern s32 g_impactMarkLaidThisFrame;
extern u32 g_lightingBufferIndex;
extern void CopyMatrix(void *, void *);
extern void ScaleMatrixLocal(void *matrix, f32 sx, f32 sy, f32 sz);
extern void Graphu64_ClampMatrixToFixedRange(f32 *matrixComponents);
extern void Fx_AppendRibbonSegment(void *effectSystem, void *ribbon, f32 *local);
extern void Graphu64_ConvertMatrixToFloat(f32 *, PackedMatrixWords *);

/* One vertex record of an effect draw, in host order. */
typedef struct FxRecord {
    s16 x, y, z;
    u16 flag;
    s16 s, t;
    u8 r, g, b, a;
} FxRecord;

static u8 FxByte(f32 share) {
    return (u8)(fminf(fmaxf(share, 0.0f), 1.0f) * 255.0f + 0.5f);
}

/* Places the following records around a point, in steps of a share of a game unit. */
static void PlaceRecords(const f32 origin[3], s32 steps) {
    const f32 scale = 1.0f / (f32)steps;
    f32 matrix[16] = {scale, 0.0f, 0.0f, 0.0f, 0.0f, scale, 0.0f, 0.0f, 0.0f, 0.0f, scale, 0.0f,
                      origin[0], origin[1], origin[2], 1.0f};
    PackedMatrixWords packed;

    Graphu64_ConvertMatrixToFixed(matrix, &packed);
    Effect_SetModelview(&packed);
}

static FxRecord RecordAt(const f32 point[3], const f32 origin[3], s32 steps, f32 s, f32 t) {
    return (FxRecord){(s16)lrintf((point[0] - origin[0]) * (f32)steps), (s16)lrintf((point[1] - origin[1]) * (f32)steps),
                      (s16)lrintf((point[2] - origin[2]) * (f32)steps), 0, (s16)lrintf(s), (s16)lrintf(t),
                      255, 255, 255, 255};
}

/* A tinted intensity image: one colour at both ends of the mix, so the image gives the coverage alone. */
static void SetTint(const f32 color[3], f32 alpha) {
    Effect_SetPrim(FxByte(color[0]), FxByte(color[1]), FxByte(color[2]), FxByte(alpha));
    Effect_SetEnv(FxByte(color[0]), FxByte(color[1]), FxByte(color[2]), 255);
}

static void BeginTintedDraws(void) {
    Effect_Begin();
    Effect_SetBlend(R_BLEND_ALPHA);
    Effect_SetMix(R_MIX_DUOTONE);
}

static bool InCameraVolume(const f32 pos[3]) {
    const bool below = pos[0] < g_cameraVolumeBounds.max.x && pos[1] < g_cameraVolumeBounds.max.y &&
                       pos[2] < g_cameraVolumeBounds.max.z;
    const bool above = g_cameraVolumeBounds.min.x <= pos[0] && g_cameraVolumeBounds.min.y <= pos[1] &&
                       g_cameraVolumeBounds.min.z <= pos[2];
    return below && above;
}

/* The vertex coordinate at the start of a picture and at its end, on both axes. */
typedef struct FxPictureSpan {
    f32 start, end;
} FxPictureSpan;

/* A clipped corner can lie a hair outside of its picture, and the coordinates of a sprite fill their 16 bits. */
static f32 PictureCoord(FxPictureSpan span, f32 share) {
    return span.start + (span.end - span.start) * fminf(fmaxf(share, 0.0f), 1.0f);
}

/* Draws the shape of a mark. The caller set its colours. */
static void DrawMark(const R_DecalMark *mark, FxPictureSpan span) {
    static FxRecord records[R_DECAL_VERTICES];
    static u16 indices[R_DECAL_VERTICES];
    size_t i;

    for (i = 0; i < mark->vertex_count; i++) {
        const MoTechSceneVertex *vertex = &mark->vertices[i];
        const f32 point[3] = {vertex->position.x, vertex->position.y, vertex->position.z};
        records[i] = RecordAt(point, mark->center, FX_MARK_STEPS, PictureCoord(span, vertex->u), PictureCoord(span, vertex->v));
        indices[i] = (u16)i;
    }
    PlaceRecords(mark->center, FX_MARK_STEPS);
    Effect_Check(Effect_DrawTriangles(records, (u32)mark->vertex_count, indices, (u32)mark->vertex_count));
}

/* Reads the mark of a place when the view can see it. */
static bool MarkInView(u32 place, R_DecalMark *mark) {
    return R_Decals_Get(place, mark) && InCameraVolume(mark->center);
}

/* The holes and the scorches, which show the impact mark of the cartridge. */
static bool DrawImpactMarks(void) {
    static const FxPictureSpan span = {0.0f, FX_IMPACT_SIDE * FX_UV_ONE};
    bool drew = false;
    u32 place;

    for (place = 0; place < R_DECAL_PLACES; place++) {
        R_DecalMark mark;
        if (!MarkInView(place, &mark)) {
            continue;
        }
        if (mark.kind != R_DECAL_BULLET && mark.kind != R_DECAL_SCORCH) {
            continue;
        }
        if (!drew) {
            BeginTintedDraws();
            Effect_SetIntensity(g_materialIntensityMaskTexture, FX_IMPACT_SIDE, FX_IMPACT_SIDE);
            drew = true;
        }
        SetTint(mark.color, mark.color[3]);
        DrawMark(&mark, span);
    }
    return drew;
}

/* Reads the mark of a place when it is one of a kind that the view can see. */
static bool KindInView(u32 place, R_DecalKind kind, R_DecalMark *mark) {
    return MarkInView(place, mark) && mark->kind == kind;
}

/* The place of the first mark of a kind that the view can see, or R_DECAL_PLACES. */
static u32 FirstInView(R_DecalKind kind) {
    R_DecalMark mark;
    u32 place = 0;

    while (place < R_DECAL_PLACES && !KindInView(place, kind, &mark)) {
        place++;
    }
    return place;
}

/* The two colours a picture of blood runs between where it holds intensities. One that holds colours shows its own. */
typedef struct BloodTint {
    u8 white[3], black[3];
} BloodTint;

/* Sets how the picture of blood shows, as a blood sprite does: by its texels in the palette, or between the two colours of its
 * effect in that palette. */
static BloodTint BeginBloodDraws(const EffectEntry *entry, const struct Shared_AnimFrame *format, s32 palette) {
    enum { FORMAT_PALETTE = 0, FORMAT_COLORS = 1, FORMAT_INTENSITY = 3 };
    BloodTint tint = {{255, 255, 255}, {0, 0, 0}};

    switch (format->kind) {
        case FORMAT_PALETTE:
        case FORMAT_COLORS:
            Effect_SetMix(R_MIX_TEXEL);
            break;
        case FORMAT_INTENSITY: {
            const struct CROMParticleColor_t *colors = Effect_PackRef(g_world.batchSlotPool.resource, entry->colorRef);
            if (colors == NULL) {
                G_Fatal("a blood mark is drawn with no effect pack loaded");
            }
            memcpy(tint.white, colors->m_WhiteColor, sizeof tint.white);
            memcpy(tint.black, colors->m_BlackColor, sizeof tint.black);
            Particle_OrderChannels(tint.white, palette);
            Particle_OrderChannels(tint.black, palette);
            Effect_SetMix(R_MIX_DUOTONE);
            break;
        }
        default:
            G_Fatal("texture %d of the blood marks has format %d", entry->textureId, format->kind);
    }
    Effect_SetEnv(tint.black[0], tint.black[1], tint.black[2], 255);
    return tint;
}

/* The marks that show the picture of blood: blood itself in the palette of the match, and oil, which takes the cover of the
 * picture alone and is dark all over. As with a sprite, nothing shows until the cache has read the texture. */
static bool DrawSplatters(R_DecalKind kind, s32 palette) {
    /* The corners of the sprite quad (Batch_InitSlotPool), so a picture that is stored as a half shows whole. */
    static const FxPictureSpan span = {-32768.0f, 0.0f};
    Shared_AnimInfo info;
    s32 address[2];
    u32 place = FirstInView(kind);
    BloodTint tint = {0};

    if (place == R_DECAL_PLACES) {
        return false;
    }
    const EffectEntry *entry = Fx_BloodPictureOf(g_world.batchSlotPool.resource).entry;
    Textload_LocateTextureResource(address, entry->textureId);
    void *texture = Textload_RequestTextureVariation(address, -1, palette);
    if (texture == 0) {
        return false;
    }
    Textload_ReadTextureAnimationInfo(texture, &info);
    if (info.count <= 0) {
        G_Fatal("texture %d of the blood marks has no frame", entry->textureId);
    }
    BeginTintedDraws();
    Particle_BindFrame(texture, info.frame, entry->flags, 0);
    if (kind == R_DECAL_BLOOD) {
        tint = BeginBloodDraws(entry, info.frame, palette);
    }
    for (; place < R_DECAL_PLACES; place++) {
        R_DecalMark mark;
        if (!KindInView(place, kind, &mark)) {
            continue;
        }
        if (kind == R_DECAL_BLOOD) {
            Effect_SetPrim(tint.white[0], tint.white[1], tint.white[2], FxByte(mark.color[3]));
        } else {
            SetTint(mark.color, mark.color[3]);
        }
        DrawMark(&mark, span);
    }
    Cache_UnlockResource(0, texture);
    return true;
}

/* The blood and the oil on the level. A match that shows no blood hides those it had. */
static bool DrawBloodMarks(void) {
    if (g_gameSettings.bloodMode == BLOOD_NONE) {
        return false;
    }
    const bool blood = DrawSplatters(R_DECAL_BLOOD, Particle_BloodPalette());
    return DrawSplatters(R_DECAL_OIL, TEXTURE_PALETTE_STORED) || blood;
}

/* The view being drawn: its unit right, up and ahead, and what a depth along ahead starts from. */
typedef struct FxView {
    f32 right[3], up[3], ahead[3];
    f32 offset;
} FxView;

/* How far before the eye a point lies. */
static f32 ViewDepth(const FxView *view, const f32 point[3]) {
    return point[0] * view->ahead[0] + point[1] * view->ahead[1] + point[2] * view->ahead[2] + view->offset;
}

/* Reads the view being drawn from the gradients of its clip x, y and w. False outside a camera draw. */
static bool ReadView(FxView *view) {
    const CameraViewState *active = Camera_ActiveViewState();
    f32 projection[16];
    s32 player = 0;
    s32 k;

    if (active == 0) {
        return false;
    }
    while (player < COM_SEAT_MAX && Camera_ViewState(player) != active) {
        player++;
    }
    if (player == COM_SEAT_MAX) {
        return false;
    }
    if (R_ViewGet(player, projection, 0) != MOTECH_OK) {
        return false;
    }
    const f32 wide = sqrtf(projection[0] * projection[0] + projection[4] * projection[4] + projection[8] * projection[8]);
    const f32 tall = sqrtf(projection[1] * projection[1] + projection[5] * projection[5] + projection[9] * projection[9]);
    const f32 deep = sqrtf(projection[3] * projection[3] + projection[7] * projection[7] + projection[11] * projection[11]);
    if (!(wide > 0.0f) || !(tall > 0.0f) || !(deep > 0.0f)) {
        return false;
    }
    for (k = 0; k < 3; k++) {
        const size_t column = (size_t)k * 4u;
        view->right[k] = projection[column] / wide;
        view->up[k] = projection[column + 1u] / tall;
        view->ahead[k] = projection[column + 3u] / deep;
    }
    view->offset = projection[15] / deep;
    return true;
}

/* Writes the records of the puffs of a plume that the view sees, around its origin, and returns how many puffs it wrote. */
static u32 PlaceSmoke(const R_SmokeCloud *cloud, const FxView *view, FxRecord records[R_SMOKE_PUFFS * 4]) {
    const f32 full = (f32)(R_SMOKE_MASK_SIZE * FX_UV_ONE);
    const f32 uv[4][2] = {{0.0f, 0.0f}, {full, 0.0f}, {full, full}, {0.0f, full}};
    const f32 blastDepth = ViewDepth(view, cloud->origin);
    u32 count = 0;

    for (size_t i = 0; i < cloud->puff_count; i++) {
        R_SmokePuff puff = cloud->puffs[i];
        const f32 depth = ViewDepth(view, puff.position), pull = R_Smoke_Pull(depth, blastDepth);
        const u8 alpha = FxByte(puff.alpha * R_Smoke_NearShare(depth - pull));
        f32 corners[4][3];
        if (alpha == 0) {
            continue;
        }
        for (u32 k = 0; k < 3; k++) {
            puff.position[k] -= view->ahead[k] * pull;
        }
        R_Smoke_Corners(&puff, view->right, view->up, corners);
        for (u32 c = 0; c < 4; c++) {
            FxRecord *record = &records[count * 4 + c];
            *record = RecordAt(corners[c], cloud->origin, FX_SMOKE_STEPS, uv[c][0], uv[c][1]);
            record->a = alpha;
        }
        count++;
    }
    return count;
}

/* How far before a wall or the floor a plume starts to fade. */
static f32 SmokeSoft(const R_SmokeCloud *cloud) {
    f32 largest = 0.0f;

    for (size_t i = 0; i < cloud->puff_count; i++) {
        largest = fmaxf(largest, cloud->puffs[i].radius);
    }
    return R_SoftSmoke(largest);
}

/* The smoke of the blasts, one draw a plume. Its picture runs from the dark to the light colour of the plume, so the lumps
 * of a cloud stand out from a dark and from a bright wall in either lighting. */
static bool DrawSmoke(void) {
    static const u16 quad[6] = {0, 1, 2, 2, 3, 0};
    static R_SmokeCloud clouds[R_SMOKE_PLUMES];
    const size_t count = R_Smoke_Clouds(clouds, R_SMOKE_PLUMES);
    u16 indices[R_SMOKE_PUFFS * 6];
    FxView view;

    if (count == 0 || !ReadView(&view)) {
        return false;
    }
    for (u32 i = 0; i < R_SMOKE_PUFFS * 6; i++) {
        indices[i] = (u16)(i / 6 * 4 + quad[i % 6]);
    }
    Effect_Begin();
    Effect_SetBlend(R_BLEND_ALPHA);
    Effect_SetMix(R_MIX_DUOTONE_FADED);
    Effect_SetVertexColor(true);
    Effect_SetIntensity(R_Smoke_Mask(R_SMOKE_MASK_BILLOW), R_SMOKE_MASK_SIZE, R_SMOKE_MASK_SIZE);
    for (size_t i = 0; i < count; i++) {
        const R_SmokeCloud *cloud = &clouds[i];
        FxRecord records[R_SMOKE_PUFFS * 4];
        const u32 puffs = PlaceSmoke(cloud, &view, records);
        if (puffs == 0) {
            continue;
        }
        PlaceRecords(cloud->origin, FX_SMOKE_STEPS);
        Effect_SetSoft(SmokeSoft(cloud));
        Effect_SetPrim(FxByte(cloud->light[0]), FxByte(cloud->light[1]), FxByte(cloud->light[2]), 255);
        Effect_SetEnv(FxByte(cloud->dark[0]), FxByte(cloud->dark[1]), FxByte(cloud->dark[2]), 255);
        Effect_Check(Effect_DrawTriangles(records, puffs * 4, indices, puffs * 6));
    }
    return true;
}

/* The sunbeam glow of the features of this view (r_prop_glow.h): added light, depth tested and writing no depth. */
static bool DrawPropGlow(void) {
    static R_GlowShape shapes[R_GLOW_MAX_SHAPES];
    static const u16 indices[6] = {0, 1, 2, 2, 3, 0};
    const f32 full = (f32)(R_GLOW_MASK_SIZE * FX_UV_ONE);
    const f32 uv[4][2] = {{0.0f, 0.0f}, {full, 0.0f}, {full, full}, {0.0f, full}};
    const size_t count = R_PropGlow_Kept(shapes, R_GLOW_MAX_SHAPES);
    u32 kind;
    size_t i;
    s32 c;

    for (kind = 0; count != 0 && kind < R_GLOW_KINDS; kind++) {
        BeginTintedDraws();
        Effect_SetBlend(R_BLEND_ADDITIVE);
        Effect_SetIntensity(R_PropGlow_Mask((R_GlowKind)kind), R_GLOW_MASK_SIZE, R_GLOW_MASK_SIZE);
        for (i = 0; i < count; i++) {
            const R_GlowShape *shape = &shapes[i];
            FxRecord records[4];
            if (shape->kind != (R_GlowKind)kind) {
                continue;
            }
            for (c = 0; c < 4; c++) {
                records[c] = RecordAt(shape->corners[c], shape->center, FX_SMOKE_STEPS, uv[c][0], uv[c][1]);
            }
            PlaceRecords(shape->center, FX_SMOKE_STEPS);
            SetTint(shape->color, shape->alpha);
            Effect_Check(Effect_DrawTriangles(records, 4, indices, 6));
        }
    }
    return count != 0;
}

/* The longest piece of a line, whose vertex records then fit their 16 bits, and the most pieces of one line. */
static constexpr f32 FX_LINE_PIECE = 2000.0f;
enum { FX_LINE_PIECES = 64 };

void Fx_DrawLine(CVector3 from, CVector3 to, f32 width, const f32 color[3], f32 alpha) {
    static const u16 indices[6] = {0, 1, 2, 2, 3, 0};
    /* The middle row of the stroke mask runs across the line, so it fades to both edges and to no end. */
    const f32 full = (f32)(R_SMOKE_MASK_SIZE * FX_UV_ONE), middle = 0.5f * full;
    const f32 first[3] = {from.x, from.y, from.z}, way[3] = {to.x - from.x, to.y - from.y, to.z - from.z};
    const f32 length = sqrtf(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
    FxView view;
    f32 side[3];

    if (!(length > 0.0f) || !ReadView(&view)) {
        return;
    }
    const f32 *const right = view.right, *const up = view.up;
    const f32 look[3] = {right[1] * up[2] - right[2] * up[1], right[2] * up[0] - right[0] * up[2], right[0] * up[1] - right[1] * up[0]};
    side[0] = way[1] * look[2] - way[2] * look[1];
    side[1] = way[2] * look[0] - way[0] * look[2];
    side[2] = way[0] * look[1] - way[1] * look[0];
    const f32 across = sqrtf(side[0] * side[0] + side[1] * side[1] + side[2] * side[2]);
    if (!(across > 0.0f)) {
        return; /* it runs straight away from the eye */
    }
    const s32 wanted = (s32)(ceilf(length / FX_LINE_PIECE)), pieces = wanted < FX_LINE_PIECES ? wanted : FX_LINE_PIECES;
    BeginTintedDraws();
    Effect_SetBlend(R_BLEND_ADDITIVE);
    Effect_SetIntensity(R_Smoke_Mask(R_SMOKE_MASK_STROKE), R_SMOKE_MASK_SIZE, R_SMOKE_MASK_SIZE);
    SetTint(color, alpha);
    for (s32 piece = 0; piece < pieces; piece++) {
        f32 ends[2][3], origin[3], corners[4][3];
        FxRecord records[4];
        for (s32 k = 0; k < 3; k++) {
            const f32 half = side[k] / across * 0.5f * width;
            ends[0][k] = first[k] + way[k] * (f32)piece / (f32)wanted;
            ends[1][k] = first[k] + way[k] * (f32)(piece + 1) / (f32)wanted;
            origin[k] = 0.5f * (ends[0][k] + ends[1][k]);
            corners[0][k] = ends[0][k] - half;
            corners[1][k] = ends[0][k] + half;
            corners[2][k] = ends[1][k] + half;
            corners[3][k] = ends[1][k] - half;
        }
        for (s32 c = 0; c < 4; c++) {
            records[c] = RecordAt(corners[c], origin, FX_SMOKE_STEPS, c == 1 || c == 2 ? full : 0.0f, middle);
        }
        PlaceRecords(origin, FX_SMOKE_STEPS);
        Effect_Check(Effect_DrawTriangles(records, 4, indices, 6));
    }
    Geometry_InvalidateMaterialKeys();
    TextLoad_ResetTextureCache();
}

void Fx_RegisterMasks(void) {
    u32 kind;

    Effect_MaterialIntensity(g_materialIntensityMaskTexture, FX_IMPACT_SIDE, FX_IMPACT_SIDE);
    for (kind = 0; kind < R_SMOKE_MASKS; kind++) {
        Effect_MaterialIntensity(R_Smoke_Mask((R_SmokeMask)kind), R_SMOKE_MASK_SIZE, R_SMOKE_MASK_SIZE);
    }
    for (kind = 0; kind < R_GLOW_KINDS; kind++) {
        Effect_MaterialIntensity(R_PropGlow_Mask((R_GlowKind)kind), R_GLOW_MASK_SIZE, R_GLOW_MASK_SIZE);
    }
}

/* Draws the marks inside the camera volume, the smoke and the glow of level features. */
void Fx_DrawBoundedParticleQuads(RibbonWorld *scene) {
    bool drew;

    if (scene == 0) {
        return;
    }
    drew = DrawImpactMarks();
    drew = DrawBloodMarks() || drew;
    drew = DrawSmoke() || drew;
    drew = DrawPropGlow() || drew;
    if (drew) {
        Geometry_InvalidateMaterialKeys();
        TextLoad_ResetTextureCache();
    }
}

/* The red dot where a laser ends, in the colour of its beam. */
void Fx_DrawRedParticleQuad(const void *matrixAddress) {
    static const f32 red[3] = {200.0f / 255.0f, 0.0f, 0.0f};

    if (matrixAddress == 0) {
        return;
    }
    BeginTintedDraws();
    Effect_SetIntensity(g_materialIntensityMaskTexture, FX_IMPACT_SIDE, FX_IMPACT_SIDE);
    Effect_SetUvScale(0x8000u, 0x8000u);
    SetTint(red, 150.0f / 255.0f);
    Effect_SetModelview(matrixAddress);
    Effect_Check(Effect_DrawQuad(g_particleQuadVertices));
    Geometry_InvalidateMaterialKeys();
    TextLoad_ResetTextureCache();
}

/* Time into the thirtieth of a second that the marks age on. */
static float s_markSeconds;

void Fx_UpdateEffectLists(void *owner) {
    const RibbonWorld *scene = owner;

    g_impactMarkLaidThisFrame = 0;
    /* A scene with every record free is new, so what the last level left goes. */
    if (scene != 0 && scene->recordList.count == FX_MARK_RECORDS) {
        Fx_ResetImpactEffects();
        s_markSeconds = 0.0f;
    }
    if (g_gameSession.simFrozen == 0) {
        if (Game_TimerStep(&s_markSeconds, (float)g_tickSeconds, Game_StepSeconds(GAME_AUTHORED_STEP))) {
            R_Decals_Advance();
        }
        R_Smoke_Advance(g_frameElapsedTime / (f32)GAME_TIME_UNITS_PER_SECOND);
        Fx_UpdateAttachedEffects(owner);
        Fx_UpdateTimedCallbacks(owner);
    }
}

/* Takes a row of vertices from this frame's buffer, or NULL when the buffer cannot hold it. */
void *Fx_AllocateRibbonVertices(void *vertexPool, s32 vertexCount) {
    struct RibbonVertexPool *pool = vertexPool;
    s32 avail;
    void *head;

    if (pool == 0 || vertexCount < 0) {
        return 0;
    }
    avail = pool->remaining;
    if (avail < vertexCount) {
        return 0;
    }
    head = pool->next;
    pool->remaining = avail - vertexCount;
    pool->next = (Vtx *)pool->next + vertexCount;
    return head;
}

/** Reset the object and compute its trailing-data end pointer. */
void Fx_ResetRibbonVertexPool(void *object) {
    struct RibbonVertexPool *pool = object;
    u32 index = g_lightingBufferIndex;
    if (pool == 0) {
        return;
    }
    pool->state = 0;
    pool->remaining = FX_RIBBON_VERTICES;
    pool->next = pool->vertices[index];
}

void *Fx_AllocateRibbonSegment(RibbonWorld *ribbonWorld, void *ribbon) {
    ItemMenuRenderNode *node = ribbon;
    void *actors;

    if (ribbonWorld == 0 || node == 0) {
        return 0;
    }
    actors = ribbonWorld->actorList.head;
    if (actors != 0) {
        Lists_Remove((struct ListLinkHeader *)&ribbonWorld->actorList, (ListLink *)actors);
        Lists_Append((void *)&node->vertices, actors);
    }
    return actors;
}

void Fx_FreeRibbonSegment(RibbonWorld *ribbonWorld, ItemMenuRenderNode *ribbon, RibbonSegment *segment) {
    if (ribbonWorld == 0 || ribbon == 0 || segment == 0) {
        return;
    }
    ribbon->length = ribbon->length - segment->segmentLength;
    Lists_Remove((struct ListLinkHeader *)&ribbon->vertices, (ListLink *)segment);
    Lists_Append(&ribbonWorld->actorList, segment);
}

/* Grows every live ribbon of an actor from the bone its record names. */
void Fx_AddActorRibbonSamples(RibbonWorld *ribbonWorld, void *actor, char *boneMatrices) {
    f32 quadMatrix[16];
    ItemMenuRenderNode *node;

    /* A missing actor would match every ribbon that already let go. */
    if (ribbonWorld == 0 || actor == 0 || boneMatrices == 0) {
        return;
    }
    for (node = ribbonWorld->lists.inactive.head; node != 0; node = node->next) {
        if (node->object == actor && node->value > 0.0f && node->node != 0) {
            const s32 bone = ((struct EffectBoneNode *)node->node)->matrixIndex;
            if (bone < 0) {
                continue;
            }
            CopyMatrix(quadMatrix, boneMatrices + (size_t)bone * sizeof quadMatrix);
            ScaleMatrixLocal(quadMatrix, g_particleQuadMatrixScale, g_particleQuadMatrixScale, g_particleQuadMatrixScale);
            Graphu64_ClampMatrixToFixedRange(quadMatrix);
            Fx_AppendRibbonSegment(ribbonWorld, node, quadMatrix);
        }
    }
}

void Fx_AddParticleRibbonSamples(RibbonWorld *ribbonWorld, Shared_Particle *particle, PackedMatrixWords *packedMatrixWords) {
    f32 local[16];
    f32 scale;
    ItemMenuRenderNode *node;

    if (ribbonWorld == 0 || particle == 0 || packedMatrixWords == 0) {
        return;
    }
    for (node = ribbonWorld->lists.inactive.head; node != 0; node = node->next) {
        if (node->object == particle && node->value > 0.0f) {
            Graphu64_ConvertMatrixToFloat(local, packedMatrixWords);
            scale = g_particleRibbonActorScale;
            if (((EffectEntry *)particle->desc)->rangeModeFlag != 0) {
                scale = g_particleRibbonSpecialActorScale;
            }
            ScaleMatrixLocal(local, scale, scale, scale);
            Graphu64_ClampMatrixToFixedRange(local);
            Fx_AppendRibbonSegment(ribbonWorld, node, local);
        }
    }
}

void Fx_ResetEffectContribution(EffectContribution *contribution, s32 effectId) {
    if (contribution == 0) {
        return;
    }
    contribution->scale = g_effectContributionInitialScale[0];
    contribution->id = effectId;
    contribution->state = 0;
    contribution->stateC = 0;
    contribution->state10 = 0;
    contribution->weight = 0;
    contribution->x = 0;
    contribution->y = 0;
    contribution->z = 0;
}
