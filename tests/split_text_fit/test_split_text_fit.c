/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A line of game text never leaves its view of a split screen, for 1 to 16 players in every two and three player layout.
 * Short and very long lines, placed inside, across and past every edge, centred or not, at the authored scale and far
 * larger, drawn as the HUD and as a menu draw them, with their drop shadows. */
#include <math.h>
#include <stdarg.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/WORLD.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/HUD_COUNTER.H"
#include "PORT/HUD_TEXT_FIT.H"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_split.h"
#include "renderer/r_font.h"
#include "renderer/r_hud.h"
#include "test_check.h"

extern void Onscrn_DrawTextF(void *text, f32 x, f32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX, f32 scaleY);

enum { REFERENCE_W = 480, REFERENCE_H = 360, LANGUAGE = 1, CELL = 12, ROWS = 16, PLAYERS = 16 };

Shared_World g_world;
struct FontStyle g_tutorialStatusBars;
s32 g_creditsTextDrawingEnabled = LANGUAGE;
s32 g_hudReferenceViewportWidth = REFERENCE_W;
s32 g_hudReferenceViewportHeight = REFERENCE_H;
u8 g_fontGlyphLookup[256];
u8 g_fontAlternateGlyphLookup[256];

typedef struct Line {
    float x, y, width, height;
} Line;

static uint32_t s_target_w, s_target_h;
static R_Viewport s_view;
static Line s_lines[2];
static int s_line_count;
static long s_checked;

void *Scene_StartWorldEffect(Shared_World *world, s32 id, s32 flags, s32 extra) {
    static int font;
    (void)world; (void)id; (void)flags; (void)extra;
    return &font;
}
void Cache_UnlockResource(void *cache, CacheResourceNode *resource) { (void)cache; (void)resource; }
void Text_RememberGlyphCell(void *handle, s32 index, int language, int code, int cell) {
    (void)handle; (void)index; (void)language; (void)code; (void)cell;
}
float Menu_GetGlyphAdvance(int c, unsigned char next, float sx, float sy) { (void)c; (void)next; (void)sy; return sx; }
bool Sys_SetRenderSize(uint32_t width, uint32_t height) { (void)width; (void)height; return true; }
bool Sys_RenderTargetSize(uint32_t *width, uint32_t *height) {
    *width = s_target_w;
    *height = s_target_h;
    return true;
}
int R_FrameBegin(uint32_t width, uint32_t height) { (void)width; (void)height; return MOTECH_OK; }
int R_FrameUnseen(void) { return MOTECH_OK; }
int R_FrameDrop(void) { return MOTECH_OK; }
int R_HudBegin(int player, const R_Viewport *view) {
    (void)player;
    s_view = *view;
    return MOTECH_OK;
}
int R_HudEnd(void) { return MOTECH_OK; }

/** Records where a line lands in its view, measured by the layout the renderer draws it with. */
int R_HudTextXY(const char *utf8, float x, float y, float scale_x, float scale_y, const uint8_t rgba[4]) {
    static R_FontPlace places[512];
    size_t count = 0;
    (void)rgba;
    Test_Check(s_line_count < 2, "a line is drawn with one shadow at most");
    Test_Check(R_FontLayoutXY(LANGUAGE, utf8, x, y, scale_x, scale_y, places, 512, &count) == MOTECH_OK && count > 0,
               "the drawn line lays out");
    Line line = {x, y, 0.0f, 0.0f};
    for (size_t i = 0; i < count; ++i) {
        line.width = fmaxf(line.width, places[i].x + places[i].w - x);
        line.height = fmaxf(line.height, places[i].y + places[i].h - y);
    }
    s_lines[s_line_count++] = line;
    return MOTECH_OK;
}

void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}

static void remember_font(void) {
    static uint8_t texels[CELL * ROWS / 2];
    memset(texels, 0xFF, sizeof texels);
    for (unsigned code = '!'; code <= '~'; ++code)
        R_FontRememberCell(LANGUAGE, code, texels, CELL, ROWS, CELL);
}

/** Draws one line with its shadow and gives the two places. */
static void draw(const char *text, float x, float y, int centred, float scale) {
    static char line[512];
    Com_Text(line, sizeof line, "%s", text);
    g_tutorialStatusBars.width = scale;
    g_tutorialStatusBars.height = scale;
    s_line_count = 0;
    Onscrn_DrawTextF(line, x, y, 255, centred, 1, 1.0f, 1.0f);
    Test_Check(s_line_count == 2, "the line and its shadow are drawn");
}

static const char *const k_texts[] = {
    "A",
    "FRAGGED BY LORD OF THE DEAD",
    "YOU PICKED UP THE MAG 60 AMMUNITION FOR THE GRENADE LAUNCHER AND MORE THAN ONE VIEW COULD EVER HOLD IN A ROW",
};
static const float k_scales[] = {0.25f, 1.0f, 12.0f};
/* Places as shares of the view: inside, across each edge and far past it. */
static const float k_places[] = {-3.0f, -0.1f, 0.0f, 0.5f, 0.97f, 1.0f, 4.0f};

static void check_view(const Com_ViewRect *rect) {
    for (size_t t = 0; t < sizeof k_texts / sizeof *k_texts; ++t)
        for (size_t s = 0; s < sizeof k_scales / sizeof *k_scales; ++s)
            for (size_t px = 0; px < sizeof k_places / sizeof *k_places; ++px)
                for (size_t py = 0; py < sizeof k_places / sizeof *k_places; ++py)
                    for (int centred = 0; centred < 2; ++centred) {
                        draw(k_texts[t], rect->left + k_places[px] * rect->width,
                             rect->top + k_places[py] * rect->height, centred, k_scales[s]);
                        /* The shadow is drawn first. */
                        for (int i = 0; i < 2; ++i) {
                            const Line *line = &s_lines[i];
                            Test_Check(line->x >= -0.01f && line->y >= -0.01f, "a line starts inside its view");
                            Test_Check(line->x + line->width <= s_view.width + 0.01f &&
                                           line->y + line->height <= s_view.height + 0.01f,
                                       "a line ends inside its view");
                        }
                        Test_Check(s_lines[0].x > s_lines[1].x && s_lines[0].y > s_lines[1].y,
                                   "the shadow keeps its offset at the edges");
                        ++s_checked;
                    }
}

/** The kill counter stays in its view and the menus shrink only past four players. */
static void check_counters(const Com_ViewRect *rect, int views, float square) {
    const HudCounterView view = {rect->left, rect->top, rect->width, rect->height, REFERENCE_W, REFERENCE_H, square};
    const HudScorePlace score = Hud_ScorePlace(&view, -82.0f, 16.0f);
    const float end = score.x + (48.0f + 2.0f * 13.0f) * score.across;
    Test_Check(score.x >= rect->left && end <= rect->left + rect->width, "the kills stay in their view");
    Test_Check(score.y >= rect->top && score.y < rect->top + rect->height, "the kills stay at the top of their view");
    const float menu = Hud_MenuScale(rect->width, rect->height, REFERENCE_W, REFERENCE_H);
    Test_Check(views > 4 ? menu < 0.75f : menu > 0.98f, "menus shrink for more than four players");
    Test_Check(menu * REFERENCE_W * HUD_MENU_AUTHORED_SHARE <= rect->width + 0.01f &&
                   menu * REFERENCE_H * HUD_MENU_AUTHORED_SHARE <= rect->height + 0.01f,
               "the authored quarter of a menu fits the view");
}

static void check_split(int views, int layout, int placement, uint32_t width, uint32_t height) {
    Com_SurfaceDivision spec = {.width = REFERENCE_W,
                                .height = REFERENCE_H,
                                .safe = {0.0f, 0.0f, 0.0f, 3.0f},
                                .ideal_cell_aspect = 4.0f / 3.0f,
                                .count = views};
    Com_ViewRect rects[PLAYERS];
    Test_Check(Com_SplitApplyLayout(layout, views, &spec) == COM_SPLIT_OK, "the layout is named");
    Test_Check(Com_SplitApplyPlacement(placement, &spec) == COM_SPLIT_OK, "the placement is named");
    Test_Check(Com_SurfaceDivide(&spec, NULL, rects) == COM_SURFACE_OK, "the screen divides");
    s_target_w = width;
    s_target_h = height;
    for (int i = 0; i < views; ++i) {
        const Com_ViewRect *r = &rects[i];
        Hud_FrameOpen();
        Hud_PanelBegin(views, i, r->left, r->top, r->width, r->height);
        if (views > 1) {
            check_view(r);
            /* A menu of the view is drawn shrunk about its middle. */
            (void)Hud_ContentScaleSet(Hud_MenuScale(r->width, r->height, REFERENCE_W, REFERENCE_H));
            check_view(r);
            check_counters(r, views, Hud_TextAspectScale());
        } else {
            draw("A", -100.0f, 50.0f, 0, 1.0f);
            Test_Check(s_lines[1].x < 0.0f, "one view leaves text sliding in from off screen where it is");
        }
        Hud_PanelEnd(views);
        Hud_FrameDiscard();
    }
}

int main(void) {
    static const uint32_t frames[][2] = {{1920, 1080}, {1440, 1080}, {1280, 720}};
    remember_font();
    R_FontLanguageSet(LANGUAGE);
    for (size_t f = 0; f < sizeof frames / sizeof *frames; ++f) {
        for (int views = 1; views <= PLAYERS; ++views) {
            const int layouts = views == 2 ? COM_SPLIT_LAYOUT_COUNT : 1;
            const int placements = views == 3 ? COM_SPLIT_PLACE_COUNT : 1;
            for (int layout = 0; layout < layouts; ++layout)
                for (int placement = 0; placement < placements; ++placement)
                    check_split(views, layout, placement, frames[f][0], frames[f][1]);
        }
    }
    Test_Check(Hud_KillNameShown(-5.0f, 0.0f, 0.0f) && !Hud_KillNameShown(-5.0f, 0.0f, 40.0f) &&
                   Hud_KillNameShown(5.0f, 0.0f, 40.0f),
               "the ticker stops at the edge of its view and keeps the newest name");
    printf("split_text_fit: %ld lines stay inside their views of 2 to 16 players\n", s_checked);
    return 0;
}
