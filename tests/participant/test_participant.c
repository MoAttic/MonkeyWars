/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The fighters of a match as MoTech participants: every controller kind drives a player alike, a swap keeps the fighter,
 * every count of seats plays, a controller without a command holds, and a broken rule stops the game. */
#include "COMMON/VECTOR4F.H"
#include "PORT/PLAYER_COMMAND.H"
#include "game/g_participant.h"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <motech/participant.h>
#include <motech/plugin.h>
#include <setjmp.h>
#include <stdint.h>
#include <string.h>

enum { TICKS = 600, SWAP_TICK = 300 };
enum : uint32_t { BUTTONS = 0xFFFFFu };

/** The input fields that the world reads. */
typedef struct {
    float stick, pitch, strafe, lift;
    s32 held, pressed, taps;
} Input;

static SharedPlayer s_pool[G_PARTICIPANTS_MAX];
static SharedPlayer s_pads[G_PARTICIPANTS_MAX]; /* what each controller wants, never the player itself */
static Input s_seen[TICKS];
static uint8_t s_bytes[TICKS * MOTECH_MOVE_CMD_BYTES];
static int s_fills[G_PARTICIPANTS_MAX];
static jmp_buf s_stop;

/** Takes the place of the game's fatal exit. */
_Noreturn void G_Fatal(const char *format, ...) {
    (void)format;
    longjmp(s_stop, 1);
}

/** A value that depends on the tick and the participant alone. */
static uint32_t mix(uint64_t tick, unsigned id) {
    uint64_t x = (tick + 1u) * 0x9E3779B97F4A7C15u ^ (uint64_t)(id + 1u) * 0xBF58476D1CE4E5B9u;
    x ^= x >> 31u;
    x *= 0x94D049BB133111EBu;
    return (uint32_t)(x >> 32u);
}

static float axis(uint32_t bits) {
    return (float)(int32_t)(bits % 32769u) / 16384.0f - 1.0f;
}

static int fill_pad(void *self, MoTechParticipantId id, uint64_t tick, MoTechMoveCmd *out) {
    (void)self;
    SharedPlayer *pad = &s_pads[id];
    pad->stick = axis(mix(tick, id));
    pad->pitchInput = axis(mix(tick + 1000u, id));
    pad->strafe = axis(mix(tick + 2000u, id));
    pad->liftInput = axis(mix(tick + 3000u, id));
    pad->inputFlags = (s32)(mix(tick + 4000u, id) & BUTTONS);
    pad->actionFlags = (s32)(mix(tick + 5000u, id) & BUTTONS);
    pad->heldInput = (s32)(mix(tick + 6000u, id) & 15u);
    Player_CommandRead(pad, out);
    s_fills[id]++;
    return MOTECH_OK;
}

static int fill_once(void *self, MoTechParticipantId id, uint64_t tick, MoTechMoveCmd *out) {
    return tick == 0 ? fill_pad(self, id, tick, out) : MOTECH_ERR_NOT_FOUND;
}

static MoTechController controller_of(uint32_t kind) {
    return (MoTechController){.table = MOTECH_TABLE_HEADER(MoTechController), .kind = kind, .fill = fill_pad};
}

static GParticipantSeat seat_of(unsigned id) {
    return (GParticipantSeat){.id = (MoTechParticipantId)id,
        .localSeat = 0,
        .side = id == 0 ? G_SIDE_CHALLENGER : G_SIDE_OPPONENT,
        .skill = (uint8_t)(id % (G_SKILL_MAX + 1)),
        .respawnFrames = (int16_t)(id * 30)};
}

static void start(void) {
    Com_RngReseed(7);
    Player_CommandReset();
    memset(s_pool, 0, sizeof s_pool);
    memset(s_pads, 0, sizeof s_pads);
    memset(s_fills, 0, sizeof s_fills);
    G_ParticipantsOpen();
}

static void seat(unsigned id, const MoTechController *controller) {
    const GParticipantSeat place = seat_of(id);
    G_ParticipantSeat(&s_pool[id], &place, controller);
}

static Input input_of(const SharedPlayer *player) {
    return (Input){player->stick, player->pitchInput, player->strafe, player->liftInput, player->inputFlags,
        player->actionFlags, player->heldInput};
}

static bool same(const Input *a, const Input *b) {
    return a->stick == b->stick && a->pitch == b->pitch && a->strafe == b->strafe && a->lift == b->lift &&
           a->held == b->held && a->pressed == b->pressed && a->taps == b->taps;
}

static Input step(uint64_t tick) {
    G_ParticipantsFill(tick);
    G_ParticipantApply(&s_pool[0]);
    return input_of(&s_pool[0]);
}

/* A human's commands are recorded. Every other kind that gives them gives the player the same input on every tick. */
static void every_kind_drives_alike(void) {
    const MoTechController human = controller_of(MOTECH_CONTROLLER_LOCAL_HUMAN);
    start();
    seat(0, &human);
    for (uint64_t tick = 0; tick < TICKS; tick++) {
        MoTechMoveCmd command;
        s_seen[tick] = step(tick);
        Test_Check(s_seen[tick].held == s_pads[0].inputFlags && s_seen[tick].pressed == s_pads[0].actionFlags &&
                       s_seen[tick].stick == s_pads[0].stick && s_seen[tick].taps == s_pads[0].heldInput,
            "the player has the input its controller gave");
        Player_CommandRead(&s_pool[0], &command); /* the recording holds what the player got */
        command.tick = (uint32_t)tick;
        motech_move_cmd_write(&command, s_bytes + tick * MOTECH_MOVE_CMD_BYTES);
    }

    for (uint32_t kind = MOTECH_CONTROLLER_BOT_AI; kind <= MOTECH_CONTROLLER_REPLAY_DEMO; kind++) {
        const MoTechReplayTrack track = {s_bytes, TICKS, 0};
        MoTechController other = controller_of(kind);
        if (kind == MOTECH_CONTROLLER_REPLAY_DEMO)
            Test_Check(motech_replay_controller(&track, &other) == MOTECH_OK, "the recording is a controller");
        start();
        seat(0, &other);
        for (uint64_t tick = 0; tick < TICKS; tick++) {
            const Input input = step(tick);
            Test_Check(same(&input, &s_seen[tick]), "every kind of controller gives the same input");
        }
    }
}

/* A bot takes the seat over at a tick, and the fighter goes on without a missed command. */
static void a_swap_keeps_the_fighter(void) {
    const MoTechController human = controller_of(MOTECH_CONTROLLER_LOCAL_HUMAN);
    const MoTechController bot = controller_of(MOTECH_CONTROLLER_BOT_AI);
    start();
    seat(0, &human);
    s_pool[0].health = 77;
    G_ParticipantSwap(0, 0, &bot, SWAP_TICK);
    for (uint64_t tick = 0; tick < TICKS; tick++) {
        const Input input = step(tick);
        Test_Check(same(&input, &s_seen[tick]), "a swap changes no input");
    }
    Test_Check(s_fills[0] == TICKS, "each tick is filled once");
    Test_Check(G_ParticipantPlayer(0) == &s_pool[0] && s_pool[0].participant == 0 && s_pool[0].health == 77 &&
                   s_pool[0].side == G_SIDE_CHALLENGER,
        "the fighter stays");
}

/* One to every seat of a match, seated from the last id down. Each has input of its own, as far as the command table holds the
 * players and the pads of this test beside each other. */
static void every_count_plays(void) {
    const MoTechController bot = controller_of(MOTECH_CONTROLLER_BOT_AI);
    for (unsigned count = 1; count <= G_PARTICIPANTS_MAX; count++) {
        start();
        for (unsigned id = count; id-- > 0;)
            seat(id, &bot);
        for (uint64_t tick = 0; 2 * count <= G_PARTICIPANTS_MAX && tick < 20; tick++) {
            G_ParticipantsFill(tick);
            for (unsigned id = 0; id < count; id++) {
                G_ParticipantApply(&s_pool[id]);
                Test_Check(s_pool[id].stick == s_pads[id].stick && s_pool[id].inputFlags == s_pads[id].inputFlags,
                    "each player has its own input");
            }
        }
        for (unsigned id = 0; id < G_PARTICIPANTS_MAX; id++) {
            Test_Check(G_ParticipantPlayer((MoTechParticipantId)id) == (id < count ? &s_pool[id] : nullptr),
                "the seated players are found");
            const GParticipantSeat place = seat_of(id);
            Test_Check(id >= count || (s_pool[id].participant == id && s_pool[id].side == place.side &&
                                          s_pool[id].skill == place.skill && s_pool[id].respawnFrames == place.respawnFrames),
                "a player holds what its seat gave");
        }
    }
}

static void no_command_holds_and_presses_nothing(void) {
    MoTechController silent = controller_of(MOTECH_CONTROLLER_BOT_AI);
    silent.fill = fill_once;
    start();
    seat(0, &silent);
    const Input first = step(0);
    Test_Check(first.pressed != 0, "the first command presses");
    for (uint64_t tick = 1; tick < 30; tick++) {
        const Input input = step(tick);
        Test_Check(input.held == first.held && input.stick == first.stick && input.lift == first.lift, "the last command holds");
        Test_Check(input.pressed == 0 && input.taps == 0, "and presses nothing");
    }
}

/** One broken rule of the module. */
typedef enum { RULE_NO_MATCH, RULE_ID, RULE_USED, RULE_TWICE, RULE_SIDE, RULE_SKILL, RULE_RESPAWN, RULE_TABLE, RULE_SWAP_FREE,
    RULE_SWAP_LATE, RULE_TICK, RULE_UNSEATED, RULES } Rule;

static void break_rule(Rule rule) {
    MoTechController bot = controller_of(MOTECH_CONTROLLER_BOT_AI);
    GParticipantSeat place = seat_of(1);
    start();
    seat(0, &bot);
    G_ParticipantsFill(5);
    switch (rule) {
    case RULE_NO_MATCH: G_ParticipantsClose(); break;
    case RULE_ID: place.id = G_PARTICIPANTS_MAX; break;
    case RULE_USED: place.id = 0; break;
    case RULE_TWICE: G_ParticipantSeat(&s_pool[0], &place, &bot); return;
    case RULE_SIDE: place.side = 0; break;
    case RULE_SKILL: place.skill = G_SKILL_MAX + 1; break;
    case RULE_RESPAWN: place.respawnFrames = -1; break;
    case RULE_TABLE: bot.table.struct_size = 0; break;
    case RULE_SWAP_FREE: G_ParticipantSwap(1, 0, &bot, 6); return;
    case RULE_SWAP_LATE: G_ParticipantSwap(0, 0, &bot, 5); return;
    case RULE_TICK: G_ParticipantsFill(5); return;
    case RULE_UNSEATED: G_ParticipantApply(&s_pool[1]); return;
    case RULES: break;
    }
    G_ParticipantSeat(&s_pool[1], &place, &bot);
}

static void broken_rules_stop_the_game(void) {
    for (volatile int rule = 0; rule < RULES; rule++) {
        if (setjmp(s_stop) == 0) {
            break_rule((Rule)rule);
            (void)fprintf(stderr, "rule %d passed\n", rule);
            Test_Check(false, "a broken rule stops the game");
        }
        Test_Check(rule == RULE_NO_MATCH || G_ParticipantPlayer(0) == &s_pool[0],
            "a refusal leaves the seats alone");
        Test_Check(G_ParticipantPlayer(1) == nullptr, "a refused player has no seat");
    }
}

int main(void) {
    if (setjmp(s_stop) != 0)
        Test_Check(false, "a legal call stopped the game");
    every_kind_drives_alike();
    a_swap_keeps_the_fighter();
    every_count_plays();
    no_command_holds_and_presses_nothing();
    broken_rules_stop_the_game();
    G_ParticipantsClose();
    puts("participant: ok");
    return 0;
}
