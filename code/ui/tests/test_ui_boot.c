/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_boot.c
 * @brief The UI lifecycle refusals and the loading bar overlay of a frame: the bar is set in the font of the assets the
 *        frame is drawn with, at every matrix size, whatever caption and fraction it is given.
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../packaging/native/inst_png.h"
#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "../../../tests/test_text.h"
#include "../../game/include/PORT/MENU_SEAM.H"
#include "../../renderer/r_text_shadow.h"
#include "../../sys/sys_boot_bar.h"
#include "../../sys/sys_extract_paint.h"
#include "../ui_assets.h"
#include "../ui_boot.h"
#include "../ui_boot_notice.h"
#include "../ui_fade.h"
#include "../ui_screen.h"
#include "../ui_unpack_hold.h"
#include "ui/menu_transition.h"
#include "ui_test_pack.h"
#include "motech/render.h"

enum { CELL_W = 4, CELL_H = 8, MAX_QUADS = 512, /* The veil and the six rectangles of a bar with a fill, and the veil and the three of an empty one. */
       OVERLAY_HEAD = 7, EMPTY_HEAD = 4, FILL_QUAD = 4 };

typedef struct Recorder {
    int quads;
    int refuse_at; /* the quad that is refused, 1 on, 0 for none */
    MoTechQuad quad[MAX_QUADS];
} Recorder;

/* The frame draw links the screen registry, which calls the game's menu seam. The one screen this test opens is a cover. */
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
    const MoTechImage *atlas = UI_AssetsHudFont(assets)->banks[0];
    UI_ProgressOverlaySet(true, 0.5f, "LOADING");
    static Recorder rec, again;
    Test_Check(frame(assets, &rec, w, h) == MOTECH_OK, size->label);
    /* "LOADING." and the "50%" on the bar, each with its shadow */
    enum { NAME = 8, PERCENT = 3 };
    Test_Check(rec.quads == OVERLAY_HEAD + 2 * (NAME + PERCENT), "the veil, the track, the fill and the texts draw");
    const MoTechQuad *veil = &rec.quad[0], *track = &rec.quad[1], *fill = &rec.quad[FILL_QUAD];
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
    for (int i = OVERLAY_HEAD; i < OVERLAY_HEAD + 2 * NAME; ++i)
        Test_Check(rec.quad[i].dst.y + rec.quad[i].dst.h < track->dst.y, "the line stands above the bar");
    for (int i = OVERLAY_HEAD + 2 * NAME; i < rec.quads; ++i)
        Test_Check(rec.quad[i].dst.x >= track->dst.x && rec.quad[i].dst.x + rec.quad[i].dst.w <= track->dst.x + track->dst.w,
                   "the percent stands on the bar");
    Test_Check(fabsf(rec.quad[OVERLAY_HEAD + NAME].dst.x - track->dst.x) < 1e-2f, "the line is left aligned with the bar");
    /* A text draws its shadow glyphs and then its faces. */
    const float shadow = R_TextShadowOffset(h);
    for (int i = 0; i < NAME; ++i) {
        const int at = OVERLAY_HEAD + i, face = at + NAME;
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
    } captions[] = {{longest, 61 + 1}, {"unpacking", 9 + 1}, {"caf\xC3\xA9", 5 + 1}, {"   ", 0}, {"", 0}, {nullptr, 0}};
    for (size_t i = 0; i < sizeof captions / sizeof captions[0]; ++i) {
        UI_ProgressOverlaySet(false, 0.0f, nullptr);
        UI_ProgressOverlaySet(true, 0.5f, captions[i].caption);
        Test_Check(frame(assets, &rec, 1337.0f, 777.0f) == MOTECH_OK &&
                       rec.quads == OVERLAY_HEAD + 2 * (3 + captions[i].glyphs),
                   "the bar draws with any caption");
    }

    /* The live text follows the percent, and the dots follow the clock. */
    UI_ProgressOverlaySet(true, 0.5f, "AB");
    UI_ProgressOverlayLive("Writing 1.png", (uint64_t)2 * SYS_BOOT_DOT_MS);
    Test_Check(frame(assets, &rec, 1337.0f, 777.0f) == MOTECH_OK && rec.quads == OVERLAY_HEAD + 2 * (2 + 3 + 3 + 12),
               "the work shows under the bar and three dots behind its name");
    UI_ProgressOverlayLive(nullptr, 0);
    Test_Check(frame(assets, &rec, 1337.0f, 777.0f) == MOTECH_OK && rec.quads == OVERLAY_HEAD + 2 * (2 + 1 + 3),
               "no work leaves the percent");
    UI_ProgressOverlayLive("x", 0);

    UI_ProgressOverlaySet(false, 0.0f, nullptr);
    UI_ProgressOverlaySet(true, NAN, nullptr);
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == EMPTY_HEAD + 2 * 2,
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

static void silent_whoosh(void *user)
{
    (void)user;
}

/* A boot font of solid cells, and a screen that has extracted one ROM and asks for the press. */
static void extraction(MoTechExtractScreen *screen, SysBootFont *font)
{
    static uint8_t rgba[16 * 6 * 6 * 10 * 4];
    uint8_t widths[SYS_BOOT_FONT_COUNT];
    memset(rgba, 255, sizeof rgba);
    memset(widths, CELL_W, sizeof widths);
    Test_Check(sys_boot_font_init(font, rgba, 16 * 6, 6 * 10, 1, widths, 0), "a font for the screen");
    const MoTechExtractTheme theme = sys_extract_theme();
    const MoTechExtractSummary summary = {.assets = 2u, .bytes = 4096u, .seconds = 1.0};
    Test_Check(motech_extract_screen_init(screen, 1u, (MoTechExtractSounds){silent_whoosh, nullptr}, "1.1.0") == MOTECH_OK &&
                   motech_extract_screen_fonts_ready(screen, &theme) == MOTECH_OK &&
                   motech_extract_screen_advance(screen, MOTECH_EXTRACT_PAUSE_SECONDS) == MOTECH_OK &&
                   motech_extract_screen_add_rom(screen, "NUS-NRWE-USA") == MOTECH_OK &&
                   motech_extract_screen_complete(screen, &summary) == MOTECH_OK,
               "a completed screen");
}

/**
 * Checks the held screen of a start that extracted a ROM: opaque black over the target, its lines in the given font and the
 * wordmark, and nothing once it is dropped or the UI is taken down.
 * @param assets the assets
 */
static void check_hold(const UI_Assets *assets)
{
    static Recorder rec;
    static MoTechExtractScreen screen;
    static SysBootFont font;
    extraction(&screen, &font);
    UI_BootExtractSet(&screen, &font);
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK, "the held screen draws");
    const MoTechQuad *under = &rec.quad[0];
    Test_Check(under->dst.w == 640.0f && under->dst.h == 480.0f && under->color.a == 255 && under->color.r == 0 &&
                   !under->image,
               "the black is opaque");
    int text = 0, wordmark = 0;
    for (int i = 1; i < rec.quads && i < MAX_QUADS; ++i) {
        const MoTechImage *image = rec.quad[i].image;
        text += image && image->rgba == font.rgba;
        wordmark += image && image->rgba != font.rgba;
    }
    Test_Check(text > 0 && rec.quads <= MAX_QUADS && wordmark == 3,
               "lines in the font, the wordmark in two parts and the check mark of the row");
    /* The renderer refuses a part that leaves its image, by a rounding too. */
    static const float sizes[][2] = {{640.0f, 480.0f},   {1024.0f, 768.0f},  {1280.0f, 720.0f}, {1280.0f, 800.0f},
                                     {1366.0f, 768.0f},  {1600.0f, 900.0f},  {1920.0f, 1080.0f}, {2340.0f, 1080.0f},
                                     {2560.0f, 1440.0f}, {3440.0f, 1440.0f}, {3840.0f, 2160.0f}};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        Test_Check(frame(assets, &rec, sizes[s][0], sizes[s][1]) == MOTECH_OK && rec.quads <= MAX_QUADS, "the screen draws");
        for (int i = 0; i < rec.quads; ++i) {
            const MoTechQuad *q = &rec.quad[i];
            Test_Check(!q->image || (q->src.x >= 0.0f && q->src.y >= 0.0f &&
                                     q->src.x + q->src.w <= (float)q->image->width &&
                                     q->src.y + q->src.h <= (float)q->image->height),
                       "every part lies in its image");
        }
    }
    /* The menu draws the bar and the wordmark where the start drew them, and nothing of the loading bar. */
    static MoTechExtractFrame start;
    Test_Check(motech_extract_screen_frame(&screen, 1280.0f, 720.0f, &start) == MOTECH_OK &&
                   frame(assets, &rec, 1280.0f, 720.0f) == MOTECH_OK && rec.quads <= MAX_QUADS,
               "the held screen at the size of the start");
    int flat = 0;
    for (int i = 1; i < rec.quads; ++i) {
        const MoTechQuad *q = &rec.quad[i];
        if (q->image)
            continue;
        const MoTechRect at = flat++ ? start.fill : start.track;
        Test_Check(q->dst.x == at.x && q->dst.y == at.y, "the bar has not moved");
        Test_Check(q->dst.w == at.w && q->dst.h == at.h, "the bar has kept its size");
    }
    Test_Check(flat == 2, "the track and the fill are the only bar");
    UI_BootExtractSet(nullptr, nullptr);
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == 0, "a dropped hold draws nothing");
    UI_BootExtractSet(&screen, &font);
    UI_Shutdown();
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == 0, "shutdown drops the hold");
}

static int s_whooshes;

/* Counts the whoosh of a press. */
static void counted_whoosh(void *user)
{
    (void)user;
    ++s_whooshes;
}

/**
 * Draws a frame of the hold.
 * @param assets the assets
 * @param rec receives the quads
 * @param font the font of the extraction screen
 * @param pictures the pictures of the sweep
 * @param picture receives the sweep picture drawn, -1 for none
 * @param solid receives whether solid black lies over the whole target
 * @return true when the extraction screen is drawn
 */
static bool held_frame(const UI_Assets *assets, Recorder *rec, const SysBootFont *font, const MoTechImage *pictures,
                       int *picture, bool *solid)
{
    Test_Check(frame(assets, rec, 640.0f, 480.0f) == MOTECH_OK && rec->quads > 0 && rec->quads <= MAX_QUADS,
               "a frame of the hold draws");
    bool screen = false;
    *picture = -1;
    for (int i = 0; i < rec->quads; ++i) {
        const MoTechImage *image = rec->quad[i].image;
        screen = screen || (image && image->rgba == font->rgba);
        for (int p = 0; image && p < MENU_SWEEP_SOLID; ++p)
            if (image->rgba == pictures[p].rgba)
                *picture = p;
    }
    const MoTechQuad *top = &rec->quad[rec->quads - 1];
    *solid = !top->image && top->color.a == 255 && top->color.r == 0 && top->dst.w == 640.0f && top->dst.h == 480.0f;
    return screen;
}

/**
 * Checks the dismiss: a press sounds the whoosh once, and every picture of the sweep then darkens the extraction screen tick
 * by tick. The hold ends only after the black.
 * @param assets the assets, which receive the pictures of the sweep
 */
static void check_hold_sweep(UI_Assets *assets)
{
    static Recorder rec;
    static MoTechExtractScreen screen;
    static SysBootFont font;
    static uint8_t texels[MENU_SWEEP_SOLID][4];
    static MoTechImage pictures[MENU_SWEEP_SOLID];
    for (int i = 0; i < MENU_SWEEP_SOLID; ++i) {
        texels[i][3] = (uint8_t)(20 * (i + 1));
        pictures[i] = (MoTechImage){1, 1, texels[i]};
        Test_Check(UI_AssetsAddImage(assets, menu_sweep_key(i), &pictures[i]) == MOTECH_OK, "a picture of the sweep");
    }
    MoTechVfs *vfs = motech_vfs_create();
    Test_Check(vfs && UI_ScreenBind(assets, vfs) == MOTECH_OK, "the menus are bound");
    UI_ScreensCovers();
    extraction(&screen, &font);
    screen.sounds.whoosh = counted_whoosh;
    UI_UnpackHoldArm(&screen, &font);
    const double tick = 1.0 / 60.0;
    UI_UnpackHoldTick(true, tick); /* the stale press of the extraction */
    UI_UnpackHoldTick(false, tick);
    Test_Check(UI_UnpackHoldActive() && s_whooshes == 0 && menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_IDLE,
               "the screen waits for a press");
    UI_UnpackHoldTick(true, tick);
    Test_Check(UI_UnpackHoldActive() && s_whooshes == 1 && menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_RUNS,
               "a press whooshes and starts the sweep, and the boot waits");
    int picture = 0, last = 0, ticks = 0, black = 0;
    bool solid = false;
    while (UI_UnpackHoldActive() && ticks < 600) {
        Test_Check(held_frame(assets, &rec, &font, pictures, &picture, &solid), "the screen stays under the sweep");
        if (solid) {
            ++black;
        } else {
            Test_Check(picture == last || picture == last + 1, "no picture of the sweep is left out");
            last = picture;
        }
        UI_UnpackHoldTick(true, tick); /* a press during the sweep does nothing */
        ++ticks;
    }
    Test_Check(last == MENU_SWEEP_SOLID - 1 && black > 0, "the sweep ran through its last picture to black");
    Test_Check(fabs(ticks * tick - menu_sweep_seconds(MENU_SWEEP_MATCH)) <= tick && s_whooshes == 1,
               "the hold lasts the sweep and sounds once");
    Test_Check(!UI_UnpackHoldActive() && UI_ScreenTop(UI_LAYER_COVER) < 0 &&
                   menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_IDLE,
               "the cover is gone for the boot sequence");
    UI_Shutdown();
    motech_vfs_destroy(vfs);
}

/**
 * Checks the port notice at one size: opaque black, then every character of every line in white in the font of the
 * assets and on the target, one line under the other, all of one size and centred, a period on the foot of the capitals.
 * @param assets the assets
 * @param size the matrix size
 */
static void check_port_notice_at(const UI_Assets *assets, const TestMatrixSize *size)
{
    static Recorder rec;
    const float w = (float)size->width, h = (float)size->height;
    Test_Check(frame(assets, &rec, w, h) == MOTECH_OK, size->label);
    Test_Check(rec.quad[0].dst.w == w && rec.quad[0].dst.h == h && rec.quad[0].color.a == 255 && rec.quad[0].color.r == 0 &&
                   rec.quad[0].color.g == 0 && rec.quad[0].color.b == 0,
               "the ground is opaque black");
    UI_BootNoticeLine notice[UI_BOOT_NOTICE_LINES_MAX];
    const int count = UI_BootNoticeLines(notice);
    int at = 1, periods = 0;
    float below = 0.0f, tall = 0.0f;
    for (int line = 0; line < count; ++line) {
        int glyphs = 0;
        for (const char *c = notice[line].text; *c; ++c)
            glyphs += *c != ' ';
        const MoTechQuad *face = &rec.quad[at + glyphs]; /* the shadow comes first */
        at += 2 * glyphs;
        Test_Check(at <= rec.quads && at <= MAX_QUADS, "every character of the line draws");
        const MoTechRect first = face[0].dst, last = face[glyphs - 1].dst;
        for (int i = 0; i < glyphs; ++i)
            Test_Check(face[i].image == UI_AssetsPromptFont(assets)->banks[0] && face[i].color.r == 255 &&
                           face[i].color.g == 255 && face[i].color.b == 255,
                       "the line is untinted in Font 1 of the assets");
        Test_Check(first.x >= 0.0f && last.x + last.w <= w && first.y >= below && first.y + first.h <= h,
                   "the line lies on the target under the one above");
        Test_Check(fabsf((first.x + last.x + last.w) * 0.5f - w * 0.5f) <= 0.51f, "the line is centred");
        Test_Check(line == 0 || fabsf(first.h - tall) < 1e-3f, "every sentence line is of one size");
        if (notice[line].text[strlen(notice[line].text) - 1] == '.') {
            /* The test font inks the two top rows of a period, the capitals all eight. */
            Test_Check(fabsf(last.y - (first.y + first.h * 6.0f / 8.0f)) <= 1e-2f, "a period stands on the foot");
            ++periods;
        }
        tall = first.h;
        below = first.y + first.h;
    }
    Test_Check(count > 0 && periods == 2 && at == rec.quads, "two sentences and nothing else");
}

/**
 * Checks the port notice: its lines at every matrix size, the held extraction screen in front of it, the veil of the session fade
 * over it, and nothing once it or the UI is taken down.
 * @param assets the assets
 */
static void check_port_notice(const UI_Assets *assets)
{
    static Recorder rec;
    UI_BootNoticeSet(true);
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i)
        check_port_notice_at(assets, &test_matrix_sizes[i]);
    static MoTechExtractScreen screen;
    static SysBootFont font;
    extraction(&screen, &font);
    UI_BootExtractSet(&screen, &font);
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quad[0].color.a == 255 && !rec.quad[0].image &&
                   (rec.quads > MAX_QUADS || rec.quad[rec.quads - 1].image),
               "the held screen draws alone, before the notice");
    UI_BootExtractSet(nullptr, nullptr);
    rec.refuse_at = 2;
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_ERR_FULL && rec.quads == 2, "a refused quad is reported");
    rec.refuse_at = 0;
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK, "the notice draws with no veil");
    const int bare = rec.quads;
    UI_FadeBuilt(128);
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == bare + 1, "the fade adds its veil");
    Test_Check(rec.quad[bare].color.a == 128 && rec.quad[bare].dst.w == 640.0f && rec.quad[bare].dst.h == 480.0f,
               "the veil covers the whole notice, so it fades");
    UI_FadeReset();
    UI_BootNoticeSet(false);
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == 0, "the notice goes down");
    UI_BootNoticeSet(true);
    UI_Shutdown();
    Test_Check(frame(assets, &rec, 640.0f, 480.0f) == MOTECH_OK && rec.quads == 0, "shutdown drops the notice");
}

/* A pack held in memory, so the notice is checked over a loaded set, whose Font 1 and Sprite 2 are two atlases. */
#define MEMORY_ROOT "mem"
enum { MEMORY_FILES = 32, FONT1_CELL = 12, FONT1_CAPITAL_ROWS = 6, FONT1_INK = 5 };

static struct {
    char path[64];
    uint8_t *bytes;
    size_t size;
} g_file[MEMORY_FILES];
static int g_files;

/* The file of a path under the root, or -1. */
static int memory_find(const char *path)
{
    const size_t root = sizeof MEMORY_ROOT - 1;
    if (strncmp(path, MEMORY_ROOT "/", root + 1) != 0)
        return -1;
    for (int i = 0; i < g_files; ++i)
        if (strcmp(g_file[i].path, path + root + 1) == 0)
            return i;
    return -1;
}

static MoTechFsKind memory_kind(void *self, const char *path)
{
    (void)self;
    if (memory_find(path) >= 0)
        return MOTECH_FS_FILE;
    return strncmp(path, MEMORY_ROOT, sizeof MEMORY_ROOT - 1) == 0 ? MOTECH_FS_DIR : MOTECH_FS_MISSING;
}

static int memory_read(void *self, const char *path, size_t max, void **data, size_t *size)
{
    (void)self;
    const int at = memory_find(path);
    if (at < 0 || g_file[at].size > max)
        return MOTECH_ERR_NOT_FOUND;
    *data = malloc(g_file[at].size);
    if (!*data)
        return MOTECH_ERR_NOMEM;
    memcpy(*data, g_file[at].bytes, g_file[at].size);
    *size = g_file[at].size;
    return MOTECH_OK;
}

static int memory_list(void *self, const char *dir, MoTechFsNameFn fn, void *user)
{
    (void)self;
    (void)dir;
    (void)fn;
    (void)user;
    return MOTECH_OK;
}

/* Adds a file and takes its bytes. */
static void memory_add(const char *path, uint8_t *bytes, size_t size)
{
    Test_Check(g_files < MEMORY_FILES && bytes, path);
    Test_Text(g_file[g_files].path, sizeof g_file[g_files].path, "%s", path);
    g_file[g_files].bytes = bytes;
    g_file[g_files].size = size;
    ++g_files;
}

/* Adds an RGBA picture as a PNG file. */
static void memory_picture(const char *path, uint32_t width, uint32_t height, uint8_t *rgba)
{
    const InstPng png = {.width = width, .height = height, .depth = 8, .type = INST_PNG_RGBA, .rows = rgba,
                         .stride = (size_t)width * 4u};
    uint8_t *bytes = nullptr;
    size_t size = 0;
    Test_Check(inst_png_write(&png, &bytes, &size) == 0, path);
    memory_add(path, bytes, size);
}

/* Adds an archive font record of one bank: every width the same, the space 4, the spacing of the cartridge's Font 1. */
static void memory_metrics(const char *path)
{
    uint8_t *bytes = calloc(1, UI_FONT_METRICS_BYTES);
    if (!bytes)
        abort();
    memset(bytes, FONT1_INK + 2, UI_FONT_COUNT);
    bytes[0] = 4;
    uint8_t *tail = bytes + (size_t)UI_FONT_COUNT * 2u;
    tail[0] = 0xfe;
    tail[1] = 0xff; /* letter spacing -2 */
    tail[2] = 9;    /* line height */
    tail[6] = 1;    /* one bank */
    memory_add(path, bytes, UI_FONT_METRICS_BYTES);
}

/* Font 1 as the archive holds it: capitals in the top rows of a cell, a period in two, no last row or column inked. */
static void memory_font1(void)
{
    static uint8_t atlas[UI_FONT_COLUMNS * FONT1_CELL * UI_FONT_ROWS * FONT1_CELL * 4];
    for (unsigned i = 1; i < UI_FONT_COUNT; ++i) {
        const char c = (char)(UI_FONT_FIRST + i);
        const int rows = c == '.' || c == ',' ? 2 : FONT1_CAPITAL_ROWS;
        for (int y = 0; y < rows; ++y)
            memset(&atlas[((size_t)((i / UI_FONT_COLUMNS) * FONT1_CELL + (unsigned)y) * UI_FONT_COLUMNS * FONT1_CELL +
                           (size_t)(i % UI_FONT_COLUMNS) * FONT1_CELL) *
                          4u],
                   255, (size_t)FONT1_INK * 4u);
    }
    memory_picture(UI_PROMPT_FONT_PATH, UI_FONT_COLUMNS * FONT1_CELL, UI_FONT_ROWS * FONT1_CELL, atlas);
    memory_metrics(UI_PROMPT_FONT_METRICS_PATH);
}

/* Fills the pack and loads the assets from it. */
static UI_Assets *memory_assets(void)
{
    static uint8_t white[384 * 144 * 4];
    memset(white, 255, sizeof white);
    const MwuiTheme *theme = mwui_theme_shared();
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)i);
        if (memory_find(spec->pack_path) >= 0)
            continue;
        uint8_t *clear = calloc((size_t)spec->width * (size_t)spec->height, 4u);
        if (!clear)
            abort();
        memory_picture(spec->pack_path, (uint32_t)spec->width, (uint32_t)spec->height, clear);
        free(clear);
    }
    memory_font1();
    memory_picture(UI_FONT_PATH, 256, 96, white);
    memory_metrics(UI_FONT_METRICS_PATH);
    memory_picture(UI_HUD_FONT_PATH, 384, 144, white);
    uint8_t *hud_widths = malloc(UI_FONT_COUNT);
    if (!hud_widths)
        abort();
    memset(hud_widths, 16, UI_FONT_COUNT);
    memory_add(UI_HUD_FONT_WIDTHS_PATH, hud_widths, UI_FONT_COUNT);
    memory_picture(UI_ART_ROCK_PATH, 8, 8, white);
    memory_picture(UI_ART_ROCK_INSET_PATH, 4, 4, white);

    static const MoTechFs fs = {.kind = memory_kind, .read = memory_read, .list = memory_list};
    MoTechVfs *vfs = motech_vfs_create();
    Test_Check(vfs, "a VFS");
    motech_vfs_set_fs(vfs, &fs);
    UI_Assets *assets = nullptr;
    Test_Check(motech_vfs_add_layer(vfs, "fixture", MEMORY_ROOT) == MOTECH_OK &&
                   UI_AssetsLoad(vfs, theme, &assets) == MOTECH_OK,
               "the pack in memory loads");
    motech_vfs_destroy(vfs);
    return assets;
}

/**
 * Checks the port notice over a loaded set: every glyph comes from Font 1, stays inside its cell, whose gutter keeps the
 * filter off the neighbouring glyphs, and has the letter size of the copyright screen.
 */
static void check_port_notice_font(void)
{
    enum { PITCH = FONT1_CELL + 2 * UI_FONT_GUTTER };
    UI_Assets *assets = memory_assets();
    const MoTechImage *font1 = UI_AssetsPromptFont(assets)->banks[0];
    Test_Check(font1 != UI_AssetsHudFont(assets)->banks[0] && font1->width == UI_FONT_COLUMNS * PITCH,
               "Font 1 is an atlas of its own");
    UI_BootNoticeSet(true);
    static Recorder rec;
    /* A sentence is one line, so a 4:3 target is too narrow for the full size and the lines shrink to fit it. */
    static const struct {
        float width, height;
        bool shrinks;
    } sizes[] = {{1920.0f, 1080.0f, false}, {3840.0f, 2160.0f, false}, {1280.0f, 960.0f, true}};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        const float capital = sizes[s].height * 6.0f / 222.0f;
        Test_Check(frame(assets, &rec, sizes[s].width, sizes[s].height) == MOTECH_OK && rec.quads > 1 &&
                       rec.quads <= MAX_QUADS,
                   "the notice draws");
        for (int i = 1; i < rec.quads; ++i) {
            const MoTechQuad *quad = &rec.quad[i];
            const float column = floorf(quad->src.x / PITCH) * PITCH + UI_FONT_GUTTER;
            const float row = floorf(quad->src.y / PITCH) * PITCH + UI_FONT_GUTTER;
            Test_Check(quad->image == font1, "a glyph of the notice shows Font 1");
            Test_Check(quad->src.x >= column - 1e-3f && quad->src.x + quad->src.w <= column + FONT1_CELL + 1e-3f &&
                           quad->src.y >= row - 1e-3f && quad->src.y + quad->src.h <= row + FONT1_CELL + 1e-3f,
                       "a glyph samples nothing past its cell");
            Test_Check(sizes[s].shrinks ? quad->dst.h < capital && quad->dst.x >= 0.0f &&
                                              quad->dst.x + quad->dst.w <= sizes[s].width
                                        : fabsf(quad->dst.h - capital) < 1e-2f,
                       "the letters are the size of the copyright screen's, or smaller to fit");
        }
    }
    UI_Shutdown();
    UI_AssetsFree(assets);
    for (int i = 0; i < g_files; ++i)
        free(g_file[i].bytes);
    g_files = 0;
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
    for (const char *mark = ".,"; *mark; ++mark) { /* a period and a comma sit at the top of their cell */
        const int cell = *mark - 32, column = cell % (int)UI_FONT_COLUMNS, row = cell / (int)UI_FONT_COLUMNS;
        for (int y = 2; y < CELL_H; ++y)
            memset(&font_px[((size_t)(row * CELL_H + y) * UI_FONT_COLUMNS * CELL_W + (size_t)column * CELL_W) * 4u], 0,
                   (size_t)CELL_W * 4u);
    }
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
    check_hold(assets);
    check_port_notice(assets);
    check_port_notice_font();
    check_hold_sweep(assets);

    UI_Shutdown();
    UI_AssetsFree(assets);
    return 0;
}
