/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The camera spline builder and evaluator on 0, 1 and many points and hostile weights, and the
 * packed curve decoder on empty, short, long and saturating streams. */
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/VECTOR3.H"
#include "ENGINE/CURVE.H"
#include "TYPES.H"
#include "test_check.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

extern void Track_SolveSplineSecondDerivatives(s32 n, f32 *ys, f32 *xs, f32 *out);
extern void Track_BuildWeightedSpline(s32 count, CVector3 *points, f32 *weights, Spline *spline);
extern CVector3 Track_EvaluateCameraSpline(SplineNode *nodes, s32 count, f32 w);
extern s32 Curve_DecodePackedChannels(s16 **destinations, void *encoded, s32 channel_count);

/* The game links no decoder caller and defines none of the decoder's globals, so the test holds
 * them. All four predictor pairs are zero: a sample is the head plus the sum of its scaled deltas.
 */
u32 g_curvePredictorBitWindow;
u32 g_curveSampleBitWindow;
s32 g_curvePredictorBitCount;
s32 g_curveSampleBitCount_de;
void *g_curvePredictorByteCursor;
void *g_curveSampleByteCursor;
s32 g_curvePredictorFirstCoefficients[4];
s32 g_curvePredictorSecondCoefficients[4];

enum { MAX_BLOCKS = 16 };

static void *s_blocks[MAX_BLOCKS];
static int s_live;

/* The linker sends the cache calls of the game units here. */
void *scratch_allocate(s32 size) __asm__("__wrap_Cache_AllocateMemory");
void scratch_free(void *allocation) __asm__("__wrap_Cache_FreeMemory");

/* Exact sized blocks, so an address sanitizer sees any step past a scratch array. */
void *scratch_allocate(s32 size) {
    Test_Check(size >= 0 && s_live < MAX_BLOCKS, "a sane scratch request");
    void *block = malloc((size_t)size);
    for (int i = 0; i < MAX_BLOCKS; i++) {
        if (!s_blocks[i]) {
            s_blocks[i] = block;
            s_live++;
            return block;
        }
    }
    return NULL;
}

void scratch_free(void *allocation) {
    for (int i = 0; i < MAX_BLOCKS; i++) {
        if (s_blocks[i] == allocation) {
            s_blocks[i] = NULL;
            s_live--;
            free(allocation);
            return;
        }
    }
    Test_Check(false, "a scratch block is freed once");
}

static void drop_blocks(void) {
    for (int i = 0; i < MAX_BLOCKS; i++) {
        free(s_blocks[i]);
        s_blocks[i] = NULL;
    }
    s_live = 0;
}

static bool near(float a, float b, float tolerance) {
    return fabsf(a - b) <= tolerance;
}

static bool finite_point(CVector3 p) {
    return isfinite(p.x) && isfinite(p.y) && isfinite(p.z);
}

static void test_second_derivatives(void) {
    float one_y = 5.0f, one_x = 0.0f, one = 99.0f;
    Track_SolveSplineSecondDerivatives(1, &one_y, &one_x, &one);
    Test_Check(one == 0.0f && s_live == 0, "one point has no curvature and needs no scratch");

    float x2[2] = {0, 1}, y2[2] = {3, 9}, d2[2] = {7, 7};
    Track_SolveSplineSecondDerivatives(2, y2, x2, d2);
    Test_Check(d2[0] == 0.0f && d2[1] == 0.0f, "two points make a line");

    float x3[3] = {0, 1, 2}, y3[3] = {0, 1, 0}, d3[3];
    Track_SolveSplineSecondDerivatives(3, y3, x3, d3);
    Test_Check(d3[0] == 0.0f && near(d3[1], -3.0f, 1e-6f) && d3[2] == 0.0f,
               "natural spline over a bump");

    float x4[4] = {0, 1, 2, 3}, y4[4] = {0, 1, 1, 0}, d4[4];
    Track_SolveSplineSecondDerivatives(4, y4, x4, d4);
    Test_Check(near(d4[1], -1.2f, 1e-6f) && near(d4[2], -1.2f, 1e-6f),
               "natural spline over a plateau");

    float same_x[3] = {1, 1, 1}, d[3] = {5, 5, 5};
    Track_SolveSplineSecondDerivatives(3, y3, same_x, d);
    Test_Check(d[0] == 0.0f && d[1] == 0.0f && d[2] == 0.0f,
               "repeated positions give zero, not NaN");
    Test_Check(s_live == 0, "scratch freed");
}

static Spline *new_spline(int count) {
    size_t nodes = count > 0 ? (size_t)count : 1;
    Spline *spline = calloc(1, offsetof(Spline, nodes) + nodes * sizeof(SplineNode));
    Test_Check(spline != NULL, "memory");
    return spline;
}

static void test_empty_and_single(void) {
    CVector3 nothing = Track_EvaluateCameraSpline(NULL, 0, 1.0f);
    Test_Check(nothing.x == 0 && nothing.y == 0 && nothing.z == 0, "no nodes give the origin");
    nothing = Track_EvaluateCameraSpline(NULL, -5, NAN);
    Test_Check(nothing.x == 0 && nothing.y == 0 && nothing.z == 0,
               "a negative count gives the origin");

    Spline *empty = new_spline(0);
    Track_BuildWeightedSpline(0, NULL, NULL, empty);
    Test_Check(empty->count == 0 && empty->nodeSize == 36 && s_live == 0, "empty spline");
    free(empty);

    CVector3 point = {1, 2, 3};
    Spline *single = new_spline(1);
    Track_BuildWeightedSpline(1, &point, NULL, single);
    static const float weights[] = {-INFINITY, -1.0f, 0.0f, 1.0f, INFINITY, NAN};
    for (size_t i = 0; i < sizeof weights / sizeof *weights; i++) {
        CVector3 at = Track_EvaluateCameraSpline(single->nodes, single->count, weights[i]);
        Test_Check(at.x == 1 && at.y == 2 && at.z == 3, "one node is the path at every weight");
    }
    free(single);
    /* The one point build keeps its three scratch arrays, so they are dropped here. */
    drop_blocks();
}

static void test_path_weights(void) {
    CVector3 points[4] = {{0, 0, 0}, {10, 0, 0}, {10, 10, 0}, {10, 10, 10}};
    float weights[4] = {0, 1, 2, 3};
    Spline *spline = new_spline(4);
    Track_BuildWeightedSpline(4, points, weights, spline);
    Test_Check(s_live == 0, "scratch freed");
    Test_Check(spline->nodes[3].s == 30.0f, "arc length is the sum of the chords");

    for (int i = 0; i < 4; i++) {
        CVector3 at = Track_EvaluateCameraSpline(spline->nodes, 4, weights[i]);
        Test_Check(near(at.x, points[i].x, 1e-4f) && near(at.y, points[i].y, 1e-4f) &&
                       near(at.z, points[i].z, 1e-4f),
                   "the path goes through every node");
    }
    for (int i = -100; i <= 400; i++) {
        CVector3 at = Track_EvaluateCameraSpline(spline->nodes, 4, (float)i / 100.0f);
        Test_Check(finite_point(at), "every weight gives a finite point");
    }
    CVector3 before = Track_EvaluateCameraSpline(spline->nodes, 4, -FLT_MAX);
    CVector3 after = Track_EvaluateCameraSpline(spline->nodes, 4, INFINITY);
    CVector3 unknown = Track_EvaluateCameraSpline(spline->nodes, 4, NAN);
    Test_Check(before.x == 0 && after.z == 10 && unknown.x == 0 && unknown.z == 0,
               "outside holds the end nodes");
    free(spline);
}

static void test_hostile_weights_and_points(void) {
    CVector3 points[4] = {{0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {3, 0, 0}};
    CVector3 stacked[4] = {{5, 5, 5}, {5, 5, 5}, {5, 5, 5}, {5, 5, 5}};
    float cases[][4] = {
        {0, 0, 0, 0},  {-3, -2, -1, 0}, {3, 2, 1, 0},
        {0, 2, 1, 3},  {1, 1, 2, 2},    {0, FLT_TRUE_MIN, 1, 2},
        {-1, 0, 0, 1}, {0, 0, 0, 1},    {NAN, NAN, NAN, NAN},
    };
    for (size_t c = 0; c < sizeof cases / sizeof *cases; c++) {
        for (int shape = 0; shape < 2; shape++) {
            Spline *spline = new_spline(4);
            Track_BuildWeightedSpline(4, shape ? stacked : points, cases[c], spline);
            Test_Check(s_live == 0, "scratch freed");
            for (int i = -40; i <= 40; i++) {
                CVector3 at = Track_EvaluateCameraSpline(spline->nodes, 4, (float)i / 10.0f);
                Test_Check(finite_point(at), "hostile weights never give NaN or infinity");
                if (shape) {
                    Test_Check(at.x == 5 && at.y == 5 && at.z == 5, "stacked nodes stay in place");
                }
            }
            free(spline);
        }
    }
}

static void test_two_node_path(void) {
    CVector3 points[2] = {{0, 0, 0}, {0, 8, 0}};
    float weights[2] = {0, 1};
    Spline *spline = new_spline(2);
    Track_BuildWeightedSpline(2, points, weights, spline);
    float last = 0.0f;
    for (int i = 0; i <= 984; i++) {
        CVector3 at = Track_EvaluateCameraSpline(spline->nodes, 2, (float)i / 984.0f);
        Test_Check(at.x == 0 && at.z == 0 && at.y >= last - 1e-5f && at.y <= 8.0f + 1e-5f,
                   "a line runs one way");
        last = at.y;
    }
    Test_Check(last == 8.0f, "the path ends on the last node");
    free(spline);
}

/* A stream is the sample count, 6 control bits for each group of 4, then 8 head bits and 3 bits for
 * each sample. The channels share the control bits and read on through one sample stream. The
 * buffer holds two channels and 8 spare bytes for the refill of the two bit windows. */
static unsigned char *new_stream(unsigned count, size_t *length) {
    *length = 2 + (count + 3) / 4 * 6 / 8 + (2 * (8 + 3 * (size_t)count) + 7) / 8 + 8;
    unsigned char *stream = calloc(*length, 1);
    Test_Check(stream != NULL, "memory");
    stream[0] = (unsigned char)(count >> 8U);
    stream[1] = (unsigned char)count;
    return stream;
}

static void test_decode_silence(void) {
    static const unsigned counts[] = {0, 1, 3, 4, 5, 37, 984, 65535};
    for (size_t c = 0; c < sizeof counts / sizeof *counts; c++) {
        size_t length;
        unsigned char *stream = new_stream(counts[c], &length);
        s16 *first = malloc((counts[c] + 1) * sizeof *first);
        s16 *second = malloc((counts[c] + 1) * sizeof *second);
        Test_Check(first && second, "memory");
        first[counts[c]] = second[counts[c]] = 1234;
        s16 *channels[2] = {first, second};
        Test_Check(Curve_DecodePackedChannels(channels, stream, 2) == (s32)counts[c],
                   "returns the count");
        for (unsigned i = 0; i < counts[c]; i++) {
            Test_Check(first[i] == 0, "a zero stream is silent");
        }
        Test_Check(first[counts[c]] == 1234, "nothing past the count is written");
        free(second);
        free(first);
        free(stream);
    }
}

static void test_decode_extremes(void) {
    size_t length;
    unsigned char *stream = new_stream(4, &length);
    s16 out[4];
    s16 *channels[1] = {out};
    Test_Check(Curve_DecodePackedChannels(NULL, stream, 0) == 4,
               "no channels, no destinations needed");

    /* Coefficient pair 0 with shift 0 and zero deltas holds the head sample. */
    size_t head = 2 + 6 / 8;
    unsigned shift = 6; /* the control bits of one group end 6 bits into their byte */
    static const struct {
        unsigned char head;
        s16 value;
    } heads[] = {{0x7F, 32512}, {0x80, -32768}, {0xFF, -256}, {0x01, 256}};
    for (size_t h = 0; h < sizeof heads / sizeof *heads; h++) {
        memset(stream + 2, 0, length - 2);
        stream[head] = (unsigned char)(heads[h].head << shift);
        stream[head + 1] = (unsigned char)(heads[h].head >> (8 - shift));
        Curve_DecodePackedChannels(channels, stream, 1);
        Test_Check(out[0] == heads[h].value && out[3] == heads[h].value,
                   "the head sample sets the level");
    }

    /* A predictor code of shift 8 and four deltas of -4. */
    memset(stream + 2, 0, length - 2);
    stream[2] = 8;
    for (unsigned bit = shift + 8; bit < shift + 8 + 12; bit++) {
        if ((bit - shift - 8) % 3 == 2) {
            stream[head + bit / 8] |= (unsigned char)(1u << (bit % 8));
        }
    }
    Curve_DecodePackedChannels(channels, stream, 1);
    Test_Check(out[0] == -1024 && out[1] == -2048 && out[3] == -4096, "negative deltas integrate");

    /* The same walk from a head of -32768 stays on the 16 bit floor. */
    stream[head + (shift + 7) / 8] |= (unsigned char)(1u << ((shift + 7) % 8));
    Curve_DecodePackedChannels(channels, stream, 1);
    Test_Check(out[0] == -32768 && out[3] == -32768, "the output saturates");
    free(stream);
}

int main(void) {
    test_second_derivatives();
    test_empty_and_single();
    test_path_weights();
    test_hostile_weights_and_points();
    test_two_node_path();
    test_decode_silence();
    test_decode_extremes();
    return 0;
}
