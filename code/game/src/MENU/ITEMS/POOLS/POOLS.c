#include "include_asm.h"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJB.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include <string.h>
#include "MENU/SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "SYSTEM/LIST.H"
#include "PORT/GAME_FAIL.H"
#include "audio/s_events.h"
#include "qcommon/com_seat.h"
#include "MENU/ITEMS/POOLS/POOLS.H"

/* Initializes camera transforms, viewport state, clipping records, and resource lists. */


void Sky_InitializeLensFlareState(GameplayCamera *);                               /* extern */
void Gsky_SetGameplayMode(void *, short);                         /* extern */
void Gsky_ResetFadeState(void *);                            /* extern */
void Gsky_InitializeMessageEntryPool(void *);                            /* extern */
extern void Pool_InitEntryPool(void *storage);
extern void Camera_UpdateViewProjectionAndEffects(void *);
void Graphu64_IdentityMatrix(void *);                            /* extern */
void Menu_InitMenuMessageList(void *);                    /* extern */
extern void Menu_ClearMenuItemList(MessageList *list);
extern void Gsky_ActivateMessagePool(struct ScreenMessageOwner *owner, GameplayCamera *pool);


extern s32 g_hudReferenceViewportWidth;






/* Warning: Gap in callee-saved word stack region.
 * Saved: [0x10, 0x14, 0x20, 0x24], gap at: 0x18. */
void Pools_InitializeGameplayCamera(GameplayCamera *camera) {
    f32 unitValue;
    f32 zero;
    s16 viewportExtent;
    s32 viewportIndex;
    Floats *orientationValues;

    Sky_InitializeLensFlareState(camera);
    Graphu64_IdentityMatrix(((GameplayCamera *)camera)->viewOrient);
    Graphu64_IdentityMatrix(((GameplayCamera *)camera)->viewProjection);
    zero = 0.0f;
    unitValue = 1.0f;
    orientationValues = ((void *)&((GameplayCamera *)camera)->orientation);
    orientationValues->floatAt8 = zero;
    orientationValues->floatAt4 = zero;
    camera->orientation.x = zero;
    camera->orientation.w = unitValue;
    camera->billboardQuaternion = (CQuatern){zero, zero, zero, unitValue};
    camera->cached = (CVector3){zero, zero, zero};
    Graphu64_IdentityMatrix(((GameplayCamera *)camera)->inverseViewOrient);
    camera->viewWidth = (f32) g_hudReferenceViewportWidth;
    camera->viewHeight = (f32) g_hudReferenceViewportHeight;
    camera->lastKey = -1;
    camera->viewLeft = zero;
    camera->viewTop = zero;
    for (int channel = 0; channel < 4; ++channel)
        camera->color[channel] = camera->secondaryColor[channel] = 0;
    camera->blendTime = unitValue;
    camera->fogNear = 995;
    camera->previousFogNear = 995;
    camera->mode548 = 0;
    camera->dirty = 0;
    camera->pixelXScale = unitValue;
    camera->pixelYScale = unitValue;
    camera->farPlane = (f32) 1024.0f;
    camera->previousFarPlane = (f32) 1024.0f;
    camera->verticalFieldOfView = (f32) 47.5f;
    camera->previousFieldOfView = (f32) 47.5f;
    Gsky_ResetFadeState(camera);
    camera->shakeHorizontal = zero;
    camera->shakeVertical = zero;
    memset(&camera->shake, 0, sizeof(camera->shake));
    Gsky_SetGameplayMode(camera, 0);
    /* The viewport words are 16 bit: a target wider than they hold saturates. */
    viewportExtent = (s16)(g_hudReferenceViewportWidth > 16383 ? 32767 : g_hudReferenceViewportWidth * 2);
    for (viewportIndex = 0; viewportIndex < 2; viewportIndex++) {
        ((GameplayCamera *)camera)->viewports[viewportIndex].vscale[0] = viewportExtent;
        ((GameplayCamera *)camera)->viewports[viewportIndex].vscale[1] = viewportExtent;
        ((GameplayCamera *)camera)->viewports[viewportIndex].vscale[2] = 1023;
        ((GameplayCamera *)camera)->viewports[viewportIndex].vscale[3] = 0;
        ((GameplayCamera *)camera)->viewports[viewportIndex].vtrans[0] = viewportExtent;
        ((GameplayCamera *)camera)->viewports[viewportIndex].vtrans[1] = viewportExtent;
        ((GameplayCamera *)camera)->viewports[viewportIndex].vtrans[2] = 0;
        ((GameplayCamera *)camera)->viewports[viewportIndex].vtrans[3] = 0;
    }
    Menu_InitMenuMessageList(((void *)&((GameplayCamera *)camera)->messageList));
    Graphu64_IdentityMatrix(((GameplayCamera *)camera)->faceScreen);
    Graphu64_IdentityMatrix(((GameplayCamera *)camera)->faceScreenUpright);
    camera->fadeEnabled = 0;
    camera->monochrome = 0;
    camera->kickStep = 50;
    camera->effectArg = 0;
    g_cameraFramingTransitionTimer = 0;
    List_InitializeIntrusive(&((GameplayCamera *)camera)->objects, 0, sizeof(void *));
    Gsky_InitializeMessageEntryPool(camera);
}

#include "TYPES.H"

extern f32 k_menuInitialCounterValue;
extern char g_camerasText[];
extern char g_screenMessageAllocationLabel[];
extern void Cache_DrainAndCompactResources(s32);
extern void Cache_ReleaseResource(void *, void *);
extern void *Cache_AllocateResource(s32, s32, s32, char *);
void Pools_ResetPlayers(struct ScreenMessageOwner *owner) {
    memset(owner, 0, sizeof(*owner));
    List_InitializeIntrusive(&owner->active, 0, sizeof(void *));
    List_InitializeIntrusive(&owner->available, 0, sizeof(void *));
    List_InitializeIntrusive(&owner->activeMessages, 0, sizeof(void *));
    owner->state = 1;
    owner->word38 = 2;
    Pools_InitializeGameplayCamera(&owner->rendering);
    Camera_UpdateViewProjectionAndEffects(&owner->rendering);
}

void Pools_ResetActorPools(struct ScreenMessageOwner *owner, s32 actorCount) {
    s32 i;
    if (actorCount > COM_SEAT_MAX) actorCount = COM_SEAT_MAX;
    if (actorCount < 0) actorCount = 0;
    owner->word34 = 0;
    owner->word38 = 2;
    owner->rendering.index = 0;
    Pools_InitializeGameplayCamera(&owner->rendering);
    List_InitializeIntrusive(&owner->entryList, 0, sizeof(void *));
    List_InitializeIntrusive(&owner->spareList, 0, sizeof(void *));
    for (i = 0; i < 8; i++) {
        CShake *entry = &owner->entries[i];
        *entry = (CShake){.m_Radius = k_menuInitialCounterValue};
        List_AppendIntrusive(&owner->entryList, entry);
    }
    List_InitializeIntrusive(&owner->active, 0, sizeof(void *));
    List_InitializeIntrusive(&owner->available, 0, sizeof(void *));
    List_InitializeIntrusive(&owner->activeMessages, 0, sizeof(void *));
    Gsky_ReleaseScreenMessageRendering(owner);
    Gsky_ReleaseMessageBuffer(owner);
    if (actorCount) {
        owner->count = actorCount;
        const s32 bytes = (s32)((size_t)actorCount * sizeof(*owner->actors));
        owner->allocation = (void **)Cache_AllocateResource(0, bytes, 35, g_camerasText);
        if (owner->allocation == NULL) {
            G_Fatal("no memory for %d cameras", (int)actorCount);
        }
        owner->actors = *owner->allocation;
        memset(owner->actors, 0, (size_t)bytes);
        for (i = 0; i < actorCount; i++) {
            owner->actors[i].index = i;
            List_AppendIntrusive(&owner->available, &owner->actors[i]);
        }
        {
            static const float k_listenerOrigin[3] = {0.0f, 0.0f, 0.0f};
            static const float k_listenerForward[3] = {0.0f, 0.0f, -1.0f};
            /* The cameras of the last match are gone, so none of its seats may still hear. */
            S_ListenersClear();
            S_ListenerSet(0, k_listenerOrigin, k_listenerForward);
        }
        owner->state = 0;
    }
    Gsky_AllocateScreenMessageStorage(owner, 16);
    for (i = 0; i < owner->storage.count; i++)
        List_AppendIntrusive(&owner->activeMessages, (CCameraText *)owner->storage.first + i);
}

void Pools_InitGroupPools(struct ScreenMessageOwner *group) {
    for (int i = 0; i < group->count; i++)
        Pool_InitEntryPool((void *)&group->actors[i].sceneEffects);
    Pool_InitEntryPool((void *)&group->rendering.sceneEffects);
    group->rendering.floorPoly = NULL;
}

/* Detaches the object at offset 0xC of an owner: when there is one, finalises it through
   Pools_InitializeGameplayCamera and removes it from the lists at offsets 0xC and 0x20 through List_RemoveIntrusive and
   List_AppendIntrusive. Returns the object. */



void *Pools_RecycleModel(void *state) {
    struct ScreenMessageOwner *owner = state;
    GameplayCamera *object = owner->available.head;
    if (object) {
        Pools_InitializeGameplayCamera(object);
        List_RemoveIntrusive(&owner->available, object);
        List_AppendIntrusive(&owner->active, object);
    }
    return object;
}

void Pools_ReleaseCamera(struct ScreenMessageOwner *owner, GameplayCamera *camera) {
    Menu_ClearMenuItemList(&camera->messageList);
    while (camera->objects.tail != 0) {
        Gsky_ActivateMessagePool(owner, camera);
    }
    List_RemoveIntrusive(&owner->active, camera);
    List_AppendIntrusive(&owner->available, camera);
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
