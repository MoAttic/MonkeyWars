#ifndef COMMON_ROUND_STATE_VARIANTS_H
#define COMMON_ROUND_STATE_VARIANTS_H
#include "TYPES.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
extern void TextLoad_ResetArtsendTextureState(void), Tengine_UpdateArtsendTexturePreview(void);
extern s32 g_roundExtraStateUsRev1;
extern f32 g_roundTransitionTimerUsRev1, g_roundTransitionTimerDe;
extern void InitFrontendMenus(void), Tsmos_InitializeEuropeanFrontend(void);
static inline void resetRoundExtra(void) {
#if defined(VERSION_US_REV1)
TextLoad_ResetArtsendTextureState();
#endif
}
static inline void clearRoundExtra(void) {
#if defined(VERSION_US_REV1)
g_roundExtraStateUsRev1 = 0;
#endif
}
static inline f32 roundTimerConstant(void) {
#if defined(VERSION_US_REV1)
return g_roundTransitionTimerUsRev1;
#else
return g_roundTransitionTimerDe;
#endif
}
/* Round transitions share the platform's player gate and localized messages. */
#if defined(VERSION_DE)
static inline void stopRoundPlatform(void) { InitFrontendMenus(); }
static inline s32 gameplayTransitionEnabled(u8 flag) { return flag; }
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_gameplayResetMessage, g_pickupEffectClearedText;
#else
#line 30
extern u8 *g_gameplayResetMessage, *g_pickupEffectClearedText;
#endif
#if __SIZEOF_POINTER__ > 4
static inline u8 *gameplayResetMessage(u8 language) { return GUEST_GET(g_gameplayResetMessage, u8 *); }
#else
#line 31
static inline u8 *gameplayResetMessage(u8 language) { return g_gameplayResetMessage; }
#endif
#if __SIZEOF_POINTER__ > 4
static inline u8 *gameplayReleaseMessage(u8 language) { return GUEST_GET(g_pickupEffectClearedText, u8 *); }
#else
#line 32
static inline u8 *gameplayReleaseMessage(u8 language) { return g_pickupEffectClearedText; }
#endif
static inline void *gameplayMessageContext(s32 *context) { return &g_frontendScreenStatus; }
#elif defined(VERSION_EU)
static inline void stopRoundPlatform(void) { Tsmos_InitializeEuropeanFrontend(); }
static inline s32 gameplayTransitionEnabled(u8 flag) { return 1; }
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_gameplayResetMessagesEu[], g_pickupEffectClearedText[];
#else
#line 37
extern u8 *g_gameplayResetMessagesEu[], *g_pickupEffectClearedText[];
#endif
#if __SIZEOF_POINTER__ > 4
static inline u8 *gameplayResetMessage(u8 language) { return GUEST_GET(g_gameplayResetMessagesEu[language], u8 *); }
#else
#line 38
static inline u8 *gameplayResetMessage(u8 language) { return g_gameplayResetMessagesEu[language]; }
#endif
#if __SIZEOF_POINTER__ > 4
static inline u8 *gameplayReleaseMessage(u8 language) { return GUEST_GET(g_pickupEffectClearedText, u8 *)[language]; }
#else
#line 39
static inline u8 *gameplayReleaseMessage(u8 language) { return g_pickupEffectClearedText[language]; }
#endif
static inline void *gameplayMessageContext(s32 *context) { return context; }
#elif defined(VERSION_EU_X)
static inline void stopRoundPlatform(void) { InitFrontendMenus(); }
static inline s32 gameplayTransitionEnabled(u8 flag) { return flag; }
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_gameplayResetMessagesEuX[], g_pickupEffectClearedText[];
#else
#line 44
extern u8 *g_gameplayResetMessagesEuX[], *g_pickupEffectClearedText[];
#endif
#if __SIZEOF_POINTER__ > 4
static inline u8 *gameplayResetMessage(u8 language) { return GUEST_GET(g_gameplayResetMessagesEuX[language], u8 *); }
#else
#line 45
static inline u8 *gameplayResetMessage(u8 language) { return g_gameplayResetMessagesEuX[language]; }
#endif
#if __SIZEOF_POINTER__ > 4
static inline u8 *gameplayReleaseMessage(u8 language) { return GUEST_GET(g_pickupEffectClearedText, u8 *)[language]; }
#else
#line 46
static inline u8 *gameplayReleaseMessage(u8 language) { return g_pickupEffectClearedText[language]; }
#endif
static inline void *gameplayMessageContext(s32 *context) { return context; }
#else
static inline void stopRoundPlatform(void) { InitFrontendMenus(); }
static inline s32 gameplayTransitionEnabled(u8 flag) { return 1; }
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_gameplayResetMessage, g_pickupEffectClearedText;
#else
#line 51
extern u8 *g_gameplayResetMessage, *g_pickupEffectClearedText;
#endif
#if __SIZEOF_POINTER__ > 4
static inline u8 *gameplayResetMessage(u8 language) { return GUEST_GET(g_gameplayResetMessage, u8 *); }
#else
#line 52
static inline u8 *gameplayResetMessage(u8 language) { return g_gameplayResetMessage; }
#endif
#if __SIZEOF_POINTER__ > 4
static inline u8 *gameplayReleaseMessage(u8 language) { return GUEST_GET(g_pickupEffectClearedText, u8 *); }
#else
#line 53
static inline u8 *gameplayReleaseMessage(u8 language) { return g_pickupEffectClearedText; }
#endif
static inline void *gameplayMessageContext(s32 *context) { return &g_frontendScreenStatus; }
#endif
#endif
