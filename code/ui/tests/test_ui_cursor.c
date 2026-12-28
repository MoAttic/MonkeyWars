/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_cursor.c
 * @brief The menu cursor: the pack images of the ui_cursorStyle style are filtered down by area into hardware cursors sized
 *        by the picture on screen with the tip at a sixteenth of the side, hover swaps them, a style change, a mod layer
 *        and a pack generation change make them again and the off style gives SDL its default cursor back.
 */
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "../ui_cursor.h"
#include "../../../tests/source_tree.h"
#include "fake_cursors.h"

enum { ART = UI_CURSOR_ART_SIDE, ART_BYTES = ART * ART * 4, DESIGN_H = 240, SLURP_MAX = 65536 };

/**
 * Mounts the shipped asset directory and optionally a mod layer on top.
 * @param vfs The VFS to fill.
 * @param mod The mod directory, or nullptr for none.
 */
static void mount(MoTechVfs *vfs, const char *mod)
{
    motech_vfs_clear(vfs);
    Test_Check(motech_vfs_add_layer(vfs, "base", Test_SourcePath("code/assets/ui")) == MOTECH_OK, "the asset directory mounts");
    if (mod)
        Test_Check(motech_vfs_add_layer(vfs, "mod", mod) == MOTECH_OK, "the mod directory mounts");
}

/** The area filter averages what a pixel covers, weighs color by coverage and refuses what it cannot filter. */
static void check_downscale(void)
{
    /* Opaque red beside clear green, twice over: half the coverage and none of the green. */
    static const uint8_t checker[2 * 2 * 4] = {255, 0, 0, 255, 0, 255, 0, 0, 0, 255, 0, 0, 255, 0, 0, 255};
    const MoTechImage two = {2, 2, checker};
    uint8_t out[3 * 3 * 4];
    Test_Check(UI_CursorDownscale(&two, 1, out) == MOTECH_OK && out[0] == 255 && out[1] == 0 && out[2] == 0 &&
                   out[3] == 128,
               "a clear pixel lends no color");
    Test_Check(UI_CursorDownscale(&two, 2, out) == MOTECH_OK && out[0] == 255 && out[3] == 255 && out[7] == 0 &&
                   out[5] == 0,
               "the same side keeps every visible pixel");

    /* 3 to 2: each output pixel covers one and a half source pixels each way. */
    uint8_t ramp[3 * 3 * 4];
    for (int i = 0; i < 9; ++i) {
        const uint8_t gray = (uint8_t)((i % 3) * 90);
        uint8_t *pixel = &ramp[(size_t)i * 4];
        pixel[0] = pixel[1] = pixel[2] = gray;
        pixel[3] = 255;
    }
    const MoTechImage three = {3, 3, ramp};
    Test_Check(UI_CursorDownscale(&three, 2, out) == MOTECH_OK && out[0] == 30 && out[4] == 150 && out[8] == 30 &&
                   out[12] == 150 && out[3] == 255,
               "a fractional ratio blends by area");

    const MoTechImage wide = {2, 1, checker};
    memset(out, 7, sizeof out);
    Test_Check(UI_CursorDownscale(&two, 0, out) == MOTECH_ERR_INVALID &&
                   UI_CursorDownscale(&two, 3, out) == MOTECH_ERR_INVALID &&
                   UI_CursorDownscale(&wide, 1, out) == MOTECH_ERR_INVALID &&
                   UI_CursorDownscale(nullptr, 1, out) == MOTECH_ERR_INVALID &&
                   UI_CursorDownscale(&two, 1, nullptr) == MOTECH_ERR_INVALID && out[0] == 7,
               "no upscale, no oblong image and no missing argument");
}

/** The side a picture of a height takes. */
static int side_of(double height)
{
    const double scale = fmax(floor(height / DESIGN_H + 0.5), 1.0);
    return (int)fmin(scale * 16.0, ART);
}

/**
 * Checks one state at one size.
 * @param size The matrix row.
 * @param hovering Which image to expect.
 */
static void check_state(const TestMatrixSize *size, bool hovering)
{
    static uint8_t want[ART_BYTES];
    const MoTechCursorSet *set = UI_CursorImages(UI_CURSOR_PLASMA);
    const int side = side_of(size->height);
    UI_CursorPointerSet(10.0f, 10.0f, true, false);
    UI_CursorPictureSet((float)size->height);
    Test_Check(UI_CursorApply(DESIGN_H, hovering) == MOTECH_OK, size->label);
    const FakeCursor *shown = fake_cursor_shown();
    Test_Check(shown && shown->live && shown->side == side, "the cursor has the side of the picture height");
    Test_Check(shown->hot_x == side / 16 && shown->hot_y == side / 16, "the tip is a sixteenth of the side in");
    Test_Check(UI_CursorDownscale(hovering ? &set->hover : &set->normal, side, want) == MOTECH_OK &&
                   memcmp(shown->rgba, want, (size_t)side * (size_t)side * 4u) == 0,
               "SDL got the filtered image of the state");
}

/** Hover swaps two made cursors, and a new height makes both again and frees the old ones. */
static void check_swaps(void)
{
    UI_CursorPointerSet(10.0f, 10.0f, true, false);
    UI_CursorPictureSet(1080.0f);
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK, "the normal cursor");
    const FakeCursor *normal = fake_cursor_shown();
    Test_Check(normal && normal->side == 80 && normal->hot_x == 5, "1080 lines take 80 pixels with the tip at 5");
    const int created = fake_cursors.created, sets = fake_cursors.sets;
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK && fake_cursors.sets == sets, "an unchanged state is kept");
    Test_Check(UI_CursorApply(DESIGN_H, true) == MOTECH_OK && fake_cursor_shown() != normal, "hover swaps");
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK && fake_cursor_shown() == normal, "and swaps back");
    Test_Check(fake_cursors.created == created, "a swap makes nothing");
    UI_CursorPictureSet(2160.0f);
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK && fake_cursor_shown()->side == ART &&
                   fake_cursor_shown()->hot_x == 8 && fake_cursor_shown()->hot_y == 8,
               "the largest cursor is the art with its tip at 8, 8");
    Test_Check(fake_cursors.created == created + 2 && fake_cursors.destroyed == created, "the old pair is freed");

    fake_cursors.refuse = true;
    UI_CursorPictureSet(480.0f);
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_ERR_IO && !fake_cursor_shown(), "a refused cursor is reported");
    Test_Check(fake_cursors.destroyed == fake_cursors.created, "and none is left behind");
    fake_cursors.refuse = false;
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK && fake_cursor_shown()->side == 32, "the next one is made");
}

/**
 * Checks that SDL holds the filtered normal image of a style at 1080 lines.
 * @param style The style with art.
 * @return True when it does.
 */
static bool shows_style(UiCursorStyle style)
{
    static uint8_t want[ART_BYTES];
    const MoTechCursorSet *set = UI_CursorImages(style);
    const FakeCursor *shown = fake_cursor_shown();
    return set && shown && shown->side == 80 && shown->hot_x == 5 && shown->hot_y == 5 &&
           UI_CursorDownscale(&set->normal, 80, want) == MOTECH_OK && memcmp(shown->rgba, want, (size_t)80 * 80 * 4) == 0;
}

/** ui_cursorStyle, capture and an absent pointer give SDL its default cursor back. */
static void check_toggle(MoTechCvarRegistry *cvars)
{
    UI_CursorPointerSet(10.0f, 10.0f, true, false);
    UI_CursorPictureSet(1080.0f);
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK && shows_style(UI_CURSOR_PLASMA), "0 is the plasma sight");
    const int before = fake_cursors.created;
    Test_Check(motech_cvar_set(cvars, UI_CURSOR_CVAR, "1") == MOTECH_OK, "ui_cursorStyle picks the Tek Bow");
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK && shows_style(UI_CURSOR_TEKBOW),
               "the next frame shows the broadhead");
    Test_Check(fake_cursors.created == before + 2 && fake_cursors.destroyed == before, "and frees the old pair");
    Test_Check(motech_cvar_set(cvars, UI_CURSOR_CVAR, "3") == MOTECH_OK &&
                   UI_CursorApply(DESIGN_H, false) == MOTECH_ERR_INVALID,
               "a value that is no style is refused");
    Test_Check(motech_cvar_set(cvars, UI_CURSOR_CVAR, "1") == MOTECH_OK, "back to the Tek Bow");
    const int created = fake_cursors.created;
    Test_Check(motech_cvar_set(cvars, UI_CURSOR_CVAR, "2") == MOTECH_OK, "ui_cursorStyle turns off");
    Test_Check(UI_CursorApply(DESIGN_H, true) == MOTECH_OK && !fake_cursor_shown(), "off leaves the system cursor");
    const int sets = fake_cursors.sets;
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK && fake_cursors.sets == sets, "and sets it once");
    Test_Check(motech_cvar_set(cvars, UI_CURSOR_CVAR, "1") == MOTECH_OK, "ui_cursorStyle turns on");
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK && shows_style(UI_CURSOR_TEKBOW), "on shows ours again");
    UI_CursorPointerSet(10.0f, 10.0f, true, true);
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK && !fake_cursor_shown(), "captured leaves the system cursor");
    UI_CursorPointerSet(10.0f, 10.0f, true, false);
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK && fake_cursor_shown(), "released shows ours");
    UI_CursorPointerSet(10.0f, 10.0f, false, false);
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK && !fake_cursor_shown(), "no pointer, the system cursor");
    Test_Check(fake_cursors.created == created, "no toggle makes a cursor again");
    UI_CursorPointerSet(10.0f, 10.0f, true, false);
    Test_Check(motech_cvar_set(cvars, UI_CURSOR_CVAR, "0") == MOTECH_OK &&
                   UI_CursorApply(DESIGN_H, false) == MOTECH_OK && shows_style(UI_CURSOR_PLASMA),
               "back to the plasma sight");
}

/** A pointer that is no finite number is no pointer, and a bad height or missing output is refused. */
static void check_invalid_pointer(void)
{
    static const float bad[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        float x = -1.0f, y = -1.0f;
        UI_CursorPictureSet(1080.0f);
        UI_CursorPointerSet(bad[i], 10.0f, true, false);
        Test_Check(!UI_CursorPointerGet(&x, &y), "a bad column is no pointer");
        Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK && !fake_cursor_shown(), "and shows the system cursor");
        UI_CursorPointerSet(10.0f, bad[i], true, false);
        Test_Check(!UI_CursorPointerGet(&x, &y) && x == -1.0f && y == -1.0f, "a bad row is no pointer and writes nothing");
        UI_CursorPointerSet(10.0f, 10.0f, true, false);
        Test_Check(UI_CursorApply(bad[i], false) == MOTECH_ERR_INVALID, "a design height that is no number has no scale");
        UI_CursorPictureSet(bad[i]);
        Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_ERR_INVALID, "a picture height that is no number has none");
    }
    UI_CursorPictureSet(0.0f);
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_ERR_INVALID, "a zero height has no scale");
    float y = 0.0f;
    Test_Check(!UI_CursorPointerGet(nullptr, &y) && !UI_CursorPointerGet(&y, nullptr), "a missing output is refused");
}

/**
 * Copies a shipped texture over the mod cursor.
 * @param name The texture file under textures/ui.
 * @param file The mod file to write.
 */
static void copy_texture(const char *name, const char *file)
{
    char source[512];
    const int length = snprintf(source, sizeof source, "%s/textures/ui/%s", Test_SourcePath("code/assets/ui"), name);
    Test_Check(length >= 0 && (size_t)length < sizeof source, "the path fits");
    static unsigned char bytes[SLURP_MAX];
    FILE *in = fopen(source, "rb");
    Test_Check(in != nullptr, "the texture opens");
    const size_t size = fread(bytes, 1, sizeof bytes, in);
    Test_Check(size < sizeof bytes && fclose(in) == 0, "the texture is read whole");
    FILE *out = fopen(file, "wb");
    Test_Check(out && fwrite(bytes, 1, size, out) == size && fclose(out) == 0, "the mod cursor is written");
}

/** A mod layer overrides an image, a pack generation change makes the cursors again and a bad file keeps the old ones. */
static void check_mod(MoTechVfs *vfs)
{
    static const char mod[] = "ui_cursor_mod_scratch";
    static const char textures[] = "ui_cursor_mod_scratch/textures";
    static const char dir[] = "ui_cursor_mod_scratch/textures/ui";
    static const char file[] = "ui_cursor_mod_scratch/textures/ui/cursor.png";
    Test_Check(mkdir(mod, 0755) == 0 || errno == EEXIST, "the mod directory is made");
    Test_Check(mkdir(textures, 0755) == 0 || errno == EEXIST, "textures folder");
    Test_Check(mkdir(dir, 0755) == 0 || errno == EEXIST, "ui folder");
    copy_texture("cursor_hover.png", file);

    static uint8_t before[ART_BYTES];
    memcpy(before, UI_CursorImages(UI_CURSOR_PLASMA)->normal.rgba, sizeof before);
    UI_CursorPointerSet(10.0f, 10.0f, true, false);
    UI_CursorPictureSet(1080.0f);
    bool reloaded = true;
    Test_Check(UI_CursorSync(&reloaded) == MOTECH_OK && !reloaded, "the same generation keeps the images");
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK, "the cursor before the mod");
    const int created = fake_cursors.created;

    mount(vfs, mod);
    Test_Check(UI_CursorSync(&reloaded) == MOTECH_OK && reloaded, "a pack generation change reloads");
    const MoTechCursorSet *set = UI_CursorImages(UI_CURSOR_PLASMA);
    Test_Check(memcmp(set->normal.rgba, set->hover.rgba, ART_BYTES) == 0, "the mod layer overrides the normal image");
    Test_Check(memcmp(set->normal.rgba, before, ART_BYTES) != 0, "the image changed");
    Test_Check(!fake_cursor_shown() && fake_cursors.destroyed == created, "the old cursors are freed");
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK && fake_cursors.created == created + 2,
               "the new images make new cursors");

    mount(vfs, nullptr);
    Test_Check(UI_CursorSync(&reloaded) == MOTECH_OK && reloaded, "dropping the mod reloads");
    Test_Check(memcmp(UI_CursorImages(UI_CURSOR_PLASMA)->normal.rgba, before, ART_BYTES) == 0, "the base image is back");

    FILE *out = fopen(file, "wb");
    Test_Check(out && fputs("not a png", out) >= 0 && fclose(out) == 0, "the broken file is written");
    mount(vfs, mod);
    Test_Check(UI_CursorSync(&reloaded) != MOTECH_OK && !reloaded, "a broken image is refused");
    Test_Check(memcmp(UI_CursorImages(UI_CURSOR_PLASMA)->normal.rgba, before, ART_BYTES) == 0, "the old image stays");
    copy_texture("button.png", file);
    mount(vfs, mod);
    Test_Check(UI_CursorSync(&reloaded) == MOTECH_ERR_FORMAT && !reloaded, "an image of another size is refused");
    Test_Check(UI_CursorLoad(vfs) == MOTECH_ERR_FORMAT, "by a load too");
    Test_Check(memcmp(UI_CursorImages(UI_CURSOR_PLASMA)->normal.rgba, before, ART_BYTES) == 0, "and the old image stays");

    Test_Check(remove(file) == 0 && rmdir(dir) == 0 && rmdir(textures) == 0 && rmdir(mod) == 0,
               "the mod files are removed");
}

int main(void)
{
    MoTechVfs *vfs = motech_vfs_create();
    Test_Check(vfs != nullptr, "the VFS is created");
    motech_vfs_set_fs(vfs, motech_fs_host());
    mount(vfs, nullptr);
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(cvars && motech_cvar_register(cvars, UI_CURSOR_CVAR, "0", 0), "ui_cursorStyle registers");

    check_downscale();

    /* No image yet and no registry: a present pointer is refused, an absent one is fine. */
    Test_Check(UI_CursorImages(UI_CURSOR_PLASMA) == nullptr && UI_CursorImages(UI_CURSOR_TEKBOW) == nullptr,
               "nothing is loaded at first");
    Test_Check(UI_CursorSync(nullptr) == MOTECH_ERR_CONTRACT, "a sync before the load is refused");
    UI_CursorPointerSet(10.0f, 10.0f, false, false);
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK, "no pointer, nothing to do");
    UI_CursorPointerSet(10.0f, 10.0f, true, false);
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_ERR_CONTRACT, "an unbound registry is refused");
    UI_CursorBind(cvars);
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_ERR_CONTRACT, "an unloaded cursor is refused");

    Test_Check(UI_CursorLoad(vfs) == MOTECH_OK, "every shipped image loads");
    const MoTechCursorSet *set = UI_CursorImages(UI_CURSOR_PLASMA);
    Test_Check(set->normal.width == ART && set->normal.height == ART, "the normal image is 128x128");
    Test_Check(set->hover.width == ART && set->hover.height == ART, "the hover image is 128x128");
    Test_Check(memcmp(set->normal.rgba, set->hover.rgba, ART_BYTES) != 0, "the two states differ");
    const size_t tip = (8u * ART + 8u) * 4u + 3u;
    Test_Check(set->normal.rgba[tip] > 0 && set->hover.rgba[tip] > 0, "both tips are drawn at 8, 8");
    const MoTechCursorSet *bow = UI_CursorImages(UI_CURSOR_TEKBOW);
    Test_Check(bow && bow->normal.width == ART && bow->normal.height == ART && bow->hover.width == ART &&
                   bow->hover.height == ART && bow->normal.rgba[tip] > 0 && bow->hover.rgba[tip] > 0,
               "the Tek Bow pair is 128x128 with both tips at 8, 8");
    Test_Check(memcmp(bow->normal.rgba, bow->hover.rgba, ART_BYTES) != 0 &&
                   memcmp(bow->normal.rgba, set->normal.rgba, ART_BYTES) != 0,
               "the styles and their states differ");
    Test_Check(UI_CursorImages(UI_CURSOR_OFF) == nullptr, "off has no art");

    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i) {
        check_state(&test_matrix_sizes[i], false);
        check_state(&test_matrix_sizes[i], true);
    }
    check_swaps();
    check_toggle(cvars);
    check_invalid_pointer();
    check_mod(vfs);

    UI_CursorPointerSet(10.0f, 10.0f, true, false);
    UI_CursorPictureSet(1080.0f);
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK && fake_cursor_shown(), "shown before the unload");
    UI_CursorUnload();
    UI_CursorUnload();
    Test_Check(!fake_cursor_shown() && fake_cursors.destroyed == fake_cursors.created,
               "unload frees every cursor and leaves the system one");
    Test_Check(UI_CursorImages(UI_CURSOR_PLASMA) == nullptr, "unload empties the cursor");
    motech_cvar_registry_destroy(cvars);
    motech_vfs_destroy(vfs);
    puts("ui_cursor: ok");
    return EXIT_SUCCESS;
}
