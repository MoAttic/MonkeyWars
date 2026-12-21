/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The ids of the actions and axes the Input plugin defines on its MoTech input map.
 */
#ifndef IN_MAP_H
#define IN_MAP_H

#include "in_actions.h"
#include "motech/input.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The ids the map handed out for every action and axis of the plugin. */
typedef struct IN_MapIds {
    int action[IN_PLAYERS][IN_ACT_BUTTON_COUNT];
    int menu[IN_MENU_COUNT];
    int wheel[IN_WHEEL_COUNT];
    int axis[IN_PLAYERS][IN_AXIS_KIND_COUNT];
    int mouse_x;
    int mouse_y;
} IN_MapIds;

/**
 * Defines every action and axis of the plugin on a map.
 * @param map The map to fill.
 * @param ids Receives the ids.
 * @return MOTECH_OK, or the first negative status the map returned.
 */
int IN_MapDefine(MoTechInputMap *map, IN_MapIds *ids);

/**
 * Returns the ids of the shared map.
 * @return The ids, or nullptr before IN_Plugin built the map.
 */
const IN_MapIds *IN_Ids(void);

#ifdef __cplusplus
}
#endif

#endif
