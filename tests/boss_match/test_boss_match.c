/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The fight against a pack boss over the real game library: the launch seats the boss, the intro stands the fighter of player 1
 * on the mark of the hero, the round gives the teams, the health and the boxes, hits count by the weak point they meet, the
 * phases move the body and strike, and the falls of the players lose the match. The packs, the seating, the floor, the effects
 * and the end of a round are stand ins. */
#include <math.h>
#include <string.h>

#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "AI/NAV/NAV_UPDATECOMPUTERPLAYERSTATUS.H"
#include "COMMON/PLAYER_CALLS.H"
#include "PORT/FIGHTER_SEAT.H"
#include "SYSTEM/LIST.H"
#include "TRIALS/BOSS_MATCH.H"
#include "TRIALS/BOSS_SOURCE.H"
#include "assets/pack_cast.h"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "test_check.h"
#include "trials/boss_catalog.h"
#include "trials/trials_boss.h"

extern s32 Player_GetMaxHealth(void *player);

static const char warden[] = {
#embed "../../code/trials/tests/fixtures/data/fixture/bosses/warden.json"
    , '\0'};

static const char ranger[] = {
#embed "../../code/trials/tests/fixtures/data/fixture/bosses/ranger.json"
    , '\0'};

enum { ARENA = 70, SEATS = 3, ALLY = 1, BOSS = 15, HERO_PACK_CHARACTER = PACK_CHARACTER_FIRST + 1, POINT = 256 };

static BossSpec *s_spec, *s_mini; /* the story boss and the mini-boss */
static SharedPlayer s_players[SEATS]; /* player 1, player 2 and the boss */
static int s_ended, s_effects, s_blows;
static s32 s_blow;
static bool s_ready = true;
static Pack_Character s_cast[2] = {{.pack = "fixture", .id = "scout", .name = "fixture:scout", .title = "SCOUT"},
                                   {.pack = "fixture", .id = "chief", .name = "fixture:chief", .title = "CHIEF"}};

/* ---- the stand ins ---- */

const BossSpec *BossCatalog_Find(const char *name) {
    if (strcmp(name, "fixture:ranger") == 0) {
        return s_mini;
    }
    return strcmp(name, "fixture:warden") == 0 ? s_spec : nullptr;
}
const BossSpec *BossCatalog_At(size_t place) {
    BossSpec *const bosses[] = {s_mini, s_spec};
    return place < 2 ? bosses[place] : nullptr;
}
bool BossCatalog_IsMini(const char *name) {
    return BossCatalog_Find(name) == s_mini;
}
int BossCatalog_Body(const char *name) {
    return BossCatalog_Find(name) ? PACK_CHARACTER_FIRST : -1;
}
int BossCatalog_Level(const char *name) {
    return BossCatalog_Find(name) ? ARENA : -1;
}
int Pack_CastFind(const char *name) {
    return strcmp(name, "fixture:scout") == 0 ? PACK_CHARACTER_FIRST : -1;
}
const Pack_Character *Pack_CastByNumber(int number) {
    const int place = number - PACK_CHARACTER_FIRST;
    return place >= 0 && place < 2 ? &s_cast[place] : nullptr;
}
int Pack_ArenaFind(const char *name) {
    return strcmp(name, "fixture:yard") == 0 ? ARENA : -1;
}
bool Fighter_Ready(int number) {
    (void)number;
    return s_ready;
}
bool Fighter_PlayCue(SharedPlayer *player, const char *cue) {
    (void)player, (void)cue;
    return true;
}
s32 Random_AddStageOpponent(u8 *request) {
    Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[BOSS];
    record->enabled = record->locked = 1;
    record->character = (s8)(request[0] - 1);
    record->team = request[1];
    record->rank = request[2];
    return BOSS;
}
int Playerai_SetPositionAndFloor(void *player, void *position) {
    ((SharedPlayer *)player)->actor.position0 = ((SharedPlayer *)player)->weapon.position0 = *(CVector3 *)position;
    return 0;
}
void R_InterpGlobalCutOwner(uint64_t owner) {
    (void)owner;
}
f32 Gobjinst_GetActorHeight(LevelActor *actor) {
    (void)actor;
    return 184.0f;
}
s32 Particle_SpawnEffectGroup(struct EffectSystem *system, void *source, void *owner, s32 *references, void *follow, s32 kind,
                              CVector3 velocity, CQuatern turn, CVector3 place, CVector3 *aim, s32 mode, s32 flags) {
    (void)system, (void)source, (void)owner, (void)references, (void)follow, (void)velocity, (void)turn, (void)place, (void)aim;
    (void)mode, (void)flags;
    Test_Check(kind != 0, "every effect has a kind");
    return ++s_effects;
}
void Playerai_ApplyDamagePacket(LevelActor *actor, struct Dest *state, CDamageInfo *blow) {
    (void)actor, (void)state;
    s_blows++;
    s_blow = blow->m_Hits;
}
void Playerai_EndRound(void *pool) {
    (void)pool;
    s_ended++;
    g_gameSettings.counters.elapsed = 1;
}

/** The body has no health of its own here, so what a player starts with comes from the boss alone. */
void *Scene_FindActorDefinition(struct Shared_World *world, s32 kind, s32 id) {
    static _Alignas(16) char body[1024];
    (void)world, (void)kind, (void)id;
    return body;
}
bool Game_AuthoredFrameDue(void) {
    return true;
}
void Scaled_UpdateTargetPitch(AiController *brain) {
    (void)brain;
}
void Player_CommandPass(SharedPlayer *player) {
    (void)player;
}

/* ---- the match ---- */

/** Seats player 1 as a pack character and player 2 beside it, in the arena of the boss. */
static void seat_players(void) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(s_players, 0, sizeof s_players);
    g_selectedLevelId = ARENA;
    g_gameSettings.local = 1;
    for (int i = 0; i < 2; i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
        g_gameSettings.playerSettings[i].rank = 0xFF;
    }
    Fighter_Seat(&g_gameSettings.playerSettings[0], HERO_PACK_CHARACTER);
    Fighter_Seat(&g_gameSettings.playerSettings[ALLY], 3);
    s_ended = s_effects = s_blows = 0;
}

/** Puts the three players into the pool, as the start of a session does. */
static void fill_pool(void) {
    static const int seat[SEATS] = {0, ALLY, BOSS};
    CPlayerPool *pool = &g_gameSession.menu[0];
    List_InitializeIntrusive(&pool->m_FreeList, offsetof(SharedPlayer, previousPlayer), offsetof(SharedPlayer, next));
    List_InitializeIntrusive(&pool->m_ActiveList, offsetof(SharedPlayer, previousPlayer), offsetof(SharedPlayer, next));
    pool->count = SEATS;
    for (int i = 0; i < SEATS; i++) {
        SharedPlayer *player = &s_players[i];
        player->record = &g_gameSettings.playerSettings[seat[i]];
        player->actor.kind = 1;
        player->actor.flags = 0x100000;
        player->actor.behavior.animation = player;
        player->health = 100 * POINT;
        player->next = player->previousPlayer = nullptr;
        List_AppendIntrusive(&pool->m_ActiveList, player);
    }
}

/** Starts the match of the boss and its first frame. */
static SharedPlayer *open_round(int respawns) {
    const BossMatchSetup setup = {.name = "fixture:warden", .tier = 1, .respawns = respawns};
    seat_players();
    Test_Check(BossMatch_Begin(&setup) == MOTECH_OK, "the fight is prepared");
    g_gameSession.mode = 13;
    BossMatch_RoundStart();
    fill_pool();
    SharedPlayer *boss = &s_players[2];
    boss->health = Player_GetMaxHealth(boss);
    s_players[0].actor.position0 = (CVector3){0.0f, 0.0f, 0.0f};
    s_players[1].actor.position0 = (CVector3){5000.0f, 0.0f, 0.0f};
    g_frameElapsedTime = g_gameClockTicksPerSecond / 60.0f;
    Test_Check(!BossMatch_Frame(&g_gameSession.menu[0]), "the first frame ends nothing");
    return boss;
}

/** A refused launch seats nobody. A good one gives the boss its body and its team. */
static void launch(void) {
    seat_players();
    const BossMatchSetup nobody = {.name = "fixture:nobody"}, setup = {.name = "fixture:warden", .tier = 2, .respawns = 3};
    Test_Check(BossMatch_Begin(&nobody) == MOTECH_ERR_NOT_FOUND && !g_gameSettings.playerSettings[BOSS].enabled, "no such boss");
    s_ready = false;
    Test_Check(BossMatch_Begin(&setup) == MOTECH_ERR_FORMAT && !g_gameSettings.playerSettings[BOSS].enabled, "no body, no boss");
    s_ready = true;
    Test_Check(BossMatch_Tour() == nullptr && BossMatch_IntroSeats() == 1, "without a boss the arena keeps its own tour");
    g_gameSettings.playerSettings[ALLY].rank = 2; /* a bot beside player 1, with the team Quickmatch dealt it */
    Test_Check(BossMatch_Begin(&setup) == MOTECH_OK, "the boss takes a seat");
    Test_Check(g_gameSettings.playerSettings[0].rank == 0 && g_gameSettings.playerSettings[ALLY].rank == 0,
               "the bot beside player 1 is on the same side");
    const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[BOSS];
    Test_Check(Fighter_Number(record) == PACK_CHARACTER_FIRST && record->team == 2 && record->rank == 1, "its body, tier and team");
    Test_Check(BossMatch_Tour() == s_spec->tour && BossMatch_IntroSeats() == BOSS + 1, "its pan takes the place of the tour");
    g_selectedLevelId = 3;
    Test_Check(BossMatch_Tour() == nullptr, "a match in another arena is not the fight");
    g_selectedLevelId = ARENA;
    record = nullptr;
    BossMatch_End();
    Test_Check(BossMatch_Tour() == nullptr, "an ended fight is gone");
}

/** The intro holds two bodies: the chosen fighter of player 1 on the mark of the hero, and the boss on its own. */
static void hero_swap(void) {
    const BossMatchSetup setup = {.name = "fixture:warden", .tier = 1, .respawns = 3};
    seat_players();
    Test_Check(BossMatch_Begin(&setup) == MOTECH_OK, "the fight is prepared");
    g_gameSession.mode = 12;
    fill_pool();
    BossMatch_IntroCast(&g_gameSession);
    const SharedPlayer *first = g_gameSession.menu[0].m_ActiveList.head;
    const SharedPlayer *second = first ? first->next : nullptr;
    Test_Check(first == &s_players[0] && second == &s_players[2] && second->next == nullptr, "player 2 stays out of the pan");
    s_players[0].actor.position0 = (CVector3){900.0f, 900.0f, 900.0f};
    s_players[0].movementSpeed = 5.0f;
    s_players[0].eyeLag = 40.0f;
    BossMatch_IntroFrame();
    Test_Check(first->eyeLag == 0.0f, "a jump leaves no lag of the eye, which would lift the body");
    Test_Check(Fighter_Number(first->record) == HERO_PACK_CHARACTER && first->actor.position0.x == 0.0f &&
                   first->actor.position0.y == 0.0f && first->actor.position0.z == 200.0f && first->actor.yaw == 0.0f &&
                   first->movementSpeed == 0.0f,
               "the fighter of player 1 stands where the hero stood");
    Test_Check(second->actor.position0.z == -200.0f && fabsf(second->actor.yaw - 3.14159f) < 0.001f, "the boss faces it");
    Test_Check(BossMatch_HoldsInput(first) && BossMatch_HoldsInput(second), "nobody acts in the pan");
    Test_Check(BossMatch_ShowsIntro(), "the pan draws its two bodies");
    g_gameSession.mode = 13;
    Test_Check(!BossMatch_ShowsIntro(), "the match draws them itself");
}

static AiController s_brain;

/** Gives the brain a behaviour that does nothing. */
static void AiBehaviourStandIn(void) {
    static _Alignas(16) char nothing[256];
    s_brain.behaviour = (void *)nothing;
}

/** A mini-boss without a pan leaves the arena its own opening, and then fights by the same rules. */
static void mini_boss(void) {
    const BossMatchSetup setup = {.name = "fixture:ranger", .tier = 1, .respawns = 1};
    seat_players();
    Test_Check(BossMatch_Begin(&setup) == MOTECH_OK, "a mini-boss takes a seat");
    Test_Check(BossMatch_Tour() == nullptr && BossMatch_IntroSeats() == 1, "the arena keeps its own tour");
    g_gameSession.mode = 12;
    fill_pool();
    BossMatch_IntroCast(&g_gameSession);
    s_players[0].actor.position0.x = 7.0f;
    BossMatch_IntroFrame();
    Test_Check(g_gameSession.menu[0].m_ActiveList.head == &s_players[0] && s_players[0].next == &s_players[1] &&
                   s_players[0].actor.position0.x == 7.0f,
               "nobody is moved in it");
    Test_Check(!BossMatch_ShowsIntro(), "and nobody is drawn in it");
    g_gameSession.mode = 13;
    BossMatch_RoundStart();
    fill_pool();
    SharedPlayer *boss = &s_players[2];
    boss->health = Player_GetMaxHealth(boss);
    g_frameElapsedTime = g_gameClockTicksPerSecond / 60.0f;
    Test_Check(!BossMatch_Frame(&g_gameSession.menu[0]) && boss->health == 300 * POINT && boss->actor.position0.z == -200.0f,
               "it has its own health and start");
    Test_Check(!BossMatch_HoldsInput(boss), "its first phase hunts");
    AiBehaviourStandIn();
    boss->health = 225 * POINT;
    boss->computerControlled = 1;
    s_brain.player = boss;
    Nav_UpdateComputerPlayerStatus(&s_brain);
    Test_Check(g_gameSession.hud.bars[0].target == 75, "the bar on the screen shows the health");
    boss->health = 140 * POINT;
    (void)BossMatch_Frame(&g_gameSession.menu[0]);
    Test_Check(BossMatch_HoldsInput(boss), "half its health turns the phase");
    s_players[0].health = 0;
    Test_Check(BossMatch_Frame(&g_gameSession.menu[0]) && s_ended == 1, "the falls lose against it too");
    BossMatch_End();
}

/** The round gives the teams, the health bar, the start and the boxes. */
static void round_opens(void) {
    SharedPlayer *boss = open_round(3);
    const Shared_PlayerSettingsRecord *seats = g_gameSettings.playerSettings;
    Test_Check(seats[0].rank == 0 && seats[ALLY].rank == 0 && seats[BOSS].rank == 1 && seats[BOSS].controlMode == 1 &&
                   g_gameSettings.counters.enabled == 1,
               "the players are one team and the boss has the bar of a boss");
    Test_Check(boss->health == 400 * POINT && Player_GetMaxHealth(&s_players[2]) == 400 * POINT, "it has the health of its file");
    boss->health = 0;
    Playerai_InitializePlayerHealth(boss);
    Test_Check(boss->health == 400 * POINT && boss->actor.behavior.health == 400 * POINT, "and starts with all of it");
    Test_Check(strcmp(BossMatch_Title(boss), "THE WARDEN") == 0 && BossMatch_Title(&s_players[0]) == nullptr,
               "its bar has its title");
    Test_Check(boss->actor.position0.z == -200.0f && BossMatch_HoldsInput(boss) && !BossMatch_HoldsInput(&s_players[0]),
               "it stands at its start, and only its bot is held");
    Box box[BOSS_MATCH_BOXES];
    Test_Check(BossMatch_Boxes(&s_players[0].actor, box) == 0 && BossMatch_Boxes(&boss->weapon, box) == 0,
               "a player and the gun of the boss have their own boxes");
    Test_Check(BossMatch_Boxes(&boss->actor, box) == 3 && box[0].min.x == -100.0f && box[0].max.y == 200.0f,
               "the hull and two weak points");
    boss->actor.bounds = (Box){{0}};
    BossMatch_Bounds(&boss->actor);
    Test_Check(boss->actor.bounds.min.x <= -100.0f && boss->actor.bounds.max.y >= 200.0f, "its bounds hold them all");
}

/** A shot at the guarded body does nothing, one at the eye does its damage, and only the hit that was noted counts so. */
static void weak_points(void) {
    SharedPlayer *boss = open_round(3);
    Shared_Particle shot = {0};
    shot.inst.kind = 2;
    shot.inst.velocity = (CVector3){0.0f, 0.0f, -40.0f};
    const CVector3 eye = {0.0f, 160.0f, -100.0f}, chest = {0.0f, 80.0f, -100.0f};
    Test_Check(!BossMatch_NoteHit(&s_players[0].actor, (LevelActor *)&shot, eye), "a player has no weak point");
    Test_Check(BossMatch_Damage(&s_players[0], 500, -1) == 500, "and takes its damage whole");
    Test_Check(BossMatch_NoteHit(&boss->actor, (LevelActor *)&shot, chest) && BossMatch_Damage(boss, 10 * POINT, -1) == 0,
               "the guarded chest");
    Test_Check(BossMatch_NoteHit(&boss->actor, (LevelActor *)&shot, eye) && BossMatch_Damage(boss, 10 * POINT, -1) == 10 * POINT,
               "the eye");
    Test_Check(BossMatch_Damage(boss, 10 * POINT, -1) == 0, "the next hit meets the body again");
    boss->actor.position0.y = -900.0f;
    Test_Check(BossMatch_Damage(boss, boss->health, 27) == 0, "a kill box does not win the fight");
    (void)BossMatch_Frame(&g_gameSession.menu[0]);
    Test_Check(boss->actor.position0.y == 0.0f && boss->actor.position0.z == -200.0f, "it goes back to its start");
}

/** Half the health turns the phase, the boss leaps at the nearest player, and the landing hurts that one alone. */
static void phases_strike(void) {
    SharedPlayer *boss = open_round(3);
    boss->health = 190 * POINT;
    float top = 0.0f;
    int frames = 0;
    while (frames++ < 60 * 5 && (top == 0.0f || boss->actor.position0.y > 0.0f)) {
        (void)BossMatch_Frame(&g_gameSession.menu[0]);
        top = fmaxf(top, boss->actor.position0.y);
    }
    Test_Check(top > 100.0f && fabsf(boss->actor.position0.z) < 1.0f, "the body flies the leap and lands on the player");
    Test_Check(s_blows > 0 && s_blow > 0 && s_effects > 0, "the landing hurts");
    const int blows = s_blows;
    s_players[0].actor.position0.x = -9000.0f;
    boss->health = 190 * POINT;
    for (int i = 0; i < 60; i++) {
        (void)BossMatch_Frame(&g_gameSession.menu[0]);
    }
    Test_Check(s_blows == blows, "nobody near, nobody hurt");
}

/** The falls of both players count together. The third one loses the match, and a dead boss wins it for them. */
static void falls_and_victory(void) {
    (void)open_round(3);
    CPlayerPool *pool = &g_gameSession.menu[0];
    for (int fall = 1; fall <= 2; fall++) {
        SharedPlayer *player = &s_players[fall - 1];
        player->health = 0;
        Test_Check(!BossMatch_Frame(pool) && !BossMatch_Frame(pool), "a fall counts once");
        player->health = 100 * POINT;
        Test_Check(!BossMatch_Frame(pool), "the match goes on");
    }
    g_gameSettings.counters.humanWon = 1;
    s_players[0].health = 0;
    Test_Check(BossMatch_Frame(pool) && s_ended == 1 && g_gameSettings.counters.humanWon == 0, "the third fall loses");
    Test_Check(!BossMatch_Frame(pool) && s_ended == 1, "the round ends once");

    SharedPlayer *boss = open_round(0);
    for (int i = 0; i < 5; i++) {
        s_players[0].health = i % 2 ? 100 * POINT : 0;
        Test_Check(!BossMatch_Frame(pool), "with no count of its own the fight leaves the falls to the run");
    }
    boss->health = 0;
    Test_Check(!BossMatch_Frame(pool), "the elimination of the cartridge ends the round for the players");

    (void)open_round(1);
    g_gameSettings.counters.state = 1; /* as Playerai_BeginRoundEnd leaves it, with elapsed cleared */
    s_players[0].health = 0;
    Test_Check(!BossMatch_Frame(pool) && s_ended == 0, "no fall counts behind the results");
}

/** The Trials reach the same fight through their seam. */
static void trials_seam(void) {
    seat_players();
    G_BossSourceBind();
    const TrialsBossFight fight = {.id = "fixture:warden", .tier = 0, .respawns = 2, .seats = 2};
    Test_Check(TrialsBoss_Level("fixture:warden") == ARENA && TrialsBoss_Level("fixture:nobody") == -1, "the arena of a pack boss");
    Test_Check(strcmp(TrialsBoss_At(4), "fixture:ranger") == 0 && strcmp(TrialsBoss_At(5), "fixture:warden") == 0 &&
                   TrialsBoss_At(6) == nullptr, "after the four of the cartridge");
    Test_Check(TrialsBoss_IsMini("fixture:ranger") && !TrialsBoss_IsMini("fixture:warden") && !TrialsBoss_IsMini("bastille"),
               "the maps tell a mini-boss from a boss of a story");
    Test_Check(TrialsBoss_Body("fixture:ranger") == PACK_CHARACTER_FIRST && TrialsBoss_Body("fixture:nobody") == -1 &&
                   TrialsBoss_Body("bastille") == TRIALS_BASTILLE && TrialsBoss_Body("nobody") == -1,
               "a portrait shows the body of the boss");
    Test_Check(TrialsBoss_Begin(&fight) == MOTECH_OK && BossMatch_Tour() == s_spec->tour, "a room begins the fight");
    TrialsBoss_End();
    Test_Check(BossMatch_Tour() == nullptr, "and ends it");
}

int main(void) {
    char why[256] = "";
    Test_Check(BossSpec_Read("fixture:warden", warden, strlen(warden), &s_spec, why, sizeof why) == MOTECH_OK, why);
    Test_Check(BossSpec_Read("fixture:ranger", ranger, strlen(ranger), &s_mini, why, sizeof why) == MOTECH_OK, why);
    Com_RngReseed(1); /* a round draws the seed of its fight */
    launch();
    hero_swap();
    mini_boss();
    round_opens();
    weak_points();
    phases_strike();
    falls_and_victory();
    trials_seam();
    BossSpec_Free(s_spec);
    BossSpec_Free(s_mini);
    return 0;
}
