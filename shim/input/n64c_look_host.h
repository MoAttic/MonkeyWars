/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_LOOK_HOST_H
#define N64C_LOOK_HOST_H

#include "n64c_look.h"

/* The SDL window owner publishes levels and adds relative mouse displacement. */
int n64c_look_current_scheme(int player);
void n64c_modern_input_sample(int player, N64cStick move, N64cStick aim, N64cMouseLook mouse);
void n64c_look_clear(int player);

#endif
