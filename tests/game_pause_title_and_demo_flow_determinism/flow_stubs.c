/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The units the game flow calls that no case observes, and the data it reads that no case writes.
 * This unit includes no game header: a stand in that takes no argument and returns nothing is
 * enough for a direct call. The tuning values are the ones of code/game/src/DATA/NATIVE.
 */
#include <stddef.h>
#include <stdint.h>

#define QUIET(name)                                                                                \
    void name(void);                                                                               \
    void name(void) {}
#define ZERO(name)                                                                                 \
    intptr_t name(void);                                                                           \
    intptr_t name(void) {                                                                          \
        return 0;                                                                                  \
    }

QUIET(Achieve_SelectPostResultScreen)
QUIET(Achieve_UpdateUnlockTiers)
QUIET(CCinema_ResetSequenceContext)
QUIET(CCinema_UpdateSequence)
QUIET(CCollision_Initialize)
QUIET(CL_QuickMatch_LogPlayer)
QUIET(CL_QuickMatch_NoteHumans)
QUIET(CL_QuickMatch_SetCharacterData)
QUIET(CL_QuickMatch_SetPackFighters)
QUIET(Cache_InitializeResourceCache)
QUIET(Cache_RunCompactionPasses)
QUIET(Cache_SelectResourceSlot)
QUIET(Cache_SendCompletionMessage)
QUIET(Cache_SetResourceActivityState)
QUIET(Camera_UpdateViewportLayoutAndBounds)
QUIET(Capture_FrameBuilt)
bool G_DeathStageStep(void);
bool G_DeathStageStep(void) { return false; }
int Capture_StillDue(void);
int Capture_StillDue(void) { return 0; }
/* The step a player command is stamped with. No case reads it, and no case seeds the random streams. */
uint64_t Com_RngSharedStep(void);
uint64_t Com_RngSharedStep(void) { return 0; }
size_t R_LevelLightWallsLeft(size_t *all);
size_t R_LevelLightWallsLeft(size_t *all) { return all ? *all = 0 : 0; }
void R_ModelWeaponLight(void *out);
void R_ModelWeaponLight(void *out) { (void)out; }
QUIET(Cinema_EndSequence)
QUIET(Cinema_RequestSequenceFade)
QUIET(ClearDepthRect)
QUIET(ClearFrameDirection)
QUIET(CommitSessionInputs)
QUIET(ContPad_BuildControllerState)
QUIET(IN_LookTakeStep)
QUIET(Control_EnableAllControllerPaks)
QUIET(Control_PollControllerPaks)
QUIET(Control_TrackControllerPakChanges)
QUIET(Defs_ToggleSavedFlag)
QUIET(DrawColorRectangle)
QUIET(Equip_ArmRecord)
QUIET(Frontend_AccumulatePlayerStatistics)
QUIET(Frontend_AwardMatchAchievements)
QUIET(Frontend_UpdateScreenMode)
QUIET(G_FrontendSetModeOne)
QUIET(G_MusicPlay)
QUIET(G_SoundStopExcept)
QUIET(Geometry_InitializeModelRenderState)
QUIET(Gsky_DrawPlayerListNoOp)
QUIET(Heap_InitializeArena)
QUIET(Hud_Fill)
QUIET(Hud_FitEnd)
QUIET(Hud_FrameClose)
QUIET(Hud_FrameDiscard)
QUIET(Hud_FrameOpen)
QUIET(Hud_ResetHudCharTables)
QUIET(Items_ResetGameOptions)
QUIET(Join_ApplyQuickmatchBotCharacters)
QUIET(Join_RandomizeJoinRequestEntries)
QUIET(Join_ResetJoinRequestEntries)
QUIET(Join_SeatJoinRequests)
QUIET(Match_InitParticleQuad)
QUIET(Match_UpdateMatchCounters)
QUIET(Menu_DrawCharacterPreviews)
QUIET(Menu_DrawModels)
QUIET(Note_AllocateRenderBuffers)
QUIET(Note_AllocateScratchBuffer)
QUIET(Note_ClearRenderRecord)
QUIET(OnScreen_DrawStatusBars)
QUIET(Ovlgame_InitializeControllerSession)
QUIET(Ovlgame_InitializeRenderDirection)
QUIET(Player_InitializePlayerPool)
QUIET(Player_InitializeProfileSlot)
QUIET(Player_InitializeProfiles)
QUIET(Player_ReleaseWaitingPlayer)
QUIET(Player_UpdateBodyMovementAndActions)
QUIET(Player_UpdateFragTagSelection)
QUIET(Player_UpdatePlayerCamera)
QUIET(Playerai_BuildEyeMarkerTransform)
QUIET(Playerai_UpdateRoundLimits)
QUIET(Pools_ResetActorPools)
QUIET(Pools_ResetPlayers)
QUIET(R_InterpGlobalBeginTick)
QUIET(R_InterpGlobalReset)
QUIET(Random_SetSelectedStage)
QUIET(ResetSessionPlayerPools)
QUIET(Rumble_FreeAllPoolNodes)
QUIET(ScenarioSetup_SetCupCategory)
QUIET(Scene_LoadSceneResources)
QUIET(TeamSelect_EmptyWeaponWheelHook)
QUIET(Tengine_UpdateArtsendTexturePreview)
QUIET(TextLoad_ResetTextureCache)
QUIET(Textload_SetTextureEffect)
QUIET(Track_RequestCameraRefresh)

ZERO(Achieve_RecordTrialResult)
ZERO(Achieve_SavePlayers)
ZERO(CCinema_ProcessPendingTrack)
ZERO(Cinema_GetPlaybackPauseState)
ZERO(Cinema_GetSequenceRequest)
ZERO(Cinema_HasSequenceResource)
ZERO(Cinema_IsSequenceActive)
ZERO(Cinema_IsSequenceInWindow)
ZERO(Defs_ReadResourceWord)
ZERO(G_MenuOpenCharacterSelect)
ZERO(G_PauseMatchAction)
ZERO(G_PauseRulesAction)
ZERO(G_PauseStartAction)
ZERO(G_PauseStartBlack)
ZERO(Menu_CountLiveNodes)
ZERO(Player_CheckScoreLimit)
ZERO(Player_CheckTeamPointWin)
ZERO(Player_CheckTotalScoreWin)
ZERO(Player_HasProfileUnlockFlag)
ZERO(ScenarioSetup_ResolveArenaFromSelection)
ZERO(Scene_FindActorDefinition)
ZERO(Setup_PackArena)

/* Every arena list holds its heading and one arena. */
int ScenarioSetup_GetCategoryEntryCount(void);
int ScenarioSetup_GetCategoryEntryCount(void) {
    return 2;
}

int Cache_FinishResourceSlot(void);
int Cache_FinishResourceSlot(void) {
    return 1;
}

int Cache_GetResourceActivityState(void);
int Cache_GetResourceActivityState(void) {
    return 1;
}

int Cinema_IsSequenceIdle(void);
int Cinema_IsSequenceIdle(void) {
    return 1;
}

int Results_GetWeaponIconValue(int id);
int Results_GetWeaponIconValue(int id) {
    return 200 + id;
}

/* The console asks for the 8 MB machine, so the boot runs its memory notice step. */
uint32_t Defs_GetMemorySize(void);
uint32_t Defs_GetMemorySize(void) {
    return 0x800000u;
}

float g_attractTimeoutBegin = 30.0f;
float g_attractTimeoutFinish = 675.0f;
float g_roundTimeoutBegin = 30.0f;
float g_roundTimeoutFinish = 675.0f;
float g_timedTransitionDurationScale = 15.0f;
float g_sessionFadeAlphaScale = 255.0f;
float g_sessionFrameFadeLimit = 1.0f;
float g_sessionFrameFadeAlphaScale = 255.0f;
float g_sessionFrameFadeRate = 0.100000001f;
float g_sessionFrameFastFadeRate = 0.5f;
float g_sessionFrameFadeHoldStep = 1.0f;
float g_sessionFrameFadeTransitionThreshold = -4.0f;
float g_sessionFrameMinimumFadeStep = 0.5f;
float g_sessionFrameFadeMaximum = 1.0f;
float g_snapshotModeTransitionTimer = 1.0f;
float g_frameBuildTickScale = 9.99999997e-07f;
float g_gameClockTicksPerSecond = 15.0f;
float g_gameClockSecondsPerMinute = 60.0f;
float g_gameClockUnitIncrement = 1.0f;
char g_buildVersionFormat[] = "%s %s";
char g_buildVersionSuffix[] = "14:57:39";
const char g_buildDateTimeTextRev1[] = "Oct 13 1999";
char g_buildVersionTextBuffer[32];

/* The join menu's requests and names. No case seats a joining player. */
int32_t g_joinRequestEntries[3][10] = {{-1}, {-1}, {-1}};
void *g_characterPreviewTextReferenceShared1[1];
void *g_slotSelectionTextReferenceShared3[1];
ZERO(Random_ChooseRandomCharacter)

/* Cleared and filled by stand ins alone, so its layout is nobody's concern here. */
unsigned char g_renderResourceRecord[4096];
