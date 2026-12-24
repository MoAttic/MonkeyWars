#include "COLLIDE/COLLIDE.H"
#include "COMMON/COLLISION_PROFILES.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"

extern CCollisionInfo2_t g_primaryCollisionContext, g_secondaryCollisionContext;
extern CCollisionInfo2_t g_globalGameplayFlags, g_effectRenderDefaults;
extern CCollisionInfo2_t g_particleCollisionProbeResult, g_defaultProbeMotionSettings;
extern CCollisionInfo2_t g_playerCollisionProbe, g_supportingPlatformCollisionQuery;
extern CCollisionInfo2_t g_portalDefaultCollisionQuery, g_portalModeCollisionQuery;
extern CCollisionInfo2_t g_portalNoModelFlagCollisionQuery, g_portalAlternateCollisionQuery;
extern CCollisionInfo2_t g_collisionSurfaceExcludedFromTrace, g_collisionNoDetachSettingsSecond;
extern CCollisionInfo2_t g_defaultActorCollisionInfo;

CCollisionInfo2_t g_collisionProfiles[COLLISION_PROFILE_COUNT];

/* One row per collision record, ended by an empty row. CCollision_Initialize fills the records from it. */
CCollisionSetup_t g_collisionSetupTable[] = {
    {&g_collisionProfiles[COLLISION_PROFILE_GROUND], 3954473, 5, 2, 2, -2303.99976f, 0.0f, 0.699999988f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_SWIM], 3953963, 5, 2, 2, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_JUMP], 3953961, 2, 2, 2, -2100.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], 3954473, 5, 2, 2, -2303.99976f, 0.0f, 0.699999988f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_SEQUENCE_WITHOUT_GRAVITY], 3954473, 5, 2, 2, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_FLOATING], 3956009, 5, 2, 2, -69.1199951f, 0.0f, 0.0f, 0.0f, 0.0799999982f},
    {&g_collisionProfiles[COLLISION_PROFILE_FLOAT_POSE], 3953961, 5, 2, 2, 0.0f, 0.0f, 0.899999976f, 0.0f, 0.0f},
    {&g_globalGameplayFlags, 2905897, 5, 2, 2, -2303.99976f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_WEAPON_LOCKED], 3954473, 5, 2, 2, -2303.99976f, 0.0f, 0.699999988f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_UNREAD_TWO], 3953417, 5, 6, 2, -2303.99976f, 0.300000012f, 0.699999988f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_UNREAD_SIX], 3954473, 0, 0, 2, -2303.99976f, 0.0f, 0.699999988f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_UNREAD_FOUR], 3953416, 5, 3, 2, -2303.99976f, 0.300000012f, 0.0f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_UNREAD_ONE], 3953416, 5, 3, 2, -2303.99976f, 0.300000012f, 0.699999988f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_UNREAD_SEVEN], 3952904, 5, 2, 2, 0.0f, 0.300000012f, 0.0f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_UNREAD_FIVE], 3952905, 5, 2, 2, 0.0f, 0.300000012f, 0.699999988f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_UNREAD_THREE], 3953417, 5, 6, 2, -2303.99976f, 0.300000012f, 0.699999988f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_UNREAD_EIGHT], 3952904, 5, 2, 2, 0.0f, 0.300000012f, 0.699999988f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_UNREAD_NINE], 3424520, 0, 3, 3, -1235.48157f, 0.5f, 0.25f, 0.0f, 0.25f},
    {&g_effectRenderDefaults, 1114376, 1, 3, 3, -4941.92627f, 0.708333373f, 0.100000001f, 0.0f, 0.0f},
    {&g_secondaryCollisionContext, 3429129, 0, 3, 3, -1535.99988f, 0.600000024f, 1.0f, 0.0f, 0.0f},
    {&g_primaryCollisionContext, 3166473, 0, 3, 3, 0.0f, 0.600000024f, 1.0f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_FLY], 16, 0, 0, 0, 0.0f, 0.300000012f, 0.699999988f, 0.0f, 0.0f},
    {&g_portalAlternateCollisionQuery, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&g_portalNoModelFlagCollisionQuery, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&g_portalModeCollisionQuery, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&g_portalDefaultCollisionQuery, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&g_particleCollisionProbeResult, 114688, 1, 1, 1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&g_playerCollisionProbe, 2114568, 1, 1, 1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&g_defaultProbeMotionSettings, 114688, 1, 1, 1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&g_collisionNoDetachSettingsSecond, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&g_collisionSurfaceExcludedFromTrace, 0, 0, 2, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_TRIGGERED_MOTION], 3413256, 2, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&g_defaultActorCollisionInfo, 1316104, 2, 2, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&g_collisionProfiles[COLLISION_PROFILE_TURRET], 1053960, 1, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&g_supportingPlatformCollisionQuery, 1070377, 5, 1, 1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {0},
};
