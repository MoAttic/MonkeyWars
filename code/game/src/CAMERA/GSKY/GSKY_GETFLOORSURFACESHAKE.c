#include "ENGINE/SCENE_MODEL_RECORD.H"
#include <string.h>
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "COMMON/LONE/SCREEN_MESSAGE_ALLOCATION_LABEL.H"
#include "COMMON/LONE/g_defaultCameraSurfaceType.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "COMMON/WORLD.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "CAMERA/GSKY_GETFLOORSURFACESHAKE.H"
#include "RESMGR/X_PLUS.H"
#include "PORT/GAME_FAIL.H"
#include "COMMON/FIXED_STEP.H"

/* 80233920_31.CPP */
/* Produces a random shake offset for an object: looks up the object's model entry in g_world_AchieveUpdateresultsscreen and
 * zeroes the offset when there is none; otherwise eases the horizontal and vertical shake amplitudes
 * at 0xF4 and 0xF8 toward the pair k_floorShakeTargetHorizontal when the entry is flagged 0x10000 (toward zero when not)
 * and draws each offset component at random within the scaled amplitudes. */


extern f32 Region_GetPolygonHeight(void *node, f32 positionX, f32 positionZ);

extern void *Cache_AllocateResource(int a, int b, int c, void *d);

extern void Cache_DrainAndCompactResources(s32 a);

extern float g_frameElapsedTime;

void Gsky_GetFloorSurfaceShake(void *gameplayCamera, CVector3 *out) {
    GameplayCamera *o = gameplayCamera;
    f32 value;
    const Shared_Surface *entry;
    f32 targetX;
    f32 targetY;
    f32 scale;

    targetY = 0.0f;
    targetX = targetY;
    entry = Scene_GetModelRecordByIndexPointer(&g_world, ((u16 *)(o->floorPoly)));
#line 43
    if (entry == 0) {
        out->x = targetY;
        out->y = targetY;
        out->z = targetY;
        return;
    }
    if ((u32)entry->flags & 0x10000u) {
        targetX = k_floorShakeTargetHorizontal;
        targetY = k_floorShakeTargetVertical;
    }
    value = o->shakeHorizontal + (targetX - o->shakeHorizontal) *
                                    Game_StepBlend(k_floorShakeHorizontalBlend.value, g_frameElapsedTime);
    scale = k_floorShakeHorizontalScale.value;
    o->shakeHorizontal = value;
    o->shakeVertical +=
        (targetY - o->shakeVertical) * Game_StepBlend(k_floorShakeVerticalBlend.value, g_frameElapsedTime);
    out->x = Graphu64_RandomBetween(-o->shakeHorizontal * scale, o->shakeHorizontal * scale);
    out->y = Graphu64_RandomBetween(0.0f, o->shakeVertical * k_floorShakeVerticalScale.value);
    value = -o->shakeHorizontal * scale;
    out->z = Graphu64_RandomBetween(value, o->shakeHorizontal * scale);
}

/** Preserve the empty hook at VRAM 0x80239FBC. */
void Gsky_FloorSurfaceNoOp(struct GameplayCamera *unusedCamera) {
}

void Gsky_DrawViewportEffectNoOp(void) {
}

void Gsky_UpdateFloorSurface(void *gameplayCamera) {
    Node75 *object;
    GameplayCamera *camera = gameplayCamera;
    f32 value;
    f32 x;
    f32 y;
    f32 z;
    f32 w;

    if (Cinema_IsSequenceInWindow() != 0) {
        camera->floorPoly = Scene_FindFloorPolygon(&g_world, &camera->floorSampleX);
    }
    object = (Node75 *)(camera->floorPoly);
    x = camera->floorSampleX;
    y = camera->floorSampleY;
    z = camera->floorSampleZ;
    w = camera->floorHeightOffset;
    camera->floorSurface = g_defaultCameraSurfaceType;
    if (object != 0 && Cinema_IsSequenceInWindow() == 0) {
        value = ((y + w) - Region_GetPolygonHeight(object, x, z)) * k_floorSurfaceDistanceScale;
        if (value < k_floorSurfaceUpperDistance && k_floorSurfaceLowerDistance < value) {
            camera->floorSurface = object->mask;
        }
    }
    if (Cinema_IsSequenceInWindow() != 0) {
        camera->floorSurface = g_defaultCameraSurfaceType;
    }
    if (camera->zoomBlend > 0.0f) {
        camera->floorSurface = g_defaultCameraSurfaceType;
    }
}

void Gsky_AllocateMessageBuffer(void *messageBuffer, s32 count) {
    MessageBuffer *buffer = messageBuffer;
    void **allocation;
    s32 bytes;
    void *firstBlock;

    bytes = (s32)((size_t)count * sizeof(GameplayCamera));
    buffer->count = count;
    allocation = (void **)Cache_AllocateResource(0, bytes, 35, (char *)&g_messageBufferAllocationLabelStorage + 4);
    if (allocation == nullptr || *allocation == nullptr) {
        G_Fatal("camera pool: no memory for %d cameras", (int)count);
    }
    buffer->allocation = (void *)allocation;
#line 113
    firstBlock = *allocation;
    buffer->first = firstBlock;
    memset(((void *)(firstBlock)), 0, bytes);
#line 116
}

void Gsky_AllocateScreenMessageStorage(void *screenMessageOwner, int count) {
    struct ScreenMessageOwner *owner = screenMessageOwner;
    void **allocation;
    int bytes;
    void *firstBlock;
    bytes = (int)((size_t)count * sizeof(CCameraText));
    owner->storage.count = count;
    allocation = (void **)Cache_AllocateResource(0, bytes, 35, &g_screenMessageAllocationLabel);
    if (allocation == nullptr || *allocation == nullptr) {
        G_Fatal("screen messages: no memory for %d messages", count);
    }
    owner->storage.allocation = (void *)allocation;
#line 127
    firstBlock = *allocation;
    owner->storage.first = firstBlock;
    memset(((void *)(firstBlock)), 0, bytes);
#line 130
}

void Gsky_ReleaseScreenMessageRendering(struct ScreenMessageOwner *owner) {
    void *allocation;

    owner->state = 1;
    Cache_DrainAndCompactResources(0);
    allocation = (void *)owner->allocation;
    if (allocation != 0) {
        Cache_ReleaseResource(0, ((void *)(allocation)));
#line 141
        owner->allocation = 0;
        owner->actors = 0;
        owner->count = 0;
    }
}

/* 80233920_32.CPP */
void Gsky_ReleaseMessageBuffer(void *bufferOwner) {
    MessageBuffer *storage = &((struct ScreenMessageOwner *)bufferOwner)->storage;
    Cache_DrainAndCompactResources(0);
    if (storage->allocation) {
        Cache_ReleaseResource(0, storage->allocation);
        *storage = (MessageBuffer){0};
    }
}
