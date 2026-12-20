/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scenario runner in every program but the runner variant (runner.h): no option is read, no match is asked for,
 * and the game's status is the program's. The frame loop's rig is frame_rig_off.c or the debug flavour's frame_rig.c. */
#include "runner.h"
#include "../../../game/include/PORT/NATIVE_RUNNER.H"

int RageRunner_Boot(int *argc, char ***argv)
{
    (void)argc;
    (void)argv;
    return -1;
}
int RageRunner_Exit(int status) { return status; }

int NativeRunner_TakeMatch(int owner, NativeRunnerMatch *match)
{
    (void)owner;
    (void)match;
    return 0;
}
int NativeRunner_TakeCheats(void) { return 0; }
int NativeRunner_TakeRoundEnd(int kind)
{
    (void)kind;
    return 0;
}
void NativeRunner_NoteMatch(const NativeRunnerMatch *seated) { (void)seated; }
void NativeRunner_NoteWeapon(int seat, int pinned, int selected, const char *name)
{
    (void)name;
    (void)seat;
    (void)pinned;
    (void)selected;
}
void NativeRunner_NoteStageOpponent(int kind, int control_mode, int shield)
{
    (void)kind;
    (void)control_mode;
    (void)shield;
}
void NativeRunner_NoteCheats(int matched, int flags)
{
    (void)matched;
    (void)flags;
}
