/* SPDX-License-Identifier: GPL-3.0-or-later */
/* HUD tiles, digits and icons keep the square pixels of the cartridge picture on a wide target. A tile authored W wide
 * and H high in reference units is drawn W * Hud_FitSquareWidth wide in reference units, so its target width over its
 * target height stays W over H. A 4:3 target and the contain frame of the boot screens have the factor 1. */
#include "COMMON/HUD_FIT.H"
#include "../test_check.h"
#include "../source_tree.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* The reference viewport of the game, g_hudReferenceViewportWidth by g_hudReferenceViewportHeight. */
#define REF_W 320
#define REF_H 240

typedef struct { uint32_t w, h; double factor; } Target;

static const Target targets[] = {{640, 480, 1.0}, {1920, 1080, 0.75}, {2560, 1080, 0.5625}};

static int near_f(double a, double b) { return fabs(a - b) < 1e-4; }

static int source_has(const char *path, const char *needle) {
    FILE *f = fopen(Test_SourcePath(path), "rb");
    static char buf[1U << 20U];
    size_t n;
    if (!f) return -1;
    n = fread(buf, 1, sizeof(buf) - 1, f);
    buf[n] = 0;
    Test_Check(fclose(f) == 0, "the file closes");
    return strstr(buf, needle) != NULL;
}

int main(void) {
    /* A health digit, an icon and a narrow digit, as width and height in reference units at scale one. */
    const float tiles[][2] = {{13.0f, 16.0f}, {24.0f, 24.0f}, {7.0f, 16.0f}};
    for (size_t i = 0; i < sizeof(targets) / sizeof(targets[0]); ++i) {
        const float sx = (float)targets[i].w / (float)REF_W;
        const float sy = (float)targets[i].h / (float)REF_H;
        const float square = Hud_FitSquareWidth(sx, sy);
        Test_Check(near_f(square, targets[i].factor), "the factor is 4:3 over the target aspect");
        for (size_t t = 0; t < sizeof(tiles) / sizeof(tiles[0]); ++t) {
            const float drawnW = tiles[t][0] * square * sx;
            const float drawnH = tiles[t][1] * sy;
            const float oldW = tiles[t][0] * sx;
            Test_Check(near_f(drawnW / drawnH, tiles[t][0] / tiles[t][1]), "a tile keeps its authored pixel aspect");
            Test_Check(near_f(oldW / drawnW, 1.0 / targets[i].factor), "the old mapping was wider by 1 over the factor");
        }
        /* A digit advance scaled by the same factor is square on the target, so a number keeps its spacing. */
        Test_Check(near_f(13.0 * square * sx, 13.0 * sy), "a digit advance is square on the target");
    }

    /* The contain frame of the boot screens gives the factor 1 on every target, so the frame stays unbroken. */
    for (size_t i = 0; i < sizeof(targets) / sizeof(targets[0]); ++i) {
        HudFitFrame frame;
        float sx, sy;
        Test_Check(Hud_FitContain(targets[i].w, targets[i].h, REF_W, REF_H, &frame), "the target has a frame");
        Hud_FitScale(&frame, REF_W, REF_H, &sx, &sy);
        Test_Check(near_f(Hud_FitSquareWidth(sx, sy), 1.0), "the factor inside the contain frame is one");
    }
    Test_Check(near_f(Hud_FitSquareWidth(0.0f, 5.0f), 1.0), "an unusable scale gives one");

    /* The call sites apply the factor to the width and to the advance. */
    Test_Check(source_has("code/game/src/ONSCRN/TEXT_DRAWTILEGRID.c", "Hud_TextAspectScale") == 1,
               "tile grids use the square width");
    Test_Check(source_has("code/game/src/ONSCRN/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.c",
                          "Hud_TextAspectScale") == 1, "flare sprites use the square width");
    Test_Check(source_has("code/game/src/ONSCRN/ONSCRN.c", "Hud_TextAspectScale") == 1,
               "sprite numbers advance by the square width");
    Test_Check(source_has("code/game/src/ONSCRN/HUD_DRAW.c", "Hud_FitSquareWidth") == 1,
               "the HUD takes its factor from the fit header");
    puts("hud_tile_aspect: tiles and digits keep square pixels on 4:3, 16:9 and 21:9");
    return 0;
}
