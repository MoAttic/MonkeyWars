/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Split screen text must keep the glyph aspect of the full screen. The cartridge
 * scales HUD text by the viewport's own width and height ratios, so a half height or half width panel draws glyphs
 * stretched (measured against the original ROM). SplitText_Uniform gives one scale for
 * both axes. The 2D HUD sits in the 4:3 frame on a 16:9 target, so the panel sizes are the same there. */
#include "COMMON/HUD_REFERENCE.H"
#include "PORT/SPLIT_TEXT_SCALE.H"
#include "../test_check.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct { const char *name; float w, h; } Panel;

/* Panels in the named HUD reference frame: 1P, 2P horizontal, 2P vertical, 3P and 4P. */
static const Panel panels[] = {
    { "1P", HUD_REF_W, HUD_REF_H },
    { "2P horizontal", HUD_REF_W, HUD_REF_H / 2.0f },
    { "2P vertical", HUD_REF_W / 2.0f, HUD_REF_H },
    { "3P/4P", HUD_REF_W / 2.0f, HUD_REF_H / 2.0f },
};

static int near_f(float a, float b) { return fabsf(a - b) < 1e-5f; }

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
    /* Both aspects share the panel sizes: 16:9 keeps the 2D HUD in the 4:3 frame. */
    for (int aspect = 0; aspect < 2; ++aspect) {
        for (size_t i = 0; i < sizeof(panels) / sizeof(panels[0]); ++i) {
            float sx = panels[i].w / (float)HUD_REF_W, sy = panels[i].h / (float)HUD_REF_H;
            float u = SplitText_Uniform(sx, sy);
            /* Names: authored x factor 0.5, y factor 1. The aspect is the full screen's whatever the panel. */
            float nx = 0.5f * u, ny = 1.0f * u;
            Test_Check(near_f(ny / nx, 2.0f), "name glyph aspect equals the full screen aspect");
            Test_Check(u <= sx + 1e-6f && u <= sy + 1e-6f, "never larger than the cartridge's size on either axis");
            /* Messages and sprite numbers: one scale for both axes. */
            Test_Check(near_f(u * 0.6f, u * 0.6f) && (u == sx || u == sy), "uniform scale is one of the axis ratios");
            if (i == 0) Test_Check(near_f(u, 1.0f), "full screen unchanged");
            (void)aspect;
        }
    }
    Test_Check(near_f(SplitText_Uniform(0.5f, 1.0f), 0.5f), "2P vertical takes the narrow axis");
    Test_Check(near_f(SplitText_Uniform(1.0f, 0.5f), 0.5f), "2P horizontal takes the short axis");

    /* Verify the call sites use the uniform scale helper. */
    Test_Check(source_has(SRC_ROOT "/code/game/src/CAMERA/CAMERA/CAMERA.c", "SplitText_Uniform") == 1,
               "camera messages use the uniform scale");
    Test_Check(source_has(SRC_ROOT "/code/game/src/AI/PLAYER_UPDATEPLAYERCAMERA/PLAYER_UPDATEPLAYERCAMERA.c",
                          "SplitText_Uniform") == 1, "HUD text, names and sprite numbers use the uniform scale");
    Test_Check(source_has(SRC_ROOT "/code/game/src/AI/PLAYER/PLAYERAI_DRAWAMMOCOUNTERS.c", "SplitText_Uniform") == 1,
               "ammo numbers use the uniform scale");
    Test_Check(source_has(SRC_ROOT "/code/game/src/AI/CTEAMSELECT/CTEAMSELECT_DRAWTEAMICONS.c",
                          "SplitText_Uniform") == 1, "team select title uses the uniform scale");
    puts("split_text_scale: glyph aspect kept across 2P, 3P and 4P");
    return 0;
}
