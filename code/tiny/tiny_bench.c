/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "tiny/tiny_bench.h"

#include "soft/soft_pool.h"
#include "soft/soft_view.h"

static_assert(SOFT_STAGES <= MOTECH_TINY_STAGES_MOST, "every stage of the renderer is measured");

/** What the renderer of the game draws a run with. */
typedef struct Drawing {
    const TinyRun *run;
    TinyScene *scene;
    SoftView *view;
    SoftImages images;
} Drawing;

/** Takes the textures of the scene, which every pass of it has. */
static bool take_images(Drawing *drawing, const R_CommandList *list) {
    for (size_t i = 0; i < list->pass_count; i++)
        if (list->passes[i].has_mesh)
            return Soft_ImagesTake(&drawing->images, &list->passes[i].mesh, 0);
    return true;
}

/** Builds and draws one frame. Returns its pixels, nullptr when it failed. */
static const uint32_t *draw_frame(void *self, uint32_t frame) {
    Drawing *drawing = self;
    const R_CommandList *list =
        Tiny_SceneFrame(drawing->scene, frame, drawing->run->width, drawing->run->height);
    if (list == nullptr)
        return nullptr;
    if (frame == 0 && !take_images(drawing, list))
        return nullptr;
    const SoftFrame shown = {
        .list = list, .images = &drawing->images, .look = {.brightness = 1.0f, .world_smooth = true}};
    if (Soft_ViewDraw(drawing->view, &shown) != nullptr)
        return nullptr;
    return Soft_ViewPixels(drawing->view);
}

static size_t count_triangles(void *self) {
    const Drawing *drawing = self;
    return Soft_ViewTriangles(drawing->view);
}

/** Adds the stages of the last picture to a sum. */
static void add_stages(void *self, MoTechTinyStages *sum) {
    const Drawing *drawing = self;
    const SoftStages *stages = Soft_ViewStages(drawing->view);
    for (size_t i = 0; i < SOFT_STAGES; i++) {
        sum->ns[i] += stages->ns[i];
        sum->reads[i] += stages->reads[i];
    }
}

bool Tiny_Bench(const TinyRun *run, const MoTechTinyHost *host, const MoTechTinySink *sink,
                MoTechTinyResult *out) {
    *out = (MoTechTinyResult){0};
    SoftPool *pool = Soft_PoolCreate(run->threads);
    if (pool == nullptr)
        return false;
    Drawing drawing = {.run = run};
    drawing.view = Soft_ViewCreate(&(SoftViewSpec){.width = run->width,
                                                   .height = run->height,
                                                   .workers = Soft_PoolWorkers(pool),
                                                   .now_ns = run->stages ? host->now_ns : nullptr});
    drawing.scene = Tiny_SceneCreate(&run->scene);
    const MoTechTinyRun measured = {.frames = run->frames,
                                    .warm = run->warm,
                                    .width = run->width,
                                    .height = run->height,
                                    .stage_count = run->stages ? SOFT_STAGES : 0,
                                    .cpu_budget_ms = run->cpu_budget_ms};
    const MoTechTinyScene scene = {.self = &drawing,
                                   .draw = draw_frame,
                                   .triangles = count_triangles,
                                   .add_stages = add_stages};
    const bool done = drawing.view != nullptr && drawing.scene != nullptr &&
                      motech_tiny_run(&measured, host, &scene, sink, out);
    Tiny_SceneDestroy(drawing.scene);
    Soft_ViewDestroy(drawing.view);
    Soft_ImagesFree(&drawing.images);
    Soft_PoolDestroy(pool);
    return done;
}

bool Tiny_Report(FILE *stream, const TinyRun *run, const MoTechTinyResult *result) {
    static const char *const names[SOFT_STAGES] = {"shadow", "clear", "transform", "clip",
                                                   "setup",  "depth", "sample",    "shade",
                                                   "fog",    "blend", "hud"};
    char numbers[1024];
    if (!motech_tiny_report(&result->numbers, names, numbers, sizeof numbers))
        return false;
    const int scene = fprintf(
        stream, "tiny: renderer=software output=%ux%u threads=%u triangles=%zu pictures=%016llx\n",
        run->width, run->height, run->threads, result->triangles,
        (unsigned long long)result->pictures);
    return scene > 0 && fputs(numbers, stream) >= 0;
}
