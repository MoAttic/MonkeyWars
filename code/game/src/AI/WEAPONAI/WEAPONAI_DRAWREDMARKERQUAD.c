#include "PORT/GAME_AUDIO.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "include_asm.h"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "RENDER/NATIVE_EFFECT.H"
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
#include "renderer/r_interp.h"
#include "WEAPONS/WEAPON_RACK.H"

extern s32 Playerai_PlayerHasAmmoForWeapon(void *player, s32 requestedWeaponType);






/* Draws the red beam of a weapon's holder, the player at 0x1D8 of the weapon, and the dot where the beam ends. */
void Weaponai_DrawRedMarkerQuad(void *object, void *unused) {
    (void)unused;
    LevelActor *actor=object;
    SharedPlayer *node;
    node=actor->behavior.animation;
#line 33
    if(node->markerState) {
        R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)node, R_INTERP_MARKER, 2, 0,
                                        (uintptr_t)&node->beams[g_lightingBufferIndex],
                                        &node->beams[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
        Effect_Begin();
        Effect_SetOwner((uint64_t)(uintptr_t)node);
        Effect_SetModelview(&node->beams[g_lightingBufferIndex]);
        Effect_SetBlend(R_BLEND_ALPHA);
        Effect_SetZbuffer(true);
        Effect_SetVertexColor(true);
        Effect_SetUntextured();
        static const s8 corners[4][3] = {{1, 1, 0}, {-1, 1, 0}, {15, 1, -1}, {-15, 1, -1}};
        for (s32 i = 0; i < 4; i++) {
            const bool atHolder = i < 2;
            g_weaponRedMarkerVertices[i].x = (s16)corners[i][0];
            g_weaponRedMarkerVertices[i].y = (s16)corners[i][1];
            g_weaponRedMarkerVertices[i].z = (s16)corners[i][2];
            g_weaponRedMarkerVertices[i].flag = 0;
            g_weaponRedMarkerVertices[i].s = 0;
            g_weaponRedMarkerVertices[i].t = 0;
            g_weaponRedMarkerVertices[i].r = 200;
            g_weaponRedMarkerVertices[i].g = 0;
            g_weaponRedMarkerVertices[i].b = 0;
            g_weaponRedMarkerVertices[i].a = atHolder ? 200 : 150;
        }
        static const uint16_t indices[] = {0, 1, 2, 1, 2, 3};
        Effect_Check(Effect_DrawTriangles(g_weaponRedMarkerVertices, 4, indices, 6));
        if(node->aimTarget) {
            R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)node, R_INTERP_MARKER, 3, 0,
                                            (uintptr_t)&node->dots[g_lightingBufferIndex],
                                            &node->dots[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
            Fx_DrawRedParticleQuad(((const void *)(&node->dots[g_lightingBufferIndex])));
        }
    }
}

/* The rack place of the held weapon, or the first place when it has none. */
static s32 Weaponai_HeldPlace(SharedPlayer *player) {
    const s32 place = Weapon_PlaceOf(player, player->selectedWeapon);
    if (place < 0 || place >= 8) {
        return 0;
    }
    return place;
}

/* The weapon of a place when the player can fire it, else -1. */
static s32 Weaponai_ArmedWeaponAt(SharedPlayer *player, s32 place) {
    const s32 weapon = Weapon_InPlace(player, place);
    if (weapon < 0 || !Playerai_PlayerHasAmmoForWeapon(player, weapon)) {
        return -1;
    }
    return weapon;
}

/* The sixth weapon is passed over with fewer than eleven rounds of the first kind of ammo. */
static s32 Weaponai_PreferredWeaponAt(SharedPlayer *player, s32 place) {
    const s32 weapon = Weaponai_ArmedWeaponAt(player, place);
    if (weapon == 6 && player->ammo[0] < 11) {
        return -1;
    }
    return weapon;
}

s32 Weaponai_FindNextUsableWeapon(void *player) {
    SharedPlayer *actor = player;

    for (s32 place = Weaponai_HeldPlace(actor) + 1; place < 8; place++) {
        const s32 weapon = Weaponai_PreferredWeaponAt(actor, place);
        const bool refused = actor->computerControlled != 0 && weapon >= 18 && weapon < WEAPON_COUNT;
        if (weapon >= 0 && !refused) {
            return weapon;
        }
    }
    for (s32 place = Weaponai_HeldPlace(actor) - 1; place > 0; place--) {
        const s32 weapon = Weaponai_PreferredWeaponAt(actor, place);
        if (weapon >= 0) {
            return weapon;
        }
    }
    return Weapon_Melee(actor);
}

s32 Weaponai_NextAvailableWeapon(SharedPlayer *player) {
    for (s32 place = Weaponai_HeldPlace(player) + 1; place < 8; place++) {
        const s32 weapon = Weaponai_ArmedWeaponAt(player, place);
        if (weapon >= 0) {
            return weapon;
        }
    }
    const s32 held = Weapon_PlaceOf(player, player->selectedWeapon);
    for (s32 place = 1; place < held; place++) {
        const s32 weapon = Weaponai_ArmedWeaponAt(player, place);
        if (weapon >= 0) {
            return weapon;
        }
    }
    G_SoundFlat(3405);
    return player->selectedWeapon;
}

void Weaponai_UpdateCallbacksAndTimers(struct LevelActor *actorStorage, struct Dest *stateController) {
    LevelActor *weapon = actorStorage;
    Dest *fireState = stateController;
    void *actor;
    s16 index;
    s32 value;
    f32 zero;
    f32 timer;
    StateEntry *callback_owner;
    ActorStateCallback *callback;

    actor = weapon->behavior.animation;
    index = ((SharedPlayer *)(actor))->actionState;
    value = g_weaponActionRecords[index].action;

    if (0.0f < ((SharedPlayer *)(actor))->jumpCooldown) {
        return;
    }

    const f32 frameStep = Player_WeaponFrameStep(actor, g_frameElapsedTime);

    timer = fireState->chargeLevel;
    zero = 0.0f;
    if (zero < timer) {
        fireState->chargeLevel = timer - frameStep;
        weapon->team = 0;
    } else {
        weapon->team = 0;
    }

    if (zero < fireState->chargeReserve) {
        fireState->chargeReserve -= frameStep;
    }

    if (value == 1) {
        Actor_RequestActorState(actorStorage, stateController, 1);
    }
    if (((SharedPlayer *)(actor))->requestedWeapon != ((SharedPlayer *)(actor))->selectedWeapon) {
        ((SharedPlayer *)(actor))->zoomed = 0;
        Actor_RequestActorState(actorStorage, stateController, 1);
    }

    callback_owner = ((StateEntry *)(fireState->entry));
    if (callback_owner != 0) {
        callback = callback_owner->update;
        if (callback != 0) {
            callback(actorStorage, stateController);
        }
    }

    callback = Weapon_Info(((SharedPlayer *)actor), ((SharedPlayer *)actor)->selectedWeapon)->draw;
    if (callback != 0) {
        callback(actorStorage, stateController);
    }
    Playerai_UpdateHeldWeaponModel(actor);
}

#include "WEAPONAI_SWITCH.H"

void Weaponai_ApplyWeaponSwitch(void *part, void *body) {
    LevelActor *actor = part;

    Weaponai_SwitchToRequestedWeapon(actor, actor->behavior.animation, body);
}
