#ifndef COMMON_ROUND_STATE_VARIANTS_H
#define COMMON_ROUND_STATE_VARIANTS_H
#include "TYPES.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
extern void TextLoad_ResetArtsendTextureState(void), Tengine_UpdateArtsendTexturePreview(void);
extern s32 g_roundExtraStateUsRev1;
extern f32 g_roundTransitionTimerUsRev1, g_roundTransitionTimerDe;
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
static inline s32 gameplayTransitionEnabled(u8 flag) { return flag; }
extern void *g_gameplayResetMessage, *g_pickupEffectClearedText;
static inline u8 *gameplayResetMessage(u8 language) { return ((u8 *)(g_gameplayResetMessage)); }
static inline u8 *gameplayReleaseMessage(u8 language) { return ((u8 *)(g_pickupEffectClearedText)); }
static inline void *gameplayMessageContext(s32 *context) { (void)context; return g_gameSession.players; }
#elif defined(VERSION_EU)
static inline s32 gameplayTransitionEnabled(u8 flag) { return 1; }
extern void *g_gameplayResetMessagesEu[], *g_pickupEffectClearedText[];
static inline u8 *gameplayResetMessage(u8 language) { return ((u8 *)(g_gameplayResetMessagesEu[language])); }
static inline u8 *gameplayReleaseMessage(u8 language) { return ((u8 *)(g_pickupEffectClearedText))[language]; }
static inline void *gameplayMessageContext(s32 *context) { return context; }
#elif defined(VERSION_EU_X)
static inline s32 gameplayTransitionEnabled(u8 flag) { return flag; }
extern void *g_gameplayResetMessagesEuX[], *g_pickupEffectClearedText[];
static inline u8 *gameplayResetMessage(u8 language) { return ((u8 *)(g_gameplayResetMessagesEuX[language])); }
static inline u8 *gameplayReleaseMessage(u8 language) { return ((u8 *)(g_pickupEffectClearedText))[language]; }
static inline void *gameplayMessageContext(s32 *context) { return context; }
#else
static inline s32 gameplayTransitionEnabled(u8 flag) { (void)flag; return 1; }
extern void *g_gameplayResetMessage, *g_pickupEffectClearedText;
static inline u8 *gameplayResetMessage(u8 language) { (void)language; return ((u8 *)(g_gameplayResetMessage)); }
static inline u8 *gameplayReleaseMessage(u8 language) { (void)language; return ((u8 *)(g_pickupEffectClearedText)); }
static inline void *gameplayMessageContext(s32 *context) { (void)context; return g_gameSession.players; }
#endif
#endif
