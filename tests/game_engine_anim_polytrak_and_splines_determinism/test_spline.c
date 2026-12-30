/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The weighted camera spline over the real resource heap: construction, arc lengths, sampling,
 * endpoints and the release of every block. */
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "UTIL/HEAP.H"
#include "determinism.h"

#include <math.h>
#include <stdalign.h>

extern void Cache_InitializeResourceCache(s32 unused, s32 count);
extern void *Cache_AllocateMemory(s32 size);
extern void Cache_FreeMemory(void *allocation);
extern void Track_BuildWeightedSpline(s32 count, CVector3 *points, f32 *weights, Spline *spline);
extern CVector3 Track_EvaluateCameraSpline(SplineNode *nodes, s32 count, f32 w);

enum { HEAP_BYTES = 1048576, MAX_POINTS = 8 };

static alignas(16) char s_heap[HEAP_BYTES];

static void start_heap(int poison) {
    memset(s_heap, poison, sizeof s_heap);
    Heap_InitializeArena(&g_runtimeHeap, s_heap, HEAP_BYTES);
    Cache_InitializeResourceCache(0, 0);
}

static s32 free_bytes(void) {
    s32 total;
    u32 largest;

    Heap_GetFreeByteCounts((void *)&g_runtimeHeap, &total, &largest);
    return total;
}

typedef struct {
    int count;
    CVector3 points[MAX_POINTS];
    float weights[MAX_POINTS];
} Path;

static const Path k_paths[] = {
    {2, {{0, 0, 0}, {30, 40, 0}}, {0.0f, 1.0f}},
    {5,
     {{0, 0, 0}, {10, 5, 0}, {20, -5, 4}, {35, 0, 8}, {50, 20, 8}},
     {0.0f, 1.0f, 2.5f, 3.0f, 6.0f}},
    {8,
     {{-9, 1, 2},
      {-4, 8, 3},
      {0, 0, 0},
      {0, 0, 0},
      {5, 5, 5},
      {25, 5, -5},
      {26, 6, -6},
      {90, 0, 0}},
     {0.0f, 0.5f, 1.0f, 2.0f, 4.0f, 4.0f, 5.0f, 9.0f}},
};
enum { PATHS = sizeof k_paths / sizeof k_paths[0] };

static int same_point(CVector3 a, CVector3 b) {
    return fabsf(a.x - b.x) < 1e-3f && fabsf(a.y - b.y) < 1e-3f && fabsf(a.z - b.z) < 1e-3f;
}

static void digest_nodes(Digest *digest, const SplineNode *nodes, int count) {
    for (int i = 0; i < count; i++) {
        DIGEST_VALUE(digest, nodes[i].p);
        DIGEST_VALUE(digest, nodes[i].d2p);
        DIGEST_VALUE(digest, nodes[i].s);
        DIGEST_VALUE(digest, nodes[i].w);
        DIGEST_VALUE(digest, nodes[i].d2s);
    }
}

static uint64_t spline_scenario(int input, int hz, int poison) {
    Path path = k_paths[input];
    const int last = path.count - 1;
    Digest digest;

    Digest_Start(&digest);
    start_heap(poison);
    const s32 idle = free_bytes();
    const s32 bytes = (s32)(sizeof(Spline) + (size_t)path.count * sizeof(SplineNode));
    Spline *spline = Cache_AllocateMemory(bytes);
    Test_Check(spline != NULL, "the spline has storage");
    memset(spline, poison, (size_t)bytes);
    const s32 built = free_bytes();

    Track_BuildWeightedSpline(path.count, path.points, path.weights, spline);
    Test_Check(free_bytes() == built, "construction returns its scratch arrays");
    Test_Check(spline->count == path.count && spline->nodeSize == (s32)sizeof(SplineNode),
               "the header describes it");

    float length = 0.0f;
    for (int i = 0; i < path.count; i++) {
        if (i > 0) {
            const float dx = path.points[i].x - path.points[i - 1].x;
            const float dy = path.points[i].y - path.points[i - 1].y;
            const float dz = path.points[i].z - path.points[i - 1].z;

            length += sqrtf(dx * dx + dy * dy + dz * dz);
        }
        Test_Check(fabsf(spline->nodes[i].s - length) < 1e-3f,
                   "arc length is the sum of the chords");
    }
    digest_nodes(&digest, spline->nodes, path.count);

    const float end = path.weights[last];
    Test_Check(
        same_point(Track_EvaluateCameraSpline(spline->nodes, path.count, -1.0f), path.points[0]),
        "a weight before the path takes the first node");
    Test_Check(
        same_point(Track_EvaluateCameraSpline(spline->nodes, path.count, NAN), path.points[0]),
        "a weight that is no number takes the first node");
    Test_Check(same_point(Track_EvaluateCameraSpline(spline->nodes, path.count, end + 1.0f),
                          path.points[last]),
               "a weight past the path takes the last node");
    for (int i = 0; i < path.count; i++) {
        const CVector3 at = Track_EvaluateCameraSpline(spline->nodes, path.count, path.weights[i]);

        /* Nodes that share a weight are one knot, so only distinct ones land on their own point. */
        if (i == 0 || i == last ||
            (path.weights[i - 1] != path.weights[i] && path.weights[i + 1] != path.weights[i])) {
            Test_Check(same_point(at, path.points[i]), "the path goes through its nodes");
        }
        DIGEST_VALUE(&digest, at);
    }
    for (int tick = 0; tick <= hz; tick++) {
        Poison_Stack(poison);
        const CVector3 at =
            Track_EvaluateCameraSpline(spline->nodes, path.count, end * (float)tick / (float)hz);

        Test_Check(isfinite(at.x) && isfinite(at.y) && isfinite(at.z), "samples are finite");
        DIGEST_VALUE(&digest, at);
    }

    Cache_FreeMemory(spline);
    Test_Check(free_bytes() == idle, "teardown returns every byte");
    return digest.hash;
}

/* No node gives the origin and one node gives its point at every weight. */
static void check_short_paths(int poison) {
    CVector3 point = {7.0f, -8.0f, 9.0f};
    float weight = 3.0f;
    const CVector3 origin = {0.0f, 0.0f, 0.0f};
    union {
        Spline spline;
        unsigned char bytes[sizeof(Spline) + sizeof(SplineNode)];
    } built;

    start_heap(poison);
    memset(&built, poison, sizeof built);
    Track_BuildWeightedSpline(1, &point, &weight, &built.spline);
    for (int i = -2; i <= 8; i++) {
        Test_Check(same_point(Track_EvaluateCameraSpline(built.spline.nodes, 1, (float)i), point),
                   "one node is the path");
        Test_Check(same_point(Track_EvaluateCameraSpline(built.spline.nodes, 0, (float)i), origin),
                   "no node is the origin");
    }
}

int main(void) {
    Determinism_Check(spline_scenario, PATHS, "spline");
    check_short_paths(POISON_FIRST);
    check_short_paths(POISON_SECOND);
    return 0;
}
