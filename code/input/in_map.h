/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The MoTech input maps of the Input plugin, one for each seat and one they share, and the ids on them. How many seats there
 * are is a matter of this game alone, so no map holds more than one of them.
 */
#ifndef IN_MAP_H
#define IN_MAP_H

#include "in_actions.h"
#include "motech/input.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The maps of the plugin. */
typedef struct IN_Maps {
    MoTechInputMap *seat[IN_PLAYERS]; /* the actions and axes of one player */
    MoTechInputMap *shared;           /* the menu actions of the keyboard and the mouse, and the motion of the mouse */
} IN_Maps;

/** The ids the maps handed out. An action and an axis of a player have the same id on the map of every seat. */
typedef struct IN_MapIds {
    int action[IN_ACT_BUTTON_COUNT];
    int axis[IN_AXIS_KIND_COUNT];
    int menu[IN_MENU_COUNT]; /* on the shared map, as the two below */
    int mouse_x;
    int mouse_y;
} IN_MapIds;

/**
 * Creates every map and defines its actions and axes.
 * @param maps Receives the maps, none of them after a refusal.
 * @param ids Receives the ids.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a null argument, MOTECH_ERR_NOMEM, or the first negative status a map returned.
 */
int IN_MapsCreate(IN_Maps *maps, IN_MapIds *ids);

/**
 * Frees every map.
 * @param maps The maps, which are empty afterwards.
 */
void IN_MapsDestroy(IN_Maps *maps);

/**
 * Clears the edges and the motion of the frame before on every map.
 * @param maps The maps.
 */
void IN_MapsBeginFrame(const IN_Maps *maps);

/**
 * Feeds one event to every map. Each takes the sources bound on it.
 * @param maps The maps.
 * @param event The event.
 */
void IN_MapsHandle(const IN_Maps *maps, const MoTechInputEvent *event);

/**
 * Gives the maps of the plugin.
 * @return The maps, or nullptr before IN_Plugin built them.
 */
const IN_Maps *IN_PluginMaps(void);

/**
 * Gives the ids on the maps of the plugin.
 * @return The ids, or nullptr before IN_Plugin built the maps.
 */
const IN_MapIds *IN_Ids(void);

#ifdef __cplusplus
}
#endif

#endif
