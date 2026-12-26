/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A collected pickup stays gone for a while at every crowd size, so the player who took it cannot take it again at once
 * and cast its spell over and over. The spawner's real delay draw and delay wait of the game library run. */
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern void MovingAI_ChooseTriggerDelay(LevelActor *actor, struct Dest *motion);
extern void MovingAI_UpdateTriggerDelay(LevelActor *actor, struct Dest *motion);

enum { SPAWN_STATE = 1, AUTHORED_DELAY = 8 };

static AnimationTriggerResource resource;
static LevelActor spawner;

/** Arms the spawner of a collected pickup in a match of this many players and returns the wait it drew. */
static f32 arm(s32 players)
{
    memset(&spawner, 0, sizeof spawner);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    resource.trigger.delayMinimum = resource.trigger.delayMaximum = (f32)AUTHORED_DELAY;
    resource.trigger.enabled = 1;
    resource.trigger.animation = 1; /* One live pickup at most. */
    spawner.definition = &resource;
    spawner.behavior.actionDuration = 100;
    g_gameSettings.local = 1;
    g_gameSession.menu[0].m_ActiveList.count = players;
    MovingAI_ChooseTriggerDelay(&spawner, &spawner.behavior);
    return spawner.behavior.cueTimer;
}

/** The pickup stays gone on the frame it is collected and for the whole wait, then comes back. */
static void check_crowd(s32 players, f32 delay)
{
    Test_Check(fabsf(arm(players) - delay) < 0.001f, "the wait of this crowd size");
    MovingAI_UpdateTriggerDelay(&spawner, &spawner.behavior);
    Test_Check(spawner.behavior.state != SPAWN_STATE, "a collected pickup does not return on the same frame");
    spawner.behavior.stateTimer = delay - 0.5f;
    MovingAI_UpdateTriggerDelay(&spawner, &spawner.behavior);
    Test_Check(spawner.behavior.state != SPAWN_STATE, "nor before its wait is over");
    spawner.behavior.stateTimer = delay + 0.001f;
    MovingAI_UpdateTriggerDelay(&spawner, &spawner.behavior);
    Test_Check(spawner.behavior.state == SPAWN_STATE, "and returns after it");
}

int main(void)
{
    Com_RngReseed(1);
    check_crowd(2, 8.0f);
    check_crowd(3, 6.0f);
    check_crowd(4, 4.0f);
    check_crowd(5, 2.0f);
    check_crowd(6, 2.0f);
    check_crowd(16, 2.0f);
    g_gameSession.menu[0].m_ActiveList.count = 0;
    puts("pickup_respawn_delay: ok");
    return 0;
}
