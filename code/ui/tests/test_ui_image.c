/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Menu image parity: the native packet of a bound menu image carries the texels, tint and rectangle the guest's own
 * texture load and rectangle would draw. Checked at the packet and at the sprite list the interpreter builds from it. */
#include "ui/ui_image.h"
#include "ui/ui_submit.h"
#include "renderer/r_queue.h"
#include <math.h>
#include "renderer/r_render.h"
#include "renderer/r_texrect.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void check(int cond, const char *msg) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", msg);
        exit(1);
    }
}


int main(void) {
    /* A palette of white, red (alpha clear), and a 5551 colour: entry 2 is r 16 g 8 b 31 alpha set. */
    const uint8_t palette[6] = {0xff, 0xff, 0xf8, 0x00, 0x84, 0x3f};
    /* Two rows of four texels at stride 4: CI4 rows are two bytes, high nibble first, and a row starts every 8 bytes. */
    const uint8_t ci4[16] = {0x01, 0x21, 0, 0, 0, 0, 0, 0, 0x20, 0x01, 0, 0, 0, 0, 0, 0};
    uint8_t *rgba = UI_ImageDecode(ci4, palette, UI_PIXEL_CI4, 4, 2, 4, 2, true, false);
    check(rgba != NULL, "ci4 decodes");
    check(!memcmp(rgba, "\xff\xff\xff\xff", 4), "ci4 texel 0 is white");
    check(rgba[4] == 0 && rgba[5] == 0 && rgba[6] == 0 && rgba[7] == 0, "ci4 texel 1 has the alpha bit clear, so no colour");
    check(rgba[8] == (16 << 3 | 16 >> 2) && rgba[9] == (16 << 3 | 16 >> 2) && rgba[10] == (31 << 3 | 31 >> 2) &&
              rgba[11] == 255,
          "ci4 texel 2 widens 5 bits by repeating the top bits");
    check(rgba[16] == (16 << 3 | 16 >> 2) && rgba[16 + 3] == 255, "second row reads at its own step");
    free(rgba);
    rgba = UI_ImageDecode(ci4, palette, UI_PIXEL_CI4, 4, 2, 4, 2, false, false);
    check(rgba && rgba[7] == 255, "keep_alpha false makes every texel opaque");
    free(rgba);

    const uint8_t ci8[16] = {2, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0};
    rgba = UI_ImageDecode(ci8, palette, UI_PIXEL_CI8, 2, 2, 2, 2, true, false);
    check(rgba && rgba[0] == (16 << 3 | 16 >> 2) && rgba[12] == (16 << 3 | 16 >> 2) && rgba[4] == 255, "ci8 indexes the palette");
    free(rgba);

    /* The row fix: on the odd row the two words of the 8 byte group are swapped, so texel 5 of that row sits at byte 1
     * and texel 1 at byte 5. A 6 by 2 image, row 0 plain and row 1 swapped, decodes to the same two rows. */
    const uint8_t plain8[16] = {0, 2, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0};
    const uint8_t fixed8[16] = {0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0};
    uint8_t *want = UI_ImageDecode(plain8, palette, UI_PIXEL_CI8, 8, 2, 8, 2, true, false);
    rgba = UI_ImageDecode(fixed8, palette, UI_PIXEL_CI8, 8, 2, 8, 2, true, true);
    check(want && rgba && !memcmp(want, rgba, 8 * 2 * 4), "a swizzled image reads back the same as a plain one");
    free(want);
    free(rgba);
    want = UI_ImageDecode(plain8, palette, UI_PIXEL_CI8, 8, 2, 8, 2, true, false);
    rgba = UI_ImageDecode(fixed8, palette, UI_PIXEL_CI8, 8, 2, 8, 2, true, false);
    check(want && rgba && memcmp(want, rgba, 8 * 2 * 4) != 0, "left unswizzled the odd row reads differently");
    free(want);
    free(rgba);
    /* The swap holds across the whole rounded row, trailing bytes included: in a 10 wide CI8 row (line 16) texel 9 of
     * the odd row sits at byte 13. */
    const uint8_t plain10[32] = {0, 2, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0,
                                 0, 2, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0};
    const uint8_t fixed10[32] = {0, 2, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0,
                                 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0};
    want = UI_ImageDecode(plain10, palette, UI_PIXEL_CI8, 10, 2, 16, 2, true, false);
    rgba = UI_ImageDecode(fixed10, palette, UI_PIXEL_CI8, 10, 2, 16, 2, true, true);
    check(want && rgba && !memcmp(want, rgba, 10 * 2 * 4), "the swap holds across the whole rounded row");
    free(want);
    free(rgba);

    const uint8_t direct[4] = {0xff, 0xff, 0x00, 0x00};
    rgba = UI_ImageDecode(direct, NULL, UI_PIXEL_RGBA16, 2, 1, 2, 1, true, false);
    check(rgba && !memcmp(rgba, "\xff\xff\xff\xff\x00\x00\x00\x00", 8), "rgba16 needs no palette");
    free(rgba);
    check(UI_ImageDecode(ci8, NULL, UI_PIXEL_CI8, 2, 2, 2, 2, true, false) == NULL, "a palette image needs a palette");
    check(UI_ImageDecode(ci8, palette, UI_PIXEL_CI8, 3, 2, 2, 2, true, false) == NULL, "width past stride is refused");

    /* Combiner: the colour is 0xAARRGGBB. */
    check(UI_ImageTint(0x80102030u, true) == 0x10203080u, "primitive alpha is the packet alpha");
    check(UI_ImageTint(0x80102030u, false) == 0x102030ffu, "no primitive alpha flag draws alpha 1");
    /* The switch. The picture shape does not gate it, the draw places the packet. */
    UI_ImagesSetEnabled(false);
    check(!UI_ImagesActive(), "off by default");
    UI_ImagesSetEnabled(true);
    R_RenderSetWidescreen(false);
    check(UI_ImagesActive(), "on for a 4:3 picture");
    R_RenderSetWidescreen(true);
    check(UI_ImagesActive(), "on for a widescreen picture");
    R_RenderSetWidescreen(false);

    /* A packet for the whole 4 by 2 image drawn at 10,20 to 18,24 (twice the size). */
    UI_Image image = {.pixels = ci4,
                         .palette = palette,
                         .pixel_type = UI_PIXEL_CI4,
                         .width = 4,
                         .height = 2,
                         .stride = 4,
                         .rows = 2,
                         .mask_component = true,
                         .prim_alpha = true,
                         .color = 0xc0ffffffu,
                         .surface_w = 320.0f,
                         .surface_h = 240.0f,
                         .x0 = 10.0f,
                         .y0 = 20.0f,
                         .x1 = 18.0f,
                         .y1 = 24.0f,
                         .u0 = 0.0f,
                         .v0 = 0.0f,
                         .u1 = 1.0f,
                         .v1 = 1.0f};
    R_TexRect rect;
    check(UI_ImageRect(&image, &rect), "packet built");
    check(rect.left == 40 && rect.top == 80 && rect.right == 72 && rect.bottom == 96, "edges in quarter pixels");
    check(rect.s == 0 && rect.t == 0, "texture starts at the corner");
    check(rect.dsdx == 512 && rect.dtdy == 512, "half a texel a pixel at twice the size");
    check(rect.rgba == 0xffffffc0u, "tint carries the primitive alpha");
    check((rect.flags & R_RECT_FILTER_LINEAR) != 0, "menu art is bilinear");
    R_Texture texture;
    check(R_TextureStoreGet(rect.texture, &texture) && texture.width == 4 && texture.height == 2,
          "the registered texture is the whole image");

    UI_Image mirrored = image;
    mirrored.u0 = 1.0f;
    mirrored.u1 = 0.0f;
    R_TexRect reversed;
    check(UI_ImageRect(&mirrored, &reversed) && reversed.dsdx == -512,
          "horizontal mirroring keeps a signed texture step");

    /* The same packet becomes a sprite list the renderer draws. */
    R_Sprite sprite = {.texture = rect.texture,
                               .left = rect.left / 4.0f,
                               .top = rect.top / 4.0f,
                               .right = rect.right / 4.0f,
                               .bottom = rect.bottom / 4.0f,
                               .u0 = 0.0f,
                               .v0 = 0.0f,
                               .u1 = rect.dsdx / 1024.0f * (rect.right - rect.left) / 4.0f,
                               .v1 = rect.dtdy / 1024.0f * (rect.bottom - rect.top) / 4.0f,
                               .r = 255,
                               .g = 255,
                               .b = 255,
                               .a = 192,
                               .linear = true,
                               .ref_width = 320,
                               .ref_height = 240};
    R_RenderScratch scratch = {0};
    R_CommandList list = {0};
    check(R_RenderBuildSpriteList(&sprite, 640, 480, &scratch, &list, NULL), "sprite list builds");
    check(R_Validate(&list) && list.pass_count == 1, "sprite list is valid");
    R_Free(&list);
    R_RenderScratchRelease(&scratch);

    /* A rectangle in a 284 by 222 menu surface is carried over by its share of the surface: the whole surface is the
     * whole 320 by 240 reference. */
    image.surface_w = 284.0f;
    image.surface_h = 222.0f;
    image.x0 = 0.0f;
    image.y0 = 0.0f;
    image.x1 = 284.0f;
    image.y1 = 222.0f;
    check(UI_ImageRect(&image, &rect), "packet for a menu surface built");
    check(rect.left == 0 && rect.top == 0 && rect.right == 320 * 4 && rect.bottom == 240 * 4,
          "the whole menu surface is the whole reference");
    /* Unset surface dimensions fail fast instead of silently falling back to 320x240. */
    image.surface_w = 0.0f;
    image.surface_h = 240.0f;
    check(!UI_ImageRect(&image, &rect), "unset surface_w is refused");
    image.surface_w = 320.0f;
    image.surface_h = 0.0f;
    check(!UI_ImageRect(&image, &rect), "unset surface_h is refused");
    image.surface_w = 320.0f;
    image.surface_h = 240.0f;
    image.x0 = 10.0f;
    image.y0 = 20.0f;
    image.x1 = 18.0f;
    image.y1 = 24.0f;

    /* Refusals leave the guest rectangle. */
    image.x1 = image.x0;
    check(!UI_ImageRect(&image, &rect), "an empty rectangle is refused");
    image.x1 = 5000.0f;
    check(!UI_ImageRect(&image, &rect), "an edge past 12 bits is refused");
    /* The under image fills the clear texels of its window and nothing else: a 4 by 3 image with clear texels at (1,1),
     * (2,1) and (0,0), under a 2 by 2 image at (1,1) whose texels are opaque but the last, which is clear. */
    {
        uint8_t base[4 * 3 * 4], under[2 * 2 * 4];
        memset(base, 200, sizeof base);
        memset(under, 0, sizeof under);
        for (int i = 0; i < 4; ++i)
            under[i * 4] = (uint8_t)(10 + i), under[i * 4 + 3] = i == 3 ? 0 : 255;
        base[(0 * 4 + 0) * 4 + 3] = 0; /* clear, outside the window */
        base[(1 * 4 + 1) * 4 + 3] = 0; /* clear, under texel 0 */
        base[(1 * 4 + 2) * 4 + 3] = 255; /* opaque, under texel 1: stays */
        base[(2 * 4 + 2) * 4 + 3] = 0; /* clear, under texel 3 which is clear: stays clear */
        UI_ImageFillClear(base, 4, 3, under, 2, 2, 1, 1);
        check(base[(1 * 4 + 1) * 4] == 10 && base[(1 * 4 + 1) * 4 + 3] == 255, "a clear texel in the window is filled");
        check(base[(1 * 4 + 2) * 4] == 200, "an opaque texel in the window stays");
        check(base[(2 * 4 + 2) * 4 + 3] == 0, "a clear texel under a clear texel stays clear");
        check(base[3] == 0, "a clear texel outside the window stays clear");
        /* A window partly off the image is cut to the image, and bad arguments change nothing. */
        UI_ImageFillClear(base, 4, 3, under, 2, 2, 3, 2);
        UI_ImageFillClear(base, 4, 3, under, 2, 2, -1, -1);
        UI_ImageFillClear(NULL, 4, 3, under, 2, 2, 0, 0);
        UI_ImageFillClear(base, 4, 3, NULL, 2, 2, 0, 0);
        UI_ImageFillClear(base, 0, 3, under, 2, 2, 0, 0);
        UI_ImageFillClear(base, 4, 3, under, 2, 0, 0, 0);
    }
    /* Faded edges: black at the edge, the image's colour past the span, a smooth step between, alpha untouched. */
    {
        enum { W = 20, H = 20 };
        uint8_t img[W * H * 4];
        for (size_t i = 0; i < sizeof img; i += 4)
            img[i] = img[i + 1] = img[i + 2] = 200, img[i + 3] = 77;
        UI_ImageFadeEdges(img, W, H, 0); /* no edge: nothing changes */
        check(img[0] == 200, "no faded edge changes nothing");
        UI_ImageFadeEdges(NULL, W, H, UI_EDGE_LEFT);
        UI_ImageFadeEdges(img, 0, H, UI_EDGE_LEFT);
        UI_ImageFadeEdges(img, W, 0, UI_EDGE_LEFT);
        check(img[0] == 200, "bad arguments change nothing");
        UI_ImageFadeEdges(img, W, H, UI_EDGE_LEFT);
        check(img[(5 * W + 0) * 4] < 50, "the left edge texel is nearly black");
        check(img[(5 * W + 0) * 4] < img[(5 * W + 3) * 4] && img[(5 * W + 3) * 4] < img[(5 * W + 9) * 4],
              "the left fade rises toward the inside");
        check(img[(5 * W + 10) * 4] == 200 && img[(5 * W + 19) * 4] == 200, "past the span and on the far side stays");
        check(img[(5 * W + 0) * 4 + 3] == 77, "alpha is untouched");
        for (size_t i = 0; i < sizeof img; i += 4)
            img[i] = img[i + 1] = img[i + 2] = 200;
        UI_ImageFadeEdges(img, W, H, UI_EDGE_RIGHT | UI_EDGE_TOP | UI_EDGE_BOTTOM);
        check(img[(5 * W + 19) * 4] < 50, "the right edge texel is nearly black");
        check(img[(0 * W + 10) * 4] < 160 && img[(19 * W + 10) * 4] < 160, "the top and bottom rows darken");
        check(img[(10 * W + 9) * 4] == 200 && img[(10 * W + 0) * 4] == 200, "the middle and the unfaded left stay");
        check(img[(0 * W + 19) * 4] <= img[(5 * W + 19) * 4], "where two faded edges meet the darkening multiplies");
    }
    /* A packet of an image with an under image registers one filled texture. */
    {
        const uint8_t hole_px[8] = {0, 0, 0, 0, 0, 0, 0, 0}, fill_px[8] = {2, 2, 2, 2, 2, 2, 2, 2};
        UI_Image under = {.pixels = fill_px, .palette = (const uint8_t[512]){0}, .pixel_type = UI_PIXEL_CI8,
                             .width = 2, .height = 1, .stride = 2, .rows = 1};
        UI_Image base = {.pixels = hole_px, .palette = (const uint8_t[512]){0}, .pixel_type = UI_PIXEL_CI8,
                            .width = 4, .height = 1, .stride = 4, .rows = 1, .mask_component = true,
                            .prim_alpha = true, .color = 0xffffffffu, .surface_w = 320.0f, .surface_h = 240.0f,
                            .x0 = 0, .y0 = 0, .x1 = 4, .y1 = 1,
                            .u0 = 0, .v0 = 0, .u1 = 1, .v1 = 1, .under = &under, .under_x = 1, .under_y = 0};
        R_TexRect rect;
        check(UI_ImageRect(&base, &rect), "a packet with an under image is built");
        under.pixel_type = UI_PIXEL_RGBA8;
        check(UI_ImageRect(&base, &rect), "an under image already decoded is ignored, not refused");
    }
    const uint8_t white[] = {255, 255, 255, 255}, mask[] = {255};
    R_Scene frame = {0};
    R_QueueBegin(white);
    R_QueueFrameTarget(1, 0, 320, 240);
    UI_DrawTile(white, mask, 2, 1, 12.125f, 20, 7.25f, 8, 0xfd000080u, 320, 240);
    UI_DrawTile(white, mask, 2, 1, 12.125f, 20, 7.25f, 8, 0x7dc622fau, 320, 240);
    UI_DrawTile(white, mask, 2, 1, 12.125f, 20, 7.25f, 8, 0x0069b3fau, 320, 240);
    check(R_QueueTakeScene(white, &frame) && frame.items.count == 3, "masked draws arrive without scene commands");
    R_List scene = frame.items;
    const int expected[3][4] = {{253, 0, 0, 128}, {125, 198, 34, 250}, {0, 105, 179, 250}};
    for (size_t i = 0; i < scene.count; ++i) {
        const R_Draw *draw = R_RenderDrawAcquire(scene.items[i].draw);
        check(draw && draw->vertex_count == 4, "masked tile is a quad");
        const R_Vertex *v = draw->vertices;
        check(fabsf((v->position[0] + 1) * 160 - 12.125f) < 0.0001f, "fractional sprite origin");
        for (int channel = 0; channel < 4; ++channel)
            check(fabsf(v->color[channel] * 255 - (float)expected[i][channel]) < 0.001f,
                  "damage, toxic and freeze each retain their own tint and fade");
        R_RenderDrawPut(scene.items[i].draw);
    }
    R_ListFree(&scene);
    R_QueueReset();
    puts("native ui: ok");
    return 0;
}
