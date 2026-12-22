#ifndef COMMON_PAKQUEUESTATE_H
#define COMMON_PAKQUEUESTATE_H
struct ControllerProfile;
#ifndef COMMON_PAKQUEUESTATE_TYPES_H
#define COMMON_PAKQUEUESTATE_TYPES_H
#include <stdatomic.h>
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"

/* Status and message queue for controller-pak operations. */

/* The controller read lock: true while a controller read or pak operation owns the pad state. */
extern atomic_bool g_controllerReadLock;

/* The four controller profiles, one per port. Pinned at an 8-mod-16 guest address,
 * so cap alignment to the 4-byte record alignment instead of the x86_64 16-byte array minimum. */
/* The combined input record of all four controllers (Control_ReadControllerStates). */
extern struct ControllerProfile g_combinedControllerProfile;




struct ControllerInputByteStateView;
typedef struct ControllerInputByteStateView ControllerInputByteStateView;



struct ControllerProfile;
extern void Control_RefreshControllerConnection(struct ControllerProfile *controllerProfile);

extern int Control_IsStartButtonSet(struct ControllerProfile *effect);




extern int Control_CountConnectedControllers(void);


extern void Control_ReleasePakLock(void);





extern int Control_IsButtonBSet(struct ControllerProfile *effect);

extern float g_controllerRumbleUpdateInterval;


struct ControllerInputByteStateView;
struct ControllerInputByteStateView {
    unsigned char padding_0[44];
    s8 taps;
    s8 age;
    s8 repeat;
    s8 held;
};

extern void Control_TrackControllerPakChanges(void);




extern void Control_PollControllerPaks(void);





extern int Control_IsButtonAPressed(struct ControllerProfile *controllerProfile);
extern void Control_ResetControllerPak(struct ControllerProfile *pakProfile);

extern int Control_IsControllerPakPresent(int controllerPort);


extern void Control_CommitControllerInputs(void);

#include "COMMON/VECTOR3.H"
extern f32 Rumble_GetSpatialEffectLevel(void *effectPool, CVector3 position);
#line 147

extern void Control_ReadControllerStates(void);
extern void Control_CommitProfileInput(void *controllerProfile);

extern s32 Control_IsAnyControllerPakEnabled(void);

#endif
#if defined(__has_include)
#endif
#endif
