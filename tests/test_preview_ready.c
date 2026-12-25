/* SPDX-License-Identifier: GPL-3.0-or-later */
/* When the Trial Catalog's bust and arena bay are drawn and asked for (code/ui/preview_ready.h). */
#include "ui/preview_ready.h"
#include "test_check.h"
#include <limits.h>

int main(void)
{
    /* The page is built in state 1 and settles through 2 to 9: the bust draws on every frame from state 2, with no gap in
     * the states the cartridge used to skip (2 and 4 to 7). */
    Test_Check(!trial_preview_drawn(0) && !trial_preview_drawn(1), "no preview before the panels are built");
    int gaps = 0;
    for (int state = 2; state <= 9; ++state)
        gaps += !trial_preview_drawn(state);
    Test_Check(gaps == 0, "the bust and the arena bay draw in every state from 2 to 9");
    Test_Check(!trial_preview_drawn(10) && !trial_preview_drawn(-1), "no preview past the page's last state");

    /* The arena is asked for once, on the first frame the previews are drawn, whichever state the page is in then. */
    for (int first = 2; first <= 9; ++first) {
        int asked = 0;
        for (int frame = 0; frame < 40; ++frame)
            asked += trial_preview_arena_due(first, frame);
        Test_Check(asked == 1, "the arena is asked for exactly once from any first state");
        Test_Check(trial_preview_arena_due(first, 0), "the arena is asked for on the very first frame");
    }
    Test_Check(!trial_preview_arena_due(1, 0), "the arena waits for a drawn state");

    /* Hostile states and frame counts draw nothing and ask for nothing. */
    Test_Check(!trial_preview_drawn(INT_MIN) && !trial_preview_drawn(INT_MAX), "no preview for a state out of all range");
    Test_Check(!trial_preview_arena_due(INT_MIN, 0) && !trial_preview_arena_due(INT_MAX, 0), "nor an arena request");
    Test_Check(!trial_preview_arena_due(2, -1) && !trial_preview_arena_due(2, INT_MIN) && !trial_preview_arena_due(2, INT_MAX),
               "only the first frame asks for the arena");
    return 0;
}
