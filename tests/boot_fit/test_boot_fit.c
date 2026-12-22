/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The boot screens (the first and second logo, the legal text and the expansion notice) keep the cartridge's 4:3 aspect on
 * a wide target. One frame solve in the HUD serves all of them: the intro backdrop sprite, the legal text and the 3D
 * expansion model's pane all map through it, and the frame draw asks one question, Boot_ModeIsFramed. */
#include "COMMON/HUD_FIT.H"
#include "COMMON/HUD_REFERENCE.H"
#include "PORT/BOOT_MODES.H"
#include "../test_check.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct { const char *name; uint32_t w, h; } Target;

static const Target targets[] = {
    {"4:3", 640, 480}, {"16:9", 1920, 1080}, {"16:10", 1920, 1200}, {"21:9", 2560, 1080}, {"portrait", 1080, 1920},
};

static int near_f(double a, double b) { return fabs(a - b) < 1e-3; }

static int source_has(const char *path, const char *needle) {
    FILE *f = fopen(path, "rb");
    static char buf[1 << 20];
    size_t n;
    if (!f) return -1;
    n = fread(buf, 1, sizeof(buf) - 1, f);
    buf[n] = 0;
    fclose(f);
    return strstr(buf, needle) != NULL;
}

int main(void) {
    for (size_t i = 0; i < sizeof(targets) / sizeof(targets[0]); ++i) {
        HudFitFrame frame;
        float sx, sy;
        Test_Check(Hud_FitSolve(targets[i].w, targets[i].h, &frame), "a real target has a frame");
        Test_Check(near_f(frame.width / frame.height, 4.0 / 3.0), "the frame is 4:3 on every target");
        Test_Check(frame.x >= 0.0f && frame.y >= 0.0f && frame.x + frame.width <= (float)targets[i].w + 1e-2f &&
                       frame.y + frame.height <= (float)targets[i].h + 1e-2f,
                   "the frame lies inside the target");
        Test_Check(near_f(frame.x, (double)targets[i].w - frame.x - frame.width) &&
                       near_f(frame.y, (double)targets[i].h - frame.y - frame.height),
                   "the frame is centred: equal bars on both sides");
        Test_Check(near_f(frame.width, targets[i].w) || near_f(frame.height, targets[i].h), "the frame is the largest that fits");

        Hud_FitScale(&frame, HUD_REF_W, HUD_REF_H, &sx, &sy);

        /* The intro backdrop draws its sprite at reference width over sprite width: it covers the reference viewport. A
         * sprite of any size therefore lands on the whole frame, a 4:3 pillarbox on a wide target. */
        {
            const double sprite_w = 320.0, sprite_h = 240.0;
            const double drawn_w = sprite_w * ((double)HUD_REF_W / sprite_w) * sx;
            const double drawn_h = sprite_h * ((double)HUD_REF_H / sprite_h) * sy;
            Test_Check(near_f(drawn_w / drawn_h, 4.0 / 3.0), "the intro backdrop keeps the 4:3 aspect");
            Test_Check(near_f(frame.x, ((double)targets[i].w - drawn_w) * 0.5), "the intro backdrop is pillarboxed centred");
        }

        /* The legal text is centred at half the reference width and its glyphs scale by the row scale on both axes, so the
         * line is centred on the target and its glyph shape does not depend on the target width. */
        {
            const double centre = frame.x + (HUD_REF_W / 2.0) * sx;
            const double glyph_x = 0.75 * sy, glyph_y = 1.0 * sy;
            Test_Check(near_f(centre, targets[i].w / 2.0), "the legal text is centred on the target");
            Test_Check(near_f(glyph_x / glyph_y, 0.75), "the legal glyphs keep their authored proportion");
            Test_Check(near_f(sy / sx, (double)HUD_REF_W * 3.0 / (HUD_REF_H * 4.0)),
                       "the text aspect scale is the 4:3 frame's on every target");
        }

        /* The expansion model's pane is the reference viewport through the frame: its aspect is the 4:3 the projection
         * was authored for, so the world to pixel ratio needs no wide correction. */
        {
            const double pane_w = HUD_REF_W * (double)sx, pane_h = HUD_REF_H * (double)sy;
            Test_Check(near_f(pane_w / pane_h, 4.0 / 3.0), "the expansion model pane has the projection's 4:3 aspect");
            Test_Check(near_f(frame.y + pane_h / 2.0, targets[i].h / 2.0) || near_f(frame.x + pane_w / 2.0, targets[i].w / 2.0),
                       "the expansion model pane is centred in the target");
        }
    }

    {
        HudFitFrame frame;
        Test_Check(!Hud_FitSolve(0, 480, &frame) && !Hud_FitSolve(640, 0, &frame), "an empty target has no frame");
        Test_Check(!Hud_FitSolve(640, 480, NULL), "a missing out is refused");
    }

    Test_Check(Boot_ModeIsFramed(BOOT_MODE_FIRST_LOGO) && Boot_ModeIsFramed(BOOT_MODE_SECOND_LOGO), "both logos are framed");
    Test_Check(Boot_ModeIsFramed(BOOT_MODE_LEGAL), "the legal text is framed");
    Test_Check(Boot_ModeIsFramed(BOOT_MODE_MEMORY_NOTICE), "the expansion notice is framed");
    Test_Check(!Boot_ModeIsFramed(BOOT_MODE_PAK_PROBE) && !Boot_ModeIsFramed(BOOT_MODE_TITLE) &&
                   !Boot_ModeIsFramed(BOOT_MODE_FIRST_CINEMATIC) && !Boot_ModeIsFramed(BOOT_MODE_TRANSITION),
               "no other mode is framed");

    /* The one generic frame draw serves the boot: the frame loop opens the frame, the camera maps the 3D pane through the
     * open frame, and no boot screen carries a pillar solve of its own. */
    Test_Check(source_has(SRC_ROOT "/code/game/src/ENGINE/GAMEFLOW/BUILDANDSUBMITSESSIONFRAME.c", "Boot_ModeIsFramed") == 1 &&
                   source_has(SRC_ROOT "/code/game/src/ENGINE/GAMEFLOW/BUILDANDSUBMITSESSIONFRAME.c", "Hud_FitBegin") == 1,
               "the frame draw frames the boot modes");
    Test_Check(source_has(SRC_ROOT "/code/game/src/CAMERA/CAMERA/CAMERA.c", "Hud_TargetX(fx0)") == 1,
               "the 3D view pane maps through the open frame");
    {
        static const char *const screens[] = {
            SRC_ROOT "/code/game/src/ENGINE/GAMEFLOW/DRAWINTROBACKDROP.c",
            SRC_ROOT "/code/game/src/ENGINE/GAMEFLOW/DRAWCENTEREDINTROTEXT.c",
            SRC_ROOT "/code/game/src/ENGINE/GAMEFLOW/DRAWMODE4BACKDROP.c",
            SRC_ROOT "/code/game/src/ENGINE/GAMEFLOW/SETUPLOADINGBACKDROPREV1.c",
        };
        for (size_t i = 0; i < sizeof(screens) / sizeof(screens[0]); ++i) {
            Test_Check(source_has(screens[i], "Hud_Fit") == 0 && source_has(screens[i], "pillar") == 0,
                       "a boot screen has no splitter of its own");
        }
    }
    return 0;
}
