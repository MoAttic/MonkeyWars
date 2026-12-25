#include <stddef.h>
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/PLAYER_ACTION_AND_POSE_VIEWS.H"
#include "TYPES.H"


/* Places a marker in front of an actor: takes the node in *slot or allocates one from pool
   g_dynamicLightPool, turns the offset (0, 0, distance) into world space by the actor's facing through
   Gobjinst_TransformVectorByActorAim, adds the actor's position and stores it as short coordinates, the height raised by
   the actor's size scaled by g_playerOutOfBoundsAndMarkerHeightConstants[1], with scale g_playerOffsetMarkerScale and the node marked active. */






extern f32 g_playerOutOfBoundsAndMarkerHeightConstants[];

extern void *Gdynlight_AllocateLightNode(void *intrusiveList, void *radiusDescriptor);

#include "ENGINE/INSTANCE/GOBJINST_GETACTOROFFSETPOSITIONANDMODEL.H"

extern void Graphu64_AddVec3(CVector3 *, CVector3 *, CVector3 *);

extern f32 Gobjinst_GetActorHeight(void *);

/* Returns whether the entity registered under an id in g_weaponInfoByType has flag 1 (mode 0) or flag 2
   (mode 1) set in its word at 0x14; other modes give 0. The interval also holds the empty function
   Playerai_EmptyImpactSoundHook that follows. */


#include "COMMON/RESOURCELOADSTATE.H"

u8 Playerai_GetImpactSoundEnabled(s32 unused0, s32 soundId) {
    if (soundId == 730 && g_gameSettings.local != 0) {
        /* The enable byte of this sound lies 14 bytes past the local match flag. */
        return ((const u8 *)&g_gameSettings)[offsetof(Shared_Game, local) + 14];
    }
    return 1;
}

void Playerai_UpdateOffsetMarker(SharedPlayer *actor, CDLight **slot, void *kind, f32 distance) {
    CDLight *marker;
    CVector3 offset;
    CVector3 pos;

    marker = *slot;
    if (marker == 0) {
        marker = Gdynlight_AllocateLightNode(&g_world.resources.dynamicLightPool, kind);
#line 57
        if (marker == 0) {
            return;
        }
    }
    *slot = marker;
    offset.x = 0.0f;
    offset.y = 0.0f;
    offset.z = distance;
    Gobjinst_TransformVectorByActorAim(&pos, actor, offset);
    Graphu64_AddVec3(&pos, &pos, &actor->actor.position0);
    marker->m_bEnabled = 1;
    marker->x = (s16)pos.x;
    marker->y = (s16)(pos.y + Gobjinst_GetActorHeight(actor) * g_playerOutOfBoundsAndMarkerHeightConstants[1]);
    marker->z = (s16)pos.z;
    marker->m_ColorFade = g_playerOffsetMarkerScale;
}

void Playerai_ReleaseMarkerSlot(void *unused0, void **markerSlot) {
    void *lightHandle;

    lightHandle = *markerSlot;
    if (lightHandle != 0) {
        Gdynlight_ReleaseLight(&g_world.resources.dynamicLightPool, (CDLight *)lightHandle);
#line 80
        *markerSlot = 0;
    }
}

int Playerai_HasWeaponModeFlag(short id, int mode) {
    switch (mode) {
    case 0:
        if (!((u32)g_weaponInfoByType[id]->flags & 1u)) {
            break;
        }
        return 1;
    case 1:
        if ((u32)g_weaponInfoByType[id]->flags & 2u) {
            return 1;
        }
        break;
    default:
        break;
    }
    return 0;
}

void Playerai_EmptyImpactSoundHook(void) {
}
