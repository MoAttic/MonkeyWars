#include "COMMON/GAMEPLAY_CAMERA.H"
#include "include_asm.h"
#include "COMMON/DESCRIPTORRECAT29.H"
#include "SCHED/SKY_POSTSCREENMESSAGE.H"
#include "COMMON/RESIDENTSTATE.H"
#include "RENDER/NATIVE_EFFECT.H"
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
#include "renderer/r_sky_data.h"
#include "RENDER/GETPACKSECTION.H"

/* 8023A284_4.CPP */
extern void Cache_UnlockResource(void *, CacheResourceNode *);
extern void Graphu64_CrossVectors(CVector3 *, CVector3 *, CVector3 *);

/* Clip and draw a textured translucent fan at the object's depth. */
void Sky_DrawClippedEffectFan(SkyLayerRuntimeView *object, ClipView *view) {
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

    resource = Textload_RequestTextureVariation(object->texture, -1);
    if (resource != 0) {
        Textload_ReadTextureAnimationInfo(resource, &animation);
        if (animation.count != 0) {
            descriptor = ((CROMSkyLayer *)(object->descriptor));
#line 57
            frame = ((u8 *)(animation.frame));
#line 58
            phase = object->phase / (f32)frame[1];
            scale = descriptor->textureScale * (object->textureScale * 768.0f);
            scaleS = (s32)((f32)(1u << (u32)frame[2]) * scale);
            scaleT = (s32)((f32)(1u << (u32)frame[3]) * scale);
            frameIndex = (s32)phase % animation.count;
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
            distance = view->fan[0].y - depth;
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
                points[i].x = view->fan[i].x;
                points[i].y = depth;
                points[i].z = view->fan[i].z;
            }
            for (i = 1; i < 5; i++) {
                t = Visdata_GetPlaneSegmentFraction(view->clipPlane, &points[0].x, &points[i].x);
                if (t >= 0.0f && t < 1.0f) {
                    points[i].x = points[0].x + t * (points[i].x - points[0].x);
                    points[i].z = points[0].z + t * (points[i].z - points[0].z);
                }
            }
            {
                R_SkyFanInput fanInput;
                R_SkyVertex built[3 * R_SKY_FAN_MAX_TRIANGLES];
                size_t built_triangles;
                for (i = 0; i < 5; i++) {
                    fanInput.points[i].x = points[i].x;
                    fanInput.points[i].y = points[i].y;
                    fanInput.points[i].z = points[i].z;
                }
                fanInput.fan_centre_y = view->fan[0].y;
                fanInput.fan_rim_y_sum = view->fan[1].y + view->fan[2].y + view->fan[3].y + view->fan[4].y;
                for (i = 0; i < 3; i++) {
                    fanInput.centre[i] = center[i];
                    fanInput.rim[i] = rim[i];
                }
                fanInput.fade = fade;
                fanInput.offset_s = object->offsetS;
                fanInput.offset_t = object->offsetT;
                built_triangles = R_SkyFanBuild(&fanInput, built, NULL);
                if (built_triangles != 0) {
                    void *pack = ((void *)(*(void * *)resource));
                    void *textures = GetPackSection(pack, 1);
                    void *entries = GetPackSection(pack, 2);
                    R_SkyFanSubmit native;
                    native.vertices = built;
                    native.triangles = built_triangles;
                    native.texels = (const uint8_t *)GetPackSection(textures, frameIndex);
                    native.palette = *(s32 *)entries != 0 ? (const uint8_t *)GetPackSection(entries, 0) : 0;
                    native.format = frame[0];
                    native.log2_width = frame[2];
                    native.log2_height = frame[3];
                    native.scale_s = (float)((u32)scaleS & 0xFFFFu) / 65536.0f;
                    native.scale_t = (float)((u32)scaleT & 0xFFFFu) / 65536.0f;
                    native.combine = format == 2 ? 32 : 33;
                    native.env[0] = descriptor->envRed;
                    native.env[1] = descriptor->envGreen;
                    native.env[2] = descriptor->envBlue;
                    SubmitEffect(((const void *)(g_displayListCursor)), R_SkyFanNativeSubmit(&native));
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
extern Shared_ReactionFlags *Scene_GetModelRecordByIndexPointer(void *, void *);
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

static inline s32 updateSceneEffect(SkyLayerRuntimeView *object, GameplayCamera *host, u16 mask, s32 below, f32 hostDepth, f32 limit) {
    CROMSkyLayer *descriptor = ((CROMSkyLayer *)(object->descriptor));
#line 230
    f32 value, step, depth, wrapPeriod, fadeStep;
    if (object->mask & mask) {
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
    if (below && host->bobSuppressed == 0) {
        depth += hostDepth;
    } else if (descriptor->flags & 1) {
        depth += host->position.y * descriptor->hostScale;
    } else if (descriptor->flags & 2) {
        depth += limit;
    }
    object->depth = depth;
    return 0;
}

void Sky_UpdateSceneEffects(Scene *scene, GameplayCamera *host) {
    CVector3 anchor;
    CVector3 probe;
    Shared_ReactionFlags *entry;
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
    resource = ((void *)(host->floorPoly));
#line 291
    if (resource == 0) {
        return;
    }
    entry = Scene_GetModelRecordByIndexPointer(&g_world, resource);
    if (entry == 0) {
        return;
    }
    hostDepth = 0.0f;
    limit = Region_GetPolygonHeight(resource, host->floorSampleX, host->floorSampleZ);
#line 300
    below = 0;
    if (entry->flags & 1) {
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
        bit <<= 1;
    }
    if ((u16)mask == 0) {
        return;
    }
    object = ((SkyLayerRuntimeView *)(scene->active.head));
#line 348
    if (object == 0) {
        return;
    }
    do {
        next = ((SkyLayerRuntimeView *)(object->next));
#line 353
        if (updateSceneEffect(object, host, mask, below, hostDepth, limit)) {
            scene->effectMask &= ~object->mask;
            List_RemoveIntrusive(&scene->active, object);
            List_PrependIntrusive(&scene->freeObjects, object);
        }
        object = next;
    } while (object != 0);
}

/* 8023A284_7.CPP */
/* Sorts and draws scene translucent objects in two groups around the view depth. */

extern void PpDecom_QuickSortRecords(char *, u32, u32, void *, void *);

extern void Textload_LocateTextureResource(s32 *textureResource, s32 sectionIndex);

/* Updates a rotor: while the control mask bit is held its throttle at 0x208 rises by the descriptor rate up
 * to g_skyRotorMaximumThrottle, otherwise it falls to zero (returning 1 once idle); the value phase advances, the two wrap
 * angles at 0x1C and 0x20 advance and wrap at g_skyRotorAngleWrap, and the speed at 0x210 becomes the descriptor
 * base plus trim, plus the boost when requested and the host is not stalled, or else the host's speed
 * scaled by the descriptor (flag 1) or the fallback speed (flag 2). Returns 0 while active. */

void Sky_DrawDepthSortedSceneEffects(Scene *scene, ClipView *view) {
    void *near[4];
    void *far[4];
    SkyLayerRuntimeView *object;
    s32 nearCount;
    s32 farCount;
    s32 i;

    if (scene->active.count == 0 || view->hidden != 0) {
        return;
    }
    R_CaptureViewModelview(&g_skyEffectProjectionMatrix);
    nearCount = 0;
    farCount = 0;
    for (object = ((SkyLayerRuntimeView *)(scene->active.head)); object != 0; object = ((SkyLayerRuntimeView *)(object->next))) {
#line 402
        if (object->depth > view->depth) {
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

void Sky_InitializeEffect(Effect *effect, s16 *definition, s16 mask, f32 scale,
                   f32 offset0, f32 offset1, f32 offset2) {
    ((effect->definition) = (definition));
#line 421
    effect->mask = mask;
    Textload_LocateTextureResource(&effect->resource, *definition);
    effect->angle0 = 0;
    effect->angle1 = 0;
    effect->timer = 0;
    effect->velocity = 0;
    effect->scale = scale;
    effect->offset0 = offset0;
    effect->offset1 = offset1;
    effect->offset2 = offset2;
}

s32 Sky_UpdateRotor(Rotor *rotor, s32 mask, f32 fallback, s32 boosting, f32 boost, Host *host) {
    CROMSkyLayer *descriptor;
    f32 throttle;
    f32 value;
    f32 angle;
    f32 speed;
    f32 lowered;
    f32 zero;
    f32 wrap;

    descriptor = ((CROMSkyLayer *)(rotor->descriptor));
#line 444
    if (rotor->mask & mask) {
        throttle = rotor->throttle + descriptor->throttleRate * g_frameElapsedTime;
        if (g_skyRotorMaximumThrottle < throttle) {
            throttle = g_skyRotorMaximumThrottle;
        }
        rotor->throttle = throttle;
    } else {
        zero = 0.0f;
        value = rotor->throttle;
        if (value == zero) {
            return 1;
        }
        lowered = value - descriptor->throttleRate * g_frameElapsedTime;
        if (lowered < zero) {
            lowered = zero;
        }
        rotor->throttle = lowered;
    }
    rotor->phase += g_frameElapsedTime * descriptor->phaseRate * rotor->phaseScale;
    value = g_frameElapsedTime * g_skyRotorSpinScale * descriptor->spinRate;
    angle = rotor->angleA + value * g_skyRotorAngleAScale;
    wrap = g_skyRotorAngleWrap;
    rotor->angleA = angle;
    if (wrap < angle) {
        rotor->angleA = angle - wrap;
    }
    angle = rotor->angleB + value * g_skyRotorAngleBScale;
    rotor->angleB = angle;
    if (wrap < angle) {
        rotor->angleB = angle - wrap;
    }
    speed = descriptor->baseSpeed + rotor->trim;
    if (boosting != 0 && host->stalled == 0) {
        speed += boost;
    } else if (descriptor->flags & 1) {
        speed += host->speed * descriptor->hostScale;
    } else if (descriptor->flags & 2) {
        speed += fallback;
    }
    rotor->speed = speed;
    return 0;
}

void Sky_ReleaseEffectNode(Scene *scene, void *effectNode) {
    List_RemoveIntrusive(&scene->active, effectNode);
    List_PrependIntrusive(&scene->freeObjects, effectNode);
#line 502
}

/** Swap the two words pointed to by leftEntry and rightEntry. */
void Sky_SwapEntries(void *leftRecord, void *rightRecord) {
    void **leftEntry = leftRecord;
    void **rightEntry = rightRecord;
    void *savedEntry;

    savedEntry = *leftEntry;
    *leftEntry = *rightEntry;
    *rightEntry = savedEntry;
}

s32 Sky_CompareRotorSpeedsDescending(void *leftRecord, void *rightRecord)
{
  void **leftEntry = leftRecord;
  void **rightEntry = rightRecord;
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
