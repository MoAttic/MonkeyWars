

/* g_modeLifecycleHandlers2_us_rev1_ModeLifecycleHandlers2UsRev1Data.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/ragewars_mode_lifecycle_handlers_D35FC_us_rev1.c */
extern char g_ClearSessionPlayerPoolsEntry[];
extern char g_modeLifecycleHandlers1_us_rev1[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_modeLifecycleHandlers2_us_rev1, 4, 8)
".long g_ClearSessionPlayerPoolsEntry,g_modeLifecycleHandlers1_us_rev1\n"
N64C_ASM_DATA_END);
#else
#line 8
unsigned int g_modeLifecycleHandlers2_us_rev1[2] = {
    (unsigned int)g_ClearSessionPlayerPoolsEntry, (unsigned int)g_modeLifecycleHandlers1_us_rev1,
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

extern char g_DrawFullscreenBackdropEntry[];
extern char g_DrawSessionWithRoundTimeoutEntry[];
extern char g_ResetMode4EffectsEntry[];
extern char g_AdvanceToModeEightEntry[];
extern char g_DrawMode4BackdropEntry[];
extern char g_ResetMode5ItemsEntry[];
extern char g_HandleMode5InputEntry[];
extern char g_DrawMode5SessionEntry[];
extern char g_InitializeMode6Entry[];
extern char g_UpdateMode6Entry[];
extern char g_DrawMode6Entry[];
extern char g_SetMode7AudioStateEntry[];
extern char g_HandleMode7TransitionEntry[];
extern char g_InitializeMode8SceneEntry[];
extern char g_UpdateMode8Entry[];
extern char g_DrawMode8SessionEntry[];
extern char g_ResetMode9ItemsEntry[];
extern char g_HandleMode9InputEntry[];
extern char g_DrawMode9SessionEntry[];
extern char g_ResetMode11ItemsEntry[];
extern char g_HandleMode11InputEntry[];
extern char g_DrawMode11SessionEntry[];
extern char g_ResetMode10ItemsEntry[];
extern char g_HandleMode10InputEntry[];
extern char g_DrawMode10SessionEntry[];
extern char g_ResetMode12ItemsEntry[];
extern char g_HandleMode12InputEntry[];
extern char g_DrawMode12SessionEntry[];
extern char g_ResumeSelectedSessionEntry[];
extern char g_StartRoundEntry[];
extern char g_UpdateActiveSessionEntry[];
extern char g_InitializeMode15Revision1Entry[];
extern char g_UpdateMode15Revision1Entry[];
extern char g_DrawMode15Revision1Entry[];
extern char g_InitializeMode16CreditsEntry[];
extern char g_HandleMode16CreditsInputEntry[];
extern char g_DrawMode16CreditsEntry[];
extern char g_InitializeMode17CreditsEntry[];
extern char g_HandleMode17CreditsInputEntry[];
extern char g_DrawMode17CreditsEntry[];
extern char g_InitializeTransitionModeEntry[];
extern char g_EnterPendingSessionModeEntry[];
extern char g_DrawTransitionModeEntry[];
extern char g_InitializeMode18Entry[];
extern char g_UpdateMode18Entry[];
extern char g_DrawMode18Entry[];
extern char g_InitializeMode19Entry[];
extern char g_UpdateMode19Entry[];
extern char g_DrawMode19Entry[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_modeLifecycleHandlers5_us_rev1, 4, 204)
".long g_ResetMode4EffectsEntry,g_AdvanceToModeEightEntry,g_DrawMode4BackdropEntry,g_ResetMode5ItemsEntry,g_HandleMode5InputEntry,g_DrawMode5SessionEntry,g_InitializeMode6Entry,g_UpdateMode6Entry\n"
".long g_DrawMode6Entry,g_SetMode7AudioStateEntry,g_HandleMode7TransitionEntry,g_DrawFullscreenBackdropEntry,g_InitializeMode8SceneEntry,g_UpdateMode8Entry,g_DrawMode8SessionEntry,g_ResetMode9ItemsEntry\n"
".long g_HandleMode9InputEntry,g_DrawMode9SessionEntry,g_ResetMode10ItemsEntry,g_HandleMode10InputEntry,g_DrawMode10SessionEntry,g_ResetMode11ItemsEntry,g_HandleMode11InputEntry,g_DrawMode11SessionEntry\n"
".long g_ResetMode12ItemsEntry,g_HandleMode12InputEntry,g_DrawMode12SessionEntry,g_StartRoundEntry,g_UpdateActiveSessionEntry,g_DrawSessionWithRoundTimeoutEntry,g_ResumeSelectedSessionEntry,g_UpdateActiveSessionEntry\n"
".long g_DrawSessionWithRoundTimeoutEntry,g_InitializeMode15Revision1Entry,g_UpdateMode15Revision1Entry,g_DrawMode15Revision1Entry,g_InitializeMode16CreditsEntry,g_HandleMode16CreditsInputEntry,g_DrawMode16CreditsEntry,g_InitializeMode17CreditsEntry\n"
".long g_HandleMode17CreditsInputEntry,g_DrawMode17CreditsEntry,g_InitializeMode18Entry,g_UpdateMode18Entry,g_DrawMode18Entry,g_InitializeMode19Entry,g_UpdateMode19Entry,g_DrawMode19Entry\n"
".long g_InitializeTransitionModeEntry,g_EnterPendingSessionModeEntry,g_DrawTransitionModeEntry\n"
N64C_ASM_DATA_END);
#else
#line 70
unsigned int g_modeLifecycleHandlers5_us_rev1[51] = {
    (unsigned int)g_ResetMode4EffectsEntry, (unsigned int)g_AdvanceToModeEightEntry, (unsigned int)g_DrawMode4BackdropEntry, (unsigned int)g_ResetMode5ItemsEntry, (unsigned int)g_HandleMode5InputEntry, (unsigned int)g_DrawMode5SessionEntry, (unsigned int)g_InitializeMode6Entry, (unsigned int)g_UpdateMode6Entry,
    (unsigned int)g_DrawMode6Entry, (unsigned int)g_SetMode7AudioStateEntry, (unsigned int)g_HandleMode7TransitionEntry, (unsigned int)g_DrawFullscreenBackdropEntry, (unsigned int)g_InitializeMode8SceneEntry, (unsigned int)g_UpdateMode8Entry, (unsigned int)g_DrawMode8SessionEntry, (unsigned int)g_ResetMode9ItemsEntry,
    (unsigned int)g_HandleMode9InputEntry, (unsigned int)g_DrawMode9SessionEntry, (unsigned int)g_ResetMode10ItemsEntry, (unsigned int)g_HandleMode10InputEntry, (unsigned int)g_DrawMode10SessionEntry, (unsigned int)g_ResetMode11ItemsEntry, (unsigned int)g_HandleMode11InputEntry, (unsigned int)g_DrawMode11SessionEntry,
    (unsigned int)g_ResetMode12ItemsEntry, (unsigned int)g_HandleMode12InputEntry, (unsigned int)g_DrawMode12SessionEntry, (unsigned int)g_StartRoundEntry, (unsigned int)g_UpdateActiveSessionEntry, (unsigned int)g_DrawSessionWithRoundTimeoutEntry, (unsigned int)g_ResumeSelectedSessionEntry, (unsigned int)g_UpdateActiveSessionEntry,
    (unsigned int)g_DrawSessionWithRoundTimeoutEntry, (unsigned int)g_InitializeMode15Revision1Entry, (unsigned int)g_UpdateMode15Revision1Entry, (unsigned int)g_DrawMode15Revision1Entry, (unsigned int)g_InitializeMode16CreditsEntry, (unsigned int)g_HandleMode16CreditsInputEntry, (unsigned int)g_DrawMode16CreditsEntry, (unsigned int)g_InitializeMode17CreditsEntry,
    (unsigned int)g_HandleMode17CreditsInputEntry, (unsigned int)g_DrawMode17CreditsEntry, (unsigned int)g_InitializeMode18Entry, (unsigned int)g_UpdateMode18Entry, (unsigned int)g_DrawMode18Entry, (unsigned int)g_InitializeMode19Entry, (unsigned int)g_UpdateMode19Entry, (unsigned int)g_DrawMode19Entry,
    (unsigned int)g_InitializeTransitionModeEntry, (unsigned int)g_EnterPendingSessionModeEntry, (unsigned int)g_DrawTransitionModeEntry,
};
#endif
#line 79
#endif
