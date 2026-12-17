#include "PORT/STORAGE_VIEW.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "include_asm.h"
#include "COMMON/INTEGERSTATE1250.H"
#include "RENDER/WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "TYPES.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"



extern void Graphu64_GetMatrixTranslation(void *, void *);

extern unsigned char g_actorParticleEffectSystem[];
#define g_actorParticleEffectSystem STORAGE_VIEW(g_actorParticleEffectSystem, char)

extern void Particle_ReleaseOwnerEmitters(void *world, s32 owner);

void Player_SetPlayerResetPosition(void *actorObject, CVector3 *newResetPosition)
{
  Shared_ActorView *player = actorObject;
  void *positionRecord;
  player->resetPosition = *newResetPosition;
  positionRecord = actorObject;
  Player_SetPlayerState(positionRecord, positionRecord, 17);
}

extern void Player_BuildPlayerViewTransform(void *, MatrixF *);
void Player_TransformPointByViewOrOwnerMatrix(void *player, CVector3 *point) {
    CVector3 input;
    MatrixF matrix;
    CVector3 *input_ptr;
    MatrixF *matrix_ptr;

    PlayerForceMarkerOwnerView *object = player;
    PlayerForceMarkerMatrixView *owner;

    input = *point;
    input_ptr = &input;
#if __SIZEOF_POINTER__ > 4
    matrix_ptr = GUEST_GET(object->transformOwner, MatrixF *);
#else
#line 43
    matrix_ptr = object->transformOwner;
#endif
#line 44

    if (matrix_ptr != 0) {
        owner = (void *)matrix_ptr;
        matrix_ptr = &owner->viewMatrix;
    } else {
        Player_BuildPlayerViewTransform(player, &matrix);
        matrix_ptr = &matrix;
    }
    Graphu64_TransformPoint(matrix_ptr, input_ptr, point);
}

void Playerai_AddCappedEventCounter(void *player, s32 increment) {
    u16 wrappedSum;
    u16 cappedCounter;
    wrappedSum = (((struct PlayerForceMarkerCounterView *) ((s8 *) player))->eventCounter) + increment;
    cappedCounter = wrappedSum;
    (((struct PlayerForceMarkerCounterView *) ((s8 *) player))->eventCounter) = wrappedSum;
    if ((u32) (cappedCounter & 0xFFFF) >= 101U) {
        cappedCounter = 100;
    }
    (((struct PlayerForceMarkerCounterView *) ((s8 *) player))->eventCounter) = cappedCounter;
}

void Player_GetPlayerViewTranslation(void *player, f32 *origin) {
    MatrixF viewTransform;
    Player_BuildPlayerViewTransform(player, &viewTransform);
    Graphu64_GetMatrixTranslation((char *)&viewTransform, origin);
}

/** Report whether the word at offset 0x5E4 is zero. */
int Playerai_IsPlayerInactive(struct SharedPlayer *player) {
    return player->views5E4.view5E4_0.health == 0;
}

/** Return the word at offset 0x1210. */
int Playerai_IsAlternateFireHeld(struct SharedPlayer *object) {
    return object->views5E8.view1210_152.marker;
}

void Player_ReleasePlayerParticleEmitters(s32 actor) {
    Particle_ReleaseOwnerEmitters(&g_actorParticleEffectSystem, actor);
}

#if !(defined(VERSION_EU) || defined(VERSION_EU_X))
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/CHANNEL.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_forceMarkerRemovedText, g_forceMarkerAttractText, g_forceMarkerRepulseText;
#else
#line 90
extern u8 *g_forceMarkerRemovedText, *g_forceMarkerAttractText, *g_forceMarkerRepulseText;
#endif
extern void BuildDirectionMatrix(Matrix *, CVector3 *);
extern void Graphu64_ScaleVector(CVector3 *out, CVector3 *in, f32 scale);
extern void Graphu64_AddVec3(CVector3 *result, CVector3 *left, CVector3 *right);
extern void TranslateMatrix(void *, f32, f32, f32);
extern void SwapMatrixUpForward(Matrix *);
extern void Graphu64_ConvertMatrixToFixed(void *, void *);
/* Copy of Playerai_BuildForceMarkerTransform: orients the marker matrix along the aim normal, moves it to the marker origin
 * pushed 5.12 units off the surface and packs it into the player's marker transform. */
static inline void buildForceMarkerTransform(Shared_ActorView *player, s32 attract, CVector3 *normal) {
    Matrix matrix;
    CVector3 offset;
    BuildDirectionMatrix(&matrix, normal);
    Graphu64_ScaleVector(&offset, normal, 5.12f);
    Graphu64_AddVec3(&offset, &offset, &player->targetPosition);
    TranslateMatrix(&matrix, offset.x, offset.y, offset.z);
    SwapMatrixUpForward(&matrix);
    Graphu64_ConvertMatrixToFixed(&matrix, player->transform1600);
}
/* Toggles the player's attract/repulse marker while the aim ray hits something: a live marker is removed
 * ("ATTRACT REMOVED"); otherwise a new one is placed at the aim point for 150 frames, pulling when
 * attract is set ("ATTRACT MARKED") and pushing otherwise ("REPULSE MARKED"). */
void Playerai_ToggleForceMarker(Shared_ActorView *player, s32 attract) {
    void *screen;
    u8 *text;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(player->aimTarget)!= 0) {
#else
#line 115
    if (player->aimTarget != 0) {
#endif
#line 116
        if (player->marker.time > 0.0f) {
            player->marker.time = 0;
            SoundElement_PlayFlatSound(1400);
#if __SIZEOF_POINTER__ > 4
            screen = GUEST_GET(player->message, void *);
#else
#line 119
            screen = player->message;
#endif
#line 120
            if (screen == 0) return;
#if __SIZEOF_POINTER__ > 4
            text = GUEST_GET(g_forceMarkerRemovedText, u8 *);
#else
#line 121
            text = g_forceMarkerRemovedText;
#endif
        } else {
            player->targetPosition = player->aimPoint;
            player->attract = attract;
            player->marker.time = 150.0f;
            buildForceMarkerTransform(player, attract, &player->aimNormal);
            SoundElement_PlayFlatSound(1400);
#if __SIZEOF_POINTER__ > 4
            screen = GUEST_GET(player->message, void *);
#else
#line 128
            screen = player->message;
#endif
#line 129
            if (screen == 0) return;
#if __SIZEOF_POINTER__ > 4
            if (attract != 0) text = GUEST_GET(g_forceMarkerAttractText, u8 *);
#else
#line 130
            if (attract != 0) text = g_forceMarkerAttractText;
#endif
#if __SIZEOF_POINTER__ > 4
            else text = GUEST_GET(g_forceMarkerRepulseText, u8 *);
#else
#line 131
            else text = g_forceMarkerRepulseText;
#endif
        }
        Camera_PostScreenMessage((void *)&g_frontendScreenStatus, screen, text);
    }
}
#endif
