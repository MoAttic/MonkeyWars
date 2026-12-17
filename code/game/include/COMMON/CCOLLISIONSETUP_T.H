#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_CCOLLISIONSETUP_T_H
#define COMMON_CCOLLISIONSETUP_T_H
#include "TYPES.H"
#include "COMMON/CCOLLISIONINFO2_T.H"

/* One row of a collision setup table (SN debug type CCollisionSetup_t, 40 bytes): the
 * collision info it fills and the values copied into it; the behaviours are ints here
 * and bytes in CCollisionInfo2_t. A row whose m_pCollInfo is 0 ends the table. */
typedef struct CCollisionSetup_t {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr m_pCollInfo;
#else
#line 10
    struct CCollisionInfo2_t *m_pCollInfo;
#endif
#line 11
    u32 m_dwFlags;
    int m_InstanceBehavior;
    int m_WallBehavior;
    int m_GroundBehavior;
    float m_GravityAcceleration;
    float m_BounceReturnEnergy;
    float m_GroundFriction;
    float m_AirFriction;
    float m_WaterFriction;
} CCollisionSetup_t;

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_CCOLLISIONSETUP_T_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_CCOLLISIONSETUP_T_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
