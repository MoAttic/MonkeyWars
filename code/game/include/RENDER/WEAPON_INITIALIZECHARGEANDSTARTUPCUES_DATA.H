#include "PORT/PTR_OPS.H"
#line 1
#ifndef RENDER_WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA_H
#define RENDER_WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA_H
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "COMMON/ITEMRECAT20V1.H"
struct PlayerWeaponTransitionParameterView {
    unsigned char padding_0[5840];
    s32 transitionParameter;
};
struct PlayerForceMarkerMatrixView {
    char pad0[0x160];
    MatrixF viewMatrix;
};
extern void Playerai_StopPrimaryAttachedSound(void *);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
