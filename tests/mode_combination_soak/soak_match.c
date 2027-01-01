/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "soak_match.h"

#include "AI/PLAYER/PLAYER_BUILDPLAYERVIEWTRANSFORM.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/PLAYER_CALLS.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/PROBE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "LEVEL/ACTION_UPDATEBREAKABLEPROXIMITY.H"
#include "MENU/ITEMS/POOLS/POOLS.H"
#include "PORT/GAMEMODE_BRIDGE.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/MATCH_SCORE.H"
#include "PORT/TRIAL_PARTNER.H"
#include "RENDER/SHARED_REACTIONINTERACTION.H"
#include "client/cl_runner_match.h"
#include "modes/mode_state.h"
#include "modes/modes.h"
#include "motech/state.h"
#include "qcommon/com_rng.h"
#include "soak_arena.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern float g_frameElapsedTime;
extern void ResetSessionPlayerPools(void *session, s32 count, s32 force_active);
extern void FragTag_CallsReset(void);
extern void Fighter_SoundReset(void);
extern void Playerai_ApplyDamagePacket(struct LevelActor *actor, struct Dest *state, struct CDamageInfo_t *damage);
extern int Playerai_BeginRoundEnd(char *pool);
extern void Player_PlacePlayerForRound(SharedPlayer *player);
extern s32 Pickup_DispatchHandler(SharedPlayer *actor, void *target, s32 id);
extern void Match_ResetMatchControllerState(char *session);

enum { RETALIATION = 3030, FLAG = 3031, PLATFORM = 1614, BASE = 1619, TEAM_ROWS = 5, STAND = 2, PLAYER_ACTOR = 0x3110000 };
enum { KILLING_HIT = 2 * SOAK_HEALTH, LYING_TICKS = 6, END_TICKS = 4 };

/* What a fall throws about comes from packs, so the linker sends those calls here (CMakeLists.txt). */
#define WRAPS(symbol) __asm__("__wrap_" #symbol)
#define NOTHING(symbol)                                                                            \
    void *no_##symbol(void) WRAPS(symbol);                                                         \
    void *no_##symbol(void) { return nullptr; }
NOTHING(Particle_SpawnEffectGroup)
NOTHING(SpawnModelEffect)
NOTHING(CScene_StartEventClips)

static const struct Shared_Game *game(void) { return &g_gameSettings; }
static CPlayerPool *pool(void) { return g_gameSession.menu; }

/** The ticks since each seat fell, 0 for one on its feet. The wheel of Frag Tag fills the health of a player that still falls, so
 * the health alone does not tell. */
static uint16_t s_lying[COM_SEAT_MAX];

/* ---- a stream of its own, so what the match draws does not move the hits */

static uint32_t draw(uint64_t *stream, uint32_t count) {
    *stream = *stream * 6364136223846793005u + 1442695040888963407u;
    return (uint32_t)(*stream >> 33) % count;
}

static uint64_t mix(uint64_t digest, const void *bytes, size_t size) {
    for (size_t i = 0; i < size; i++) {
        digest = (digest ^ ((const uint8_t *)bytes)[i]) * 1099511628211u;
    }
    return digest;
}

void Soak_Require(const SoakPlan *plan, bool kept, const char *promise) {
    if (!kept) {
        (void)fprintf(stderr, "%s: kind %d level %d people %d bots %d goal %d play mode %d at %d Hz, seed %llu\n", plan->start, plan->kind,
                      plan->level, plan->people, plan->bots, plan->goal, plan->play_mode, plan->hz, (unsigned long long)plan->seed);
    }
    Test_Check(kept, promise);
}

bool Soak_HasTeams(int kind) { return kind == MODES_KIND_TEAM_BLOOD_LUST || kind == MODES_KIND_CAPTURE_THE_FLAG; }

/* ---- the start */

static uint32_t seat_of(const SharedPlayer *player) { return (uint32_t)(player->record - g_gameSettings.playerSettings); }

/** Nothing of the match before is left in the counters, and the limits are the ones that were asked for. */
static void check_counters(const SoakPlan *plan) {
    const CGameStatus *status = &game()->counters;
    bool empty = status->elapsed == 0 && status->round == 0;
    for (int i = 0; i < TEAM_ROWS; i++) {
        empty = empty && status->scores[i] == 0 && status->counts[i] == 0;
    }
    Soak_Require(plan, empty, "a match starts with no score and no end of the match before");
    Soak_Require(plan, plan->kind < 0 || g_currentResultMode.kind == plan->kind, "the match type that was asked for plays");
    Soak_Require(plan, plan->level < 0 || g_selectedLevelId == plan->level, "the arena that was asked for plays");
    if (plan->play_mode == 0) {
        Soak_Require(plan, status->enabled == 0, "a match outside a Trial has no boss");
    }
    if (g_currentResultMode.kind < MODES_KIND_FIRST) {
        Soak_Require(plan, g_cartridge_host.match.phase == MOTECH_GAME_PHASE_PLAY && g_mode_host.match.mode == nullptr, "one match runs");
        Soak_Require(plan, plan->goal < 0 || g_cartridge_host.match.rules[0] == plan->goal, "the goal is the one that was asked for");
    } else {
        Soak_Require(plan, ModeHost_Runs(&g_mode_host) && g_cartridge_host.match.mode == nullptr, "one match runs");
    }
    Soak_Require(plan, !G_FlagIsCarried() && G_FlagIsFree() == (g_currentResultMode.kind == MODES_KIND_CAPTURE_THE_FLAG),
                 "the flag is free, in Capture the Flag alone");
    Soak_Require(plan, !Runner_RoundEndWaiting(), "no request to end a match outlives it");
}

/** Who was asked for sits down, on the side that was asked for and with nothing of the match before. */
static void check_seats(const SoakPlan *plan) {
    int people = 0;
    int bots = 0;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        const Shared_PlayerSettingsRecord *record = &game()->playerSettings[i];
        Soak_Require(plan, !G_IsHunted(record), "nobody starts as the monkey or with the flag");
        if (record->enabled != 1) {
            continue;
        }
        people += record->locked == 0;
        bots += record->locked != 0;
        Soak_Require(plan, record->team <= 2 || record->locked == 0, "a bot has one of the three skills");
        Soak_Require(plan, !Soak_HasTeams(g_currentResultMode.kind) || record->rank < TEAM_ROWS, "a fighter of a team match has a team");
        Soak_Require(plan, !plan->teamed || record->rank == plan->teams[i], "and it is the one that was asked for");
        if (plan->play_mode == 0) {
            Soak_Require(plan, record->controlMode == 0 && record->stamina == 0 && record->active == 0, "no boss of a Trial before is left");
            Soak_Require(plan, !Seat_IsTrialPartner(record) && !Seat_CountsTogether(record), "nor a partner of one");
        }
    }
    Soak_Require(plan, plan->people < 0 || people == plan->people, "the people who were asked for sit down");
    Soak_Require(plan, plan->bots < 0 || bots == plan->bots, "and so do the bots");
}

/** Lays four navigation points round the arena. Every level has some, and a fall lays its ammunition at the nearest. */
static void lay_points(void) {
    enum { POINTS = 4 };
    static struct {
        s32 stride, count;
        NavigationPoint at[POINTS];
    } points = {.stride = sizeof(NavigationPoint), .count = POINTS};
    static_assert(offsetof(typeof(points), at) == offsetof(NavigationBuffer, data), "the points follow their head");
    for (int i = 0; i < POINTS; i++) {
        points.at[i].position = (CVector3){i % 2 == 0 ? 1000.0f : -1000.0f, 0.0f, i < 2 ? 1000.0f : -1000.0f};
    }
    g_navigationGraph.points = &points;
    g_navigationGraph.m_nNavNodes = POINTS;
}

/** Loads the round as the session does, without the level. */
static void begin(const SoakPlan *plan) {
    memset(s_lying, 0, sizeof s_lying);
    check_counters(plan);
    check_seats(plan);
    Com_RngResume();
    FragTag_CallsReset();
    Fighter_SoundReset();
    g_gameSession.mode = SOAK_MATCH_MODE;
    g_gameSession.simFrozen = 0;
    g_gameSettings.counters.state = 0;
    g_gameSettings.counters.m_FragTagSelectionType = 3;
    g_gameSettings.local = 1;
    g_gameSettings.mode1E = COM_SEAT_MAX;
    lay_points();
    ResetSessionPlayerPools(&g_gameSession, COM_SEAT_MAX, 0);
    Soak_ArenaStand(pool());
    for (SharedPlayer *player = pool()->m_ActiveList.head; player != nullptr; player = player->next) {
        player->actor.flags |= PLAYER_ACTOR; /* as the scene marks the actor of a player */
        player->actor.behavior.animation = player;
    }

    int seated = 0;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        const Shared_PlayerSettingsRecord *record = &game()->playerSettings[i];
        const bool blank = record->score == 0 && record->resultScore == 0 && record->resultAlternate == 0 && record->total == 0;
        seated += record->enabled == 1;
        Soak_Require(plan, blank || record->enabled != 1, "a fighter starts with no score");
    }
    Soak_Require(plan, pool()->m_ActiveList.count == seated, "every seat that is taken is in play");
}

/* ---- what the players do */

/** What the match looked like before a hit. */
typedef struct Tally {
    int32_t score, objective;
} Tally;

static Tally tally_of(uint32_t seat) {
    const MoTechGameSeat *from = &g_cartridge_host.seats[seat];
    return (Tally){from->score, from->objective};
}

static SharedPlayer *player_at(uint32_t place) {
    SharedPlayer *player = pool()->m_ActiveList.head;
    while (player != nullptr && place-- > 0) {
        player = player->next;
    }
    return player;
}

/** Tells whether a fall of one by the other costs a frag. */
static bool on_one_side(const SharedPlayer *a, const SharedPlayer *b) {
    if (a == b) {
        return true;
    }
    return Soak_HasTeams(g_currentResultMode.kind) ? a->record->rank == b->record->rank : Player_AreRunMates(a, b);
}

/** Tells whether a player lies on the ground. The wheel of Frag Tag puts the one it lands on back in play at once. */
static bool is_down(const SharedPlayer *player) {
    uint16_t *since = &s_lying[seat_of(player)];
    if (player->health > 0 && player->record->counted == 0) {
        *since = 0;
    }
    return *since > 0 || player->health == 0;
}

/** Lets one player hit another, or itself, and counts the fall as the rules say it. */
static void hit(const SoakPlan *plan, SoakResult *result, SharedPlayer *attacker, SharedPlayer *victim, s32 damage) {
    const bool cartridge = g_cartridge_host.match.mode != nullptr;
    const bool caught = G_IsMonkey(victim->record);
    const bool mates = on_one_side(attacker, victim);
    const s32 before = victim->health;
    const bool stood = !is_down(victim);
    const Tally was = tally_of(seat_of(attacker));
    struct Shared_ReactionInteraction packet = {.sourceObject = &attacker->actor, .damage = damage};

    victim->shield = 0.0f; /* the shield of a new life */
    Playerai_ApplyDamagePacket(&victim->actor, nullptr, (struct CDamageInfo_t *)(void *)&packet);
    const bool rises = plan->play_mode != 0; /* Tal Set comes back to life, in a Trial alone */
    Soak_Require(plan, victim->health >= 0, "a hit takes no more than a fighter has");
    Soak_Require(plan, victim->health <= before || rises, "and gives nothing");
    const bool fell = stood && victim->health == 0;
    result->falls += fell;
    s_lying[seat_of(victim)] += fell;
    if (!cartridge) {
        return;
    }
    const Tally now = tally_of(seat_of(attacker));
    const int worth = mates ? -1 : 1;
    const int frags = fell ? worth : 0;
    const int tags = fell && caught && !mates;
    if (now.score - was.score != frags || now.objective - was.objective != tags) {
        (void)fprintf(stderr, "seat %u (team %d) hit seat %u (team %d, flags %x, state %d) from %d to %d: %d frags and %d tags, not %d and %d\n",
                      seat_of(attacker), attacker->record->rank, seat_of(victim), victim->record->rank, (unsigned)attacker->actor.flags,
                      (int)victim->actionState, (int)before, (int)victim->health, now.score - was.score, now.objective - was.objective, frags, tags);
    }
    Soak_Require(plan, now.score - was.score == frags, "a fall gives its killer one frag, or costs one on the same side");
    Soak_Require(plan, now.objective - was.objective == tags, "and a tag for the monkey alone");
    Soak_Require(plan, !fell || !G_HasFlag(victim->record), "a fallen carrier loses the flag");
    Soak_Require(plan, !fell || attacker->record->score == now.score, "the record shows the score of the match");
}

/** Hands a player an item that only a role can use. */
static void take_item(SharedPlayer *player, s32 id) {
    static struct {
        ActorDefinitionHeader header;
        void *payload;
        char bytes[64];
    } item;
    item.payload = item.bytes;
    (void)Pickup_DispatchHandler(player, &item, id);
}

/** Stands the player that is hunted on the platform that frees it, or on the base of the flag. */
static void reach_station(SharedPlayer *player, u16 station) {
    static ActorDefinitionHeader base;
    LevelActor device = {.type = station, .definition = &base, .position0 = player->actor.position0};
    Dest touched = {.requestedState = 1};
    Action_UpdateBreakableProximity(&device, &touched);
}

/** A player picks up the flag or brings it home. */
static void play_flag(const SoakPlan *plan, uint64_t *stream, SharedPlayer *player) {
    if (!G_FlagIsCarried()) {
        take_item(player, FLAG);
        Soak_Require(plan, G_HasFlag(player->record), "a free flag goes to the player that takes it");
        return;
    }
    if (!G_HasFlag(player->record)) {
        take_item(player, FLAG);
        Soak_Require(plan, !G_HasFlag(player->record), "a carried flag goes to nobody else");
        return;
    }
    const Tally was = tally_of(seat_of(player));
    reach_station(player, (u16)(BASE + draw(stream, 4)));
    const Tally now = tally_of(seat_of(player));
    Soak_Require(plan, now.objective == was.objective + 1 && now.score == was.score, "a base gives the carrier one capture");
    Soak_Require(plan, G_FlagIsFree(), "and frees the flag");
}

/** The monkey reaches its platform, or takes the item that makes everyone else one. */
static void play_monkey(const SoakPlan *plan, uint64_t *stream, SharedPlayer *player) {
    if (!G_IsMonkey(player->record) || game()->counters.m_FragTagMode != 7) {
        return;
    }
    if (draw(stream, 2) == 0) {
        reach_station(player, PLATFORM);
    } else {
        take_item(player, RETALIATION);
    }
    Soak_Require(plan, !G_IsMonkey(player->record), "a freed monkey is a fighter");
}

/** One moment of the match: a hit, and now and then what the mode is played for. */
static void act(const SoakPlan *plan, SoakResult *result, uint64_t *stream) {
    const uint32_t count = (uint32_t)pool()->m_ActiveList.count;
    if (count == 0) {
        return;
    }
    SharedPlayer *attacker = player_at(draw(stream, count));
    SharedPlayer *victim = player_at(draw(stream, count));
    const uint32_t what = draw(stream, 8);
    if (is_down(attacker)) {
        return;
    }
    if (what < 2 && G_CaptureRuns()) {
        play_flag(plan, stream, attacker);
    } else if (what < 2 && G_FragTagRuns()) {
        play_monkey(plan, stream, attacker);
    } else {
        hit(plan, result, attacker, victim, what < 5 ? KILLING_HIT : SOAK_HEALTH / 3);
    }
}

/** Brings back who lay long enough, as the end of the clip of the fall does. */
static void rise(void) {
    for (SharedPlayer *player = pool()->m_ActiveList.head; player != nullptr; player = player->next) {
        uint16_t *since = &s_lying[seat_of(player)];
        *since += is_down(player);
        if (*since < LYING_TICKS) {
            continue;
        }
        Player_PlacePlayerForRound(player);
        if (G_GameModeMayEnter(player)) { /* a mode with rounds keeps the fallen out of this one */
            player->actionState = player->previousActionState = STAND;
            *since = 0;
        }
    }
}

/* ---- the promises of every frame */

/** Finds the most that a side has of the goal, by adding up its players. */
static int32_t best_side(void) {
    const int kind = g_currentResultMode.kind;
    const bool frags = Modes_GoalOf(kind) == MODES_GOAL_FRAGS;
    int32_t team[TEAM_ROWS] = {0};
    int32_t best = 0;
    for (const SharedPlayer *player = pool()->m_ActiveList.head; player != nullptr; player = player->next) {
        const Tally has = tally_of(seat_of(player));
        const int32_t total = frags ? has.score : has.objective;
        if (!Soak_HasTeams(kind)) {
            best = total > best ? total : best;
        } else {
            team[player->record->rank] += total;
        }
    }
    for (int i = 0; i < TEAM_ROWS; i++) {
        best = team[i] > best ? team[i] : best;
    }
    return best;
}

static void check_scores(const SoakPlan *plan) {
    int32_t team[TEAM_ROWS] = {0};
    for (const SharedPlayer *player = pool()->m_ActiveList.head; player != nullptr; player = player->next) {
        const Tally has = tally_of(seat_of(player));
        const Shared_PlayerSettingsRecord *record = player->record;
        Soak_Require(plan, record->score == has.score, "every record shows the frags of the match");
        Soak_Require(plan, record->resultScore == (G_FragTagRuns() ? has.objective : 0), "and the tags");
        Soak_Require(plan, record->resultAlternate == (G_CaptureRuns() ? has.objective : 0), "and the captures");
        if (Soak_HasTeams(g_currentResultMode.kind)) {
            team[record->rank] += G_CaptureRuns() ? has.objective : has.score;
        }
    }
    for (int i = 0; i < TEAM_ROWS; i++) {
        const int32_t shown = G_CaptureRuns() ? game()->counters.counts[i] : game()->counters.scores[i];
        Soak_Require(plan, shown == team[i], "a team has what its players brought it");
    }
}

static void check_players(const SoakPlan *plan) {
    int carriers = 0;
    for (const SharedPlayer *player = pool()->m_ActiveList.head; player != nullptr; player = player->next) {
        const CVector3 place = player->actor.position0;
        Soak_Require(plan, player->record->enabled == 1, "nobody plays without a seat");
        Soak_Require(plan, isfinite(place.x) && isfinite(place.y) && isfinite(place.z), "every player stands somewhere");
        Soak_Require(plan, player->health >= 0, "nobody has less than no health");
        carriers += G_HasFlag(player->record);
        Soak_Require(plan, !G_IsMonkey(player->record) || G_FragTagRuns(), "a monkey plays Frag Tag alone");
    }
    Soak_Require(plan, carriers == (G_FlagIsCarried() ? 1 : 0), "one player carries the flag, or none");
}

static uint64_t note_frame(uint64_t digest) {
    const CGameStatus *status = &game()->counters;
    digest = mix(digest, &status->elapsed, sizeof status->elapsed);
    for (const SharedPlayer *player = pool()->m_ActiveList.head; player != nullptr; player = player->next) {
        const s32 now[] = {player->health, player->record->score, player->record->resultScore, player->record->resultAlternate,
                           (s32)player->record->rank, G_IsHunted(player->record)};
        digest = mix(digest, now, sizeof now);
        digest = mix(digest, &player->actor.position0, sizeof player->actor.position0);
    }
    return digest;
}

/* ---- the match */

static void step(int hz) {
    const double seconds = 1.0 / hz;
    g_tickSeconds = seconds;
    Game_AuthoredClockAdvance(seconds);
    g_frameElapsedTime = Game_StepUnits(seconds);
    Game_AuthoredFrameNote(Game_AuthoredClockTake());
    Com_RngSharedAdvance();
    Player_UpdateWorldPlayers(pool());
}

/** Asks for the end as the console does, and gives the match the few frames it may take. */
static void end_by_console(const SoakPlan *plan) {
    char why[64];
    Soak_Require(plan, Runner_RequestRoundEnd(true, why, sizeof why), "the console may end a match");
    for (int frame = 0; frame < plan->hz && game()->counters.elapsed == 0; frame++) {
        step(plan->hz);
    }
    Soak_Require(plan, game()->counters.elapsed != 0, "and the match ends");
}

/** Plays the frames of the match until it ends or the time of the test is up. Returns the game time that passed. */
static float run(const SoakPlan *plan, SoakResult *result) {
    const bool cartridge = g_currentResultMode.kind < MODES_KIND_FIRST;
    uint64_t stream = plan->seed;
    float passed = 0.0f;
    int beat = 0;
    while (passed < (float)plan->ticks && game()->counters.elapsed == 0) {
        const bool reached = cartridge && plan->play_mode == 0 && g_cartridge_host.match.rules[0] > 0 &&
                             best_side() >= g_cartridge_host.match.rules[0];
        step(plan->hz);
        passed += g_frameElapsedTime;
        Soak_Require(plan, !reached || game()->counters.elapsed != 0, "a match ends in the frame after its goal is reached");
        check_players(plan);
        if (cartridge) {
            check_scores(plan);
        }
        result->digest = note_frame(result->digest);
        /* What the players do falls on ticks of the game, so every rate plays the same hits. */
        for (; beat < (int)passed && game()->counters.elapsed == 0; beat++) {
            rise();
            if (plan->end != SOAK_END_CLOCK) {
                act(plan, result, &stream);
            }
        }
    }
    return passed;
}

/** Judges an end that nobody asked the console for. */
static void check_end(const SoakPlan *plan, float passed, float clock) {
    if (plan->play_mode != 0 || g_currentResultMode.kind >= MODES_KIND_FIRST) {
        return;
    }
    const int32_t goal = g_cartridge_host.match.rules[0];
    const bool reached = goal > 0 && best_side() >= goal;
    const bool timed = clock > 0.0f && passed >= clock - g_frameElapsedTime;
    Soak_Require(plan, reached || timed, "a match ends for a reason");
    Soak_Require(plan, G_MatchEndedAtGoal() == reached, "and remembers the right one");
    Soak_Require(plan, reached || passed <= clock + 2.0f * g_frameElapsedTime, "a clock of any rate runs as long");
}

SoakResult Soak_Play(const SoakPlan *plan) {
    SoakResult result = {.digest = 14695981039346656037u};
    begin(plan);
    float clock = g_gameSettings.counters.timeLimit;
    if (plan->end == SOAK_END_CLOCK && plan->people + plan->bots > 0) {
        clock = g_gameSettings.counters.timeLimit = (float)END_TICKS; /* the last seconds of the match */
    }
    const float passed = run(plan, &result);
    result.at_goal = false;
    if (plan->end == SOAK_END_QUIT || pool()->m_ActiveList.count == 0) {
        Match_ResetMatchControllerState((char *)&g_gameSession);
        Soak_Require(plan, !G_FragTagRuns() && !G_CaptureRuns(), "a match that was left has no roles");
        g_mode_host = (ModeHost){0};
        return result;
    }
    if (game()->counters.elapsed != 0) {
        check_end(plan, passed, clock);
        result.at_goal = G_MatchEndedAtGoal();
    } else {
        Soak_Require(plan, plan->end != SOAK_END_CLOCK, "the clock ends its match");
        end_by_console(plan);
    }
    Soak_Require(plan, Playerai_BeginRoundEnd((char *)pool()) == 1, "the results follow the end");
    Soak_Require(plan, game()->counters.state == 1, "and the round is over");
    result.people_won = game()->counters.humanWon == 1;
    G_RolesEnd();
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        Soak_Require(plan, !G_IsHunted(&game()->playerSettings[i]), "the results find nobody hunted");
    }
    return result;
}
