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
















void Nav_UpdateRoamingWithJumps(struct SharedPlayer *sharedPlayer) {
    LevelActor *actorContext = (LevelActor *)sharedPlayer;
    void *actor = ((SharedPlayer *)actorContext)->aiController;
#line 44
    void *player;
    s32 busy;
    s32 held;
    s32 state;

    if (((AiController *)(actor))->current == ((AiController *)(actor))->goal
        || !(((AiController *)(actor))->goal < g_navigationGraph.m_nNavNodes)) {
        Shared_PlayerSettingsRecord *data = ((SharedPlayer *)(((void *)(*(void **)actor))))->record;
#line 52
        if (data->controlMode && data->character == 12) {
            Nav_SelectFlaggedRoamingGoal(actor);
        } else {
            s32 global_count = g_navigationGraph.m_nNavNodes;
            s32 *table = (void *)&g_navigationGraph;
            s32 tries = 0;
            s32 candidate;
            if (global_count >= 2) {
                candidate = ((AiController *)(actor))->goal;
loop:
                if (tries < 10) {
                    candidate = Graphu64_NextRandom() % g_navigationGraph.m_nNavNodes;
                    if (navigation_point_flags((NavigationPoint *)(Portal_GetGraphPoint(table, candidate))) & 0x400) {
                        candidate = ((AiController *)(actor))->goal;
                    }
                    tries++;
                    if (candidate != ((AiController *)(actor))->goal) {
                        goto store_both;
                    }
                    goto loop;
                } else {
                    ((AiController *)(actor))->goal = candidate;
                    goto store_c;
                }
            } else {
                candidate = 1;
            }
store_both:
            ((AiController *)(actor))->goal = candidate;
store_c:
            ((AiController *)(actor))->mode = candidate;
        }
    }
    if (--((AiController *)(actor))->jumpTimer == 0) {
        player = ((void *)(*(void **)actor));
        state = ((SharedPlayer *)(player))->actionState != 15;
        busy = ((AiController *)(actor))->linkTraversalPhase != 0;
        held = (((SharedPlayer *)(player))->actor.motionState & 0x3000) != 0;
        if (state && !held && !busy) {
            ((SharedPlayer *)(player))->actionFlags |= 0x10;
        }
    }
    if (((AiController *)(actor))->jumpTimer < 0) {
        ((AiController *)(actor))->jumpTimer = (Graphu64_NextRandom() % 7 + 3) * 15;
    }
    Nav_RunBehaviorHandler(actor);
    Nav_SteerAlongRoute(actor);
    Nav_UpdatePlayerSteering(actor);
}



















void Nav_InitRoamingWithJumps(struct SharedPlayer *sharedPlayer)
{
    LevelActor *actorStorage = (LevelActor *)sharedPlayer;
    void *actor = ((SharedPlayer *)actorStorage)->aiController;
#line 124

    ((AiController *)(actor))->handlerIndex = 0;
    {
        Shared_PlayerSettingsRecord *data = ((SharedPlayer *)(((void *)(*(void **)actor))))->record;
#line 128
        if (data->controlMode && data->character == 12) {
            Nav_SelectFlaggedRoamingGoal(actor);
        } else {
            s32 global_count = g_navigationGraph.m_nNavNodes;
            s32 *table = (void *)&g_navigationGraph;
            s32 tries = 0;
            s32 candidate;
            if (global_count >= 2) {
                candidate = ((AiController *)(actor))->goal;
loop:
                if (tries < 10) {
                    candidate = Graphu64_NextRandom() % g_navigationGraph.m_nNavNodes;
                    if (navigation_point_flags((NavigationPoint *)(Portal_GetGraphPoint(table, candidate))) & 0x400) {
                        candidate = ((AiController *)(actor))->goal;
                    }
                    tries++;
                    if (candidate != ((AiController *)(actor))->goal) {
                        goto store_both;
                    }
                    goto loop;
                } else {
                    ((AiController *)(actor))->goal = candidate;
                    goto store_c;
                }
            } else {
                candidate = 1;
            }
store_both:
            ((AiController *)(actor))->goal = candidate;
store_c:
            ((AiController *)(actor))->mode = candidate;
        }
    }
    Scaled_ResetBehaviorState(actor);
    ((AiController *)(actor))->jumpTimer = -1;
}








void Nav_ChooseNewRoamingGoal(void *controller)
{
    s32 *table = (void *)&g_navigationGraph;
    s32 tries = 0;
    s32 candidate;
    if (g_navigationGraph.m_nNavNodes >= 2) {
        candidate = ((AiController *)(controller))->goal;
loop:
        if (tries < 10) {
            candidate = Graphu64_NextRandom() % g_navigationGraph.m_nNavNodes;
            if (navigation_point_flags((NavigationPoint *)(Portal_GetGraphPoint(table, candidate))) & 0x400) {
                candidate = ((AiController *)(controller))->goal;
            }
            tries++;
            if (candidate != ((AiController *)(controller))->goal) {
                goto store_both;
            }
            goto loop;
        } else {
            ((AiController *)(controller))->goal = candidate;
            goto store_c;
        }
    } else {
        candidate = 1;
    }
store_both:
    ((AiController *)(controller))->goal = candidate;
store_c:
    ((AiController *)(controller))->mode = candidate;
}

#if defined(VERSION_US)
char s_RoamSFXWAText[8] =
    "\000\033SFX_WA";
#endif
