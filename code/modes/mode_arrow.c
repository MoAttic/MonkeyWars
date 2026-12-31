/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The arrow of Golden Arrow in the arena. See mode_arrow.h.
 */
#include "modes/mode_arrow.h"

#include <stdio.h>

#include "COMMON/LEVEL_TRACK.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/RESULTS.H"
#include "COMMON/SCENE_CALLS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "GAMEFLOW/SPAWN_MODEL_EFFECT.H"
#include "PORT/GAME_FAIL.H"

/** The start places the search takes, as many as the placement of a player. */
enum { ARROW_PLACES = 32 };

/** How near a player has to be, to the side and in height. A player is about 100 units wide. */
static constexpr float ARROW_REACH = 100.0f;
static constexpr float ARROW_HEIGHT = 150.0f;

static uint32_t s_state;     /* MoTechGameObjectState of the last frame */
static ModeArrowPlace s_at;  /* where it lies, or its carrier stands */
static s32 s_pictures;       /* the effect pool counts the picture here and takes it off when it reuses the slot */
static bool s_missing;       /* the arena has no picture for it, which the log says once */

/**
 * Finds the place nearest to the middle of all.
 * @param places The places.
 * @param count How many there are.
 * @return The index.
 */
uint32_t ModeArrow_Middle(const ModeArrowPlace *places, uint32_t count) {
    ModeArrowPlace middle = {0};
    for (uint32_t i = 0; i < count; i++) {
        middle.x += places[i].x / (float)count;
        middle.y += places[i].y / (float)count;
        middle.z += places[i].z / (float)count;
    }
    uint32_t best = 0;
    float nearest = 0.0f;
    for (uint32_t i = 0; i < count; i++) {
        const float x = places[i].x - middle.x, y = places[i].y - middle.y, z = places[i].z - middle.z;
        const float distance = x * x + y * y + z * z;
        if (i == 0 || distance < nearest) {
            best = i;
            nearest = distance;
        }
    }
    return best;
}

/** Forgets the arrow of the last match. The level that comes empties the effect pool, and the picture with it. */
void ModeArrow_Reset(void) {
    s_state = MOTECH_GAME_OBJECT_ABSENT;
    s_at = (ModeArrowPlace){0};
    s_pictures = 0;
    s_missing = false;
}

/**
 * Tells whether the arrow lies on the ground.
 * @return True at its place and where it was dropped.
 */
static bool lies(void) {
    return s_state == MOTECH_GAME_OBJECT_HOME || s_state == MOTECH_GAME_OBJECT_DROPPED;
}

/**
 * Tells whether a player stands at the arrow.
 * @param player The player.
 * @return True within reach of an arrow on the ground.
 */
bool ModeArrow_Reaches(const SharedPlayer *player) {
    const float x = player->actor.position0.x - s_at.x, z = player->actor.position0.z - s_at.z;
    const float y = player->actor.position0.y - s_at.y;
    const bool beside = x * x + z * z < ARROW_REACH * ARROW_REACH;
    const bool upright = y < ARROW_HEIGHT && y > -ARROW_HEIGHT;
    return lies() && beside && upright;
}

/** Takes the picture out of the arena. */
static void hide(void) {
    for (SceneEffect *effect = g_world.system11778.head; effect != nullptr && s_pictures > 0;) {
        SceneEffect *next = effect->next;
        if (effect->counter == &s_pictures) {
            RecycleGlobalEffectNode(effect);
        }
        effect = next;
    }
}

/** Puts the picture where the arrow lies, when it is not there. */
static void show(void) {
    if (s_pictures > 0 || s_missing) {
        return;
    }
    const CVector3 still = {0};
    const CVector3 at = {.x = s_at.x, .y = s_at.y, .z = s_at.z};
    if (Scene_FindModelIdIndex(&g_world, MODE_ARROW_MODEL) < 0) {
        s_missing = true;
        (void)fprintf(stderr, "game mode golden-arrow: the arena has no model %d, the arrow lies unseen\n",
                      (int)MODE_ARROW_MODEL);
        return;
    }
    (void)SpawnModelEffect(&g_world.system11778, &s_pictures, MODE_ARROW_MODEL, still, at, nullptr, 0.0f);
}

/**
 * Finds the place of the arrow: the start place nearest to the middle of the arena.
 * @param world The players, whose start places count.
 * @return The place.
 */
static ModeArrowPlace home(const CPlayerPool *world) {
    Shared_Placed found[ARROW_PLACES];
    ModeArrowPlace places[ARROW_PLACES];
    const SharedPlayer *player = world->m_ActiveList.head;
    const s32 count =
        player == nullptr ? 0 : Scene_FindPlacedObjectsByKey(&g_world, -1, player->currentItem, found, ARROW_PLACES);
    if (count <= 0) {
        G_Fatal("game mode golden-arrow: the arena has no start place");
    }
    for (s32 i = 0; i < count; i++) {
        places[i] = (ModeArrowPlace){found[i].pos.x, found[i].pos.y, found[i].pos.z};
    }
    return places[ModeArrow_Middle(places, (uint32_t)count)];
}

/**
 * Follows the match for one frame.
 * @param arrow The arrow in the match.
 * @param world The players.
 * @param carrier The player that carries it, or nullptr.
 */
void ModeArrow_Follow(const MoTechGameObject *arrow, const CPlayerPool *world, const SharedPlayer *carrier) {
    if (arrow->state != s_state) {
        hide();
        s_state = arrow->state;
        if (s_state == MOTECH_GAME_OBJECT_HOME) {
            s_at = home(world);
        }
    }
    if (carrier != nullptr) {
        s_at = (ModeArrowPlace){carrier->actor.position0.x, carrier->actor.position0.y, carrier->actor.position0.z};
    }
    if (lies()) {
        show();
    }
}
