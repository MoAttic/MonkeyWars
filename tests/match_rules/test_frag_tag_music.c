/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real match start, retaliation pickup, Frag Tag round, round end, pause and music calls on one match. The mixer is faked, so
 * every track that starts is read back: the arena music of the match returns after a retaliation and after the Options,
 * whatever played in the menu before and whichever of the two ends first. The authored frames of a match fall on the same
 * ticks, however long the menu ran. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "TYPES.H"
#include "input/in_players.h"
#include "ACHIEVE/ACHIEVE.H"
#include "COMMON/ACTIVE.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATERECAT91.H"
#include "COMMON/WORLD.H"
#include "PORT/GAMEMODE_BRIDGE.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MUSIC_TRACKS.H"
#include "PORT/NET_SEAM.H"
#include "PORT/PACK_AUDIO.H"
#include "PORT/PAUSE_STATE.H"
#include "PORT/RUNNER_MATCH.H"
#include "audio/s_cues.h"
#include "audio/s_events.h"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "qcommon/com_rng.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "ui/ui_screen.h"
#include "tick_clock.h"

extern void Stage_StartConfiguredMatch(void);

/* No network match runs, so nobody asks for its seed. */
void Com_RngReseed(uint64_t seed) {
    Test_Check(seed == 0, "no match reseeds here");
}
extern void Player_UpdateFragTagSelection(s8 *pool);
extern void Playerai_StopInactivePlayerSounds(char *game);
extern void Scene_UpdateActorsAndRoundState(void *world);
extern void Session_SetMode7AudioState(struct GameSession *session);

enum { FRAG_TAG_KIND = 1, RETALIATION = 3030, FLIP_TICKS = 225, ROUND_FLIP = 6, ROUND_PLAY = 7 };
enum { BODY_HEALTH = 100, MONKEY_HEALTH = 0xA00 };

/** A track of one pack arena and a track the pack no longer holds. */
constexpr uint32_t TRACK_PACK = S_CUE_PACK_FIRST + 3, TRACK_LOST = S_CUE_PACK_FIRST + 9;
/** The song the cartridge asks for behind the picture of its intro. No song bank holds it. */
constexpr uint32_t TRACK_INTRO = 16;

struct Shared_Game g_gameSettings;
GameSession g_gameSession;
Shared_World g_world;
const NetSeam *g_netSeam;
LevelGoal g_currentResultMode;
Preset *g_currentStagePreset;
s32 g_selectedLevelId;
struct Profile g_localPlayerProfiles[IN_PLAYERS];
float g_frameElapsedTime = 1.0f;
s32 g_playerSpecialModelIds[3] = {1121, 1122, 1123};

/* The messages of the pickups. */
void *g_pickupFlagCarriedText, *g_pickupEffectClearedText;
void *g_pickupReactionOneText, *g_pickupReactionTwoText, *g_pickupReactionFourText, *g_pickupReactionEightText;
void *g_pickupReactionSixteenText, *g_pickupReactionThirtyTwoText, *g_pickupReactionSixtyFourText;
void *g_pickupReactionOneTwentyEightText, *g_pickupReactionTwoFiftySixText, *g_pickupReactionFiveTwelveText;
void *g_pickupReactionOneThousandTwentyFourText, *g_pickupReactionTwoThousandFortyEightText;
void *g_pickupReactionFourThousandNinetySixText;

static SharedPlayer s_players[COM_SEAT_MAX];
static ActorHealthDefinition s_body = {.health = BODY_HEALTH};
static CPlayerPool s_pool;
static uint32_t s_arena;   /* the music of the pack arena, 0 for none */
static uint32_t s_playing; /* the track the mixer plays */
static bool s_loops;       /* and whether its caller asked for a loop */
static int s_starts;       /* how many tracks started */
static bool s_over;        /* whether the track played to its end */
static float s_level = 1.0f;    /* where the gain of the whole music goes */
static uint32_t s_level_ms;     /* and over how long */
static float s_start_level;     /* the level the last track started at, or 1 while a slower ramp was under way */
static int s_flying;       /* whether a camera flies over the level */

/* ---- the mixer ---- */

int S_MusicTrack(uint32_t track, float gain, bool loop) {
    Test_Check(gain == 1.0f, "music starts at its full level");
    if (track == TRACK_LOST || track == TRACK_INTRO) {
        return MOTECH_ERR_NOT_FOUND;
    }
    s_starts += s_playing != track || s_over;
    s_playing = track;
    s_loops = loop;
    s_over = false;
    s_start_level = s_level_ms == 0 ? s_level : 1.0f;
    return MOTECH_OK;
}
int S_MusicEnd(void) {
    s_playing = 0;
    s_over = false;
    return MOTECH_OK;
}
int S_MusicStop(void) {
    return S_MusicEnd();
}
bool S_MusicOver(void) {
    return s_over;
}
int S_MusicGain(float gain, uint32_t milliseconds) {
    s_level = gain;
    s_level_ms = milliseconds;
    return MOTECH_OK;
}
int S_GameplayHold(bool held) {
    (void)held;
    return MOTECH_OK;
}
int IN_Rumble(int player, float strength, uint32_t milliseconds) {
    (void)player;
    (void)strength;
    (void)milliseconds;
    return MOTECH_OK;
}
int S_EventsPreload(void) {
    return MOTECH_OK;
}

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)cue;
    (void)source;
    *voice = 0;
    return MOTECH_OK;
}
int S_EventState(uint32_t voice) { return voice != 0; }
int S_EventStop(uint32_t voice) {
    (void)voice;
    return MOTECH_OK;
}
void Playerai_MoveAttachedSounds(const SharedPlayer *player) { (void)player; }
uint32_t G_PackArenaTrack(int32_t level, uint32_t draw) {
    (void)level;
    (void)draw;
    return s_arena;
}

/* ---- the game around the match ---- */

unsigned char *SettingsStorage(void) { return (unsigned char *)&g_gameSettings; }
s32 Cinema_IsSequenceActive(void) { return 0; }
int Cinema_IsSequenceInWindow(void) { return s_flying; }
f32 Gobjinst_UpdateActorController(void *actor, f32 frameStep) {
    (void)actor;
    return frameStep;
}
void Gobjinst_UpdateActorRootDisplacement(char *actor, f32 frameStep) {
    (void)actor;
    (void)frameStep;
}
/* The draws of a match start since its hold of the random record. */
static int s_draws_unheld;
s32 Graphu64_NextRandom(void) {
    ++s_draws_unheld;
    return 6;
}
void Com_RngHold(void) { s_draws_unheld = 0; }
s32 Graphu64_NextEventRandom(void) { return 0; }
void Control_SetControllerMode(s32 mode) { (void)mode; }
void Playerai_InitializePlayerHealth(void *player) { (void)player; }
s32 Actor_RequestActorState(void *actor, void *controller, s32 action) {
    (void)actor;
    (void)controller;
    return action;
}
void Player_PlacePlayerAtSpawnPoint(struct SharedPlayer *player, s32 model, s32 scale, s32 reset) {
    (void)player;
    (void)model;
    (void)scale;
    (void)reset;
}
s32 Player_SetPlayerState(SharedPlayer *player, void *body, s32 state) {
    (void)player;
    (void)body;
    return state;
}
void Pickup_ShowFeedback(struct SharedPlayer *player, const PickupHeader *head) {
    (void)player;
    (void)head;
}
double g_tickSeconds = 1.0 / 30.0;
s32 Track_RequestTrackByKey(s32 key) { return key; }
void Player_IncrementLevelProgress(void *profile, int level) {
    (void)profile;
    (void)level;
}
CCameraText *Camera_PostScreenMessage(struct ScreenMessageOwner *owner, GameplayCamera *view, u8 *text) {
    (void)owner;
    (void)view;
    (void)text;
    return nullptr;
}
s32 Random_AddStageOpponent(u8 *request);
s32 Random_AddStageOpponent(u8 *request) {
    (void)request;
    return -1;
}
Preset *Achieve_CopyPreset(s32 key, s32 row, s32 column) {
    (void)key;
    (void)row;
    (void)column;
    return nullptr;
}
Preset *Results_OnePlayerPreset(s32 trial, s32 character) {
    return Achieve_CopyPreset(trial, 0, character);
}
void Runner_CancelRoundEnd(void) {}
int Runner_BotPilot(void) { return 0; }
void Runner_NoteStageOpponent(int kind, int control_mode, int shield) {
    (void)kind;
    (void)control_mode;
    (void)shield;
}
/* The bridge starts the counters and the roles. No mode runs here. */
void G_GameModeStart(int kind) {
    g_gameSettings.counters.m_FragTagMode = ROUND_PLAY;
    g_gameSettings.counters.mask = MONKEY_HEALTH;
    G_RolesStart(kind);
}
bool G_GameModeFrame(struct CPlayerPool_t *world) {
    (void)world;
    return false;
}
void G_FrontendRequestClose(void);
void G_FrontendRequestClose(void) {}
void Frontend_RequestScreenMode(s32 value) { (void)value; }
int UI_ScreenTop(int layer) {
    (void)layer;
    return -1;
}
int UI_ScreenOpen(int owner) {
    (void)owner;
    return MOTECH_OK;
}
int UI_ScreenClose(int owner) {
    (void)owner;
    return MOTECH_OK;
}
void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    (void)fputc('\n', stderr);
    exit(EXIT_FAILURE);
}

/* ---- what a world step runs beside the round ---- */

s32 IsModeThirteen(void);
s32 IsModeThirteen(void) { return 0; }
static int s_results; /* how often the results of a round opened */
void Frontend_InitMatchResultsMenu(void);
void Frontend_InitMatchResultsMenu(void) { ++s_results; }
void Chickens_Step(Shared_World *world, float step) {
    (void)world;
    (void)step;
}
void Nav_SettleBossGauges(const CPlayerPool *pool) { (void)pool; }
void Achieve_OpenResultsFrontend(void);
void Achieve_OpenResultsFrontend(void) { Test_Check(false, "no trial runs here"); }
void Player_UpdateWorldPlayers(CPlayerPool *world);
void Player_UpdateWorldPlayers(CPlayerPool *world) { (void)world; }
int S_EventSet(uint32_t voice, const S_EventSource *source) {
    (void)voice;
    (void)source;
    return MOTECH_OK;
}

/* ---- the engine: one cvar, the seed ---- */

static const MoTechCvar k_seed = {.name = MOTECH_CVAR_G_RNGSEED, .string = "0"};

MoTechEngine *Sys_Engine(void) { return nullptr; }
MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return nullptr;
}
int motech_engine_reset_rng(MoTechEngine *engine) {
    (void)engine;
    return MOTECH_OK;
}
const MoTechCvar *motech_cvar_find(const MoTechCvarRegistry *registry, const char *name) {
    (void)registry;
    return strcmp(name, k_seed.name) == 0 ? &k_seed : nullptr;
}
uint32_t Com_RngSharedEvent(void) { return 0; }

/* ---- the checks ---- */

/** Plays the menu music, then starts a Frag Tag match of every seat with the first player as the monkey. */
static void start_match(uint32_t arena) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&s_pool, 0, sizeof s_pool);
    for (int i = 0; i < COM_SEAT_MAX; ++i) {
        s_players[i] = (SharedPlayer){.record = &g_gameSettings.playerSettings[i], .playerIndex = i, .health = BODY_HEALTH};
        s_players[i].actor.definition = &s_body;
        s_players[i].record->enabled = 1;
        s_players[i].record->locked = 1;
        s_players[i].next = i + 1 < COM_SEAT_MAX ? &s_players[i + 1] : nullptr;
    }
    s_pool.m_Players = s_players;
    s_pool.m_ActiveList.head = &s_players[0];
    s_pool.m_ActiveList.tail = &s_players[COM_SEAT_MAX - 1];
    s_pool.m_ActiveList.count = COM_SEAT_MAX;
    s_pool.count = COM_SEAT_MAX;
    s_arena = arena;
    g_currentResultMode.kind = FRAG_TAG_KIND;
    G_MusicPlay(MUSIC_TRACK_MENU);
    s_draws_unheld = 1;
    Stage_StartConfiguredMatch();
    Test_Check(s_draws_unheld == 0, "the start of a match keeps its random record after its last draw");
    G_MonkeyMark(s_players[0].record);
}

/** A monkey takes the retaliation pickup, which turns every other player into one. */
static void retaliate(int seat) {
    const PickupSpecialRow row = {.head = {.id = RETALIATION}};
    Test_Check(Pickup_ApplySpecialPickup(&s_players[seat], &row) == 1, "a monkey takes the retaliation pickup");
    Test_Check(s_playing == MUSIC_TRACK_RETALIATION, "a retaliation plays its own music");
}

static void run_to(int mode) {
    int steps = 0;
    do {
        Player_UpdateFragTagSelection((s8 *)&s_pool);
        Test_Check(++steps <= FLIP_TICKS + 2, "the round goes on");
    } while (g_gameSettings.counters.m_FragTagMode != mode);
}

static void check_arena_returns(uint32_t arena, uint32_t track) {
    start_match(arena);
    Test_Check(s_playing == track && s_loops, "a match loops the music of its arena");
    retaliate(0);
    run_to(ROUND_PLAY);
    Test_Check(s_playing == track && s_loops, "the arena music returns after a retaliation and still loops");
}

/** A second monkey takes the pickup while the music of the first retaliation still plays. */
static void check_second_retaliation(void) {
    start_match(TRACK_PACK);
    retaliate(0);
    run_to(ROUND_FLIP);
    Test_Check(G_IsMonkey(s_players[1].record), "everybody else is a monkey");
    retaliate(1);
    run_to(ROUND_PLAY);
    Test_Check(s_playing == TRACK_PACK && s_loops, "the arena music returns after a second retaliation");
}

/** A song that does not start leaves the menu music on, and that is what returns. */
static void check_refused(void) {
    start_match(TRACK_LOST);
    Test_Check(s_playing == MUSIC_TRACK_MENU, "a refused track changes nothing");
    retaliate(0);
    run_to(ROUND_PLAY);
    Test_Check(s_playing == MUSIC_TRACK_MENU, "the music that played returns");
}

/** The pickup that turns every other player into a monkey, whatever plays while it is taken. */
static void take_retaliation(int seat) {
    const PickupSpecialRow row = {.head = {.id = RETALIATION}};
    Test_Check(Pickup_ApplySpecialPickup(&s_players[seat], &row) == 1, "a monkey takes the retaliation pickup");
}

/** A player finishes the round, and the next step of the world opens the results. */
static void end_round(void) {
    const int opened = s_results;
    g_gameSession.menu[0] = s_pool;
    g_gameSettings.counters.state = 0;
    g_gameSettings.counters.elapsed = 1;
    s_players[0].record->roundEnded = 1;
    Scene_UpdateActorsAndRoundState(&g_world);
    Test_Check(s_results == opened + 1, "the results open");
}

/** Pauses a match that runs on, as one over a network does, and opens the Options. */
static void open_options(void) {
    G_PauseStateReset();
    G_PauseSession(MOTECH_PAUSE_NETWORKED);
    G_PauseReason(MOTECH_PAUSE_MENU, true);
    G_PauseMusicOptions();
    Test_Check(s_playing == MUSIC_TRACK_MENU && s_level == 1.0f, "the Options play the menu music");
}

/** Goes back from the Options to the bay, as the sweep does, and resumes. */
static void close_options(void) {
    G_PauseMusicFade();
    G_PauseMusicMatch();
    G_PauseReason(MOTECH_PAUSE_MENU, false);
    Test_Check(s_level == 1.0f, "Resume gives the music its gain back");
}

/** The results keep the menu music when the time of a retaliation runs out behind them, and the next match its own song. */
static void check_round_ends_in_a_retaliation(void) {
    start_match(TRACK_PACK);
    retaliate(0);
    run_to(ROUND_FLIP);
    end_round();
    Test_Check(s_playing == MUSIC_TRACK_MENU, "the results play the menu music");
    run_to(ROUND_PLAY);
    Test_Check(s_playing == MUSIC_TRACK_MENU, "and the retaliation behind them brings no arena music back");
    check_arena_returns(0, MUSIC_TRACK_ARENA_FIRST + 6 % MUSIC_TRACK_ARENA_COUNT);
}

/** A retaliation that ends, starts or runs whole under the Options is heard when they close, and never over them. */
static void check_options_over_a_retaliation(void) {
    start_match(TRACK_PACK);
    retaliate(0);
    run_to(ROUND_FLIP);
    open_options();
    run_to(ROUND_PLAY);
    Test_Check(s_playing == MUSIC_TRACK_MENU, "the end of a retaliation leaves the Options their music");
    close_options();
    Test_Check(s_playing == TRACK_PACK && s_loops, "and the arena music loops again after them");

    start_match(TRACK_PACK);
    open_options();
    take_retaliation(0);
    Test_Check(s_playing == MUSIC_TRACK_MENU, "a retaliation waits for the Options");
    close_options();
    Test_Check(s_playing == MUSIC_TRACK_RETALIATION, "and is heard after them");
    run_to(ROUND_PLAY);
    Test_Check(s_playing == TRACK_PACK && s_loops, "what it gives back is the arena music and not that of the Options");

    start_match(TRACK_PACK);
    open_options();
    take_retaliation(0);
    run_to(ROUND_PLAY);
    close_options();
    Test_Check(s_playing == TRACK_PACK && s_loops, "one that ran under the Options leaves no trace");
}

/** What the match asks for under the Options is what they give back, and a round that ends there keeps the menu music. */
static void check_options_give_back_the_latest(void) {
    start_match(TRACK_PACK);
    open_options();
    const int starts = s_starts;
    end_round();
    close_options();
    Test_Check(s_playing == MUSIC_TRACK_MENU && s_starts == starts, "the menu music plays on into the results, never started again");

    enum { TRIGGERED = 3 };
    start_match(TRACK_PACK);
    open_options();
    G_MusicPlay(TRIGGERED);
    close_options();
    Test_Check(s_playing == TRIGGERED && !s_loops, "a song that a trigger starts meanwhile returns in place of the older one");

    start_match(TRACK_PACK);
    G_MusicPlay(0);
    open_options();
    close_options();
    Test_Check(s_playing == 0, "a silent match gets its silence back");
}

/** The song of the match starts unheard behind the bay, although the fade of the menu music is not over yet. */
static void check_song_returns_unheard(void) {
    start_match(TRACK_PACK);
    open_options();
    G_PauseMusicFade();
    Test_Check(s_level == 0.0f && s_level_ms > 0, "the menu music fades on the way back");
    G_PauseMusicMatch();
    Test_Check(s_playing == TRACK_PACK && s_start_level == 0.0f, "the arena music starts at no gain at all");
    G_PauseReason(MOTECH_PAUSE_MENU, false);
}

/** A song that played to its end is silence, as on the cartridge: nothing saves it and nothing brings it back. */
static void check_song_that_ended(void) {
    enum { STINGER = 3 };
    start_match(TRACK_PACK);
    G_MusicPlay(STINGER);
    s_over = true;
    take_retaliation(0);
    Test_Check(s_playing != MUSIC_TRACK_RETALIATION, "a retaliation in a silent match is silent");
    run_to(ROUND_PLAY);
    Test_Check(s_starts > 0 && s_over, "and its end starts no song again");

    G_MusicPlay(STINGER);
    s_over = true;
    open_options();
    close_options();
    Test_Check(s_playing == 0, "nor do the Options");

    start_match(TRACK_PACK);
    retaliate(0);
    run_to(ROUND_FLIP);
    s_over = true;
    retaliate(1);
    Test_Check(!s_over, "a second retaliation starts a finished retaliation song again");
    run_to(ROUND_PLAY);
    Test_Check(s_playing == TRACK_PACK && s_loops, "and still gives the arena music back");
}

/** The picture of the intro stands in silence, since the bank has no song for it. */
static void check_intro_picture(void) {
    G_MusicPlay(MUSIC_TRACK_MENU);
    Session_SetMode7AudioState(&g_gameSession);
    Test_Check(s_playing == 0, "the music fades out behind the picture of the intro");
}

/** The camera of an intro stops the loops of a weapon, and the one behind the options of a paused match leaves them. */
static void check_flyover_loops(void) {
    start_match(TRACK_PACK);
    for (int i = 0; i < COM_SEAT_MAX; ++i) {
        s_players[i].runType = 1;
        s_players[i].firstHandle = 1;
        s_players[i].startupSoundNode = 2;
    }
    s_flying = 1;
    g_gameSession.simFrozen = 1;
    Playerai_StopInactivePlayerSounds((char *)&s_pool);
    Test_Check(s_players[0].firstHandle == 1 && s_players[0].startupSoundNode == 2, "a paused match keeps the loops of its weapons");
    g_gameSession.simFrozen = 0;
    Playerai_StopInactivePlayerSounds((char *)&s_pool);
    Test_Check(s_players[0].firstHandle == 0 && s_players[0].startupSoundNode == 0, "an intro stops them");
    s_flying = 0;
}

/** The start of a match starts the loop count over. */
void Game_LoopRestart(void) {
    Tick_Start();
}

/** The ticks of a match that the loop counts, one bit each, after a menu of some ticks. */
static uint64_t counted_ticks(int rate, int menu_ticks) {
    uint64_t due = 0;
    Tick_Start();
    for (int tick = 0; tick < menu_ticks; ++tick) {
        Tick_Next(rate);
    }
    start_match(0);
    for (int tick = 0; tick < 64; ++tick) {
        Tick_Next(rate);
        due |= (uint64_t)Tick_Counts() << (unsigned)tick;
    }
    return due;
}

/** Bots, effects and counters step by the loop count, so a match started one menu tick later must not shift them. */
static void check_start_tick(void) {
    static const int rates[] = {30, 50, 60, 75, 120, 144, 240};
    for (size_t i = 0; i < sizeof rates / sizeof *rates; ++i) {
        const uint64_t first = counted_ticks(rates[i], 0);
        for (int menu_ticks = 1; menu_ticks <= 17; ++menu_ticks) {
            Test_Check(counted_ticks(rates[i], menu_ticks) == first, "a match does not depend on the menu tick that starts it");
        }
    }
}

int main(void) {
    check_start_tick();
    g_tickSeconds = 1.0 / 30.0;
    check_arena_returns(0, MUSIC_TRACK_ARENA_FIRST + 6 % MUSIC_TRACK_ARENA_COUNT);
    check_arena_returns(TRACK_PACK, TRACK_PACK);
    check_second_retaliation();
    check_refused();
    check_round_ends_in_a_retaliation();
    check_options_over_a_retaliation();
    check_options_give_back_the_latest();
    check_song_returns_unheard();
    check_song_that_ended();
    check_intro_picture();
    check_flyover_loops();
    (void)printf("frag_tag_music: the arena music returns after a retaliation and the Options on cartridge and pack arenas\n");
    return 0;
}
