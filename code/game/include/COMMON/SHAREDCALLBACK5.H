#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_SHAREDCALLBACK5_H
#define COMMON_SHAREDCALLBACK5_H
#include <stddef.h>
#include "TYPES.H"
#include "COMMON/BRAIN.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"

extern float g_difficultyAimAmountScale;














struct PlayerAimBrainView;
typedef struct PlayerAimBrainView PlayerAimBrainView;

struct PlayerAimBrainView;
struct PlayerAimBrainView {
    void *player;
#line 41
    char pad4[0x244];
    f32 speed[4];
};









struct Body;
struct Character;
struct Controller;
struct Controls;
struct Ctrl;
struct Mode;
struct Model;
struct Mount;
struct Profile;
struct PlayerProfileStatusView;
struct Rider;
struct Settings;
struct Shared_Body;
struct Shared_Hud;
struct Shared_Model;
struct Shared_Profile;
struct Shared_StateInfo;
struct Shared_Voice;
struct StateInfo;
struct TeamInfo;






extern float g_difficultyAimHeightOffset;

typedef struct PitchProfile { char pad00[0x8F]; u8 scaled; } PitchProfile;
typedef struct PitchModel { char pad00[0x12C]; f32 height; } PitchModel;
#line 97
extern f32 g_targetPitchDownAngle;
extern f32 g_targetPitchUpAngle;


#include "COMMON/AIPROFILE.H"
typedef struct AiTarget {
    u8 pad0[0x8];
    CVector3 position; /* 0x8 */
    u8 pad14[0xEC];
    u32 flags; /* 0x100: 0x300000 = may be targeted */
    u8 pad104[0xD4];
    void *player;
#line 114
} AiTarget;
typedef struct AiBehaviourEntry { s32 id; void *enter; void *update;
    u32 reserved[2];
    f32 speed;
    s32 mode;
    s32 reserved1C;
} AiBehaviourEntry;
#line 116
typedef struct AiBehaviourTable { void *next; u8 reserved[0xC]; s32 defaultAnimation; u8 pad14[0xC]; AiBehaviourEntry entries[15]; } AiBehaviourTable;
#line 117
typedef struct AiController {
    void *player;
#line 119
    s32 current; /* 0x4 */
    s32 previous; /* 0x8 */
    s32 mode; /* 0xC */
    s32 fallback; /* 0x10 */
    s32 queue[4]; /* 0x14 */
    u8 pad24[4];
    s32 routeGoal; /* 0x28 */
    CVector3 destination; /* 0x2C */
    s32 candidateCount; /* 0x38 */
    void *candidates[10];
#line 129
    void *target;
#line 130
    void *routeObject;
#line 131
    s32 candidateAccepted[10]; /* 0x6C */
    s32 candidateDistances[10]; /* 0x94: weighted by Nav_EvaluateAttackTarget */
    s32 routeState; /* 0xBC */
    u8 padC0[0xF0];
    CVector3 home; /* 0x1B0 */
    union {
        u8 pad1BC[0x10]; /* the same bytes for the readers Stage 5B converts */
        struct {
            s32 node1BC; /* 0x1BC: goal node, reset to 0xFFFF by the player route init */
            s32 word1C0; /* 0x1C0: set to -1 by the pickup goal reset */
            u8 reserved1C4[4];
            s32 value1C8; /* 0x1C8: cleared by the player route init */
        };
    };
    s32 wheelProbeFrame; /* 0x1CC: next wheel ray Wheel_AdvanceWheelProbe measures */
    f32 reach[8]; /* 0x1D0: free distance along each wheel ray (Wheel_MeasureWheelReach) */
    f32 clearance[8]; /* 0x1F0: ground found along each wheel ray (Wheel_MeasureWheelClearance) */
    f32 length; /* 0x210: wheel ray length */
    void *table;
#line 141
    void *behaviour;
#line 142
    s32 state; /* 0x21C */
    s32 handlerIndex; /* 0x220 */
    s32 patrolRoute; /* 0x224: patrol route, -1 when none */
    s32 patrolRoutePosition; /* 0x228: position on the patrol route */
    s32 goal; /* 0x22C: the roaming goal node */
    s32 combat; /* 0x230: combat sub-state */
    u8 pad234[4];
    s32 arrived;
    s32 fireRequested; /* 0x23C */
    s32 actionFlagFrames; /* 0x240 */
    f32 aim; /* 0x244 */
    union {
        f32 speed[4];
        struct { f32 initialPitch, previousPitch, pitchDelta, previousPitchDelta; };
    }; /* 0x248 */
    CVector3 targetPosition; /* 0x258 */
    f32 distance; /* 0x264 */
    s32 trajectoryInitialized;
    s32 trajectoryMode;
    s32 trajectoryPending;
    s32 trajectoryComplete;
    f32 targetPitch;
    f32 upperPitchBound;
    f32 lowerPitchBound;
    s32 pitchSearchStep;
    s32 wheelProbeReady; /* 0x288: the wheel probe finished its rays */
    void *preferred; /* 0x28C */
#line 153
    u8 pad290[0x48];
    s32 timer; /* 0x2D8: frames until the strafe pattern is re-rolled */
    s32 pattern; /* 0x2DC: strafe pattern */
    s32 distance2E0; /* 0x2E0: chase distance */
    s32 actionDelay; /* 0x2E4 */
    s32 actionDuration; /* 0x2E8 */
    s32 alternateCountdown; /* 0x2EC */
    u8 pad2F0[0x4];
    s32 behaviorStateWordA; /* 0x2F4 */
    s32 behaviorStateWordB; /* 0x2F8 */
    s32 behaviorResetFlag; /* 0x2FC */
    s32 routeComplete; /* 0x300 */
    s32 airPitchNode; /* 0x304 */
    s32 jumpLinkActive; /* 0x308 */
    s32 kindFourLinkActive; /* 0x30C */
    s32 holdMovement; /* 0x310 */
    s32 linkTraversalPhase; /* 0x314 */
    s32 frames; /* 0x318: frames spent in the behavior */
    s32 visible; /* 0x31C: the target was in sight at the last check */
    s32 jumpTimer; /* 0x320: frames until the next jump */
    s32 attackedTimer; /* 0x324: set to 500 when hit, counts down */
    void *lastAttacker;
#line 172
    s32 previousPortalLink; /* 0x32C */
} AiController;
#if defined(__i386__)
_Static_assert(offsetof(AiController, node1BC) == 0x1BC, "ai controller layout");
_Static_assert(offsetof(AiController, value1C8) == 0x1C8, "ai controller layout");
_Static_assert(offsetof(AiController, wheelProbeFrame) == 0x1CC, "ai controller layout");
_Static_assert(offsetof(AiController, patrolRoute) == 0x224, "ai controller layout");
_Static_assert(offsetof(AiController, patrolRoutePosition) == 0x228, "ai controller layout");
_Static_assert(offsetof(AiController, wheelProbeReady) == 0x288, "ai controller layout");
_Static_assert(offsetof(AiController, preferred) == 0x28C, "ai controller layout");
_Static_assert(offsetof(AiController, timer) == 0x2D8, "ai controller layout");
_Static_assert(offsetof(AiController, alternateCountdown) == 0x2EC, "ai controller layout");
_Static_assert(offsetof(AiController, previousPortalLink) == 0x32C, "ai controller layout");
_Static_assert(sizeof(AiController) == 0x330, "ai controller layout");
#endif

extern void OnScreen_SetFirstBarTarget(char *, s32);


extern void *Playerai_FindPlayerWithMarker(char *);
#if defined(__has_include)
#endif
#endif
