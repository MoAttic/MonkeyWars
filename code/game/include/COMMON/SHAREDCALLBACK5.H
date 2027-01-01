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
#include "qcommon/com_seat.h"

extern float g_difficultyAimAmountScale;























struct Body;
struct Character;
struct Mode;
struct Model;
struct Profile;
struct Settings;
struct Shared_Body;
struct Shared_Model;
struct StateInfo;
struct TeamInfo;






extern float g_difficultyAimHeightOffset;

#line 97
extern f32 g_targetPitchDownAngle;
extern f32 g_targetPitchUpAngle;


#include "COMMON/AIPROFILE.H"
typedef struct AiBehaviourEntry { s32 id; PlayerBehaviorCallback *enter; PlayerBehaviorCallback *update;
    f32 speed;
    s32 mode;
    s32 reserved1C;
} AiBehaviourEntry;
#line 116
typedef struct AiBehaviourTable { struct AiBehaviourTable *next; s32 defaultAnimation; AiBehaviourEntry entries[15]; } AiBehaviourTable;
#line 117
struct NavigationStage {
    s32 to;
    s32 from;
    f32 distance;
};
/* The enemies a bot weighs at once, and the effect flag of a player no bot sees. */
/* A bot weighs the player of every other seat. */
enum { AI_CANDIDATE_SLOTS = COM_SEAT_MAX, PLAYER_FX_CLOAKED = 0x20 };
typedef struct AiController {
    void *player;
#line 119
    s32 current; /* 0x4 */
    s32 previous; /* 0x8 */
    s32 mode; /* 0xC */
    s32 fallback; /* 0x10 */
    s32 queue[4]; /* 0x14 */
    s32 routeGoal; /* 0x28 */
    CVector3 destination; /* 0x2C */
    s32 candidateCount; /* 0x38 */
    void *candidates[AI_CANDIDATE_SLOTS];
#line 129
    void *target;
#line 130
    void *routeObject;
#line 131
    s32 candidateAccepted[AI_CANDIDATE_SLOTS]; /* 0x6C */
    s32 candidateDistances[AI_CANDIDATE_SLOTS]; /* 0x94: weighted by Nav_EvaluateAttackTarget */
    s32 routeState; /* 0xBC */
    /* The directions of the stages are summed over the candidates, so there are as many. */
    struct NavigationStage stages[AI_CANDIDATE_SLOTS]; /* 0xC0 */
    CVector3 stageDirections[AI_CANDIDATE_SLOTS]; /* 0x138 */
    CVector3 home; /* 0x1B0 */
    s32 node1BC; /* 0x1BC: goal node, reset to 0xFFFF by the player route init */
    s32 word1C0; /* 0x1C0: set to -1 by the pickup goal reset */
    s32 word1C4; /* 0x1C4 */
    s32 value1C8; /* 0x1C8: cleared by the player route init */
    s32 wheelProbeFrame; /* 0x1CC: next wheel ray Wheel_AdvanceWheelProbe measures */
    f32 reach[8]; /* 0x1D0: free distance along each wheel ray (Wheel_MeasureWheelReach) */
    f32 clearance[8]; /* 0x1F0: ground found along each wheel ray (Wheel_MeasureWheelClearance) */
    f32 length; /* 0x210: wheel ray length */
    AiBehaviourTable *table;
#line 141
    AiBehaviourEntry *behaviour;
#line 142
    s32 state; /* 0x21C */
    s32 handlerIndex; /* 0x220 */
    s32 patrolRoute; /* 0x224: patrol route, -1 when none */
    s32 patrolRoutePosition; /* 0x228: position on the patrol route */
    s32 goal; /* 0x22C: the roaming goal node */
    s32 combat; /* 0x230: combat sub-state */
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
    s32 timer; /* 0x2D8: frames until the strafe pattern is re-rolled */
    s32 pattern; /* 0x2DC: strafe pattern */
    s32 distance2E0; /* 0x2E0: chase distance */
    s32 actionDelay; /* 0x2E4 */
    s32 actionDuration; /* 0x2E8 */
    s32 alternateCountdown; /* 0x2EC */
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
    float attackedSeconds; /* 0x324: how long a hit still counts */
    void *lastAttacker;
#line 172
    s32 previousPortalLink; /* 0x32C */
    /* The progress watch of AI/NAV/STALL.H. */
    CVector3 stallAnchor; /* where the bot was last seen to move */
    CVector3 stallEscapePoint; /* where a stalled bot steps to */
    s32 stallFrames; /* routed frames spent at the anchor */
    s32 stallEscapeFrames; /* frames left to step away */
    s32 stallAvoidFrames; /* frames left in which routes go round the stalled link */
    s32 stallWaitFrames; /* frames that its route held it in one place, as for a lift */
    s32 stallAttempts; /* times the bot stepped away without a calm spell between */
    s32 stalledFrom; /* the link the bot stalled on, from node to node */
    s32 stalledTo;
    s32 stalled; /* set from the stall until the bot moves, and it holds no jump until then */
    /* The watch that a crowd adds to it. */
    CVector3 lingerAnchor; /* the middle of the wide circle that a routed bot is in */
    CVector3 pressPlace; /* where the bot stood one think frame ago */
    s32 lingerFrames; /* routed frames spent in that circle */
    s32 pressFrames; /* frames of a fight in which the stick was held and the body stood */
    /* The step aside of AI/NAV/CROWD.H. */
    f32 askedLift; /* the stick its behavior asked for, before the step aside */
    f32 askedStrafe;
    s32 steppedAside; /* set while the stick holds a step aside */
    float swapSeconds; /* until the bot may put a loaded weapon away again (AI/NAV/SWAPRATE.H) */
    float thinkSeconds; /* time into the period between two decisions of the bot */
} AiController;

extern void OnScreen_SetFirstBarTarget(char *, s32);


extern void *Playerai_FindPlayerWithMarker(char *);
#if defined(__has_include)
#endif
#endif
