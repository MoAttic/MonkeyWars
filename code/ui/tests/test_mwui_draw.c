/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The draw adapter of the declarative menu (code/ui/mwui_draw.c) against the renderer UI builder. */
#include "ui/mwui_draw.h"
#include "test_check.h"
#include <string.h>

enum { FONT_IMAGE = MWUI_SKIN_COUNT - 1, MAX_VERTS = 1024, MAX_INDICES = 1536 };

static const MwuiNode k_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "title"},
    {.kind = MWUI_BUTTON, .id = 1, .text_key = "play"},
    {.kind = MWUI_BUTTON, .id = 2, .text_key = "options"},
    {.kind = MWUI_SPACER, .weight = 1.0f},
    {.kind = MWUI_SLIDER, .id = 3, .text_key = "volume"},
};
static const MwuiNode k_screen = {.kind = MWUI_PANEL, MWUI_CHILDREN(k_rows)};

static uint8_t g_pixels[68 * 64 * 4];
static R_Texture g_images[MWUI_SKIN_COUNT]; /* the skin images, then the font atlas */
static R_Vertex g_vertices[MAX_VERTS];
static uint32_t g_indices[MAX_INDICES];
static R_Material g_materials[16];
static R_Batch g_batches[64];

static void fill_images(void)
{
    const MwuiTheme *t = mwui_theme_shared();
    for (int skin = MWUI_SKIN_PANEL; skin < MWUI_SKIN_COUNT; skin++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(t, (MwuiSkin)skin);
        g_images[skin - 1] = (R_Texture){(uint32_t)spec->width, (uint32_t)spec->height, g_pixels};
    }
    g_images[FONT_IMAGE] = (R_Texture){16, 16, g_pixels};
}

static bool begin(R_UIBuilder *ui, size_t image_count)
{
    const R_UIBuffers buffers = {g_vertices, MAX_VERTS, g_indices, MAX_INDICES, g_materials, 16, g_batches, 64};
    return R_UIBegin(ui, &buffers, g_images, image_count, 640.0f, 480.0f);
}

static bool glyph(const void *context, uint32_t codepoint, uint32_t style, R_UIGlyph *out, uint32_t *image)
{
    (void)context;
    if (codepoint != 'A' || style != 1)
        return false;
    *out = (R_UIGlyph){.codepoint = codepoint, .width = 5, .height = 7, .advance = 5, .bearing_y = -7};
    *image = FONT_IMAGE;
    return true;
}

static const char *words(const void *context, const char *key)
{
    (void)context;
    return strcmp(key, "missing") == 0 ? NULL : "A";
}

static int solve(MwuiBox *boxes)
{
    return mwui_layout(&k_screen, mwui_theme_shared(), (MwuiRect){0, 0, 320, 240}, 1.0f, boxes, 16);
}

static void skins_become_quads(void)
{
    MwuiBox boxes[16];
    R_UIBuilder ui;
    fill_images();
    const int n = solve(boxes);
    const int cells = mwui_draw_cell_count(boxes, n, mwui_theme_shared(), 1.0f);
    Test_Check(cells == 9 + 9 + 9 + 3, "a panel, two buttons and a slider track take 30 cells");
    Test_Check(begin(&ui, MWUI_SKIN_COUNT - 1), "the builder begins with one image per skin");
    Test_Check(mwui_draw(&ui, boxes, n, mwui_theme_shared(), 1.0f, &(MwuiDraw){0}), "a tree with no font draws its skins");
    Test_Check(ui.mesh.vertex_count == (size_t)cells * 4 && ui.mesh.index_count == (size_t)cells * 6,
               "every cell is one quad");
    int panel = 0, button = 0, slider = 0;
    for (size_t i = 0; i < ui.mesh.material_count; i++) {
        panel |= g_materials[i].texture_index == MWUI_SKIN_PANEL - 1;
        button |= g_materials[i].texture_index == MWUI_SKIN_BUTTON - 1;
        slider |= g_materials[i].texture_index == MWUI_SKIN_SLIDER_TRACK - 1;
    }
    Test_Check(panel && button && slider, "each skin draws from its own image");
    Test_Check(mwui_draw_cell_count(NULL, 0, mwui_theme_shared(), 1.0f) == 0, "no boxes take no cells");
}

static void focus_changes_skin_and_text(void)
{
    MwuiBox boxes[16];
    R_UIBuilder ui;
    fill_images();
    const int n = solve(boxes);
    Test_Check(begin(&ui, MWUI_SKIN_COUNT - 1), "the builder begins");
    Test_Check(mwui_draw(&ui, boxes, n, mwui_theme_shared(), 1.0f, &(MwuiDraw){.focus_id = 2}), "a focused tree draws");
    int focus = 0;
    for (size_t i = 0; i < ui.mesh.material_count; i++)
        focus |= g_materials[i].texture_index == MWUI_SKIN_BUTTON_FOCUS - 1;
    Test_Check(focus, "the focused button draws from the focus skin");
    Test_Check(ui.mesh.vertex_count == 30 * 4, "the focus skin cuts the same nine cells");
}

static void text_is_drawn_from_the_table(void)
{
    MwuiBox boxes[16];
    R_UIBuilder ui;
    const R_UIFont font = {.line_height = 8, .baseline_from_top = 7, .lookup = glyph};
    const MwuiDraw draw = {.font = &font, .style = 1, .text = words};
    fill_images();
    const int n = solve(boxes);
    Test_Check(begin(&ui, MWUI_SKIN_COUNT), "the builder begins with the font atlas as well");
    Test_Check(mwui_draw(&ui, boxes, n, mwui_theme_shared(), 1.0f, &draw), "a tree with text draws");
    Test_Check(ui.mesh.vertex_count == (30 + 4) * 4, "four keyed nodes add one glyph quad each");
    MwuiNode bad[1] = {{.kind = MWUI_LABEL, .text_key = "missing"}};
    MwuiBox one[1] = {{&bad[0], {0, 0, 100, 12}, 0, 0}};
    Test_Check(begin(&ui, MWUI_SKIN_COUNT), "the builder begins again");
    Test_Check(!mwui_draw(&ui, one, 1, mwui_theme_shared(), 1.0f, &draw), "a key the table lacks is a refusal");
    Test_Check(!mwui_draw(&ui, one, 1, mwui_theme_shared(), 1.0f, &(MwuiDraw){.font = &font, .style = 1, .text = NULL}),
               "text with no table is a refusal");
}

static void refuses_what_it_cannot_draw(void)
{
    MwuiBox boxes[16];
    R_UIBuilder ui;
    fill_images();
    const int n = solve(boxes);
    const MwuiTheme *t = mwui_theme_shared();
    Test_Check(!mwui_draw(NULL, boxes, n, t, 1.0f, NULL), "no builder is a refusal");
    Test_Check(begin(&ui, MWUI_SKIN_COUNT - 1) && !mwui_draw(&ui, NULL, n, t, 1.0f, NULL), "no boxes is a refusal");
    Test_Check(!mwui_draw(&ui, boxes, n, NULL, 1.0f, NULL), "no theme is a refusal");
    Test_Check(!mwui_draw(&ui, boxes, -1, t, 1.0f, NULL), "a negative count is a refusal");
    Test_Check(begin(&ui, 1) && !mwui_draw(&ui, boxes, n, t, 1.0f, NULL), "a builder with too few skin images is a refusal");
    g_images[MWUI_SKIN_PANEL - 1].width += 1;
    Test_Check(begin(&ui, MWUI_SKIN_COUNT - 1) && !mwui_draw(&ui, boxes, n, t, 1.0f, NULL),
               "a skin image of another size than the theme's is a refusal");
    fill_images();
    const R_UIBuffers tight = {g_vertices, 8, g_indices, 12, g_materials, 16, g_batches, 64};
    Test_Check(R_UIBegin(&ui, &tight, g_images, MWUI_SKIN_COUNT - 1, 640.0f, 480.0f) &&
                   !mwui_draw(&ui, boxes, n, t, 1.0f, NULL),
               "a builder that is too small is a refusal");
}

int main(void)
{
    skins_become_quads();
    focus_changes_skin_and_text();
    text_is_drawn_from_the_table();
    refuses_what_it_cannot_draw();
    return 0;
}
