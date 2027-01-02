/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real damage unit scores a kill for the teams. The match rules are read from g_gameSettings and the points land in
 * g_gameSettings, where the score limit, the HUD and the results read them. */
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/WORLD.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RESULTS_HEADING_CHARACTER.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "RENDER/SHARED_REACTIONINTERACTION.H"
#include "test_check.h"
#include "match_roles.h"

int Runner_BotPilot(void);
int Runner_BotPilot(void) { return 0; }

/* The hits on another warrior that the battle cries were told of. */
static int s_hits;
void MeleeVocals_Hit(SharedPlayer *player);
void MeleeVocals_Hit(SharedPlayer *player) {
    (void)player;
    ++s_hits;
}

extern void Playerai_ApplyDamagePacket(struct LevelActor *levelActor,
                                       struct Dest *behavior,
                                       struct CDamageInfo_t *damageInfo);

enum { KILLER, VICTIM, PLAYERS };
enum { TEAMS = 5, PLAYER_ACTOR = 0x300000 };

/* The state the unit reads. */
Shared_World g_world;
GameSession g_gameSession;
struct Shared_Game g_gameSettings;
struct CNavData_t g_navigationGraph;
int g_playerHitCounts[COM_SEAT_MAX];
/* The names of the bosses, which no seat of this test is. */
struct ResultsHeadingCharacter g_resultCharacterHeadings[1];
s32 Fighter_RosterRow(s32 number) {
    (void)number;
    Test_Check(false, "no boss is named");
    return 0;
}

static SharedPlayer s_players[PLAYERS];
static AiController s_controllers[PLAYERS];
static NavigationSearchNode s_node;

s32 Cinema_IsSequenceActive(void) { return 0; }
int Cinema_IsSequenceInWindow(void) { return 0; }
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
s32 Player_GetPlayerIndex(void *pool, void *player) {
    (void)pool;
    return (s32)((SharedPlayer *)player - s_players);
}
s32 Graphu64_NextEventRandom(void) { return 0; }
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
void Gsky_PostScaledScreenMessage(void *owner, void *view, char *text, f32 size) {
    (void)owner;
    (void)view;
    (void)text;
    (void)size;
}
void CopyString(char *out, const char *in) {
    memcpy(out, in, strlen(in) + 1U);
}

/** Kills the victim with a hit of the killer in a match of a type. A victim that is the killer hits itself. */
static void land_kill(int kind, int victim, u8 killer_team, u8 victim_team, u8 victim_is_it) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(s_players, 0, sizeof s_players);
    memset(s_controllers, 0, sizeof s_controllers);
    g_gameSettings.counters.teams = kind == ROLES_TEAM || kind == ROLES_CAPTURE_THE_FLAG;
    Test_Roles(kind);
    for (int i = 0; i < PLAYERS; ++i) {
        s_players[i].record = &g_gameSettings.playerSettings[i];
        s_players[i].aiController = &s_controllers[i];
        s_players[i].playerIndex = i;
        s_players[i].health = 1;
        s_players[i].actor.behavior.animation = &s_players[i];
        s_players[i].actor.kind = 1;
        s_players[i].actor.flags = PLAYER_ACTOR;
    }
    s_players[KILLER].record->rank = killer_team;
    if (victim != KILLER) {
        s_players[victim].record->rank = victim_team;
    }
    if (victim_is_it && kind == ROLES_FRAG_TAG) {
        G_MonkeyMark(s_players[victim].record);
    } else if (victim_is_it) {
        Test_Check(G_FlagClaim(s_players[victim].record), "the victim has the flag");
    }
    struct Shared_ReactionInteraction packet = {.sourceObject = &s_players[KILLER].actor, .damage = 1};
    Playerai_ApplyDamagePacket(&s_players[victim].actor, NULL, (struct CDamageInfo_t *)&packet);
}

/** Checks that one team moved by some points and that no other word of the score and count rows moved. */
static void check_points(int team, s32 points, const char *what) {
    for (int i = 0; i < TEAMS; ++i) {
        Test_Check(g_gameSettings.counters.scores[i] == (i == team ? points : 0), what);
        Test_Check(g_gameSettings.counters.counts[i] == 0, "a kill leaves the counts of the teams alone");
    }
}

int main(void) {
    enum { none = ROLES_NONE, teams = ROLES_TEAM, tag = ROLES_FRAG_TAG, flag = ROLES_CAPTURE_THE_FLAG };

    land_kill(teams, VICTIM, 2, 3, 0);
    check_points(2, 1, "a kill of another team is a point for the team");
    Test_Check(s_players[KILLER].record->score == 1, "a kill of another team is a point for the player");

    land_kill(teams, VICTIM, 2, 2, 0);
    check_points(2, -1, "a kill of the own team costs the team a point");
    Test_Check(s_players[KILLER].record->score == -1, "a kill of the own team costs the player a point");

    Test_Check(s_hits == 2, "a hit of another warrior is told to the battle cries");
    land_kill(teams, KILLER, 4, 0, 0);
    check_points(4, -1, "a suicide costs the team a point");
    Test_Check(s_hits == 2, "a hit of oneself is not");
    land_kill(tag, KILLER, 4, 0, 0);
    check_points(4, 0, "a suicide in Frag Tag leaves the team score");
    land_kill(flag, KILLER, 4, 0, 0);
    check_points(4, 0, "a suicide in a flag match leaves the team score");

    land_kill(tag, VICTIM, 1, 0, 1);
    check_points(1, 0, "Frag Tag has no teams");
    Test_Check(s_players[KILLER].record->resultScore == 1 && s_players[KILLER].record->score == 1,
               "the tag and its frag count for the player");
    land_kill(flag, VICTIM, 1, 0, 1);
    check_points(1, 0, "a flag victim is no kill point for the team");
    Test_Check(s_players[KILLER].lastSquadVictim == &s_players[VICTIM], "the flag victim is remembered");

    land_kill(none, VICTIM, 2, 3, 0);
    check_points(2, 0, "a match without teams keeps no team score");
    Test_Check(s_players[KILLER].record->score == 1, "a match without teams scores the player");

    (void)printf("team_score: kills, suicides, tags and flags score in the settings record\n");
    return 0;
}
