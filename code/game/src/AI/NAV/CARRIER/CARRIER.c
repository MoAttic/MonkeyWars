#include "include_asm.h"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SELF.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "AI/SOURCE.H"
#include "TYPES.H"
#include "AI/NAV/CARRIER.H"
#include "COMMON/GAME_SESSION.H"

void Nav_InitCarrierRoute(struct SharedPlayer *sharedPlayer) {
    LevelActor *actor = (LevelActor *)sharedPlayer;
    AiController *controller;
    controller = ((SharedPlayer *)(actor->behavior.animation))->aiController;
#line 13
    controller->handlerIndex = 0;
    Scaled_ResetBehaviorState(controller);
    controller->behaviorResetFlag = 0;
}

extern s32 Scaled_SetBehaviourState(void *, s32);
extern void Nav_RunBehaviorHandler(void *);
extern f32 Scaled_DistanceToNode(s32 *, s32);
extern void Nav_SteerAlongRoute(void *);
extern void Nav_UpdateTargetSteering(s32 *);






void Nav_FollowMarkerCarrierRoute(struct SharedPlayer *sharedPlayer) {
    LevelActor *actor = (LevelActor *)sharedPlayer;
    AiController *controller;
    void *v0;

    controller = ((SharedPlayer *)(actor->behavior.animation))->aiController;
#line 35
    v0 = Playerai_FindPlayerWithMarker(&g_gameSession.menu[0]);
    if (v0 == 0 || v0 != ((void *)(controller->player))) {
#line 37
        Scaled_SetBehaviourState(controller, 2);
        return;
    }
    controller = ((SharedPlayer *)(actor->behavior.animation))->aiController;
#line 41
    Nav_RunBehaviorHandler(controller);
    Scaled_DistanceToNode(controller, controller->mode);
    Nav_SteerAlongRoute(controller);
    Nav_UpdateTargetSteering(controller);
}

#if defined(VERSION_EU_X)
unsigned int func_80212D78_eu_x_padding_13978[2] = {
    0xAFAA0030, 0x0C0939C6,
};
#endif

#if defined(VERSION_EU)
unsigned int func_80212D78_eu_padding_13978[2] = {
    0x00448021, 0x12000017,
};
#endif

#if defined(VERSION_DE)
unsigned int func_80212D58_de_padding_13958[2] = {
    0x26520001, 0x2610FFFF,
};
#endif
