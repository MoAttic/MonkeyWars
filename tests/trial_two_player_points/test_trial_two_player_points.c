/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The points of a Trial with two players. Every stage of the catalogue starts through the real stage start, once with a
 * second person and once with the bot chosen for Player 2. The real damage unit then scores kills, a suicide and a team kill, the
 * real win checks read them against the limits of the stage, and the real record gives the win to the people. The level data is a
 * stand in: the test sees that the rules reach the match, not what the cartridge wrote in them.
 */
#include <string.h>

#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATERECAT91.H"
#include "COMMON/WORLD.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "PORT/TRIAL_PARTNER.H"
#include "RENDER/SHARED_REACTIONINTERACTION.H"
#include "TYPES.H"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "PORT/MATCH_ROLES.H"
#include "test_check.h"

extern struct ResultsOptionEntry g_trialCatalogueStages[36];
extern void Random_SetSelectedStage(s32 kind, s32 level);
extern void Stage_StartConfiguredMatch(void);
extern void Player_InitializeProfiles(void);
extern void Playerai_ApplyDamagePacket(struct LevelActor *levelActor, struct Dest *behavior, struct CDamageInfo_t *damageInfo);
extern void Playerai_UpdateTeamScore(SharedPlayer *a, SharedPlayer *b, s32 mode);
extern void Playerai_UpdateRoundLimits(CPlayerPool *pool);
extern s32 Player_CheckScoreLimit(CPlayerPool *pool);
extern s32 Player_CheckTeamPointWin(CPlayerPool *pool);
extern s32 Player_CheckTotalScoreWin(CPlayerPool *pool);
extern s32 Defs_TestBit(void *bitArray, s32 index);

enum { STAGES = 36, PLAY_MODES = 4, COLUMNS = 20, HEADER = 22, CAPTURE = 3, PLAYER_ACTOR = 0x300000 };
enum { KIND_FLAGS, KIND_FRAG_TAG, KIND_INDIVIDUAL, KIND_TEAM };
/** The people's side, and where the seats stand in the pool: the two players first, then the opponents. */
enum { FIRST = 0, SECOND = 1, FOE = 2, OPPONENTS = 3, FIGHTERS = 2 + OPPONENTS, TEAM_PEOPLE = 0, TEAM_FOES = 1 };
/** The limits of the stand in stage, each another number, so a check that reads the wrong one shows. */
enum { TAGS_OR_FRAGS = 3, TEAM_FRAGS = 4, FLAGS = 2, SECONDS = 200, UNITS_PER_SECOND = 15 };
/** The kind of opponent that is a boss, and a plain fighter. */
enum { OPPONENT_FIGHTER = 1, OPPONENT_BOSS = 13 };

static _Alignas(8) u8 s_table[HEADER + (size_t)PLAY_MODES * COLUMNS * sizeof(Preset)];
static SharedPlayer s_players[FIGHTERS];
static AiController s_brains[FIGHTERS];
static NavigationSearchNode s_node;
static CPlayerPool *const s_pool = &g_gameSession.menu[0];

void *Scene_GetBlLevelData(void *world, s32 key) {
    (void)world;
    Test_Check(key == g_selectedLevelId, "the stage reads the presets of its own level");
    return s_table;
}
int UI_ScreenOpen(int owner) {
    (void)owner;
    return MOTECH_OK;
}
int UI_ScreenClose(int owner) {
    (void)owner;
    return MOTECH_OK;
}
void G_FrontendRequestClose(void) {
}
void Frontend_RequestScreenMode(s32 value) {
    (void)value;
}
int G_MusicArena(uint32_t track) {
    (void)track;
    return MOTECH_OK;
}
uint32_t G_PackArenaTrack(int32_t level, uint32_t draw) {
    (void)level;
    (void)draw;
    return 0;
}
void PackArms_Reset(void) {
}
s32 Random_GetStageTransitionResource(void) {
    return 0;
}
void Match_StartMatchTransition(GameSession *session, s32 key) {
    (void)session;
    (void)key;
}
s32 Graphu64_NextRandom(void) {
    return 5;
}
s32 Graphu64_NextEventRandom(void) {
    return 0;
}
s32 Cinema_IsSequenceActive(void) {
    return 0;
}
int Cinema_IsSequenceInWindow(void) {
    return 0;
}
void Control_SetControllerMode(s32 mode) {
    (void)mode;
}
s32 Player_SetPlayerState(SharedPlayer *player, void *body, s32 state) {
    (void)player;
    (void)body;
    return state;
}
const Shared_Surface *Scene_GetModelRecordByIndexPointer(const Shared_World *world, const u16 *modelIndex) {
    (void)world;
    (void)modelIndex;
    return NULL;
}
void Playerai_ApplyStun(struct SharedPlayer *player, f32 amount) {
    (void)player;
    (void)amount;
}
s32 Player_GetMaxHealth(void *player) {
    (void)player;
    return 0;
}
void Playerai_CreditDamageSource(void *player, void *packet) {
    (void)player;
    (void)packet;
}
/** Every hit of the test kills. */
void Player_ApplyPlayerDamage(void *player, void *attacker, s32 amount, s32 damageFlags, s32 kind) {
    (void)attacker;
    (void)amount;
    (void)damageFlags;
    (void)kind;
    ((SharedPlayer *)player)->health = 0;
}
int Playerai_IsPlayerInactive(void *player) {
    (void)player;
    return 1;
}
void *Portal_FindSearchNode(void *graph, s32 current) {
    (void)graph;
    (void)current;
    return &s_node;
}
void Particle_RetireOwnedActors(void *pool, void *owner) {
    (void)pool;
    (void)owner;
}
void Particle_ReleaseOwnerListOneEffects(void *pool, void *owner) {
    (void)pool;
    (void)owner;
}

/** Writes the stand in presets: the row of two players holds the stage, and every other place a number no check expects. */
static void write_presets(u8 first_opponent, u8 team_frags) {
    memset(s_table, 0x7F, sizeof s_table);
    Preset *preset = (Preset *)(s_table + HEADER) + COLUMNS;
    *preset = (Preset){0};
    preset->score = TAGS_OR_FRAGS;
    preset->limit = team_frags;
    preset->other = FLAGS;
    preset->time = SECONDS;
    for (int i = 0; i < OPPONENTS; i++) {
        preset->opponents[i][0] = i == 0 ? first_opponent : OPPONENT_FIGHTER;
        preset->opponents[i][1] = (u8)i;
        preset->opponents[i][2] = TEAM_FOES;
    }
}

/** Puts a fighter of the match in the pool, as the start of the round does. */
static void pool_add(Shared_PlayerSettingsRecord *record) {
    const int at = s_pool->count++;
    Test_Check(at < FIGHTERS, "the stage seats two players and its opponents");
    SharedPlayer *player = &s_players[at];
    *player = (SharedPlayer){.record = record, .playerIndex = at, .controlKind = 1, .health = 1};
    player->computerControlled = record->locked;
    player->aiController = &s_brains[at];
    player->actor.behavior.animation = player;
    player->actor.kind = 1;
    player->actor.flags = PLAYER_ACTOR;
    if (at > 0) {
        s_players[at - 1].next = player;
    }
}

/** Starts a stage of the catalogue for two players and seats its fighters. */
static void start(int stage, bool bot) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(s_brains, 0, sizeof s_brains);
    Player_InitializeProfiles();
    g_gameSettings.controllerMode = PARTNER_MODE_TWO_PLAYER;
    g_gameSettings.local = 1;
    for (int i = 0; i < 2; i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
        g_gameSettings.playerSettings[i].slot = (u8)i;
    }
    if (bot) {
        g_gameSettings.playerSettings[SECOND].locked = 1;
        g_gameSettings.playerSettings[SECOND].partner = PARTNER_CHOSEN;
    }
    Random_SetSelectedStage(g_trialCatalogueStages[stage].first, g_trialCatalogueStages[stage].second);
    Stage_StartConfiguredMatch();

    memset(s_pool, 0, sizeof *s_pool);
    s_pool->m_Players = s_players;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        if (g_gameSettings.playerSettings[i].enabled == 1) {
            pool_add(&g_gameSettings.playerSettings[i]);
        }
    }
    Test_Check(s_pool->count == FIGHTERS, "every fighter of the stage has a seat");
    s_pool->m_ActiveList.head = &s_players[0];
    s_pool->m_ActiveList.tail = &s_players[FIGHTERS - 1];
    s_pool->m_ActiveList.count = FIGHTERS;
}

/** One lethal hit. A victim that is the killer hits itself. The victim is then ready to fall again. */
static void kill(int killer, int victim) {
    s_players[victim].health = 1;
    s_players[victim].record->counted = 0;
    struct Shared_ReactionInteraction packet = {.sourceObject = &s_players[killer].actor, .damage = 1};
    Playerai_ApplyDamagePacket(&s_players[victim].actor, NULL, (struct CDamageInfo_t *)&packet);
    s_players[victim].health = 1;
}

/** The stage start puts both players on one side, the opponents on another, and the limits of the stage in the match. */
static void check_setup(int kind) {
    const CGameStatus *rules = &g_gameSettings.counters;
    Test_Check(s_players[FIRST].record->rank == TEAM_PEOPLE && s_players[SECOND].record->rank == TEAM_PEOPLE,
               "both players are on one side");
    Test_Check(Player_IsTrialSide(&s_players[FIRST]) && Player_IsTrialSide(&s_players[SECOND]), "and it is the side of the Trial");
    for (int i = FOE; i < FIGHTERS; i++) {
        Test_Check(s_players[i].record->rank == TEAM_FOES && !Player_IsTrialSide(&s_players[i]), "every opponent is on the other");
    }
    Test_Check(rules->teams == (kind == KIND_TEAM || kind == KIND_FLAGS), "team frags and flags are team matches");
    Test_Check(G_CaptureRuns() == (kind == KIND_FLAGS) && G_FragTagRuns() == (kind == KIND_FRAG_TAG), "one goal alone is on");
    const int frags = kind == KIND_TEAM ? TEAM_FRAGS : kind == KIND_INDIVIDUAL ? TAGS_OR_FRAGS : 0;
    Test_Check(rules->mode == frags && rules->m_FragTagLimit == TAGS_OR_FRAGS && rules->otherLimit == FLAGS,
               "the limits are those of the stage");
    Test_Check(rules->timeLimit == (f32)(SECONDS * UNITS_PER_SECOND), "the clock counts in seconds");
    for (int team = 0; team < 5; team++) {
        Test_Check(rules->scores[team] == 0 && rules->counts[team] == 0, "no team starts with points");
    }
}

/** A won match gives the finished Trial to each person, and nothing to the bot. */
static void check_record(int stage, bool bot) {
    Test_Check(g_gameSettings.counters.humanWon == 1, "the match is a win of the people");
    Test_Check(Achieve_RecordTrialResult() == MOTECH_OK && Achieve_TrialOutcome()->failed == 0, "the win is recorded");
    const s32 level = g_trialCatalogueStages[stage].second;
    enum { TWO_PLAYER_ROW = PARTNER_MODE_TWO_PLAYER - 1 };
    Test_Check(Defs_TestBit(g_localPlayerProfiles[FIRST].levelFlags[TWO_PLAYER_ROW], level) != 0, "for the first player");
    Test_Check((Defs_TestBit(g_localPlayerProfiles[SECOND].levelFlags[TWO_PLAYER_ROW], level) != 0) == !bot,
               "and for the second one when it is a person");
}

/** Each player adds to one team score, and a suicide or a team kill of either takes from it. */
static void check_team(int stage, bool bot) {
    const CGameStatus *rules = &g_gameSettings.counters;
    kill(FIRST, FOE);
    kill(SECOND, FOE);
    Test_Check(rules->scores[TEAM_PEOPLE] == 2, "a kill of either player is a point of the team");
    kill(FIRST, FIRST);
    kill(SECOND, SECOND);
    Test_Check(rules->scores[TEAM_PEOPLE] == 0, "a suicide of either takes one");
    kill(FIRST, SECOND);
    kill(SECOND, FIRST);
    Test_Check(rules->scores[TEAM_PEOPLE] == -2 && rules->scores[TEAM_FOES] == 0, "and so does a kill of the other player");
    for (int i = 0; i < TEAM_FRAGS + 1; i++) {
        kill(i % 2, FOE);
    }
    Playerai_UpdateRoundLimits(s_pool);
    Test_Check(rules->scores[TEAM_PEOPLE] == TEAM_FRAGS - 1 && rules->elapsed == 0, "one short of the limit plays on");
    kill(SECOND, FOE);
    Playerai_UpdateRoundLimits(s_pool);
    Test_Check(rules->elapsed == 1, "the kill of the second player ends the match");
    check_record(stage, bot);
}

/** Every fighter scores alone. Either player who reaches the limit wins for both. */
static void check_individual(int stage, bool bot) {
    const CGameStatus *rules = &g_gameSettings.counters;
    kill(FIRST, FOE);
    kill(FIRST, FIRST);
    Test_Check(s_players[FIRST].record->score == 0, "a suicide takes the point of a kill");
    kill(FIRST, FOE);
    for (int i = 0; i < TAGS_OR_FRAGS - 1; i++) {
        kill(SECOND, FOE);
    }
    Playerai_UpdateRoundLimits(s_pool);
    Test_Check(s_players[FIRST].record->score == 1 && s_players[SECOND].record->score == TAGS_OR_FRAGS - 1 && rules->elapsed == 0,
               "the points of the two do not add up");
    kill(SECOND, FOE);
    Playerai_UpdateRoundLimits(s_pool);
    Test_Check(rules->elapsed == 1 && rules->scores[TEAM_PEOPLE] == 0, "the limit of the second player ends the match");
    check_record(stage, bot);
}

/** A kill of the tagged fighter is a tag, and only tags win. */
static void check_frag_tag(int stage, bool bot) {
    for (int i = 0; i < TAGS_OR_FRAGS; i++) {
        kill(SECOND, FOE);
    }
    Test_Check(Player_CheckTotalScoreWin(s_pool) == 0 && s_players[SECOND].record->score == TAGS_OR_FRAGS,
               "kills of a fighter nobody tagged win nothing");
    G_MonkeyMark(s_players[FOE].record);
    for (int i = 0; i < TAGS_OR_FRAGS - 1; i++) {
        kill(SECOND, FOE);
    }
    kill(FIRST, FOE);
    Test_Check(Player_CheckTotalScoreWin(s_pool) == 0 && s_players[SECOND].record->resultScore == TAGS_OR_FRAGS - 1 &&
                   s_players[FIRST].record->resultScore == 1,
               "each player tags alone");
    kill(SECOND, FOE);
    Test_Check(Player_CheckTotalScoreWin(s_pool) == 1, "the tags of the second player reach the limit");
    check_record(stage, bot);
}

/** Captures of either player add up for the team, and kills win no flag match. */
static void check_flags(int stage, bool bot) {
    const CGameStatus *rules = &g_gameSettings.counters;
    for (int i = 0; i < FLAGS + 1; i++) {
        kill(i % 2, FOE);
    }
    Test_Check(rules->scores[TEAM_PEOPLE] == FLAGS + 1 && Player_CheckTeamPointWin(s_pool) == 0, "kills past the limit win nothing");
    Playerai_UpdateTeamScore(&s_players[FIRST], &s_players[FIRST], CAPTURE);
    Test_Check(rules->counts[TEAM_PEOPLE] == 1 && Player_CheckTeamPointWin(s_pool) == 0, "one capture is short of two");
    Playerai_UpdateTeamScore(&s_players[SECOND], &s_players[SECOND], CAPTURE);
    Test_Check(Player_CheckTeamPointWin(s_pool) == 1, "the capture of the second player wins");
    check_record(stage, bot);
}

/** Opponents who reach a frag limit first end the match as a loss, and a loss records nothing. */
static void check_loss(int stage, bool bot) {
    const int kind = g_trialCatalogueStages[stage].first;
    if (kind != KIND_TEAM && kind != KIND_INDIVIDUAL) {
        return;
    }
    start(stage, bot);
    for (int i = 0; i < TEAM_FRAGS; i++) {
        kill(FOE, i % 2);
    }
    Test_Check(Player_CheckScoreLimit(s_pool) == 1 && g_gameSettings.counters.humanWon == 0, "the opponents win");
    Test_Check(Achieve_RecordTrialResult() == MOTECH_OK && Achieve_TrialOutcome()->failed == 1 &&
                   Defs_TestBit(g_localPlayerProfiles[FIRST].levelFlags[1], g_trialCatalogueStages[stage].second) == 0,
               "and no Trial is finished");
}

static void check_every_stage(void) {
    int seen[KIND_TEAM + 1] = {0};
    write_presets(OPPONENT_FIGHTER, TEAM_FRAGS);
    for (int stage = 0; stage < STAGES; stage++) {
        const int kind = g_trialCatalogueStages[stage].first;
        Test_Check(kind >= KIND_FLAGS && kind <= KIND_TEAM, "a stage has one of the four goals");
        seen[kind]++;
        for (int bot = 0; bot < 2; bot++) {
            start(stage, bot != 0);
            check_setup(kind);
            switch (kind) {
            case KIND_TEAM:
                check_team(stage, bot != 0);
                break;
            case KIND_INDIVIDUAL:
                check_individual(stage, bot != 0);
                break;
            case KIND_FRAG_TAG:
                check_frag_tag(stage, bot != 0);
                break;
            default:
                check_flags(stage, bot != 0);
                break;
            }
            check_loss(stage, bot != 0);
        }
    }
    Test_Check(seen[KIND_FLAGS] > 0 && seen[KIND_FRAG_TAG] > 0 && seen[KIND_INDIVIDUAL] > 0 && seen[KIND_TEAM] > 0,
               "the catalogue holds every goal");
}

/** A boss stage with no frag limit ends when the boss falls, with either partner, whatever the players scored. */
static void check_boss(void) {
    enum { BOSS_STAGE = 35 };
    write_presets(OPPONENT_BOSS, 0);
    for (int bot = 0; bot < 2; bot++) {
        start(BOSS_STAGE, bot != 0);
        SharedPlayer *boss = NULL;
        for (int i = FOE; i < FIGHTERS; i++) {
            boss = s_players[i].record->controlMode != 0 ? &s_players[i] : boss;
        }
        Test_Check(boss != NULL && g_gameSettings.counters.enabled == 1 && g_gameSettings.counters.mode == 0, "the stage has its boss");
        kill(FIRST, FOE);
        kill(SECOND, FOE);
        s_players[FIRST].health = s_players[SECOND].health = 0;
        Playerai_UpdateRoundLimits(s_pool);
        Test_Check(g_gameSettings.counters.elapsed == 0, "points and the falls of the players end nothing");
        boss->health = 0;
        Playerai_UpdateRoundLimits(s_pool);
        Test_Check(g_gameSettings.counters.elapsed == 1, "the fall of the boss does");
        check_record(BOSS_STAGE, bot != 0);
    }
}

int main(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the option table registers");
    Sys_EngineBind(engine);
    Com_RngReseed(1); /* the engine seeds at boot, and a stage start holds the streams */
    check_every_stage();
    check_boss();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    return 0;
}
