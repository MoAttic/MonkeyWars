/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world seal (sys/sys_world_seal.h): the runs of a 20000x10984 frame, batches that point past their tables, refused
 * sizes and memory, and the CPU rule on 1337x777 and 419x1999 images. */
#include "sys/sys_world_seal.h"
#include "test_check.h"

#include <stdlib.h>
#include <string.h>

static const R_DrawState states[] = {{.depth_test = true}, {.depth_test = false}};
static const R_Batch world_batch = {.draw_state_index = 0};
static const R_Batch flat_batch = {.draw_state_index = 1};
static const R_Batch wild_batch = {.draw_state_index = 2, .material_index = 7};

static R_Pass pass_of(const R_Batch *batch) {
    return (R_Pass){.has_mesh = true,
                    .mesh = {.batches = batch, .batch_count = 1},
                    .draw_states = states,
                    .draw_state_count = 2};
}

static void *no_memory(void *memory, size_t size) {
    (void)memory;
    (void)size;
    return nullptr;
}

static void check_runs(void) {
    static R_Pass passes[4];
    passes[0] = pass_of(&world_batch);
    passes[1] = pass_of(&flat_batch);
    passes[2] = pass_of(&world_batch);
    passes[2].scissor = (R_Scissor){.x = -5, .y = 10000, .width = UINT32_MAX, .height = UINT32_MAX, .enabled = true};
    passes[3] = pass_of(&wild_batch);

    SysSealRange *ranges = nullptr;
    size_t count = 9, capacity = 0;
    Test_Check(Sys_WorldSealRanges(passes, 4, 20000, 10984, &ranges, &count, &capacity, realloc) && count == 2,
               "two runs");
    Test_Check(ranges[0].last_pass == 0 && ranges[0].x0 == 0 && ranges[0].x1 == 20000 && ranges[0].y1 == 10984,
               "the whole target");
    Test_Check(ranges[1].last_pass == 2 && ranges[1].x0 == 0 && ranges[1].y0 == 10000 && ranges[1].x1 == 20000 &&
                   ranges[1].y1 == 10984,
               "a scissor is cut to the target");
    Test_Check(!Sys_WorldSealRanges(passes, 4, UINT32_MAX, 64, &ranges, &count, &capacity, realloc) && count == 0,
               "a target past signed pixels is refused");
    Test_Check(!Sys_WorldSealRanges(passes, 4, 64, 64, nullptr, &count, &capacity, realloc) &&
                   !Sys_WorldSealRanges(passes, 4, 64, 64, &ranges, nullptr, &capacity, realloc) &&
                   !Sys_WorldSealRanges(passes, 4, 64, 64, &ranges, &count, nullptr, realloc),
               "no room for the runs is refused");
    Test_Check(Sys_WorldSealRanges(nullptr, 4, 64, 64, &ranges, &count, &capacity, realloc) && count == 0,
               "no passes, no runs");
    free(ranges);
    ranges = nullptr;
    capacity = 0;
    Test_Check(!Sys_WorldSealRanges(passes, 4, 64, 64, &ranges, &count, &capacity, no_memory) && !ranges,
               "no memory is reported");

    R_Pass pass = pass_of(&wild_batch);
    Test_Check(!Sys_SealPassIsWorld(&pass), "a draw state past the table");
    pass.draw_state_count = 0;
    Test_Check(!Sys_SealPassIsWorld(&pass), "a material past an empty table");
    pass.mesh.batches = nullptr;
    Test_Check(!Sys_SealPassIsWorld(&pass) && !Sys_SealPassIsWorld(nullptr), "no batches and no pass");
}

/* One surface with a gap of the given width down the middle column. */
static void check_image(uint32_t width, uint32_t height, uint32_t gap, int32_t top) {
    const size_t pixels = (size_t)width * height;
    uint8_t *in = malloc(pixels * 4u), *out = malloc(pixels * 4u), *again = malloc(pixels * 4u);
    float *depth = malloc(pixels * sizeof *depth);
    Test_Check(in && out && again && depth, "images");
    const uint32_t column = width / 2u;
    for (size_t i = 0; i < pixels; ++i) {
        const bool open = i % width >= column && i % width < column + gap;
        depth[i] = open ? 0.9f : 0.5f;
        memset(in + i * 4u, open ? 250 : 40, 4);
    }
    Sys_SealImage(in, depth, width, height, -100, top, INT32_MAX, INT32_MAX, out);
    Sys_SealImage(in, depth, width, height, 0, top < 0 ? 0 : top, (int32_t)width, (int32_t)height, again);
    Test_Check(memcmp(out, again, pixels * 4u) == 0, "a rectangle past the image is cut to it, every time");
    const size_t sealed_from = top < 0 ? 0 : (size_t)top * width;
    for (size_t i = 0; i < pixels; ++i)
        Test_Check(out[i * 4u] == (i < sealed_from ? in[i * 4u] : 40),
                   "inside the rectangle the gap takes the surface colour and nothing else moves");
    free(in);
    free(out);
    free(again);
    free(depth);
}

int main(void) {
    check_runs();
    check_image(1337, 777, 1, 700);
    check_image(419, 1999, 2, 1600);

    uint8_t pixel[4] = {1, 2, 3, 4}, untouched[4] = {9, 9, 9, 9};
    const float depth[1] = {0.5f};
    Sys_SealImage(pixel, depth, 0, 1, 0, 0, 1, 1, untouched);
    Sys_SealImage(pixel, depth, UINT32_MAX, UINT32_MAX, 0, 0, 1, 1, untouched);
    Sys_SealImage(pixel, depth, 1, 1, 0, 0, 1, 1, pixel);
    Test_Check(untouched[0] == 9 && pixel[0] == 1 && pixel[3] == 4, "an empty, oversized or aliased image is left alone");
    return 0;
}
