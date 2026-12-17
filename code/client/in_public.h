/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef IN_PUBLIC_H
#define IN_PUBLIC_H
#include "sys/sys_public.h"
typedef enum { IN_FORWARD, IN_BACK, IN_LEFT, IN_RIGHT, IN_JUMP, IN_FIRE, IN_ACTIONS } In_Action;
typedef struct {
    Sys_Key bindings[IN_ACTIONS];
    bool held[SYS_PLAYERS][IN_ACTIONS];
    bool pressed[SYS_PLAYERS][IN_ACTIONS];
    float look_x, look_y;
} In_State;
void In_Init(In_State *state);
bool In_Bind(In_State *state, In_Action action, Sys_Key key);
void In_Update(In_State *state, const Sys_Input *input);
void In_EndTick(In_State *state);
#endif
