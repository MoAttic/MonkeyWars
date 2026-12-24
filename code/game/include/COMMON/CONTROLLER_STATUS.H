#ifndef COMMON_CONTROLLER_STATUS_H
#define COMMON_CONTROLLER_STATUS_H
#include "input/in_pad.h"

/* The status record of each controller port, as IN_PadStatusAll last filled it. The connection is in errno_ and the
 * Controller Pak or rumble motor is in status, so both always come from the same query. */
extern IN_ContStatus g_controllerQueryStatus[IN_PLAYERS];

#endif
