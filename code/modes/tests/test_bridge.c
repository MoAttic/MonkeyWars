/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real match start, team choice and player placement of the game with the bridge between them. The engine, the screens and
 * the spawn itself are faked. A team, dealt or chosen, has to pass both places of the match start that clear it. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ACHIEVE/ACHIEVE.H"
#include "COMMON/ACTIVE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/LEVEL_TRACK.H"
#include "COMMON/PLAYER_CALLS.H"
#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RESULTS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATERECAT91.H"
#include "COMMON/SCENE_CALLS.H"
#include "GAMEFLOW/SPAWN_MODEL_EFFECT.H"
#include "PORT/GAMEMODE_BRIDGE.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/MUSIC_TRACKS.H"
#include "PORT/NET_SEAM.H"
#include "PORT/PACK_AUDIO.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/TEAM_ASSIGN.H"
#include "audio/s_events.h"
#include "modes/mode_arrow.h"
#include "modes/mode_state.h"
#include "modes/modes.h"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "qcommon/com_rng.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "ui/ui_screen.h"

extern void Stage_StartConfiguredMatch(void);

enum { PEOPLE = 2, BOTS = 2, FIGHTERS = PEOPLE + BOTS, HEALTH = 100, NO_TEAM = 0xFF, STANDARD_KIND = 2, TEAM_KIND = 3 };

/** The seats of the match: people from 0 up, bots from 7 down, as Join_SeatJoinRequests seats them. */
static const int k_seats[FIGHTERS] = {0, 1, 7, 6};

struct Shared_Game g_gameSettings;
GameSession g_gameSession;
Shared_World g_world;
LevelGoal g_currentResultMode;
Preset *g_currentStagePreset;
s32 g_selectedLevelId;
struct Profile g_localPlayerProfiles[4];
float g_frameElapsedTime = 1.0f;
const NetSeam *g_netSeam; /* no network match */
struct PlayerJoinRequestEntry g_joinRequestEntries[JOIN_REQUESTS];

static SharedPlayer s_players[FIGHTERS];
static int s_placed[FIGHTERS];
static int s_ended;
static int s_runner_end;
static s32 s_draw;               /* what the random numbers of the game give */
static uint32_t s_arena_track;   /* the music of the pack arena, 0 for none */
static uint32_t s_arena_draw;    /* the draw that picked it */
static uint32_t s_track;         /* the music the match started */
static bool s_track_loops;

/* ---- the game around the match ---- */

unsigned char *SettingsStorage(void) { return (unsigned char *)&g_gameSettings; }
s32 Join_CountUsedSlots(void) { return BOTS; }
s32 Graphu64_NextRandom(void) { return s_draw; }
uint32_t Com_RngSharedEvent(void) { return 0; }
void Com_RngReseed(uint64_t seed) { (void)seed; }
void Com_RngHold(void) {}
s32 Random_GetStageTransitionResource(void) { return 0; }
void Match_StartMatchTransition(GameSession *session, s32 resource) {
    (void)session;
    (void)resource;
}
void Frontend_RequestScreenMode(s32 value) { (void)value; }
int S_MusicTrack(uint32_t track, float gain, bool loop) {
    (void)gain;
    s_track = track;
    s_track_loops = loop;
    return MOTECH_OK;
}
uint32_t G_PackArenaTrack(int32_t level, uint32_t draw) {
    s_arena_draw = draw;
    return level == g_selectedLevelId ? s_arena_track : 0;
}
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
void G_FrontendRequestClose(void);
void G_FrontendRequestClose(void) {}
Preset *Achieve_CopyPreset(s32 key, s32 row, s32 column) {
    (void)key;
    (void)row;
    (void)column;
    return nullptr;
}
s32 Random_AddStageOpponent(u8 *request);
s32 Random_AddStageOpponent(u8 *request) {
    (void)request;
    return -1;
}
void Runner_NoteStageOpponent(int kind, int control_mode, int shield) {
    (void)kind;
    (void)control_mode;
    (void)shield;
}
void Runner_CancelRoundEnd(void) { s_runner_end = RUNNER_END_NONE; }
int Runner_BotPilot(void) { return 0; }
int Runner_TakeRoundEnd(int kind) {
    const int taken = s_runner_end == kind;
    s_runner_end = taken ? RUNNER_END_NONE : s_runner_end;
    return taken;
}
s32 Menu_CountLiveNodes(void *head) {
    (void)head;
    return 0;
}
s32 Playerai_CountActivePlayers(char *object);
s32 Playerai_CountActivePlayers(char *object) {
    (void)object;
    return FIGHTERS;
}
void Playerai_EndRound(void *roundContext);
void Playerai_EndRound(void *roundContext) {
    (void)roundContext;
    g_gameSettings.counters.elapsed = 1;
    s_ended++;
}
s32 Player_GetLevelProgress(Profile *profile, s32 index) {
    (void)profile;
    (void)index;
    return 0;
}
void Player_ResetRespawnedPlayer(SharedPlayer *player) {
    player->health = HEALTH;
    player->record->counted = 0;
}
void Player_PlacePlayerAtSpawnPoint(struct SharedPlayer *player, s32 model, s32 scale, s32 reset);
void Player_PlacePlayerAtSpawnPoint(struct SharedPlayer *player, s32 model, s32 scale, s32 reset) {
    (void)model;
    (void)scale;
    (void)reset;
    s_placed[player - s_players]++;
}
s32 Player_SetPlayerState(SharedPlayer *player, void *stateContext, s32 state) {
    (void)player;
    (void)stateContext;
    (void)state;
    return 0;
}

/* ---- the arena: three start places on a line and one slot for a picture ---- */

static SceneEffect s_picture;
static int s_shown; /* how often a picture was put into the arena */

s32 Scene_FindPlacedObjectsByKey(void *world, s32 kind, s32 key, Shared_Placed *out, s32 max) {
    (void)world;
    (void)kind;
    (void)key;
    Test_Check(max >= 3, "the search has room");
    out[0] = (Shared_Placed){.pos = {.x = 0.0f}};
    out[1] = (Shared_Placed){.pos = {.x = 9000.0f}};
    out[2] = (Shared_Placed){.pos = {.x = 4000.0f}};
    return 3;
}
s32 Scene_FindModelIdIndex(struct Shared_World *world, s32 modelId) {
    (void)world;
    return modelId == MODE_ARROW_MODEL ? 5 : -1;
}
struct SceneEffect *SpawnModelEffect(struct EffectSlotPool *pool, s32 *referenceCounter, s32 modelId, CVector3 rotation,
                                     CVector3 position, struct Node75 *room, f32 initialLifetime) {
    (void)rotation;
    (void)room;
    Test_Check(modelId == MODE_ARROW_MODEL && initialLifetime == 0.0f, "the picture of the arrow stays");
    s_picture = (SceneEffect){.position = position, .counter = referenceCounter};
    ++*referenceCounter;
    pool->head = &s_picture;
    s_shown++;
    return &s_picture;
}
void RecycleGlobalEffectNode(SceneEffect *node) {
    --*(s32 *)node->counter;
    g_world.system11778.head = nullptr;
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
int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry;
    (void)name;
    *value = 0;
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

/* ---- the checks ---- */

/** Seats two people and two bots, links their players and starts the match of a kind. */
static void start_match(int kind) {
    IntrusiveList *active = &g_gameSession.menu[0].m_ActiveList;

    g_gameSettings.local = 1;
    for (int i = 0; i < FIGHTERS; i++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[k_seats[i]];
        *record = (Shared_PlayerSettingsRecord){.enabled = 1, .locked = i >= PEOPLE, .rank = NO_TEAM};
        s_players[i] = (SharedPlayer){.record = record, .health = HEALTH, .playerIndex = i};
        s_players[i].next = i + 1 < FIGHTERS ? &s_players[i + 1] : nullptr;
        s_placed[i] = 0;
    }
    active->head = &s_players[0];
    g_gameSession.menu[0].count = FIGHTERS;
    s_ended = 0;
    g_currentResultMode.kind = kind;
    Stage_StartConfiguredMatch();
}

/** One frame of the game. */
static bool frame(void) {
    return G_GameModeFrame(&g_gameSession.menu[0]);
}

/** A player falls by another, as the damage of the game records it. */
static void fall(int victim, int killer) {
    s_players[victim].health = 0;
    s_players[victim].record->counted = 1;
    s_players[victim].lastKiller = &s_players[killer];
    Test_Check(frame(), "the mode runs");
}

/** The team types of the cartridge start with the teams of character select, or with two when nobody chose. */
static void check_cartridge(void) {
    start_match(TEAM_KIND);
    Test_Check(g_gameSettings.playerSettings[0].rank == 0 && g_gameSettings.playerSettings[1].rank == 1 &&
                   g_gameSettings.counters.teams != 0, "nobody starts Team Blood Lust without a team");
    G_TeamsTake((const uint32_t[]){3, 2, 1, 0}, FIGHTERS, FIGHTERS);
    start_match(TEAM_KIND);
    for (int i = 0; i < FIGHTERS; i++) {
        Test_Check(g_gameSettings.playerSettings[i].rank == 3 - i, "a chosen team stands from the first frame");
    }
    G_TeamsClear();
    Test_Check(!frame() && G_GameModeMayEnter(&s_players[0]), "no mode runs");
    Player_PlacePlayerForRound(&s_players[0]);
    Test_Check(s_placed[0] == 1, "the cartridge places its players");
}

/** The start of a match starts the roles of its own type and ends those of the match before. */
static void check_roles(void) {
    enum { CAPTURE_KIND = 0, FRAG_TAG_KIND = 1 };
    start_match(FRAG_TAG_KIND);
    Test_Check(G_FragTagRuns() && !G_CaptureRuns() && g_gameSettings.counters.teams == 0 && !frame(),
               "Frag Tag starts its roles, and no mode runs");
    G_MonkeyMark(s_players[2].record);
    start_match(CAPTURE_KIND);
    Test_Check(G_CaptureRuns() && g_gameSettings.counters.teams != 0 && !G_IsHunted(s_players[2].record) && !frame(),
               "Capture the Flag starts without the monkey of the match before");
    Test_Check(G_FlagClaim(s_players[3].record) && G_GameModeMayEnter(&s_players[3]) && G_GameModeMayAttack(&s_players[3]),
               "the carrier may do all that the cartridge allows");
    start_match(Modes_KindOf("last-stand"));
    Test_Check(!G_CaptureRuns() && !G_FlagIsCarried() && frame(), "a mode has no roles of the cartridge");
}

/** A match plays the music of its pack arena in a loop, and the arena music of the game when the arena brings none. */
static void check_music(void) {
    s_draw = 6;
    start_match(TEAM_KIND);
    Test_Check(s_track == MUSIC_TRACK_RESULTS_FIRST + 6 % MUSIC_TRACK_RESULTS_COUNT && s_track_loops,
               "an arena without music plays a track of the game");
    s_arena_track = 0x10003;
    start_match(TEAM_KIND);
    Test_Check(s_track == s_arena_track && s_track_loops && s_arena_draw == 6, "a pack arena plays the track its draw picks");
    s_arena_track = 0;
    s_draw = 0;
}

/** Without teams nobody has one. */
static void check_solo(void) {
    const int kind = Modes_KindOf("last-stand");

    G_TeamsClear();
    Test_Check(G_TeamsCount() == 0, "no teams were chosen");
    start_match(kind);
    Test_Check(g_gameSettings.counters.teams == 0 && g_gameSettings.counters.mode == 0, "no teams and no frag limit");
    for (int i = 0; i < FIGHTERS; i++) {
        Test_Check(s_players[i].record->rank == NO_TEAM, "a fighter alone has no team");
    }
    Test_Check(g_gameSettings.counters.timeLimit == (float)(Modes_Values(kind)[1] * MODE_HOST_TICKS),
               "the clock of the game shows the round");
}

/** In a team match each fighter has the team it chose. */
static void check_teams(void) {
    const int kind = Modes_KindOf("last-stand");

    G_TeamsTake((const uint32_t[]){0, 1, 0, 1}, FIGHTERS, FIGHTERS);
    Test_Check(G_TeamsCount() == 2, "two teams");
    start_match(kind);
    Test_Check(g_gameSettings.counters.teams != 0, "a team match");
    for (int i = 0; i < FIGHTERS; i++) {
        Test_Check(s_players[i].record->rank == i % 2, "a chosen team passes the start");
    }
    G_TeamsTake((const uint32_t[]){1, 1, 0, 1}, FIGHTERS, FIGHTERS);
    start_match(kind);
    Test_Check(s_players[0].record->rank == 1 && s_players[1].record->rank == 1 && s_players[2].record->rank == 0,
               "and so does another choice");
    g_gameSettings.playerSettings[5] = (Shared_PlayerSettingsRecord){.enabled = 1, .locked = 1, .rank = NO_TEAM};
    g_currentResultMode.kind = kind;
    Stage_StartConfiguredMatch();
    Test_Check(g_gameSettings.counters.teams == 0 && s_players[0].record->rank == NO_TEAM,
               "a fighter the menu never saw makes a match without teams");
    g_gameSettings.playerSettings[5] = (Shared_PlayerSettingsRecord){0};
    G_TeamsClear();
    Test_Check(G_TeamsCount() == 0, "the teams are gone");
}

/** A whole match: the fallen stay out against the respawn of the game, rounds follow each other and the match ends once. */
static void check_match(void) {
    const int kind = Modes_KindOf("last-stand");
    const int32_t rounds = Modes_Values(kind)[0];

    start_match(kind);
    Test_Check(frame(), "the mode runs");
    for (int32_t round = 1; round <= rounds; round++) {
        fall(1, 0);
        Player_PlacePlayerForRound(&s_players[1]);
        Test_Check(s_players[1].health == 0, "the game cannot bring a fallen player back");
        Player_PlacePlayerForRound(&s_players[0]);
        fall(2, 0);
        fall(3, 0);
        Test_Check(s_players[0].record->score == round && s_players[1].record->score == 0, "the score is the rounds won");
        Test_Check(s_ended == (round == rounds), "the last round ends the match");
        for (int i = 0; round < rounds && i <= MODE_HOST_PAUSE; i++) {
            Test_Check(frame(), "the mode waits for the next round");
        }
        for (int i = 0; round < rounds && i < FIGHTERS; i++) {
            Test_Check(s_placed[i] == round && s_players[i].health == HEALTH, "each new round places every player once");
        }
    }
    Test_Check(frame() && s_ended == 1, "an ended match does not end again");
    start_match(STANDARD_KIND);
    Test_Check(!frame(), "a match type of the cartridge forgets the mode");
}

/** In Arsenal of War the game hands out the weapon of the step, and only that mode keeps weapons on the ground. */
static void check_weapons(void) {
    const ModeHostSetup setup = {.mode = &g_mode_arsenal_of_war,
                                 .values = (const int32_t[]){20, 0},
                                 .markers = MOTECH_GAME_MARKER_SPAWN_FFA,
                                 .seated = {true, true},
                                 .team = {MOTECH_GAME_TEAM_NONE, MOTECH_GAME_TEAM_NONE}};
    const Shared_PlayerSettingsRecord *record = s_players[1].record;

    start_match(Modes_KindOf("last-stand"));
    Test_Check(G_GameModeWeapon(record) == -1 && G_GameModeMayTakeWeapons(&s_players[1]) &&
                   G_GameModeMayAttack(&s_players[1]),
               "Last Stand leaves the weapons to the player");
    Test_Check(ModeHost_Start(&g_mode_host, &setup) == MOTECH_OK, "Arsenal of War starts");
    Test_Check(!G_GameModeMayTakeWeapons(&s_players[1]) && G_GameModeMayAttack(&s_players[1]), "nobody takes weapons");
    Test_Check(G_GameModeWeapon(record) == 0, "the first weapon is the Warhammer");
    g_mode_host.seats[1].tier = 1;
    Test_Check(G_GameModeWeapon(record) == 3 && G_GameModeWeapon(s_players[0].record) == 0, "a step is of one seat");
    g_mode_host.seats[1].tier = 19;
    Test_Check(G_GameModeWeapon(record) == 18, "a seat past the last step keeps the last weapon");
    g_mode_host.seats[1].flags |= MOTECH_GAME_SEAT_RESTRICT_ATTACK;
    Test_Check(!G_GameModeMayAttack(&s_players[1]) && G_GameModeMayAttack(&s_players[0]), "a bound seat may not attack");
    start_match(STANDARD_KIND);
    Test_Check(G_GameModeWeapon(record) == -1 && G_GameModeMayTakeWeapons(&s_players[1]), "the cartridge kinds are free");
}

/** The arrow lies in the middle of the arena, follows its holder, falls with it and is no item to collect. */
static void check_arrow(void) {
    const int32_t shown = s_shown;

    start_match(Modes_KindOf("golden-arrow"));
    for (int i = 0; i < FIGHTERS; i++) {
        s_players[i].actor.position0 = (CVector3){.x = 9000.0f, .y = 0.0f, .z = 500.0f * (float)i};
    }
    Test_Check(frame() && s_shown == shown + 1 && s_picture.position.x == 4000.0f, "the arrow lies at the middle start place");
    Test_Check(G_GameModeOwnsItem(MODE_ARROW_MODEL) && !G_GameModeOwnsItem(1), "nobody collects its picture");
    Test_Check(frame() && s_shown == shown + 1, "one picture is enough");
    s_players[1].actor.position0 = (CVector3){.x = 4050.0f};
    Test_Check(frame() && !G_GameModeMayAttack(&s_players[1]) && G_GameModeMayAttack(&s_players[0]),
               "who reaches the arrow holds it and cannot shoot");
    Test_Check(g_world.system11778.head == nullptr, "a held arrow lies nowhere");
    s_players[1].actor.position0 = (CVector3){.x = 7000.0f};
    Test_Check(frame(), "the holder walks on");
    fall(1, 0);
    Test_Check(s_shown == shown + 2 && s_picture.position.x == 7000.0f, "the arrow lies where its holder fell");
    Test_Check(G_GameModeMayAttack(&s_players[1]), "the fallen holder is free");
    start_match(STANDARD_KIND);
    Test_Check(!G_GameModeOwnsItem(MODE_ARROW_MODEL), "Capture the Flag keeps its flag");
}

/** The scenario runner can end a match of a mode as it ends one of the cartridge. */
static void check_runner_end(void) {
    start_match(Modes_KindOf("last-stand"));
    s_runner_end = RUNNER_END_TIME_UP;
    Test_Check(frame() && s_ended == 1, "the runner ends the match");
}

int main(void) {
    check_cartridge();
    check_roles();
    check_music();
    check_solo();
    check_teams();
    check_match();
    check_weapons();
    check_arrow();
    check_runner_end();
    return 0;
}
