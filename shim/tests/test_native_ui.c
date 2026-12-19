/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Menu image parity: the native packet of a bound menu image carries the texels, tint and rectangle the guest's own
 * texture load and rectangle would draw. Checked at the packet and at the sprite list the interpreter builds from it. */
#include "render/native_ui.h"
#include "render/native_render.h"
#include "gfx/n64c_dl_tags.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void check(int cond, const char *msg) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", msg);
        exit(1);
    }
}

static N64cDlTexRect unpack(const uint32_t words[8]) {
    uint64_t part[N64C_DL_TEXRECT_PARTS];
    for (unsigned i = 0; i < N64C_DL_TEXRECT_PARTS; ++i) {
        check(n64c_dl_is_texrect(words[i * 2 + 1]), "part carries the texture rectangle tag");
        part[i] = (uint64_t)(words[i * 2] & 0xffffffu) | (uint64_t)(words[i * 2 + 1] & 0xfffffu) << 24;
    }
    return n64c_dl_texrect_unpack(part);
}

int main(void) {
    /* A palette of white, red (alpha clear), and a 5551 colour: entry 2 is r 16 g 8 b 31 alpha set. */
    const uint8_t palette[6] = {0xff, 0xff, 0xf8, 0x00, 0x84, 0x3f};
    /* Two rows of four texels at stride 4: CI4 rows are two bytes, high nibble first, and a row starts every 8 bytes. */
    const uint8_t ci4[16] = {0x01, 0x21, 0, 0, 0, 0, 0, 0, 0x20, 0x01, 0, 0, 0, 0, 0, 0};
    uint8_t *rgba = n64c_native_ui_decode(ci4, palette, N64C_UI_CI4, 4, 2, 4, 2, true, false);
    check(rgba != NULL, "ci4 decodes");
    check(!memcmp(rgba, "\xff\xff\xff\xff", 4), "ci4 texel 0 is white");
    check(rgba[4] == 255 && rgba[5] == 0 && rgba[6] == 0 && rgba[7] == 0, "ci4 texel 1 is red with the alpha bit clear");
    check(rgba[8] == (16 << 3 | 16 >> 2) && rgba[9] == (16 << 3 | 16 >> 2) && rgba[10] == (31 << 3 | 31 >> 2) &&
              rgba[11] == 255,
          "ci4 texel 2 widens 5 bits by repeating the top bits");
    check(rgba[16] == (16 << 3 | 16 >> 2) && rgba[16 + 3] == 255, "second row reads at its own step");
    free(rgba);
    rgba = n64c_native_ui_decode(ci4, palette, N64C_UI_CI4, 4, 2, 4, 2, false, false);
    check(rgba && rgba[7] == 255, "keep_alpha false makes every texel opaque");
    free(rgba);

    const uint8_t ci8[16] = {2, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0};
    rgba = n64c_native_ui_decode(ci8, palette, N64C_UI_CI8, 2, 2, 2, 2, true, false);
    check(rgba && rgba[0] == (16 << 3 | 16 >> 2) && rgba[12] == (16 << 3 | 16 >> 2) && rgba[4] == 255, "ci8 indexes the palette");
    free(rgba);

    /* The row fix: on the odd row the two words of the 8 byte group are swapped, so texel 5 of that row sits at byte 1
     * and texel 1 at byte 5. A 6 by 2 image, row 0 plain and row 1 swapped, decodes to the same two rows. */
    const uint8_t plain8[16] = {0, 2, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0};
    const uint8_t fixed8[16] = {0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0};
    uint8_t *want = n64c_native_ui_decode(plain8, palette, N64C_UI_CI8, 8, 2, 8, 2, true, false);
    rgba = n64c_native_ui_decode(fixed8, palette, N64C_UI_CI8, 8, 2, 8, 2, true, true);
    check(want && rgba && !memcmp(want, rgba, 8 * 2 * 4), "a swizzled image reads back the same as a plain one");
    free(want);
    free(rgba);
    want = n64c_native_ui_decode(plain8, palette, N64C_UI_CI8, 8, 2, 8, 2, true, false);
    rgba = n64c_native_ui_decode(fixed8, palette, N64C_UI_CI8, 8, 2, 8, 2, true, false);
    check(want && rgba && memcmp(want, rgba, 8 * 2 * 4) != 0, "left unswizzled the odd row reads differently");
    free(want);
    free(rgba);
    /* The row fix walks whole groups only: a 10 wide CI8 row swaps its first 8 bytes and leaves bytes 8 and 9 where
     * they are, so texel 9 of the odd row is at byte 9, not at byte 13. Row stride 16 (the rounded row). */
    const uint8_t plain10[32] = {0, 2, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0,
                                 0, 2, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0};
    const uint8_t fixed10[32] = {0, 2, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0,
                                 0, 0, 0, 0, 0, 2, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0};
    want = n64c_native_ui_decode(plain10, palette, N64C_UI_CI8, 10, 2, 16, 2, true, false);
    rgba = n64c_native_ui_decode(fixed10, palette, N64C_UI_CI8, 10, 2, 16, 2, true, true);
    check(want && rgba && !memcmp(want, rgba, 10 * 2 * 4), "the bytes past the last whole group are not swapped");
    free(want);
    free(rgba);

    const uint8_t direct[4] = {0xff, 0xff, 0x00, 0x00};
    rgba = n64c_native_ui_decode(direct, NULL, N64C_UI_RGBA16, 2, 1, 2, 1, true, false);
    check(rgba && !memcmp(rgba, "\xff\xff\xff\xff\x00\x00\x00\x00", 8), "rgba16 needs no palette");
    free(rgba);
    check(n64c_native_ui_decode(ci8, NULL, N64C_UI_CI8, 2, 2, 2, 2, true, false) == NULL, "a palette image needs a palette");
    check(n64c_native_ui_decode(ci8, palette, N64C_UI_CI8, 3, 2, 2, 2, true, false) == NULL, "width past stride is refused");

    /* Combiner: the colour is 0xAARRGGBB. */
    check(n64c_native_ui_tint(0x80102030u, true) == 0x10203080u, "primitive alpha is the packet alpha");
    check(n64c_native_ui_tint(0x80102030u, false) == 0x102030ffu, "no primitive alpha flag draws alpha 1");

    /* The switch. The picture shape does not gate it, the draw places the packet. */
    n64c_native_ui_set_enabled(false);
    check(!n64c_native_ui_active(), "off by default");
    n64c_native_ui_set_enabled(true);
    n64c_native_render_set_widescreen(false);
    check(n64c_native_ui_active(), "on for a 4:3 picture");
    n64c_native_render_set_widescreen(true);
    check(n64c_native_ui_active(), "on for a widescreen picture");
    n64c_native_render_set_widescreen(false);

    /* A packet for the whole 4 by 2 image drawn at 10,20 to 18,24 (twice the size). */
    N64cUiImage image = {.pixels = ci4,
                         .palette = palette,
                         .pixel_type = N64C_UI_CI4,
                         .width = 4,
                         .height = 2,
                         .stride = 4,
                         .rows = 2,
                         .mask_component = true,
                         .prim_alpha = true,
                         .color = 0xc0ffffffu,
                         .x0 = 10.0f,
                         .y0 = 20.0f,
                         .x1 = 18.0f,
                         .y1 = 24.0f,
                         .u0 = 0.0f,
                         .v0 = 0.0f,
                         .u1 = 1.0f,
                         .v1 = 1.0f};
    uint32_t words[8];
    check(n64c_native_ui_image_packet(&image, words), "packet built");
    N64cDlTexRect rect = unpack(words);
    check(rect.left == 40 && rect.top == 80 && rect.right == 72 && rect.bottom == 96, "edges in quarter pixels");
    check(rect.s == 0 && rect.t == 0, "texture starts at the corner");
    check(rect.dsdx == 512 && rect.dtdy == 512, "half a texel a pixel at twice the size");
    check(rect.rgba == 0xffffffc0u, "tint carries the primitive alpha");
    check((rect.flags & N64C_DL_TEXRECT_FILTER_LINEAR) != 0, "menu art is bilinear");
    R_Texture texture;
    check(n64c_native_texture_get(rect.texture, &texture) && texture.width == 4 && texture.height == 2,
          "the registered texture is the whole image");

    /* The same packet becomes a sprite list the renderer draws. */
    N64cNativeSprite sprite = {.texture = rect.texture,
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
    N64cNativeRenderScratch scratch = {0};
    R_CommandList list = {0};
    check(n64c_native_render_build_sprite_list(&sprite, 640, 480, &scratch, &list, NULL), "sprite list builds");
    check(R_Validate(&list) && list.pass_count == 1, "sprite list is valid");
    R_Free(&list);
    n64c_native_render_scratch_release(&scratch);

    /* A rectangle in a 284 by 222 menu surface is carried over by its share of the surface: the whole surface is the
     * whole 320 by 240 reference. */
    image.surface_w = 284.0f;
    image.surface_h = 222.0f;
    image.x0 = 0.0f;
    image.y0 = 0.0f;
    image.x1 = 284.0f;
    image.y1 = 222.0f;
    check(n64c_native_ui_image_packet(&image, words), "packet for a menu surface built");
    rect = unpack(words);
    check(rect.left == 0 && rect.top == 0 && rect.right == 320 * 4 && rect.bottom == 240 * 4,
          "the whole menu surface is the whole reference");
    image.surface_w = 0.0f;
    image.surface_h = 0.0f;
    image.x0 = 10.0f;
    image.y0 = 20.0f;
    image.x1 = 18.0f;
    image.y1 = 24.0f;

    /* Refusals leave the guest rectangle. */
    image.x1 = image.x0;
    check(!n64c_native_ui_image_packet(&image, words), "an empty rectangle is refused");
    image.x1 = 5000.0f;
    check(!n64c_native_ui_image_packet(&image, words), "an edge past 12 bits is refused");
    puts("native ui: ok");
    return 0;
}
