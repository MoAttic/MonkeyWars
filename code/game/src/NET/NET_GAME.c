/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The world of a network match in the full game: PORT/NET_SEAM.H tells the two roles. */
#include "PORT/NET_GAME.H"
#include "PORT/PACK_ARMS.H"
#include "WEAPONS/WEAPON_RACK.H"

#include <math.h>
#include <stdint.h>
#include "qcommon/com_format.h"
#include <stdlib.h>
#include <string.h>

#include "assets/pack_manifest.h"
#include "client/cl_runner_catalog.h"
#include "client/cl_runner_match.h"
#include "input/in_look.h"
#include "motech/pack.h"
#include "motech/shared_random.h"
#include "motech/status.h"
#include "net/net_service.h"
#include "qcommon/com_content.h"
#include "qcommon/com_identity.h"
#include "sys/sys_public.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

#include "COMMON/CHANNEL.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_LOOP.H"
#include "PORT/MOUSE_LOOK.H"
#include "PORT/NET_SEAM.H"
#include "PORT/PLAYER_COMMAND.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/WORLD_SNAPSHOT.H"

extern void ContPad_BuildControllerState(void *input, void *player);
extern void ContPad_InitControllerInput(void *input, void *controller);
extern void Player_PlacePlayerForRound(SharedPlayer *player);
extern s32 Player_SetPlayerState(SharedPlayer *player, void *body, s32 state);
extern void *Scene_FindFloorPolygon(Shared_World *world, CVector3 *place);

enum {
    ERROR_BYTES = 256,
    PLACES = 512, /* the steps whose own places are kept, over 2 seconds at the fastest tick rate */
    HELD = 16,   /* from this action state on a fighter dies, lies, is stunned or waits, and its input moves nothing */
    FALLEN = 18, /* the action state of a dead fighter that waits for its return */
    RETURN_FRAMES = 76, /* the wait of the killed by overlay in thirtieths, after which a fighter returns by itself */
    PRESS_FRAMES = 20   /* about the time that overlay takes to open. A press after it returns the fighter at once */
};

/* A shadow lets a fighter walk by its own code and pulls it to the host: whole past this distance, else a share an authored frame. */
static constexpr float SNAP_DISTANCE = 200.0f, PULL_SHARE = 0.25f, NEAR_ENOUGH = 0.5f;
static constexpr double RADIANS = 6.283185307179586 / 4294967296.0;

/* What a snapshot carries of the own fighters: the same bytes on every machine. */
typedef struct Mover {
    float place[3];
    float yaw, pitch;
} Mover;
static_assert(sizeof(Mover) == 5 * sizeof(float), "a mover holds no padding");

/* One own place after a step. */
typedef struct Place {
    uint32_t tick;
    bool known;
    float at[3];
} Place;

/* One fighter of the match. */
typedef struct Fighter {
    int slot;                /* its player settings slot, which is its place in the player pool */
    int seat;                /* its seat on this machine, below 0 for none */
    float error[3];          /* client: what the own place lacks to that of the host */
    MoTechMoveCmd command;   /* host: of this step. Client: of the own seat, sent last */
    WorldFighterState shown; /* client: what the host said, at the time shown */
    Place places[PLACES];    /* client: of the own seats */
    bool person;             /* host: a person drives it */
    bool seen;               /* client: shown holds a word of the host */
} Fighter;

static NetService *s_service;
static MoTechConsole *s_console;
static NetSeam s_seam;
static Fighter s_fighters[NET_PLAYERS_MAX];
static uint32_t s_players; /* fighters of the match, 0 without one */
static bool s_seated;      /* the player settings of the match are filled */
static bool s_played;      /* the match was in play */
static bool s_stepped;     /* the match ran the game tick */
static double s_dt;
static int s_stepHz;       /* world steps a second, one an engine tick */
static char *s_content;    /* the content header of this machine as text */
static struct ControllerProfile s_noPad;

/* ---- fighters and slots ---- */

static bool in_play(void) {
    const bool seated = s_players != 0 && s_seated;
    return seated && Runner_MatchInPlay() != 0 && g_gameSession.menu[0].m_Players != NULL;
}

static SharedPlayer *player_of(uint32_t fighter) {
    if (!in_play() || fighter >= s_players) {
        return NULL;
    }
    CPlayerPool *pool = &g_gameSession.menu[0];
    const int slot = s_fighters[fighter].slot;
    return slot < pool->count ? &((SharedPlayer *)pool->m_Players)[slot] : NULL;
}

static Fighter *fighter_of(const SharedPlayer *player) {
    const ptrdiff_t slot = player - (const SharedPlayer *)g_gameSession.menu[0].m_Players;
    for (uint32_t i = 0; i < s_players; i++) {
        if (s_fighters[i].slot == slot) {
            return &s_fighters[i];
        }
    }
    return NULL;
}

/* ---- the seam ---- */

/* The fighters take the enabled player settings slots in rising order, so every machine numbers them alike. On a joined
 * machine the host's own people are guests, and the views go to the seats of this machine. */
static void seat_fighters(void) {
    uint32_t next = 0;
    for (int slot = 0; slot < COM_SEAT_MAX && next < s_players; slot++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[slot];
        if (record->enabled != 1) {
            continue;
        }
        if (s_seam.shadow) {
            record->locked = 1;
            record->watched = s_fighters[next].seat >= 0;
        }
        s_fighters[next++].slot = slot;
    }
    s_seated = next == s_players;
}

/* Gives a fighter the pad and the settings of the seat that plays it, or no pad. */
static void hold_pad(SharedPlayer *player, int seat) {
    struct ControllerProfile *pad = seat >= 0 ? &g_controllerProfiles[seat] : &s_noPad;
    if (player->controller == pad) {
        return;
    }
    ContPad_InitControllerInput(player->tuning, pad);
    if (seat < 0) {
        return;
    }
    Shared_PlayerSettingsRecord *record = (Shared_PlayerSettingsRecord *)player->record;
    const u8 *setting = g_localPlayerProfiles[seat].setting;
    record->profileMode = (s8)setting[0];
    record->pitchMode = setting[1];
    record->yawSensitivity = setting[2];
    record->sensitivity = setting[3];
    record->controllerFlag = setting[4];
}

/* The input a shadow gives a fighter of another machine: the buttons the host saw held, and a walk along its velocity. */
static void play_shown(SharedPlayer *player, const Fighter *fighter) {
    const WorldFighterState *shown = &fighter->shown;
    const float yaw = player->actor.yaw;
    const float speed = hypotf(shown->velocity[0], shown->velocity[2]);
    const bool walks = fighter->seen && speed > NEAR_ENOUGH;
    const u32 held = fighter->seen ? shown->buttons : 0u;
    player->actionFlags = (s32)(held & ~(u32)player->inputFlags);
    player->inputFlags = (s32)held;
    player->heldInput = 0;
    player->stick = player->pitchInput = 0.0f;
    /* A fighter walks against the axis its yaw names. */
    player->liftInput = walks ? -(shown->velocity[0] * sinf(yaw) + shown->velocity[2] * cosf(yaw)) / speed : 0.0f;
    player->strafe = walks ? (shown->velocity[2] * sinf(yaw) - shown->velocity[0] * cosf(yaw)) / speed : 0.0f;
}

/* Returns a dead person of another machine. The killed by overlay does it for a person here and the bot code for a bot. */
static void bring_back(SharedPlayer *player) {
    if (player->view != NULL || player->health != 0 || player->actionState != FALLEN) {
        return;
    }
    if (Game_TimerStep(&player->lapSeconds, Game_StepSeconds(g_frameElapsedTime), 1.0f / 30.0f)) {
        player->lapTimer++;
    }
    const bool pressed = player->lapTimer > PRESS_FRAMES && player->actionFlags != 0;
    if (player->lapTimer >= RETURN_FRAMES || pressed) {
        Player_PlacePlayerForRound(player);
    }
}

static bool give_input(SharedPlayer *player) {
    Fighter *fighter = fighter_of(player);
    if (fighter == NULL) {
        return false;
    }
    const bool person = s_seam.shadow || fighter->person;
    if (person != (player->computerControlled == 0)) {
        player->computerControlled = !person;
        if (!person) {
            ContPad_InitControllerInput(player->tuning, &g_botControllerProfile);
        }
    }
    if (!person) {
        return false;
    }
    hold_pad(player, fighter->seat);
    if (s_seam.shadow && fighter->seat < 0) {
        play_shown(player, fighter);
    } else {
        Player_CommandApply(player, &fighter->command);
    }
    if (!s_seam.shadow) {
        bring_back(player);
    }
    return true;
}

static void put_place(SharedPlayer *player, const float place[3]) {
    CVector3 at = {place[0], place[1], place[2]};
    void *floor = Scene_FindFloorPolygon(&g_world, &at);
    player->actor.position0 = at;
    if (floor != NULL) {
        player->actor.model = floor;
    }
}

/* Moves a place toward another: whole when far, else a share, so a small error fades instead of jumping. */
static bool pull(float place[3], const float toward[3], float share) {
    const float gap[3] = {toward[0] - place[0], toward[1] - place[1], toward[2] - place[2]};
    const float distance = sqrtf(gap[0] * gap[0] + gap[1] * gap[1] + gap[2] * gap[2]);
    if (distance < NEAR_ENOUGH) {
        return false;
    }
    const float part = distance > SNAP_DISTANCE ? 1.0f : share;
    for (int axis = 0; axis < 3; axis++) {
        place[axis] += gap[axis] * part;
    }
    return true;
}

static void read_place(const SharedPlayer *player, float out[3]) {
    out[0] = player->actor.position0.x;
    out[1] = player->actor.position0.y;
    out[2] = player->actor.position0.z;
}

static void follow_own(SharedPlayer *player, Fighter *fighter) {
    float before[3], place[3], wanted[3];
    read_place(player, before);
    for (int axis = 0; axis < 3; axis++) {
        place[axis] = before[axis];
        wanted[axis] = before[axis] + fighter->error[axis];
    }
    if (pull(place, wanted, Game_StepBlend(PULL_SHARE, Game_StepUnits(g_tickSeconds)))) {
        put_place(player, place);
        /* The steps whose places are still to be compared moved with it. */
        for (int axis = 0; axis < 3; axis++) {
            const float moved = place[axis] - before[axis];
            fighter->error[axis] -= moved;
            for (int i = 0; i < PLACES; i++) {
                fighter->places[i].at[axis] += moved;
            }
        }
    }
    Place *kept = &fighter->places[fighter->command.tick % PLACES];
    *kept = (Place){.tick = fighter->command.tick, .known = true};
    read_place(player, kept->at);
}

static void follow_shown(SharedPlayer *player, const WorldFighterState *shown) {
    float place[3];
    read_place(player, place);
    if (pull(place, shown->position, 1.0f)) {
        put_place(player, place);
    }
    player->actor.yaw = (float)((double)(int32_t)shown->yaw * RADIANS);
    player->pitch = (float)((double)(int32_t)shown->pitch * RADIANS);
}

/* Lets a shown fighter reach for the weapon the host names. One that no pack here brings is passed over. */
static void show_weapon(SharedPlayer *player, s32 weapon) {
    if (weapon == player->selectedWeapon) {
        return;
    }
    PackArms_Show(player, weapon);
    if (Weapon_Info(player, weapon) != NULL) {
        player->requestedWeapon = (s16)weapon;
    }
}

/* After the fighters of a shadow stepped, the word of the host stands. */
static void follow_host(void) {
    for (uint32_t i = 0; s_seam.shadow && i < s_players; i++) {
        Fighter *fighter = &s_fighters[i];
        SharedPlayer *player = player_of(i);
        if (player == NULL || !fighter->seen) {
            continue;
        }
        const WorldFighterState *shown = &fighter->shown;
        const bool own = fighter->seat >= 0;
        if (player->health == 0 && shown->health != 0) {
            Player_PlacePlayerForRound(player); /* weapons and effects start afresh, and the place follows below */
        }
        /* The own walk runs ahead of the host, so only what holds a fighter is taken over from it. */
        const bool holds = shown->action >= HELD || player->actionState >= HELD;
        const bool other_life = holds && shown->action != player->actionState;
        if (own ? other_life : shown->action != player->actionState) {
            (void)Player_SetPlayerState(player, &player->actor, shown->action);
        }
        player->health = player->actor.behavior.health = shown->health;
        if (!own) {
            show_weapon(player, shown->weapon);
        }
        ((Shared_PlayerSettingsRecord *)player->record)->score = (s16)shown->score;
        if (own && !other_life) {
            follow_own(player, fighter);
        } else {
            follow_shown(player, shown);
        }
    }
}

/* ---- the world of the match ---- */

static void print_line(void *user, const char *line) {
    (void)user;
    if (s_console != NULL) {
        motech_console_print(s_console, line);
    }
}

/* Queues a match in the frontend. It starts from the main menu, as the map command does, so any other page is told. */
static bool queue_match(const Com_MatchSpec *spec, uint32_t players, uint64_t seed, bool shadow, char *error, size_t size) {
    /* A match that was left keeps its seam until its round ends. */
    if (Runner_MatchInPlay() || g_netSeam != NULL) {
        Com_Text(error, size, "a match is in play here, leave it first");
        return false;
    }
    if (!Runner_RequestNetMatch(spec, error, size)) {
        return false;
    }
    memset(s_fighters, 0, sizeof s_fighters);
    for (uint32_t i = 0; i < NET_PLAYERS_MAX; i++) {
        s_fighters[i].seat = -1;
    }
    const int page = UI_ScreenTop(UI_LAYER_MENU);
    if (page != RUNNER_OWNER_MAIN_MENU && page != RUNNER_OWNER_PRESS_ANY_BUTTON) {
        print_line(NULL, "net: the match opens at the main menu, go back to it");
    }
    s_players = players;
    s_seated = s_played = false;
    s_seam = (NetSeam){.seed = seed, .shadow = shadow, .seat = seat_fighters, .command = give_input, .follow = follow_host};
    g_netSeam = &s_seam;
    return true;
}

static bool world_start(void *self, const Com_MatchSpec *spec, uint32_t players, uint32_t views, uint64_t seed, char *error,
                        size_t size) {
    (void)self;
    if (!queue_match(spec, players, seed, false, error, size)) {
        return false;
    }
    for (uint32_t i = 0; i < views; i++) {
        s_fighters[i].seat = (int)i; /* people take the first slots, and the session gives them the first numbers */
    }
    return true;
}

/* Compares the packs of the host with those of this machine and says what is missing. */
static bool content_fits(const char *content, char *error, size_t size) {
    Com_ContentManifest wanted = {0}, mine = {0};
    Com_ContentAnswer answer = {0};
    bool fits = false;
    if (Com_ContentRead(content, strlen(content), &wanted, error, size) &&
        Pack_ContentManifest(&mine, error, size) == MOTECH_OK) {
        fits = Com_ContentCompare(&wanted, &mine, &answer) == COM_CONTENT_MATCH;
        if (!fits) {
            Com_Text(error, size, "%s", answer.message);
        }
    }
    Com_ContentFree(&wanted);
    Com_ContentFree(&mine);
    return fits;
}

static bool world_enter(void *self, const Com_MatchSpec *spec, const char *content, uint32_t players, uint64_t seed,
                        const MoTechParticipantId *seats, uint32_t views, char *error, size_t size) {
    (void)self;
    if (!content_fits(content, error, size) || !queue_match(spec, players, seed, true, error, size)) {
        return false;
    }
    for (uint32_t i = 0; i < views; i++) {
        s_fighters[seats[i]].seat = (int)i;
    }
    return true;
}

/* A match that the frontend took cannot be called back, so its round is asked to end. Until it does, the match keeps a seam
 * without fighters: the flight over the arena, which would hold the end back, is skipped even when the arena still loads. */
static void world_leave(void *self) {
    char error[ERROR_BYTES];
    (void)self;
    if (s_players == 0) {
        return; /* the match was refused here, so a match in play is another one */
    }
    const CGameStatus *round = &g_gameSettings.counters;
    const bool over = round->elapsed != 0 || round->state != 0; /* the results come by themselves */
    const bool runs = Runner_MatchInPlay() ? !over : s_seated && !s_played;
    Runner_CancelMatch();
    s_players = 0;
    s_seated = s_played = false; /* or the next match would end as this one did */
    s_seam.shadow = false;
    g_netSeam = runs ? &s_seam : NULL;
    /* The results lead back to the menu. */
    (void)Runner_RequestRoundEnd(runs, error, sizeof error);
}

static const char *world_content(void *self, char *error, size_t size) {
    (void)self;
    Com_ContentManifest mine;
    if (Pack_ContentManifest(&mine, error, size) != MOTECH_OK) {
        return NULL;
    }
    free(s_content);
    s_content = Com_ContentWrite(&mine, NULL);
    Com_ContentFree(&mine);
    if (s_content == NULL) {
        Com_Text(error, size, "no memory is left for the content header");
    }
    return s_content;
}

static void world_drive(void *self, MoTechParticipantId fighter, bool person) {
    (void)self;
    if (fighter < NET_PLAYERS_MAX) {
        s_fighters[fighter].person = person;
        s_fighters[fighter].command = (MoTechMoveCmd){0};
    }
}

static int world_read_seat(void *self, uint32_t seat, MoTechParticipantId fighter, uint64_t tick, MoTechMoveCmd *out) {
    (void)self;
    SharedPlayer *player = player_of(fighter);
    if (player == NULL || g_gameSession.simFrozen != 0) {
        return MOTECH_OK; /* the match is not in play yet, so the seat stands still */
    }
    hold_pad(player, (int)seat);
    ContPad_BuildControllerState(player->tuning, player);
    if (((const Shared_PlayerSettingsRecord *)player->record)->profileMode == 2) {
        const NativeMouseLook turn = IN_LookTakeStep((int)seat);
        Player_CommandLook(player, turn.x, turn.y);
    }
    Player_CommandRead(player, out);
    s_fighters[fighter].command = *out;
    s_fighters[fighter].command.tick = (uint32_t)tick;
    return MOTECH_OK;
}

static int world_step(void *self, const MoTechSimInput *input) {
    (void)self;
    for (uint32_t i = 0; i < s_players; i++) {
        if (input->participants & UINT64_C(1) << i) {
            s_fighters[i].command = input->cmds[i];
        }
    }
    Game_Tick(&g_gameSession, s_dt);
    s_stepped = true;
    return MOTECH_OK;
}

static float between(float from, float to, float share) {
    return from + (to - from) * share;
}

/* The short way around, in turns of 32 bits. */
static uint32_t turn_between(uint32_t from, uint32_t to, float share) {
    return from + (uint32_t)(int32_t)((double)(int32_t)(to - from) * (double)share);
}

static void show_fighter(Fighter *fighter, const MoTechEntityView *view) {
    const WorldFighterState *from = view->older, *to = view->newer;
    fighter->shown = *to;
    for (int axis = 0; axis < 3; axis++) {
        fighter->shown.position[axis] = between(from->position[axis], to->position[axis], view->blend);
    }
    fighter->shown.yaw = turn_between(from->yaw, to->yaw, view->blend);
    fighter->shown.pitch = turn_between(from->pitch, to->pitch, view->blend);
    fighter->seen = true;
}

static void show_mover(const MoTechEntityView *view) {
    const WorldMoverState *from = view->older;
    WorldMoverState state = *(const WorldMoverState *)view->newer;
    for (int axis = 0; axis < 3; axis++) {
        state.position[axis] = between(from->position[axis], state.position[axis], view->blend);
    }
    World_MoverPlace(view->entity.id, &state);
}

static int world_show(void *self, const MoTechTickTime *time, const MoTechEntityView *views, int count) {
    (void)self;
    (void)time;
    for (int i = 0; in_play() && i < count; i++) {
        if (views[i].entity.entity_class == WORLD_CLASS_MOVER) {
            show_mover(&views[i]);
        }
        for (uint32_t f = 0; views[i].entity.entity_class == WORLD_CLASS_FIGHTER && f < s_players; f++) {
            if (s_fighters[f].slot == views[i].entity.id) {
                show_fighter(&s_fighters[f], &views[i]);
            }
        }
    }
    return MOTECH_OK;
}

/* Client: notes what an own place lacked to that of the host after the same command. */
static int world_correct(void *self, MoTechParticipantId fighter, uint64_t tick, const void *state) {
    (void)self;
    if (fighter >= NET_PLAYERS_MAX) {
        return MOTECH_ERR_INVALID;
    }
    Fighter *own = &s_fighters[fighter];
    const Place *place = &own->places[tick % PLACES];
    Mover mover;
    memcpy(&mover, state, sizeof mover);
    for (int axis = 0; place->known && place->tick == (uint32_t)tick && axis < 3; axis++) {
        own->error[axis] = mover.place[axis] - place->at[axis];
    }
    return MOTECH_OK;
}

static uint64_t world_fighters(void *self) {
    (void)self;
    return Com_SeatsFirst((int)s_players);
}

static uint32_t world_views(void *self) {
    (void)self;
    return in_play() ? (uint32_t)g_gameSession.players->active.count : 0;
}

static uint64_t world_digest(void *self) {
    (void)self;
    return in_play() ? World_SnapshotDigest() : World_SnapshotDigestOf(NULL, 0);
}

/* A match that is still loading has no fighter to send. */
static int gather(void *self, MoTechEntityRef *out, uint32_t capacity) {
    return in_play() ? World_ReplicationOps()->gather(self, out, capacity) : 0;
}

/* The number of a viewer and its slot differ when slots stay empty. */
static uint8_t priority(void *self, const MoTechEntityRef *entity, MoTechParticipantId viewer) {
    const int slot = viewer < s_players ? s_fighters[viewer].slot : viewer;
    return World_ReplicationOps()->priority(self, entity, (MoTechParticipantId)slot);
}

/* ---- the simulation table ---- */

static int sim_save(void *self, MoTechParticipantId fighter, void *state) {
    (void)self;
    Mover mover = {0};
    const SharedPlayer *player = player_of(fighter);
    if (player != NULL) {
        read_place(player, mover.place);
        mover.yaw = player->actor.yaw;
        mover.pitch = player->pitch;
    }
    memcpy(state, &mover, sizeof mover);
    return MOTECH_OK;
}

static int sim_load(void *self, MoTechParticipantId fighter, const void *state) {
    (void)self;
    Mover mover;
    SharedPlayer *player = player_of(fighter);
    memcpy(&mover, state, sizeof mover);
    if (player != NULL) {
        put_place(player, mover.place);
        player->actor.yaw = mover.yaw;
        player->pitch = mover.pitch;
    }
    return MOTECH_OK;
}

/* The look of a command, which is what a state holds without its world. The walk needs the floor, so the shadow runs it. */
static int sim_step_move(void *self, MoTechParticipantId fighter, const MoTechMoveCmd *command, void *state) {
    (void)self;
    (void)fighter;
    Mover mover;
    memcpy(&mover, state, sizeof mover);
    Player_CommandTurn(command, &mover.yaw, &mover.pitch);
    memcpy(state, &mover, sizeof mover);
    return MOTECH_OK;
}

static MoTechSharedRandom *sim_random(void *self) {
    static MoTechSharedRandom untouched; /* the move of a command draws nothing */
    (void)self;
    return &untouched;
}

static const MoTechSimOps s_sim = {
    .table = {(uint32_t)sizeof(MoTechSimOps), (MOTECH_ABI_MAJOR << 16U) | MOTECH_ABI_MINOR},
    .capabilities = MOTECH_SIM_CAP_STEP_WORLD | MOTECH_SIM_CAP_STEP_MOVE | MOTECH_SIM_CAP_PARTICIPANT_STATE |
                    MOTECH_SIM_CAP_SHARED_RANDOM,
    .participant_state_bytes = sizeof(Mover),
    .step_world = world_step,
    .step_move = sim_step_move,
    .participant_save = sim_save,
    .participant_load = sim_load,
    .shared_random = sim_random,
};

/* ---- the service ---- */

static double seconds(void *user) {
    (void)user;
    return (double)(Sys_Nanoseconds()) / 1e9;
}

NetService *Net_GameOpen(MoTechConsole *console, int step_hz) {
    static MoTechReplicationOps replication;
    replication = *World_ReplicationOps();
    replication.gather = gather;
    replication.priority = priority;
    s_console = console;
    s_stepHz = step_hz;
    NetMachine machine = {
        .world = {.sim = &s_sim,
                  .replication = &replication,
                  .start = world_start,
                  .enter = world_enter,
                  .leave = world_leave,
                  .content = world_content,
                  .drive = world_drive,
                  .read_seat = world_read_seat,
                  .step = world_step,
                  .show = world_show,
                  .correct = world_correct,
                  .fighters = world_fighters,
                  .views = world_views,
                  .digest = world_digest,
                  .digest_of = World_SnapshotDigestOf},
        .clock = seconds,
        .print = print_line,
        .step_rate = {(uint64_t)step_hz, MOTECH_NS_PER_SECOND},
    };
    /* Builds of other sources or messages never play together. The packs are compared after the join, with an answer that
     * names one. */
    char identity[COM_CONTENT_DIGEST_BYTES + 16];
    const int length = snprintf(identity, sizeof identity, "%d %s", COM_NET_PROTOCOL, com_sim_abi);
    MoTechDigest build;
    motech_pack_sha256(identity, (size_t)length, &build);
    memcpy(machine.title_digest, build.bytes, sizeof machine.title_digest);
    s_service = Net_ServiceCreate(&machine);
    return s_service;
}

void Net_GameClose(void) {
    Net_ServiceDestroy(s_service);
    s_service = NULL;
    s_console = NULL;
    free(s_content);
    s_content = NULL;
}

bool Net_GameInMatch(void) {
    return s_service != NULL && Net_ServiceMatch(s_service) != NULL;
}

bool Net_GameTick(double fixed_dt) {
    if (s_service == NULL || Net_ServiceMatch(s_service) == NULL) {
        if (g_netSeam != NULL && !Runner_RoundEndWaiting()) {
            g_netSeam = NULL; /* the round of the match that was left has ended */
        }
        return false;
    }
    /* The match was opened for the tick rate of the start. A script that set another one before the boot ends it. */
    if (fabs(fixed_dt * s_stepHz - 1.0) > 1e-6) {
        print_line(NULL, "net: sim_hz changed while the game started, start the game again to play a match");
        (void)Net_ServiceLeave(s_service);
        return false;
    }
    Net_ServiceFrame(s_service);
    const NetMatch *match = Net_ServiceMatch(s_service);
    if (match == NULL) {
        return false;
    }
    if (in_play()) {
        s_played = true;
    } else if (s_played) {
        print_line(NULL, "net: the round is over");
        (void)Net_ServiceLeave(s_service);
        return false;
    }
    if (!Net_MatchHosts(match)) {
        return false;
    }
    s_dt = fixed_dt;
    s_stepped = false;
    (void)Net_ServiceStep(s_service);
    return s_stepped;
}
