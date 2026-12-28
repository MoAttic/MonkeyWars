/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One machine of the proof: the engine console with the real commands and cvars, and a world of real fighter records that
 * move by the real move commands. The bots and the seats walk while proof_move is 1. */
#include "net_proof.h"

#include "COMMON/CHANNEL.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/PLAYER_COMMAND.H"
#include "PORT/WORLD_SNAPSHOT.H"
#include "motech/engine.h"
#include "motech/shared_random.h"
#include "motech/status.h"
#include "net/net_service.h"
#include "qcommon/com_rng.h"
#include "sys/sys_commands.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "sys/sys_public.h"

#include <errno.h>
#include <math.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { FIRE = 0x2000, LINE_BYTES = 512, HEALTH = 100 };

typedef struct ViewTuning {
    f32 yawScale, yawRate, pitchRate, pitchScale, downScale, upScale;
} ViewTuning;

extern void Player_UpdateViewAngles(SharedPlayer *player, LevelActor *body, ViewTuning *tuning, f32 frameStep);
extern float g_frameElapsedTime;

static SharedPlayer s_players[NET_PLAYERS_MAX];
static Shared_PlayerSettingsRecord s_records[NET_PLAYERS_MAX];
static AiController s_brains[NET_PLAYERS_MAX];
static struct ControllerProfile s_elsewhere; /* no pad of this machine */
static GameplayCamera s_views[NET_LOCAL_SEATS_MAX];
static uint32_t s_fighters;
static uint64_t s_people; /* the fighters that people drive, on the host */
static MoTechEngine *s_engine;
static MoTechSharedRandom s_shared;
static int s_output;
static bool s_quit;

/* What moves a fighter ahead of the host: the same bytes on every machine. */
typedef struct Mover {
    float place[3];
    float yaw, pitch;
} Mover;
static_assert(sizeof(Mover) == 5 * sizeof(float), "a mover holds no padding");

static void print_line(void *user, const char *text) {
    (void)user;
    char line[LINE_BYTES];
    const int length = snprintf(line, sizeof line, "%s\n", text);
    for (int at = 0; at < length;) {
        const ssize_t written = write(s_output, line + at, (size_t)(length - at));
        if (written < 0 && errno != EINTR) {
            exit(3); /* the test is gone */
        }
        at += written > 0 ? (int)written : 0;
    }
}

static void print_console(void *user, const char *line) {
    (void)user;
    motech_console_print(motech_engine_console(s_engine), line);
}

/* ---- the world ---- */

static void build_world(uint32_t players, const MoTechParticipantId *seats, uint32_t views) {
    memset(s_players, 0, sizeof s_players);
    memset(s_records, 0, sizeof s_records);
    memset(s_views, 0, sizeof s_views);
    memset(&g_world, 0, sizeof g_world);
    CPlayerPool *pool = &g_gameSession.menu[0];
    memset(pool, 0, sizeof *pool);
    Player_CommandReset();
    s_fighters = players;
    s_people = 0;
    for (uint32_t i = 0; i < players; i++) {
        s_players[i].record = &s_records[i];
        s_players[i].controller = &s_elsewhere;
        s_players[i].aiController = &s_brains[i];
        s_players[i].computerControlled = 1; /* until a person drives it */
        s_players[i].health = HEALTH;
        s_players[i].actor.position0.x = 200.0f * (float)i;
        s_players[i].actor.team = (s8)(i % 2);
        s_players[i].next = i + 1 < players ? &s_players[i + 1] : NULL;
    }
    pool->m_Players = s_players;
    pool->count = (s32)players;
    pool->m_ActiveList.head = s_players;
    /* The views of this machine and of nobody else, in the list that the cameras of the game draw from. */
    struct ScreenMessageOwner *cameras = g_gameSession.players;
    memset(cameras, 0, sizeof *cameras);
    for (uint32_t i = 0; i < views; i++) {
        s_players[seats ? seats[i] : i].view = &s_views[i];
        s_views[i].next = i + 1 < views ? &s_views[i + 1] : NULL;
    }
    cameras->active.head = views ? (void *)&s_views[0] : NULL;
    cameras->active.count = (s32)views;
}

static bool world_start(void *self, const Com_MatchSpec *spec, uint32_t players, uint32_t views, uint64_t seed, char *error,
                        size_t size) {
    (void)self, (void)spec, (void)error, (void)size, (void)seed;
    build_world(players, NULL, views);
    return true;
}

static bool world_enter(void *self, const Com_MatchSpec *spec, const char *content, uint32_t players, uint64_t seed,
                        const MoTechParticipantId *seats, uint32_t views, char *error, size_t size) {
    (void)self, (void)spec, (void)error, (void)size, (void)content, (void)seed;
    build_world(players, seats, views);
    return true;
}

static void world_leave(void *self) {
    (void)self;
    build_world(0, NULL, 0);
}

static void world_drive(void *self, MoTechParticipantId fighter, bool person) {
    (void)self;
    s_people = person ? s_people | UINT64_C(1) << fighter : s_people & ~(UINT64_C(1) << fighter);
    s_players[fighter].computerControlled = !person;
}

static bool walking(void) {
    const MoTechCvar *cvar = motech_cvar_find(motech_engine_cvars(s_engine), "proof_move");
    return cvar && cvar->integer != 0;
}

/* The input of a fighter at a step: a walk, a turn by the look of a mouse and a shot now and then. */
static void feed(SharedPlayer *player, uint32_t who, uint64_t tick) {
    const double phase = (double)tick * 0.05 + (double)who;
    const bool walks = walking();
    player->strafe = walks ? (float)sin(phase) : 0.0f;
    player->liftInput = walks ? (float)cos(phase * 0.7) : 0.0f;
    player->inputFlags = walks && tick % 20 < 10 ? FIRE : 0;
    player->actionFlags = walks && tick % 20 == 0 ? FIRE : 0;
    player->heldInput = 0;
    Player_CommandLook(player, walks ? 0.04 * cos(phase) : 0.0, walks ? 0.01 * sin(phase * 0.5) : 0.0);
}

static int world_read_seat(void *self, uint32_t seat, MoTechParticipantId fighter, uint64_t tick, MoTechMoveCmd *out) {
    (void)self, (void)seat;
    /* The input fields belong to the step, so a seat reads into a copy of its fighter. */
    static SharedPlayer pads[NET_PLAYERS_MAX];
    pads[fighter].actor.yaw = s_players[fighter].actor.yaw;
    pads[fighter].pitch = s_players[fighter].pitch;
    feed(&pads[fighter], fighter, tick);
    Player_CommandRead(&pads[fighter], out);
    return MOTECH_OK;
}

/* The one move of the world: the host steps with it and a joined machine predicts with it. */
static void move(SharedPlayer *player) {
    ViewTuning tuning = {1.0f, 0.1f, 0.1f, 1.0f, -1.0f, 1.2f};
    Player_UpdateViewAngles(player, &player->actor, &tuning, 0.5f);
    const float speed = 6.0f;
    const float along = player->liftInput * speed, across = player->strafe * speed;
    player->actor.position1.x = across * cosf(player->actor.yaw) + along * sinf(player->actor.yaw);
    player->actor.position1.z = along * cosf(player->actor.yaw) - across * sinf(player->actor.yaw);
    player->actor.position0.x += player->actor.position1.x;
    player->actor.position0.z += player->actor.position1.z;
}

static int world_step(void *self, const MoTechSimInput *input) {
    (void)self;
    if (input->participants != s_people) {
        return MOTECH_ERR_CONTRACT; /* the match and the world disagree about who plays */
    }
    for (uint32_t i = 0; i < s_fighters; i++) {
        SharedPlayer *player = &s_players[i];
        if (input->participants & UINT64_C(1) << i) {
            Player_CommandApply(player, &input->cmds[i]);
        } else {
            feed(player, i + 100, input->tick); /* a bot */
            Player_CommandPass(player);
        }
        move(player);
        if (((uint32_t)player->actionFlags & (uint32_t)FIRE) != 0u) {
            player->health = player->health > 1 ? player->health - 1 : HEALTH;
        }
    }
    return MOTECH_OK;
}

static int world_show(void *self, const MoTechTickTime *time, const MoTechEntityView *views, int count) {
    (void)self, (void)time;
    for (int i = 0; i < count; i++) {
        const MoTechEntityView *view = &views[i];
        if (view->entity.entity_class != WORLD_CLASS_FIGHTER || view->entity.id >= s_fighters ||
            s_players[view->entity.id].view != NULL) {
            continue; /* the own fighters are predicted */
        }
        const WorldFighterState *from = view->older, *to = view->newer;
        SharedPlayer *player = &s_players[view->entity.id];
        player->actor.position0.x = from->position[0] + (to->position[0] - from->position[0]) * view->blend;
        player->actor.position0.z = from->position[2] + (to->position[2] - from->position[2]) * view->blend;
        player->health = to->health;
    }
    return MOTECH_OK;
}

static uint64_t world_fighters(void *self) {
    (void)self;
    return (UINT64_C(1) << s_fighters) - 1;
}

static uint32_t world_views(void *self) {
    (void)self;
    uint32_t count = 0;
    for (const GameplayCamera *view = g_gameSession.players->active.head; view != NULL; view = view->next) {
        count++;
    }
    return count;
}

static uint64_t world_digest(void *self) {
    (void)self;
    return World_SnapshotDigest();
}

/* ---- the prediction ---- */

static int sim_step_world(void *self, const MoTechSimInput *input) {
    (void)self, (void)input;
    return MOTECH_ERR_UNSUPPORTED; /* the match steps the world through NetWorld */
}

static int sim_save(void *self, MoTechParticipantId id, void *state) {
    (void)self;
    const SharedPlayer *player = &s_players[id];
    const Mover mover = {{player->actor.position0.x, player->actor.position0.y, player->actor.position0.z},
                         player->actor.yaw, player->pitch};
    memcpy(state, &mover, sizeof mover);
    return MOTECH_OK;
}

static int sim_load(void *self, MoTechParticipantId id, const void *state) {
    (void)self;
    Mover mover;
    memcpy(&mover, state, sizeof mover);
    SharedPlayer *player = &s_players[id];
    player->actor.position0 = (CVector3){mover.place[0], mover.place[1], mover.place[2]};
    player->actor.yaw = mover.yaw;
    player->pitch = mover.pitch;
    return MOTECH_OK;
}

static int sim_step_move(void *self, MoTechParticipantId id, const MoTechMoveCmd *command, void *state) {
    static SharedPlayer ahead[NET_PLAYERS_MAX];
    (void)self;
    SharedPlayer *player = &ahead[id];
    Mover mover;
    memcpy(&mover, state, sizeof mover);
    player->record = &s_records[id];
    player->controller = &s_elsewhere;
    player->actor.position0 = (CVector3){mover.place[0], mover.place[1], mover.place[2]};
    player->actor.yaw = mover.yaw;
    player->pitch = mover.pitch;
    Player_CommandApply(player, command);
    move(player);
    mover = (Mover){{player->actor.position0.x, player->actor.position0.y, player->actor.position0.z}, player->actor.yaw,
                    player->pitch};
    memcpy(state, &mover, sizeof mover);
    return MOTECH_OK;
}

static MoTechSharedRandom *sim_random(void *self) {
    (void)self;
    return &s_shared;
}

static const MoTechSimOps s_sim = {
    .table = {(uint32_t)sizeof(MoTechSimOps), (MOTECH_ABI_MAJOR << 16U) | MOTECH_ABI_MINOR},
    .capabilities = MOTECH_SIM_CAP_STEP_WORLD | MOTECH_SIM_CAP_STEP_MOVE | MOTECH_SIM_CAP_PARTICIPANT_STATE |
                    MOTECH_SIM_CAP_SHARED_RANDOM,
    .participant_state_bytes = sizeof(Mover),
    .step_world = sim_step_world,
    .step_move = sim_step_move,
    .participant_save = sim_save,
    .participant_load = sim_load,
    .shared_random = sim_random,
};

/* ---- the program ---- */

static double seconds(void *user) {
    (void)user;
    return (double)Sys_Nanoseconds() / 1e9;
}

static int no_cheat(int index) { return (void)index, 0; }
static void set_no_cheat(int index, int on) { (void)index, (void)on; }
static int no_total(void) { return 0; }
static void unlock_no_cheat(void) {}
static bool no_profile(void *context, int seat) { return (void)context, (void)seat, false; }
static bool no_award(void *context, int profile, Com_AwardBank bank, int index) {
    return (void)context, (void)profile, (void)bank, (void)index, false;
}
static void set_no_award(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    (void)context, (void)profile, (void)bank, (void)index, (void)on;
}

static void quit_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console, (void)user, (void)argc, (void)argv;
    s_quit = true;
}

/* Runs the complete lines that arrived. Gives false once the input has ended. */
static bool run_lines(int input, char *pending, size_t *held) {
    const ssize_t length = read(input, pending + *held, LINE_BYTES - 1 - *held);
    if (length <= 0) {
        return length < 0 && errno == EINTR;
    }
    *held += (size_t)length;
    pending[*held] = '\0';
    for (char *end = strchr(pending, '\n'); end != NULL; end = strchr(pending, '\n')) {
        *end = '\0';
        (void)motech_console_exec(motech_engine_console(s_engine), pending);
        *held -= (size_t)(end + 1 - pending);
        memmove(pending, end + 1, *held + 1);
    }
    return *held < LINE_BYTES - 1;
}

int Proof_Machine(int input, int output) {
    static char pending[LINE_BYTES];
    size_t held = 0;
    s_output = output;
    s_engine = motech_engine_create(NULL);
    if (s_engine == NULL || Sys_CvarsRegister(motech_engine_cvars(s_engine)) != MOTECH_OK ||
        Sys_CommandCvarsRegister(motech_engine_cvars(s_engine)) != MOTECH_OK ||
        motech_cvar_register(motech_engine_cvars(s_engine), "proof_move", "0", 0) == NULL) {
        return 4;
    }
    Sys_EngineBind(s_engine);
    Com_RngReseed(1);
    motech_console_set_output(motech_engine_console(s_engine), print_line, NULL);
    const NetMachine machine = {
        .world = {.sim = &s_sim,
                  .replication = World_ReplicationOps(),
                  .start = world_start,
                  .enter = world_enter,
                  .leave = world_leave,
                  .drive = world_drive,
                  .read_seat = world_read_seat,
                  .step = world_step,
                  .show = world_show,
                  .fighters = world_fighters,
                  .views = world_views,
                  .digest = world_digest,
                  .digest_of = World_SnapshotDigestOf},
        .clock = seconds,
        .print = print_console,
        .step_rate = {PROOF_STEPS, MOTECH_NS_PER_SECOND},
    };
    NetService *net = Net_ServiceCreate(&machine);
    static const Com_AwardStore awards = {no_profile, no_award, set_no_award};
    static const SysCheatOps cheats = {1, no_cheat, set_no_cheat, no_cheat, no_total, no_cheat, unlock_no_cheat};
    const SysCommandHooks hooks = {.awards = &awards, .cheats = &cheats, .net = net};
    if (net == NULL || Sys_CommandsRegister(s_engine, &hooks) != MOTECH_OK) {
        return 5;
    }
    (void)motech_console_unregister(motech_engine_console(s_engine), "quit");
    (void)motech_console_register(motech_engine_console(s_engine), "quit", quit_command, NULL, "quit");
    print_line(NULL, "ready");

    double next = seconds(NULL);
    while (!s_quit) {
        const int wait = (int)fmax(0.0, ceil((next - seconds(NULL)) * 1000.0));
        struct pollfd lines = {.fd = input, .events = POLLIN};
        if (poll(&lines, 1, wait) > 0 && !run_lines(input, pending, &held)) {
            break;
        }
        if (seconds(NULL) < next) {
            continue;
        }
        next += 1.0 / PROOF_STEPS;
        Net_ServiceFrame(net);
        (void)Net_ServiceStep(net);
    }
    Net_ServiceDestroy(net);
    Sys_CommandsUnregister(s_engine);
    Sys_EngineBind(NULL);
    motech_engine_destroy(s_engine);
    return 0;
}
