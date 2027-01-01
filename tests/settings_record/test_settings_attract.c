/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The attract run is one word, g_gameSettings.counters.transitionActive. The setup of the demo match writes it, and the
 * real draw, input, update and player reset units all follow it. The engine calls are recorded. */
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "input/in_players.h"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/SESSION_CALLBACKS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATERECAT91.H"
#include "COMMON/WORLD.H"
#include "PORT/BOOT_MODES.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/HUMAN_SEAT.H"
#include "test_check.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void DrawSessionWithAttractTimeout(void *session);
extern void Session_DrawSessionWithRoundTimeout(GameSession *session);
extern void HandleSessionTransitionInput(GameSession *session, s32 cancelTarget, s32 target);
extern void UpdateGameMode(void *session);
extern void Player_ResetPlayerForRound(void *player, s32 character);

enum {
    MATCH_MODE = 11, ARENA_MODE = 14, FADE_MODE = 20, FADING_IN = 1, FADING_OUT = 2,
    FIRST_LOGO = BOOT_MODE_FIRST_LOGO, TITLE = BOOT_MODE_TITLE, ENTER_TARGET = 13, CANCEL_TARGET = 9
};

/* The state the units read. */
Shared_World g_world;
GameSession g_gameSession;
struct Shared_Game g_gameSettings;
struct Profile g_localPlayerProfiles[IN_PLAYERS];
struct ControllerProfile g_combinedControllerProfile;
struct SessionCallbacks g_sessionCallbacks[21];
struct Preset *g_currentStagePreset;
f32 g_snapshotModeTransitionTimer = 1.0f;
s32 g_sessionUpdateResetFlag;
int g_sessionUpdateCount;
int g_gameModeTransitionFrames;
int g_playerHitCounts[COM_SEAT_MAX];
int g_playerCountedShots[COM_SEAT_MAX];
float g_respawnPlayerInitialFade = 1.0f;
float g_respawnPlayerInitialBob = 60.0f;
unsigned int g_gameLoopFrameCount;
short g_playerStateDialogGroups[8];

static struct GameplayCamera s_view;
static bool s_press, s_enter, s_skip;
static int s_boots, s_ends, s_updates, s_brains, s_pilot, s_returned;
static int s_demoSeconds, s_viewCycle; /* g_demoSeconds and g_viewCycle */
float g_gameClockTicksPerSecond = 15.0f;

int Runner_BotPilot(void) { return s_pilot; }

/* No engine runs. The two options the end of a demo reads come from the test, and any other name is refused. */
MoTechEngine *Sys_Engine(void) { return nullptr; }
MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine)
{
    (void)engine;
    return nullptr;
}
int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value)
{
    (void)registry;
    if (strcmp(name, "g_demoSeconds") == 0)
        *value = s_demoSeconds;
    else if (strcmp(name, "g_viewCycle") == 0)
        *value = s_viewCycle;
    else
        return MOTECH_ERR_NOT_FOUND;
    return MOTECH_OK;
}
_Noreturn void G_Fatal(const char *format, ...)
{
    (void)fprintf(stderr, "settings_attract: the game stopped: %s\n", format);
    exit(1);
}

unsigned char *SettingsStorage(void) { return (unsigned char *)&g_gameSettings; }

bool G_SequenceTake(void)
{
    const bool taken = s_press;
    s_press = false;
    return taken;
}
bool G_SequenceEnterTake(void)
{
    const bool taken = s_enter;
    s_enter = false;
    return taken;
}
bool G_SequencePending(void) { return false; }
void G_SequenceEnd(void) { ++s_ends; }
void G_BootStart(void) { ++s_boots; }
void Frontend_EndAttractDemo(void) { ++s_returned; }
bool G_BootSkip(void) { return s_skip; }
int UI_ScreenTop(int layer)
{
    (void)layer;
    return -1;
}
int UI_ScreenClose(int owner)
{
    (void)owner;
    return -1;
}
int UI_ScreenOpen(int owner)
{
    (void)owner;
    return -1;
}
void R_InterpGlobalReset(void) {}
void Frontend_RequestScreenMode(s32 value) { (void)value; }
void Scene_StepWorld(void *world) { (void)world; }
static bool s_unseen;
static int s_draws;
bool Hud_FrameUnseen(void) { return s_unseen; }
void Scene_DrawWorld(void *world) { (void)world; ++s_draws; }
void Scene_FinishWorld(void *world) { (void)world; }
void OnScreen_DrawStatusBars(void *hud) { (void)hud; }
void Tengine_UpdateArtsendTexturePreview(void) {}
void DrawSessionFade(GameSession *session) { (void)session; }
s32 Cinema_IsSequenceIdle(void) { return 0; }
int Cinema_IsSequenceActive(void) { return 0; }
void Cinema_RequestSequenceFade(void) {}
s32 CCinema_ProcessPendingTrack(void) { return 0; }
s32 Control_IsSnapshotActive(void) { return 0; }
void Control_TickSnapshotCountdown(void) {}
void Session_ResetMode4Effects(GameSession *session) { (void)session; }
void AdvanceBootOnPress(GameSession *session) { (void)session; }
void UpdateFrameTiming(void *session) { (void)session; }
void *Pools_RecycleModel(void *state)
{
    (void)state;
    return &s_view;
}
void TeamSelect_ResetWeaponWheel(void *menu) { (void)menu; }
int Player_GetLevelProgress(void *profile, s32 character)
{
    (void)profile;
    (void)character;
    return 0;
}
void Player_ResetPlayerWeapons(SharedPlayer *player) { (void)player; }
void Playerai_ClearDamageTimers(SharedPlayer *player) { (void)player; }
void PackArms_LetGo(const SharedPlayer *player) { (void)player; }
void Playerai_InitializePlayerHealth(SharedPlayer *player) { (void)player; }
void Playerai_InitializeMovementAndAim(void *player) { (void)player; }
void Control_SetProfileMode(void *profile, int mode)
{
    (void)profile;
    (void)mode;
}
void Nav_ResetPlayerState(void *brain)
{
    (void)brain;
    ++s_brains;
}
int IsModeThirteen(void) { return 0; }
uint32_t G_SoundFlat(uint32_t cue)
{
    (void)cue;
    return 0;
}
void Barrel_StopActorLoopingSound(LevelActor *actor, s32 *state)
{
    (void)actor;
    (void)state;
}
void Animpool_ReleaseSceneEffect(LevelActor *actor) { (void)actor; }

/** The update handler of the mode on screen. */
static void count_update(GameSession *session)
{
    (void)session;
    ++s_updates;
}

/** Puts the session in a mode with the attract word of the record set or clear. */
static GameSession *start(int mode, s32 attract)
{
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    memset(&g_combinedControllerProfile, 0, sizeof g_combinedControllerProfile);
    s_press = s_enter = s_skip = false;
    s_boots = s_ends = s_updates = s_returned = 0;
    g_gameSession.mode = mode;
    g_gameSettings.counters.transitionActive = attract;
    return &g_gameSession;
}

/** Draws the session once at a time with the buttons held. */
static void draw(GameSession *session, f32 time, s32 buttons)
{
    session->transitionTime = time;
    g_combinedControllerProfile.buttons = buttons;
    DrawSessionWithAttractTimeout(session);
}

static bool left_for(const GameSession *session, int target)
{
    /* Every end of a demo gives the player's match options back. */
    return session->mode == FADE_MODE && session->target == target && session->transitionTime == 0.0f &&
           g_gameSettings.counters.transitionActive == 0 && s_returned == 1;
}

/** The attract run ends on a press, on a button after its start and at its end, and a played match never does. */
static void check_draw(void)
{
    GameSession *session = start(MATCH_MODE, 0);
    s_press = true;
    draw(session, 700.0f, 1);
    Test_Check(session->mode == MATCH_MODE && s_press && s_boots == 0, "a played match has no attract end");
    Test_Check(s_draws == 1, "a tick a picture shows draws the world");
    s_unseen = true;
    draw(session, 700.0f, 0);
    Test_Check(s_draws == 1, "a tick no picture shows draws no world");
    s_unseen = false;

    session = start(MATCH_MODE, 1);
    draw(session, 29.0f, 1);
    Test_Check(session->mode == MATCH_MODE && g_gameSettings.counters.transitionActive == 1,
               "a button at the start of the attract run is dropped");
    draw(session, 31.0f, 0);
    Test_Check(session->mode == MATCH_MODE && g_gameSettings.counters.transitionActive == 1, "the attract run goes on");
    draw(session, 31.0f, 1);
    Test_Check(left_for(session, TITLE) && s_boots == 0, "a button ends the attract run on the title");

    session = start(MATCH_MODE, 1);
    s_press = true;
    draw(session, 5.0f, 0);
    Test_Check(left_for(session, TITLE) && s_ends == 1, "a press ends the attract run on the title");

    session = start(MATCH_MODE, 1);
    draw(session, __builtin_nanf(""), 1);
    draw(session, -1.0f, 1);
    Test_Check(session->mode == MATCH_MODE && g_gameSettings.counters.transitionActive == 1 && s_boots == 0,
               "a time that is not a number or is negative ends no attract run");
    draw(session, __builtin_inff(), 0);
    Test_Check(left_for(session, FIRST_LOGO) && s_boots == 1, "an endless time is past the end");

    session = start(MATCH_MODE, 1);
    draw(session, 676.0f, 0);
    Test_Check(left_for(session, FIRST_LOGO) && s_boots == 1, "the end of the attract run starts the boot over");
}

/** Draws the demo in play after a number of seconds and says whether it still runs. */
static bool demo_runs(GameSession *session, f32 seconds, s32 buttons)
{
    session->transitionTime = seconds * g_gameClockTicksPerSecond;
    g_combinedControllerProfile.buttons = buttons;
    Session_DrawSessionWithRoundTimeout(session);
    return session->mode == MATCH_MODE && g_gameSettings.counters.transitionActive == 1;
}

/** A demo in play ends after 45 seconds, one that passes its view runs on, and a length asked for decides alone. */
static void check_demo(void)
{
    GameSession *session = start(MATCH_MODE, 1);
    Test_Check(demo_runs(session, 45.0f, 0), "a plain demo runs for 45 seconds");
    Test_Check(!demo_runs(session, 45.1f, 0) && left_for(session, FIRST_LOGO) && s_boots == 1,
               "a plain demo starts the boot over after 45 seconds");

    s_viewCycle = 10;
    session = start(MATCH_MODE, 1);
    Test_Check(demo_runs(session, 45.1f, 0) && demo_runs(session, 61.0f, 0) && demo_runs(session, 3600.0f, 0) && s_boots == 0,
               "a demo that passes its view shows six bots for ten seconds each and runs on");
    Test_Check(!demo_runs(session, 3600.0f, 1) && left_for(session, TITLE), "a button still ends it on the title");

    s_demoSeconds = 60;
    session = start(MATCH_MODE, 1);
    Test_Check(demo_runs(session, 60.0f, 0), "a demo of 60 seconds runs its length");
    Test_Check(!demo_runs(session, 60.1f, 0) && left_for(session, FIRST_LOGO), "a demo of 60 seconds ends after it");
    s_demoSeconds = s_viewCycle = 0;
}

/** The enter press of a played match is taken and the one of an attract run is left. */
static void check_input(void)
{
    GameSession *session = start(MATCH_MODE, 0);
    s_enter = true;
    HandleSessionTransitionInput(session, CANCEL_TARGET, ENTER_TARGET);
    Test_Check(!s_enter && session->mode == FADE_MODE && session->target == ENTER_TARGET, "a played match takes the press");

    session = start(MATCH_MODE, 1);
    s_enter = true;
    HandleSessionTransitionInput(session, CANCEL_TARGET, ENTER_TARGET);
    Test_Check(s_enter && session->mode == MATCH_MODE, "an attract run leaves the press");
}

/** The boot skip and the end of the arena sequence wait for the attract run. */
static void check_update(void)
{
    g_sessionCallbacks[FIRST_LOGO].update = count_update;
    g_sessionCallbacks[ARENA_MODE].update = count_update;

    GameSession *session = start(FIRST_LOGO, 0);
    s_skip = true;
    UpdateGameMode(session);
    Test_Check(session->phase == FADING_OUT && session->target == TITLE && s_updates == 0, "the skipped boot goes to the title");
    session = start(FIRST_LOGO, 1);
    s_skip = true;
    UpdateGameMode(session);
    Test_Check(session->phase == 0 && s_updates == 1, "an attract run is no boot to skip");

    session = start(ARENA_MODE, 0);
    UpdateGameMode(session);
    Test_Check(s_updates == 1 && s_ends == 1, "a played arena ends the sequence");
    session = start(ARENA_MODE, 1);
    UpdateGameMode(session);
    Test_Check(s_updates == 1 && s_ends == 0, "an attract run keeps its sequence");
}

/** The computer plays every player of an attract run, and each keeps the view it is shown in. */
static void check_players(void)
{
    static SharedPlayer player;
    for (s32 attract = 0; attract < 2; ++attract) {
        (void)start(MATCH_MODE, attract);
        memset(&player, 0, sizeof player);
        player.record = &g_gameSettings.playerSettings[0];
        s_brains = 0;
        Player_ResetPlayerForRound(&player, 3);
        Test_Check(player.computerControlled == attract, "the computer plays the players of an attract run only");
        Test_Check(s_brains == attract, "a player of an attract run starts with a fresh brain");
        Test_Check((void *)player.view == (void *)&s_view, "a shown player keeps its view");
    }
    /* A bot of a played match has a view only when its record is watched, and stays a bot either way. */
    for (u8 watched = 0; watched < 2; ++watched) {
        (void)start(MATCH_MODE, 0);
        memset(&player, 0, sizeof player);
        player.record = &g_gameSettings.playerSettings[7];
        player.computerControlled = 1;
        g_gameSettings.playerSettings[7].watched = watched;
        Player_ResetPlayerForRound(&player, 3);
        Test_Check(player.computerControlled == 1, "a bot stays a bot");
        Test_Check(((void *)player.view == (void *)&s_view) == (watched != 0), "a watched bot has a view, no other has one");
    }
}

/* In a one player runner scenario the bot AI drives the human's seat through the same reset the attract demo uses, and
 * the seat keeps the human's view and trial lives. */
static void check_pilot(void)
{
    static SharedPlayer player;
    static struct Preset preset;
    preset.lives = 3;
    for (int pilot = 0; pilot < 2; ++pilot) {
        (void)start(MATCH_MODE, 0);
        s_pilot = pilot;
        g_gameSettings.local = 1;
        ((u8 *)&g_gameSettings)[0xd] = 4; /* the trial catalog's controller mode */
        g_currentStagePreset = &preset;
        memset(&player, 0, sizeof player);
        player.record = &g_gameSettings.playerSettings[0];
        s_brains = 0;
        Player_ResetPlayerForRound(&player, 3);
        Test_Check(player.computerControlled == pilot, "the bot AI drives the human of a one player run only");
        Test_Check(s_brains == pilot, "a piloted player starts with a fresh brain");
        Test_Check((void *)player.view == (void *)&s_view, "the human's seat keeps its view");
        Test_Check(player.laps == 3 && Player_IsHumanSeat(&player), "the seat keeps the trial lives of a human");

        /* A later round of the same player changes nothing about its seat. */
        player.view = 0;
        player.laps = 0;
        Player_ResetPlayerForRound(&player, 3);
        Test_Check((void *)player.view == (void *)&s_view && player.laps == 3 && player.computerControlled == pilot,
                   "the next round keeps the seat");

        /* A bot of the same match stays a bot. */
        memset(&player, 0, sizeof player);
        player.record = &g_gameSettings.playerSettings[7];
        player.record->locked = 1;
        player.computerControlled = 1;
        Player_ResetPlayerForRound(&player, 3);
        Test_Check(!player.view && player.laps == 0 && !Player_IsHumanSeat(&player), "a bot seat has no human rules");
    }
    s_pilot = 0;
    g_currentStagePreset = 0;
}

int main(void)
{
    check_draw();
    check_demo();
    check_input();
    check_update();
    check_players();
    check_pilot();
    (void)printf("settings_attract: draw, input, update and players follow the attract word of the settings record\n");
    return 0;
}
