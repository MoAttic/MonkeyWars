/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The match HUD declares each element's anchor around the display list it writes. It
 * no longer opens one bracket around the whole pass and lets the renderer classify each primitive by the x of its
 * centre. This reads the HUD sources and checks the declarations are paired, name a side, and that the old whole-pass
 * bracket and its suspend and resume are gone. */
#include "../test_check.h"
#include <stdio.h>
#include <string.h>

/* How often needle occurs in the file at path, or -1 when the file cannot be read. */
static int count_in(const char *path, const char *needle) {
    static char buf[1 << 21];
    FILE *f = fopen(path, "rb");
    size_t n;
    int found = 0;
    const char *at;
    if (!f) return -1;
    n = fread(buf, 1, sizeof(buf) - 1, f);
    buf[n] = 0;
    fclose(f);
    for (at = buf; (at = strstr(at, needle)) != NULL; at += strlen(needle))
        ++found;
    return found;
}

#define HUD_FILE SRC_ROOT "/code/game/src/AI/PLAYER_UPDATEPLAYERCAMERA/PLAYER_UPDATEPLAYERCAMERA.c"
#define AMMO_FILE SRC_ROOT "/code/game/src/AI/PLAYER/PLAYERAI_DRAWAMMOCOUNTERS.c"
#define WHEEL_FILE SRC_ROOT "/code/game/src/AI/CTEAMSELECT/PLAYER_RESETPLAYERFORROUND_DATA.c"
#define CAMERA_FILE SRC_ROOT "/code/game/src/CAMERA/CAMERA/CAMERA.c"
#define WIDE_FILE SRC_ROOT "/shim/render/native_widescreen.h"

int main(void) {
    static const char *const sources[] = { HUD_FILE, AMMO_FILE, WHEEL_FILE, CAMERA_FILE };
    static const char *const retired[] = { "n64c_f3d_hud_cursor", "n64c_f3d_hud_anchor", "n64c_f3d_hud_suspend",
                                           "n64c_f3d_hud_resume" };
    size_t s, r;
    int begins, ends, sided;

    for (s = 0; s < sizeof(sources) / sizeof(sources[0]); ++s)
        for (r = 0; r < sizeof(retired) / sizeof(retired[0]); ++r)
            Test_Check(count_in(sources[s], retired[r]) == 0, "the whole-pass HUD bracket calls are gone");

    /* The HUD pass declares its elements: every begin has its end and names the left or right edge. */
    begins = count_in(HUD_FILE, "HUD_ANCHOR_BEGIN(");
    ends = count_in(HUD_FILE, "HUD_ANCHOR_END()");
    sided = count_in(HUD_FILE, "HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT)") + count_in(HUD_FILE, "HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT)") +
            count_in(HUD_FILE, "HUD_ANCHOR_BEGIN(HUD_ANCHOR_FLASH_FROM_CENTRE(");
    Test_Check(begins > 0, "the HUD pass declares at least one element");
    Test_Check(begins == ends, "every HUD span has its end");
    Test_Check(begins == sided, "every HUD span names the left or right edge");

    /* The damage, toxic, and frozen flash corners (sprite 520, corners 0 to 3, drawn by both flash states) are measured
       from the view's centre by a signed x offset and anchor to the edge on their offset's side without stretching,
       following HUD LAYOUT (CENTRE 4:3 inset vs CORNERS outer edge) on both 1P and split screen. */
    Test_Check(count_in(HUD_FILE, "HUD_ANCHOR_BEGIN(HUD_ANCHOR_FLASH_FROM_CENTRE(g_hudSpriteVerticalOffsets[k + 4])); "
                                  "OnScreen_DrawSpriteResource(520, k,") == 2 &&
                   count_in(HUD_FILE, "OnScreen_DrawSpriteResource(520,") == 2,
               "both damage flash corner passes declare the corner anchor without stretch");
    Test_Check(count_in(SRC_ROOT "/code/game/include/PORT/HUD_ANCHOR.H", "N64C_HUD_STRETCH_") == 0,
               "HUD_ANCHOR.H has no stretch anchor left");

    /* The ammo counters are measured from the view's left edge. */
    Test_Check(count_in(AMMO_FILE, "HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT)") == 1 && count_in(AMMO_FILE, "HUD_ANCHOR_END()") == 1,
               "the ammo counters are one left anchored element");

    /* The border rectangles are declared on all four edges on both pointer size paths, four per edge. */
    Test_Check(count_in(CAMERA_FILE, "HUD_BORDER_BEGIN(HUD_ANCHOR_TOP)") == 4 &&
                   count_in(CAMERA_FILE, "HUD_BORDER_BEGIN(HUD_ANCHOR_BOTTOM)") == 4 &&
                   count_in(CAMERA_FILE, "HUD_BORDER_BEGIN(HUD_ANCHOR_LEFT)") == 4 &&
                   count_in(CAMERA_FILE, "HUD_BORDER_BEGIN(HUD_ANCHOR_RIGHT)") == 4 &&
                   count_in(CAMERA_FILE, "HUD_BORDER_END()") == 16,
               "the view border declares all four edge rectangles");

    /* The frame counter is drawn once per frame from the frame's HUD pass, not once per view guessed by a corner. */
    Test_Check(count_in(HUD_FILE, "Onscrn_DrawFrameRate") == 0 && count_in(HUD_FILE, "view->x <= 1.0f") == 0,
               "the per view HUD pass no longer draws the frame counter");
    Test_Check(count_in(CAMERA_FILE, "HUD_DRAW_FRAME_RATE(") == 1, "the frame's HUD pass draws the frame counter once");
    Test_Check(count_in(SRC_ROOT "/code/game/src/ONSCRN/ONSCREEN_DRAWSCALEDMASKEDIMAGE.c", "g_playerWeaponClassMode") == 0,
               "the frame counter reads no weapon class");

    /* The renderer has no band or width test left to classify by. */
    Test_Check(count_in(WIDE_FILE, "3.0f / 8.0f") == 0, "the renderer reads no 3/8 band");
    Test_Check(count_in(WIDE_FILE, "kWideEdgeMaskPx") == 0, "the renderer reads no edge mask width");
    Test_Check(count_in(WIDE_FILE, "w1 == 1.0f") == 0, "the renderer reads no exact w of a vertex");
    puts("hud_spans: HUD elements and view borders declare their anchors");
    return 0;
}
