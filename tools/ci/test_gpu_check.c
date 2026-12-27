/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The GPU readback check over a faked runner. The Host_Run linked here writes the log and the frame,
 * so no program runs and no device opens. Takes a work folder. */
#include "tool_test.h"

#define main gpu_check_main
#include "gpu_check.c"
#undef main

enum { SIDE = 32, BYTES = SIDE * SIDE * 3 };

/* What the faked runner does. */
static bool exits_well;
static const char *log_text;
static const char *header;
static size_t frame_bytes;
static unsigned char pixels[BYTES + 1];

static void paint(size_t x, size_t y, unsigned long colour) {
    unsigned char *at = pixels + (y * SIDE + x) * 3u;
    at[0] = (unsigned char)(colour >> 16u);
    at[1] = (unsigned char)(colour >> 8u);
    at[2] = (unsigned char)colour;
}

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    Test_Check(out == errors && strcmp(arguments[0], "timeout") == 0 &&
                   strcmp(arguments[1], "30") == 0 && strcmp(arguments[2], "runner") == 0 &&
                   strstr(arguments[3], "/out/frame.ppm") != nullptr && arguments[4] == nullptr,
               "the runner is started under a limit");
    Test_Check(strcmp(getenv("SDL_AUDIODRIVER"), "dummy") == 0 &&
                   strstr(getenv("XDG_CONFIG_HOME"), "/out/config") != nullptr &&
                   strstr(getenv("XDG_DATA_HOME"), "/out/data") != nullptr,
               "the runner has its own folders and no sound device");
    Test_Check(fputs(log_text, out) >= 0, "the log is written");
    if (header != nullptr) {
        FILE *file = fopen(arguments[3], "wb");
        Test_Check(file != nullptr && fputs(header, file) >= 0 &&
                       fwrite(pixels, 1, frame_bytes, file) == frame_bytes && fclose(file) == 0,
                   "the frame is written");
    }
    return exits_well;
}

static void reset(void) {
    exits_well = true;
    log_text = DONE_TEXT "\n";
    header = "P6\n32 32\n255\n";
    frame_bytes = BYTES;
    memset(pixels, 0, sizeof pixels);
    paint(8, 8, 0xffff00);
    paint(24, 8, 0x0000ff);
    paint(8, 24, 0x00ff00);
    paint(24, 24, 0xff0000);
}

static void refused(const char *reason) {
    char *argv[] = {(char *)"gpu_check", (char *)"runner", (char *)"out", nullptr};
    int status = 0;
    const char *said = tool_test_errors(gpu_check_main, 3, argv, "said", &status);
    Test_Check(status == EXIT_FAILURE && strstr(said, reason) != nullptr, reason);
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");

    char *pass[] = {(char *)"gpu_check", (char *)"runner", (char *)"out", nullptr};
    static char said[8192];
    int status = 0;
    reset();
    tool_test_capture(gpu_check_main, 3, pass, "said", stdout, said, sizeof said, &status);
    Test_Check(status == EXIT_SUCCESS && strstr(said, "passed: 2 frames, 32x32") != nullptr,
               "a good frame passes");

    header = nullptr;
    refused("the runner wrote no frame");

    reset();
    exits_well = false;
    refused(DONE_TEXT);
    reset();
    log_text = "renderer device test failed\n";
    refused("renderer device test failed");

    static const char *const headers[] = {"P5\n32 32\n255\n", "P6\n31 32\n255\n",
                                          "P6\n32 16385\n255\n", "P6\n32x32\n255\n",
                                          "P6\n32 32\n65535\n"};
    for (size_t i = 0; i < sizeof headers / sizeof *headers; i++) {
        reset();
        header = headers[i];
        refused("invalid GPU readback header");
    }
    reset();
    frame_bytes = BYTES - 1;
    refused("incomplete GPU readback");
    frame_bytes = BYTES + 1;
    refused("incomplete GPU readback");

    reset();
    paint(0, 0, 0x000001);
    refused("clear at (0,0)");
    reset();
    paint(31, 31, 0x010000);
    refused("clear at bottom-right");
    reset();
    paint(24, 24, 0x00ff00);
    refused("nearest-sampled foreground texels");

    char *usage[] = {(char *)"gpu_check", (char *)"runner", nullptr};
    const char *told = tool_test_errors(gpu_check_main, 2, usage, "said", &status);
    Test_Check(strstr(told, "usage") != nullptr && status == 2, "both arguments are needed");
    return 0;
}
