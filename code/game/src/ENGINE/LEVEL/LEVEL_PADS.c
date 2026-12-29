/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The game side of the teleporters and springs of a pack arena: what they do to a fighter and how a bot uses them. */
#include "PORT/LEVEL_PADS.H"

#include <math.h>
#include <stdint.h>

#include "AI/NAV/BEHAVIOR_STATE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/PACK_AUDIO.H"
#include "RENDER/PLAYER_SPAWN_PLACEMENT.H"
#include "level/level_nav.h"
#include "level/level_root.h"
#include "level/level_things.h"

enum {
    TELEPORTER_SOUND = 560, /* the teleporter of the cartridge */
    STATE_AIRBORNE = 6,
    PHASE_FLIGHT = 7 /* linkTraversalPhase of a fighter that the first spring threw, and the next number for the next
                         one. Each step of the flight adds PHASE_STEP. The links of the cartridge use 0 to 6. */,
    PHASE_STEP = LEVEL_ROOT_PADS,
    MOST_RISE = 180 /* steps in which a flight makes up for what a ceiling took */
};

static constexpr float JUMP_RISE = 256.0f; /* the highest jump of a fighter */

extern CNavData g_navigationGraph;
extern s32 InstHdr_GetActorMotionState(void *levelActor);
extern s32 Player_SetPlayerState(SharedPlayer *player, void *body, s32 state);
extern s32 Portal_FindNearestPointIndex(CNavData *graph, void *point);
extern void Scaled_ClearNodeQueue(AiController *controller);
extern s32 Scaled_SetBehaviourState(AiController *controller, s32 state);

/**
 * Drops the route of a player's controller, which plans the next one from the point nearest to a place.
 * @param player The fighter.
 * @param place The place in game units.
 * @param phase The link phase that the controller goes on with.
 */
static void route_from(SharedPlayer *player, CVector3 place, s32 phase) {
    AiController *controller = player->aiController;

    Scaled_ClearNodeQueue(controller);
    controller->routeGoal = -1;
    controller->previousPortalLink = -1;
    controller->linkTraversalPhase = phase;
    controller->current = Portal_FindNearestPointIndex(&g_navigationGraph, &place);
    controller->previous = controller->current;
}

/**
 * Turns a place of level.json into game units.
 * @param metres The place, metres.
 * @return The place in game units.
 */
static CVector3 units(const float metres[3]) {
    return (CVector3){metres[0] * LEVEL_UNITS_PER_METRE, metres[1] * LEVEL_UNITS_PER_METRE,
                      metres[2] * LEVEL_UNITS_PER_METRE};
}

/**
 * Drops the goal of a bot that lies on the teleporter it just took, and a chase after something there. No bot ever stays there, so it
 * would go back for good.
 * @param controller The bot, which has its new place.
 * @param pad The teleporter.
 */
static void drop_goal_on(AiController *controller, const Pack_Teleporter *pad) {
    const float aim[3] = {controller->destination.x, controller->destination.y, controller->destination.z};

    if (controller->state == BEHAVIOR_OBJECT_CHASE && LevelThings_TeleporterAt(LevelThings_InPlay(), aim) == pad) {
        (void)Scaled_SetBehaviourState(controller, BEHAVIOR_ROAM);
        return;
    }
    if (controller->mode < 0 || controller->mode >= g_navigationGraph.m_nNavNodes) {
        return;
    }
    const NavigationPoint *point = navigationRecord(g_navigationGraph.points, controller->mode);
    const float at[3] = {point->position.x, point->position.y, point->position.z};
    if (LevelThings_TeleporterAt(LevelThings_InPlay(), at) != pad) {
        return;
    }
    if (controller->goal == controller->mode) {
        controller->goal = controller->current;
    }
    controller->mode = controller->current;
}

/**
 * Sends a fighter to the destination of a teleporter. The sound plays where it leaves.
 * @param player The fighter.
 * @param pad The teleporter.
 */
static void teleport(SharedPlayer *player, const Pack_Teleporter *pad) {
    CVector3 place = units(pad->destination);

    if (!G_PackLevelCue("portal", player->actor.position0, -1)) {
        (void)G_SoundAt(TELEPORTER_SOUND, player->actor.position0, -1);
    }
    Player_PlacePlayerAt(player, &place, pad->yaw);
    route_from(player, place, 0);
    drop_goal_on(player->aiController, pad);
}

/**
 * Ends the own run of a fighter, so that a flight alone decides where it lands.
 * @param player The fighter.
 */
static void stop_running(SharedPlayer *player) {
    player->movementSpeed = player->sideSpeed = 0.0f;
    player->forwardBoostSpeed = player->boostStrength = 0.0f;
}

/**
 * Tells how fast a fall gains speed.
 * @param player The fighter.
 * @return Game units a second each second, above zero.
 */
static float gravity_of(const SharedPlayer *player) {
    return -player->character[STATE_AIRBORNE].collisionInfo->GravityAcceleration;
}

/**
 * Throws a fighter.
 * @param level The pack level in play.
 * @param player The fighter.
 * @param pad The spring.
 */
static void spring(uint32_t level, SharedPlayer *player, const Pack_Spring *pad) {
    LevelActor *body = (LevelActor *)player;
    const float feet[3] = {body->position0.x, body->position0.y, body->position0.z};
    float speed[3];

    if (Player_SetPlayerState(player, body, STATE_AIRBORNE) == 0) {
        return;
    }
    LevelThings_Throw(pad, feet, gravity_of(player), speed);
    body->position1 = (CVector3){speed[0], speed[1], speed[2]};
    stop_running(player);
    route_from(player, units(pad->landing), PHASE_FLIGHT + (s32)LevelThings_SpringNumber(level, pad));
}

const Pack_Spring *G_LevelPadsCarrier(const AiController *controller) {
    const s32 number = controller->linkTraversalPhase - PHASE_FLIGHT;
    return number < 0 ? nullptr : LevelThings_Spring(LevelThings_InPlay(), (uint32_t)(number % PHASE_STEP));
}

/**
 * Carries a thrown fighter on after its step, until it is down.
 * @param player The fighter.
 * @return True while it flies.
 */
static bool carry(SharedPlayer *player) {
    LevelActor *body = (LevelActor *)player;
    const Pack_Spring *pad = G_LevelPadsCarrier(player->aiController);
    const bool down = body->position1.y <= 0.0f && InstHdr_GetActorMotionState(player) != 0;
    const float feet[3] = {body->position0.x, body->position0.y, body->position0.z};
    float speed[3] = {0.0f, body->position1.y, 0.0f};

    if (player->aiController->linkTraversalPhase < PHASE_FLIGHT) {
        return false;
    }
    if (pad == nullptr || down) {
        player->aiController->linkTraversalPhase = 0;
        return false;
    }
    const bool rises = (player->aiController->linkTraversalPhase - PHASE_FLIGHT) / PHASE_STEP < MOST_RISE;
    LevelThings_Steer(pad, feet, gravity_of(player), rises, speed);
    body->position1 = (CVector3){speed[0], speed[1], speed[2]};
    player->aiController->linkTraversalPhase += PHASE_STEP;
    stop_running(player);
    return true;
}

/**
 * Finds the teleporter that a fighter entered with its step. In the air a teleporter reaches a jump higher, so a hop on it
 * is no way out and back in, and a jump onto it is a way in. Who stands on a floor over it is not in it.
 * @param level The pack level in play.
 * @param player The fighter.
 * @param before Where the fighter stood before the step.
 * @return The teleporter, or null.
 */
static const Pack_Teleporter *entered(uint32_t level, SharedPlayer *player, const CVector3 *before) {
    const CVector3 *at = &player->actor.position0;
    const float from[3] = {before->x, before->y, before->z};
    const float feet[3] = {at->x, at->y, at->z};
    const bool stands = InstHdr_GetActorMotionState(player) != 0;
    const Pack_Teleporter *pad = LevelThings_TeleporterUnder(level, feet, stands ? 0.0f : JUMP_RISE);

    return pad == LevelThings_TeleporterUnder(level, from, JUMP_RISE) ? nullptr : pad;
}

/**
 * Lets the pads act on a living fighter after its step.
 * @param player The fighter.
 * @param before Where the fighter stood before the step.
 */
void G_LevelPadsTouch(SharedPlayer *player, const CVector3 *before) {
    const uint32_t level = LevelThings_InPlay();
    const CVector3 *at = &player->actor.position0;
    const float feet[3] = {at->x, at->y, at->z};

    if (level == 0 || player->health <= 0) {
        return;
    }
    if (carry(player)) {
        return;
    }
    const Pack_Teleporter *teleporter = entered(level, player, before);
    if (teleporter != nullptr) {
        teleport(player, teleporter);
        return;
    }
    const Pack_Spring *pad = LevelThings_SpringAt(level, feet);
    if (pad != nullptr && player->actor.position1.y <= 0.0f && InstHdr_GetActorMotionState(player) != 0) {
        spring(level, player, pad);
    }
}

/**
 * Keeps the hands of a bot still while a spring carries it.
 * @param controller The bot.
 * @return True while it flies, and the bot is steered.
 */
bool G_LevelPadsFlight(AiController *controller) {
    const LevelActor *body = (const LevelActor *)controller->player;

    if (G_LevelPadsCarrier(controller) == nullptr) {
        return false;
    }
    controller->routeComplete = 0;
    controller->holdMovement = 1;
    controller->airPitchNode = 0;
    controller->jumpLinkActive = 0;
    controller->kindFourLinkActive = 0;
    /* A little ahead the way it flies, or the way it looks when it flies straight up. */
    controller->destination = body->position0;
    if (body->position1.x != 0.0f || body->position1.z != 0.0f) {
        controller->destination.x += body->position1.x;
        controller->destination.z += body->position1.z;
    } else {
        controller->destination.x -= LEVEL_UNITS_PER_METRE * sinf(body->yaw);
        controller->destination.z -= LEVEL_UNITS_PER_METRE * cosf(body->yaw);
    }
    return true;
}

/**
 * Finds a point from which a bot steps onto a pad and that is in no teleporter.
 * @param level The pack level in play.
 * @param pad The point of the pad.
 * @return The point found, or the pad when there is none.
 */
static s32 way_off(uint32_t level, s32 pad) {
    for (s32 i = 0; i < g_navigationGraph.m_nNavLinks; i++) {
        const NavigationPortal *link = navigationRecord(g_navigationGraph.m_pusNavLinks, i);
        if (link->kind != LEVEL_LINK_STEP || link->second != pad) {
            continue;
        }
        const NavigationPoint *point = navigationRecord(g_navigationGraph.points, link->first);
        const float at[3] = {point->position.x, point->position.y, point->position.z};
        if (LevelThings_TeleporterAt(level, at) == nullptr) {
            return link->first;
        }
    }
    return pad;
}

/**
 * Leads a bot whose next link starts at a pad onto that pad, and first off a teleporter that it stands in already.
 * @param controller The bot.
 * @param link The link it takes.
 * @return True when the bot is steered, false when the link is no pad link or is behind it.
 */
bool G_LevelPadsApproach(AiController *controller, const NavigationPortal *link) {
    const uint32_t level = LevelThings_InPlay();
    const SharedPlayer *player = controller->player;
    const float feet[3] = {player->actor.position0.x, player->actor.position0.y, player->actor.position0.z};
    s32 target = link->first;

    const bool from_pad = link->kind == LEVEL_LINK_TELEPORTER || link->kind == LEVEL_LINK_SPRING;
    const bool ahead = controller->current != controller->queue[0];

    if (level == 0 || !from_pad || !ahead) {
        return false;
    }
    if (link->kind == LEVEL_LINK_TELEPORTER && LevelThings_TeleporterAt(level, feet) != nullptr) {
        target = way_off(level, target);
    }
    const NavigationPoint *point = navigationRecord(g_navigationGraph.points, target);
    controller->linkTraversalPhase = 0;
    controller->destination = point->position;
    return true;
}
