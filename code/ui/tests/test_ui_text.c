/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_text.c
 * @brief Proportional menu text and the font and wallpaper assets, over a recording renderer table and a real VFS on a
 *        scratch directory.
 */
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../../../tests/test_check.h"
#include "../menu_grade.h"
#include "../ui_assets.h"
#include "../ui_text.h"
#include "ui_test_pack.h"

enum { CELL_W = 24, CELL_H = 24, MAX_QUADS = 64 };

typedef struct Recorder {
    int quads;
    MoTechRect dst[MAX_QUADS];
    MoTechRect src[MAX_QUADS];
    MoTechColor color[MAX_QUADS];
} Recorder;

/**
 * Defines a renderer callback that has no effect and succeeds. The parameter types follow the callback.
 */
#define OK_CALLBACK(name, ...) \
    static int name(__VA_ARGS__) { return MOTECH_OK; } \
    static_assert(true)

OK_CALLBACK(ok_begin, void *, uint32_t, uint32_t);
OK_CALLBACK(ok_clear, void *, MoTechColor);
OK_CALLBACK(ok_view, void *, MoTechViewport);
OK_CALLBACK(ok_cam, void *, const MoTechCamera *);
OK_CALLBACK(ok_slice, void *, const MoTech9Slice *);
OK_CALLBACK(ok_mesh, void *, const MoTechMesh *);
OK_CALLBACK(ok_end, void *);
OK_CALLBACK(ok_reload, void *);

/**
 * Records one text quad.
 * @param s the recorder
 * @param q the quad
 * @return MOTECH_OK
 */
static int record_quad(void *s, const MoTechQuad *q)
{
    Recorder *r = s;
    if (r->quads < MAX_QUADS) {
        r->dst[r->quads] = q->dst;
        r->src[r->quads] = q->src;
        r->color[r->quads] = q->color;
    }
    r->quads++;
    return MOTECH_OK;
}

/**
 * Answers a readback with success.
 * @param s the s
 * @param o the o
 * @param c the c
 * @param w the w
 * @param h the h
 * @return MOTECH_OK
 */
static int ok_read(void *s, uint8_t *o, size_t c, uint32_t *w, uint32_t *h)
{
    (void)s; (void)o; (void)c; (void)w; (void)h;
    return MOTECH_OK;
}

/**
 * Builds the renderer table over a recorder.
 * @param rec the recorder
 * @return the table
 */
static MoTechRendererApi api_of(Recorder *rec)
{
    return (MoTechRendererApi){rec,     ok_begin, ok_clear, ok_view, ok_cam, record_quad,
                               ok_slice, ok_mesh,  ok_end,   ok_read, ok_reload};
}

/**
 * Builds the test widths: 14 columns for a letter, 6 for an I, 0 for a space.
 * @param widths the table
 */
static void test_widths(uint8_t widths[UI_FONT_COUNT])
{
    ui_test_widths_fill(widths, 14);
    widths[' ' - UI_FONT_FIRST] = 0;
    widths['I' - UI_FONT_FIRST] = 6;
    widths['i' - UI_FONT_FIRST] = 6;
}

/**
 * Writes a file of a given size into a scratch directory.
 * @param path the path
 * @param size the byte count
 * @param value the byte every position holds
 */
static void write_file(const char *path, size_t size, int value)
{
    FILE *f = fopen(path, "wb");
    Test_Check(f != nullptr, "the scratch file opens");
    for (size_t i = 0; i < size; i++)
        fputc(value, f);
    fclose(f);
}

/**
 * Checks the font init and the measure rules.
 * @param atlas the atlas
 * @param widths the widths
 */
static void check_font(const MoTechImage *atlas, const uint8_t widths[UI_FONT_COUNT])
{
    UI_Font font;
    Test_Check(UI_FontInit(&font, atlas, widths) == MOTECH_OK && font.cell_w == CELL_W && font.cell_h == CELL_H,
               "the font reads its cell size from the atlas");
    Test_Check(font.widths['I' - UI_FONT_FIRST] == 6, "the font keeps the glyph widths");
    const MoTechImage ragged = {atlas->width + 1, atlas->height, atlas->rgba};
    Test_Check(UI_FontInit(&font, &ragged, widths) == MOTECH_ERR_FORMAT, "an atlas that is not whole cells is refused");
    Test_Check(UI_FontInit(&font, atlas, nullptr) == MOTECH_ERR_INVALID, "a font without widths is refused");
    uint8_t wide[UI_FONT_COUNT];
    memcpy(wide, widths, sizeof wide);
    wide['Z' - UI_FONT_FIRST] = CELL_W + 1;
    Test_Check(UI_FontInit(&font, atlas, wide) == MOTECH_ERR_FORMAT, "a glyph wider than its cell is refused");
    Test_Check(UI_FontInit(&font, atlas, widths) == MOTECH_OK, "the font binds again");

    Test_Check(UI_TextMeasure(&font, "ILL", CELL_H) < UI_TextMeasure(&font, "MMM", CELL_H), "ILL is narrower than MMM");
    Test_Check(fabsf(UI_TextMeasure(&font, "I", CELL_H) - (6 + UI_FONT_TRACKING)) < 0.001f,
               "I keeps its full inked width plus tracking");
    Test_Check(UI_TextMeasure(&font, "AT", CELL_H) < UI_TextMeasure(&font, "AB", CELL_H), "AT is kerned");
    Test_Check(fabsf(UI_TextMeasure(&font, "AT", CELL_H) - ((14 + 2) * 0.8f + (14 + 2))) < 0.001f,
               "AT is the A advance times 0.8 plus the T advance");
    Test_Check(fabsf(UI_TextMeasure(&font, "LT", CELL_H) - ((14 + 2) * 0.7f + (14 + 2))) < 0.001f,
               "LT is the L advance times 0.7 plus the T advance");
    Test_Check(UI_TextMeasure(&font, " ", CELL_H) == UI_FONT_SPACE && UI_FONT_SPACE < (float)CELL_W,
               "a space is narrower than a cell");
    Test_Check(fabsf(UI_TextMeasure(&font, "..", CELL_H) - 2.0f * (14 + UI_FONT_TRACKING)) < 0.001f,
               "dots keep their full inked width plus tracking");
    Test_Check(fabsf(UI_TextMeasure(&font, "!", CELL_H) - (14 + UI_FONT_TRACKING)) < 0.001f,
               "exclamation keeps its full inked width plus tracking");
    Test_Check(fabsf(UI_TextMeasure(&font, "M", 2.0f * CELL_H) - 2.0f * (14 + UI_FONT_TRACKING)) < 0.001f,
               "the measure scales with the glyph height without inflating M");
    Test_Check(UI_TextMeasure(&font, "", CELL_H) == 0.0f, "an empty line is 0 wide");
    Test_Check(UI_TextMeasure(&font, "caf\xC3\xA9", CELL_H) < 0.0f, "a character outside the atlas cannot be measured");
    Test_Check(UI_TextMeasure(&font, "A", 0.0f) < 0.0f && UI_TextMeasure(nullptr, "A", 1.0f) < 0.0f &&
                   UI_TextMeasure(&font, nullptr, 1.0f) < 0.0f,
               "bad arguments are negative");
}

/**
 * Checks the layout rules.
 * @param atlas the atlas
 * @param widths the widths
 */
static void check_layout(const MoTechImage *atlas, const uint8_t widths[UI_FONT_COUNT])
{
    UI_Font font;
    Test_Check(UI_FontInit(&font, atlas, widths) == MOTECH_OK, "font");
    const UI_TextBox wide = {0.0f, 0.0f, 400.0f, 20.0f};
    float left, scale, gh, top;
    Test_Check(UI_TextLayout(&font, "HELLO", wide, UI_TEXT_RIGHT, &left, &scale, &gh, &top) == MOTECH_OK &&
                   fabsf(left + UI_TextMeasure(&font, "HELLO", gh) - 400.0f) <= 0.5f,
               "right alignment ends at the box edge");
    Test_Check(fabsf(gh - 20.0f * UI_TEXT_CAPITAL) < 0.001f && left == roundf(left) && top == roundf(top),
               "a capital takes its share of the box and the origin is whole pixels");
    const float natural = scale;
    const char *long_line = "A VERY LONG LINE OF MENU TEXT THAT CANNOT FIT";
    const UI_TextBox narrow = {0.0f, 0.0f, 100.0f, 20.0f};
    Test_Check(UI_TextLayout(&font, long_line, narrow, UI_TEXT_LEFT, &left, &scale, &gh, &top) == MOTECH_OK,
               "a long line lays out");
    Test_Check(scale < natural && fabsf(gh / scale - (float)CELL_H) < 0.001f, "a long line shrinks and keeps its aspect");
    Test_Check(UI_TextMeasure(&font, long_line, gh) <= 100.01f, "a long line fits its box");
    Test_Check(top + gh <= 20.0f && top >= 0.0f, "a shrunk line stays centred inside the box");
    Test_Check(UI_TextLayout(&font, "AB", (UI_TextBox){5, 5, 5, 9}, UI_TEXT_LEFT, &left, &scale, &gh, &top) ==
                   MOTECH_ERR_INVALID,
               "an empty box is refused");
    Test_Check(UI_TextLayout(&font, "", wide, UI_TEXT_LEFT, &left, &scale, &gh, &top) == MOTECH_ERR_INVALID,
               "an empty line is refused");
    Test_Check(UI_TextLayout(&font, "caf\xC3\xA9", wide, UI_TEXT_LEFT, &left, &scale, &gh, &top) == MOTECH_ERR_FORMAT,
               "a character outside the atlas is refused");
}

/**
 * Checks the emitted quads.
 * @param atlas the atlas
 * @param widths the widths
 */
static void check_emit(const MoTechImage *atlas, const uint8_t widths[UI_FONT_COUNT])
{
    UI_Font font;
    Test_Check(UI_FontInit(&font, atlas, widths) == MOTECH_OK, "font");
    Recorder rec = {0};
    const MoTechRendererApi api = api_of(&rec);
    const MoTechColor white = {255, 255, 255, 255};
    const UI_TextBox box = {3.3f, 0.0f, 303.3f, 40.0f};
    Test_Check(UI_TextEmit(&font, &api, "AB I", box, UI_TEXT_LEFT, white) == MOTECH_OK, "a line draws");
    Test_Check(rec.quads == 3, "a blank draws no quad");
    Test_Check(rec.src[0].w == 14.0f && rec.src[2].w == 6.0f && rec.src[2].h == (float)CELL_H,
               "each quad samples the inked columns of its glyph");
    Test_Check(rec.dst[2].w < rec.dst[0].w, "the I quad is narrower than a letter");
    for (int i = 0; i < rec.quads; i++)
        Test_Check(rec.dst[i].x == roundf(rec.dst[i].x) && rec.dst[i].y == roundf(rec.dst[i].y),
                   "quad origins are whole target pixels");
    Test_Check(rec.dst[1].x > rec.dst[0].x + rec.dst[0].w, "tracking leaves a gap between glyphs");
    Test_Check(rec.dst[2].x > rec.dst[1].x + rec.dst[1].w + 2.0f, "the space advances the pen");

    /* Narrow I glyphs never collide with the glyph that follows in VIDEO or ANTIALIASING. */
    const char *words_with_i[] = {"VIDEO", "ANTIALIASING"};
    for (int w = 0; w < 2; w++) {
        rec.quads = 0;
        Test_Check(UI_TextEmit(&font, &api, words_with_i[w], box, UI_TEXT_LEFT, white) == MOTECH_OK, "word draws");
        for (int i = 0; i + 1 < rec.quads; i++)
            Test_Check(rec.dst[i + 1].x >= rec.dst[i].x + rec.dst[i].w - 0.5f,
                       "consecutive glyphs including I never overlap");
    }

    /* The gold gradient: one glyph is cut into bands of whole pixels that run from the top color to the bottom color, and
     * together the bands cover the whole glyph with no gap and no overlap. */
    rec.quads = 0;
    const MoTechColor gold_top = {255, 244, 176, 255};
    const MoTechColor gold_foot = {234, 164, 24, 255};
    Test_Check(UI_TextEmitGradient(&font, &api, "A", box, UI_TEXT_LEFT, gold_top, gold_foot) == MOTECH_OK,
               "a gradient line draws");
    Test_Check(rec.quads > 1 && rec.quads <= (int)UI_TEXT_BANDS_MAX, "a glyph is cut into bands");
    Test_Check(rec.color[0].g > rec.color[rec.quads - 1].g && rec.color[0].b > rec.color[rec.quads - 1].b,
               "the top band is lighter than the bottom band");
    Test_Check(rec.color[0].r >= rec.color[rec.quads - 1].r, "the gradient only darkens toward the foot");
    for (int i = 0; i + 1 < rec.quads; i++) {
        Test_Check(rec.dst[i].y == roundf(rec.dst[i].y), "band edges are whole target pixels");
        Test_Check(fabsf(rec.dst[i].y + rec.dst[i].h - rec.dst[i + 1].y) < 0.001f, "bands meet with no gap and no overlap");
        Test_Check(fabsf(rec.src[i].y + rec.src[i].h - rec.src[i + 1].y) < 0.001f, "source bands meet");
        Test_Check(rec.color[i].g >= rec.color[i + 1].g, "the green falls band by band");
    }
    Test_Check(fabsf(rec.dst[rec.quads - 1].y + rec.dst[rec.quads - 1].h - (rec.dst[0].y + 24.8f)) < 0.6f,
               "the bands add up to the glyph height");
    Test_Check(fmodf(rec.src[0].y, (float)CELL_H) == 0.0f &&
                   fabsf(rec.src[rec.quads - 1].y + rec.src[rec.quads - 1].h - (rec.src[0].y + (float)CELL_H)) < 0.001f,
               "the source bands span the whole cell");
    rec.quads = 0;
    Test_Check(UI_TextEmitGradient(&font, &api, "A", box, UI_TEXT_LEFT, white, white) == MOTECH_OK && rec.quads == 1,
               "two equal colors draw one quad a glyph");
    Test_Check(UI_TextColorMix(gold_top, gold_foot, 0.0f).g == gold_top.g &&
                   UI_TextColorMix(gold_top, gold_foot, 1.0f).g == gold_foot.g,
               "the mix is exact at both ends");

    rec.quads = 0;
    Test_Check(UI_TextEmit(&font, &api, "caf\xC3\xA9", box, UI_TEXT_LEFT, white) == MOTECH_ERR_FORMAT && rec.quads == 0,
               "a character outside the atlas draws nothing");
    Test_Check(UI_TextEmit(&font, &api, "", box, UI_TEXT_LEFT, white) == MOTECH_OK && rec.quads == 0,
               "an empty line draws nothing");
    Test_Check(UI_TextEmit(nullptr, &api, "A", box, UI_TEXT_LEFT, white) == MOTECH_ERR_INVALID, "no font is refused");
}

/**
 * Checks the widths file reader against a scratch directory.
 */
static void check_widths_file(void)
{
    char dir[] = "ui_test_widths_XXXXXX";
    Test_Check(mkdtemp(dir) != nullptr, "the scratch directory is made");
    char path[160];
    snprintf(path, sizeof path, "%s/data", dir);
    Test_Check(mkdir(path, 0700) == 0, "data dir");

    MoTechVfs *vfs = motech_vfs_create();
    motech_vfs_set_fs(vfs, motech_fs_posix());
    Test_Check(vfs && motech_vfs_add_layer(vfs, "scratch", dir) == MOTECH_OK, "the scratch mounts");
    uint8_t widths[UI_FONT_COUNT];
    ui_test_widths_fill(widths, 0xEE);
    Test_Check(UI_AssetsFontWidths(vfs, widths) == MOTECH_ERR_NOT_FOUND, "a missing widths file fails");
    Test_Check(widths[0] == 0xEE, "a failed read writes nothing");

    snprintf(path, sizeof path, "%s/%s", dir, UI_FONT_WIDTHS_PATH);
    write_file(path, UI_FONT_COUNT - 1, 5);
    Test_Check(UI_AssetsFontWidths(vfs, widths) == MOTECH_ERR_FORMAT, "a short widths file is refused");
    write_file(path, UI_FONT_COUNT + 1, 5);
    Test_Check(UI_AssetsFontWidths(vfs, widths) == MOTECH_ERR_FORMAT, "a long widths file is refused");
    write_file(path, UI_FONT_COUNT, 5);
    Test_Check(UI_AssetsFontWidths(vfs, widths) == MOTECH_OK && widths[0] == 5 && widths[UI_FONT_COUNT - 1] == 5,
               "a whole widths file reads");
    Test_Check(UI_AssetsFontWidths(nullptr, widths) == MOTECH_ERR_INVALID, "no vfs is refused");

    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsLoad(vfs, mwui_theme_shared(), &assets) != MOTECH_OK && !assets,
               "a load over a pack with no skins fails and returns nothing");
    motech_vfs_destroy(vfs);
    remove(path);
    snprintf(path, sizeof path, "%s/data", dir);
    rmdir(path);
    rmdir(dir);
}

/**
 * Checks that borrowed assets hold the two wallpaper images and refuse a hole.
 * @param atlas the atlas
 * @param widths the widths
 */
static void check_art(const MoTechImage *atlas, const uint8_t widths[UI_FONT_COUNT])
{
    const MwuiTheme *theme = mwui_theme_shared();
    static uint8_t *skin_px[MWUI_SKIN_COUNT];
    MoTechImage skins[MWUI_SKIN_COUNT];
    memset(skins, 0, sizeof skins);
    for (int i = MWUI_SKIN_PANEL; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)i);
        skin_px[i] = calloc((size_t)spec->width * (size_t)spec->height, 4);
        Test_Check(skin_px[i] != nullptr, "skin pixels");
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, skin_px[i]};
    }
    static uint8_t rock_px[4 * 2 * 2], inset_px[4];
    MoTechImage art[UI_ART_COUNT] = {{2, 2, rock_px}, {1, 1, inset_px}};
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, atlas, widths, art, &assets) == MOTECH_OK && assets, "assets wrap borrowed images");
    const MoTechImage *rock = UI_AssetsBackdrop(assets, UI_ART_ROCK);
    const MoTechImage *inset = UI_AssetsBackdrop(assets, UI_ART_ROCK_INSET);
    Test_Check(rock && rock->rgba == rock_px && rock->width == 2, "the rock is the first art");
    Test_Check(inset && inset->rgba == inset_px && inset->width == 1, "the inset is the second art");
    Test_Check(UI_AssetsBackdrop(assets, UI_ART_COUNT) == nullptr && UI_AssetsBackdrop(nullptr, UI_ART_ROCK) == nullptr,
               "an art out of range has no image");
    const UI_Font *font = UI_AssetsFont(assets);
    Test_Check(font && font->widths['I' - UI_FONT_FIRST] == 6, "the assets font carries the widths");
    UI_AssetsFree(assets);

    /* Seam bridging: a bright green vertical stripe at x=18 on the rock edge is interpolated across the band. */
    enum { RW = 284, RH = 183, IW = 67, IH = 73 };
    uint8_t *big_rock = malloc((size_t)RW * RH * 4u);
    uint8_t *big_inset = malloc((size_t)IW * IH * 4u);
    Test_Check(big_rock && big_inset, "rock seam buffers allocate");
    for (size_t i = 0; i < (size_t)RW * RH; i++) {
        big_rock[i * 4 + 0] = 60;
        big_rock[i * 4 + 1] = 48;
        big_rock[i * 4 + 2] = 36;
        big_rock[i * 4 + 3] = 255;
    }
    for (int y = 110; y < RH; y++) {
        uint8_t *p = big_rock + ((size_t)y * RW + 17) * 4u;
        p[0] = 0; p[1] = 255; p[2] = 0; p[3] = 255;
    }
    for (size_t i = 0; i < (size_t)IW * IH; i++) {
        big_inset[i * 4 + 0] = 60;
        big_inset[i * 4 + 1] = 48;
        big_inset[i * 4 + 2] = 36;
        big_inset[i * 4 + 3] = 255;
    }
    MoTechImage seam_art[UI_ART_COUNT] = {{RW, RH, big_rock}, {IW, IH, big_inset}};
    UI_Assets *bridged = nullptr;
    Test_Check(UI_AssetsBorrow(skins, atlas, widths, seam_art, &bridged) == MOTECH_OK && bridged, "bridged assets build");
    const MoTechImage *rock_out = UI_AssetsRock(bridged);
    const MoTechImage *vig_out = UI_AssetsVignette(bridged);
    Test_Check(rock_out && rock_out->width == RW && rock_out->height == RH, "bridged rock keeps its size");
    Test_Check(vig_out && vig_out->width == 256 && vig_out->height == 144, "smooth vignette texture builds");
    const uint8_t *seam_px = rock_out->rgba + ((size_t)140 * RW + 17) * 4u;
    /* the whole stone takes the menu grade, so a bridged pixel is the grade of its neighbours, never the seam's green */
    uint8_t graded[3] = {60, 48, 36};
    menu_grade_rgb(graded);
    Test_Check(seam_px[0] == graded[0] && seam_px[1] == graded[1] && seam_px[2] == graded[2],
               "green seam at x=17 is bridged cleanly");
    UI_AssetsFree(bridged);
    free(big_rock);
    free(big_inset);

    art[UI_ART_ROCK_INSET].rgba = nullptr;
    UI_Assets *refused = nullptr;
    Test_Check(UI_AssetsBorrow(skins, atlas, widths, art, &refused) == MOTECH_ERR_NOT_FOUND && !refused,
               "an art with no pixels is refused and nothing stands in for it");
    for (int i = 0; i < MWUI_SKIN_COUNT; i++)
        free(skin_px[i]);
}

/**
 * Runs the text and assets checks.
 * @return 0 when every check passes
 */
int main(void)
{
    static uint8_t font_px[(UI_FONT_COLUMNS * CELL_W) * (UI_FONT_ROWS * CELL_H) * 4];
    memset(font_px, 255, sizeof font_px);
    const MoTechImage atlas = {UI_FONT_COLUMNS * CELL_W, UI_FONT_ROWS * CELL_H, font_px};
    uint8_t widths[UI_FONT_COUNT];
    test_widths(widths);
    check_font(&atlas, widths);
    check_layout(&atlas, widths);
    check_emit(&atlas, widths);
    check_widths_file();
    check_art(&atlas, widths);
    return 0;
}
