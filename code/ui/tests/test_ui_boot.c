/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_boot.c
 * @brief The UI lifecycle refusals and the loading bar overlay of a frame: the bar is set in the font of the assets the
 *        frame is drawn with, at every matrix size, whatever caption and fraction it is given.
 */
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "../../game/include/PORT/MENU_SEAM.H"
#include "../../renderer/r_text_shadow.h"
#include "../ui_assets.h"
#include "../ui_boot.h"
#include "../ui_boot_notice.h"
#include "../ui_fade.h"
#include "ui_test_pack.h"
#include "motech/render.h"

enum { CELL_W = 4, CELL_H = 8, MAX_QUADS = 512, OVERLAY_HEAD = 3 };

typedef struct Recorder {
    int quads;
    int refuse_at; /* the quad that is refused, 1 on, 0 for none */
    MoTechQuad quad[MAX_QUADS];
} Recorder;

/* The frame draw links the screen registry, which calls the game's menu seam. No screen opens in this test. */
int G_MenuAction(int owner, const MwuiAction *action)
{
    (void)owner;
    (void)action;
    return MOTECH_OK;
}

void G_MenuOpened(int owner)
{
    (void)owner;
}

void G_MenuClosed(int owner)
{
    (void)owner;
}

/**
 * Records one quad, or refuses it when it is the one to refuse.
 * @param self the recorder
 * @param quad the quad
 * @return MOTECH_OK or MOTECH_ERR_FULL
 */
static int record_quad(void *self, const MoTechQuad *quad)
{
    Recorder *rec = self;
    if (rec->quads < MAX_QUADS)
        rec->quad[rec->quads] = *quad;
    ++rec->quads;
    return rec->quads == rec->refuse_at ? MOTECH_ERR_FULL : MOTECH_OK;
}

static int ok_begin(void *self, uint32_t width, uint32_t height)
{
    (void)self;
    (void)width;
    (void)height;
    return MOTECH_OK;
}

static int ok_clear(void *self, MoTechColor color)
{
    (void)self;
    (void)color;
    return MOTECH_OK;
}

static int ok_view(void *self, MoTechViewport viewport)
{
    (void)self;
    (void)viewport;
    return MOTECH_OK;
}

static int ok_camera(void *self, const MoTechCamera *camera)
{
    (void)self;
    (void)camera;
    return MOTECH_OK;
}

static int ok_slice(void *self, const MoTech9Slice *slice)
{
    (void)self;
    (void)slice;
    return MOTECH_OK;
}

static int ok_mesh(void *self, const MoTechMesh *mesh)
{
    (void)self;
    (void)mesh;
    return MOTECH_OK;
}

static int ok_end(void *self)
{
    (void)self;
    return MOTECH_OK;
}

static int ok_read(void *self, uint8_t *out, size_t capacity, uint32_t *width, uint32_t *height)
{
    (void)self;
    (void)out;
    (void)capacity;
    (void)width;
    (void)height;
    return MOTECH_OK;
}

/**
 * Draws one frame with no scene and no console.
 * @param assets the assets
 * @param rec the recorder, cleared first except for refuse_at
 * @param w the target width
 * @param h the target height
 * @return the status of the frame
 */
static int frame(const UI_Assets *assets, Recorder *rec, float w, float h)
{
    const MoTechRendererApi api = {rec,      ok_begin, ok_clear, ok_view, ok_camera, record_quad,
                                   ok_slice, ok_mesh,  ok_end,   ok_read, nullptr};
    rec->quads = 0;
    return UI_FrameEmit(assets, &api, nullptr, w, h, 240.0f);
}

/** Checks that the lifecycle refuses a draw, a boot and a reload it cannot do, and that shutdown is safe twice. */
static void check_lifecycle(void)
{
    UI_Shutdown();
    UI_Shutdown();
    Recorder rec = {0};
    const MoTechRendererApi api = {.self = &rec, .draw_quad = record_quad};
    Test_Check(UI_Draw(&api, nullptr, 640.0f, 480.0f, 240.0f) == MOTECH_ERR_CONTRACT && rec.quads == 0,
               "a draw before the boot is refused");
    Test_Check(UI_Boot(nullptr) == MOTECH_ERR_INVALID && UI_Reload(nullptr) == MOTECH_ERR_INVALID,
               "no VFS neither boots nor reloads");
    MoTechVfs *empty = motech_vfs_create();
    Test_Check(empty && UI_Boot(empty) != MOTECH_OK, "a pack with no pictures does not boot");
    Test_Check(UI_Draw(&api, nullptr, 640.0f, 480.0f, 240.0f) == MOTECH_ERR_CONTRACT, "a failed boot leaves the UI unloaded");
    motech_vfs_destroy(empty);
    UI_Shutdown();
}

/**
 * Checks the bar at one size: the veil over the whole target, the track inside it, the fill inside the track and the texts
 * in the font of the assets.
 * @param assets the assets
 * @param size the matrix size
 */
static void check_bar_at(const UI_Assets *assets, const TestMatrixSize *size)
{
    const float w = (float)size->width, h = (float)size->height;
    const MoTechImage *atlas = UI_AssetsPromptFont(assets)->banks[0];
    UI_ProgressOverlaySet(true, 0.5f, "LOADING");
    static Recorder rec, again;
    Test_Check(frame(assets, &rec, w, h) == MOTECH_OK, size->label);
    /* "50%" and "LOADING", each with its shadow */
    Test_Check(rec.quads == OVERLAY_HEAD + 2 * (3 + 7), "the veil, the track, the fill and both texts draw");
    const MoTechQuad *veil = &rec.quad[0], *track = &rec.quad[1], *fill = &rec.quad[2];
    Test_Check(veil->dst.w == w && veil->dst.h == h && veil->color.a == 153, "the veil covers the target");
    Test_Check(track->dst.x >= 0.0f && track->dst.x + track->dst.w <= w && track->dst.y >= 0.0f &&
                   track->dst.y + track->dst.h <= h,
               "the track lies inside the target");
    Test_Check(fill->dst.x >= track->dst.x && fill->dst.x + fill->dst.w <= track->dst.x + track->dst.w &&
                   fabsf(fill->dst.w - (track->dst.w - 2.0f * (fill->dst.x - track->dst.x)) * 0.5f) <= 1.0f,
               "the fill is half of the inside of the track");
    for (int i = OVERLAY_HEAD; i < rec.quads; ++i)
        Test_Check(rec.quad[i].image == atlas && isfinite(rec.quad[i].dst.x) && rec.quad[i].dst.w > 0.0f &&
                       rec.quad[i].dst.h > 0.0f,
                   "a text quad shows the font of the assets");
    for (int i = OVERLAY_HEAD + 3; i < OVERLAY_HEAD + 6; ++i)
        Test_Check(rec.quad[i].dst.y + rec.quad[i].dst.h < track->dst.y, "the percentage stands above the bar");
    /* "50%" draws its three shadow glyphs and then its three faces, "LOADING" its seven and seven. */
    const float shadow = R_TextShadowOffset(h);
    for (int i = 0; i < 3 + 7; ++i) {
        const int at = OVERLAY_HEAD + (i < 3 ? i : i + 3), face = at + (i < 3 ? 3 : 7);
        Test_Check(fabsf(rec.quad[at].dst.x - rec.quad[face].dst.x - shadow) < 1e-2f &&
                       fabsf(rec.quad[at].dst.y - rec.quad[face].dst.y - shadow) < 1e-2f,
                   "the shadow of a boot glyph falls the frame's offset down and right");
    }
    Test_Check(frame(assets, &again, w, h) == MOTECH_OK && again.quads == rec.quads, "the bar draws the same twice");
    for (int i = 0; i < rec.quads; ++i) {
        const MoTechRect *a = &again.quad[i].dst, *b = &rec.quad[i].dst;
        Test_Check(a->x == b->x && a->y == b->y && a->w == b->w && a->h == b->h, "quad for quad");
    }
}

/**
 * Checks that no caption and no fraction takes the bar down, a bad target draws nothing and a refused quad is reported.
 * @param assets the assets
 */
static void check_bar_inputs(const UI_Assets *assets)
{
    static Recorder rec;
    static char longest[200];
    memset(longest, 'W', sizeof longest - 1);
    const struct {
        const char *caption;
        int glyphs;
    } captions[] = {{longest, 64}, {"unpacking", 9}, {"caf\xC3\xA9", 5}, {"   ", 0}, {"", 0}, {nullptr, 0}};
    for (size_t i = 0; i < sizeof captions / sizeof captions[0]; ++i) {
        UI_ProgressOverlaySet(false, 0.0f, nullptr);
        UI_ProgressOverlaySet(true, 0.5f, captions[i].caption);
        Test_Check(frame(assets, &rec, 1337.0f, 777.0f) == MOTECH_OK &&
                       rec.quads == OVERLAY_HEAD + 2 * (3 + captions[i].glyphs),
                   "the bar draws with any caption");
    }

    UI_ProgressOverlaySet(false, 0.0f, nullptr);
    UI_ProgressOverlaySet(true, NAN, nullptr);
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == 2 + 2 * 2,
               "a fraction that is no number is an empty bar at 0%");
    UI_ProgressOverlaySet(true, INFINITY, nullptr);
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == OVERLAY_HEAD + 2 * 4,
               "a fraction past the end is a full bar at 100%");

    Test_Check(frame(assets, &rec, 100000.0f, 18750.0f) == MOTECH_OK && rec.quads > 0, "a 100000 wide target draws");

    static const float bad[] = {0.0f, -640.0f, NAN, INFINITY, 2.0f * (float)MOTECH_RENDER_MAX_DIMENSION};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        Test_Check(frame(assets, &rec, bad[i], 480.0f) == MOTECH_ERR_INVALID && rec.quads == 0, "a bad width is refused");
        Test_Check(frame(assets, &rec, 640.0f, bad[i]) == MOTECH_ERR_INVALID && rec.quads == 0, "a bad height is refused");
    }

    for (int at = 1; at <= OVERLAY_HEAD + 1; ++at) {
        rec.refuse_at = at;
        Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_ERR_FULL && rec.quads == at,
                   "a refused quad ends the frame with its status");
    }
    rec.refuse_at = 0;
    UI_ProgressOverlaySet(false, 0.0f, nullptr);
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == 0, "a hidden bar draws nothing");
}

/**
 * Checks the notice line: its glyphs in the font of the assets near the bottom of the target, nothing once it is taken
 * down or the UI is shut down.
 * @param assets the assets
 */
static void check_notice(const UI_Assets *assets)
{
    static Recorder rec;
    UI_NoticeSet("add rom");
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == 2 * 6,
               "the six glyphs of the line and their shadows draw");
    for (int i = 0; i < rec.quads; ++i)
        Test_Check(rec.quad[i].image == UI_AssetsPromptFont(assets)->banks[0] && rec.quad[i].dst.y > 480.0f * 0.9f &&
                       rec.quad[i].dst.y + rec.quad[i].dst.h < 480.0f,
                   "the line stands at the bottom in the font of the assets");
    UI_NoticeSet("");
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == 0, "an empty line draws nothing");
    UI_NoticeSet("add rom");
    UI_NoticeSet(nullptr);
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == 0, "a line taken down draws nothing");
    UI_NoticeSet("add rom");
    UI_Shutdown();
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == 0, "shutdown drops the line");
}

/**
 * Checks the held bar of a start that unpacked a ROM: opaque black over the target, the bar full, its percentage and the
 * press prompt, and nothing once it is dropped or the UI is taken down.
 * @param assets the assets
 */
static void check_hold(const UI_Assets *assets)
{
    static Recorder rec;
    UI_BootHoldSet(true);
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK, "the held bar draws");
    /* "100%" and "PRESS ANY BUTTON", each with its shadow */
    Test_Check(rec.quads == OVERLAY_HEAD + 2 * (4 + 14), "the black, the track, the fill and both texts draw");
    const MoTechQuad *under = &rec.quad[0], *track = &rec.quad[1], *fill = &rec.quad[2];
    Test_Check(under->dst.w == 640.0f && under->dst.h == 480.0f && under->color.a == 255, "the black is opaque");
    Test_Check(fabsf(fill->dst.w - (track->dst.w - 2.0f * (fill->dst.x - track->dst.x))) <= 1.0f, "the bar is full");
    UI_BootHoldSet(false);
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == 0, "a dropped hold draws nothing");
    UI_BootHoldSet(true);
    UI_Shutdown();
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == 0, "shutdown drops the hold");
}

/**
 * Checks the options notice at one size: opaque black, then every character of every line in the font of the assets and on
 * the target, one line under the other, all of one size and centred.
 * @param assets the assets
 * @param size the matrix size
 */
static void check_options_notice_at(const UI_Assets *assets, const TestMatrixSize *size)
{
    static Recorder rec;
    const float w = (float)size->width, h = (float)size->height;
    Test_Check(frame(assets, &rec, w, h) == MOTECH_OK, size->label);
    Test_Check(rec.quad[0].dst.w == w && rec.quad[0].dst.h == h && rec.quad[0].color.a == 255, "the black is opaque");
    int at = 1;
    float below = 0.0f, tall = 0.0f;
    for (int line = 0; line < UI_BOOT_NOTICE_LINES; ++line) {
        int glyphs = 0;
        for (const char *c = UI_BOOT_NOTICE[line].text; *c; ++c)
            glyphs += *c != ' ';
        const MoTechQuad *face = &rec.quad[at + glyphs]; /* the shadow comes first */
        at += 2 * glyphs;
        Test_Check(at <= rec.quads && at <= MAX_QUADS, "every character of the line draws");
        const MoTechRect first = face[0].dst, last = face[glyphs - 1].dst;
        for (int i = 0; i < glyphs; ++i)
            Test_Check(face[i].image == UI_AssetsPromptFont(assets)->banks[0], "the line is in the font of the assets");
        Test_Check(first.x >= 0.0f && last.x + last.w <= w && first.y >= below && first.y + first.h <= h,
                   "the line lies on the target under the one above");
        Test_Check(fabsf((first.x + last.x + last.w) * 0.5f - w * 0.5f) <= 0.51f, "the line is centred");
        Test_Check(line == 0 || fabsf(first.h - tall) < 1e-3f, "every line is of one size");
        tall = first.h;
        below = first.y + first.h;
    }
    Test_Check(at == rec.quads, "nothing else draws");
}

/**
 * Checks the options notice: its lines at every matrix size, the held loading bar in front of it, and nothing once its press
 * came or the UI is taken down.
 * @param assets the assets
 */
static void check_options_notice(const UI_Assets *assets)
{
    static Recorder rec;
    UI_BootNoticeArm(true);
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i)
        check_options_notice_at(assets, &test_matrix_sizes[i]);
    UI_BootHoldSet(true);
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == OVERLAY_HEAD + 2 * (4 + 14),
               "the held loading bar draws alone, before the notice");
    UI_BootHoldSet(false);
    rec.refuse_at = 2;
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_ERR_FULL && rec.quads == 2, "a refused quad is reported");
    rec.refuse_at = 0;
    UI_BootNoticeTick(false);
    UI_BootNoticeTick(true);
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == 0, "the press takes the notice down");
    UI_BootNoticeSet(true);
    UI_Shutdown();
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == 0, "shutdown drops the notice");
}

/**
 * Runs the boot checks.
 * @return 0 when every check passes
 */
int main(void)
{
    check_lifecycle();

    static uint8_t font_px[(UI_FONT_COLUMNS * CELL_W) * (UI_FONT_ROWS * CELL_H) * 4];
    memset(font_px, 255, sizeof font_px);
    const MoTechImage atlas = {UI_FONT_COLUMNS * CELL_W, UI_FONT_ROWS * CELL_H, font_px};
    static uint8_t one[4];
    MoTechImage skins[MWUI_SKIN_COUNT] = {0};
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++)
        skins[i] = (MoTechImage){1, 1, one};
    const MoTechImage art[UI_ART_COUNT] = {{1, 1, one}, {1, 1, one}};
    UI_FontMetrics metrics;
    ui_test_metrics_fill(&metrics, CELL_W, CELL_H);
    const MoTechImage *const banks[UI_TEST_FONT_BANKS] = {&atlas, &atlas, &atlas};
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK, "assets");

    UI_FadeReset();
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i)
        check_bar_at(assets, &test_matrix_sizes[i]);
    check_bar_inputs(assets);
    check_notice(assets);
    check_hold(assets);
    check_options_notice(assets);

    UI_Shutdown();
    UI_AssetsFree(assets);
    return 0;
}
