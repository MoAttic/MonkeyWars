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
#include "RENDER/GETPACKSECTION.H"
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

enum { SKY_FAN_MAX_TRIANGLES = 4, SKY_TEXTURE_SLOTS = 32 };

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

/* One decoded sky frame kept as a registered texture so a fan frame decodes once. */
typedef struct SkyTextureSlot {
    uint64_t frame_key;
    uint64_t palette_key;
    R_TextureHandle handle;
} SkyTextureSlot;

static SkyTextureSlot s_skyTextures[SKY_TEXTURE_SLOTS];
static unsigned s_skyTextureCount;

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
        float max_s, min_s, max_t, min_t, shift_s, shift_t;
        if (!draw) {
            continue;
        }
        for (int i = 0; i < 3; i++) {
            tex_s[i] = tri[i][0] - tri[0][0] * 0.5f + in->offset_s;
            tex_t[i] = tri[i][2] - tri[0][2] * 0.5f + in->offset_t;
        }
        max_s = tex_s[2];
        if (!(tex_s[1] <= max_s)) max_s = tex_s[1];
        if (!(tex_s[0] <= max_s)) max_s = tex_s[0];
        min_s = tex_s[2];
        if (!(min_s <= tex_s[1])) min_s = tex_s[1];
        if (!(min_s <= tex_s[0])) min_s = tex_s[0];
        max_t = tex_t[2];
        if (!(tex_t[1] <= max_t)) max_t = tex_t[1];
        if (!(tex_t[0] <= max_t)) max_t = tex_t[0];
        min_t = tex_t[2];
        if (!(min_t <= tex_t[1])) min_t = tex_t[1];
        if (!(min_t <= tex_t[0])) min_t = tex_t[0];
        if (wrap_period <= max_s) shift_s = (float)(int32_t)(max_s / wrap_period) * -wrap_period;
        else if (min_s <= -wrap_period) shift_s = (float)(int32_t)(min_s / wrap_period) * wrap_period;
        else shift_s = 0.0f;
        if (wrap_period <= max_t) shift_t = (float)(int32_t)(max_t / wrap_period) * -wrap_period;
        else if (min_t <= -wrap_period) shift_t = (float)(int32_t)(min_t / wrap_period) * wrap_period;
        else shift_t = 0.0f;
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

/**
 * Gives the registered texture of one frame of a sky texture, loading it from the pack on first use.
 * The frame key is the texture id in the high word and the frame index in the low word. A palette key of the
 * texture id in the high word marks a paletted frame and zero a direct colour one, as the pack index names them.
 * @param texture Texture id of the sky layer.
 * @param frame Animation frame shown.
 * @param paletted True when the texture carries a palette.
 * @return The texture handle. A frame the pack lacks stops the run.
 */
static R_TextureHandle sky_texture(uint32_t texture, uint32_t frame, bool paletted) {
    const uint64_t frame_key = ((uint64_t)texture << 32U) | frame;
    const uint64_t palette_key = paletted ? ((uint64_t)texture << 32U) : 0;
    Pack_Image image;
    R_TextureHandle handle;
    int status;
    for (unsigned i = 0; i < s_skyTextureCount; i++) {
        if (s_skyTextures[i].frame_key == frame_key && s_skyTextures[i].palette_key == palette_key) {
            return s_skyTextures[i].handle;
        }
    }
    if (s_skyTextureCount == SKY_TEXTURE_SLOTS) {
        G_Fatal("sky texture table is full at %d frames", SKY_TEXTURE_SLOTS);
    }
    status = Pack_TextureLoad(Scene_LevelsVfs(), frame_key, palette_key, &image);
    if (status != MOTECH_OK) {
        G_Fatal("sky texture %u frame %u is not in the pack, status %d", texture, frame, status);
    }
    handle = R_RegisterTexture(image.width, image.height, image.rgba);
    Pack_ImageFree(&image);
    if (handle == R_TEXTURE_NONE) {
        G_Fatal("sky texture %u frame %u did not register", texture, frame);
    }
    s_skyTextures[s_skyTextureCount++] = (SkyTextureSlot){frame_key, palette_key, handle};
    return handle;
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
    const uint32_t generation = motech_vfs_generation(Scene_LevelsVfs());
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
    const float eye_x = eye->x / LEVEL_UNITS_PER_METRE;
    const float eye_y = eye->y / LEVEL_UNITS_PER_METRE;
    const float eye_z = eye->z / LEVEL_UNITS_PER_METRE;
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
                    .uv = {u + x / layer->tile, v + z / layer->tile},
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

/* Draws the clouds of a pack arena for one view, over the walls already drawn, which hide them by depth. */
static void sky_pack_draw(const GameplayCamera *view) {
    static R_Vertex strip[PACK_SKY_STRIP];
    const Level *level = Level_InPlay();
    if (level == NULL || !sky_pack_read(Level_ArenaOf(level))) {
        return;
    }
    const int player = Camera_PlayerOf(view);
    const CameraViewState *viewState = Camera_ViewState(player);
    if (viewState == NULL) {
        G_Fatal("pack sky drawn for player %d before the camera solved its view", player);
    }
    R_ModelState state = {0};
    state.view = viewState->viewport;
    state.scissor = viewState->scissor;
    state.prim[0] = state.prim[1] = state.prim[2] = state.prim[3] = 255;
    state.env[0] = state.env[1] = state.env[2] = state.env[3] = 255;
    state.blend = R_BLEND_ALPHA;
    state.zbuffer = true;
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

/* Clip and draw a textured translucent fan at the object's depth. */
void Sky_DrawClippedEffectFan(SkyLayerRuntimeView *object, GameplayCamera *view) {
    Shared_AnimInfo animation;
    CVector3 points[5];
    u8 center[3], rim[3];
    void *resource;
    CROMSkyLayer *descriptor;
    s32 frameIndex, scaleS, scaleT;
    u8 *frame;
    f32 phase, fadeRange, fadeOffset;
    s32 format;
    s32 i;
    f32 scale, distance, fade, depth, t;

    resource = (void *)Textload_RequestTextureVariation(object->texture, -1);
    if (resource != 0) {
        Textload_ReadTextureAnimationInfo(resource, &animation);
        if (animation.count != 0) {
            descriptor = ((CROMSkyLayer *)(object->descriptor));
#line 57
            frame = ((u8 *)(animation.frame));
#line 58
            if (frame[1] == 0) {
                G_Fatal("sky texture %u shows its frames for no time", (unsigned)descriptor->texture);
            }
            phase = object->phase / (f32)frame[1];
            scale = descriptor->textureScale * (object->textureScale * 768.0f);
            scaleS = (s32)((f32)(1u << (u32)frame[2]) * scale);
            scaleT = (s32)((f32)(1u << (u32)frame[3]) * scale);
            frameIndex = (s32)phase % animation.count;
            if (frameIndex < 0) {
                frameIndex += animation.count; /* a layer that plays backwards wraps to its last frame */
            }
            format = frame[0];
            switch (format) {
            case 2: case 3:
                center[0] = descriptor->red;
                center[1] = descriptor->green;
                center[2] = descriptor->blue;
                rim[0] = descriptor->red;
                rim[1] = descriptor->green;
                rim[2] = descriptor->blue;
                break;
            case 0: case 1:
                center[0] = 255; center[1] = 255; center[2] = 255;
                rim[0] = 255; rim[1] = 255; rim[2] = 255;
                break;
            default:
                abort();
            }
            depth = object->depth;
            distance = view->corners[0].y - depth;
            fade = descriptor->alpha;
            if (distance < 0.0f) distance = -distance;
            if (distance < descriptor->fadeDepth) {
                fadeOffset = distance - descriptor->fadeDepth * 0.25f;
                fadeRange = descriptor->fadeDepth * 0.75f;
                if (fadeOffset < 0.0f) fade = 0.0f;
                else fade = fadeOffset * fade / fadeRange;
            }
            fade *= object->throttle * object->opacity;
            for (i = 0; i < 5; i++) {
                points[i].x = view->corners[i].x;
                points[i].y = depth;
                points[i].z = view->corners[i].z;
            }
            for (i = 1; i < 5; i++) {
                t = Visdata_GetPlaneSegmentFraction(&view->clipPlanes[2].x, &points[0].x, &points[i].x);
                if (t >= 0.0f && t < 1.0f) {
                    points[i].x = points[0].x + t * (points[i].x - points[0].x);
                    points[i].z = points[0].z + t * (points[i].z - points[0].z);
                }
            }
            {
                SkyFanInput fanInput;
                R_Vertex built[3 * SKY_FAN_MAX_TRIANGLES];
                size_t built_vertices;
                const u32 texture = (u32)(u16)descriptor->texture;
                void *pack = ((void *)(*(void * *)resource));
                void *entries = GetPackSection(pack, 2);
                const int player = Camera_PlayerOf(view);
                const CameraViewState *viewState = Camera_ViewState(player);
                for (i = 0; i < 5; i++) {
                    fanInput.points[i][0] = points[i].x;
                    fanInput.points[i][1] = points[i].y;
                    fanInput.points[i][2] = points[i].z;
                }
                fanInput.fan_centre_y = view->corners[0].y;
                fanInput.fan_rim_y_sum = view->corners[1].y + view->corners[2].y + view->corners[3].y + view->corners[4].y;
                for (i = 0; i < 3; i++) {
                    fanInput.centre[i] = center[i];
                    fanInput.rim[i] = rim[i];
                }
                fanInput.fade = fade;
                fanInput.offset_s = object->offsetS;
                fanInput.offset_t = object->offsetT;
                fanInput.scale_s = (float)((u32)scaleS & 0xFFFFu) / 65536.0f;
                fanInput.scale_t = (float)((u32)scaleT & 0xFFFFu) / 65536.0f;
                fanInput.texture_width = 1u << frame[2];
                fanInput.texture_height = 1u << frame[3];
                if (format == 2) {
                    fanInput.env[0] = descriptor->envRed;
                    fanInput.env[1] = descriptor->envGreen;
                    fanInput.env[2] = descriptor->envBlue;
                } else {
                    fanInput.env[0] = fanInput.env[1] = fanInput.env[2] = 255;
                }
                built_vertices = sky_fan_build(&fanInput, built);
                if (built_vertices != 0) {
                    R_ModelState state = {0};
                    int status;
                    if (viewState == NULL) {
                        G_Fatal("sky fan drawn for player %d before the camera solved its view", player);
                    }
                    state.view = viewState->viewport;
                    state.scissor = viewState->scissor;
                    state.prim[0] = state.prim[1] = state.prim[2] = state.prim[3] = 255;
                    state.env[0] = state.env[1] = state.env[2] = state.env[3] = 255;
                    state.blend = R_BLEND_ALPHA;
                    state.zbuffer = true;
                    state.owner = (uint64_t)(uintptr_t)object;
                    status = R_SkyDraw(built, (uint32_t)built_vertices,
                                       sky_texture(texture, (uint32_t)frameIndex, *(s32 *)entries != 0), &state);
                    if (status != MOTECH_OK) {
                        G_Fatal("R_SkyDraw of texture %u frame %d failed with status %d", texture, frameIndex, status);
                    }
                }
            }
        }
        Cache_UnlockResource(0, resource);
    }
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
    CVector3 anchor;
    CVector3 probe;
    const Shared_ReactionFlags *entry;
    CROMSkyLayer *descriptor;
    SkyLayerRuntimeView *object;
    SkyLayerRuntimeView *next;
    void *resource;
    f32 hostDepth, limit, fadeLimit, value;
    s32 below;
    s32 count;
    u16 mask;
    u32 bit;

    if (g_world.frozen != 0) {
        return;
    }
    /* One clock for every view: the first player's update advances it. */
    if (Level_InPlay() != NULL && Camera_PlayerOf(host) == 0) {
        s_packSky.seconds += g_frameElapsedTime / (float)GAME_TIME_UNITS_PER_SECOND;
    }
    resource = ((void *)(host->floorPoly));
#line 291
    if (resource == 0) {
        return;
    }
    entry = (const Shared_ReactionFlags *)Scene_GetModelRecordByIndexPointer(&g_world, resource);
    if (entry == 0) {
        return;
    }
    hostDepth = 0.0f;
    limit = Region_GetPolygonHeight(resource, host->floorSampleX, host->floorSampleZ);
#line 300
    below = 0;
    if ((u32)entry->flags & 1U) {
        Gsky_GetObjectPositionAt260(&anchor, host);
        fadeLimit = 0.5f;
        value = (entry->height - anchor.y) * fadeLimit;
        if (20.48f < value) {
            fadeLimit = 20.48f;
        } else {
            Gsky_GetObjectPositionAt260(&probe, host);
            fadeLimit = (entry->height - probe.y) * fadeLimit;
        }
        Gsky_GetObjectPositionAt260(&anchor, host);
        if (!(anchor.y < entry->height)) {
            below = 0;
        } else {
            below = 1;
        }
        hostDepth = entry->height - fadeLimit;
    }
    mask = entry->mask;
    count = g_world.resources.skyLayerCount;
    descriptor = g_world.resources.skyLayerEntries;
#line 322
    bit = 1;
    while (--count != -1) {
        if ((u16)(mask & bit) && descriptor->texture != 0 && !(scene->effectMask & bit)) {
            object = Sky_AllocateEffectNode(scene);
            if (object != 0) {
                ((object->descriptor) = (descriptor));
#line 328
                object->mask = bit;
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
    if ((u16)mask == 0) {
        return;
    }
    object = ((SkyLayerRuntimeView *)(scene->active.head));
#line 348
    if (object == 0) {
        return;
    }
    const SkyHostGround ground = {.mask = mask, .below = below, .depth = hostDepth, .limit = limit};
    do {
        next = ((SkyLayerRuntimeView *)(object->next));
#line 353
        if (updateSceneEffect(object, host, &ground)) {
            scene->effectMask = (u16)((u32)scene->effectMask & ~(u32)object->mask);
            List_RemoveIntrusive(&scene->active, object);
            List_PrependIntrusive(&scene->freeObjects, object);
        }
        object = next;
    } while (object != 0);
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
    PpDecom_QuickSortRecords((char *)near, nearCount, sizeof near[0], Sky_CompareRotorSpeedsDescending, Sky_SwapEntries);
    PpDecom_QuickSortRecords((char *)far, farCount, sizeof far[0], Sky_CompareRotorSpeeds, Sky_SwapEntries);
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
