/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_DECOMP_SCHED_GLUE_H
#define N64C_DECOMP_SCHED_GLUE_H
#include "n64c_os.h"
#include <stdint.h>
/* Attach the game's per-retrace, per-task and pre-reset work to the n64c scheduler (sched_glue.c). */
void n64c_game_scheduler_attach(void);
/* E930, the game scheduler thread entry: serve the interrupt queue; the screen check is retrace work (n64c_game_retrace). */
void n64c_game_scheduler_main(void *arg);
/* The hooks themselves, exposed for the mocked tests. */
int n64c_game_pre_retrace(void);
void n64c_game_retrace(void);
/* The menu context and screen owner the options layer sees: synced at every retrace and every graphics task. */
void n64c_game_sync_menu_context(void);
/* The game menu that is up, N64C_MENU_MAIN or N64C_MENU_PAUSE (n64c_menu.h), 0 for neither. */
unsigned n64c_game_menu_context(void);
#if RAGE_NATIVE_SETTINGS
/* Whether a match is on: the session is in its gameplay mode or the pause menu is up. */
int n64c_game_match_running(void);
#endif
int n64c_game_task_ready(const OSScTask *task);
void n64c_game_task_event(OSSched *sc, OSScTask *task, N64cScTaskEvent event);
void n64c_game_prenmi(OSSched *sc);
void n64c_game_task_command(OSScTask *task);
#endif
