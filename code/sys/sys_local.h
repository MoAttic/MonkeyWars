/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_LOCAL_H
#define SYS_LOCAL_H
#include "sys_public.h"
#include <SDL3/SDL.h>

extern bool sys_headless;
extern SDL_Window *sys_window;
/* The video settings every backend reads (set in sys_core.c by Sys_SetBrightness, Sys_SetTextureFilter,
 * Sys_SetWorldSmooth, Sys_SetOledCare and Sys_SetCrt, whose rules are sys_video_policy.h). */
extern float sys_brightness;
extern Sys_TextureFilter sys_texture_filter;
extern bool sys_world_smooth;
extern Sys_OledCare sys_oled_care;
extern bool sys_crt;
bool Sys_VideoInit(const char *title, int width, int height, Sys_WindowMode mode);
void Sys_VideoShutdown(void);
/* Keeps the text of a failed step of the start for Sys_GetLastError. */
void Sys_KeepError(const char *message);
/* Forgets what Sys_GetLastError and Sys_GpuNeed hold of an earlier start. */
void Sys_ForgetStartFailure(void);
void Sys_InputShutdown(void);
/* Fault seam: a build with RW_IFACE_FAULTS asks by name whether to break that area, any other build answers false. */
#ifdef RW_IFACE_FAULTS
bool Sys_IfaceFault(const char *name);
#else
#define Sys_IfaceFault(name) false
#endif
bool Sys_PathsInit(const char *application_id);
void Sys_PathsShutdown(void);
#endif
