#include "PORT/STORAGE_VIEW.H"
#include "COMMON/BOX_CONTACT.H"
#include "include_asm.h"
#include "COMMON/TARGET.H"
#include "SYSTEM/EVENT_DAMAGE_AND_IMPACT_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "TYPES.H"

extern void Gsky_StartEmitter(void *obj, f32 amplitudeX, f32 amplitudeY, f32 amplitudeZ, f32 scale, s32 value, CVector3 pos);
#line 10

extern float k_playerEventClipScale;
#define k_playerEventClipScale STORAGE_VIEW(k_playerEventClipScale, f32 [2])

void Events_StartEnabledCameraEmitter(void *unused0, void *unused1, s32 unused2, CVector3 t, ContactEffectStyle vBits) {
    Vec4s v;
    __builtin_memcpy(&v, &vBits, sizeof v);
    Gsky_StartEmitter(&g_frontendScreenStatus, (f32) v.x, (f32) v.y, (f32) v.z, (f32) v.w * k_playerEventClipScale[1], 1, t);
}

_Static_assert(sizeof(Vec4s) == sizeof(ContactEffectStyle), "Events_StartDisabledCameraEmitter payload has the size of the handler payload");
void Events_StartDisabledCameraEmitter(void *unused0, void *unused1, s32 unused2, CVector3 t, ContactEffectStyle vBits) {
    Vec4s v;
    __builtin_memcpy(&v, &vBits, sizeof v);
    Gsky_StartEmitter(&g_frontendScreenStatus, (f32) v.x, (f32) v.y, (f32) v.z, (f32) v.w * k_eventEmitterAngleConstants[0], 0, t);
}

#include "COMMON/GAMEPLAY_SOUND_TABLE.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/CHANNEL.H"

#if __SIZEOF_POINTER__ > 4
_Static_assert(sizeof(ResourceManagerState) == sizeof(ContactEffectStyle), "Events_PostGameplayMessage payload has the size of the handler payload");
void Events_PostGameplayMessage(void *owner, void *actorArg, s32 event, CVector3 position, ContactEffectStyle paramsBits) {
    LevelActor * actor = actorArg;
    ResourceManagerState params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
#else
void Events_PostGameplayMessage(void *owner, LevelActor *actor, s32 event, Triple position, ResourceManagerState params) {
#endif
    if (actor->kind == 1 && (actor->flags & 0x300000)) {
#if __SIZEOF_POINTER__ > 4
        Shared_ActorView *player = GUEST_GET(actor->controller, Shared_ActorView *);
#else
#line 27
        Shared_ActorView *player = actor->controller;
#endif
#line 28
#if __SIZEOF_POINTER__ > 4
        void *parent = GUEST_GET(player->message, void *);
#else
#line 28
        void *parent = player->message;
#endif
#line 29
        if (parent != 0) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
            Camera_PostScreenMessage(&g_frontendScreenStatus, parent, g_gameplayEventMessageTable[params.active].sound[g_frontendScreenStatus.settings.language]);
#else
#if __SIZEOF_POINTER__ > 4
            Camera_PostScreenMessage(&g_frontendScreenStatus, parent, GUEST_PTR(gameplaySoundValue(params.active), u8 *));
#else
#line 33
            Camera_PostScreenMessage(&g_frontendScreenStatus, parent, GUEST_PTR(gameplaySoundValue(params.active), void *));
#endif
#line 34
#endif
        }
    } else {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        Camera_PostScreenMessage(&g_frontendScreenStatus, &g_frontendScreenStatus.fallbackCamera, g_gameplayEventMessageTable[params.active].sound[g_frontendScreenStatus.settings.language]);
#else
#if __SIZEOF_POINTER__ > 4
        Camera_PostScreenMessage(&g_frontendScreenStatus, &g_frontendScreenStatus.fallbackCamera, GUEST_PTR(gameplaySoundValue(params.active), u8 *));
#else
#line 40
        Camera_PostScreenMessage(&g_frontendScreenStatus, &g_frontendScreenStatus.fallbackCamera, GUEST_PTR(gameplaySoundValue(params.active), void *));
#endif
#line 41
#endif
    }
    if (gameplaySoundHook(params.active) != 0) {
        SoundElement_PlayDialogGroup(gameplaySoundHook(params.active));
    }
}
