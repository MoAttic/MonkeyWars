/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_cursor.c
 * @brief The menu cursor: both pack images draw at an exact integer scale on every matrix size, a mod layer overrides them,
 *        a pack generation change swaps the image, a point mapped from the window takes the tip and ui_menuCursor off leaves
 *        the system cursor.
 */
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "motech/pointer.h"

#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "../ui_cursor.h"

enum { IMAGE_SIDE = 16, DESIGN_H = 240, SLURP_MAX = 65536 };

static struct {
    int draws;
    MoTechQuad quad;
} rec;

/**
 * Records the cursor quad.
 * @param self Unused.
 * @param quad The quad drawn.
 * @return MOTECH_OK
 */
static int record_quad(void *self, const MoTechQuad *quad)
{
    (void)self;
    ++rec.draws;
    rec.quad = *quad;
    return MOTECH_OK;
}

static const MoTechRendererApi renderer = {.draw_quad = record_quad};

/**
 * Mounts the shipped asset directory and optionally a mod layer on top.
 * @param vfs The VFS to fill.
 * @param mod The mod directory, or nullptr for none.
 */
static void mount(MoTechVfs *vfs, const char *mod)
{
    motech_vfs_clear(vfs);
    Test_Check(motech_vfs_add_layer(vfs, "base", UI_ASSET_DIR) == MOTECH_OK, "the asset directory mounts");
    if (mod)
        Test_Check(motech_vfs_add_layer(vfs, "mod", mod) == MOTECH_OK, "the mod directory mounts");
}

/**
 * Draws one frame of the cursor.
 * @param w Target width.
 * @param h Target height.
 * @param x Pointer column.
 * @param y Pointer row.
 * @param hovering Hover state.
 */
static void draw(unsigned w, unsigned h, float x, float y, bool hovering)
{
    (void)w;
    rec.draws = 0;
    UI_CursorPointerSet(x, y, true, false);
    Test_Check(UI_CursorEmit(&renderer, (float)h, (float)DESIGN_H, hovering) == MOTECH_OK, "the cursor draws");
}

/**
 * Checks one state at one size.
 * @param size The matrix row.
 * @param hovering Which image to expect.
 */
static void check_state(const TestMatrixSize *size, bool hovering)
{
    const MoTechCursorSet *set = UI_CursorImages();
    const unsigned third = size->width / 3u, half = size->height / 2u;
    const float x = (float)third + 0.4f;
    const float y = (float)half + 0.6f;
    draw(size->width, size->height, x, y, hovering);
    Test_Check(rec.draws == 1, size->label);
    double want = floor((double)size->height / DESIGN_H + 0.5);
    if (want < 1.0)
        want = 1.0;
    const float side = (float)(IMAGE_SIDE * want);
    Test_Check(rec.quad.dst.w == side && rec.quad.dst.h == side, "the quad is the image at the integer scale");
    Test_Check(fmodf(rec.quad.dst.w, (float)IMAGE_SIDE) == 0.0f, "the width is a whole multiple of the image");
    Test_Check(rec.quad.dst.x == floorf(x + 0.5f) && rec.quad.dst.y == floorf(y + 0.5f), "the tip sits on the pixel");
    Test_Check(rec.quad.image == (hovering ? &set->hover : &set->normal), "the image is the one of the state");
    Test_Check(rec.quad.src.w == 0.0f && rec.quad.src.h == 0.0f, "the whole image is sampled");
}

/** A window point mapped into each target takes the tip to that pixel, at the scale of the target height. */
static void check_mapped_tip(void)
{
    static const struct {
        float w, h, tip_x, tip_y, side;
    } targets[] = {
        {960.0f, 720.0f, 100.0f, 200.0f, 48.0f},
        {1920.0f, 1440.0f, 200.0f, 400.0f, 96.0f},
        {2880.0f, 2160.0f, 301.0f, 601.0f, 144.0f},
    };
    for (size_t i = 0; i < sizeof targets / sizeof targets[0]; ++i) {
        const MoTechPointerSurface surface = {1000.0f, 720.0f, targets[i].w, targets[i].h};
        MoTechPointerPoint mapped = {0.0f, 0.0f};
        Test_Check(motech_pointer_map(surface, (MoTechPointerPoint){120.2f, 200.2f}, &mapped) == MOTECH_OK,
                   "the point is on the picture");
        draw((unsigned)targets[i].w, (unsigned)targets[i].h, mapped.x, mapped.y, false);
        Test_Check(rec.draws == 1 && rec.quad.dst.x == targets[i].tip_x && rec.quad.dst.y == targets[i].tip_y,
                   "the tip is on the mapped pixel");
        Test_Check(rec.quad.dst.w == targets[i].side && rec.quad.dst.h == targets[i].side, "at the scale of the height");
    }
}

/**
 * Reads a whole file.
 * @param path File path.
 * @param size Receives the length.
 * @return The bytes, freed by the caller
 */
static unsigned char *slurp(const char *path, size_t *size)
{
    FILE *file = fopen(path, "rb");
    Test_Check(file != nullptr, "the file opens");
    unsigned char *bytes = malloc(SLURP_MAX);
    Test_Check(bytes != nullptr, "memory");
    *size = fread(bytes, 1, SLURP_MAX, file);
    Test_Check(fclose(file) == 0, "the file closes");
    return bytes;
}

/**
 * Checks that a formatted path fit its buffer.
 * @param length What snprintf returned.
 * @param capacity The buffer size.
 */
static void check_fit(int length, size_t capacity)
{
    Test_Check(length >= 0 && (size_t)length < capacity, "the path fits");
}

/** A pointer that is no finite number is no pointer, and a bad height or missing output is refused. */
static void check_invalid_pointer(void)
{
    static const float bad[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        float x = -1.0f, y = -1.0f;
        rec.draws = 0;
        UI_CursorPointerSet(bad[i], 10.0f, true, false);
        Test_Check(!UI_CursorPointerGet(&x, &y) && !UI_CursorCustomActive(), "a bad column is no pointer");
        Test_Check(UI_CursorEmit(&renderer, 1080.0f, DESIGN_H, false) == MOTECH_OK && rec.draws == 0, "and draws nothing");
        UI_CursorPointerSet(10.0f, bad[i], true, false);
        Test_Check(!UI_CursorPointerGet(&x, &y) && x == -1.0f && y == -1.0f, "a bad row is no pointer and writes nothing");
        UI_CursorPointerSet(10.0f, 10.0f, true, false);
        Test_Check(UI_CursorEmit(&renderer, bad[i], DESIGN_H, false) == MOTECH_ERR_INVALID &&
                       UI_CursorEmit(&renderer, 1080.0f, bad[i], false) == MOTECH_ERR_INVALID && rec.draws == 0,
                   "a height that is no finite number has no scale");
    }
    float y = 0.0f;
    Test_Check(!UI_CursorPointerGet(nullptr, &y) && !UI_CursorPointerGet(&y, nullptr), "a missing output is refused");
}

int main(void)
{
    MoTechVfs *vfs = motech_vfs_create();
    Test_Check(vfs != nullptr, "the VFS is created");
    motech_vfs_set_fs(vfs, motech_fs_host());
    mount(vfs, nullptr);
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(cvars && motech_cvar_register(cvars, UI_CURSOR_CVAR, "1", 0), "ui_menuCursor registers");

    /* No image yet and no registry: a present pointer is refused, an absent one draws nothing. */
    Test_Check(UI_CursorImages() == nullptr, "nothing is loaded at first");
    Test_Check(UI_CursorSync(nullptr) == MOTECH_ERR_CONTRACT, "a sync before the load is refused");
    UI_CursorPointerSet(10.0f, 10.0f, false, false);
    Test_Check(UI_CursorEmit(&renderer, 1080.0f, DESIGN_H, false) == MOTECH_OK && rec.draws == 0, "no pointer, no draw");
    UI_CursorPointerSet(10.0f, 10.0f, true, false);
    Test_Check(UI_CursorEmit(&renderer, 1080.0f, DESIGN_H, false) == MOTECH_ERR_CONTRACT, "an unbound registry is refused");
    UI_CursorBind(cvars);
    Test_Check(UI_CursorEmit(&renderer, 1080.0f, DESIGN_H, false) == MOTECH_ERR_CONTRACT, "an unloaded cursor is refused");

    Test_Check(UI_CursorLoad(vfs) == MOTECH_OK, "both shipped images load");
    const MoTechCursorSet *set = UI_CursorImages();
    Test_Check(set->normal.width == IMAGE_SIDE && set->normal.height == IMAGE_SIDE, "the normal image is 16x16");
    Test_Check(set->hover.width == IMAGE_SIDE && set->hover.height == IMAGE_SIDE, "the hover image is 16x16");
    Test_Check(memcmp(set->normal.rgba, set->hover.rgba, (size_t)IMAGE_SIDE * IMAGE_SIDE * 4u) != 0,
               "the two states differ");
    Test_Check(set->normal.rgba[3] == 255 && set->hover.rgba[3] == 255, "both tips are opaque in the corner");

    /* Both states draw at an exact integer scale on every matrix size. */
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i) {
        check_state(&test_matrix_sizes[i], false);
        check_state(&test_matrix_sizes[i], true);
    }
    check_mapped_tip();
    draw(20000, 10984, 5.0f, 5.0f, false);
    Test_Check(rec.quad.dst.w == 736.0f, "20000x10984 draws at scale 46");

    /* Off leaves the system cursor, a captured or absent pointer hides the custom one. */
    Test_Check(UI_CursorCustomActive(), "the custom cursor is the one on screen");
    Test_Check(motech_cvar_set(cvars, UI_CURSOR_CVAR, "0") == MOTECH_OK, "ui_menuCursor turns off");
    rec.draws = 0;
    Test_Check(UI_CursorEmit(&renderer, 1080.0f, DESIGN_H, true) == MOTECH_OK && rec.draws == 0, "off draws nothing");
    Test_Check(!UI_CursorCustomActive(), "off leaves the system cursor");
    Test_Check(motech_cvar_set(cvars, UI_CURSOR_CVAR, "1") == MOTECH_OK, "ui_menuCursor turns on");
    UI_CursorPointerSet(10.0f, 10.0f, true, true);
    Test_Check(UI_CursorEmit(&renderer, 1080.0f, DESIGN_H, false) == MOTECH_OK && rec.draws == 0, "captured draws nothing");
    Test_Check(!UI_CursorCustomActive(), "captured leaves the system cursor");
    UI_CursorPointerSet(10.0f, 10.0f, true, false);
    Test_Check(UI_CursorEmit(&renderer, 0.0f, DESIGN_H, false) == MOTECH_ERR_INVALID, "a zero height has no scale");
    check_invalid_pointer();

    /* A mod layer overrides the cursor image, and a pack generation change swaps it. */
    bool reloaded = true;
    Test_Check(UI_CursorSync(&reloaded) == MOTECH_OK && !reloaded, "the same generation keeps the images");
    static const char mod[] = "ui_cursor_mod_scratch";
    Test_Check(mkdir(mod, 0755) == 0 || errno == EEXIST, "the mod directory is made");
    char dir[128], file[160], source[512];
    check_fit(snprintf(dir, sizeof dir, "%s/textures", mod), sizeof dir);
    Test_Check(mkdir(dir, 0755) == 0 || errno == EEXIST, "textures folder");
    check_fit(snprintf(dir, sizeof dir, "%s/textures/ui", mod), sizeof dir);
    Test_Check(mkdir(dir, 0755) == 0 || errno == EEXIST, "ui folder");
    check_fit(snprintf(source, sizeof source, "%s/textures/ui/cursor_hover.png", UI_ASSET_DIR), sizeof source);
    size_t size = 0;
    unsigned char *bytes = slurp(source, &size);
    check_fit(snprintf(file, sizeof file, "%s/cursor.png", dir), sizeof file);
    FILE *out = fopen(file, "wb");
    Test_Check(out && fwrite(bytes, 1, size, out) == size && fclose(out) == 0, "the mod cursor is written");
    free(bytes);

    uint8_t before[IMAGE_SIDE * IMAGE_SIDE * 4];
    memcpy(before, set->normal.rgba, sizeof before);
    mount(vfs, mod);
    Test_Check(UI_CursorSync(&reloaded) == MOTECH_OK && reloaded, "a pack generation change reloads");
    set = UI_CursorImages();
    Test_Check(memcmp(set->normal.rgba, set->hover.rgba, sizeof before) == 0, "the mod layer overrides the normal image");
    Test_Check(memcmp(set->normal.rgba, before, sizeof before) != 0, "the image changed");
    draw(1920, 1080, 100.0f, 100.0f, false);
    Test_Check(rec.quad.dst.w == 80.0f && rec.quad.image == &set->normal, "the override draws at the integer scale");

    mount(vfs, nullptr);
    Test_Check(UI_CursorSync(&reloaded) == MOTECH_OK && reloaded, "dropping the mod reloads");
    Test_Check(memcmp(UI_CursorImages()->normal.rgba, before, sizeof before) == 0, "the base image is back");

    /* A mod that ships a broken cursor is refused and the old image stays. */
    out = fopen(file, "wb");
    Test_Check(out && fputs("not a png", out) >= 0 && fclose(out) == 0, "the broken file is written");
    mount(vfs, mod);
    Test_Check(UI_CursorSync(&reloaded) != MOTECH_OK && !reloaded, "a broken image is refused");
    Test_Check(memcmp(UI_CursorImages()->normal.rgba, before, sizeof before) == 0, "the old image stays");

    Test_Check(remove(file) == 0 && rmdir(dir) == 0, "the mod files are removed");
    check_fit(snprintf(dir, sizeof dir, "%s/textures", mod), sizeof dir);
    Test_Check(rmdir(dir) == 0 && rmdir(mod) == 0, "the mod folders are removed");

    UI_CursorUnload();
    Test_Check(UI_CursorImages() == nullptr, "unload empties the cursor");
    motech_cvar_registry_destroy(cvars);
    motech_vfs_destroy(vfs);
    puts("ui_cursor: ok");
    return EXIT_SUCCESS;
}
