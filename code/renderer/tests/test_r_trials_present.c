/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A Trials menu frame presents the whole backbuffer. The frame is the menu's worst case for a capture tool: its first
 * draw is the 3D map preview, clipped by a viewport and a scissor to the preview bay, with the page's quads after it. The
 * test runs the real R_PresentList with a fake backend, resolves every pass the way the backend does and writes each
 * pass into a CPU target that starts as garbage, as a flip model swapchain image does when it is acquired. No pixel may
 * keep the garbage, and no pass may inherit the clip of the pass before it. */
#include "renderer/r_list_present.h"
#include "renderer/r_present.h"
#include "renderer/r_render.h"
#include "ui/ui_menu.h"
#include "ui/ui_layout.h"
#include "ui/rail_plate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void Test_Check(bool condition, const char *description) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", description);
        exit(EXIT_FAILURE);
    }
}

enum { kWidth = 64, kHeight = 48 };
static const uint32_t kGarbage = 0xDEADBEEFu;

typedef struct {
    uint32_t pixels[kWidth * kHeight];
    size_t passes;
    size_t clips_inherited; /* passes after the first that took a scissor they did not state */
    bool first_clears_all;
    bool every_scissor_inside;
} Target;

static bool backend_update(void *user, const R_Mesh *resources, size_t keep) {
    (void)user;
    (void)resources;
    (void)keep;
    return true;
}

/* The backend's frame on a CPU target: resolve each pass, clear on load, fill the scissor. */
static bool backend_render(void *user, const R_CommandList *commands) {
    Target *t = user;
    t->passes = commands->pass_count;
    t->first_clears_all = false;
    t->every_scissor_inside = true;
    for (size_t p = 0; p < commands->pass_count; ++p) {
        const R_Pass *pass = &commands->passes[p];
        R_PassTarget plan;
        R_ResolvePassTarget(pass, p, kWidth, kHeight, &plan);
        if (p == 0)
            t->first_clears_all = plan.clear_color && plan.clear_depth;
        if (plan.scissor_x < 0 || plan.scissor_y < 0 || plan.scissor_x + (int64_t)plan.scissor_w > kWidth ||
            plan.scissor_y + (int64_t)plan.scissor_h > kHeight)
            t->every_scissor_inside = false;
        if (!pass->scissor.enabled && p > 0 && (plan.scissor_w != kWidth || plan.scissor_h != kHeight))
            ++t->clips_inherited;
        if (plan.clear_color)
            for (size_t i = 0; i < (size_t)kWidth * kHeight; ++i)
                t->pixels[i] = 0xFF000000u;
        for (uint32_t y = 0; y < plan.scissor_h; ++y)
            for (uint32_t x = 0; x < plan.scissor_w; ++x)
                t->pixels[(size_t)(plan.scissor_y + (int32_t)y) * kWidth + (uint32_t)plan.scissor_x + x] = 0xFF00FF00u;
    }
    return true;
}

static size_t count_garbage(const Target *t) {
    size_t n = 0;
    for (size_t i = 0; i < (size_t)kWidth * kHeight; ++i)
        n += t->pixels[i] == kGarbage;
    return n;
}

static uint64_t submit_preview(R_MaterialHandle material) {
    static const R_Vertex v[3] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}},
                                  {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}},
                                  {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
    static const uint32_t idx[3] = {0, 1, 2};
    R_Draw d;
    R_DrawInit(&d);
    d.vertices = v;
    d.vertex_count = 3;
    d.indices = idx;
    d.index_count = 3;
    d.material = material;
    d.ref_width = 320.0f;
    d.ref_height = 240.0f;
    d.viewport = (R_Viewport){.enabled = true, .x = 160.0f, .y = 40.0f, .width = 120.0f, .height = 120.0f,
                              .min_depth = 0.0f, .max_depth = 1.0f};
    d.scissor = (R_Scissor){.enabled = true, .x = 160, .y = 40, .width = 120, .height = 120};
    return R_RenderSubmitDraw(&d);
}

static void run_frame(R_Present *present, const R_List *list, Target *t, const char *what) {
    for (size_t i = 0; i < (size_t)kWidth * kHeight; ++i)
        t->pixels[i] = kGarbage;
    t->clips_inherited = 0;
    R_PresentStats stats;
    Test_Check(R_PresentList(present, list, true, kWidth, kHeight, NULL, &stats), what);
    Test_Check(t->passes > 0, "the frame draws at least one pass");
}

int main(void) {
    R_RenderReset();
    const R_MaterialHandle material =
        R_RegisterMaterial(&(R_MaterialDef){.texture = R_TEXTURE_NONE, .state = R_MaterialDefault(R_TEXTURE_NONE).state});
    Target *t = calloc(1, sizeof(*t));
    Test_Check(t != NULL, "target allocates");
    const R_PresentBackend backend = {.update_resources = backend_update, .render = backend_render, .user = t};
    R_Present *present = R_PresentOpen(&backend);
    Test_Check(present != NULL, "the present opens");

    /* The Trials frame: the preview is the first item, then a page fill that covers part of the screen. */
    const uint64_t preview = submit_preview(material);
    Test_Check(preview != 0, "the preview draw is stored");
    R_ListItem items[2] = {
        {.kind = R_LIST_DRAW, .draw = preview,
         .place = {.panel_slot = -1, .surface_width = 320, .surface_height = 240, .preview = true}},
        {.kind = R_LIST_FILL, .r = 16, .g = 16, .b = 32, .a = 255, .left = 0, .top = 0, .right = 40, .bottom = 20,
         .place = {.panel_slot = -1, .surface_width = 320, .surface_height = 240}}};
    R_List list = {.items = items, .count = 2, .capacity = 2};

    for (int frame = 0; frame < 3; ++frame) {
        run_frame(present, &list, t, "the Trials frame presents");
        Test_Check(t->first_clears_all, "the first pass clears the color and depth of the whole target");
        Test_Check(t->every_scissor_inside, "no pass scissor leaves the target");
        Test_Check(t->clips_inherited == 0, "no pass keeps the clip of the pass before it");
        Test_Check(count_garbage(t) == 0, "every pixel of the backbuffer is written on every swap");
    }

    /* The preview alone: a frame whose only pass is the clipped one still presents whole. */
    list.count = 1;
    run_frame(present, &list, t, "the preview only frame presents");
    Test_Check(t->first_clears_all, "a lone preview pass clears the whole target");
    Test_Check(count_garbage(t) == 0, "a lone preview leaves no stale pixel");

    /* Exercise actual presentation, including the rail masks and the two shared loadout layers. */
    const uint8_t white[4] = {255, 255, 255, 255};
    const uint32_t texture = R_RegisterTexture(1, 1, white);
    Test_Check(texture != R_TEXTURE_NONE, "a rock fixture registers");
    R_ListItem surface[] = {
        {.kind = R_LIST_TEXRECT, .rect = {.texture = texture, .role = MENU_ROLE_ROCK, .right = 1280, .bottom = 960,
                                         .dsdx = 3, .dtdy = 4, .rgba = 0xffffffffu}},
        {.kind = R_LIST_TEXRECT, .rect = {.texture = texture, .left = 464, .top = 236, .right = 508, .bottom = 708,
                                         .dsdx = 90, .dtdy = 8, .rgba = 0xffffffffu}}};
    const int owners[] = {RAIL_OWNER_CHARACTER_SELECT, RAIL_OWNER_PLAYER_STATS, RAIL_OWNER_TRIAL_CATALOG,
                          RAIL_OWNER_PAUSE_BAY, PAK_PAGE_OWNER};
    for (size_t i = 0; i < sizeof owners / sizeof *owners; ++i) {
        UI_MenuContextWithOwner(MENU_MAIN, 1, owners[i], 2);
        R_List page = {.items = surface, .count = owners[i] == PAK_PAGE_OWNER ? 2u : 1u, .capacity = 2};
        R_PresentStats stats;
        Test_Check(R_PresentList(present, &page, true, 1920, 1080, NULL, &stats), "1080p menu draws");
        Test_Check(stats.texrects == 1 && !stats.skipped_missing && !stats.skipped_unsupported,
                   "rock survives and the Pak side strip is replaced without a missing resource");
    }
    UI_MenuContext(0, -1);
    R_PresentClose(present);
    R_RenderReset();
    free(t);
    return 0;
}
