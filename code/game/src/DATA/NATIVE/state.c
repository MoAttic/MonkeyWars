#include <stdatomic.h>
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/WORLD.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/CONTREADFORMAT.H"
#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/CONTROLLER_STATUS.H"

Shared_World g_world;
char g_systemBootMarker;
s32 g_systemBootMarkerComparison;
char g_buildVersionTextBuffer[32];
u64 g_graphicsTaskYieldBuffer[3072 / sizeof(u64)];
GameSession g_gameSession;
/* The rules a match starts from until a player changes them: every limit at ten, and friends can be killed. */
Shared_Game g_gameSettings = {
    .laps = 10, .players = 10, .trialOther = 10, .trialScore = 10, .multiplayerRuleBytes = {1},
};
unsigned char *SettingsStorage(void)
{
    return (unsigned char *)&g_gameSettings;
}
static struct Shared_MenuContext cinema;
void *g_cinemaSequenceState = &cinema;
ScreenManager *g_screenManager;
s32 g_selectedLevelId;

#include "COMMON/PROFILE_FIELDS.H"
#include <stddef.h>
struct Profile g_localPlayerProfiles[4];

unsigned char *ProfileStorage(void)
{
    return (unsigned char *)&g_localPlayerProfiles;
}

signed char *ProfilePlayerBytes(void)
{
    return (signed char *)&g_localPlayerProfiles + offsetof(struct Profile, player);
}

unsigned char *ProfileAchievementBytes(void)
{
    return (unsigned char *)&g_localPlayerProfiles + offsetof(struct Profile, achievementFlags);
}

struct ControllerProfile g_combinedControllerProfile;
struct ControllerProfile g_controllerProfiles[4];
ContPad g_controllerPadData[4];
u8 g_controllerPakEnabledBytes[4];
s8 g_controllerPakFrontendState;
IN_ContStatus g_controllerQueryStatus[IN_PLAYERS];
atomic_bool g_controllerReadLock;
OSMesgQueue g_controllerSiMessageQueue;
OSMesg g_controllerSiMessageBuffer[2];
struct RumbleNodePoolView g_controllerRumblePool;

uintptr_t g_displayListBufferZero, g_displayListBufferOne;
f32 g_displayedFramebufferAndRefreshRate[2];
u32 g_lastFrameRetraceCount;
u32 g_previousFrameRetraceCount;
u32 g_secondPreviousFrameRetraceCount;
u32 g_thirdPreviousFrameRetraceCount;

Frame *Game_FrameAt(unsigned index) { return &g_gameSession.ring.frames[index]; }
uintptr_t Game_FrameBuffer(const Frame *frame) { return (uintptr_t)frame->colorImage; }
u32 Game_FrameSlot(const Frame *frame) { return frame->resourceSlot; }
u32 Game_FrameDuration(const Frame *frame) { return frame->ticks; }
int Game_CurrentScreen(void) { return g_screenManager ? g_screenManager->current : -1; }
int Game_ScreenOwner(int index)
{
    if (index < 0 || !g_screenManager || !g_screenManager->screens || index >= g_screenManager->screenCount)
        return -1;
    return ((ScreenEntry *)g_screenManager->screens)[index].owner;
}
