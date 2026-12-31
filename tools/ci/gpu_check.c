/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Runs the native GPU runner (code/renderer/tests/test_gpu.c) and judges the frame it read back.
 *
 *   gpu_check TEST_GPU_BIN OUT_DIR
 *
 * The check-gpu build target calls it. It needs a display and a GPU. */
#include "host_checked.h"
#include "host_run.h"

#include <limits.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { PATH_ROOM = 4096, LOG_ROOM = 65536, SIDE_MIN = 32, SIDE_MAX = 16384 };

#define DONE_TEXT "renderer device test: two frames captured; shutdown complete"

/** A P6 frame read back from the device. */
typedef struct {
    unsigned char *pixels;
    size_t width, height;
} Frame;

static void path_of(char out[PATH_ROOM], const char *folder, const char *name) {
    Host_Require(Com_Format(out, PATH_ROOM, "%s/%s", folder, name), "a path fits");
}

/** Runs the runner under a 30 second limit, and checks that it ran to its end. */
static bool run_device(const char *binary, const char *out, const char *ppm) {
    char path[PATH_ROOM];
    path_of(path, out, "run.log");
    FILE *file = fopen(path, "w+");
    Host_Require(file != nullptr, "the run log opens");
    char *arguments[] = {(char *)"timeout", (char *)"30", (char *)binary, (char *)ppm, nullptr};
    const bool ran = Host_Run(arguments, file, file);
    Host_Require(fseek(file, 0, SEEK_SET) == 0, "the run log rewinds");
    static char said[LOG_ROOM];
    said[fread(said, 1, sizeof said - 1, file)] = '\0';
    Host_Require(!ferror(file) && fclose(file) == 0, "the run log reads");
    if (ran && strstr(said, DONE_TEXT) != nullptr)
        return true;
    Host_Require(fputs(said, stderr) >= 0, "the run log is shown");
    return false;
}

/** One decimal side of the frame, followed by the given byte. Zero when it is no such number. */
static size_t side(FILE *file, int end) {
    size_t value = 0;
    int byte = fgetc(file);
    while (byte >= '0' && byte <= '9' && value <= SIDE_MAX) {
        value = value * 10u + (size_t)(byte - '0');
        byte = fgetc(file);
    }
    return byte == end && value >= SIDE_MIN && value <= SIDE_MAX ? value : 0;
}

/** Reads a whole P6 frame with 8 bit samples, or says what is wrong with it. */
static const char *read_frame(const char *ppm, Frame *frame) {
    FILE *file = fopen(ppm, "rb");
    if (file == nullptr)
        return "the runner wrote no frame";
    const char *wrong = "invalid GPU readback header";
    char magic[3], depth[4];
    if (fread(magic, 1, sizeof magic, file) == sizeof magic && memcmp(magic, "P6\n", 3) == 0) {
        frame->width = side(file, ' ');
        frame->height = side(file, '\n');
        const bool sized = frame->width != 0 && frame->height != 0;
        if (sized && fread(depth, 1, sizeof depth, file) == sizeof depth &&
            memcmp(depth, "255\n", 4) == 0) {
            const size_t size = frame->width * frame->height * 3u;
            frame->pixels = malloc(size);
            Host_Require(frame->pixels != nullptr, "the frame fits in memory");
            wrong = fread(frame->pixels, 1, size, file) == size && fgetc(file) == EOF
                        ? nullptr
                        : "incomplete GPU readback";
        }
    }
    Host_Require(fclose(file) == 0, "the frame closes");
    return wrong;
}

static unsigned long pixel(const Frame *frame, size_t x, size_t y) {
    const unsigned char *at = frame->pixels + (y * frame->width + x) * 3u;
    return (unsigned long)at[0] << 16u | (unsigned long)at[1] << 8u | (unsigned long)at[2];
}

/** The clear colour stands in two corners, and each quadrant holds its own texel of the texture. */
static const char *judge(const Frame *frame) {
    const size_t w = frame->width, h = frame->height;
    if (pixel(frame, 0, 0) != 0)
        return "GPU readback clear at (0,0) incorrect";
    if (pixel(frame, w - 1, h - 1) != 0)
        return "GPU readback clear at bottom-right incorrect";
    const unsigned long seen[] = {pixel(frame, w / 4, h / 4), pixel(frame, 3 * w / 4, h / 4),
                                  pixel(frame, w / 4, 3 * h / 4),
                                  pixel(frame, 3 * w / 4, 3 * h / 4)};
    static const unsigned long texels[] = {0xff0000, 0x00ff00, 0x0000ff, 0xffff00};
    for (size_t i = 0; i < sizeof texels / sizeof *texels; i++) {
        bool found = false;
        for (size_t j = 0; j < sizeof seen / sizeof *seen; j++)
            found = found || seen[j] == texels[i];
        if (!found)
            return "GPU readback lacks the four nearest-sampled foreground texels";
    }
    return nullptr;
}

/** True when the folder is made now or stands already. */
static bool made_folder(const char *path) {
    struct stat found;
    if (mkdir(path, 0755) == 0)
        return true;
    return stat(path, &found) == 0 && S_ISDIR(found.st_mode);
}

int main(int argc, char **argv) {
    if (argc != 3) {
        (void)fputs("usage: gpu_check TEST_GPU_BIN OUT_DIR\n", stderr);
        return 2;
    }
    Host_Require(made_folder(argv[2]), "the output folder is made");
    char out[PATH_MAX];
    Host_Require(realpath(argv[2], out) != nullptr, "the output folder resolves");
    char path[PATH_ROOM], ppm[PATH_ROOM];
    path_of(path, out, "config");
    Host_Require(setenv("XDG_CONFIG_HOME", path, 1) == 0, "the config home is set");
    path_of(path, out, "data");
    Host_Require(setenv("XDG_DATA_HOME", path, 1) == 0 && setenv("SDL_AUDIODRIVER", "dummy", 1) == 0,
                 "the environment is set");
    path_of(ppm, out, "frame.ppm");
    /* A frame of an earlier run never passes for this one. */
    (void)unlink(ppm);
    if (!run_device(argv[1], out, ppm))
        return EXIT_FAILURE;
    Frame frame = {0};
    const char *wrong = read_frame(ppm, &frame);
    if (wrong == nullptr)
        wrong = judge(&frame);
    free(frame.pixels);
    if (wrong != nullptr) {
        Host_Require(fprintf(stderr, "%s\n", wrong) > 0, "a failure is reported");
        return EXIT_FAILURE;
    }
    Host_Require(printf("Renderer device regression passed: 2 frames, %zux%zu, "
                        "texture/depth/clear/readback\n",
                        frame.width, frame.height) > 0 &&
                     fflush(stdout) == 0,
                 "the result is reported");
    return EXIT_SUCCESS;
}
