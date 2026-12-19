/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The script player: one call per controller poll reads what the game shows (the screen owner, whether a match runs),
 * advances the scenario's steps and fills the four pads. Pure, so a unit test plays a script against a fake game. */
#ifndef RAGE_HARNESS_SCRIPT_H
#define RAGE_HARNESS_SCRIPT_H
#include "harness_catalog.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t buttons;
    int8_t x, y;
} HarnessPad;

typedef struct {
    int owner;  /* the screen registry owner, -1 for none */
    int match;  /* 1 while a match runs (gameplay or its pause menu) */
    int level;  /* the level id of the running match; read only while match is 1 */
    int screen_w, screen_h; /* the size of the game's screen, which its video mode sets; 0 while unknown */
    /* The match the game last said it seated (NativeHarness_NoteMatch), whoever asked for it. */
    int seated_known, seated_humans, seated_bots, seated_level, seated_kind;
    unsigned boss_kinds;    /* bit (kind - HARNESS_BOSS_KIND_FIRST) for each stage opponent kind 12 to 15 the match placed */
} HarnessView;

typedef enum { HARNESS_RUNNING, HARNESS_PASSED, HARNESS_FAILED } HarnessStatus;

enum { HARNESS_TRACE_MAX = 256, HARNESS_VISITED_MAX = 64 };

typedef struct {
    long poll;
    int owner, match;
    int step;
} HarnessTraceEntry;

typedef struct {
    const HarnessScenario *scenario;
    size_t step;
    long step_poll, poll;
    HarnessStatus status;
    int match_requested, cheats_requested; /* raised by a step, cleared by the taker */
    int round_end_requested;               /* NATIVE_HARNESS_END_*, cleared by the taker */
    int shot_requested;                    /* 1 while a shot step waits; shot_number names it. Cleared by the taker */
    int shot_number;
    int console_requested;                 /* 1 while a console step waits; console_text is the line. Cleared by the taker */
    const char *console_text;
    int marked_w, marked_h;                /* the screen size a SCREEN_MARK step remembered */
    int measuring;
    HarnessView last;
    char failure[512];
    HarnessTraceEntry trace[HARNESS_TRACE_MAX];
    size_t traced;
    int visited[HARNESS_VISITED_MAX];
    size_t visited_count;
} HarnessScript;

void harness_script_begin(HarnessScript *script, const HarnessScenario *scenario);
void harness_script_poll(HarnessScript *script, const HarnessView *view, HarnessPad pads[HARNESS_PADS]);
/* Active combat of one pad at a poll: run and turn on the stick, strafe on the C buttons, fire bursts on Z, jump on R,
 * switch weapons on A and B. Each pad has its own phase so the players spread out. Never presses START. */
void harness_combat_pad(int pad, long poll, HarnessPad *out);
/* 1 when the scenario ever showed this owner. */
int harness_script_visited(const HarnessScript *script, int owner);
/* Steps written as words, for a scenario authored or explored without a rebuild (--harness-steps). Each word is one step:
 *   owner=N  match=0|1  level=N  press=A+DD[@pads]  stick=X,Y:polls  idle=N  combat=N  measure=N  start  cheats  timeup  win
<<<<<<< HEAD
 *   mark  same  shot=N  seated   (a console line has spaces: scenarios in the catalog carry them as the note of a console step)
=======
 *   mark  same  shot=N  boss=K (K is a stage opponent kind 12 to 15)
>>>>>>> 78cc02f (test(harness): add automated trials boss battle scenarios and opponent checks)
 * Buttons: A B Z START DU DD DL DR L R CU CD CL CR. pads is a mask (1 pad 1, F all). An END step is appended. Answers
 * the step count, or -1 with the word's index in *bad. */
int harness_steps_parse(const char *text, HarnessStep *steps, int max, int *bad);

#ifdef __cplusplus
}
#endif
#endif
