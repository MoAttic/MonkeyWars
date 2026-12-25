/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The split screen layouts on extreme surfaces, the matrix and plane math at moderate scales, the
 * seeded badges, the fixed capacity text helpers and the frame ring paced at several rates. */
#include "qcommon/com_badge_seed.h"
#include "qcommon/com_matchspec.h"
#include "qcommon/com_math.h"
#include "qcommon/com_split.h"
#include "sys/sys_frame_ring.h"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

static bool near_to(float a, float b, float slack) {
    return fabsf(a - b) <= slack;
}

static void check_route(const Com_SplitRoute *route, int views, float width, float height) {
    const float slack = (width > height ? width : height) * 1.0e-5f;
    Com_SurfaceTarget targets[COM_SEAT_MAX];
    for (int view = 0; view < views; ++view) {
        Com_SurfaceTarget *target = &targets[view];
        Test_Check(Com_SplitTarget(route, view, target) == COM_SPLIT_OK, "each view has a target");
        const Com_ViewRect r = target->rect;
        Test_Check(isfinite(r.left) && isfinite(r.top) && r.width > 0.0f && r.height > 0.0f &&
                       r.left >= -slack && r.top >= -slack && isfinite(target->projection_aspect) &&
                       target->projection_aspect > 0.0f,
                   "a view has an area and a projection");
        if (target->kind != COM_SURFACE_SHARED)
            continue;
        Test_Check(r.left + r.width <= width + slack && r.top + r.height <= height + slack,
                   "inside the surface");
        Com_ViewportSafe clamped;
        Test_Check(Com_SplitClamp(r.left, r.top, r.width, r.height, width, height, &clamped) &&
                       near_to(clamped.right - clamped.left, r.width, slack) &&
                       near_to(clamped.bottom - clamped.top, r.height, slack),
                   "the clamp leaves a view inside the surface alone");
        for (int other = 0; other < view; ++other) {
            const Com_ViewRect o = targets[other].rect;
            if (targets[other].kind != COM_SURFACE_SHARED)
                continue;
            Test_Check(near_to(o.width, r.width, slack) && near_to(o.height, r.height, slack),
                       "equal cells");
            Test_Check(r.left + slack >= o.left + o.width || o.left + slack >= r.left + r.width ||
                           r.top + slack >= o.top + o.height || o.top + slack >= r.top + r.height,
                       "views never overlap");
        }
    }
}

/* The camera's own order: the spec of the shared count, the two player layout, then the three
 * player placement. */
static void layouts(void) {
    static const float sizes[][2] = {
        {1.0f, 1.0f}, {1337.0f, 777.0f}, {419.0f, 1999.0f}, {20000.0f, 10984.0f}};
    static const int ports[] = {0, 1, 2, 3};
    for (size_t size = 0; size < sizeof sizes / sizeof *sizes; ++size) {
        const float width = sizes[size][0], height = sizes[size][1];
        for (int views = 1; views <= 4; ++views)
            for (int dedicated = -1; dedicated < views; ++dedicated)
                for (int layout = 0; layout < COM_SPLIT_LAYOUT_COUNT; ++layout)
                    for (int placement = 0; placement < COM_SPLIT_PLACE_COUNT; ++placement) {
                        Com_SplitSeatSurface surfaces[COM_SEAT_MAX] = {0};
                        if (dedicated >= 0)
                            surfaces[dedicated] = (Com_SplitSeatSurface){9, height, width};
                        const int shared = views - (dedicated >= 0);
                        Com_ViewportSpec spec = {.width = width,
                                                 .height = height,
                                                 .ideal_cell_aspect = 4.0f / 3.0f,
                                                 .count = shared};
                        unsigned char cells[COM_VIEWPORT_MAX_CELLS];
                        Test_Check(Com_SplitApplyLayout(layout, shared, &spec) == COM_SPLIT_OK,
                                   "layout");
                        if (shared >= 2)
                            Test_Check(Com_SplitApplyPlacement(placement, &spec, cells) ==
                                           COM_SPLIT_OK,
                                       "placement");
                        Com_SplitRoute route;
                        Test_Check(Com_SplitRouteViews(&route, spec, surfaces, ports, views, width,
                                                       height, 4.0f / 3.0f) == COM_SPLIT_OK &&
                                       route.shared == shared && route.views == views,
                                   "every mix of one to four views routes");
                        check_route(&route, views, width, height);
                        Com_SurfaceTarget target;
                        Test_Check(Com_SplitTarget(&route, views, &target) == COM_SPLIT_ERR_RANGE &&
                                       Com_SplitTarget(&route, -1, &target) == COM_SPLIT_ERR_RANGE,
                                   "no view outside the list");
                        if (dedicated >= 0) {
                            Test_Check(
                                Com_SplitTarget(&route, dedicated, &target) == COM_SPLIT_OK &&
                                    target.kind == COM_SURFACE_DEDICATED &&
                                    target.rect.width == height && target.rect.height == width,
                                "a window of its own is taken whole");
                        } else if (shared == 3) {
                            Com_SurfaceTarget first, third;
                            Test_Check(Com_SplitTarget(&route, 0, &first) == COM_SPLIT_OK &&
                                           Com_SplitTarget(&route, 2, &third) == COM_SPLIT_OK,
                                       "targets");
                            /* A second row of one: the placement moves the third view along it. */
                            if (third.rect.top > first.rect.top &&
                                third.rect.width < width * 0.75f) {
                                const float room = width - third.rect.width;
                                const float left = placement == COM_SPLIT_PLACE_LEFT ? 0.0f
                                                   : placement == COM_SPLIT_PLACE_CENTER
                                                       ? room * 0.5f
                                                       : room;
                                Test_Check(near_to(third.rect.left, left, width * 1.0e-5f),
                                           "the third view stands");
                            }
                        }
                    }
        Test_Check(near_to(Com_SplitAspect(width, height), width / height, 1.0e-6f), "aspect");
    }
}

static void split_refusals(void) {
    Com_ViewportSpec spec = {.width = 1.0f, .height = 1.0f, .ideal_cell_aspect = 1.0f, .count = 2};
    unsigned char cells[COM_VIEWPORT_MAX_CELLS];
    Com_SplitSeatSurface surfaces[COM_SEAT_MAX] = {0};
    Com_SplitRoute route;
    const int good[COM_SPLIT_MAX + 1] = {0};
    const int low[] = {-1}, high[] = {COM_SEAT_MAX};
    Test_Check(Com_SplitApplyPlacement(COM_SPLIT_PLACE_COUNT, &spec, cells) ==
                       COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyPlacement(-1, &spec, cells) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyPlacement(0, NULL, cells) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyPlacement(0, &spec, NULL) == COM_SPLIT_ERR_LAYOUT,
               "no such placement");
    Test_Check(
        Com_SplitRouteViews(&route, spec, surfaces, good, 0, 1, 1, 1) == COM_SPLIT_ERR_RANGE &&
            Com_SplitRouteViews(&route, spec, surfaces, good, COM_SPLIT_MAX + 1, 1, 1, 1) ==
                COM_SPLIT_ERR_RANGE &&
            Com_SplitRouteViews(&route, spec, surfaces, low, 1, 1, 1, 1) == COM_SPLIT_ERR_RANGE &&
            Com_SplitRouteViews(&route, spec, surfaces, high, 1, 1, 1, 1) == COM_SPLIT_ERR_RANGE &&
            Com_SplitRouteViews(NULL, spec, surfaces, good, 1, 1, 1, 1) == COM_SPLIT_ERR_RANGE &&
            Com_SplitRouteViews(&route, spec, NULL, good, 1, 1, 1, 1) == COM_SPLIT_ERR_RANGE &&
            Com_SplitRouteViews(&route, spec, surfaces, NULL, 1, 1, 1, 1) == COM_SPLIT_ERR_RANGE,
        "views and ports outside the contract");
    static const float bad[] = {0.0f, -1.0f, NAN, INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(Com_SplitRouteViews(&route, spec, surfaces, good, 1, bad[i], 1, 1) ==
                           COM_SPLIT_ERR_SURFACE &&
                       Com_SplitRouteViews(&route, spec, surfaces, good, 1, 1, bad[i], 1) ==
                           COM_SPLIT_ERR_SURFACE &&
                       Com_SplitRouteViews(&route, spec, surfaces, good, 1, 1, 1, bad[i]) ==
                           COM_SPLIT_ERR_SURFACE,
                   "a surface or aspect with no size");
    Test_Check(Com_SplitAspect(0, 1) == 0 && Com_SplitAspect(-1, 1) == 0 &&
                   Com_SplitAspect(1, -1) == 0 && Com_SplitAspect(NAN, 1) == 0,
               "no area, no aspect");

    float view[16] = {0}, forward[3] = {7, 7, 7};
    Test_Check(!Com_SplitForward(view, forward) && forward[0] == 7, "no direction");
    view[2] = NAN;
    Test_Check(!Com_SplitForward(view, forward) && forward[0] == 7, "not a number is no direction");
    view[2] = 3;
    view[6] = 0;
    view[10] = -4;
    Test_Check(Com_SplitForward(view, forward) && near_to(forward[0], -0.6f, 1e-6f) &&
                   forward[1] == 0 && near_to(forward[2], 0.8f, 1e-6f),
               "a unit forward");
}

static Com_Vec3 sub(Com_Vec3 a, Com_Vec3 b) {
    return (Com_Vec3){a.x - b.x, a.y - b.y, a.z - b.z};
}

static float dot(Com_Vec3 a, Com_Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static void math_scales(void) {
    static const float scales[] = {1.0e-3f, 0.25f, 1.0f, 60.0f, 984.0f, 1.0e3f};
    for (size_t s = 0; s < sizeof scales / sizeof *scales; ++s) {
        const float scale = scales[s];
        Com_Mat4 matrix, inverse, rotate;
        Com_Mat4RotateY(&rotate, 0.7f * (float)(s + 1));
        matrix = rotate;
        for (int column = 0; column < 3; ++column)
            for (int row = 0; row < 3; ++row)
                matrix.elements[column * 4 + row] *= scale;
        matrix.elements[12] = 3 * scale;
        matrix.elements[13] = -5 * scale;
        matrix.elements[14] = 7 * scale;
        Test_Check(Com_Mat4InverseAffine(&inverse, &matrix), "a moderate scale inverts");
        const Com_Vec3 point = {scale, 2 * scale, -3 * scale};
        const Com_Vec3 back = Com_Mat4Point(&inverse, Com_Mat4Point(&matrix, point));
        const float slack = (scale + 1) * 1.0e-5f;
        Test_Check(near_to(back.x, point.x, slack) && near_to(back.y, point.y, slack) &&
                       near_to(back.z, point.z, slack),
                   "the inverse returns the point");
        Test_Check(Com_Mat4InverseAffine(&matrix, &matrix), "the result may be the input");

        const Com_Vec3 a = {0, 0, 0}, b = {scale, 0, 0}, c = {scale, scale, 0};
        Com_Plane plane, reversed;
        Test_Check(Com_PlaneFromPoints(&plane, a, b, c) &&
                       Com_PlaneFromPoints(&reversed, c, b, a) &&
                       near_to(fabsf(plane.normal.z), 1, 1e-6f) &&
                       plane.normal.z == -reversed.normal.z && near_to(plane.distance, 0, slack),
                   "a plane at a moderate scale, its winding giving the side");
        Test_Check(!Com_PlaneFromPoints(&plane, a, a, b) && !Com_PlaneFromPoints(&plane, a, b, b) &&
                       !Com_PlaneFromPoints(&plane, a, b, (Com_Vec3){2 * scale, 0, 0}),
                   "points with no area give no plane");

        const Com_Vec3 eye = {3 * scale, 4 * scale, 5 * scale}, target = {-scale, 0, scale};
        Com_Mat4 look;
        Test_Check(Com_Mat4LookAt(&look, eye, target, (Com_Vec3){0, 1, 0}), "look at");
        const Com_Vec3 at_eye = Com_Mat4Point(&look, eye), ahead = Com_Mat4Point(&look, target);
        const Com_Vec3 line = sub(target, eye);
        const float length = sqrtf(dot(line, line));
        Test_Check(near_to(at_eye.x, 0, slack) && near_to(at_eye.y, 0, slack) &&
                       near_to(at_eye.z, 0, slack) && near_to(ahead.x, 0, slack) &&
                       near_to(ahead.y, 0, slack) && near_to(ahead.z, -length, slack),
                   "the eye is the origin and the target lies ahead");
        Test_Check(!Com_Mat4LookAt(&look, eye, eye, (Com_Vec3){0, 1, 0}) &&
                       !Com_Mat4LookAt(&look, a, (Com_Vec3){0, scale, 0}, (Com_Vec3){0, 1, 0}) &&
                       !Com_Mat4LookAt(&look, eye, target, a),
                   "no view direction");

        const Com_Bounds box = {{-scale, -2 * scale, -3 * scale},
                                {4 * scale, 5 * scale, 6 * scale}};
        Com_Vec3 corners[8];
        for (unsigned i = 0; i < 8; ++i)
            corners[i] = Com_Mat4Point(&rotate, (Com_Vec3){i & 1U ? box.max.x : box.min.x,
                                                           i & 2U ? box.max.y : box.min.y,
                                                           i & 4U ? box.max.z : box.min.z});
        Com_Bounds moved, around;
        Com_Mat4Bounds(&moved, &rotate, &box);
        Com_PointBounds(&around, corners, 8);
        const float room = scale * 1.0e-5f;
        Test_Check(near_to(moved.min.x, around.min.x, room) &&
                       near_to(moved.min.y, around.min.y, room) &&
                       near_to(moved.min.z, around.min.z, room) &&
                       near_to(moved.max.x, around.max.x, room) &&
                       near_to(moved.max.y, around.max.y, room) &&
                       near_to(moved.max.z, around.max.z, room),
                   "moved bounds are the bounds of the moved corners");
    }

    Com_Bounds empty = {{1, 1, 1}, {1, 1, 1}};
    Com_PointBounds(&empty, NULL, 0);
    Test_Check(empty.min.x == 0 && empty.max.z == 0, "no points give empty bounds");

    Com_Mat4 flat = {0};
    Test_Check(!Com_Mat4InverseAffine(&flat, &flat), "a flat matrix has no inverse");

    Com_Mat4 projection;
    static const float sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i)
        Test_Check(Com_Mat4Perspective(&projection, 60, sizes[i][0] / sizes[i][1], 1, 984) &&
                       near_to(projection.elements[5] / projection.elements[0],
                               sizes[i][0] / sizes[i][1], 1e-4f),
                   "perspective follows the aspect");
    static const float bad[][4] = {{0, 1, 1, 2},    {180, 1, 1, 2},  {-60, 1, 1, 2},
                                   {60, 0, 1, 2},   {60, -1, 1, 2},  {60, 1, 0, 2},
                                   {60, 1, 2, 2},   {60, 1, 3, 2},   {NAN, 1, 1, 2},
                                   {60, NAN, 1, 2}, {60, 1, NAN, 2}, {60, 1, 1, INFINITY}};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(!Com_Mat4Perspective(&projection, bad[i][0], bad[i][1], bad[i][2], bad[i][3]),
                   "no frustum");

    float previous = Com_Acos(-1.0f);
    for (int i = -984; i <= 984; ++i) {
        const float cosine = (float)i / 984.0F, angle = Com_Acos(cosine);
        Test_Check(angle <= previous && near_to(angle, acosf(cosine), 0.05f) &&
                       near_to(angle + Com_Acos(-cosine), 3.14159265f, i ? 1e-5f : 1e-3f),
                   "acos falls, follows the library and mirrors");
        previous = angle;
    }
    Test_Check(Com_Acos(2.0f) == 0 && Com_Acos(1.0e6f) == 0 &&
                   near_to(Com_Acos(-2.0f), 3.14159265f, 1e-6f) && isnan(Com_Acos(INFINITY)),
               "acos outside the range");
}

static bool seeded(int offset) {
    return (offset >= COM_PROFILE_PLAYS && offset < COM_PROFILE_PLAYS + 36) ||
           (offset >= COM_PROFILE_AWARDS && offset < COM_PROFILE_AWARDS + 7) ||
           (offset >= COM_PROFILE_CHARACTERS && offset < COM_PROFILE_CHARACTERS + 3) ||
           (offset >= COM_PROFILE_TRIALS && offset < COM_PROFILE_TRIALS + 5) ||
           (offset >= COM_PROFILE_TOTALS && offset < COM_PROFILE_TOTALS + 12) ||
           (offset >= COM_PROFILE_UNLOCKS && offset < COM_PROFILE_UNLOCKS + 2);
}

static bool bit(const uint8_t *bytes, int at) {
    return (bytes[at / 8] & 1U << (unsigned)(at % 8)) != 0;
}

static void badges(void) {
    static const int slots[] = {0, 1, 2, 3, 7, 35, 36, 71, 984, INT_MAX - 1};
    static const uint32_t seeds[] = {1, 37, 60, 984, UINT32_MAX};
    for (size_t s = 0; s < sizeof slots / sizeof *slots; ++s)
        for (size_t n = 0; n < sizeof seeds / sizeof *seeds; ++n) {
            uint8_t zeros[COM_PROFILE_BYTES], ones[COM_PROFILE_BYTES], again[COM_PROFILE_BYTES];
            memset(zeros, 0, sizeof zeros);
            memset(ones, 0xFF, sizeof ones);
            Com_BadgeSeedApply(zeros, slots[s], seeds[n]);
            Com_BadgeSeedApply(ones, slots[s], seeds[n]);
            memcpy(again, zeros, sizeof again);
            Com_BadgeSeedApply(again, slots[s], seeds[n]);
            Test_Check(!memcmp(again, zeros, sizeof again),
                       "a seed applied twice changes nothing more");
            for (int i = 0; i < COM_PROFILE_BYTES; ++i)
                Test_Check(seeded(i) || (zeros[i] == 0 && ones[i] == 0xFF),
                           "other bytes stay as they are");
            /* The bits of a shared byte past each bank stay too. */
            for (int i = COM_SEED_BADGES + COM_SEED_MEDALS; i < 56; ++i)
                Test_Check(!bit(zeros + COM_PROFILE_AWARDS, i) && bit(ones + COM_PROFILE_AWARDS, i),
                           "award tail");
            for (int i = COM_SEED_CHARACTERS; i < 24; ++i)
                Test_Check(!bit(zeros + COM_PROFILE_CHARACTERS, i) &&
                               bit(ones + COM_PROFILE_CHARACTERS, i),
                           "character tail");
            for (int i = COM_SEED_BADGES; i < 40; ++i)
                Test_Check(!bit(zeros + COM_PROFILE_TRIALS, i) && bit(ones + COM_PROFILE_TRIALS, i),
                           "trial tail");
            Test_Check(bit(zeros + COM_PROFILE_AWARDS, slots[s] % COM_SEED_BADGES),
                       "the badge of the slot");
            Test_Check((zeros[COM_PROFILE_CHARACTERS] & 0xA1U) == 0xA1U &&
                           (zeros[COM_PROFILE_UNLOCKS] & 0x1DU) == 0x1DU,
                       "what a new profile has stays unlocked");
            for (int i = 0; i < COM_SEED_BADGES; ++i) {
                const int plays = zeros[COM_PROFILE_PLAYS + i];
                Test_Check(bit(zeros + COM_PROFILE_AWARDS, i) ? plays >= 2 && plays <= 9
                                                              : plays <= 1,
                           "plays agree with the badge");
            }
            for (int i = 0; i < COM_SEED_TOTALS; ++i) {
                int32_t total;
                memcpy(&total, zeros + COM_PROFILE_TOTALS + sizeof total * (size_t)i, sizeof total);
                Test_Check(total >= 1 && total <= 999, "totals");
            }
        }
}

/* Each helper at every capacity: it writes whole or says so, and never past its room. */
static void text_helpers(void) {
    static const int rates[] = {1, 37, 60, 984};
    for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r) {
        Com_MatchSpec spec;
        Com_MatchSpecDefault(&spec);
        spec.minutes = rates[r] % (COM_MATCH_MINUTES_MAX + 1);
        spec.frag_limit = rates[r];
        spec.tag_limit = COM_MATCH_LIMIT_MAX - rates[r] % COM_MATCH_LIMIT_MAX;
        spec.map = rates[r] % COM_MATCH_LEVELS;
        for (int i = 0; i < COM_MATCH_SEATS; ++i) {
            spec.characters[i] = (rates[r] + i) % COM_MATCH_CHARACTERS;
            spec.weapons[i] = i % 2 ? -1 : (rates[r] + i) % COM_MATCH_WEAPONS;
        }
        char whole[256];
        const size_t length = Com_MatchSpecFormat(&spec, whole, sizeof whole);
        Com_MatchSpec back;
        Test_Check(length && Com_MatchSpecParse(&back, whole, NULL, 0) &&
                       !memcmp(&back, &spec, sizeof spec),
                   "the text form carries every field");
        for (size_t capacity = 1; capacity <= length + 1; ++capacity) {
            char out[256];
            memset(out, 'x', sizeof out);
            const size_t written = Com_MatchSpecFormat(&spec, out, capacity);
            Test_Check(written == (capacity > length ? length : 0) && strlen(out) == written &&
                           out[capacity] == 'x',
                       "match text at every capacity");
        }
        char seats[32];
        const size_t seat_length = Com_MatchSeatsFormat(spec.characters, seats, sizeof seats);
        for (size_t capacity = 1; capacity <= seat_length + 1; ++capacity) {
            char out[32];
            memset(out, 'x', sizeof out);
            const size_t written = Com_MatchSeatsFormat(spec.characters, out, capacity);
            Test_Check(written == (capacity > seat_length ? seat_length : 0) &&
                           strlen(out) == written && out[capacity] == 'x',
                       "seat text at every capacity");
        }
    }
    char name[16];
    Test_Check(Com_PakCvarName(0, name, 8) == COM_SEAT_OK && !strcmp(name, "in_pak1") &&
                   Com_PakCvarName(0, name, 7) == COM_SEAT_ERR_RANGE &&
                   Com_PakCvarName(983, name, sizeof name) == COM_SEAT_OK &&
                   !strcmp(name, "in_pak984") &&
                   Com_PakCvarName(-1, name, sizeof name) == COM_SEAT_ERR_RANGE &&
                   Com_PakCvarName(0, NULL, 8) == COM_SEAT_ERR_RANGE,
               "Controller Pak cvar names");
}

/* A fake GPU: a fence is done at its own time, and waiting moves the clock there. Times are in
 * nanoseconds. */
typedef struct {
    uint64_t done_at;
    int waits, releases;
} Fence;

typedef struct {
    uint64_t now;
    int held;
} Gpu;

static bool gpu_wait(void *context, void *fence) {
    Gpu *gpu = context;
    Fence *f = fence;
    ++f->waits;
    if (f->done_at > gpu->now)
        gpu->now = f->done_at;
    return true;
}

static void gpu_release(void *context, void *fence) {
    Gpu *gpu = context;
    ++((Fence *)fence)->releases;
    --gpu->held;
}

static bool gpu_signaled(void *context, void *fence) {
    return ((Fence *)fence)->done_at <= ((Gpu *)context)->now;
}

static void frame_ring(void) {
    static const unsigned rates[] = {1, 37, 60, 984};
    enum { FRAMES = 984 };
    static Fence fences[FRAMES];
    for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r) {
        const uint64_t period = UINT64_C(1000000000) / rates[r];
        /* The GPU takes half, exactly one, and three and a half periods for a frame. */
        for (unsigned halves = 1; halves <= 7; halves += halves == 1 ? 1 : 5) {
            memset(fences, 0, sizeof fences);
            Gpu gpu = {0};
            SysFrameRing ring = {0};
            const SysFrameRingOps ops = {gpu_wait, gpu_release, &gpu, gpu_signaled};
            uint64_t gpu_free = 0;
            int stalls = 0, captures = 0;
            for (int frame = 0; frame < FRAMES; ++frame) {
                const bool ready = sys_frame_ring_ready(&ring, &ops);
                const uint64_t before = gpu.now;
                Test_Check(sys_frame_ring_begin(&ring, &ops), "begin");
                Test_Check(!ready || gpu.now == before, "a ready ring never waits");
                stalls += gpu.now != before;
                const bool capture = frame % 37 == 36;
                if (!capture) {
                    gpu_free = (gpu_free > gpu.now ? gpu_free : gpu.now) + period * halves / 2;
                    fences[frame].done_at = gpu_free;
                    ++gpu.held;
                } else {
                    ++captures;
                }
                sys_frame_ring_end(&ring, capture ? NULL : &fences[frame]);
                Test_Check(gpu.held <= SYS_FRAME_RING_SLOTS && ring.next < SYS_FRAME_RING_SLOTS,
                           "two frames at most");
                gpu.now += period;
            }
            Test_Check(halves <= 2 ? stalls == 0 : stalls > FRAMES / 4,
                       "only a slow GPU stalls the loop");
            sys_frame_ring_clear(&ring, &ops);
            sys_frame_ring_clear(&ring, &ops);
            int released = 0;
            for (int frame = 0; frame < FRAMES; ++frame) {
                Test_Check(fences[frame].releases == (frame % 37 == 36 ? 0 : 1) &&
                               fences[frame].waits <= 1,
                           "each fence is freed once");
                released += fences[frame].releases;
            }
            Test_Check(gpu.held == 0 && released == FRAMES - captures && ring.next == 0,
                       "nothing is left held");
        }
    }
}

int main(void) {
    layouts();
    split_refusals();
    math_scales();
    badges();
    text_helpers();
    frame_ring();
    return 0;
}
