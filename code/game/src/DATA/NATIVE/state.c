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
#include "COMMON/PROFILE_FIELDS.H"

Shared_World g_world;
char g_systemBootMarker;
s32 g_systemBootMarkerComparison;
char g_buildVersionTextBuffer[32];
GameSession g_gameSession;
/* The rules a match starts from until a player changes them: every limit at ten, and friends can be killed. */
Shared_Game g_gameSettings = {
    .laps = 10, .players = 10, .trialOther = 10, .trialScore = 10, .multiplayerRuleBytes = {1},
};
unsigned char *SettingsStorage(void)
{
    return (unsigned char *)&g_gameSettings;
}
/* No track is asked for before the first level. */
static struct Shared_MenuContext cinema = {.resourceDC = -1};
void *g_cinemaSequenceState = &cinema;
ScreenManager *g_screenManager;
s32 g_selectedLevelId;

#include <stddef.h>
struct Profile g_localPlayerProfiles[IN_PLAYERS];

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
struct ControllerProfile g_controllerProfiles[IN_PLAYERS];
ContPad g_controllerPadData[IN_PLAYERS];
u8 g_controllerPakEnabledBytes[IN_PLAYERS];
s8 g_controllerPakFrontendState;
IN_ContStatus g_controllerQueryStatus[IN_PLAYERS];
atomic_bool g_controllerReadLock;
struct RumbleNodePoolView g_controllerRumblePool;
