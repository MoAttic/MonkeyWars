/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NATIVE_CONT_H
#define NATIVE_CONT_H
#include <stdint.h>
#include "../../shim/n64c_os.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Controller source supplied by the port: a live device or a recorded input script. Fill *pad for the port. */
typedef void (*NativeInputFn)(int port, IN_PadState *pad, void *user);
void native_cont_set_input(NativeInputFn fn, void *user);
/* Live button levels committed by the game for a specific controller. */
void native_cont_consume_buttons(int port, uint16_t buttons);
/* Smooth proportional rumble level (0.0 to 1.0) for native builds, avoiding 60Hz binary PWM hammering. */
int native_cont_rumble_level(int channel, float level);
/* Live ports: which of the four ports hold a controller right now (a pad can come and go mid-run). Without it the
 * first native_tas_pads() ports are present, as in a scripted run. */
typedef int (*NativePortFn)(int port, void *user);
void native_cont_set_presence(NativePortFn fn, void *user);
#ifdef __cplusplus
}
#endif
#endif
