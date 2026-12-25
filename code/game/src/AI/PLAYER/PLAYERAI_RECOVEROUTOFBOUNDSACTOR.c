#include "COMMON/WORLD.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PLAYER_ACTION_AND_POSE_VIEWS.H"
#include "TYPES.H"
#include "RENDER/PLAYER_SPAWN_PLACEMENT.H"

extern void *InstHdr_FindActorModelEntry(void *);
extern s32 InstHdr_GetActorMotionState(void *levelActor);
extern f32 g_playerOutOfBoundsAndMarkerHeightConstants;











void Playerai_RecoverOutOfBoundsActor(SharedPlayer *player, LevelActor *actor) {
    void *actorModelEntryResult;

    actorModelEntryResult = ((void *)(InstHdr_FindActorModelEntry(actor)));
#line 27
    if ((actorModelEntryResult != 0) && ((u32)((Shared_Surface *)actorModelEntryResult)->flags & 0x4000u)) {
        actor->position1.y = 0;
    } else if (actor->position0.y < (g_world.resources.minimumCollisionY - g_playerOutOfBoundsAndMarkerHeightConstants)) {
        Player_PlacePlayerAtSpawnPoint(player, player->currentItem, 0, 0);
    }
    if (InstHdr_GetActorMotionState(actor) != 0) {
        player->previousTargetPosition = actor->position0;
    }
}
