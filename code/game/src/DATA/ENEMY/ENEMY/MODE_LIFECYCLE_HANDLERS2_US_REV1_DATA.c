

/* g_modeLifecycleHandlers2_us_rev1_ModeLifecycleHandlers2UsRev1Data.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/ragewars_mode_lifecycle_handlers_D35FC_us_rev1.c */
extern char g_setN64_ClearSessionPlayerPoolsEntry[];
extern char g_modeLifecycleHandlers1_us_rev1[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_modeLifecycleHandlers2_us_rev1, 4, 8)
".long g_setN64_ClearSessionPlayerPoolsEntry,g_modeLifecycleHandlers1_us_rev1\n"
N64C_ASM_DATA_END);
#else
#line 8
unsigned int g_modeLifecycleHandlers2_us_rev1[2] = {
    (unsigned int)g_setN64_ClearSessionPlayerPoolsEntry, (unsigned int)g_modeLifecycleHandlers1_us_rev1,
};
#endif
#line 11
#endif

/* g_modeLifecycleHandlers4_us_rev1_ModeLifecycleHandlers2UsRev1Data.CPP */
#if defined(VERSION_US_REV1)
extern char g_modeLifecycleHandlers3_us_rev1[];
/* ROM-grounded data: rodata/unresolved/800D29D8_unclaimed_D3604 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_modeLifecycleHandlers4_us_rev1, 4, 4)
".long g_modeLifecycleHandlers3_us_rev1\n"
N64C_ASM_DATA_END);
#else
#line 17
unsigned int g_modeLifecycleHandlers4_us_rev1[1] = {
    (unsigned int)g_modeLifecycleHandlers3_us_rev1,
};
#endif
#line 20

extern char g_setN64_DrawFullscreenBackdropEntry[];
extern char g_setN64_DrawSessionWithRoundTimeoutEntry[];
extern char g_setN64_ResetMode4EffectsEntry[];
extern char g_setN64_AdvanceToModeEightEntry[];
extern char g_setN64_DrawMode4BackdropEntry[];
extern char g_setN64_ResetMode5ItemsEntry[];
extern char g_setN64_HandleMode5InputEntry[];
extern char g_setN64_DrawMode5SessionEntry[];
extern char g_setN64_InitializeMode6Entry[];
extern char g_setN64_UpdateMode6Entry[];
extern char g_setN64_DrawMode6Entry[];
extern char g_setN64_SetMode7AudioStateEntry[];
extern char g_setN64_HandleMode7TransitionEntry[];
extern char g_setN64_InitializeMode8SceneEntry[];
extern char g_setN64_UpdateMode8Entry[];
extern char g_setN64_DrawMode8SessionEntry[];
extern char g_setN64_ResetMode9ItemsEntry[];
extern char g_setN64_HandleMode9InputEntry[];
extern char g_setN64_DrawMode9SessionEntry[];
extern char g_setN64_ResetMode11ItemsEntry[];
extern char g_setN64_HandleMode11InputEntry[];
extern char g_setN64_DrawMode11SessionEntry[];
extern char g_setN64_ResetMode10ItemsEntry[];
extern char g_setN64_HandleMode10InputEntry[];
extern char g_setN64_DrawMode10SessionEntry[];
extern char g_setN64_ResetMode12ItemsEntry[];
extern char g_setN64_HandleMode12InputEntry[];
extern char g_setN64_DrawMode12SessionEntry[];
extern char g_setN64_ResumeSelectedSessionEntry[];
extern char g_setN64_StartRoundEntry[];
extern char g_setN64_UpdateActiveSessionEntry[];
extern char g_setN64_InitializeMode15Revision1Entry[];
extern char g_setN64_UpdateMode15Revision1Entry[];
extern char g_setN64_DrawMode15Revision1Entry[];
extern char g_setN64_InitializeMode16CreditsEntry[];
extern char g_setN64_HandleMode16CreditsInputEntry[];
extern char g_setN64_DrawMode16CreditsEntry[];
extern char g_setN64_InitializeMode17CreditsEntry[];
extern char g_setN64_HandleMode17CreditsInputEntry[];
extern char g_setN64_DrawMode17CreditsEntry[];
extern char g_setN64_InitializeTransitionModeEntry[];
extern char g_setN64_EnterPendingSessionModeEntry[];
extern char g_setN64_DrawTransitionModeEntry[];
extern char g_setN64_InitializeMode18Entry[];
extern char g_setN64_UpdateMode18Entry[];
extern char g_setN64_DrawMode18Entry[];
extern char g_setN64_InitializeMode19Entry[];
extern char g_setN64_UpdateMode19Entry[];
extern char g_setN64_DrawMode19Entry[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_modeLifecycleHandlers5_us_rev1, 4, 204)
".long g_setN64_ResetMode4EffectsEntry,g_setN64_AdvanceToModeEightEntry,g_setN64_DrawMode4BackdropEntry,g_setN64_ResetMode5ItemsEntry,g_setN64_HandleMode5InputEntry,g_setN64_DrawMode5SessionEntry,g_setN64_InitializeMode6Entry,g_setN64_UpdateMode6Entry\n"
".long g_setN64_DrawMode6Entry,g_setN64_SetMode7AudioStateEntry,g_setN64_HandleMode7TransitionEntry,g_setN64_DrawFullscreenBackdropEntry,g_setN64_InitializeMode8SceneEntry,g_setN64_UpdateMode8Entry,g_setN64_DrawMode8SessionEntry,g_setN64_ResetMode9ItemsEntry\n"
".long g_setN64_HandleMode9InputEntry,g_setN64_DrawMode9SessionEntry,g_setN64_ResetMode10ItemsEntry,g_setN64_HandleMode10InputEntry,g_setN64_DrawMode10SessionEntry,g_setN64_ResetMode11ItemsEntry,g_setN64_HandleMode11InputEntry,g_setN64_DrawMode11SessionEntry\n"
".long g_setN64_ResetMode12ItemsEntry,g_setN64_HandleMode12InputEntry,g_setN64_DrawMode12SessionEntry,g_setN64_StartRoundEntry,g_setN64_UpdateActiveSessionEntry,g_setN64_DrawSessionWithRoundTimeoutEntry,g_setN64_ResumeSelectedSessionEntry,g_setN64_UpdateActiveSessionEntry\n"
".long g_setN64_DrawSessionWithRoundTimeoutEntry,g_setN64_InitializeMode15Revision1Entry,g_setN64_UpdateMode15Revision1Entry,g_setN64_DrawMode15Revision1Entry,g_setN64_InitializeMode16CreditsEntry,g_setN64_HandleMode16CreditsInputEntry,g_setN64_DrawMode16CreditsEntry,g_setN64_InitializeMode17CreditsEntry\n"
".long g_setN64_HandleMode17CreditsInputEntry,g_setN64_DrawMode17CreditsEntry,g_setN64_InitializeMode18Entry,g_setN64_UpdateMode18Entry,g_setN64_DrawMode18Entry,g_setN64_InitializeMode19Entry,g_setN64_UpdateMode19Entry,g_setN64_DrawMode19Entry\n"
".long g_setN64_InitializeTransitionModeEntry,g_setN64_EnterPendingSessionModeEntry,g_setN64_DrawTransitionModeEntry\n"
N64C_ASM_DATA_END);
#else
#line 70
unsigned int g_modeLifecycleHandlers5_us_rev1[51] = {
    (unsigned int)g_setN64_ResetMode4EffectsEntry, (unsigned int)g_setN64_AdvanceToModeEightEntry, (unsigned int)g_setN64_DrawMode4BackdropEntry, (unsigned int)g_setN64_ResetMode5ItemsEntry, (unsigned int)g_setN64_HandleMode5InputEntry, (unsigned int)g_setN64_DrawMode5SessionEntry, (unsigned int)g_setN64_InitializeMode6Entry, (unsigned int)g_setN64_UpdateMode6Entry,
    (unsigned int)g_setN64_DrawMode6Entry, (unsigned int)g_setN64_SetMode7AudioStateEntry, (unsigned int)g_setN64_HandleMode7TransitionEntry, (unsigned int)g_setN64_DrawFullscreenBackdropEntry, (unsigned int)g_setN64_InitializeMode8SceneEntry, (unsigned int)g_setN64_UpdateMode8Entry, (unsigned int)g_setN64_DrawMode8SessionEntry, (unsigned int)g_setN64_ResetMode9ItemsEntry,
    (unsigned int)g_setN64_HandleMode9InputEntry, (unsigned int)g_setN64_DrawMode9SessionEntry, (unsigned int)g_setN64_ResetMode10ItemsEntry, (unsigned int)g_setN64_HandleMode10InputEntry, (unsigned int)g_setN64_DrawMode10SessionEntry, (unsigned int)g_setN64_ResetMode11ItemsEntry, (unsigned int)g_setN64_HandleMode11InputEntry, (unsigned int)g_setN64_DrawMode11SessionEntry,
    (unsigned int)g_setN64_ResetMode12ItemsEntry, (unsigned int)g_setN64_HandleMode12InputEntry, (unsigned int)g_setN64_DrawMode12SessionEntry, (unsigned int)g_setN64_StartRoundEntry, (unsigned int)g_setN64_UpdateActiveSessionEntry, (unsigned int)g_setN64_DrawSessionWithRoundTimeoutEntry, (unsigned int)g_setN64_ResumeSelectedSessionEntry, (unsigned int)g_setN64_UpdateActiveSessionEntry,
    (unsigned int)g_setN64_DrawSessionWithRoundTimeoutEntry, (unsigned int)g_setN64_InitializeMode15Revision1Entry, (unsigned int)g_setN64_UpdateMode15Revision1Entry, (unsigned int)g_setN64_DrawMode15Revision1Entry, (unsigned int)g_setN64_InitializeMode16CreditsEntry, (unsigned int)g_setN64_HandleMode16CreditsInputEntry, (unsigned int)g_setN64_DrawMode16CreditsEntry, (unsigned int)g_setN64_InitializeMode17CreditsEntry,
    (unsigned int)g_setN64_HandleMode17CreditsInputEntry, (unsigned int)g_setN64_DrawMode17CreditsEntry, (unsigned int)g_setN64_InitializeMode18Entry, (unsigned int)g_setN64_UpdateMode18Entry, (unsigned int)g_setN64_DrawMode18Entry, (unsigned int)g_setN64_InitializeMode19Entry, (unsigned int)g_setN64_UpdateMode19Entry, (unsigned int)g_setN64_DrawMode19Entry,
    (unsigned int)g_setN64_InitializeTransitionModeEntry, (unsigned int)g_setN64_EnterPendingSessionModeEntry, (unsigned int)g_setN64_DrawTransitionModeEntry,
};
#endif
#line 79
#endif
