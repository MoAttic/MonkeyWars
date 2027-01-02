/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Test of the places of the arrays of a picture (sys_gpu_share.h): an array has one place however many views draw it, the
 * new ones lie back to back, and nothing of a picture before is found.
 */
#include "sys/sys_gpu_share.h"
#include "test_check.h"
#include <stdio.h>

enum { BODIES = 300, VIEWS_MOST = 11 };

static uint8_t arrays[BODIES * 16];

/** The bytes of a body, which differ from one to the next. */
static uint64_t body_bytes(size_t body) { return 36u * (body % 7u + 1u); }

/** Places the bodies as some views draw them, each with an array of its own beside them, as a joined pass has. */
static void views_place(Sys_GpuShares *shares, size_t views) {
    static uint8_t own[VIEWS_MOST];
    Test_Check(Sys_GpuSharesBegin(shares, views * (BODIES + 1u)), "room for the arrays");
    uint64_t end = 0, bodies = 0;
    for (size_t body = 0; body < BODIES; ++body)
        bodies += body_bytes(body);
    for (size_t view = 0; view < views; ++view) {
        uint64_t at = 0;
        for (size_t body = 0; body < BODIES; ++body) {
            const uint64_t before = end;
            const uint64_t place = Sys_GpuSharePlace(shares, &arrays[body * 16u], body_bytes(body), &end);
            Test_Check(place == at && (view == 0 ? place == before : place < before),
                       "a body has the place of the first view");
            at += body_bytes(body);
        }
        const uint64_t before = end;
        Test_Check(Sys_GpuSharePlace(shares, &own[view], 8, &end) == before && end == before + 8u, "a new array goes to the end");
    }
    Test_Check(end == bodies + views * 8u, "the bodies are there once for any number of views");
}

int main(void) {
    Sys_GpuShares shares = {0};
    for (size_t views = 1; views <= VIEWS_MOST; ++views)
        views_place(&shares, views);

    uint64_t end = 0;
    Test_Check(Sys_GpuSharesBegin(&shares, 2), "the next picture begins");
    Test_Check(Sys_GpuSharePlace(&shares, arrays, 36, &end) == 0 && end == 36, "no place of the picture before is found");
    Test_Check(Sys_GpuSharePlace(&shares, arrays, 72, &end) == 36 && end == 108, "another size has a place of its own");

    shares.turn = UINT32_MAX; /* the count of the pictures starts over */
    end = 0;
    Test_Check(Sys_GpuSharesBegin(&shares, 2) && shares.turn == 1, "the turns start over");
    Test_Check(Sys_GpuSharePlace(&shares, arrays, 36, &end) == 0 && end == 36, "and no old place is found");
    Test_Check(Sys_GpuSharesBegin(&shares, 0), "a picture without arrays");
    Test_Check(!Sys_GpuSharesBegin(&shares, SIZE_MAX), "a number that overflows is refused");
    Sys_GpuSharesFree(&shares);
    Test_Check(!shares.slots && shares.capacity == 0, "the memory is released");
    puts("gpu share: ok");
    return 0;
}
