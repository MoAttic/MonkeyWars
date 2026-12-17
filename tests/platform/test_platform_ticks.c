/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/sys_public.h"
#include "../test_check.h"
int main(void) {
    Sys_Input input;
    Test_Check(!Sys_StartTicks(60) && !Sys_WaitTick(&input), "clock requires initialized platform");
    Sys_Config config = {.application_id = "platform-ticks-test",
                         .window_title = "Clock test",
                         .width = 320,
                         .height = 240,
                         .headless = true};
    for (int cycle = 0; cycle < 2; ++cycle) {
        Test_Check(Sys_Init(&config), "platform lifecycle");
        Test_Check(!Sys_StartTicks(0) && !Sys_StartTicks(1001), "explicit supported rate");
        Test_Check(Sys_StartTicks(1000) && !Sys_StartTicks(1000), "one signal source per lifetime");
        Test_Check(!Sys_WaitTick(NULL), "null output rejected before wait");
        Test_Check(Sys_WaitTick(&input) && !input.quit, "real signal wakes headless waiter");
        for (int i = 0; i < SYS_PLAYERS; ++i)
            Test_Check(!input.pads[i].connected, "headless signal does not invent devices");
        Sys_Shutdown();
        Test_Check(!Sys_WaitTick(&input), "shutdown closes signal source");
    }
    return 0;
}
