/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real Frag Tag round, round end, player model and aim HUD run on g_gameSettings alone. The match setup and the pickups
 * write the same words, so every step of the round is read back from the record. */
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "input/in_players.h"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/WORLD.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "test_check.h"
#include "match_roles.h"

int Runner_BotPilot(void);
int Runner_BotPilot(void) { return 0; }

extern void Player_UpdateFragTagSelection(s8 *pool);
extern void Playerai_EndRound(void *pool);
extern int Playerai_BeginRoundEnd(char *pool);
/* The match of this test has no boss, so it has no gauge to settle. */
void Nav_SettleBossGauges(const void *pool);
void Nav_SettleBossGauges(const void *pool) {
    (void)pool;
}
extern void Player_StartPlayerAnimation(SharedPlayer *player, s32 state);
extern void Playerai_DrawAimHud(SharedPlayer *player, void *view);

enum {
    DUEL = 2,
    IT_HEALTH = 0xA00,
    BODY_HEALTH = 100,
    TALSET_HEALTH = 0x19000,
    FLIP_TICKS = 225,
    IT_MODEL = 1123,
    BODY_MODEL = 77,
    AIM_ICON = 730,
    /* The steps of a round in m_FragTagMode. */
    ROUND_START = 0, ROUND_SELECT = 1, ROUND_ALL = 2, ROUND_ROTATE = 3, ROUND_ASSIGN = 5, ROUND_FLIP = 6, ROUND_PLAY = 7
};

/* The state the units read. */
Shared_World g_world;
struct Shared_Game g_gameSettings;
struct Profile g_localPlayerProfiles[IN_PLAYERS];
int g_fragTagModelId = IT_MODEL;
int g_characterModelIds[CHARACTER_BODIES] = {BODY_MODEL};
s32 g_playerSpecialModelIds[3] = {1121, 1122, IT_MODEL};
float g_frameElapsedTime;
double g_tickSeconds = 1.0 / 30.0;

static SharedPlayer s_players[COM_SEAT_MAX];
static ActorHealthDefinition s_body = {.health = BODY_HEALTH};
static CPlayerPool s_pool;
static uint32_t s_cue;
static s32 s_model;
static int s_icons, s_states;
static s32 s_draw = 5; /* what the random numbers of the game give */

unsigned char *SettingsStorage(void) { return (unsigned char *)&g_gameSettings; }
s32 Cinema_IsSequenceActive(void) { return 0; }
int Cinema_IsSequenceInWindow(void) { return 0; }
s32 Graphu64_NextRandom(void) { return s_draw; }
bool G_FrontendActive(void) { return false; }
void G_MusicRetaliationEnd(void) {}
void Control_SetControllerMode(s32 mode) { (void)mode; }
void Playerai_InitializePlayerHealth(void *player) { (void)player; }
void Player_ResetPlayerWeapons(void *player) { (void)player; }
uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    (void)position;
    (void)owner;
    s_cue = cue;
    return 0;
}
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
    Test_Check(state == 21, "a round end puts every player in the round end state");
    return ++s_states;
}
void Scene_ChangeInstanceModel(void *world, void *player, s32 model, s32 animation) {
    (void)world;
    (void)player;
    (void)animation;
    s_model = model;
}
void Playerai_DrawProjectedAimIcon(void *view, CVector3 *position, s32 icon, f32, f32, f32) {
    (void)view;
    (void)position;
    Test_Check(icon == AIM_ICON, "the aim HUD draws the aim icon");
    ++s_icons;
}

/** Starts a Frag Tag match of a number of players. */
static CGameStatus *start_match(int players) {
    CGameStatus *rules = &g_gameSettings.counters;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(s_players, 0, sizeof s_players);
    memset(&s_pool, 0, sizeof s_pool);
    s_cue = 0;
    for (int i = 0; i < players; ++i) {
        s_players[i].record = &g_gameSettings.playerSettings[i];
        s_players[i].playerIndex = i;
        s_players[i].actor.definition = &s_body;
        s_players[i].next = i + 1 < players ? &s_players[i + 1] : NULL;
    }
    s_pool.m_Players = s_players;
    s_pool.m_ActiveList.head = &s_players[0];
    s_pool.m_ActiveList.tail = &s_players[players - 1];
    s_pool.m_ActiveList.count = players;
    s_pool.count = players;
    g_gameSettings.local = 1;
    Test_Roles(ROLES_FRAG_TAG);
    rules->mask = IT_HEALTH;
    return rules;
}

static void step(void) {
    Player_UpdateFragTagSelection((s8 *)&s_pool);
}

/** A round picks one player, tells everyone with the cue of its skin and then plays. */
static void check_pick(void) {
    static const uint32_t cues[] = {6305, 6505, 6405};
    for (int skin = 0; skin < 3; ++skin) {
        CGameStatus *rules = start_match(DUEL);
        rules->m_FragTagSelectionType = 3;
        rules->m_nFragTagSkin = skin;
        step();
        Test_Check(rules->m_FragTagMode == ROUND_SELECT, "a new round goes on to the pick");
        step();
        Test_Check(rules->m_FragTagMode == ROUND_ROTATE && rules->m_FragTagPlayerChosen == 1, "the pick starts to rotate");
        int steps = 0;
        while (rules->m_FragTagMode == ROUND_ROTATE && steps < 100) {
            step();
            ++steps;
        }
        Test_Check(rules->m_FragTagMode == ROUND_PLAY && steps == 58, "the pick lands after its rotation");
        Test_Check(s_cue == cues[skin], "the pick plays the cue of the skin of the match");
        const bool first = G_IsMonkey(s_players[0].record), second = G_IsMonkey(s_players[1].record);
        Test_Check(first != second, "one player is it");
        Test_Check(s_players[first ? 0 : 1].health == IT_HEALTH, "the player that is it takes the health of the rules");

        rules->m_FragTagFlipTimer = 9;
        step();
        Test_Check(rules->m_FragTagMode == ROUND_PLAY && rules->m_FragTagFlipTimer == 0, "play clears the flip timer");
    }
}

/** Every pick of one to four players and of a full match ends with one player that is it, and each player is the end of one pick. */
static void check_every_seat(s32 selection) {
    for (int players = 1; players <= COM_SEAT_MAX; players = players == 4 ? COM_SEAT_MAX : players + 1) {
        bool picked[COM_SEAT_MAX] = {false};
        for (int pick = 0; pick < players; ++pick) {
            CGameStatus *rules = start_match(players);
            rules->m_FragTagSelectionType = selection;
            rules->m_FragTagPlayerChosen = pick - 1;
            s_draw = pick;
            for (int steps = 0; rules->m_FragTagMode != ROUND_PLAY; ++steps) {
                Test_Check(steps < 100 + 10 * players, "a pick ends");
                step();
            }
            int it = 0;
            for (int i = 0; i < players; ++i) {
                it += G_IsMonkey(s_players[i].record);
                picked[i] = picked[i] || G_IsMonkey(s_players[i].record);
            }
            Test_Check(it == 1, "one player of any number is it");
        }
        for (int i = 0; i < players; ++i) {
            Test_Check(picked[i], "a pick can land on every player");
        }
    }
}

/** In a full match the pickup turns everybody but its taker, and the flip gives the tag back to the taker. */
static void check_full_flip(void) {
    /* The first seat, the last one and two between them. */
    for (int taker = 0; taker < COM_SEAT_MAX; taker += (COM_SEAT_MAX - 1) / 3) {
        CGameStatus *rules = start_match(COM_SEAT_MAX);
        rules->m_FragTagMode = ROUND_ALL;
        s_players[taker].record->assigned = 1;
        step();
        step();
        for (int i = 0; i < COM_SEAT_MAX; ++i) {
            Test_Check(G_IsMonkey(s_players[i].record) == (i != taker), "the pickup turns everybody but its taker");
        }
        for (int i = 0; i < FLIP_TICKS; ++i) {
            step();
        }
        Test_Check(rules->m_FragTagMode == ROUND_PLAY, "the flip of a full match ends in play");
        for (int i = 0; i < COM_SEAT_MAX; ++i) {
            Test_Check(G_IsMonkey(s_players[i].record) == (i == taker), "the taker is it again");
        }
    }
}

/** The pickup that turns everyone starts the flip, and the flip ends in play. */
static void check_flip(void) {
    CGameStatus *rules = start_match(DUEL);
    rules->enabled = 1;
    rules->m_FragTagMode = ROUND_ALL;
    step();
    Test_Check(rules->m_FragTagMode == ROUND_ASSIGN && rules->m_FragTagFlipTimer == FLIP_TICKS, "the pickup starts the flip timer");

    s_players[1].record->assigned = 1;
    s_players[1].record->controlMode = 1;
    s_players[1].record->character = 11;
    step();
    Test_Check(rules->m_FragTagMode == ROUND_FLIP, "the assignment goes on to the flip");
    Test_Check(G_IsMonkey(s_players[0].record) && s_players[0].health == IT_HEALTH,
               "an assigned player is it with the health of the rules");
    Test_Check(s_players[1].health == TALSET_HEALTH, "a boss keeps its own health while the boss rule is on");

    for (int i = 1; i < FLIP_TICKS; ++i) {
        step();
    }
    Test_Check(rules->m_FragTagMode == ROUND_FLIP && rules->m_FragTagFlipTimer == 1, "the flip lasts its whole timer");
    step();
    Test_Check(rules->m_FragTagMode == ROUND_PLAY && rules->m_FragTagFlipTimer == 0, "the flip ends in play");
    Test_Check(!G_IsMonkey(s_players[0].record) && G_IsMonkey(s_players[1].record), "the flip turns every player");

    rules = start_match(DUEL);
    rules->m_FragTagMode = ROUND_ASSIGN;
    s_players[1].record->assigned = 1;
    s_players[1].record->controlMode = 1;
    s_players[1].record->character = 11;
    step();
    Test_Check(s_players[1].health == BODY_HEALTH * 256, "a boss takes the health of its body while the boss rule is off");
}

/** The end of a round is flagged in the record with and without teams, so the round end can begin. */
static void check_round_end(void) {
    for (s32 teams = 0; teams < 2; ++teams) {
        CGameStatus *rules = start_match(DUEL);
        rules->teams = teams;
        s_states = 0;
        Playerai_EndRound(&s_pool);
        Test_Check(rules->elapsed == 1 && rules->round == teams, "the end of the round is flagged");
        Playerai_EndRound(&s_pool);
        Test_Check(s_states == DUEL, "a round ends once");
        Test_Check(Playerai_BeginRoundEnd((char *)&s_pool) == 1, "the round end begins");
        Test_Check(rules->elapsed == 0 && rules->state == 1, "the round end takes the flag");
    }
}

/** The model and the aim icon follow the record. */
static void check_views(void) {
    start_match(DUEL);
    SharedPlayer *player = &s_players[0];
    G_MonkeyMark(player->record);
    Player_StartPlayerAnimation(player, 1);
    Test_Check(s_model == IT_MODEL, "the player that is it wears the Frag Tag model");
    G_RolesEnd();
    Player_StartPlayerAnimation(player, 1);
    Test_Check(s_model == BODY_MODEL, "a match without Frag Tag keeps the body");

    player->icons = 1;
    player->target = AIM_ICON;
    player->carried = -1;
    s_icons = 0;
    Playerai_DrawAimHud(player, NULL);
    Test_Check(s_icons == 0, "a multiplayer match hides the aim icon while the option is off");
    g_gameSettings.bonusIcon = 1;
    Playerai_DrawAimHud(player, NULL);
    Test_Check(s_icons == 1, "a multiplayer match shows the aim icon while the option is on");
}

int main(void) {
    check_pick();
    check_every_seat(3);
    check_every_seat(0);
    check_full_flip();
    check_flip();
    check_round_end();
    check_views();
    (void)printf("frag_tag: pick and flip of every seat count, round end, model and aim icon hold on the settings record\n");
    return 0;
}
