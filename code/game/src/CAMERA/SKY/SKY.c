#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "include_asm.h"
#include "COMMON/DESCRIPTORRECAT29.H"
#include "SCHED/SKY_POSTSCREENMESSAGE.H"
#include "COMMON/RESIDENTSTATE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/APPROACHLOCATION.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/FRUSTUM.H"
#include "TEXTURE/TEXTLOAD_REQUESTTEXTUREVARIATION.H"
#include "COMMON/WORLD.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/S1.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "SYSTEM/LIST.H"
#include "GSKY/SKY.H"
#include "CAMERA/CAMERA_VIEW.H"
#include "PORT/GAME_FAIL.H"
#include "SCENE/LEVEL_SECTIONS.H"
#include "SCENE/MATCH_TEXTURES.H"
#include "COMMON/FIXED_STEP.H"
#include "assets/pack_sky.h"
#include "assets/pack_texture.h"
#include "level/level_build.h"
#include "motech/status.h"
#include "renderer/r_draw.h"
#include "renderer/r_interp.h"
#include "renderer/r_model.h"
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { SKY_FAN_MAX_TRIANGLES = 4 };

/* The five points of a fan, the centre first, with its fade, texture scroll and colours. */
typedef struct SkyFanInput {
    float points[5][3];
    float fan_centre_y;
    float fan_rim_y_sum;
    uint8_t centre[3];
    uint8_t rim[3];
    uint8_t env[3];
    float fade;
    float offset_s;
    float offset_t;
    float scale_s;
    float scale_t;
    uint32_t texture_width;
    uint32_t texture_height;
} SkyFanInput;

/* The shift of a whole number of periods that brings one texture axis of a triangle back toward zero. */
static float sky_fan_wrap_shift(const float tex[3], float period) {
    float highest = tex[2];
    float lowest = tex[2];
    for (int i = 1; i >= 0; i--) {
        if (!(tex[i] <= highest)) {
            highest = tex[i];
        }
        if (!(lowest <= tex[i])) {
            lowest = tex[i];
        }
    }
    if (period <= highest) {
        return (float)(int32_t)(highest / period) * -period;
    }
    if (lowest <= -period) {
        return (float)(int32_t)(lowest / period) * period;
    }
    return 0.0f;
}

/**
 * Builds the visible triangles of a sky fan as render vertices with final float texture coordinates.
 * The fan faces the viewer or the far side by the sign of the fan centre against its rim, and the texture
 * coordinates wrap every 10240 units so a long scroll keeps its precision.
 * @param in The fan points, colours and scroll.
 * @param out Room for three vertices per triangle.
 * @return Vertices written, a multiple of three.
 */
static size_t sky_fan_build(const SkyFanInput *in, R_Vertex out[3 * SKY_FAN_MAX_TRIANGLES]) {
    static const uint8_t faces[4][3] = {{0, 1, 3}, {0, 3, 4}, {0, 4, 2}, {0, 2, 1}};
    const float texture_period = 5120.0f;
    const float wrap_period = 10240.0f;
    const bool below = in->fan_centre_y < in->fan_rim_y_sum * 0.25f;
    const float inv_w = in->scale_s / ((float)in->texture_width * 32.0f);
    const float inv_h = in->scale_t / ((float)in->texture_height * 32.0f);
    size_t vertices = 0;
    for (int face = 0; face < 4; face++) {
        const float *tri[3] = {in->points[faces[face][0]], in->points[faces[face][1]], in->points[faces[face][2]]};
        const float ax = tri[1][0] - tri[0][0], az = tri[1][2] - tri[0][2];
        const float bx = tri[2][0] - tri[1][0], bz = tri[2][2] - tri[1][2];
        const float normal_y = (az * bx) - (ax * bz);
        const bool draw = normal_y <= 0.0f ? !below : below;
        float tex_s[3], tex_t[3];
        if (!draw) {
            continue;
        }
        for (int i = 0; i < 3; i++) {
            tex_s[i] = tri[i][0] - tri[0][0] * 0.5f + in->offset_s;
            tex_t[i] = tri[i][2] - tri[0][2] * 0.5f + in->offset_t;
        }
        const float shift_s = sky_fan_wrap_shift(tex_s, wrap_period);
        const float shift_t = sky_fan_wrap_shift(tex_t, wrap_period);
        for (int i = 0; i < 3; i++) {
            R_Vertex *v = &out[vertices++];
            const bool centre = faces[face][i] == 0;
            const uint8_t *colour = centre ? in->centre : in->rim;
            const float factor = 16384.0f / texture_period;
            v->position[0] = (float)(int32_t)tri[i][0];
            v->position[1] = (float)(int32_t)tri[i][1];
            v->position[2] = (float)(int32_t)tri[i][2];
            v->uv[0] = (float)(int16_t)(int32_t)((tex_s[i] + shift_s) * factor) * inv_w;
            v->uv[1] = (float)(int16_t)(int32_t)((tex_t[i] + shift_t) * factor) * inv_h;
            for (int c = 0; c < 3; c++) {
                v->color[c] = (float)colour[c] / 255.0f * (float)in->env[c] / 255.0f;
            }
            v->color[3] = centre ? (float)(uint8_t)(uint32_t)in->fade / 255.0f : 0.0f;
        }
    }
    return vertices;
}

/* The cloud layers of a pack arena are a disc around the camera: rings whose alpha follows the fall of the opacity. */
enum { PACK_SKY_RINGS = 8, PACK_SKY_SECTORS = 32, PACK_SKY_STRIP = PACK_SKY_RINGS * (2 * (PACK_SKY_SECTORS + 1) + 2) };

/* The sky of the arena in play, read at its first draw, and the time its clouds have drifted. */
static struct {
    uint32_t level;
    uint32_t generation;
    bool read;
    bool present;
    Pack_Sky sky;
    R_MaterialHandle material;
    float seconds;
} s_packSky;

/** Registers the cloud picture of a sky, whose colour alone counts, as a repeating material. A fault stops the run. */
static R_MaterialHandle sky_pack_material(const char *path) {
    Pack_Image image;
    const int status = Pack_ImageLoad(Scene_LevelsVfs(), path, &image);
    if (status != MOTECH_OK) {
        G_Fatal("sky picture %s did not load, status %d", path, status);
    }
    for (size_t i = 0; i < (size_t)image.width * image.height; i++) {
        image.rgba[4 * i + 3] = 255;
    }
    R_MaterialSpec spec = R_MaterialDefault(R_RegisterTexture(image.width, image.height, image.rgba));
    Pack_ImageFree(&image);
    spec.state.sampler.wrap_u = R_WRAP_REPEAT;
    spec.state.sampler.wrap_v = R_WRAP_REPEAT;
    spec.state.sampler.filter = R_FILTER_LINEAR;
    const R_MaterialHandle material = spec.texture == R_TEXTURE_NONE ? R_MATERIAL_NONE : R_RegisterMaterial(&spec);
    if (material == R_MATERIAL_NONE) {
        G_Fatal("sky picture %s did not register", path);
    }
    return material;
}

/**
 * Reads the sky of an arena when another arena or another mount is in play than at the last call.
 * @return True for an arena with a sky. A sky.json that breaks motech.sky/1 stops the run.
 */
static bool sky_pack_read(const Pack_Arena *arena) {
    const uint32_t generation = (uint32_t)motech_vfs_generation(Scene_LevelsVfs());
    char why[200];
    if (s_packSky.read && s_packSky.level == arena->level && s_packSky.generation == generation) {
        return s_packSky.present;
    }
    const int status = Pack_SkyLoad(Scene_LevelsVfs(), arena->directory, &s_packSky.sky, why, sizeof why);
    if (status != MOTECH_OK && status != MOTECH_ERR_NOT_FOUND) {
        G_Fatal("%s/sky.json was refused with status %d: %s", arena->directory, status, why);
    }
    s_packSky.present = status == MOTECH_OK;
    if (s_packSky.present) {
        s_packSky.material = sky_pack_material(s_packSky.sky.texture);
    }
    s_packSky.level = arena->level;
    s_packSky.generation = generation;
    s_packSky.read = true;
    return s_packSky.present;
}

void Sky_RegisterPackClouds(void) {
    const Level *level = Level_InPlay();
    if (level != NULL) {
        sky_pack_read(Level_ArenaOf(level));
    }
}

/**
 * Builds one cloud layer as a triangle strip in game units around the camera.
 * @param eye Camera position in game units.
 * @return Vertices written, none for a layer that does not show from this height.
 */
static uint32_t sky_pack_layer(const Pack_Sky *sky, const Pack_SkyLayer *layer, const CVector3 *eye, float seconds,
                               R_Vertex out[PACK_SKY_STRIP]) {
    float at[3]; /* the camera in the pack, whose x the game mirrors */
    Level_ToMetres((const float[3]){eye->x, eye->y, eye->z}, at);
    const float eye_x = at[0], eye_y = at[1], eye_z = at[2];
    const float above = layer->height + sky->rise * eye_y - eye_y;
    const float shown = fminf((above - sky->fade[0]) / (sky->fade[1] - sky->fade[0]), 1.0f);
    uint32_t count = 0;
    if (!(shown > 0.0f)) {
        return 0;
    }
    /* The texture coordinates under the camera, kept below one repeat so a long drift keeps its precision. */
    const float u = fmodf((eye_x * (1.0f - sky->slide) + sky->drift[0] * seconds) / layer->tile, 1.0f);
    const float v = fmodf((eye_z * (1.0f - sky->slide) + sky->drift[1] * seconds) / layer->tile, 1.0f);
    for (int ring = 0; ring < PACK_SKY_RINGS; ring++) {
        for (int sector = 0; sector <= PACK_SKY_SECTORS; sector++) {
            const float angle = (float)(sector % PACK_SKY_SECTORS) * (6.2831853f / (float)PACK_SKY_SECTORS);
            for (int rim = 0; rim < 2; rim++) {
                const float part = (float)(ring + rim) / (float)PACK_SKY_RINGS;
                const float x = cosf(angle) * part * sky->reach;
                const float z = sinf(angle) * part * sky->reach;
                const R_Vertex corner = {
                    .position = {eye->x + x * LEVEL_UNITS_PER_METRE, eye->y + above * LEVEL_UNITS_PER_METRE,
                                 eye->z + z * LEVEL_UNITS_PER_METRE},
                    .uv = {u - x / layer->tile, v + z / layer->tile},
                    .color = {1.0f, 1.0f, 1.0f, layer->opacity * shown * (1.0f - part) * (1.0f - part)},
                };
                /* Two repeated corners join this ring to the one before with triangles of no area. */
                if (ring != 0 && sector == 0 && rim == 0) {
                    out[count] = out[count - 1];
                    count++;
                    out[count++] = corner;
                }
                out[count++] = corner;
            }
        }
    }
    return count;
}

/* The state a part of the sky draws with: blended over the view's own viewport, tested against depth. */
static R_ModelState sky_view_state(const GameplayCamera *view, const char *part) {
    const int player = Camera_PlayerOf(view);
    const CameraViewState *viewState = Camera_ViewState(player);
    if (viewState == NULL) {
        G_Fatal("%s drawn for player %d before the camera solved its view", part, player);
    }
    R_ModelState state = {0};
    state.view = viewState->viewport;
    state.scissor = viewState->scissor;
    state.prim[0] = state.prim[1] = state.prim[2] = state.prim[3] = 255;
    state.env[0] = state.env[1] = state.env[2] = state.env[3] = 255;
    state.blend = R_BLEND_ALPHA;
    state.zbuffer = true;
    return state;
}

/* Draws the clouds of a pack arena for one view, over the walls already drawn, which hide them by depth. */
static void sky_pack_draw(const GameplayCamera *view) {
    static R_Vertex strip[PACK_SKY_STRIP];
    const Level *level = Level_InPlay();
    if (level == NULL || !sky_pack_read(Level_ArenaOf(level))) {
        return;
    }
    R_ModelState state = sky_view_state(view, "pack sky");
    /* The clouds go along with the eye by the shares the sky names, so they glide with it by the same. */
    (void)R_InterpGlobalStep((uint64_t)(uintptr_t)view, state.step);
    state.step[0] *= s_packSky.sky.slide;
    state.step[1] *= s_packSky.sky.rise;
    state.step[2] *= s_packSky.sky.slide;
    for (uint32_t i = 0; i < s_packSky.sky.layer_count; i++) {
        const uint32_t count =
            sky_pack_layer(&s_packSky.sky, &s_packSky.sky.layers[i], &view->corners[0], s_packSky.seconds, strip);
        if (count != 0) {
            const int status = R_RibbonDraw(strip, count, s_packSky.material, &state);
            if (status != MOTECH_OK) {
                G_Fatal("pack sky layer %u did not draw, status %d", (unsigned)i, status);
            }
        }
    }
}

/* 8023A284_4.CPP */
extern void Cache_UnlockResource(void *, CacheResourceNode *);
extern void Graphu64_CrossVectors(CVector3 *, CVector3 *, CVector3 *);

/* The frame a layer shows at its phase; a layer that plays backwards wraps to its last frame. */
static s32 sky_fan_frame(const SkyLayerRuntimeView *object, const u8 *frame, s32 count) {
    const f32 phase = object->phase / (f32)frame[1];
    s32 index = (s32)phase % count;
    if (index < 0) {
        index += count;
    }
    return index;
}

/* The colours of the fan by the texture's format: a tinted picture takes the layer's, a coloured one stays white. */
static void sky_fan_colour(SkyFanInput *fan, const CROMSkyLayer *descriptor, s32 format) {
    switch (format) {
    case 2: case 3:
        fan->centre[0] = descriptor->red;
        fan->centre[1] = descriptor->green;
        fan->centre[2] = descriptor->blue;
        break;
    case 0: case 1:
        fan->centre[0] = fan->centre[1] = fan->centre[2] = 255;
        break;
    default:
        abort();
    }
    memcpy(fan->rim, fan->centre, sizeof fan->rim);
    fan->env[0] = fan->env[1] = fan->env[2] = 255;
    if (format == 2) {
        fan->env[0] = descriptor->envRed;
        fan->env[1] = descriptor->envGreen;
        fan->env[2] = descriptor->envBlue;
    }
}

/* A layer fades out as the eye closes in on its depth. */
static f32 sky_fan_fade(const SkyLayerRuntimeView *object, const CROMSkyLayer *descriptor, f32 eyeHeight) {
    f32 distance = eyeHeight - object->depth;
    f32 fade = descriptor->alpha;
    if (distance < 0.0f) {
        distance = -distance;
    }
    if (distance < descriptor->fadeDepth) {
        const f32 offset = distance - descriptor->fadeDepth * 0.25f;
        fade = offset < 0.0f ? 0.0f : offset * fade / (descriptor->fadeDepth * 0.75f);
    }
    return fade * (object->throttle * object->opacity);
}

/* The view's eye and far corners laid onto the layer's depth, the corners pulled in to the clip plane. */
static void sky_fan_points(SkyFanInput *fan, GameplayCamera *view, f32 depth) {
    for (s32 i = 0; i < 5; i++) {
        fan->points[i][0] = view->corners[i].x;
        fan->points[i][1] = depth;
        fan->points[i][2] = view->corners[i].z;
    }
    for (s32 i = 1; i < 5; i++) {
        const f32 t = Visdata_GetPlaneSegmentFraction(&view->clipPlanes[2].x, fan->points[0], fan->points[i]);
        if (t >= 0.0f && t < 1.0f) {
            fan->points[i][0] = fan->points[0][0] + t * (fan->points[i][0] - fan->points[0][0]);
            fan->points[i][2] = fan->points[0][2] + t * (fan->points[i][2] - fan->points[0][2]);
        }
    }
    fan->fan_centre_y = view->corners[0].y;
    fan->fan_rim_y_sum = view->corners[1].y + view->corners[2].y + view->corners[3].y + view->corners[4].y;
}

/* One picture of a layer's animated texture. */
typedef struct SkyFanPicture {
    void *resource;
    s32 frameIndex;
} SkyFanPicture;

static void sky_fan_draw(const SkyLayerRuntimeView *object, GameplayCamera *view, const SkyFanInput *fan,
                         const SkyFanPicture *picture) {
    R_Vertex built[3 * SKY_FAN_MAX_TRIANGLES];
    const size_t vertices = sky_fan_build(fan, built);
    if (vertices == 0) {
        return;
    }
    R_ModelState state = sky_view_state(view, "sky fan");
    state.owner = (uint64_t)(uintptr_t)object;
    const int status = R_SkyDraw(built, (uint32_t)vertices,
                                 Textload_FrameTexture(picture->resource, (uint32_t)picture->frameIndex), &state);
    if (status != MOTECH_OK) {
        const CROMSkyLayer *descriptor = (const CROMSkyLayer *)(object->descriptor);
        G_Fatal("R_SkyDraw of texture %u frame %d failed with status %d", (u32)(u16)descriptor->texture,
                picture->frameIndex, status);
    }
}

/* Clip and draw a textured translucent fan at the object's depth. */
void Sky_DrawClippedEffectFan(SkyLayerRuntimeView *object, GameplayCamera *view) {
    Shared_AnimInfo animation;
    void *resource = (void *)Textload_RequestTextureVariation(object->texture, -1, 0);

    if (resource == 0) {
        return;
    }
    Textload_ReadTextureAnimationInfo(resource, &animation);
    if (animation.count != 0) {
        const CROMSkyLayer *descriptor = (const CROMSkyLayer *)(object->descriptor);
        const u8 *frame = (const u8 *)(animation.frame);
        if (frame[1] == 0) {
            G_Fatal("sky texture %u shows its frames for no time", (unsigned)descriptor->texture);
        }
        const f32 scale = descriptor->textureScale * (object->textureScale * 768.0f);
        const s32 scaleS = (s32)((f32)(1u << (u32)frame[2]) * scale);
        const s32 scaleT = (s32)((f32)(1u << (u32)frame[3]) * scale);
        const SkyFanPicture picture = {resource, sky_fan_frame(object, frame, animation.count)};
        SkyFanInput fan;
        sky_fan_colour(&fan, descriptor, frame[0]);
        fan.fade = sky_fan_fade(object, descriptor, view->corners[0].y);
        sky_fan_points(&fan, view, object->depth);
        fan.offset_s = object->offsetS;
        fan.offset_t = object->offsetT;
        fan.scale_s = (float)((u32)scaleS & 0xFFFFu) / 65536.0f;
        fan.scale_t = (float)((u32)scaleT & 0xFFFFu) / 65536.0f;
        fan.texture_width = 1u << frame[2];
        fan.texture_height = 1u << frame[3];
        sky_fan_draw(object, view, &fan, &picture);
    }
    Cache_UnlockResource(0, resource);
}

/* Updates the scene's effect objects for one host: spawns an object for every enabled effect
 * descriptor bit that has none yet, then fades each active object up or down, advances its phase and
 * texture scroll, sets its depth from the host, and returns objects that have faded out to the free list. */

extern float g_frameElapsedTime;
extern f32 Region_GetPolygonHeight(void *, f32, f32);
#line 216
extern void Gsky_GetObjectPositionAt260(CVector3 *, void *);
extern void Textload_LocateTextureResource(s32 *, s32);
extern void List_RemoveIntrusive(void *, void *);
extern void List_PrependIntrusive(void *, void *);
void *Sky_AllocateEffectNode(Scene *scene) {
    SkyLayerRuntimeView *object = ((SkyLayerRuntimeView *)(scene->freeObjects.head));
#line 221
    if (object != 0) {
        List_RemoveIntrusive(&scene->freeObjects, object);
        List_AppendIntrusive(&scene->active, object);
    }
    return object;
}

/* What the host's ground says about the sky layers over it this frame. */
typedef struct SkyHostGround {
    u16 mask;
    s32 below;
    f32 depth;
    f32 limit;
} SkyHostGround;

/* What the host's ground says about its sky layers: under a ceiling the layers hang from its height. */
static SkyHostGround sky_host_ground(const Shared_ReactionFlags *entry, void *polygon, GameplayCamera *host) {
    SkyHostGround ground = {.mask = entry->mask,
                            .below = 0,
                            .depth = 0.0f,
                            .limit = Region_GetPolygonHeight(polygon, host->floorSampleX, host->floorSampleZ)};
    if (!((u32)entry->flags & 1U)) {
        return ground;
    }
    CVector3 anchor;
    CVector3 probe;
    f32 fadeLimit = 0.5f;
    Gsky_GetObjectPositionAt260(&anchor, host);
    if (20.48f < (entry->height - anchor.y) * fadeLimit) {
        fadeLimit = 20.48f;
    } else {
        Gsky_GetObjectPositionAt260(&probe, host);
        fadeLimit = (entry->height - probe.y) * fadeLimit;
    }
    Gsky_GetObjectPositionAt260(&anchor, host);
    ground.below = anchor.y < entry->height;
    ground.depth = entry->height - fadeLimit;
    return ground;
}

/* Gives every layer the ground asks for, and the scene lacks, an object of its own, still faded out. */
static void sky_spawn_layers(Scene *scene, u16 mask) {
    CROMSkyLayer *descriptor = g_world.resources.skyLayerEntries;
    s32 count = g_world.resources.skyLayerCount;
    u32 bit = 1;

    while (--count != -1) {
        if ((u16)(mask & bit) && descriptor->texture != 0 && !(scene->effectMask & bit)) {
            SkyLayerRuntimeView *object = Sky_AllocateEffectNode(scene);
            if (object != 0) {
                ((object->descriptor) = (descriptor));
                object->mask = (u16)bit;
                Textload_LocateTextureResource(object->texture, descriptor->texture);
                object->offsetS = 0.0f;
                object->offsetT = 0.0f;
                object->throttle = 0.0f;
                object->phase = 0.0f;
                object->phaseScale = 1.0f;
                object->textureScale = 1.0f;
                object->trim = 0.0f;
                object->opacity = 1.0f;
                scene->effectMask |= bit;
            }
        }
        descriptor++;
        bit <<= 1U;
    }
}

static inline s32 updateSceneEffect(SkyLayerRuntimeView *object, const GameplayCamera *host, const SkyHostGround *ground) {
    CROMSkyLayer *descriptor = ((CROMSkyLayer *)(object->descriptor));
#line 230
    f32 value, step, depth, wrapPeriod, fadeStep;
    if ((u32)object->mask & (u32)ground->mask) {
        value = object->throttle;
        fadeStep = descriptor->throttleRate * g_frameElapsedTime;
        value += fadeStep;
        if (1.0f < value) {
            value = 1.0f;
        }
        object->throttle = value;
    } else if (object->throttle == 0.0f) {
        return 1;
    } else {
        value = object->throttle - descriptor->throttleRate * g_frameElapsedTime;
        if (value < 0.0f) {
            value = 0.0f;
        }
        object->throttle = value;
    }
    object->phase = object->phase + g_frameElapsedTime * descriptor->phaseRate * object->phaseScale;
    step = g_frameElapsedTime * g_skyRotorSpinScale * descriptor->spinRate;
    value = object->offsetS + step * 1.536f;
    wrapPeriod = 20480.0f;
    object->offsetS = value;
    if (wrapPeriod < value) {
        object->offsetS = value - wrapPeriod;
    }
    value = object->offsetT + step * 3.072f;
    object->offsetT = value;
    if (wrapPeriod < value) {
        object->offsetT = value - wrapPeriod;
    }
    depth = descriptor->baseSpeed + object->trim;
    if (ground->below && host->bobSuppressed == 0) {
        depth += ground->depth;
    } else if ((u32)descriptor->flags & 1U) {
        depth += host->position.y * descriptor->hostScale;
    } else if ((u32)descriptor->flags & 2U) {
        depth += ground->limit;
    }
    object->depth = depth;
    return 0;
}

void Sky_UpdateSceneEffects(Scene *scene, GameplayCamera *host) {
    if (g_world.frozen != 0) {
        return;
    }
    /* One clock for every view: the first player's update advances it. */
    if (Level_InPlay() != NULL && Camera_PlayerOf(host) == 0) {
        s_packSky.seconds += g_frameElapsedTime / (float)GAME_TIME_UNITS_PER_SECOND;
    }
    void *resource = (void *)(host->floorPoly);
    if (resource == 0) {
        return;
    }
    const Shared_ReactionFlags *entry =
        (const Shared_ReactionFlags *)Scene_GetModelRecordByIndexPointer(&g_world, resource);
    if (entry == 0) {
        return;
    }
    const SkyHostGround ground = sky_host_ground(entry, resource, host);
    sky_spawn_layers(scene, ground.mask);
    if (ground.mask == 0) {
        return;
    }
    SkyLayerRuntimeView *object = (SkyLayerRuntimeView *)(scene->active.head);
    while (object != 0) {
        SkyLayerRuntimeView *next = (SkyLayerRuntimeView *)(object->next);
        if (updateSceneEffect(object, host, &ground)) {
            scene->effectMask = (u16)((u32)scene->effectMask & ~(u32)object->mask);
            List_RemoveIntrusive(&scene->active, object);
            List_PrependIntrusive(&scene->freeObjects, object);
        }
        object = next;
    }
}

/* 8023A284_7.CPP */
/* Sorts and draws scene translucent objects in two groups around the view depth. */

#include "ANIM/PPDECOM_SELECTIONSORTRANGE.H"

extern void Textload_LocateTextureResource(s32 *textureResource, s32 sectionIndex);

void Sky_DrawDepthSortedSceneEffects(Scene *scene, GameplayCamera *view) {
    void *near[4];
    void *far[4];
    SkyLayerRuntimeView *object;
    s32 nearCount;
    s32 farCount;
    s32 i;

    if (view->monochrome != 0) {
        return;
    }
    sky_pack_draw(view);
    if (scene->active.count == 0) {
        return;
    }
    nearCount = 0;
    farCount = 0;
    for (object = ((SkyLayerRuntimeView *)(scene->active.head)); object != 0; object = ((SkyLayerRuntimeView *)(object->next))) {
#line 402
        if (object->depth > view->position.y) {
            ((near[nearCount++]) = (object));
        } else {
            ((far[farCount++]) = (object));
        }
    }
    PpDecom_QuickSortRecords((char *)near, (u32)nearCount, sizeof near[0], Sky_CompareRotorSpeedsDescending, Sky_SwapEntries);
    PpDecom_QuickSortRecords((char *)far, (u32)farCount, sizeof far[0], Sky_CompareRotorSpeeds, Sky_SwapEntries);
    for (i = 0; i < nearCount; i++) {
        Sky_DrawClippedEffectFan(((SkyLayerRuntimeView *)(near[i])), view);
    }
    for (i = 0; i < farCount; i++) {
        Sky_DrawClippedEffectFan(((SkyLayerRuntimeView *)(far[i])), view);
    }
}

void Sky_ReleaseEffectNode(Scene *scene, void *effectNode) {
    List_RemoveIntrusive(&scene->active, effectNode);
    List_PrependIntrusive(&scene->freeObjects, effectNode);
#line 502
}

/** Swap the two words pointed to by leftEntry and rightEntry. */
void Sky_SwapEntries(void *leftRecord, void *rightRecord) {
    void **leftEntry = (void **)leftRecord;
    void **rightEntry = (void **)rightRecord;
    void *savedEntry;

    savedEntry = *leftEntry;
    *leftEntry = *rightEntry;
    *rightEntry = savedEntry;
}

s32 Sky_CompareRotorSpeedsDescending(void *leftRecord, void *rightRecord)
{
  void **leftEntry = (void **)leftRecord;
  void **rightEntry = (void **)rightRecord;
  f32 leftSortValue;
  int comparisonMagnitude;
  s32 comparisonResult;
  comparisonResult = 1;
  leftSortValue = ((SkyLayerRuntimeView *)(*(void **)leftEntry))->depth;
  if (((SkyLayerRuntimeView *)(*(void **)rightEntry))->depth < leftSortValue)
  {
    comparisonMagnitude = 1;
    comparisonResult = -comparisonMagnitude;
  }
  return comparisonResult;
}

/** Compare two records by the float at nested offset 0x210. */
int Sky_CompareRotorSpeeds(void *first, void *second) {
    SkyLayerRuntimeView *left = ((SkyLayerRuntimeView *)(*(void **)first));
    SkyLayerRuntimeView *right = ((SkyLayerRuntimeView *)(*(void **)second));
    int result = 1;
    if (left->depth <
        right->depth) {
        result = -1;
    }
    return result;
}

/* 800C86E0.CPP */
const float g_skyRotorUpdateConstantsUsRev1[4] = {
    1.0f, 1.536f, 2.048e+04f, 3.072f,
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
