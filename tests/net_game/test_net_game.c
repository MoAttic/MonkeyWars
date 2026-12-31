/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The binding of a network match to the game, between a host with two players and a machine with two more, over UDP. The
 * match has five fighters in the slots 0, 1, 5, 6 and 7, so the numbers of the fighters and their slots differ. */
#include "COMMON/CHANNEL.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/NET_GAME.H"
#include "PORT/NET_SEAM.H"
#include "PORT/PLAYER_COMMAND.H"
#include "PORT/WORLD_SNAPSHOT.H"
#include "assets/pack_manifest.h"
#include "motech/status.h"
#include "net/net_service.h"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include "client/cl_runner_catalog.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include <arpa/inet.h>
#include <math.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

enum { STEP_HZ = 60 };
enum { SLOTS = 8, PEOPLE = 2, PLAYERS = 5, FIRE = 0x2000, FALLEN = 18, STANDING = 3, WAIT_SECONDS = 10 };

/* What the two processes tell each other. */
typedef struct Shared {
    atomic_int stage;                 /* of the host: what the guest checks next */
    atomic_int done;                  /* the last stage the guest has checked */
    float place[SLOTS][3];            /* of the host, at rest */
    float yaw[SLOTS];
    uint32_t first_draw;              /* the first number after the seed of the match */
    unsigned long long digest;
} Shared;

enum { STAGE_WALK = 1, STAGE_REST, STAGE_DEATH, STAGE_RETURN, STAGE_OVER };

static Shared *s_shared;
static SharedPlayer s_pool[SLOTS];
static AiController s_brains[SLOTS];
static GameplayCamera s_views[SLOTS];
static bool s_pending, s_playing;
static int s_round_ends; /* rounds asked to end */
static bool s_ending;    /* the last one has not ended yet */
static uint32_t s_draw;
static int s_humans, s_bots;

static double now(void) {
    struct timespec time;
    (void)clock_gettime(CLOCK_MONOTONIC, &time);
    return (double)time.tv_sec + (double)time.tv_nsec / 1e9;
}

/* ---- the stand in of the frontend and the arena ---- */

int Runner_MatchInPlay(void) { return s_playing; }
void Runner_CancelMatch(void) { s_pending = false; }
bool Runner_RequestRoundEnd(bool in_play, char *err, size_t err_size) {
    (void)err, (void)err_size;
    s_playing = false;
    s_round_ends += in_play;
    s_ending |= in_play;
    return in_play;
}
bool Runner_RoundEndWaiting(void) { return s_ending; }
int UI_ScreenTop(int layer) { return layer == UI_LAYER_MENU ? RUNNER_OWNER_MAIN_MENU : -1; }
bool Runner_RequestNetMatch(const Com_MatchSpec *spec, char *err, size_t err_size) {
    s_humans = spec->players;
    s_bots = spec->bots;
    s_pending = Com_MatchSpecValidate(spec, err, err_size);
    return s_pending;
}
int Pack_ContentManifest(Com_ContentManifest *out, char *why, size_t capacity) {
    static const char digits[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    (void)why, (void)capacity;
    *out = (Com_ContentManifest){.engine_version = "1.1.0", .net_protocol = 1};
    memcpy(out->sim_abi, digits, sizeof digits);
    out->packs = calloc(1, sizeof *out->packs);
    if (!out->packs)
        abort();
    out->pack_count = 1;
    out->packs[0] = (Com_ContentPack){.kind = COM_CONTENT_GAME, .id = "ragewars", .title = "ragewars"};
    memcpy(out->packs[0].gameplay, digits, sizeof digits);
    memcpy(out->packs[0].cosmetic, digits, sizeof digits);
    return MOTECH_OK;
}
void *Scene_FindFloorPolygon(Shared_World *world, CVector3 *place) { return (void)world, (void)place, NULL; }
void ContPad_BuildControllerState(void *input, SharedPlayer *player) {
    (void)input;
    const int pad = (int)((struct ControllerProfile *)player->controller - g_controllerProfiles);
    const bool walks = atomic_load(&s_shared->stage) == STAGE_WALK;
    Test_Check(pad >= 0 && pad < PEOPLE, "a seat reads a pad of its own machine");
    player->liftInput = walks ? 1.0f : 0.0f;
    player->strafe = walks && pad == 1 ? 0.5f : 0.0f;
    player->inputFlags = walks ? FIRE : 0;
    player->actionFlags = player->heldInput = 0;
}
int Player_SetPlayerState(SharedPlayer *player, void *body, s32 state) {
    (void)body;
    player->actionState = (s16)state;
    return 1;
}

/* The host returns a fighter to one place and the guest to another, so the place shows whose word stands. */
static bool s_hosts;
static int s_returns;
void Player_PlacePlayerForRound(SharedPlayer *player) {
    player->health = 100;
    player->lapTimer = 0;
    player->actionState = STANDING;
    player->actor.position0 = (CVector3){s_hosts ? -900.0f : 500.0f, 20.0f, 40.0f};
    s_returns++;
}

/* Seats the match as Quickmatch does: people from slot 0 up and bots from slot 7 down. */
static void load_match(void) {
    memset(g_gameSettings.playerSettings, 0, sizeof g_gameSettings.playerSettings);
    memset(s_pool, 0, sizeof s_pool);
    memset(s_views, 0, sizeof s_views);
    memset(&g_world, 0, sizeof g_world);
    Com_RngReseed(g_netSeam->seed);
    s_draw = motech_rng_next_u32(Com_RngSharedAuthority());
    for (int i = 0; i < s_humans; i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
    }
    for (int i = 0; i < s_bots; i++) {
        g_gameSettings.playerSettings[SLOTS - 1 - i].enabled = 1;
        g_gameSettings.playerSettings[SLOTS - 1 - i].locked = 1;
    }
    g_netSeam->seat();
    CPlayerPool *pool = &g_gameSession.menu[0];
    memset(pool, 0, sizeof *pool);
    pool->m_Players = s_pool;
    pool->count = SLOTS;
    GameplayCamera *last = NULL;
    memset(g_gameSession.players, 0, sizeof *g_gameSession.players);
    for (int slot = SLOTS - 1; slot >= 0; slot--) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[slot];
        SharedPlayer *player = &s_pool[slot];
        if (record->enabled == 0) {
            continue;
        }
        player->record = record;
        player->aiController = &s_brains[slot];
        player->computerControlled = record->locked;
        player->controller = (struct ControllerProfile *)g_botControllerProfile;
        if (record->locked == 0) {
            Test_Check(slot < PEOPLE, "a person sits in one of the first slots");
            player->controller = &g_controllerProfiles[slot % PEOPLE];
        }
        player->health = 100;
        player->actionState = STANDING;
        player->actor.position0.x = 300.0f * (float)slot;
        player->next = pool->m_ActiveList.head;
        pool->m_ActiveList.head = player;
        if (record->locked == 0 || record->watched != 0) {
            player->view = &s_views[slot];
            s_views[slot].next = last;
            last = &s_views[slot];
            g_gameSession.players->active.count++;
        }
    }
    g_gameSession.players->active.head = last;
    s_pending = false;
    s_playing = true;
}

void Game_Tick(GameSession *session, double fixed_dt) {
    (void)session;
    g_tickSeconds = fixed_dt;
    Game_AuthoredClockAdvance(fixed_dt);
    Game_AuthoredFrameNote(Game_AuthoredClockTake());
    const float scale = Game_StepScale(Game_StepUnits(fixed_dt)); /* the walk is told in authored frames */
    if (s_pending) {
        load_match();
    }
    if (!s_playing) {
        return;
    }
    for (SharedPlayer *player = g_gameSession.menu[0].m_ActiveList.head; player != NULL; player = player->next) {
        if (g_netSeam == NULL || !g_netSeam->command(player)) { /* a bot walks in a circle */
            const bool walks = atomic_load(&s_shared->stage) == STAGE_WALK;
            Player_CommandLook(player, walks ? 0.1 * scale : 0.0, 0.0);
            player->liftInput = walks ? 0.8f : 0.0f;
            Player_CommandPass(player);
        }
        double turn = 0.0, rise = 0.0;
        if (Player_CommandTakeLook(player, &turn, &rise)) {
            player->actor.yaw = (float)remainder(player->actor.yaw + turn, 6.283185307179586);
        }
        const float ahead = -4.0f * scale * player->liftInput, aside = -4.0f * scale * player->strafe;
        const float yaw = player->actor.yaw;
        player->actor.position1.x = ahead * sinf(yaw) + aside * cosf(yaw);
        player->actor.position1.z = ahead * cosf(yaw) - aside * sinf(yaw);
        player->actor.position0.x += player->actor.position1.x;
        player->actor.position0.z += player->actor.position1.z;
    }
    if (g_netSeam != NULL) {
        g_netSeam->follow();
    }
}

/* ---- the two machines ---- */

/* Runs the engine ticks of a machine in real time until a condition holds. */
static void run_until(bool (*holds)(void), const char *what) {
    const double end = now() + WAIT_SECONDS;
    double next = now();
    while (!holds()) {
        Test_Check(now() < end, what);
        const int wait = (int)ceil((next - now()) * 1000.0);
        if (wait > 0) {
            (void)poll(NULL, 0, wait);
        }
        next += 1.0 / STEP_HZ;
        if (!Net_GameTick(1.0 / STEP_HZ)) {
            Game_Tick(&g_gameSession, 1.0 / STEP_HZ);
        }
    }
}

static NetService *s_net;
static int s_steps_left;
static float s_walk_from; /* where a guest began to walk */

static NetStatus status(void) {
    NetStatus out = {0};
    if (Net_ServiceMatch(s_net) != NULL) {
        Net_MatchStatus(Net_ServiceMatch(s_net), &out);
    }
    return out;
}
static bool steps_passed(void) { return s_steps_left-- <= 0; }
/* Counts steps and no time, so a machine that stalls still does as much. */
static void run_for(double seconds) {
    s_steps_left = (int)(seconds * STEP_HZ);
    run_until(steps_passed, "steps pass");
}
/* A person is counted when the session seats it and drives the fighter from the next step on. */
static bool guest_is_back(void) { return s_pool[5].health == 100; }
static bool all_people(void) {
    return s_playing && status().people == 2 * PEOPLE && s_pool[5].computerControlled == 0 && s_pool[6].computerControlled == 0;
}
static bool guest_ready(void) { return atomic_load(&s_shared->done) >= atomic_load(&s_shared->stage); }
static bool host_moved_on(void) { return atomic_load(&s_shared->stage) > atomic_load(&s_shared->done); }
static bool left_alone(void) { return Net_ServiceMatch(s_net) == NULL; }

static void next_stage(int stage) {
    atomic_store(&s_shared->stage, stage);
    run_until(guest_ready, "the guest follows");
}

static NetService *open_net(void) {
    Com_RngReseed(getpid()); /* the two machines start from different numbers */
    return Net_GameOpen(NULL, STEP_HZ);
}

static void share_world(void) {
    for (int slot = 0; slot < SLOTS; slot++) {
        s_shared->place[slot][0] = s_pool[slot].actor.position0.x;
        s_shared->place[slot][1] = s_pool[slot].actor.position0.y;
        s_shared->place[slot][2] = s_pool[slot].actor.position0.z;
        s_shared->yaw[slot] = s_pool[slot].actor.yaw;
    }
    s_shared->digest = status().digest;
}

static bool guest_walked(void) {
    return fabsf(s_pool[5].actor.position0.z - s_walk_from) > 40.0f && s_pool[5].inputFlags == FIRE;
}
/* The last commands of a guest may come late, so the host tells its world until the guest stands in it. */
static bool guest_rests(void) {
    share_world();
    return guest_ready();
}

static void host(uint16_t port) {
    char error[NET_ERROR_BYTES] = "";
    NetHostOptions options = {.seed = 77, .name = "Hosta", .port = port, .local_only = true, .local_seats = PEOPLE,
                              .max_peers = 1, .max_players = PLAYERS, .snapshot_rate = 30};
    Com_MatchSpecDefault(&options.spec);
    s_hosts = true;
    s_net = open_net();
    Test_Check(s_net != NULL && Net_ServiceHost(s_net, &options, error, sizeof error), error);
    run_until(all_people, "both machines are in the match");
    s_shared->first_draw = s_draw;
    Test_Check(status().local_views == PEOPLE, "the host draws its own seats");
    Test_Check(s_pool[7].computerControlled == 1, "the guests took over the first two bots alone");
    s_walk_from = s_pool[5].actor.position0.z;
    atomic_store(&s_shared->stage, STAGE_WALK);
    run_until(guest_walked, "a guest walks and shoots on the host");
    run_until(guest_ready, "the guest saw its own fighter walk");
    atomic_store(&s_shared->stage, STAGE_REST);
    run_for(0.5);
    run_until(guest_rests, "the guest stands where the host has it");
    s_pool[5].health = 0;
    s_pool[5].actionState = FALLEN;
    const double fell_at = now();
    next_stage(STAGE_DEATH);
    /* The guest presses nothing and has no dialog here, so the host returns it when the time is up. */
    run_until(guest_is_back, "a dead guest returns");
    Test_Check(s_returns == 1, "the host returns it once");
    Test_Check(now() - fell_at > 2.3, "after the two and a half seconds of the death dialog, whatever the tick rate");
    next_stage(STAGE_RETURN);
    atomic_store(&s_shared->stage, STAGE_OVER);
    Net_GameClose();
}

static bool guest_in_match(void) { return s_playing && status().state == NET_STATE_JOINED && status().digest_checks > 5; }
static bool fell(void) { return s_pool[5].actionState == FALLEN && s_pool[5].health == 0; }
static bool returned(void) {
    return s_pool[5].actionState == STANDING && s_pool[5].health == 100 && fabsf(s_pool[5].actor.position0.x + 900.0f) < 1.0f;
}
static bool at_rest(void) {
    for (int slot = 0; slot < SLOTS; slot++) {
        const CVector3 at = s_pool[slot].actor.position0;
        if (g_gameSettings.playerSettings[slot].enabled &&
            (fabsf(at.x - s_shared->place[slot][0]) > 1.0f || fabsf(at.z - s_shared->place[slot][2]) > 1.0f)) {
            return false;
        }
    }
    return s_shared->digest != 0 && status().digest == s_shared->digest;
}

static void guest(uint16_t port) {
    char error[NET_ERROR_BYTES] = "";
    NetJoinOptions options = {.name = "Bert", .local_seats = PEOPLE, .predict = true};
    Test_Check(motech_net_address_parse("127.0.0.1", port, &options.address) == MOTECH_OK, "an address");
    s_net = open_net();
    Test_Check(s_net != NULL && Net_ServiceJoin(s_net, &options, error, sizeof error), error);
    run_until(guest_in_match, "the guest is in the match");
    Test_Check(status().local_views == PEOPLE && s_pool[5].view != NULL && s_pool[6].view != NULL && s_pool[0].view == NULL,
               "the guest draws its own two seats and nobody else");
    run_until(host_moved_on, "the host walks");
    Test_Check(s_draw == s_shared->first_draw, "both machines draw the same match");
    const float before = s_pool[5].actor.position0.z;
    run_for(0.15);
    Test_Check(fabsf(s_pool[5].actor.position0.z - before) > 1.0f, "the own fighter walks at once");
    atomic_store(&s_shared->done, STAGE_WALK);
    run_until(host_moved_on, "the host rests");
    run_until(at_rest, "every fighter ends where the host has it, with the digest of the host");
    atomic_store(&s_shared->done, STAGE_REST);
    run_until(fell, "a death arrives");
    atomic_store(&s_shared->done, STAGE_DEATH);
    run_until(returned, "a return arrives with its new place");
    Test_Check(s_returns == 1, "the guest starts its fighter afresh once");
    atomic_store(&s_shared->done, STAGE_RETURN);
    run_until(left_alone, "the match ends with its host");
    s_ending = false;
    Test_Check(!Net_GameTick(1.0 / STEP_HZ) && !s_playing && g_netSeam == NULL, "and the game is left");
    Net_GameClose();
}

static bool open_match(uint16_t port) {
    char error[NET_ERROR_BYTES] = "";
    NetHostOptions options = {.seed = 77, .name = "Hosta", .port = port, .local_only = true, .max_peers = 1,
                              .max_players = PLAYERS, .snapshot_rate = 30};
    Com_MatchSpecDefault(&options.spec);
    return Net_ServiceHost(s_net, &options, error, sizeof error);
}

/* A match is left at each point of its start, and a match of one player alone is never touched. */
static void leave_early(uint16_t port) {
    s_net = open_net();
    Test_Check(!open_match(port), "the round of the match before still ends");
    s_ending = false;
    s_round_ends = 0;
    Test_Check(!Net_GameTick(1.0 / STEP_HZ) && g_netSeam == NULL, "then the machine is free");
    Test_Check(open_match(port) && s_pending && Net_ServiceLeave(s_net), "a match that waits for the menu");
    Test_Check(!s_pending && g_netSeam == NULL && s_round_ends == 0, "is called back");

    Test_Check(open_match(port), "a match that loads");
    for (int slot = 0; slot < COM_SEAT_MAX; slot++) {
        g_gameSettings.playerSettings[slot].enabled = slot < PLAYERS;
    }
    g_netSeam->seat();
    s_pending = false;
    Test_Check(Net_ServiceLeave(s_net) && s_round_ends == 1, "ends as soon as it opens");
    Test_Check(g_netSeam != NULL && !Net_SeamShadow() && !g_netSeam->command(&s_pool[0]), "it opens at once, with bots alone");
    Test_Check(!open_match(port), "no other match starts over it");
    Test_Check(!Net_GameTick(1.0 / STEP_HZ) && g_netSeam != NULL, "it still loads");
    s_playing = true;
    Test_Check(!Net_GameTick(1.0 / STEP_HZ) && g_netSeam != NULL, "it opened, and its flight is skipped until the round ends");
    s_ending = false;
    Test_Check(!Net_GameTick(1.0 / STEP_HZ) && g_netSeam == NULL, "the round ended");

    Test_Check(!open_match(port) && s_playing && s_round_ends == 1, "a refused match leaves the one in play alone");
    s_playing = false;
    Test_Check(open_match(port), "the next match starts");
    g_netSeam->seat();
    s_pending = false;
    s_playing = true;
    Test_Check(Net_GameTick(1.0 / STEP_HZ) && Net_ServiceLeave(s_net) && s_round_ends == 2, "it is played and left");
    s_ending = false;
    Test_Check(!Net_GameTick(1.0 / STEP_HZ) && open_match(port), "one more starts");
    g_netSeam->seat();
    s_pending = false;
    s_playing = true;
    g_gameSettings.counters.state = 1;
    Test_Check(Net_GameTick(1.0 / STEP_HZ) && Net_ServiceLeave(s_net) && s_round_ends == 2 && g_netSeam == NULL,
               "a match left at its results asks for no other end");
    g_gameSettings.counters.state = 0;
    s_playing = false;
    char error[NET_ERROR_BYTES] = "";
    NetJoinOptions join = {.name = "Bert", .local_seats = PEOPLE};
    Test_Check(motech_net_address_parse("127.0.0.1", port, &join.address) == MOTECH_OK &&
                   Net_ServiceJoin(s_net, &join, error, sizeof error), error);
    Test_Check(!Net_GameTick(1.0 / STEP_HZ) && Net_ServiceMatch(s_net) != NULL, "a machine that played a match joins another");
    Net_GameClose();
}

int main(void) {
    struct sockaddr_in address = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t size = sizeof address;
    const int fd = socket(AF_INET, SOCK_DGRAM, 0);
    Test_Check(fd >= 0 && bind(fd, (const struct sockaddr *)&address, size) == 0 &&
                   getsockname(fd, (struct sockaddr *)&address, &size) == 0, "a free port");
    close(fd);
    const uint16_t port = ntohs(address.sin_port);
    s_shared = mmap(NULL, sizeof *s_shared, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    Test_Check(s_shared != MAP_FAILED, "memory for both");
    if (fflush(NULL) != 0)
        perror("fflush");
    const pid_t child = fork();
    Test_Check(child >= 0, "a process");
    if (child == 0) {
        guest(port);
        exit(0);
    }
    host(port);
    int status = 0;
    Test_Check(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0, "the guest agrees");
    leave_early(port);
    puts("net_game: ok");
    return 0;
}
