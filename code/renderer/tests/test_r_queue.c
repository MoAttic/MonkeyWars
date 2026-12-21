/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_queue.h"
#undef NDEBUG
#include <assert.h>

int main(void) {
    int a = 0, b = 0;
    R_Scene scene;
    R_QueueBegin(&a);
    assert(!R_QueueTakeScene(&a, &scene));
    R_QueueFrameTarget(0x100, 0x12345, 480);
    R_QueueDepthClear(&a);
    R_QueueDraw(&a, 75);
    R_QueueSpan(&a, R_MARK_PANEL_BEGIN_BASE + 2, 0);
    R_QueueUIAnchor(R_PLACE_RIGHT, true);
    R_QueueUI(33);
    R_QueueSpan(&a, R_MARK_HUD_END, 0);
    R_QueueFill(&a, 1, 2, 3, 255, 5, 6, 10, 11);
    R_QueueTexrect(&a, (R_TexRect){.dsdx = -512});
    R_QueueBegin(&b);
    R_QueueFrameTarget(0x200, 54, 320);
    assert(R_QueueTakeScene(&a, &scene));
    assert(scene.surface == 0x100 && scene.tick == 0x2345 && scene.items.count == 5);
    const R_ListItem *p = scene.items.items;
    assert(p[0].kind == R_LIST_DEPTH_CLEAR && p[1].draw == 75 && p[1].place.image_width == 480);
    assert(p[2].draw == 33 && p[2].place.hud_anchor == R_PLACE_RIGHT && p[2].place.hud_panel);
    assert(p[3].kind == R_LIST_FILL && p[3].b == 3 && p[3].left == 5 && !p[3].place.hud_panel);
    assert(p[4].kind == R_LIST_TEXRECT && p[4].place.panel_slot == 2 && p[4].rect.dsdx == -512);
    R_ListFree(&scene.items);
    assert(!R_QueueTakeScene(&a, &scene));
    R_QueueUI(78);
    assert(R_QueueTakeScene(&b, &scene));
    assert(scene.items.count == 1 && scene.items.items[0].place.panel_slot == -1);
    R_ListFree(&scene.items);
    R_QueueReset();
    assert(!R_QueueTakeScene(&b, &scene));
    return 0;
}
