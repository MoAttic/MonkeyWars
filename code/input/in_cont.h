/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef IN_CONT_H
#define IN_CONT_H
#include <stdint.h>
#include "../../shim/n64c_os.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Controller source supplied by the port: a live device or a recorded input script. Fill *pad for the port. */
typedef void (*IN_InputFn)(int port, IN_PadState *pad, void *user);
void IN_ContSetInput(IN_InputFn fn, void *user);
/* Live button levels committed by the game for a specific controller. */
void IN_ContConsumeButtons(int port, uint16_t buttons);
/* Smooth proportional rumble level (0.0 to 1.0) for native builds, avoiding 60Hz binary PWM hammering. */
int IN_ContRumbleLevel(int channel, float level);
/* Live ports: which of the four ports hold a controller right now (a pad can come and go mid-run). Without it the
 * first Dbg_TasPads() ports are present, as in a scripted run. */
typedef int (*IN_PortFn)(int port, void *user);
void IN_ContSetPresence(IN_PortFn fn, void *user);
#ifdef __cplusplus
}
#endif
#endif
