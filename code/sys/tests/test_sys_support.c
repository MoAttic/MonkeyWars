/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The boot count and the support screen of the third boot (sys/sys_support.h): over one file in memory, that the screen opens on
 * boot 3 alone, that the count is stored before it does, that headless and TestBench runs neither count nor open, and that
 * a file that holds no count is refused and kept. A link goes to the shared opener once. */
#include "sys/sys_support.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "shimmy/runtime/url.h"
#include "test_check.h"

/* The one file of the fake disk. */
static struct {
    char text[32];
    size_t size;
    bool there;
    int writes, refuse_write;
} disk;

static bool is_count(const char *path) {
    static const char name[] = "/" SYS_BOOT_COUNT_FILE;
    const size_t length = strlen(path);
    return length >= sizeof name - 1 && strcmp(path + length - (sizeof name - 1), name) == 0;
}

static MoTechFsKind fake_kind(void *self, const char *path) {
    (void)self;
    if (!is_count(path))
        return MOTECH_FS_DIR;
    return disk.there ? MOTECH_FS_FILE : MOTECH_FS_MISSING;
}

static int fake_read(void *self, const char *path, size_t max, void **data, size_t *size) {
    (void)self;
    Test_Check(is_count(path) && disk.there, "only the count is read");
    if (disk.size > max)
        return MOTECH_ERR_FORMAT;
    char *copy = calloc(1, disk.size + 1);
    Test_Check(copy != nullptr, "memory");
    memcpy(copy, disk.text, disk.size);
    *data = copy;
    *size = disk.size;
    return MOTECH_OK;
}

static int fake_write(void *self, const char *path, const void *data, size_t size) {
    (void)self;
    Test_Check(is_count(path) && size < sizeof disk.text, "only the count is written");
    if (disk.refuse_write)
        return MOTECH_ERR_IO;
    memcpy(disk.text, data, size);
    disk.text[size] = '\0';
    disk.size = size;
    disk.there = true;
    ++disk.writes;
    return MOTECH_OK;
}

static int fake_mkdir(void *self, const char *path) {
    (void)self;
    (void)path;
    return MOTECH_OK;
}

static const MoTechFs k_fs = {.kind = fake_kind, .read = fake_read, .write = fake_write, .mkdir = fake_mkdir};

static void store(const char *text) {
    disk.size = strlen(text);
    memcpy(disk.text, text, disk.size + 1);
    disk.there = true;
    disk.writes = 0;
}

static int boot(MoTechSupportSplashRun run, MoTechSupportSplash *splash, bool *opened) {
    return Sys_SupportBoot(&k_fs, "/user/config", run, splash, opened);
}

static void opens_on_the_third_boot_alone(void) {
    static const char *const stored[] = {"1\n", "2\n", "3\n", "4\n", "5\n"};
    disk.there = false;
    for (int i = 0; i < 5; ++i) {
        MoTechSupportSplash splash = {0};
        bool opened = true;
        Test_Check(boot((MoTechSupportSplashRun){0}, &splash, &opened) == MOTECH_OK, "the boot counts");
        Test_Check(opened == (i == 2), "the third boot alone opens the screen");
        Test_Check(strcmp(disk.text, stored[i]) == 0, "the count is on disk, so a crash on the screen counts too");
        if (!opened)
            continue;
        Test_Check(strcmp(splash.heading, "I hope you're enjoying MonkeyWars!") == 0, "the heading names the port");
        Test_Check(strcmp(splash.link_label, "Support appreciated") == 0 &&
                       strcmp(splash.support_url, "https://itsmo.me/support") == 0,
                   "the support row");
        Test_Check(strcmp(splash.more_work_label, "Check out my other work") == 0 &&
                       strcmp(splash.more_work_url, "https://itsmo.me/attic") == 0,
                   "the row of the other work");
        Test_Check(splash.badge_asset == nullptr, "no badge");
        Test_Check(strcmp(splash.continue_label, "Continue") == 0 &&
                       strcmp(splash.footer, "This screen will not show again.") == 0,
                   "the way on and the last line");
    }
    store("4294967295\n");
    MoTechSupportSplash splash = {0};
    bool opened = true;
    Test_Check(boot((MoTechSupportSplashRun){0}, &splash, &opened) == MOTECH_OK && !opened &&
                   strcmp(disk.text, "4294967295\n") == 0,
               "a full count stays full");
}

static void driven_runs_stay_closed(void) {
    static const MoTechSupportSplashRun runs[] = {{.headless = true}, {.testbench = true}, {true, true}};
    for (size_t i = 0; i < sizeof runs / sizeof runs[0]; ++i) {
        store("2\n");
        MoTechSupportSplash splash = {0};
        bool opened = true;
        Test_Check(boot(runs[i], &splash, &opened) == MOTECH_OK && !opened, "a driven run stays closed");
        Test_Check(disk.writes == 0 && strcmp(disk.text, "2\n") == 0, "and is no boot of the player");
        Test_Check(boot((MoTechSupportSplashRun){0}, &splash, &opened) == MOTECH_OK && opened,
                   "so the player still gets the screen");
    }
    Test_Check(!unsetenv(SHIMMY_RUNTIME_TESTBENCH_ENV) && !Sys_SupportTestBench(), "a run of a player");
    Test_Check(!setenv(SHIMMY_RUNTIME_TESTBENCH_ENV, "1", 1) && Sys_SupportTestBench(), "a run TestBench drives");
    Test_Check(!unsetenv(SHIMMY_RUNTIME_TESTBENCH_ENV), "environment");
}

static void refusals_open_nothing(void) {
    static const char *const broken[] = {"", "2", "\n", "two\n", "-2\n", " 2\n", "2\n\n", "4294967296\n", "99999999999\n"};
    MoTechSupportSplash splash = {0};
    bool opened = true;
    for (size_t i = 0; i < sizeof broken / sizeof broken[0]; ++i) {
        store(broken[i]);
        opened = true;
        Test_Check(boot((MoTechSupportSplashRun){0}, &splash, &opened) == MOTECH_ERR_FORMAT && !opened,
                   "a file that holds no count is refused");
        Test_Check(disk.writes == 0 && strcmp(disk.text, broken[i]) == 0, "and stays as it was");
    }
    store("2\n");
    disk.refuse_write = 1;
    Test_Check(boot((MoTechSupportSplashRun){0}, &splash, &opened) == MOTECH_ERR_IO && !opened,
               "a count that is not stored opens nothing");
    disk.refuse_write = 0;
    Test_Check(Sys_SupportBoot(nullptr, "/user/config", (MoTechSupportSplashRun){0}, &splash, &opened) == MOTECH_ERR_INVALID &&
                   Sys_SupportBoot(&k_fs, nullptr, (MoTechSupportSplashRun){0}, &splash, &opened) == MOTECH_ERR_INVALID &&
                   Sys_SupportBoot(&k_fs, "/user/config", (MoTechSupportSplashRun){0}, nullptr, &opened) == MOTECH_ERR_INVALID &&
                   Sys_SupportBoot(&k_fs, "/user/config", (MoTechSupportSplashRun){0}, &splash, nullptr) == MOTECH_ERR_INVALID,
               "a missing argument is refused");
}

static const char *opened_url;
static int opens;

ShimmyOpenUrl __wrap_shimmy_runtime_open_url(const char *url);
ShimmyOpenUrl __wrap_shimmy_runtime_open_url(const char *url) {
    opened_url = url;
    ++opens;
    return SHIMMY_OPEN_URL_OPENED;
}

static void a_link_goes_to_the_shared_opener(void) {
    Sys_SupportOpenLink("https://itsmo.me/support");
    Test_Check(opens == 1 && strcmp(opened_url, "https://itsmo.me/support") == 0, "the link opens once");
}

int main(void) {
    opens_on_the_third_boot_alone();
    driven_runs_stay_closed();
    refusals_open_nothing();
    a_link_goes_to_the_shared_opener();
    return 0;
}
