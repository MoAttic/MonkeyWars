/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_LOCAL_H
#define SYS_LOCAL_H
#include "sys_public.h"
#include <SDL3/SDL.h>

extern bool sys_headless;
extern SDL_Window *sys_window;
/* The video settings every backend reads (set in sys_core.c by Sys_SetBrightness, Sys_SetTextureFilter and
 * Sys_SetWorldSmooth, whose rules are sys_video_policy.h). */
extern float sys_brightness;
extern Sys_TextureFilter sys_texture_filter;
extern bool sys_world_smooth;
bool Sys_VideoInit(const char *title, int width, int height, Sys_WindowMode mode);
void Sys_VideoShutdown(void);
void Sys_InputShutdown(void);
/* Test seams for tests/iface (rw-iface). The tap sees every block the mixer hands the device, on the
 * audio thread. Sys_IfaceFault is compiled only into the fault build that proves each test can fail. */
typedef void (*Sys_AudioTap)(void *context, const float *stereo, size_t frames);
void Sys_AudioSetTap(Sys_AudioTap tap, void *context);
#ifdef RW_IFACE_FAULTS
bool Sys_IfaceFault(const char *name);
#else
#define Sys_IfaceFault(name) false
#endif
bool Sys_PathsInit(const char *application_id);
void Sys_PathsShutdown(void);
#endif
