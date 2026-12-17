#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SELF.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "AI/SOURCE.H"
#include "TYPES.H"
#include "AI/NAV/CARRIER.H"

void Nav_InitCarrierRoute(AiTarget *aiTarget) {
    AiController *controller;
#if __SIZEOF_POINTER__ > 4
    controller = GUEST_GET(GUEST_GET(aiTarget->player, Player *)->controller, AiController *);
#else
#line 12
    controller = aiTarget->player->controller;
#endif
#line 13
    ((CloseAttackBrain *)controller)->state = 0;
    Scaled_ResetBehaviorState(controller);
    controller->behaviorResetFlag = 0;
}

extern s32 Scaled_SetBehaviourState(void *, s32);
extern void Nav_RunBehaviorHandler(void *);
extern f32 Scaled_DistanceToNode(s32 *, s32);
extern void Nav_SteerAlongRoute(void *);
extern void Nav_UpdateTargetSteering(s32 *);
#undef g_playerViewRenderContext
extern unsigned char g_playerViewRenderContext[];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, char)






void Nav_FollowMarkerCarrierRoute(AiTarget *aiTarget) {
    AiController *controller;
    void *v0;

#if __SIZEOF_POINTER__ > 4
    controller = GUEST_GET(GUEST_GET(aiTarget->player, Player *)->controller, AiController *);
#else
#line 34
    controller = aiTarget->player->controller;
#endif
#line 35
    v0 = Playerai_FindPlayerWithMarker(&g_playerViewRenderContext);
#if __SIZEOF_POINTER__ > 4
    if (v0 == 0 || v0 != GUEST_GET(controller->player, void *)) {
#else
#line 36
    if (v0 == 0 || v0 != (void *)controller->player) {
#endif
#line 37
        Scaled_SetBehaviourState(controller, 2);
        return;
    }
#if __SIZEOF_POINTER__ > 4
    controller = GUEST_GET(GUEST_GET(aiTarget->player, Player *)->controller, AiController *);
#else
#line 40
    controller = aiTarget->player->controller;
#endif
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
