/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Player Stats screen slides its two side panels in by a step the screen builder stores as a 32 bit word. The
 * cartridge reads the low half of that word through a 16 bit view placed for a big endian host. On a little endian
 * host the same view read the high half, which is zero, and the panels never moved in. The Enhanced edition reads the
 * low half by meaning. The Original build keeps the cartridge view. */
#include <assert.h>
#include <stddef.h>
#include <string.h>

#include "include_asm.h"
#include "COMMON/SCREEN.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/LABEL.H"
#include "TYPES.H"

static union {
    SlotSelectionMenuBlock block;
    FrontendPanelTransitionView view;
    char bytes[528];
} screen;

int main(void) {
    memset(&screen, 0, sizeof screen);
    screen.block.round492 = 26;
    screen.block.round491 = 27;
    assert((char *)&screen.view.state - screen.bytes == (char *)&screen.block.menuPhase - screen.bytes);
    assert((char *)&screen.view.timer - screen.bytes == (char *)&screen.block.reservedWord - screen.bytes);
#if RAGE_NATIVE_SETTINGS
    assert(FRONTEND_PANEL_LEFT_STEP(&screen.block) == 26);
    assert(FRONTEND_PANEL_RIGHT_STEP(&screen.block) == 27);
    screen.block.round492 = 0x00050003;
    screen.block.round491 = 0x00070004;
    assert(FRONTEND_PANEL_LEFT_STEP(&screen.block) == 3);
    assert(FRONTEND_PANEL_RIGHT_STEP(&screen.block) == 4);
#else
    /* The cartridge views sit at +2 of the word. */
    assert((char *)&screen.view.leftStep == (char *)&screen.block.round492 + 2);
    assert((char *)&screen.view.rightStep == (char *)&screen.block.round491 + 2);
    assert(&FRONTEND_PANEL_LEFT_STEP(&screen.block) == &screen.view.leftStep);
#endif
    return 0;
}
