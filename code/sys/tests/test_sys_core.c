/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The platform lifecycle of sys_core.c with no window: malformed configurations, large and odd window sizes, the tick
 * source at 984 Hz and 37 Hz, and the host allocator. */
#include "sys/sys_public.h"
#include "test_check.h"

#include <string.h>

static Sys_Config config_of(const char *id, const char *title, int width, int height) {
    const Sys_Config config = {
        .application_id = id, .window_title = title, .width = width, .height = height, .headless = true};
    return config;
}

static void refused(const Sys_Config config, const char *what) {
    Test_Check(!Sys_Init(&config), what);
}

static void malformed_configs_are_refused(void) {
    char long_id[129];
    memset(long_id, 'a', sizeof long_id - 1);
    long_id[sizeof long_id - 1] = '\0';
    char long_title[257];
    memset(long_title, 't', sizeof long_title - 1);
    long_title[sizeof long_title - 1] = '\0';
    Test_Check(!Sys_Init(NULL), "no config");
    refused(config_of(NULL, "t", 1, 1), "no application id");
    refused(config_of("", "t", 1, 1), "an empty application id");
    refused(config_of(".", "t", 1, 1), "a dot id");
    refused(config_of("..", "t", 1, 1), "a parent folder id");
    refused(config_of("a/b", "t", 1, 1), "a separator in the id");
    refused(config_of(long_id, "t", 1, 1), "an id of 128 bytes");
    refused(config_of("core-test", NULL, 1, 1), "no title");
    refused(config_of("core-test", "", 1, 1), "an empty title");
    refused(config_of("core-test", long_title, 1, 1), "a title of 256 bytes");
    refused(config_of("core-test", "t", 0, 1), "no width");
    refused(config_of("core-test", "t", 1, 0), "no height");
    refused(config_of("core-test", "t", 1, -1), "a negative height");
}

static void sizes_start_and_stop(void) {
    static const int sizes[][2] = {{0, 0}, {20000, 10984}, {1337, 777}, {419, 1999}};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        const Sys_Config config = config_of("core-test", "Core test", sizes[i][0], sizes[i][1]);
        Test_Check(Sys_Init(&config), "a headless start takes the automatic size and any positive one");
        Test_Check(!Sys_Init(&config), "a second start is refused");
        Sys_Shutdown();
        Sys_Shutdown();
    }
}

static void ticks_at(uint32_t rate) {
    const Sys_Config config = config_of("core-test", "Core test", 1337, 777);
    Test_Check(Sys_Init(&config), "platform starts");
    Test_Check(Sys_StartTicks(rate), "the rate is taken");
    Sys_Input input;
    Test_Check(Sys_WaitTick(&input) && !input.quit, "a tick wakes the waiter");
    Sys_Shutdown();
}

static void the_wall_clock_reads_milliseconds(void) {
    const int64_t year_2020 = 1577836800000, year_2200 = 7258118400000;
    int64_t now = -1;
    Test_Check(Sys_WallMilliseconds(&now) && now > year_2020 && now < year_2200, "the wall clock counts milliseconds since 1970");
    Test_Check(!Sys_WallMilliseconds(NULL), "a time needs a place to go");
}

int main(void) {
    malformed_configs_are_refused();
    the_wall_clock_reads_milliseconds();
    Test_Check(!Sys_StartTicks(984), "ticks need a started platform");
    sizes_start_and_stop();
    ticks_at(984);
    ticks_at(37);

    unsigned char *memory = Sys_Alloc(1337);
    Test_Check(memory != NULL && memory[0] == 0 && memory[1336] == 0, "the allocation is zeroed");
    Sys_Free(memory);
    Test_Check(Sys_Alloc(SIZE_MAX) == NULL, "an impossible allocation is refused");
    Sys_Free(NULL);
    return 0;
}
