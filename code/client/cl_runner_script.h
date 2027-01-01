/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The script player: one call per controller poll reads what the game shows (the screen owner, whether a match runs),
 * advances the scenario's steps and fills the pads. Pure, so a unit test plays a script against a fake game. */
#ifndef RAGE_RUNNER_SCRIPT_H
#define RAGE_RUNNER_SCRIPT_H
#include "cl_runner_catalog.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t buttons;
    int8_t x, y;
} RunnerPad;

typedef struct {
    int owner;  /* the screen registry owner, -1 for none */
    int match;  /* 1 while a match runs (gameplay or its pause menu) */
    int level;  /* the level id of the running match; read only while match is 1 */
    int screen_w, screen_h; /* the size of the game's screen, which its video mode sets; 0 while unknown */
    /* The match the game last said it seated (Runner_NoteMatch), whoever asked for it. */
    int seated_known, seated_humans, seated_bots, seated_level, seated_kind;
    unsigned boss_kinds;    /* bit (kind - RUNNER_BOSS_KIND_FIRST) for each stage opponent kind 12 to 15 the match placed */
    const RunnerArms *arms; /* what each seat's pinned weapon did in the running weapon check, RUNNER_SEATS of them, or NULL */
    int bots;               /* the bots the player settings seat; read only while match is 1 */
    int chickens;           /* the living chickens of the level, behind the menus too */
    int chickens_apart;     /* those of them with no other within a metre */
    int console_open;       /* 1 while the in game console takes the keyboard */
    int previews;           /* the previews the page on top has, 0 for none */
    int preview_shown;      /* 1 once the page shows the preview the last request asked for */
} RunnerView;

typedef enum { RUNNER_RUNNING, RUNNER_PASSED, RUNNER_FAILED } RunnerStatus;

/* The keys a console step wants typed now: the key that opens the console, or the line, Enter and the key that closes it. */
typedef enum { RUNNER_CONSOLE_IDLE, RUNNER_CONSOLE_TOGGLE, RUNNER_CONSOLE_LINE } RunnerConsoleKeys;

enum { RUNNER_TRACE_MAX = 256, RUNNER_VISITED_MAX = 64 };

typedef struct {
    long poll;
    int owner, match;
    int step;
} RunnerTraceEntry;

typedef struct {
    const RunnerScenario *scenario;
    size_t step;
    long long step_poll; /* a press lasts polls + arg, more than a 32 bit long holds */
    long poll;
    RunnerStatus status;
    int match_requested, cheats_requested; /* raised by a step, cleared by the taker */
    int round_end_requested;               /* RUNNER_END_*, cleared by the taker */
    int shot_requested;                    /* 1 plus the number of a still, cleared by the taker */
    RunnerConsoleKeys console_requested;   /* raised by a console step, cleared by the taker */
    const char *console_text;              /* the line of the console step */
    int console_line_asked;                /* the console step asked for its line and waits for the console to close */
    int marked_w, marked_h;                /* the screen size a SCREEN_MARK step remembered */
    int measuring;
    int window;                            /* the measure steps begun, so the one that runs has a number from 1 */
    int preview_requested, preview_place;  /* raised by a sweep with the preview it wants, cleared by the taker */
    int preview_next;                      /* the previews the sweep asked for */
    long preview_polls;                    /* the polls the cursor has rested on the last one */
    int arms_condition;                    /* RUNNER_ARMS_* of the running weapon check, RUNNER_ARMS_NONE for none */
    int arms_restart;                      /* raised to count a weapon check from here, cleared by the taker */
    int arms_repeats;                      /* times the running pass of a weapon check began again */
    RunnerView last;
    char failure[512];
    RunnerTraceEntry trace[RUNNER_TRACE_MAX];
    size_t traced;
    int visited[RUNNER_VISITED_MAX];
    size_t visited_count;
} RunnerScript;

void runner_script_begin(RunnerScript *script, const RunnerScenario *scenario);
void runner_script_poll(RunnerScript *script, const RunnerView *view, RunnerPad pads[RUNNER_PADS]);
/* Active combat of one pad at a poll: run and turn on the stick, strafe on the C buttons, fire bursts on Z, jump on R,
 * switch weapons on A and B. Each pad has its own phase so the players spread out. Never presses START. */
void runner_combat_pad(int pad, long poll, RunnerPad *out);
/* 1 when the scenario ever showed this owner. */
int runner_script_visited(const RunnerScript *script, int owner);
/* Steps written as words, for a scenario authored or explored without a rebuild (--runner-steps). Each word is one step:
 *   owner=N  match=0|1  level=N  press=A+DD[@pads]  stick=X,Y:polls  idle=N  combat=N  measure=N  start  cheats  timeup  win
 *   flick=N  show=N (a sweep of the previews of the page, at most N polls)
 *   shot=N (the picture on the screen becomes menu_N.ppm in cl_shotDir)
 *   mark  same  seated  bots=N  chickens=N  boss=K (K is a stage opponent kind 12 to 15; console lines carry spaces as the note of a console step)
 * Buttons: A B Z START DU DD DL DR L R CU CD CL CR. pads is a mask in hex (1 pad 1, F the first four, FF all). An END step is appended. Answers
 * the step count, or -1 with the word's index in *bad. */
int runner_steps_parse(const char *text, RunnerStep *steps, int max, int *bad);

#ifdef __cplusplus
}
#endif
#endif
