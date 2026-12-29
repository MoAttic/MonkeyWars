/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The shot that finishes a player scores for whoever fired it, a bot's shot is scaled by the bot's difficulty, and a bot
 * remembers who hit it. */
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "RENDER/SHARED_REACTIONINTERACTION.H"
#include "qcommon/com_rng.h"
#include "match_roles.h"
#include "test_check.h"

#include <string.h>

extern CNavData g_navigationGraph;

enum { VICTIM = 0, SHOOTER = 1, SEATS = 2, SHOT = 50, DAMAGE = 5120, EASY = 0, HARD = 2, ATTACKED = 500 };

static SharedPlayer players[SEATS];
static AiController brains[SEATS];
static Shared_PlayerSettingsRecord *const records = g_gameSettings.playerSettings;
static NavigationSearchNode nodes[SEATS];

/** Hits a player who is out of health with a bot's shot and returns the damage that arrived. */
static s32 finish(int difficulty)
{
    static Shared_Particle shot;
    struct Shared_ReactionInteraction packet;

    memset(players, 0, sizeof players);
    memset(brains, 0, sizeof brains);
    memset(nodes, 0, sizeof nodes);
    memset(&shot, 0, sizeof shot);
    memset(&packet, 0, sizeof packet);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Test_Roles(ROLES_NONE);
    memset(&g_world, 0, sizeof g_world);
    memset(&g_navigationGraph, 0, sizeof g_navigationGraph);
    for (int i = 0; i < SEATS; ++i) {
        SharedPlayer *player = &players[i];
        player->actor.kind = 1;
        player->actor.flags = 0x300000;
        player->actor.behavior.animation = player;
        player->computerControlled = 1;
        player->playerIndex = i;
        player->record = &records[i];
        player->aiController = &brains[i];
        brains[i].player = player;
        brains[i].current = i;
        nodes[i].key = i;
        nodes[i].next = i + 1 < SEATS ? &nodes[i + 1] : 0;
    }
    g_navigationGraph.nodes = nodes;
    g_gameSession.menu[0].m_Players = players;
    records[SHOOTER].team = (u8)difficulty;
    shot.inst.kind = 2;
    shot.inst.type = SHOT;
    shot.owner = &players[SHOOTER];
    packet.sourceObject = (void *)&shot;
    packet.damage = DAMAGE;
    Playerai_ApplyDamagePacket(&players[VICTIM].actor, &players[VICTIM].actor.behavior, (struct CDamageInfo_t *)&packet);
    return packet.damage;
}

int main(void)
{
    Com_RngReseed(7);
    const s32 full = finish(HARD);
    Test_Check(records[SHOOTER].score == 1, "the shooter scores the kill");
    Test_Check(records[VICTIM].score == 0 && records[VICTIM].total == 0, "the victim does not count as its own killer");
    Test_Check(players[VICTIM].lastKiller == &players[SHOOTER], "the victim knows its killer");
    Test_Check(brains[VICTIM].lastAttacker == &players[SHOOTER] && brains[VICTIM].attackedTimer == ATTACKED,
               "a bot remembers who hit it");
    Test_Check(full == DAMAGE, "the shot of the hardest bot keeps its damage");
    const s32 easy = finish(EASY);
    Test_Check(easy > 0 && easy < DAMAGE, "the shot of the easiest bot is weaker");
    puts("bot_kill_credit: ok");
    return 0;
}
