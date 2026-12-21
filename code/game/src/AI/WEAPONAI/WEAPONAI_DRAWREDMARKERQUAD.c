#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "gbi.h"
#include "COMMON/GFX.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/PLAYER_RECORD_AND_FRAGTAG_VIEWS.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "TYPES.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "WEAPONS/WEAPONAI_DRAWREDMARKERQUAD.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "renderer/r_interp.h"
#if __SIZEOF_POINTER__ > 4
/* The vertex triangles drawn natively (renderer/r_model_capture.h, renderer/r_queue.h). */
extern void R_CaptureMaterialUntextured(void);
extern unsigned long long R_CaptureModelSubmitVertices(const void *records, unsigned int count,
                                                       const unsigned short *indices, unsigned int index_count);
extern void R_QueueDraw(const void *at, unsigned long long id);
#endif

extern s32 Playerai_PlayerHasAmmoForWeapon(void *player, s32 requestedWeaponType);



extern unsigned char g_weaponActionRecords[];
#define g_weaponActionRecords STORAGE_VIEW(g_weaponActionRecords, WeaponActionRecord [])



void Weaponai_DrawRedMarkerQuad(void *object, void *unused) {
    MarkerActor *actor=object;
    MarkerNode *node;
    s32 red, alpha;
#if __SIZEOF_POINTER__ > 4
    node=GUEST_GET(actor->node, MarkerNode *);
#else
#line 32
    node=actor->node;
#endif
#line 33
    if(node->active) {
        R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)node, R_INTERP_MARKER, 2, 0,
                                        (uintptr_t)&node->matrices[g_lightingBufferIndex],
                                        &node->matrices[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
#if __SIZEOF_POINTER__ > 4
        gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), GUEST_WORD(u32, &node->matrices[g_lightingBufferIndex]), G_MTX_LOAD);
#else
#line 34
        gSPMatrix(g_displayListCursor++, (u32)&node->matrices[g_lightingBufferIndex], G_MTX_LOAD);
#endif
#line 35
#if __SIZEOF_POINTER__ > 4
        gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 35
        gDPPipeSync(g_displayListCursor++);
#endif
        Geometry_InvalidateMaterialKeys();
        Geometry_SetModePreset(14);
        Geometry_SetCombineMode(28);
        red=200; alpha=150;
#if __SIZEOF_POINTER__ > 4
        gSPGeometryMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CULL_BACK | G_FOG | G_LIGHTING | G_TEXTURE_GEN | 0x80, 0);
#else
#line 40
        gSPGeometryMode(g_displayListCursor++, G_CULL_BACK | G_FOG | G_LIGHTING | G_TEXTURE_GEN | 0x80, 0);
#endif
#if __SIZEOF_POINTER__ > 4
        gSPGeometryMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, G_SHADE | G_SHADING_SMOOTH);
#else
#line 41
        gSPGeometryMode(g_displayListCursor++, 0, G_SHADE | G_SHADING_SMOOTH);
#endif
        g_weaponRedMarkerVertices[0].x=1;
        g_weaponRedMarkerVertices[0].y=1;
        g_weaponRedMarkerVertices[0].z=0;
        g_weaponRedMarkerVertices[0].flag=0;
        g_weaponRedMarkerVertices[0].s=0;
        g_weaponRedMarkerVertices[0].t=0;
        g_weaponRedMarkerVertices[0].r=red;
        g_weaponRedMarkerVertices[0].g=0;
        g_weaponRedMarkerVertices[0].b=0;
        g_weaponRedMarkerVertices[0].a=red;
        g_weaponRedMarkerVertices[1].x=-1;
        g_weaponRedMarkerVertices[1].y=1;
        g_weaponRedMarkerVertices[1].z=0;
        g_weaponRedMarkerVertices[1].flag=0;
        g_weaponRedMarkerVertices[1].s=0;
        g_weaponRedMarkerVertices[1].t=0;
        g_weaponRedMarkerVertices[1].r=red;
        g_weaponRedMarkerVertices[1].g=0;
        g_weaponRedMarkerVertices[1].b=0;
        g_weaponRedMarkerVertices[1].a=red;
        g_weaponRedMarkerVertices[2].x=15;
        g_weaponRedMarkerVertices[2].y=1;
        g_weaponRedMarkerVertices[2].z=-1;
        g_weaponRedMarkerVertices[2].flag=0;
        g_weaponRedMarkerVertices[2].s=0;
        g_weaponRedMarkerVertices[2].t=0;
        g_weaponRedMarkerVertices[2].r=red;
        g_weaponRedMarkerVertices[2].g=0;
        g_weaponRedMarkerVertices[2].b=0;
        g_weaponRedMarkerVertices[2].a=alpha;
        g_weaponRedMarkerVertices[3].x=-15;
        g_weaponRedMarkerVertices[3].y=1;
        g_weaponRedMarkerVertices[3].z=-1;
        g_weaponRedMarkerVertices[3].flag=0;
        g_weaponRedMarkerVertices[3].s=0;
        g_weaponRedMarkerVertices[3].t=0;
        g_weaponRedMarkerVertices[3].r=red;
        g_weaponRedMarkerVertices[3].g=0;
        g_weaponRedMarkerVertices[3].b=0;
        g_weaponRedMarkerVertices[3].a=alpha;
#if __SIZEOF_POINTER__ > 4
        gSPVertex(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), GUEST_WORD(u32, g_weaponRedMarkerVertices), 4, 0);
        { static const unsigned short tris_[6] = {0, 1, 2, 1, 2, 3}; unsigned long long drawId_; R_CaptureMaterialUntextured(); drawId_ = R_CaptureModelSubmitVertices(GUEST_PTR(GUEST_WORD(u32, g_weaponRedMarkerVertices), const void *), 4, tris_, 6); if (drawId_ != 0) { R_QueueDraw(GUEST_GET(g_displayListCursor, Gfx *), drawId_); } else { gSP1Triangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 1, 2, 0); gSP1Triangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, 2, 3, 0); } }
        if(node->extra) {
            R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)node, R_INTERP_MARKER, 3, 0,
                                            (uintptr_t)&node->extraMatrices[g_lightingBufferIndex],
                                            &node->extraMatrices[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
            Fx_DrawRedParticleQuad(GUEST_WORD(u32, &node->extraMatrices[g_lightingBufferIndex]));
        }
#else
#line 82
        gSPVertex(g_displayListCursor++, (u32)g_weaponRedMarkerVertices, 4, 0);
        gSP1Triangle(g_displayListCursor++, 0, 1, 2, 0);
        gSP1Triangle(g_displayListCursor++, 1, 2, 3, 0);
        if(node->extra) {
            R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)node, R_INTERP_MARKER, 3, 0,
                                            (uintptr_t)&node->extraMatrices[g_lightingBufferIndex],
                                            &node->extraMatrices[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
            Fx_DrawRedParticleQuad((u32)&node->extraMatrices[g_lightingBufferIndex]);
        }
#endif
#line 86
    }
}

s32 Weaponai_FindNextUsableWeapon(void *player)
{
    s32 slot;
    s32 category;
    s32 special;
    Shared_ActorView *actor;
    char *indexed;
    char *scan;

    actor = player;
    category = actor->actions[actor->selectedAction].category;
    if (category < 0) {
        category = 0;
    }
    if (category >= 8) {
        category = 0;
    }

    category++;
    if (category < 8) {
        special = 6;
        do {
            for (slot = 0; slot < 22; slot++) {
                if (category == actor->actions[slot].category) {
                    break;
                }
            }
            if ((slot < 22) && Playerai_PlayerHasAmmoForWeapon(actor, slot)) {
                if ((slot != special) || (actor->ammo[0] >= 11)) {
                    if ((actor->remote == 0) || (slot < 18)) {
                        return slot;
                    }
                }
            }
            category++;
            slot = 0;
        } while (category < 8);
    }

    category = actor->actions[actor->selectedAction].category;
    if (category < 0) {
        category = 0;
    }
    if (category >= 8) {
        category = 0;
    }

    category--;
    if (category > 0) {
        special = 6;
        do {
            for (slot = 0; slot < 22; slot++) {
                if (category == actor->actions[slot].category) {
                    break;
                }
            }
            if ((slot < 22) && Playerai_PlayerHasAmmoForWeapon(actor, slot)) {
                if ((slot != special) || (actor->ammo[0] >= 11)) {
                    return slot;
                }
            }
            category--;
            slot = 0;
        } while (category > 0);
    }
    return 0;
}

s32 Weaponai_NextAvailableWeapon(ObjectWeaponsNextAvailableWeapon *player) {
    s32 value;
    s32 number;
    s32 index;
    s32 result;

    value = player->values[player->selected * 2];
    if (value < 0) {
        value = 0;
    }
    if (value >= 8) {
        value = 0;
    }
    value++;
    while (value < 8) {
        number = 0;
        while ((number < 22) && (value != player->values[number * 2])) {
            number++;
        }
        if ((number < 22) && (Playerai_PlayerHasAmmoForWeapon(player, number) != 0)) {
            return number;
        }
        value++;
    }
    value = player->values[player->selected * 2];
    number = 1;
    while (number < value) {
        index = 0;
        while ((index < 22) && (number != player->values[index * 2])) {
            index++;
        }
        if ((index < 22) && (Playerai_PlayerHasAmmoForWeapon(player, index) != 0)) {
            return index;
        }
        number++;
    }
    SoundElement_PlayFlatSound(3405);
    result = player->selected;
    return result;
}

void Weaponai_UpdateCallbacksAndTimers(void *actorStorage, void *stateController) {
    void *actor;
    s16 index;
    s32 value;
    f32 old_delta;
    f32 scaled_delta;
    f32 zero;
    f32 timer;
    void *callback_owner;
    void (*callback)(void *, void *);

#if __SIZEOF_POINTER__ > 4
    actor = GUEST_GET(((WeaponMarkerActorContext *)(actorStorage))->owner, void *);
#else
#line 209
    actor = ((WeaponMarkerActorContext *)(actorStorage))->owner;
#endif
#line 210
    index = ((WeaponMarkerActorView *)(actor))->pose;
    value = g_weaponActionRecords[index].action;

    if (0.0f < ((WeaponMarkerActorView *)(actor))->cooldown) {
        return;
    }

    old_delta = g_frameElapsedTime;
    scaled_delta = old_delta * g_weaponMarkerDeltaScale;
    if (actor != 0 && (((WeaponMarkerActorView *)(actor))->reactionFlags & 0x2000)) {
        g_frameElapsedTime = scaled_delta;
    } else {
        g_frameElapsedTime = old_delta;
    }

    timer = ((WeaponMarkerControllerView *)(stateController))->timeRemainingA;
    zero = 0.0f;
    if (zero < timer) {
        ((WeaponMarkerControllerView *)(stateController))->timeRemainingA = timer - g_frameElapsedTime;
        ((WeaponMarkerActorContext *)(actorStorage))->stateFlag = 0;
    } else {
        ((WeaponMarkerActorContext *)(actorStorage))->stateFlag = 0;
    }

    if (zero < ((WeaponMarkerControllerView *)(stateController))->timeRemainingB) {
        ((WeaponMarkerControllerView *)(stateController))->timeRemainingB -= g_frameElapsedTime;
    }

    if (value == 1) {
        Actor_RequestActorState(actorStorage, stateController, 1);
    }
    if (((WeaponMarkerActorView *)(actor))->weapon != ((WeaponMarkerActorView *)(actor))->selectedAction) {
        ((WeaponMarkerActorView *)(actor))->state7E8 = 0;
        Actor_RequestActorState(actorStorage, stateController, 1);
    }

#if __SIZEOF_POINTER__ > 4
    callback_owner = GUEST_GET(((WeaponMarkerControllerView *)(stateController))->callback_owner, void *);
#else
#line 246
    callback_owner = ((WeaponMarkerControllerView *)(stateController))->callback_owner;
#endif
#line 247
    if (callback_owner != 0) {
#if __SIZEOF_POINTER__ > 4
        callback = GUEST_GET_CB(((struct Hook *) ((char *) callback_owner))->fn, void (*)(void *, void *));
#else
#line 248
        callback = ((struct Hook *) ((char *) callback_owner))->fn;
#endif
#line 249
        if (callback != 0) {
            callback(actorStorage, stateController);
        }
    }

#if __SIZEOF_POINTER__ > 4
    callback = GUEST_GET_CB(((struct WeaponMarkerCallbackView *) ((char *) GUEST_GET(g_weaponInfoByType[((WeaponMarkerActorView *) actor)->selectedAction], void *)))->callback, void (*)(void *, void *));
#else
#line 254
    callback = ((struct WeaponMarkerCallbackView *) ((char *) g_weaponInfoByType[((WeaponMarkerActorView *) actor)->selectedAction]))->callback;
#endif
#line 255
    if (callback != 0) {
        callback(actorStorage, stateController);
    }
    Playerai_UpdateHeldWeaponModel(actor);
    g_frameElapsedTime = old_delta;
}


#include "COMMON/WORLD.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/VECTOR4F.H"
#include "WEAPONS/PLAYERRECAT1450V1.H"
#include "TYPES.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"

extern s32 g_gameLoopFrameCount;
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/CHANNEL.H"














void Weaponai_ApplyWeaponSwitch(void *part, void *body) {
    s16 index;
    u16 unsigned_index;
    void *owner;
    void *state;

#if __SIZEOF_POINTER__ > 4
    state = GUEST_GET(((Shared_ActorView *)part)->self, void *);
#else
#line 295
    state = ((Shared_ActorView *)part)->self;
#endif
#line 296
    index = ((Shared_ActorView *)state)->nextWeapon;
    unsigned_index = (u16)((Shared_ActorView *)state)->nextWeapon;
    if ((((Shared_ActorView *)state)->selectedAction != index) || (g_world.mode != 4)) {
        if (Weapon_IsPrimarySwitchGroup(index) != 0) {
            ((Shared_ActorView *)state)->weaponChanged = 1;
        } else if (Weapon_IsSecondarySwitchGroup(index) != 0) {
            ((Shared_ActorView *)state)->secondaryChanged = 1;
        } else if (Weapon_IsSpecialSwitchGroup(index) != 0) {
            ((Shared_ActorView *)state)->specialChanged = 1;
        }
        ((Shared_ActorView *)state)->selectedAction = unsigned_index;
#if __SIZEOF_POINTER__ > 4
        ((WeaponFireState *)body)->animation = ((WeaponInfo *)GUEST_GET(g_weaponInfoByType[(s16)unsigned_index], void *))->animation;
#else
#line 307
        ((WeaponFireState *)body)->animation = ((WeaponInfo *)g_weaponInfoByType[(s16)unsigned_index])->animation;
#endif
#if __SIZEOF_POINTER__ > 4
        ((WeaponFireState *)body)->animationCount = ((WeaponInfo *)(GUEST_GET(g_weaponInfoByType[((Shared_ActorView *)state)->selectedAction], void *)))->animationCount;
#else
#line 308
        ((WeaponFireState *)body)->animationCount = ((WeaponInfo *)(g_weaponInfoByType[((Shared_ActorView *)state)->selectedAction]))->animationCount;
#endif
#if __SIZEOF_POINTER__ > 4
        owner = GUEST_GET(((Shared_ActorView *)state)->message, void *);
#else
#line 309
        owner = ((Shared_ActorView *)state)->message;
#endif
#line 310
        if ((owner != 0) && ((u32)g_gameLoopFrameCount >= 5U)) {
            Camera_PostScreenMessage(&g_frontendScreenStatus, owner,
                #if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(GUEST_GET(*GUEST_GET(g_weaponInfoByType[((Shared_ActorView *)state)->selectedAction], N64cGuestPtr *), N64cGuestPtr *)[g_frontendScreenStatus.settings.language], void *));
#else
#line 313
                (*(void ***)g_weaponInfoByType[((Shared_ActorView *)state)->selectedAction])[g_frontendScreenStatus.settings.language]);
#endif
#else
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(*GUEST_GET(*GUEST_GET(g_weaponInfoByType[((Shared_ActorView *)state)->selectedAction], N64cGuestPtr *), N64cGuestPtr *), void *));
#else
#line 315
                *(void **)*(void **)g_weaponInfoByType[((Shared_ActorView *)state)->selectedAction]);
#endif
#endif
        }
        ((WeaponFireState *)body)->spinStep = 0;
        ((WeaponFireState *)body)->spin = 0;
        ((Shared_Actor *)part)->color = 0;
        ((WeaponFireState *)body)->charge = 0;
    }
}
