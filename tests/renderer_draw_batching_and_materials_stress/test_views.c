/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Split screen views on targets of very different shapes: one pass per view, what each clears,
 * square world pixels, scissors inside the target, and the present helpers at finite extremes. */
#include "renderer/r_draw.h"
#include "renderer/r_present.h"
#include "test_check.h"
#include <float.h>
#include <math.h>
#include <string.h>

enum { VIEWS = 4, PER_VIEW = 64, DRAWS = VIEWS * (PER_VIEW + 1) };

static const R_Vertex triangle[3] = {{{0, 0, -5}, {1, 1, 1, 1}, {0, 0}},
                                     {{1, 0, -5}, {1, 1, 1, 1}, {1, 0}},
                                     {{0, 1, -5}, {1, 1, 1, 1}, {0, 1}}};
static const uint32_t corners[3] = {0, 1, 2};

static bool near(float a, float b) {
    return fabsf(a - b) <= 1e-4f * fmaxf(1.0f, fabsf(b));
}

/* The quadrant of one view in the guest's quarter pixel design space of 1280 by 960. */
static R_Draw view_draw(int view, R_MaterialHandle material) {
    R_Draw draw;
    R_DrawInit(&draw);
    draw.vertices = triangle;
    draw.vertex_count = 3;
    draw.indices = corners;
    draw.index_count = 3;
    draw.material = material;
    draw.projection[10] = -1.0f;
    draw.projection[11] = -1.0f;
    draw.projection[14] = -2.0f;
    draw.projection[15] = 0.0f;
    draw.ref_width = 1280.0f;
    draw.ref_height = 960.0f;
    const int x = (view % 2) * 640, y = (view / 2) * 480;
    draw.viewport = (R_Viewport){(float)x, (float)y, 640.0f, 480.0f, 0.0f, 1.0f, true};
    draw.scissor = (R_Scissor){x, y, 640, 480, true};
    return draw;
}

static void test_split_views(void) {
    static const uint32_t sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
    static const float clear[4] = {0.25f, 0.5f, 0.75f, 1.0f};
    R_RegistryClear();
    R_MaterialSpec def = R_MaterialDefault(R_TEXTURE_NONE);
    const R_MaterialHandle plain = R_RegisterMaterial(&def);
    def.state.blend_mode = R_BLEND_ADDITIVE;
    const R_MaterialHandle glow = R_RegisterMaterial(&def);

    static R_Draw draws[DRAWS];
    static const R_Draw *order[DRAWS];
    size_t count = 0;
    for (int view = 0; view < VIEWS; ++view) {
        if (view) {
            R_DrawInit(&draws[count]);
            draws[count++].depth_clear = true;
        }
        for (int i = 0; i < PER_VIEW; ++i)
            draws[count++] = view_draw(view, i % 2 ? glow : plain);
    }
    for (size_t i = 0; i < count; ++i)
        order[i] = &draws[i];

    R_Build build = {0};
    R_CommandList list = {0};
    for (size_t n = 0; n < sizeof sizes / sizeof sizes[0]; ++n) {
        const uint32_t width = sizes[n][0], height = sizes[n][1];
        R_BeginKeep(&list, clear);
        Test_Check(R_BuildPasses(&list, &build, order, count, width, height, clear,
                                 R_TEXFILTER_THREE_POINT) &&
                       list.pass_count == VIEWS && R_Validate(&list),
                   "each view is one pass");
        for (size_t view = 0; view < VIEWS; ++view) {
            const R_Pass *pass = &list.passes[view];
            Test_Check(pass->mesh.batch_count == PER_VIEW &&
                           pass->mesh.index_count == (size_t)PER_VIEW * 3,
                       "a view keeps its draws");
            Test_Check(pass->clear_flags == (view ? R_CLEAR_DEPTH : R_CLEAR_ALL),
                       "later views keep the colour");
            const float vw = (float)width / 2.0f, vh = (float)height / 2.0f;
            const size_t column = view % 2, row = view / 2;
            Test_Check(near(pass->viewport.width, vw) && near(pass->viewport.height, vh) &&
                           near(pass->viewport.x, (float)column * vw) &&
                           near(pass->viewport.y, (float)row * vh),
                       "the view fills its quarter");
            const float ref = 640.0f / 480.0f, shape = vw / vh;
            Test_Check(near(pass->projection.matrix[0], fminf(1.0f, ref / shape)) &&
                           near(pass->projection.matrix[5], fminf(1.0f, shape / ref)),
                       "world pixels stay square");
            R_PassTarget target;
            R_ResolvePassTarget(pass, view, width, height, &target);
            Test_Check(target.scissor_x >= 0 && target.scissor_y >= 0 && target.scissor_w > 0 &&
                           target.scissor_h > 0 &&
                           (uint64_t)target.scissor_x + target.scissor_w <= width &&
                           (uint64_t)target.scissor_y + target.scissor_h <= height,
                       "the scissor stays inside the target");
            Test_Check(target.clear_color == (view == 0) && target.clear_depth,
                       "what the target clears");
            R_Scissor cover;
            Test_Check(R_ViewportCover(&pass->viewport, &cover) && cover.x >= 0 &&
                           cover.width > 0 &&
                           (uint64_t)cover.x + cover.width <= (uint64_t)width + 1,
                       "the viewport covers whole pixels");
        }
    }
    R_Free(&list);
    R_BuildRelease(&build);
}

static void test_pass_target_extremes(void) {
    R_Pass pass;
    R_PassInit(&pass);
    R_PassTarget target;
    pass.scissor = (R_Scissor){INT32_MIN, INT32_MIN, UINT32_MAX, UINT32_MAX, true};
    R_ResolvePassTarget(&pass, 1, 20000, 10984, &target);
    Test_Check(target.scissor_x == 0 && target.scissor_w == 20000 && target.scissor_h == 10984,
               "a scissor around all");
    pass.scissor = (R_Scissor){INT32_MAX, INT32_MAX, UINT32_MAX, UINT32_MAX, true};
    R_ResolvePassTarget(&pass, 1, 1337, 777, &target);
    Test_Check(target.scissor_w == 0 && target.scissor_h == 0 && target.scissor_x == 0,
               "a scissor past the target");

    pass.viewport = (R_Viewport){-FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX, 0.0f, 1.0f, true};
    R_ResolvePassTarget(&pass, 1, 419, 1999, &target);
    Test_Check(target.viewport_x == 0.0f && target.viewport_h == 1999.0f,
               "a viewport past the device range covers the target");
    pass.viewport.width = INFINITY;
    R_ResolvePassTarget(&pass, 1, 419, 1999, &target);
    Test_Check(target.viewport_w == 419.0f && target.viewport_h == 1999.0f &&
                   target.max_depth == 1.0f,
               "an infinite viewport covers the target");

    memset(&target, 0xff, sizeof target);
    R_ResolvePassTarget(NULL, 0, 8, 8, &target);
    Test_Check(target.scissor_w == 0 && !target.clear_color, "no pass resolves to nothing");
    R_ResolvePassTarget(&pass, 0, 8, 8, NULL);

    R_Scissor cover = {7, 7, 7, 7, false};
    const R_Viewport refused[] = {{0, 0, FLT_MAX, 1, 0, 1, true}, {-FLT_MAX, 0, 1, 1, 0, 1, true},
                                  {0, 0, NAN, 1, 0, 1, true},     {0, 0, 0, 1, 0, 1, true},
                                  {0, 0, 1, -1, 0, 1, true},      {0, 0, 1, 1, 0, 1, false}};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i)
        Test_Check(!R_ViewportCover(&refused[i], &cover), "no cover for a bad viewport");
    const R_Viewport good = {-0.5f, 0.5f, 1.0f, 1.0f, 0, 1, true};
    Test_Check(!R_ViewportCover(NULL, &cover) && !R_ViewportCover(&good, NULL) && cover.x == 7 &&
                   cover.width == 7,
               "a refusal leaves the result");
    Test_Check(R_ViewportCover(&good, &cover) && cover.x == -1 && cover.y == 0 &&
                   cover.width == 1 && cover.height == 1,
               "a view one pixel wide and tall covers one pixel");
}

int main(void) {
    test_split_views();
    test_pass_target_extremes();
    R_RegistryClear();
    return 0;
}
