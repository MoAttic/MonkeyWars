#include "COMMON/NAVIGATION_GRAPH.H"
#include "include_asm.h"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "AI/SOURCE.H"
#include "TYPES.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/SELF.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "AI/NAV/CROWD.H"
#include "AI/NAV/ROAM.H"

/* Runs a computer player's think step: when it has reached its goal node or the goal at 0x22C is past
   the node count g_navigationGraph.m_nNavNodes, it picks a new goal as Nav_InitRoamingWithJumps does (Nav_SelectFlaggedRoamingGoal for a player
   flagged at 0x94 in mode 12, otherwise up to ten random nodes of g_navigationGraph not flagged 0x400); then
   it counts down the jump timer at 0x320 and on expiry makes its player jump (bit 0x10 at 0x6B0)
   unless the player is in state 0xF, holds input bits 0x3000 or the bot is busy at 0x314, rerolls an
   expired timer to 15 times 3 to 9 frames, and runs Nav_RunBehaviorHandler, Nav_SteerAlongRoute and Nav_UpdatePlayerSteering. */

extern CNavData g_navigationGraph; /* the navigation graph header (NAVIGATION_GRAPH.H) */


extern void *Portal_GetGraphPoint(void *, s32);
extern void Nav_RunBehaviorHandler(void *);
extern void Nav_SteerAlongRoute(void *);
extern void Nav_UpdatePlayerSteering(void *);

/* Draws a random node other than the goal that is not flagged 0x400, after up to ten draws; a level with fewer than two
 * nodes gives node 0. */
static s32 navigationDrawGoal(const AiController *controller) {
    s32 candidate = 0;
    s32 tries;

    if (g_navigationGraph.m_nNavNodes >= 2) {
        candidate = controller->goal;
        for (tries = 0; tries < 10 && candidate == controller->goal; tries++) {
            candidate = Graphu64_NextRandom() % g_navigationGraph.m_nNavNodes;
            if (((u32)navigation_point_flags((NavigationPoint *)Portal_GetGraphPoint(&g_navigationGraph, candidate)) &
                 0x400U) != 0U) {
                candidate = controller->goal;
            }
        }
    }
    return candidate;
}

/* Sets the goal and the mode to a random node. In a crowd it is the one with the most room of a few. */
static void navigationPickRandomGoal(AiController *controller) {
    enum { MORE_DRAWS = 3 };
    s32 goal = navigationDrawGoal(controller);

    if (Nav_IsCrowd() && g_navigationGraph.m_nNavNodes >= 2) {
        f32 room = Nav_CrowdRoomAt(controller, goal);
        for (s32 i = 0; i < MORE_DRAWS; i++) {
            const s32 other = navigationDrawGoal(controller);
            const f32 otherRoom = Nav_CrowdRoomAt(controller, other);
            if (otherRoom > room) {
                goal = other;
                room = otherRoom;
            }
        }
    }
    controller->goal = goal;
    controller->mode = goal;
}

/* A player flagged at 0x94 in mode 12 roams over the flagged nodes, any other over the whole level. */
static void navigationPickRoamingGoal(AiController *controller) {
    Shared_PlayerSettingsRecord *data = ((SharedPlayer *)(controller->player))->record;

    if (data->controlMode && data->character == 12) {
        Nav_SelectFlaggedRoamingGoal(controller);
    } else {
        navigationPickRandomGoal(controller);
    }
}

void Nav_UpdateRoamingWithJumps(struct SharedPlayer *sharedPlayer) {
    AiController *actor = sharedPlayer->aiController;
    SharedPlayer *player;
    s32 busy;
    s32 held;
    s32 state;

    if (actor->current == actor->goal || !(actor->goal < g_navigationGraph.m_nNavNodes)) {
        navigationPickRoamingGoal(actor);
    }
    if (--actor->jumpTimer == 0) {
        player = (SharedPlayer *)(actor->player);
        state = player->actionState != 15;
        busy = actor->linkTraversalPhase != 0;
        held = ((u32)player->actor.motionState & 0x3000U) != 0U;
        if (state && !held && !busy) {
            player->actionFlags = (s32)((u32)player->actionFlags | 0x10U);
        }
    }
    if (actor->jumpTimer < 0) {
        actor->jumpTimer = (Graphu64_NextRandom() % 7 + 3) * 15;
    }
    Nav_RunBehaviorHandler(actor);
    Nav_SteerAlongRoute(actor);
    Nav_UpdatePlayerSteering(actor);
}

void Nav_InitRoamingWithJumps(struct SharedPlayer *sharedPlayer)
{
    AiController *actor = sharedPlayer->aiController;

    actor->handlerIndex = 0;
    navigationPickRoamingGoal(actor);
    Scaled_ResetBehaviorState(actor);
    actor->jumpTimer = -1;
}

void Nav_ChooseNewRoamingGoal(void *controller)
{
    navigationPickRandomGoal(controller);
}

#if defined(VERSION_US)
char s_RoamSFXWAText[8] =
    "\000\033SFX_WA";
#endif
