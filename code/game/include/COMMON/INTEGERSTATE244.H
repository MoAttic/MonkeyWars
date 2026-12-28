#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_INTEGERSTATE244_H
#define COMMON_INTEGERSTATE244_H
struct SharedPlayer;
#ifndef COMMON_INTEGERSTATE244_DECLARATIONS_H
#define COMMON_INTEGERSTATE244_DECLARATIONS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LIBSN_AND_RESIDENT_CALLBACKS.H"



extern void Playerai_NoopRoundEndViewAngles_de(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor);

extern void Playerai_SetRunEndFlag(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor);


extern void Player_AimPreviousPositionAtReset(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);

extern void Player_EmptyHandlerAfterResetStunAndReleaseHandles_de(void);


extern float g_playerLateralLeapVerticalSpeed;





extern float g_playerRunEndTransitionDelay;


extern void Playerai_NoopShortSequenceWaitFirst_de(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor);

extern float g_playerShortSequenceWaitLimit;

extern float g_playerFloatPoseMinimumDuration;






extern float g_playerMotionDamping;

extern float g_playerLateralLeapInitialVerticalSpeed;

extern float g_playerFloatForwardAnimationThreshold;

extern float g_playerLateralLeapDuration;






extern float g_playerLateralLeapNegativeInputSpeed;

extern void Player_ClearGlobalFlagBit(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor);


extern void Player_EmptyHandlerAfterAimPreviousPositionAtReset_de(struct SharedPlayer *sharedPlayer,
                                                                  struct LevelActor *bodyActor, f32 frameStep);


extern void Playerai_NoopRoundEndWaitSecond_de(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor);




extern float g_playerRunEndModelScale;


extern void Player_EmptyHandlerAfterResetStunFlags_de(struct SharedPlayer *sharedPlayer,
                                                      struct LevelActor *bodyActor, f32 frameStep);

extern void Playerai_NoopShortSequenceWaitSecond_de(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);



extern void Player_EmptyHandlerAfterStartMovingOnStickInput_de(struct SharedPlayer *sharedPlayer,
                                                               struct LevelActor *bodyActor);


extern float g_playerLateralLeapPositiveInputSpeed;



extern void Player_EmptyHandlerBeforeUpdateGroundMoveState_de(struct SharedPlayer *sharedPlayer,
                                                              struct LevelActor *bodyActor);

extern void Player_ResetStunFlags(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor);




extern void Player_EmptyHandlerBeforeAimPreviousPositionAtReset_de(struct SharedPlayer *sharedPlayer,
                                                                   struct LevelActor *bodyActor);



extern float g_playerFloatReverseAnimationThreshold;











extern float g_playerJumpInitialSpeedScale;

extern void Player_EmptyHandlerAfterResetObjectVelocity_de(struct SharedPlayer *sharedPlayer,
                                                           struct LevelActor *bodyActor, f32 frameStep);

extern void Playerai_NoopRoundEndWaitFirst_de(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor);

extern void Graphu64_EaseValueToward(f32 *value, f32 target, f32 rate, f32 frameStep);
extern void Player_UpdateLeapMotion(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);

extern void Player_UpdateRunEndPlayer(struct SharedPlayer *);
extern void Playerai_TryStartPlayerSequence(struct SharedPlayer *a, void *b, int c);

extern void Playerai_ApplyProjectileStatus(void *playerObject, void *projectileEvent);


#endif
#if defined(__has_include)
#endif
#endif
