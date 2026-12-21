/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_model_capture.h"
#include "renderer/r_render.h"
#include "renderer/r_glyph.h"
#include "renderer/r_sky_data.h"
#include "renderer/r_texrect.h"
#include <math.h>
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
    R_RenderReset();

    R_CaptureViewReset();
    {
        static const uint8_t texels[16] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255};
        R_SkyVertex tri[3] = {{0, 0, 0, 0, 0, 255, 255, 255, 128},
                                {64, 0, 0, 64, 0, 255, 255, 255, 128},
                                {0, 64, 0, 0, 64, 255, 255, 255, 0}};
        R_SkyFanSubmit fan = {0};
        fan.vertices = tri;
        fan.triangles = 1;
        fan.texels = texels;
        fan.format = 2;
        fan.log2_width = 1;
        fan.log2_height = 1;
        fan.scale_s = 0.5f;
        fan.scale_t = 1.0f;
        fan.combine = 33;
        check(!R_SkyFanNativeSubmit(&fan), "sky requires a camera");
        const uint32_t projection[16] = {2u << 16u};
        const uint32_t model[16] = {3u << 16u};
        R_CaptureViewProjection(projection);
        R_CaptureViewModelview(model);
        check(!R_SkyFanNativeSubmit(&fan), "sky refuses unset surface dimensions");
        R_CaptureSurface(320, 240);
        const uint64_t id = R_SkyFanNativeSubmit(&fan);
        check(id != 0, "a sky fan is stored as a draw");
        const R_Draw *stored = R_RenderDrawAcquire(id);
        check(stored && !stored->use_guest_matrices && stored->projection[0] == 2 && stored->model[0] == 3 &&
                  stored->ref_width == 1280.0f && stored->ref_height == 960.0f,
              "sky snapshots camera matrices and explicit surface dimensions");
        check(stored->vertex_count == 3 && stored->index_count == 3, "one triangle is three vertices");
        /* s of 64 over a 2 texel image at 32 per texel is 1.0, times the 0.5 gSPTexture scale */
        check(fabsf(stored->vertices[1].uv[0] - 0.5f) < 1e-5f && fabsf(stored->vertices[2].uv[1] - 1.0f) < 1e-5f,
              "the uv carries the texel size and the gSPTexture scale");
        check(fabsf(stored->vertices[2].color[3]) < 1e-6f && fabsf(stored->vertices[0].color[3] - 128.0f / 255.0f) < 1e-5f,
              "the vertex alpha is kept");
        R_RenderDrawPut(id);
        fan.texels = NULL;
        check(R_SkyFanNativeSubmit(&fan) == 0, "a fan without texels draws nothing");
        R_RenderReleaseBefore(id + 1);
    }
    R_RenderReset();

    /* A stored frame of the interpolation holds its draws, and draws that frame again after the list that named them has
     * been released (the host resets its arena for the next task). The held draws stay drawable until the holder lets go,
     * and a draw nobody holds is gone the moment it is released. */
    {
        const R_Quad quad = {.x = 0, .y = 0, .width = 8, .height = 8, .src_width = 1, .src_height = 1, .color = {1, 1, 1, 1}};
        R_MaterialDef def = R_MaterialDefault(R_TEXTURE_NONE);
        const R_MaterialHandle material = R_RegisterMaterial(&def);
        const uint64_t held = R_RenderSubmitQuads(&quad, 1, material, 320.0f, 240.0f, NULL);
        const uint64_t loose = R_RenderSubmitQuads(&quad, 1, material, 320.0f, 240.0f, NULL);
        check(held != 0 && loose != 0, "two draws are stored");
        check(R_RenderDrawAcquire(held) != NULL, "the holder takes the draw");
        R_RenderRelease(held);
        R_RenderRelease(loose);
        check(R_RenderDrawAcquire(loose) == NULL, "a released draw nobody holds is gone");
        check(R_RenderDrawAcquire(held) != NULL, "a released draw that is held draws again");
        R_RenderDrawPut(held);
        R_RenderDrawPut(held);
        check(R_RenderDrawAcquire(held) == NULL, "the draw is gone once its last holder lets go");
        check(R_RenderDrawCount() == 0, "the store is empty again");
    }
    R_RenderReset();

    /* A lens flare tile becomes a texture rectangle packet whose texture holds the intensity in every channel. */
    check(R_SkyFlareNativeTile != NULL, "the renderer installs the flare tile submit");
    {
        static const uint8_t i4[8] = {0x0f, 0x84, 0x12, 0xf0, 0xff, 0x00, 0x37, 0xc9}; /* 4 by 4 */
        R_SkyFlareTile tile = {0};
        tile.pixels = i4;
        tile.width = 4;
        tile.height = 4;
        tile.left = 40;
        tile.top = 80;
        tile.right = 56;
        tile.bottom = 96;
        tile.dsdx = 1024;
        tile.dtdy = 512;
        tile.env[0] = 255;
        tile.env[1] = 128;
        tile.env[2] = 64;
        tile.env[3] = 200;
        check(R_SkyFlareNativeTile(&tile, NULL) == 1, "a flare tile is drawable on a 4:3 picture");
        R_TexRect rect = {0};
        check(R_SkyFlareNativeTile(&tile, &rect) == 1, "a flare tile builds a native rectangle");
        check(rect.left == 40 && rect.top == 80 && rect.right == 56 && rect.bottom == 96 && rect.dsdx == 1024 &&
                  rect.dtdy == 512 && rect.rgba == 0xff8040c8u && (rect.flags & (uint32_t)R_RECT_FILTER_LINEAR),
              "the packet keeps the rectangle, step and env colour");
        const R_Texture *texture = R_TextureFromHandle(rect.texture);
        check(texture && texture->width == 4 && texture->height == 4, "the tile texture is registered");
        const uint8_t *px = texture->rgba8;
        check(px[0] == 0 && px[4] == 15 * 17 && px[8] == 8 * 17 && px[12] == 4 * 17 && px[24] == 15 * 17 &&
                  px[28] == 0 && px[3] == 0 && px[7] == 255 && px[36] == 15 * 17 && px[40] == 0 &&
                  px[60] == 9 * 17 && px[61] == 9 * 17,
              "the nibbles become grey texels, high nibble first, in every channel");
        tile.pixels = NULL;
        check(R_SkyFlareNativeTile(&tile, NULL) == 0, "a tile without pixels is refused");
    }
    R_RenderReset();

    /* Text glyphs: the image as the interpreter imports it, the shadow strength, and the quad the guest's rectangle becomes. */
    {
        const uint8_t i4[2] = {0x1F, 0xA0}; /* the high nibble is the first texel */
        uint8_t rgba[4 * 4];
        check(R_GlyphExpandI4(i4, 4, 1, rgba) == 1, "an I4 row expands");
        check(rgba[0] == 17 && rgba[3] == 17 && rgba[4] == 255 && rgba[8] == 170 && rgba[12] == 0 && rgba[15] == 0,
              "each texel is its level times 17 in all four channels");
        check(R_GlyphExpandI4(i4, 3, 1, rgba) == 1 && rgba[0] == 17 && rgba[4] == 255 && rgba[8] == 170,
              "an odd width expands as packed texels");
        check(R_GlyphExpandI4(i4, 0, 1, rgba) == 0 && R_GlyphExpandI4(NULL, 4, 1, rgba) == 0,
              "an empty or missing image is refused");
        const uint8_t black[3] = {0, 0, 0}, white[3] = {255, 255, 255}, grey[3] = {40, 40, 40};
        check(R_GlyphShadowStrength(black, black, 255) == 0.0f, "the black shadow pass has no shadow");
        check(fabsf(R_GlyphShadowStrength(white, white, 255) - 0.28f) < 1e-6f, "the sprite strength is 0.28");
        check(fabsf(R_GlyphShadowStrength(white, grey, 128) - 0.28f * 128.0f / 255.0f) < 1e-6f,
              "the strength follows the fade");
        check(R_GlyphShadowStrength(white, white, 2) == 0.0f, "a fully faded glyph has no shadow");
        check(R_GlyphShadowStrength(black, grey, 255) > 0.0f, "a black primitive with another environment keeps its shadow");

        /* A 16 by 2 image on a rectangle 16 by 8 pixels at (100, 80) that steps one texel across and a quarter down. */
        uint8_t texels[16];
        memset(texels, 0x1F, sizeof texels);
        R_Glyph glyph;
        memset(&glyph, 0, sizeof glyph);
        glyph.texels = texels;
        glyph.width = 16;
        glyph.height = 2;
        glyph.x = 100.125f;
        glyph.y = 80.0f;
        glyph.w = 16.0f;
        glyph.h = 8.0f;
        glyph.rgba = 0xc8a02880u;
        check(R_GlyphSubmit(&glyph) == 0, "a missing reference frame is refused");
        glyph.ref_width = 320;
        check(R_GlyphSubmit(&glyph) == 0, "a missing reference height is refused");
        glyph.ref_height = 240;
        const uint64_t id = R_GlyphSubmit(&glyph);
        check(id != 0, "a glyph is stored as a draw");
        const R_Draw *stored = R_RenderDrawAcquire(id);
        check(stored != NULL && stored->vertex_count == 4 && stored->index_count == 6, "one quad is four vertices");
        if (stored) {
            int low = 0, high = 0;
            for (size_t i = 0; i < stored->vertex_count; ++i) {
                low += fabsf(stored->vertices[i].uv[0]) < 1e-6f && fabsf(stored->vertices[i].uv[1]) < 1e-6f;
                high += fabsf(stored->vertices[i].uv[0] - 1.0f) < 1e-6f && fabsf(stored->vertices[i].uv[1] - 1.0f) < 1e-6f;
                check(fabsf(stored->vertices[i].color[0] - 200.0f / 255.0f) < 1e-6f &&
                          fabsf(stored->vertices[i].color[3] - 128.0f / 255.0f) < 1e-6f,
                      "the vertex colour is the primitive colour and the environment alpha");
            }
            check(low == 1 && high == 1, "the texture span is the guest's step times the rectangle: all of the image");
        }
        R_RenderDrawPut(id);
        /* Any width draws natively: the image is read as the packed texels it is, not at the guest's 8 byte row stride. */
        glyph.width = 8;
        const uint64_t narrow = R_GlyphSubmit(&glyph);
        check(narrow != 0, "a width that is not a multiple of 16 is drawn");
        R_RenderDrawPut(narrow);
        glyph.width = 5;
        const uint64_t odd = R_GlyphSubmit(&glyph);
        check(odd != 0, "an odd width is drawn");
        R_RenderDrawPut(odd);
        glyph.width = 16;
        glyph.w = 0;
        check(R_GlyphSubmit(&glyph) == 0, "an empty rectangle is declined");
        glyph.w = 16;
        const uint64_t wide = R_GlyphSubmit(&glyph);
        check(wide != 0, "a widescreen picture draws the glyph natively");
        R_RenderDrawPut(wide);
        check(R_GlyphSubmit(&glyph) != 0, "the glyph draws again on the normal picture");
        glyph.ref_width = 480;
        glyph.ref_height = 360;
        glyph.x = 356.125f;
        check(R_GlyphSubmit(&glyph) != 0, "a fractional glyph in the right half of the match is drawn");
        glyph.h = 0;
        check(R_GlyphSubmit(&glyph) == 0, "a zero height glyph is refused");
        R_RenderReleaseBefore(R_RenderNextDrawId());
    }
    R_RenderReset();

    puts("r_render: transition overlay seam and telemetry verified");
    return 0;
}
