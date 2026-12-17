/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_WEAPON_SELECT_H
#define N64C_WEAPON_SELECT_H

enum { N64C_WEAPON_TYPES = 22, N64C_WEAPON_NUMBER_KEYS = 10, N64C_WEAPON_PORTS = 4 };

/* cancel: the wheel closed without picking (Escape, or a click select let go without a click). Like pressed and
 * direct it is an edge, taken once. */
typedef struct {
    unsigned serial;
    int active, held, pressed, direct, cancel;
    float mouse_x, mouse_y, stick_x, stick_y;
} N64cWeaponInput;

/* The weapon wheel picks by the direction of the mouse or the stick. mouse_x and mouse_y are in wheel cursor units (a pixel
 * of relative mouse motion times the wheel cursor speed setting). The mouse offset is kept inside a circle of
 * N64C_WHEEL_MOUSE_RADIUS, and a pick is made once it is past N64C_WHEEL_MOUSE_DEAD of the centre. A stick picks once it is
 * pushed past N64C_WHEEL_STICK_DEAD of its full travel (stick_x and stick_y run -1 to 1). All three are tuned. */
#define N64C_WHEEL_MOUSE_RADIUS 96.0f
#define N64C_WHEEL_MOUSE_DEAD 10.0f
#define N64C_WHEEL_STICK_DEAD 0.3f

/* The simulation takes each input edge once. */
N64cWeaponInput n64c_weapon_input_take(int port);

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_CONTPAD_N64C_WEAPON_SELECT_H.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_CONTPAD_N64C_WEAPON_SELECT_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
