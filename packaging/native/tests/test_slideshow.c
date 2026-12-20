/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _XOPEN_SOURCE 700
#include "../../../tests/test_check.h"
#include "packaging/native/inst_slideshow.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void touch(const char *dir, const char *name) {
    char path[512];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "wb");
    Test_Check(f != NULL, "create a frame file");
    fputc(0, f);
    fclose(f);
}

static void erase(const char *dir, const char *name) {
    char path[512];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    remove(path);
}

/* A folder of count frames written in reverse order, with files the slideshow must skip next to
 * them. */
static void play(size_t count) {
    char dir[64];
    snprintf(dir, sizeof dir, "slideshow_test_XXXXXX");
    Test_Check(mkdtemp(dir) != NULL, "make a scratch folder");
    char name[16];
    for (size_t i = count; i-- > 0;) {
        snprintf(name, sizeof name, "%04zu.png", i);
        touch(dir, name);
    }
    touch(dir, ".hidden.png");
    touch(dir, "notes.txt");
    InstSlideshow show;
    Test_Check(!inst_slideshow_scan(dir, &show), "scan the folder");
    Test_Check(show.count == count, "every PNG is a frame and nothing else is");
    for (size_t i = 0; i < count; i++) {
        snprintf(name, sizeof name, "%04zu.png", i);
        Test_Check(!strcmp(show.name[i], name), "frames are in exact sorted order");
    }
    /* ten ticks for each frame: the slideshow shows each frame for the same ten ticks, in order */
    const uint32_t duration = (uint32_t)count * 10;
    size_t seen = 0, last = 0;
    for (uint32_t t = 0; t <= duration; t++) {
        size_t frame = inst_slideshow_frame(show.count, t, duration);
        Test_Check(frame < count, "the frame is inside the folder");
        Test_Check(frame == (t < duration ? t / 10 : count - 1),
                   "each frame holds an equal share of the duration");
        if (t == 0 || frame != last)
            seen++;
        Test_Check(frame >= last, "frames never go back");
        last = frame;
    }
    Test_Check(seen == count && last == count - 1,
               "all frames play and the last one ends the transition");
    inst_slideshow_free(&show);
    for (size_t i = 0; i < count; i++) {
        snprintf(name, sizeof name, "%04zu.png", i);
        erase(dir, name);
    }
    erase(dir, ".hidden.png");
    erase(dir, "notes.txt");
    Test_Check(!rmdir(dir), "remove the scratch folder");
}

int main(void) {
    play(12);
    play(24);
    play(60);
    play(120);
    Test_Check(inst_slideshow_frame(0, 5, 10) == 0 && inst_slideshow_frame(12, 5, 0) == 0,
               "no frames or no duration gives 0");
    InstSlideshow show;
    Test_Check(inst_slideshow_scan("slideshow_no_such_folder", &show) != 0,
               "a missing folder does not scan");
    puts("slideshow: ok");
    return 0;
}
