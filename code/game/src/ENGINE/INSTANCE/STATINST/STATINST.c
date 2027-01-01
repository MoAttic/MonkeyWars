#include "PORT/VALUE_BITS.H"
#include "COMMON/FIXED_STEP.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/PROPGEOMETRY.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "TYPES.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "include_asm.h"
#include "ENGINE/INSTANCE/STATINST/STATINST.H"

/* STATINST.CPP */
extern s32 g_gameFrameCounter;

extern void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);
extern f32 g_staticObjectFadeThresholdAndAlpha[];

/* Draws an owner model with timed descriptor selection and fade setup/reset; a named descriptor-slot reference preserves reload scheduling. */

static inline int select_key(StaticModelAnimationDescriptor *descriptor, u32 timer) {
 int key;
    if (timer >= (u32)descriptor->period * 2u) {
        key = (s32)descriptor->key2;
    } else {
        key = (s32)descriptor->key;
    }
 return key;
}

/* Starts the effects attached to an object's model: loads the model resource named by the object's id,
 * finds its attachment table (group 3) and loads it, then for each 0x1C-byte attachment (all of them, or
 * only type 8 when all is clear) transforms its offset by the object's matrix at 0x68 and starts the
 * attachment's effect at that point through Events_DeliverContactEffect_ActorAnimationRootAndEventOperations, releasing both resources afterwards. */


extern char s_staticPropResourceTag[];

extern s32 LocatePackSection(s32 *, s32, s32, s32 *);

/* The callee takes the position as a CVector3, in XMM registers. The Triple holds the same three words. */
#include "SYSTEM/EVENTS_DELIVERCONTACTEFFECT.H"

#define Events_DeliverContactEffect(a, b, c, d, position, args) \
    Events_DeliverContactEffect(a, b, c, d, *(CVector3 *)&(position), VALUE_BITS(ContactEffectStyle, args))
#line 61

/* A prop fades by one eighth each time this much game time passed, at any tick rate and for any number of views. */
static s32 fade_step(void) {
    static const float period = 1.0f / 30.0f;
    static float seconds;
    static s32 frame = -1;
    static s32 step;
    if (frame != g_gameFrameCounter) {
        frame = g_gameFrameCounter;
        step = Game_TimerStep(&seconds, (float)g_tickSeconds, period) ? 1 : 0;
    }
    return step;
}

s32 Statinst_UpdateDistanceFade(void *prop, void *cameraAddress) {
    PlacedProp *owner = prop;
    GameplayCamera *camera = (GameplayCamera *)cameraAddress;
    CVector3 cameraOffset;
    f32 distanceSquared;
    s32 unsignedDistanceSquared;
    s8 nextFade;
    s32 selectedResourceKey;
    u16 flagsD8Value;
    u16 updatedRenderFlags;
    u8 next_timer;
    StaticModelAnimationDescriptor *descriptor;
    const s32 fadeStep = fade_step();

    Graphu64_SubtractVectors(&cameraOffset, &camera->position,
                  &owner->position);
    distanceSquared = cameraOffset.x * cameraOffset.x + cameraOffset.y * cameraOffset.y + cameraOffset.z * cameraOffset.z;
    {
        extern u32 Game_F32ToU32(f32);
        unsignedDistanceSquared = (s32)Game_F32ToU32(distanceSquared);
    }
    descriptor = ((StaticModelAnimationDescriptor *)(owner->model));
#line 86
    owner->animationTimer = unsignedDistanceSquared;
    if ((u32)unsignedDistanceSquared >= (u32)descriptor->period * 2u) {
        selectedResourceKey = (s32)descriptor->key2;
    } else {
        selectedResourceKey = (s32)descriptor->key;
    }

    if (selectedResourceKey == -1) {
        if (owner->fade <= 0) {
            owner->fade = 0;
            owner->flags = (__typeof__(owner->flags))((u32)owner->flags | 4U);
            return 0;
        }
        flagsD8Value = owner->flags;
        if ((u32)flagsD8Value & 0x200U) {
            owner->flags = (__typeof__(owner->flags))((u32)flagsD8Value | 4U);
            owner->fade = 0;
            return 0;
        }
        nextFade = (__typeof__(nextFade))((u8)owner->fade - fadeStep);
        owner->fade = (u8)nextFade;
        if (nextFade < 0) {
            owner->fade = 0;
        }
        updatedRenderFlags = (__typeof__(updatedRenderFlags))((u32)owner->flags | 4U);
        goto block_20;
    } else if (owner->fade < 8) {
        next_timer = (__typeof__(next_timer))((u8)owner->fade + fadeStep);
        if ((u32)owner->flags & 0x200U) {
            owner->fade = 8;
            owner->flags =
                (u16)((u32)owner->flags & 0xFFFBU);
        } else {
            owner->fade =
                next_timer;
            updatedRenderFlags = (__typeof__(updatedRenderFlags))((u32)owner->flags | 4U);
block_20:
            owner->flags = updatedRenderFlags;
        }
    } else {
        owner->fade = 8;
    }
    return 1;
}

s32 Statinst_FadedModel(PlacedProp *owner, bool *faded, f32 *alpha);

/* Gives the model a prop shows at its distance and fade, or -1 for a prop that shows none. A fading prop is drawn with
 * the fill, at the alpha given here. */
s32 Statinst_FadedModel(PlacedProp *owner, bool *faded, f32 *alpha) {
    StaticModelAnimationDescriptor *descriptor = (StaticModelAnimationDescriptor *)(owner->model);
    s32 key = select_key(descriptor, (u32)owner->animationTimer);
    *faded = key == -1 || owner->fade < 8;
    *alpha = *faded ? (f32)(owner->fade << 5U) : g_staticObjectFadeThresholdAndAlpha[1];
    if (key == -1) {
        if (owner->fade <= 0) {
            return -1;
        }
        key = (s32)descriptor->key;
    }
    return key;
}

void Statinst_DispatchAttachmentEvents(void *object, s32 all) {
    s32 **model;
    s32 **table;
    s32 *header;
    Attachment *attachment;
    Attachment *entries;
    Triple position;
    s32 name;
    s32 size;
    s32 count;
    s32 i;

    model = (s32 **)Cache_RequestResource(0, (u32)((PlacedProp *)object)->owner, (u32)((PlacedProp *)object)->owner, 24, 4, 0, 0,
                          g_statObjectIndexText, 0);
    if (model == 0) {
        return;
    }
    name = LocatePackSection(((void *)(*(void **)model)), ((PlacedProp *)object)->owner, 3, &size);
#line 275
    table = (s32 **)Cache_RequestResource(0, (u32)name, (u32)name, (u32)size, 0, 0, 0, s_staticPropResourceTag, 0);
    if (table != 0) {
        header = ((s32 *)(*(void **)table));
#line 288
        /* The section holds two header words and then the records the second word counts: take no more than fit. */
        count = 0;
        if (size >= 8) {
            count = header[1];
            if (count > (size - 8) / (s32)sizeof(Attachment)) {
                count = (size - 8) / (s32)sizeof(Attachment);
            }
        }
        entries = (Attachment *)(header + 2);
        for (i = 0; i < count; i++) {
            attachment = &entries[i];
            if (all != 0 || attachment->type == 8) {
                Graphu64_TransformPoint(((PlacedProp *)object)->matrix, &attachment->offset, &position);
                Events_DeliverContactEffect(object, object, attachment->type, -1, position, attachment->params);
            }
        }
        Cache_UnlockResource(0, (struct CacheResourceNode *)(void *)table);
    }
    Cache_UnlockResource(0, (struct CacheResourceNode *)(void *)model);
}

/* 800C8F30.CPP */
#if defined(RAGE_BOOT_IMAGE_SOURCE)
const unsigned char s_staticInstanceLitVerticesTag[13] = {
    0x6C, 0x69, 0x74, 0x20, 0x76, 0x65, 0x72, 0x74, 0x69, 0x63, 0x65, 0x73, 0x00,
};
#endif
