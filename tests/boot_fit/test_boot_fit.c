/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Every boot screen (the first and second logo, the legal text and the expansion notice) draws in the contain frame of
 * its own picture: the largest centred rectangle of the picture's intrinsic aspect that fits the target. No aspect is
 * forced. The logos take the size of their image, the text and the 3D expansion model take the reference viewport, and
 * the frame draw asks one question, Boot_ModeIsFramed. */
#include "COMMON/HUD_FIT.H"
#include "COMMON/HUD_REFERENCE.H"
#include "PORT/BOOT_MODES.H"
#include "../test_check.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct { const char *name; uint32_t w, h; } Target;
typedef struct { const char *name; uint32_t w, h; } Picture;

static const Target targets[] = {
    {"4:3", 640, 480}, {"16:9", 1920, 1080}, {"16:10", 1920, 1200}, {"21:9", 2560, 1080}, {"portrait", 1080, 1920},
};

/* A square, a 4:3, a 2:1 wide and a tall picture, and the reference viewport. */
static const Picture pictures[] = {
    {"square", 64, 64}, {"4:3", 320, 240}, {"wide", 256, 128}, {"tall", 100, 200}, {"reference", HUD_REF_W, HUD_REF_H},
};

static int near_f(double a, double b) { return fabs(a - b) < 1e-3; }

static int source_has(const char *path, const char *needle) {
    FILE *f = fopen(path, "rb");
    static char buf[1U << 20U];
    size_t n;
    if (!f) return -1;
    n = fread(buf, 1, sizeof(buf) - 1, f);
    buf[n] = 0;
    fclose(f);
    return strstr(buf, needle) != NULL;
}

/* The pane of a 3D view that spans the whole reference viewport of an open frame, in target pixels. */
static void pane_of(const HudFitFrame *frame, float *w, float *h) {
    float sx, sy;
    Hud_FitScale(frame, HUD_REF_W, HUD_REF_H, &sx, &sy);
    *w = HUD_REF_W * sx;
    *h = HUD_REF_H * sy;
}

int main(void) {
    for (size_t i = 0; i < sizeof(targets) / sizeof(targets[0]); ++i) {
        for (size_t p = 0; p < sizeof(pictures) / sizeof(pictures[0]); ++p) {
            HudFitFrame frame;
            const double aspect = (double)pictures[p].w / (double)pictures[p].h;
            Test_Check(Hud_FitContain(targets[i].w, targets[i].h, pictures[p].w, pictures[p].h, &frame),
                       "a real target and picture have a frame");
            Test_Check(near_f(frame.width / frame.height, aspect), "the frame keeps the picture's own aspect: no stretch");
            Test_Check(frame.x >= 0.0f && frame.y >= 0.0f && frame.x + frame.width <= (float)targets[i].w + 1e-2f &&
                           frame.y + frame.height <= (float)targets[i].h + 1e-2f,
                       "the frame lies inside the target");
            Test_Check(near_f(frame.x, (double)targets[i].w - frame.x - frame.width) &&
                           near_f(frame.y, (double)targets[i].h - frame.y - frame.height),
                       "the frame is centred: equal bars on both sides");
            Test_Check(near_f(frame.width, targets[i].w) || near_f(frame.height, targets[i].h),
                       "the frame is the largest that fits: it touches two opposite edges");
        }
    }

    /* The aspect is the picture's, not a constant: the frame of a 4:3 picture on a 4:3, a 16:9 and a 21:9 viewport. */
    {
        HudFitFrame f43, f169, f219;
        Test_Check(Hud_FitContain(640, 480, 320, 240, &f43) && near_f(f43.x, 0) && near_f(f43.width, 640),
                   "a 4:3 picture fills a 4:3 viewport");
        Test_Check(Hud_FitContain(1920, 1080, 320, 240, &f169) && near_f(f169.height, 1080) && near_f(f169.width, 1440) &&
                       near_f(f169.x, 240), "a 4:3 picture is pillarboxed on 16:9");
        Test_Check(Hud_FitContain(2560, 1080, 320, 240, &f219) && near_f(f219.width, 1440) && near_f(f219.x, 560),
                   "a 4:3 picture is pillarboxed on 21:9");
        Test_Check(Hud_FitContain(1920, 1080, 256, 128, &f169) && near_f(f169.height, 960) && near_f(f169.width, 1920) &&
                       near_f(f169.y, 60), "a 2:1 picture is letterboxed on 16:9");
        Test_Check(Hud_FitContain(1920, 1080, 1920, 1080, &f169) && near_f(f169.x, 0) && near_f(f169.y, 0) &&
                       near_f(f169.width, 1920), "a 16:9 picture fills a 16:9 viewport");
    }

    /* The 3D expansion model: its pane is the reference viewport through the frame, so the projection sees the same pane
     * aspect on 4:3, 16:9 and 21:9 and the world to pixel ratio needs no wide correction. */
    {
        double first = 0.0;
        for (size_t i = 0; i < 3; ++i) {
            static const Target wide[] = {{"4:3", 640, 480}, {"16:9", 1920, 1080}, {"21:9", 2560, 1080}};
            HudFitFrame frame;
            float pw, ph, sx, sy;
            Test_Check(Hud_FitContain(wide[i].w, wide[i].h, HUD_REF_W, HUD_REF_H, &frame), "the reference has a frame");
            pane_of(&frame, &pw, &ph);
            Hud_FitScale(&frame, HUD_REF_W, HUD_REF_H, &sx, &sy);
            Test_Check(near_f(pw / ph, (double)HUD_REF_W / HUD_REF_H), "the expansion pane has the reference aspect");
            Test_Check(near_f(Hud_FitSquareWidth(sx, sy), 1.0), "the pane has square scale on both axes");
            Test_Check(near_f(frame.x + pw / 2.0, wide[i].w / 2.0) && near_f(frame.y + ph / 2.0, wide[i].h / 2.0),
                       "the expansion pane is centred in the viewport");
            Test_Check(pw <= (float)wide[i].w + 1e-2f && ph <= (float)wide[i].h + 1e-2f, "the pane lies inside the viewport");
            if (i == 0) first = pw / ph;
            Test_Check(near_f(pw / ph, first), "the projection aspect does not depend on the viewport");
        }
    }

    {
        HudFitFrame frame;
        Test_Check(!Hud_FitContain(0, 480, 4, 3, &frame) && !Hud_FitContain(640, 0, 4, 3, &frame), "an empty target has no frame");
        Test_Check(!Hud_FitContain(640, 480, 0, 3, &frame) && !Hud_FitContain(640, 480, 4, 0, &frame),
                   "an empty picture has no frame");
        Test_Check(!Hud_FitContain(640, 480, 4, 3, NULL), "a missing out is refused");
    }

    Test_Check(Boot_ModeIsFramed(BOOT_MODE_FIRST_LOGO) && Boot_ModeIsFramed(BOOT_MODE_SECOND_LOGO), "both logos are framed");
    Test_Check(Boot_ModeIsFramed(BOOT_MODE_LEGAL), "the legal text is framed");
    Test_Check(Boot_ModeIsFramed(BOOT_MODE_MEMORY_NOTICE), "the expansion notice is framed");
    Test_Check(Boot_ModeIsFramed(BOOT_MODE_INTERMISSION), "the intermission picture is framed");
    Test_Check(!Boot_ModeIsFramed(BOOT_MODE_PAK_PROBE) && !Boot_ModeIsFramed(BOOT_MODE_TITLE) &&
                   !Boot_ModeIsFramed(BOOT_MODE_FIRST_CINEMATIC) && !Boot_ModeIsFramed(BOOT_MODE_TRANSITION) &&
                   !Boot_ModeIsFramed(BOOT_MODE_PORT_NOTICE),
               "no other mode is framed");
    Test_Check(Boot_ModeImage(BOOT_MODE_FIRST_LOGO) == BOOT_IMAGE_FIRST_LOGO &&
                   Boot_ModeImage(BOOT_MODE_SECOND_LOGO) == BOOT_IMAGE_SECOND_LOGO,
               "each logo names its own image");
    Test_Check(Boot_ModeImage(BOOT_MODE_LEGAL) == BOOT_IMAGE_NONE && Boot_ModeImage(BOOT_MODE_MEMORY_NOTICE) == BOOT_IMAGE_NONE,
               "the text and the 3D model take the reference viewport");

    Test_Check(Boot_ModeAfter(BOOT_MODE_PAK_PROBE, 0) == BOOT_MODE_PORT_NOTICE &&
                   Boot_ModeAfter(BOOT_MODE_PORT_NOTICE, 0) == BOOT_MODE_FIRST_LOGO &&
                   Boot_ModeAfter(BOOT_MODE_PORT_NOTICE, 1) == BOOT_MODE_FIRST_LOGO && Boot_ModeIsIntro(BOOT_MODE_PORT_NOTICE),
               "the port notice stands right before the first logo");

    /* The one generic frame draw serves the boot: it sizes the frame from the picture, the camera maps the 3D pane
     * through the open frame, and no boot screen or constant carries a forced box of its own. */
    Test_Check(source_has(SRC_ROOT "/code/game/src/ENGINE/GAMEFLOW/BUILDANDSUBMITSESSIONFRAME.c", "Boot_ModeIsFramed") == 1 &&
                   source_has(SRC_ROOT "/code/game/src/ENGINE/GAMEFLOW/BUILDANDSUBMITSESSIONFRAME.c", "Boot_ModeImage") == 1 &&
                   source_has(SRC_ROOT "/code/game/src/ENGINE/GAMEFLOW/BUILDANDSUBMITSESSIONFRAME.c", "OnScreen_GetImageDimensions") == 1,
               "the frame draw sizes the frame from the boot picture");
    /* The fade into the first screen is not baked into the built frame, which would step it at the build rate: the build
     * reports its alpha and the render draws the veil at the render rate over the whole target. */
    Test_Check(source_has(SRC_ROOT "/code/game/src/ENGINE/GAMEFLOW/BUILDANDSUBMITSESSIONFRAME.c", "UI_FadeBuilt") == 1 &&
                   source_has(SRC_ROOT "/code/game/src/ENGINE/GAMEFLOW/BUILDANDSUBMITSESSIONFRAME.c", "DrawColorRectangle") == 0,
               "the session fade veil is not drawn into the built frame");
    Test_Check(source_has(SRC_ROOT "/code/sys/sys_game_entry.c", "UI_FadePhaseSet(phase)") == 1 &&
                   source_has(SRC_ROOT "/code/ui/ui_boot.c", "UI_FadeEmit") == 1,
               "the render sets the veil phase and draws the veil");
    Test_Check(source_has(SRC_ROOT "/code/game/src/CAMERA/CAMERA/CAMERA.c", "Hud_TargetX(clamped.left)") == 1,
               "the 3D view pane maps through the open frame");
    Test_Check(source_has(SRC_ROOT "/code/game/include/COMMON/HUD_FIT.H", "HUD_FIT_ASPECT") == 0 &&
                   source_has(SRC_ROOT "/code/game/include/COMMON/HUD_FIT.H", "Hud_FitSolve") == 0,
               "no forced 4:3 box is left in the fit header");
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
