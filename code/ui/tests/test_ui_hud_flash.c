/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The damage, toxic and frozen flash corners (sprite 520) keep their proportions in every video mode and view size. */
#include "ui/ui_submit.h"
#include "renderer/r_queue.h"
#include "renderer/r_render.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static void check(int cond, const char *msg) {
    if (!cond) {
        (void)fprintf(stderr, "FAIL: %s\n", msg);
        exit(1);
    }
}

static int near_to(float a, float b) {
    return fabsf(a - b) < 1e-5f;
}

int main(void) {
    const uint8_t coverage[] = {0xf8, 0x40};
    const uint32_t colors[] = {hud_damage_tint(128.75f), hud_hurt_tint(1, 0), hud_hurt_tint(0, 0)};
    const uint32_t expected[] = {0xfd000080u, 0x7dc622fau, 0x0069b3fau};
    check(hud_hurt_tint(1, 100) == 0xb07614fau && hud_hurt_tint(0, 100) == 0x653f6bfau, "hurt transition");
    const HudCorner corner = hud_flash_corner(240, 120, 240, 120, 480, 240, -118, -132);
    check(near_to(corner.x, 271.5f) && near_to(corner.y, 114), "ROM offsets in lower right panel");
    R_Scene scene = {0};
    R_QueueBegin(coverage);
    R_QueueFrameTarget(1, 0, 480, 360);
    for (int i = 0; i < 3; ++i)
        UI_DrawFlashTile(coverage, 2, 2, corner.x, 119.25f, &corner, colors[i], 480, 240);
    check(R_QueueTakeScene(coverage, &scene) && scene.items.count == 3, "three flash draws");
    for (int i = 0; i < 3; ++i) {
        const uint64_t id = scene.items.items[i].draw;
        const R_Draw *draw = R_RenderDrawAcquire(id);
        R_MaterialDef def;
        check(draw && draw->vertex_count == 4 && R_MaterialFromHandle(draw->material, &def), "flash quad");
        check(def.state.combiner_mode == R_COMBINER_MODULATE && def.state.blend_mode == R_BLEND_ALPHA,
              "straight alpha coverage without text shadow");
        const R_Texture *texture = R_TextureFromHandle(def.texture);
        check(texture && texture->rgba8[3] == 255 && texture->rgba8[7] == 136 &&
              texture->rgba8[11] == 68 && texture->rgba8[15] == 0, "packed coverage");
        check(near_to(draw->vertices[0].position[1], 0) && near_to(draw->vertices[0].uv[1], 0.5f),
              "top cut at divider preserves samples");
        for (int v = 0; v < 4; ++v)
            for (unsigned c = 0; c < 4; ++c)
                check(near_to(draw->vertices[v].color[c], (float)((expected[i] >> (24u - 8u * c)) & 255u) / 255.0f),
                      "authentic flash tint and opacity");
        R_RenderDrawPut(id);
    }
    R_ListFree(&scene.items);
    R_QueueReset();
    puts("ui_hud_flash: ok");
    return 0;
}
