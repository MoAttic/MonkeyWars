/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "render/native_render.h"
#include "render/native_glyph.h"
#include "render/native_sky_data.h"
#include "gfx/n64c_dl.h"
#include "gfx/n64c_dl_tags.h"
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

/* A placement that has nothing left to draw, and one that moves the sprite into viewport pixels. */
static bool place_cull(N64cNativeSprite *sprite, uint32_t width, uint32_t height) {
    (void)sprite, (void)width, (void)height;
    return false;
}

static bool place_half(N64cNativeSprite *sprite, uint32_t width, uint32_t height) {
    sprite->left = (float)width * 0.25f;
    sprite->right = (float)width * 0.75f;
    sprite->top = 0.0f;
    sprite->bottom = (float)height;
    sprite->ref_width = (int32_t)width;
    sprite->ref_height = (int32_t)height;
    return true;
}

int main(void) {
    n64c_native_render_reset();
    check(!n64c_native_render_has_pending(), "starts empty");

    /* Zero alpha overlay must be ignored (matches SetN64_DrawColorRectangle). */
    n64c_native_render_submit_transition_overlay(255, 0, 0, 0, 320, 240);
    check(!n64c_native_render_has_pending(), "zero-alpha transition ignored");

    /* Submit transition overlay and build for 1920x1080 (16:9). */
    n64c_native_render_submit_transition_overlay(255, 64, 32, 128, 320, 240);
    check(n64c_native_render_has_pending() && n64c_native_render_pending_count() == 1,
          "transition queued");

    N64cNativeRenderScratch scratch = {0};
    R_CommandList list = {0};
    R_RenderStats stats;
    check(n64c_native_render_consume_command_list(1920, 1080, &scratch, &list, &stats),
          "consume 1920x1080 transition list");
    check(!n64c_native_render_has_pending(), "queue drained after consume");
    check(R_Validate(&list), "consumed list is valid");
    check(list.pass_count == 1 && list.passes[0].has_mesh, "one overlay pass");
    check(list.passes[0].viewport.enabled && list.passes[0].viewport.width == 1920.0f &&
              list.passes[0].viewport.height == 1080.0f,
          "1920x1080 viewport");
    check(list.passes[0].clear_flags == R_CLEAR_NONE, "overlay composes without clearing");
    check(list.passes[0].draw_state_count == 1 &&
              list.passes[0].draw_states[0].blend_mode == R_BLEND_ALPHA &&
              !list.passes[0].draw_states[0].depth_test,
          "alpha blend without depth test");
    check(stats.pass_count == 1 && stats.batch_count == 1 && stats.triangle_count == 2 &&
              stats.retired_gbi_commands == 0,
          "telemetry counters exact and zero retired GBI");

    R_RenderStats recorded;
    check(n64c_native_render_last_stats(&recorded) && recorded.triangle_count == 2 &&
              recorded.retired_gbi_commands == 0,
          "last stats snapshot recorded");

    /* Submit two stacked overlays and build for 640x480 (4:3). */
    n64c_native_render_submit_transition_overlay(0, 0, 0, 200, 320, 240);
    n64c_native_render_submit_color_rect(255, 255, 255, 100, 80, 60, 240, 180, 320, 240);
    check(n64c_native_render_pending_count() == 2, "two overlays queued");
    check(n64c_native_render_consume_command_list(640, 480, &scratch, &list, &stats),
          "consume 640x480 multi-overlay list");
    check(R_Validate(&list) && stats.pass_count == 1 && stats.triangle_count == 4 &&
              stats.retired_gbi_commands == 0,
          "640x480 multi-overlay stats exact");

    /* The boot fade is a whole picture fill: at every window of every aspect (4:3, 16:10, 16:9, 20:9, 21:9, and the
     * square and portrait ones) it lays one pass whose viewport is the whole window and whose scissor, when on, is the
     * whole window too, so no part of the picture is left out of the fade. */
    static const uint32_t sizes[][2] = {{640, 480},   {1280, 960},  {1440, 1080}, {1280, 800},  {1920, 1080},
                                        {2400, 1080}, {2560, 1080}, {3840, 1080}, {1080, 1080}, {1080, 2400}};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        n64c_native_render_reset();
        n64c_native_render_submit_transition_overlay(0, 0, 0, 128, 320, 240);
        check(n64c_native_render_consume_command_list(sizes[i][0], sizes[i][1], &scratch, &list, &stats),
              "the boot fade lists at every window size");
        check(R_Validate(&list) && list.pass_count == 1 && list.passes[0].has_mesh, "one fade pass");
        check(list.passes[0].viewport.enabled && list.passes[0].viewport.x == 0.0f &&
                  list.passes[0].viewport.y == 0.0f && list.passes[0].viewport.width == (float)sizes[i][0] &&
                  list.passes[0].viewport.height == (float)sizes[i][1],
              "the fade viewport is the whole window");
        check(!list.passes[0].scissor.enabled ||
                  (list.passes[0].scissor.x == 0 && list.passes[0].scissor.y == 0 &&
                   list.passes[0].scissor.width >= sizes[i][0] && list.passes[0].scissor.height >= sizes[i][1]),
              "the fade scissor leaves no part of the window out");
        /* Taken and shown again as the renderer's hold does on every retrace of the frame, the list is the same. */
        n64c_native_render_submit_transition_overlay(0, 0, 0, 128, 320, 240);
        N64cNativeOverlay *again = NULL;
        size_t again_count = 0;
        check(n64c_native_render_take_overlays(&again, &again_count) && again_count == 1, "the fade is held");
        for (int retrace = 0; retrace < 4; ++retrace) {
            size_t used = 0;
            check(n64c_native_render_build_overlay_list(again, again_count, sizes[i][0], sizes[i][1], &scratch, &list,
                                                        &stats, &used) &&
                      used == 1 && list.passes[0].viewport.width == (float)sizes[i][0],
                  "each of four retraces rebuilds the same whole window fade");
        }
        free(again);
    }

    /* The queue is taken whole as a copy the renderer holds for every present of the frame, and left empty. */
    n64c_native_render_reset();
    check(!n64c_native_render_take_overlays(NULL, NULL), "take refuses no destination");
    N64cNativeOverlay *taken = NULL;
    size_t taken_count = 7;
    check(!n64c_native_render_take_overlays(&taken, &taken_count) && !taken && taken_count == 0,
          "take on an empty queue returns nothing");
    n64c_native_render_submit_transition_overlay(10, 20, 30, 40, 320, 240);
    n64c_native_render_submit_transition_overlay(50, 60, 70, 80, 320, 240);
    check(n64c_native_render_take_overlays(&taken, &taken_count) && taken && taken_count == 2, "take two overlays");
    check(taken[0].r == 10 && taken[0].a == 40 && taken[1].g == 60 && taken[1].a == 80 &&
              taken[1].right == 320 && taken[1].bottom == 240,
          "take keeps the order and the fields");
    check(!n64c_native_render_has_pending(), "queue empty after take");
    free(taken);
    taken = NULL;
    n64c_native_render_submit_transition_overlay(1, 2, 3, 200, 320, 240);
    check(n64c_native_render_take_overlays(&taken, &taken_count) && taken_count == 1 && taken[0].a == 200,
          "the queue takes new overlays after a take");
    free(taken);

    /* Empty consume returns false cleanly. */
    n64c_native_render_reset();
    check(!n64c_native_render_consume_command_list(640, 480, &scratch, &list, &stats),
          "empty consume returns false");

    /* A reference size that is not positive is refused and counted: it never becomes a 320 by 240 overlay. */
    n64c_native_render_reset();
    check(n64c_native_render_refused_count() == 0, "no refusal yet");
    n64c_native_render_submit_transition_overlay(0, 0, 0, 255, 0, 240);
    n64c_native_render_submit_transition_overlay(0, 0, 0, 255, 320, 0);
    n64c_native_render_submit_color_rect(0, 0, 0, 255, 0, 0, 10, 10, -1, 240);
    check(!n64c_native_render_has_pending() && n64c_native_render_refused_count() == 3,
          "a zero or negative reference size is refused, not defaulted");
    /* An empty rectangle and a zero alpha draw nothing and are no error. */
    n64c_native_render_submit_color_rect(0, 0, 0, 255, 10, 10, 10, 20, 320, 240);
    n64c_native_render_submit_color_rect(0, 0, 0, 0, 0, 0, 10, 10, 320, 240);
    check(n64c_native_render_refused_count() == 3 && n64c_native_render_dropped_count() == 0,
          "nothing to draw is not counted");

    /* The queue has no fixed size: a frame of thousands of overlays keeps every one, in order, and the
     * list built from them draws every one. */
    enum { MANY = 5000 };
    for (int i = 0; i < MANY; ++i)
        n64c_native_render_submit_color_rect(255, 255, 255, 255, i, 0, i + 1, 10, 8192, 240);
    check(n64c_native_render_pending_count() == MANY, "every overlay of a large frame is queued");
    check(n64c_native_render_dropped_count() == 0, "a large frame drops nothing");
    check(n64c_native_render_consume_command_list(1920, 1080, &scratch, &list, &stats),
          "consume a frame of thousands of overlays");
    check(R_Validate(&list) && stats.triangle_count == MANY * 2 && stats.retired_gbi_commands == 0,
          "the list holds two triangles per queued overlay");
    check(scratch.capacity >= MANY && !n64c_native_render_has_pending(), "scratch grew and the queue drained");

    /* The next frame reuses the grown storage and keeps working at a smaller size. */
    for (int i = 0; i < 3; ++i)
        n64c_native_render_submit_color_rect(10, 20, 30, 255, 0, 0, 10, 10, 320, 240);
    check(n64c_native_render_pending_count() == 3, "the next frame starts empty");
    check(n64c_native_render_consume_command_list(640, 480, &scratch, &list, &stats) &&
              stats.triangle_count == 6,
          "a small frame after a large one");
    /* The renderer bounds nothing, so a huge frame is one list and no overlay is lost. */
    enum { HUGE_FRAME = 251000 };
    for (int i = 0; i < HUGE_FRAME; ++i)
        n64c_native_render_submit_color_rect(1, 2, 3, 255, 0, 0, 10, 10, 320, 240);
    size_t drawn = 0;
    int lists = 0;
    while (n64c_native_render_consume_command_list(640, 480, &scratch, &list, &stats)) {
        check(R_Validate(&list), "each list of a huge frame is valid");
        drawn += stats.triangle_count / 2;
        ++lists;
    }
    check(lists == 1 && drawn == HUGE_FRAME && !n64c_native_render_has_pending(),
          "a huge frame draws every overlay in one list");
    /* A fill tagged in the list draws natively only where it lands where the guest's fill would. */
    n64c_native_render_set_widescreen(false);
    check(n64c_native_render_fill_in_list_exact(0, 0, 320, 240) && n64c_native_render_fill_in_list_exact(10, 20, 30, 40),
          "a fill that fits the list is exact on a 4:3 picture");
    check(!n64c_native_render_fill_in_list_exact(-1, 0, 320, 240) && !n64c_native_render_fill_in_list_exact(0, 0, 1024, 240) &&
              !n64c_native_render_fill_in_list_exact(10, 10, 10, 20) && !n64c_native_render_fill_in_list_exact(10, 10, 20, 5),
          "a fill past the list's 10 bits or with no area stays in guest commands");
    n64c_native_render_set_widescreen(true);
    check(n64c_native_render_fill_in_list_exact(0, 0, 320, 240) && n64c_native_render_fill_in_list_exact(0, 0, 500, 300),
          "a fill over the whole widescreen picture is exact");
    check(n64c_native_render_fill_in_list_exact(10, 20, 30, 40) && n64c_native_render_fill_in_list_exact(0, 0, 320, 200),
          "a smaller fill on a widescreen picture is placed by the renderer");
    n64c_native_render_set_widescreen(false);

    /* Textures register once by content. */
    {
        uint8_t red[4 * 4 * 4], blue[4 * 4 * 4];
        for (int i = 0; i < 16; ++i) {
            red[i * 4 + 0] = 255, red[i * 4 + 1] = 0, red[i * 4 + 2] = 0, red[i * 4 + 3] = 255;
            blue[i * 4 + 0] = 0, blue[i * 4 + 1] = 0, blue[i * 4 + 2] = 255, blue[i * 4 + 3] = 255;
        }
        const size_t before = n64c_native_texture_count();
        const uint32_t a = n64c_native_texture_register(4, 4, red);
        check(a != 0 && n64c_native_texture_count() == before + 1, "a texture registers");
        check(n64c_native_texture_register(4, 4, red) == a && n64c_native_texture_count() == before + 1,
              "the same content gives the same id and no new texture");
        const uint32_t b = n64c_native_texture_register(4, 4, blue);
        check(b != 0 && b != a && n64c_native_texture_count() == before + 2, "other content gets another id");
        check(n64c_native_texture_register(2, 8, red) != a, "the same bytes at another size are another texture");
        check(n64c_native_texture_register(0, 4, red) == 0 && n64c_native_texture_register(4, 4, NULL) == 0 &&
                  n64c_native_texture_register(UINT32_MAX, UINT32_MAX, red) == 0,
              "an empty texture or one whose byte count overflows is refused");
        R_Texture first;
        check(n64c_native_texture_get(a, &first) && first.width == 4 && first.height == 4 &&
                  first.rgba8 != red && !memcmp(first.rgba8, red, sizeof(red)),
              "the registry holds its own copy");
        check(!n64c_native_texture_get(0, &first) && !n64c_native_texture_get(0xffffffu, &first),
              "an id never handed out is unknown");
        /* Thousands of textures: no fixed limit, every id keeps its pixels and its place. */
        uint8_t unique[2 * 2 * 4] = {0};
        uint32_t ids[3000];
        for (uint32_t i = 0; i < 3000; ++i) {
            memcpy(unique, &i, sizeof(i));
            unique[7] = 255;
            ids[i] = n64c_native_texture_register(2, 2, unique);
            check(ids[i] != 0, "a large set of textures keeps registering");
        }
        R_Texture again;
        check(n64c_native_texture_get(a, &again) && again.rgba8 == first.rgba8,
              "a texture does not move while the registry grows");
        for (uint32_t i = 0; i < 3000; i += 499) {
            memcpy(unique, &i, sizeof(i));
            unique[7] = 255;
            check(n64c_native_texture_register(2, 2, unique) == ids[i], "a grown registry finds its textures");
        }

        /* A sprite builds one textured quad with no guest commands. */
        N64cNativeSprite sprite = {.texture = a, .left = 10, .top = 20, .right = 30, .bottom = 40, .u0 = 0, .v0 = 0,
                                   .u1 = 4, .v1 = 4, .r = 255, .g = 255, .b = 255, .a = 255, .linear = false,
                                   .ref_width = 320, .ref_height = 240};
        R_RenderStats sprite_stats;
        check(n64c_native_render_build_sprite_list(&sprite, 640, 480, &scratch, &list, &sprite_stats) &&
                  R_Validate(&list) && sprite_stats.triangle_count == 2 && sprite_stats.retired_gbi_commands == 0 &&
                  list.passes[0].mesh.texture_count == 1 &&
                  list.passes[0].mesh.textures[0].rgba8 == first.rgba8,
              "a sprite builds a one quad list that names the registered texture");
        check(list.passes[0].mesh.vertices[0].position[0] == 2.0f * 20.0f / 640.0f - 1.0f &&
                  list.passes[0].mesh.vertices[0].uv[0] == 0.0f && list.passes[0].mesh.vertices[2].uv[0] == 1.0f,
              "the quad lands at the scaled rectangle and spans the texture area");
        sprite.u1 = 5;
        check(!n64c_native_render_build_sprite_list(&sprite, 640, 480, &scratch, &list, NULL),
              "a texture area outside the texture is refused");
        sprite.u1 = 4;
        sprite.texture = 0;
        check(!n64c_native_render_build_sprite_list(&sprite, 640, 480, &scratch, &list, NULL),
              "an unknown texture is refused");
        sprite.texture = a;
        n64c_native_render_set_place(place_cull);
        check(!n64c_native_render_build_sprite_list(&sprite, 640, 480, &scratch, &list, NULL),
              "a sprite the placement culls draws nothing");
        n64c_native_render_set_place(place_half);
        check(n64c_native_render_build_sprite_list(&sprite, 640, 480, &scratch, &list, NULL) &&
                  list.passes[0].mesh.vertices[0].position[0] == 2.0f * 160.0f / 640.0f - 1.0f,
              "a placed sprite takes the edges the placement gave");
        n64c_native_render_set_place(NULL);

        /* A sprite that shrinks its texture is drawn from the box filtered mean, not two texels a pixel. */
        static const uint8_t stripes[16] = {0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255, 255, 255, 255, 255, 255};
        const uint32_t stripe_id = n64c_native_texture_register(2, 2, stripes);
        N64cNativeSprite shrunk = {.texture = stripe_id, .left = 10, .top = 20, .right = 10.5f, .bottom = 20.5f,
                                   .u0 = 0, .v0 = 0, .u1 = 2, .v1 = 2, .r = 255, .g = 255, .b = 255, .a = 255,
                                   .linear = true, .ref_width = 320, .ref_height = 240};
        check(n64c_native_render_build_sprite_list(&shrunk, 640, 480, &scratch, &list, NULL) &&
                  list.passes[0].mesh.textures[0].width == 1 && list.passes[0].mesh.textures[0].height == 1 &&
                  (list.passes[0].mesh.textures[0].rgba8[0] == 127 || list.passes[0].mesh.textures[0].rgba8[0] == 128) &&
                  list.passes[0].mesh.textures[0].rgba8[3] == 255,
              "a sprite that shrinks its texture draws the box filtered mean");
        shrunk.right = 30;
        shrunk.bottom = 40;
        check(n64c_native_render_build_sprite_list(&shrunk, 640, 480, &scratch, &list, NULL) &&
                  list.passes[0].mesh.textures[0].width == 2,
              "a sprite that does not shrink keeps its own texture");
    }
    R_Free(&list);
    n64c_native_render_scratch_release(&scratch);
    check(scratch.capacity == 0 && !scratch.vertices, "release leaves the scratch zeroed");
    n64c_native_render_reset();

    /* A sky fan the game hands over becomes one stored mesh draw on the guest's own matrices. */
    check(n64c_sky_fan_native_submit != NULL, "the renderer installs the sky fan submit");
    {
        static const uint8_t texels[16] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255};
        N64cSkyVertex tri[3] = {{0, 0, 0, 0, 0, 255, 255, 255, 128},
                                {64, 0, 0, 64, 0, 255, 255, 255, 128},
                                {0, 64, 0, 0, 64, 255, 255, 255, 0}};
        N64cSkyFanSubmit fan = {0};
        fan.vertices = tri;
        fan.triangles = 1;
        fan.texels = texels;
        fan.format = 2;
        fan.log2_width = 1;
        fan.log2_height = 1;
        fan.scale_s = 0.5f;
        fan.scale_t = 1.0f;
        fan.combine = 33;
        const uint64_t id = n64c_sky_fan_native_submit(&fan);
        check(id != 0, "a sky fan is stored as a draw");
        const R_NativeDraw *stored = n64c_native_render_draw_acquire(id);
        check(stored != NULL && stored->use_guest_matrices, "the fan draws on the guest's matrices");
        check(stored->vertex_count == 3 && stored->index_count == 3, "one triangle is three vertices");
        /* s of 64 over a 2 texel image at 32 per texel is 1.0, times the 0.5 gSPTexture scale */
        check(fabsf(stored->vertices[1].uv[0] - 0.5f) < 1e-5f && fabsf(stored->vertices[2].uv[1] - 1.0f) < 1e-5f,
              "the uv carries the texel size and the gSPTexture scale");
        check(fabsf(stored->vertices[2].color[3]) < 1e-6f && fabsf(stored->vertices[0].color[3] - 128.0f / 255.0f) < 1e-5f,
              "the vertex alpha is kept");
        n64c_native_render_draw_put(id);
        fan.texels = NULL;
        check(n64c_sky_fan_native_submit(&fan) == 0, "a fan without texels draws nothing");
        n64c_native_render_release_before(id + 1);
    }
    n64c_native_render_reset();

    /* A stored frame of the interpolation holds its draws, and draws that frame again after the list that named them has
     * been released (the host resets its arena for the next task). The held draws stay drawable until the holder lets go,
     * and a draw nobody holds is gone the moment it is released. */
    {
        const R_Quad quad = {.x = 0, .y = 0, .width = 8, .height = 8, .src_width = 1, .src_height = 1, .color = {1, 1, 1, 1}};
        R_MaterialDef def = R_MaterialDefault(R_TEXTURE_NONE);
        const R_MaterialHandle material = R_RegisterMaterial(&def);
        const uint64_t held = n64c_native_render_submit_quads(&quad, 1, material, 320.0f, 240.0f, NULL);
        const uint64_t loose = n64c_native_render_submit_quads(&quad, 1, material, 320.0f, 240.0f, NULL);
        check(held != 0 && loose != 0, "two draws are stored");
        check(n64c_native_render_draw_acquire(held) != NULL, "the holder takes the draw");
        n64c_native_render_release(held);
        n64c_native_render_release(loose);
        check(n64c_native_render_draw_acquire(loose) == NULL, "a released draw nobody holds is gone");
        check(n64c_native_render_draw_acquire(held) != NULL, "a released draw that is held draws again");
        n64c_native_render_draw_put(held);
        n64c_native_render_draw_put(held);
        check(n64c_native_render_draw_acquire(held) == NULL, "the draw is gone once its last holder lets go");
        check(n64c_native_render_draw_count() == 0, "the store is empty again");
    }
    n64c_native_render_reset();

    /* A lens flare tile becomes a texture rectangle packet whose texture holds the intensity in every channel. */
    check(n64c_sky_flare_native_tile != NULL, "the renderer installs the flare tile submit");
    {
        static const uint8_t i4[8] = {0x0f, 0x84, 0x12, 0xf0, 0xff, 0x00, 0x37, 0xc9}; /* 4 by 4 */
        N64cSkyFlareTile tile = {0};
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
        n64c_native_render_set_widescreen(false);
        check(n64c_sky_flare_native_tile(&tile, NULL) == 1, "a flare tile is drawable on a 4:3 picture");
        uint64_t parts[N64C_DL_TEXRECT_PARTS];
        check(n64c_sky_flare_native_tile(&tile, parts) == 1, "a flare tile packs");
        const N64cDlTexRect rect = n64c_dl_texrect_unpack(parts);
        check(rect.left == 40 && rect.top == 80 && rect.right == 56 && rect.bottom == 96 && rect.dsdx == 1024 &&
                  rect.dtdy == 512 && rect.rgba == 0xff8040c8u && (rect.flags & N64C_DL_TEXRECT_FILTER_LINEAR),
              "the packet keeps the rectangle, step and env colour");
        R_Texture texture;
        check(n64c_native_texture_get(rect.texture, &texture) && texture.width == 4 && texture.height == 4,
              "the tile texture is registered");
        const uint8_t *px = texture.rgba8;
        check(px[0] == 0 && px[4] == 15 * 17 && px[8] == 8 * 17 && px[12] == 4 * 17 && px[24] == 15 * 17 &&
                  px[28] == 0 && px[3] == 0 && px[7] == 255 && px[36] == 15 * 17 && px[40] == 0 &&
                  px[60] == 9 * 17 && px[61] == 9 * 17,
              "the nibbles become grey texels, high nibble first, in every channel");
        n64c_native_render_set_widescreen(true);
        check(n64c_sky_flare_native_tile(&tile, NULL) == 0, "a widescreen picture keeps the guest flare");
        n64c_native_render_set_widescreen(false);
        tile.pixels = NULL;
        check(n64c_sky_flare_native_tile(&tile, NULL) == 0, "a tile without pixels is refused");
    }
    n64c_native_render_reset();

    /* The root observer measures and never rewrites a root. */
    check(n64c_dl_root_observer != NULL, "the renderer installs the root observer");
    {
        const uintptr_t root[4] = {(uintptr_t)0xDF000000u, 0, 0, 0};
        const int saved = n64c_native_world_mode;
        N64cDlArena arena = {0};
        n64c_native_world_mode = 0;
        check(n64c_dl_root_observer(root, NULL, &arena) == NULL, "the observer keeps the root with the mode off");
        n64c_native_world_mode = 2;
        check(n64c_dl_root_observer(root, NULL, &arena) == NULL, "the observer keeps a root with nothing to cover");
        const uintptr_t refused[4] = {(uintptr_t)0xE0000000u, 0, (uintptr_t)0xDF000000u, 0};
        check(n64c_dl_root_observer(refused, NULL, &arena) == NULL, "the observer keeps a root the extractor stops on");
        check(arena.release != NULL, "the arena holds the release of the draws its lists name");
        n64c_dl_arena_free(&arena);
        check(arena.release == NULL, "freeing the arena runs the release once");
        n64c_native_world_mode = saved;
    }

    /* Text glyphs: the image as the interpreter imports it, the shadow strength, and the quad the guest's rectangle becomes. */
    {
        const uint8_t i4[2] = {0x1F, 0xA0}; /* the high nibble is the first texel */
        uint8_t rgba[4 * 4];
        check(n64c_glyph_expand_i4(i4, 4, 1, rgba) == 1, "an I4 row expands");
        check(rgba[0] == 17 && rgba[3] == 17 && rgba[4] == 255 && rgba[8] == 170 && rgba[12] == 0 && rgba[15] == 0,
              "each texel is its level times 17 in all four channels");
        check(n64c_glyph_expand_i4(i4, 3, 1, rgba) == 1 && rgba[0] == 17 && rgba[4] == 255 && rgba[8] == 170,
              "an odd width expands as packed texels");
        check(n64c_glyph_expand_i4(i4, 0, 1, rgba) == 0 && n64c_glyph_expand_i4(NULL, 4, 1, rgba) == 0,
              "an empty or missing image is refused");
        const uint8_t black[3] = {0, 0, 0}, white[3] = {255, 255, 255}, grey[3] = {40, 40, 40};
        check(n64c_glyph_shadow_strength(black, black, 255) == 0.0f, "the black shadow pass has no shadow");
        check(fabsf(n64c_glyph_shadow_strength(white, white, 255) - 0.28f) < 1e-6f, "the sprite strength is 0.28");
        check(fabsf(n64c_glyph_shadow_strength(white, grey, 128) - 0.28f * 128.0f / 255.0f) < 1e-6f,
              "the strength follows the fade");
        check(n64c_glyph_shadow_strength(white, white, 2) == 0.0f, "a fully faded glyph has no shadow");
        check(n64c_glyph_shadow_strength(black, grey, 255) > 0.0f, "a black primitive with another environment keeps its shadow");

        /* A 16 by 2 image on a rectangle 16 by 8 pixels at (100, 80) that steps one texel across and a quarter down. */
        uint8_t texels[16];
        memset(texels, 0x1F, sizeof texels);
        N64cGlyphSubmit glyph;
        memset(&glyph, 0, sizeof glyph);
        glyph.texels = texels;
        glyph.width = 16;
        glyph.height = 2;
        glyph.xl = 400;
        glyph.yl = 320;
        glyph.xh = 464;
        glyph.yh = 352;
        glyph.dsdx = 1024;
        glyph.dtdy = 256;
        glyph.prim[0] = 200;
        glyph.prim[1] = 160;
        glyph.prim[2] = 40;
        glyph.env_alpha = 128;
        check(n64c_glyph_native_submit != NULL, "the renderer installs the glyph submit");
        const uint64_t id = n64c_glyph_native_submit(&glyph);
        check(id != 0, "a glyph is stored as a draw");
        const R_NativeDraw *stored = n64c_native_render_draw_acquire(id);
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
        n64c_native_render_draw_put(id);
        /* Any width draws natively: the image is read as the packed texels it is, not at the guest's 8 byte row stride. */
        glyph.width = 8;
        const uint64_t narrow = n64c_glyph_native_submit(&glyph);
        check(narrow != 0, "a width that is not a multiple of 16 is drawn");
        n64c_native_render_draw_put(narrow);
        glyph.width = 5;
        const uint64_t odd = n64c_glyph_native_submit(&glyph);
        check(odd != 0, "an odd width is drawn");
        n64c_native_render_draw_put(odd);
        glyph.width = 16;
        glyph.xh = glyph.xl;
        check(n64c_glyph_native_submit(&glyph) == 0, "an empty rectangle is declined");
        glyph.xh = 464;
        n64c_native_render_set_widescreen(true);
        check(n64c_glyph_native_submit(&glyph) == 0, "a widescreen picture is declined");
        n64c_native_render_set_widescreen(false);
        check(n64c_glyph_native_submit(&glyph) != 0, "the glyph draws again on the normal picture");
        /* The right half of a centred line on the 480 by 360 match picture: edges past 1023 quarter pixels (256 pixels)
         * are drawn natively like any other, as the guest no longer draws a glyph the native path declines. */
        enum { MATCH_W = 480, MATCH_H = 360, QUARTERS = 4, PAST_TEN_BITS = 1024 };
        glyph.ref_width = MATCH_W;
        glyph.ref_height = MATCH_H;
        glyph.xl = PAST_TEN_BITS + glyph.xl;
        glyph.xh = PAST_TEN_BITS + 464;
        check(n64c_glyph_rect_drawable(glyph.xl, glyph.yl, glyph.xh, glyph.yh), "a glyph past 256 pixels is drawable");
        check(glyph.xh < MATCH_W * QUARTERS && n64c_glyph_native_submit(&glyph) != 0,
              "a glyph past 256 pixels of the match picture is drawn natively");
        check(!n64c_glyph_rect_drawable(10, 10, 10, 20) && !n64c_glyph_rect_drawable(10, 20, 30, 20),
              "an empty rectangle is not drawable");
        n64c_native_render_release_before(n64c_native_render_next_draw_id());
    }
    n64c_native_render_reset();

    puts("native_render: transition overlay seam and telemetry verified");
    return 0;
}
