/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scenario harness in every program but the harness variant (harness.h): no option is read, no match is asked for,
 * and the game's status is the program's. The frame loop's rig is frame_rig_off.c or the debug flavour's frame_rig.c. */
#include "harness.h"
#include "../../../game/include/PORT/NATIVE_HARNESS.H"

int RageHarness_Boot(int *argc, char ***argv)
{
    (void)argc;
    (void)argv;
    return -1;
}
int RageHarness_Exit(int status) { return status; }

int NativeHarness_TakeMatch(int owner, NativeHarnessMatch *match)
{
    (void)owner;
    (void)match;
    return 0;
}
int NativeHarness_TakeCheats(void) { return 0; }
int NativeHarness_TakeRoundEnd(int kind)
{
    (void)kind;
    return 0;
}
void NativeHarness_NoteMatch(const NativeHarnessMatch *seated) { (void)seated; }
void NativeHarness_NoteWeapon(int seat, int pinned, int selected, const char *name)
{
    (void)name;
    (void)seat;
    (void)pinned;
    (void)selected;
}
void NativeHarness_NoteStageOpponent(int kind, int control_mode, int shield)
{
    (void)kind;
    (void)control_mode;
    (void)shield;
}
void NativeHarness_NoteCheats(int matched, int flags)
{
    (void)matched;
    (void)flags;
}
