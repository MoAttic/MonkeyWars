/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One tap sends one menu input however many fixed ticks the render frame ran (code/sys/sys_menu_fire.h). A quick tap is
 * down false with the press edge true, and the edge stays true through every tick of the frame. The tick counts per
 * frame come from render rates against the 60 Hz tick: standard rates and odd ones such as 37 Hz and 984 Hz. */
#include "qcommon/com_format.h"
#include "sys/sys_menu_fire.h"
#include "test_check.h"

#include <math.h>
#include <stdio.h>

/**
 * Runs the ticks of one render frame for an action whose edge is set and counts the inputs sent.
 *
 * @param fired The latch of the action.
 * @param down Whether the action is held.
 * @param ticks Fixed ticks the frame runs.
 * @return The inputs sent.
 */
static unsigned frame_fires(bool *fired, bool down, unsigned ticks)
{
    unsigned sent = 0;
    for (unsigned i = 0; i < ticks; i++)
        sent += sys_menu_fire(fired, down, true) ? 1u : 0u;
    return sent;
}

/**
 * Runs the menu fire checks.
 *
 * @return 0 when every check holds.
 */
int main(void)
{
    const double render_rates[] = {1.0, 5.0, 20.0, 30.0, 37.0, 60.0, 120.0, 240.0, 984.0};
    for (size_t i = 0; i < sizeof render_rates / sizeof render_rates[0]; i++) {
        /* ticks a render of this rate runs against a 60 Hz tick, at least one */
        const unsigned ticks = (unsigned)ceil(60.0 / render_rates[i]);
        bool fired = false;
        char what[96];
        Com_Text(what, sizeof what, "a quick tap fires once over %u ticks of a %.0f Hz render", ticks, render_rates[i]);
        Test_Check(frame_fires(&fired, false, ticks) == 1, what);
        /* the next frame has no edge and no hold: the latch clears */
        Test_Check(!sys_menu_fire(&fired, false, false) && !fired, "an idle tick clears the latch");
        Com_Text(what, sizeof what, "a second tap fires again at %.0f Hz", render_rates[i]);
        Test_Check(frame_fires(&fired, false, ticks) == 1, what);
    }

    /* a held key fires once on its edge and holds until release */
    bool fired = false;
    Test_Check(sys_menu_fire(&fired, true, true), "a press fires");
    Test_Check(!sys_menu_fire(&fired, true, false) && !sys_menu_fire(&fired, true, false), "a hold does not repeat");
    Test_Check(!sys_menu_fire(&fired, false, false), "the release sends nothing");
    Test_Check(sys_menu_fire(&fired, true, true), "a press after the release fires");

    /* a tap with the key still down in a later frame, edge cleared, sends nothing */
    fired = false;
    Test_Check(frame_fires(&fired, true, 4) == 1, "a press that is down and edged fires once over four ticks");
    Test_Check(!sys_menu_fire(&fired, true, false), "the same press held through the next frame sends nothing");
    puts("menu_fire: ok");
    return 0;
}
