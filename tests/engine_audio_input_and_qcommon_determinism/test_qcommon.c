/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Bit identical qcommon output over repeated runs: the math transforms, the split screen
 * rectangles, the awards, the random layers, the frame ring and the tick shot list. */
#include "det.h"

#include "qcommon/com_award.h"
#include "qcommon/com_math.h"
#include "qcommon/com_rng.h"
#include "qcommon/com_split.h"
#include "qcommon/com_tick_shot.h"
#include "sys/sys_frame_ring.h"

static Com_Vec3 vec3_next(uint32_t *state) {
    const float x = det_unit(state), y = det_unit(state), z = det_unit(state);
    return (Com_Vec3){x * 100.0f, y * 100.0f, z * 100.0f};
}

static void det_vec3(Det *det, Com_Vec3 v) {
    DET(det, v.x);
    DET(det, v.y);
    DET(det, v.z);
}

static void math_scenario(Det *det, int poison, uint32_t index) {
    const DetSize size = det_sizes[index];
    const float aspect = (float)size.width / (float)size.height;
    uint32_t state = 7u + index;
    for (int i = 0; i < 64; ++i) {
        Com_Mat4 turn, spin, product, inverse, view, lens;
        Com_Plane plane;
        Com_Bounds box, moved;
        memset(&turn, poison, sizeof turn);
        memset(&spin, poison, sizeof spin);
        memset(&product, poison, sizeof product);
        memset(&inverse, poison, sizeof inverse);
        memset(&view, poison, sizeof view);
        memset(&lens, poison, sizeof lens);
        memset(&plane, poison, sizeof plane);
        memset(&box, poison, sizeof box);
        memset(&moved, poison, sizeof moved);
        const Com_Quat a = {det_unit(&state), det_unit(&state), det_unit(&state), 1.0f};
        const Com_Quat b = {det_unit(&state), 1.0f, det_unit(&state), det_unit(&state)};
        const Com_Quat both = Com_QuatMultiply(a, b);
        Com_QuatMatrix(&turn, both);
        Com_Mat4RotateY(&spin, det_unit(&state) * 3.0f);
        Com_Mat4Multiply(&product, &turn, &spin);
        const Com_Vec3 eye = vec3_next(&state), target = vec3_next(&state),
                       third = vec3_next(&state);
        const bool inverted = Com_Mat4InverseAffine(&inverse, &product);
        const bool looked = Com_Mat4LookAt(&view, eye, target, (Com_Vec3){0.0f, 1.0f, 0.0f});
        const bool projected = Com_Mat4Perspective(&lens, 60.0f, aspect, 4.0f, 4000.0f);
        const bool planed = Com_PlaneFromPoints(&plane, eye, target, third);
        const Com_Vec3 points[3] = {eye, target, third};
        Com_PointBounds(&box, points, 3);
        Com_Mat4Bounds(&moved, &product, &box);
        const float angle = Com_Acos(det_unit(&state));
        DET(det, both.x);
        DET(det, both.y);
        DET(det, both.z);
        DET(det, both.w);
        DET(det, product.elements);
        DET(det, angle);
        det_u64(det, (uint64_t)inverted | (uint64_t)looked << 1u | (uint64_t)projected << 2u |
                         (uint64_t)planed << 3u);
        if (inverted)
            DET(det, inverse.elements);
        if (looked)
            DET(det, view.elements);
        if (projected)
            DET(det, lens.elements);
        if (planed) {
            det_vec3(det, plane.normal);
            DET(det, plane.distance);
        }
        det_vec3(det, Com_Mat4Point(&product, eye));
        det_vec3(det, box.min);
        det_vec3(det, box.max);
        det_vec3(det, moved.min);
        det_vec3(det, moved.max);
    }
}

static void det_rect(Det *det, const Com_ViewRect *rect) {
    DET(det, rect->left);
    DET(det, rect->top);
    DET(det, rect->width);
    DET(det, rect->height);
    DET(det, rect->aspect);
}

static void split_scenario(Det *det, int poison, uint32_t index) {
    const DetSize size = det_sizes[index];
    const float width = (float)size.width, height = (float)size.height;
    for (int views = 1; views <= COM_SEAT_MAX; ++views) {
        for (int layout = 0; layout < COM_SPLIT_LAYOUT_COUNT; ++layout) {
            for (int placement = 0; placement < COM_SPLIT_PLACE_COUNT; ++placement) {
                Com_ViewportSpec spec = {.width = width,
                                         .height = height,
                                         .ideal_cell_aspect = 4.0f / 3.0f,
                                         .prefer_columns = true,
                                         .count = views};
                unsigned char cells[COM_VIEWPORT_MAX_CELLS];
                memset(cells, poison, sizeof cells);
                det_u64(det, (uint64_t)Com_SplitApplyLayout(layout, views, &spec));
                det_u64(det, (uint64_t)Com_SplitApplyPlacement(placement, &spec, cells));
                Com_ViewRect rects[COM_SEAT_MAX];
                memset(rects, poison, sizeof rects);
                const int divided = Com_ViewportDivide(&spec, rects);
                det_u64(det, (uint64_t)divided);
                for (int v = 0; divided == COM_VIEWPORT_OK && v < views; ++v)
                    det_rect(det, &rects[v]);
                Com_SplitSeatSurface surfaces[COM_SEAT_MAX];
                int ports[COM_SEAT_MAX];
                for (int seat = 0; seat < COM_SEAT_MAX; ++seat) {
                    surfaces[seat] = (Com_SplitSeatSurface){0, width, height};
                    ports[seat] = seat;
                }
                Com_SplitRoute route;
                memset(&route, poison, sizeof route);
                const int routed = Com_SplitRouteViews(&route, spec, surfaces, ports, views, width,
                                                       height, 4.0f / 3.0f);
                det_u64(det, (uint64_t)routed);
                for (int v = 0; routed == COM_SPLIT_OK && v < views; ++v) {
                    Com_SurfaceTarget target;
                    memset(&target, poison, sizeof target);
                    det_u64(det, (uint64_t)Com_SplitTarget(&route, v, &target));
                    det_rect(det, &target.rect);
                    DET(det, target.projection_aspect);
                    DET(det, route.seat_of[v]);
                }
            }
        }
    }
    Com_ViewportSafe clamped;
    memset(&clamped, poison, sizeof clamped);
    const bool area =
        Com_SplitClamp(-width * 0.25f, height * 0.5f, width, height, width, height, &clamped);
    det_u64(det, area);
    DET(det, clamped.left);
    DET(det, clamped.top);
    DET(det, clamped.right);
    DET(det, clamped.bottom);
    const float aspect = Com_SplitAspect(width, height);
    DET(det, aspect);
    float matrix[16] = {0}, forward[3] = {0};
    matrix[2] = width;
    matrix[6] = height;
    matrix[10] = 1.0f;
    det_u64(det, Com_SplitForward(matrix, forward));
    DET(det, forward);
    const int devices[4] = {3, -1, 1, 9};
    for (int owner = 0; owner < 4; ++owner)
        det_u64(det, (uint64_t)Com_SplitPortOf(devices, 4, owner, 4));
}

typedef struct AwardBits {
    bool bits[COM_PROFILES][COM_AWARD_BANKS][64];
} AwardBits;

static bool award_present(void *context, int profile) {
    (void)context;
    return profile != 2;
}

static bool award_get(void *context, int profile, Com_AwardBank bank, int index) {
    return ((AwardBits *)context)->bits[profile][bank][index];
}

static void award_set(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    ((AwardBits *)context)->bits[profile][bank][index] = on;
}

static void award_scenario(Det *det, int poison, uint32_t index) {
    static AwardBits held;
    memset(&held, 0, sizeof held);
    Com_AwardConsole console;
    memset(&console, poison, sizeof console);
    console.store = (Com_AwardStore){award_present, award_get, award_set};
    console.context = &held;
    uint32_t state = 11u + index;
    for (int i = 0; i < 64; ++i) {
        const int profile = (int)(det_next(&state) % COM_PROFILES);
        const Com_AwardBank bank = (Com_AwardBank)(det_next(&state) % COM_AWARD_BANKS);
        const uint64_t high = det_next(&state), low = det_next(&state);
        det_u64(det, Com_AwardSetMask(&console, profile, bank, high << 40u | low));
        det_u64(det, Com_AwardMask(&console, profile, bank));
        det_u64(det, (uint64_t)Com_AwardBankCount(bank));
    }
}

static void det_rng(Det *det, MoTechRng *rng) {
    for (int draw = 0; draw < 4; ++draw)
        det_u64(det, motech_rng_next_u32(rng));
}

/* One second of fixed ticks at a rate, with a snapshot taken halfway and replayed. */
static void rng_scenario(Det *det, int poison, uint32_t index) {
    const uint32_t hz = det_rates[index];
    Com_RngReseed(0x5EED0000u + index);
    uint8_t snapshot[COM_RNG_SNAPSHOT_BYTES];
    memset(snapshot, poison, sizeof snapshot);
    uint32_t after[2] = {0, 0};
    for (uint32_t tick = 0; tick < hz; ++tick) {
        Com_RngSharedAdvance();
        MoTechRng keyed = Com_RngSharedKeyed(Com_RngSharedStep(), tick % 8u, 3u);
        det_rng(det, &keyed);
        det_rng(det, Com_RngSharedAuthority());
        det_u64(det, Com_RngSharedEvent());
        det_rng(det, Com_RngLocal((Com_RngModule)(tick % COM_RNG_MODULE_COUNT)));
        if (tick == hz / 2u) {
            Test_Check(Com_RngSharedWrite(snapshot) == 0, "the shared record writes");
            DET(det, snapshot);
            after[0] = Com_RngSharedEvent();
            Test_Check(Com_RngSharedRead(snapshot, sizeof snapshot) == 0,
                       "the shared record reads");
            after[1] = Com_RngSharedEvent();
            Test_Check(after[0] == after[1], "a restored record repeats its draws");
        }
    }
    det_u64(det, Com_RngSharedStep());
}

typedef struct Fences {
    Det *det;
    uintptr_t signaled;
} Fences;

static bool fence_wait(void *context, void *fence) {
    det_u64(((Fences *)context)->det, (uintptr_t)fence);
    return true;
}

static void fence_release(void *context, void *fence) {
    det_u64(((Fences *)context)->det, (uintptr_t)fence << 32u);
}

static bool fence_signaled(void *context, void *fence) {
    return (uintptr_t)fence <= ((Fences *)context)->signaled;
}

static void ring_scenario(Det *det, int poison, uint32_t index) {
    (void)poison;
    const uint32_t hz = det_rates[index];
    Fences fences = {.det = det};
    const SysFrameRingOps ops = {fence_wait, fence_release, &fences, fence_signaled};
    SysFrameRing ring = {0};
    Com_TickTrack track;
    Test_Check(Com_TickTrackParse("0,1,36,59,983", &track), "the tick list parses");
    for (uint32_t frame = 0; frame < hz; ++frame) {
        fences.signaled = frame / 2u;
        det_u64(det, sys_frame_ring_ready(&ring, &ops));
        det_u64(det, sys_frame_ring_begin(&ring, &ops));
        sys_frame_ring_end(&ring, frame % 5u ? (void *)(uintptr_t)(frame + 1u) : NULL);
        det_u64(det, ring.next);
        det_u64(det, Com_TickTrackAt(&track, frame));
    }
    sys_frame_ring_clear(&ring, &ops);
    Com_TickTrackEnd(&track);
    det_u64(det, track.missed);
    det_u64(det, Com_TickTrackDone(&track));
}

int main(void) {
    det_sweep("math transforms", math_scenario, DET_SIZES);
    det_sweep("split screen rectangles", split_scenario, DET_SIZES);
    (void)det_repeat("award banks", award_scenario, 0);
    det_sweep("random layers", rng_scenario, DET_RATES);
    det_sweep("frame ring and tick list", ring_scenario, DET_RATES);
    puts("qcommon determinism passed");
    return 0;
}
