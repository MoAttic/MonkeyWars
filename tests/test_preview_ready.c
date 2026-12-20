/* SPDX-License-Identifier: GPL-3.0-or-later */
/* When the Trial Catalog's bust and arena bay are drawn and asked for (code/ui/n64c_preview_ready.h). */
#include "ui/n64c_preview_ready.h"
#include "test_check.h"

int main(void)
{
    /* The page is built in state 1 and settles through 2 to 9: the bust draws on every frame from state 2, with no gap in
     * the states the cartridge used to skip (2 and 4 to 7). */
    Test_Check(!n64c_trial_preview_drawn(0) && !n64c_trial_preview_drawn(1), "no preview before the panels are built");
    int gaps = 0;
    for (int state = 2; state <= 9; ++state)
        gaps += !n64c_trial_preview_drawn(state);
    Test_Check(gaps == 0, "the bust and the arena bay draw in every state from 2 to 9");
    Test_Check(!n64c_trial_preview_drawn(10) && !n64c_trial_preview_drawn(-1), "no preview past the page's last state");

    /* The arena is asked for once, on the first frame the previews are drawn, whichever state the page is in then. */
    for (int first = 2; first <= 9; ++first) {
        int asked = 0;
        for (int frame = 0; frame < 40; ++frame)
            asked += n64c_trial_preview_arena_due(first, frame);
        Test_Check(asked == 1, "the arena is asked for exactly once from any first state");
        Test_Check(n64c_trial_preview_arena_due(first, 0), "the arena is asked for on the very first frame");
    }
    Test_Check(!n64c_trial_preview_arena_due(1, 0), "the arena waits for a drawn state");
    return 0;
}
