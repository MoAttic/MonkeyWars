#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_STATERECAT10_H
#define COMMON_STATERECAT10_H
#include "TYPES.H"
struct CShakeAxis_t;
typedef struct CShakeAxis_t CShakeAxis;



extern float g_weaponShakeInitialAngle;

extern float g_weaponShakeAngleRate;

extern float g_weaponActionFiveNegativeFeedbackLimit;

extern float g_weaponReleaseSpinTarget;


extern float g_weaponStateEightDelay;


struct CShakeAxis_t;
struct CShakeAxis_t {
    s32 mode;
    f32 value;
    f32 m_LastShake;
    f32 m_Amp;
    f32 m_Angle;
};

extern float g_weaponActionFiveClampedFeedback;


extern float g_weaponAlternateFireAnimationThreshold;


extern float g_weaponShakeActiveDecay;

extern float g_weaponActionFivePositiveFeedbackScale;


extern float g_weaponActionFiveSpinTargetScale;

extern float g_weaponActionFivePositiveOutputScale;

extern float g_weaponShakeIdleDecay;


extern float g_weaponActionFiveNegativeFeedbackScale;

#if defined(__has_include)
#endif
#endif
