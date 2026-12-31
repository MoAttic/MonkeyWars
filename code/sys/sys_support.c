/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The boot count and the support screen of the third boot. See sys_support.h.
 */
#include "sys_support.h"

#include <SDL3/SDL.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
#include "shimmy/runtime/url.h"

/* The most bytes of the file: ten digits and a line end. */
enum { COUNT_BYTES_MAX = 11, COUNT_PATH_MAX = 4096 };

static const MoTechSupportSplashConfig k_config = {
    .game_name = "MonkeyWars",
    .support_url = "https://itsmo.me/support",
    .link_label = "Support appreciated",
    .badge_asset = nullptr,
    .more_work_label = "Check out my other work",
    .more_work_url = "https://itsmo.me/attic",
};

/**
 * Reads a count: decimal digits and one line end.
 * @param text The text of the file.
 * @param size Its bytes.
 * @param count Receives the count.
 * @return False for any other text and for a count that does not fit.
 */
static bool count_parse(const char *text, size_t size, uint32_t *count) {
    if (size < 2 || text[size - 1] != '\n') {
        return false;
    }
    uint64_t value = 0;
    for (size_t i = 0; i + 1 < size; ++i) {
        if (text[i] < '0' || text[i] > '9') {
            return false;
        }
        value = value * 10u + (uint64_t)(text[i] - '0');
    }
    if (value > UINT32_MAX) {
        return false;
    }
    *count = (uint32_t)value;
    return true;
}

/**
 * Reads the boots counted so far.
 * @param fs The files.
 * @param config_dir The config folder.
 * @param count Receives the count, 0 with no file.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a folder with too long a path, MOTECH_ERR_FORMAT for a file that holds no count, or
 *         the refusal of the read.
 */
static int count_read(const MoTechFs *fs, const char *config_dir, uint32_t *count) {
    char path[COUNT_PATH_MAX];
    if (snprintf(path, sizeof path, "%s/%s", config_dir, SYS_BOOT_COUNT_FILE) >= (int)sizeof path) {
        return MOTECH_ERR_INVALID;
    }
    *count = 0;
    if (fs->kind(fs->self, path) == MOTECH_FS_MISSING) {
        return MOTECH_OK;
    }
    void *text = nullptr;
    size_t size = 0;
    const int status = fs->read(fs->self, path, COUNT_BYTES_MAX, &text, &size);
    if (status != MOTECH_OK) {
        return status;
    }
    const bool read = count_parse(text, size, count);
    free(text);
    return read ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

int Sys_SupportBoot(const MoTechFs *fs, const char *config_dir, MoTechSupportSplashRun run, MoTechSupportSplash *out,
                    bool *opened) {
    const bool given = fs && config_dir;
    const bool answered = out && opened;
    if (!given || !answered) {
        return MOTECH_ERR_INVALID;
    }
    *opened = false;
    uint32_t boots = 0;
    int status = count_read(fs, config_dir, &boots);
    if (status != MOTECH_OK) {
        return status;
    }
    boots += boots < UINT32_MAX;
    if (!run.headless && !run.testbench) {
        char text[COUNT_BYTES_MAX + 1];
        Com_Text(text, sizeof text, "%" PRIu32 "\n", boots);
        status = motech_fs_write_file(fs, config_dir, SYS_BOOT_COUNT_FILE, text, strlen(text));
        if (status != MOTECH_OK) {
            return status;
        }
    }
    return motech_support_splash_open(&k_config, run, boots, out, opened);
}

bool Sys_SupportTestBench(void) {
    return getenv(SHIMMY_RUNTIME_TESTBENCH_ENV) != nullptr;
}

/**
 * Opens an address on the main thread, which the platforms ask for.
 * @param url The address.
 */
static void SDLCALL open_link(void *url) {
    const ShimmyOpenUrl answer = shimmy_runtime_open_url(url);
    if (answer == SHIMMY_OPEN_URL_REFUSED || answer == SHIMMY_OPEN_URL_FAILED) {
        (void)fprintf(stderr, "support: cannot open %s: %s\n", (const char *)url, SDL_GetError());
    }
}

void Sys_SupportOpenLink(const char *url) {
    if (!SDL_RunOnMainThread(open_link, (void *)(uintptr_t)url, false)) {
        (void)fprintf(stderr, "support: cannot reach the main thread for %s: %s\n", url, SDL_GetError());
    }
}
