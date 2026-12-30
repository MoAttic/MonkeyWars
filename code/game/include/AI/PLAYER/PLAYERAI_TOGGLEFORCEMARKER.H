#ifndef AI_PLAYER_PLAYERAI_TOGGLEFORCEMARKER_H
#define AI_PLAYER_PLAYERAI_TOGGLEFORCEMARKER_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"

struct SharedPlayer;

void Player_GetPlayerViewTranslation(void *player, f32 *origin);
void Player_SetPlayerResetPosition(void *actorObject, CVector3 *newResetPosition);
void Player_TransformPointByViewOrOwnerMatrix(void *player, CVector3 *point);
int Playerai_IsAlternateFireHeld(struct SharedPlayer *object);
int Playerai_IsPlayerInactive(struct SharedPlayer *player);
#include "COMMON/SHAREDPLAYER.H"
void Player_ReleasePlayerParticleEmitters(void *actor);
void Playerai_AddCappedEventCounter(void *player, s32 increment);
void Playerai_ToggleForceMarker(SharedPlayer *player, s32 attract);
#endif
