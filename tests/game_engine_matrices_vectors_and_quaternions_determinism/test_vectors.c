/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module Vector, angle, decay and quaternion math of the engine. */
#include "engine_math.h"

#include <float.h>

extern float g_frameElapsedTime;

static void CheckVectors(void) {
    Vec3 a = {3, -4, 12}, b = {-2, 7, 0.5F}, out;
    Graphu64_CrossVectors(&out, &a, &b);
    Math_CheckNear(Vec3_Dot(out, a), 0.0F, 1e-4F, "cross is normal to the left operand");
    Math_CheckNear(Vec3_Dot(out, b), 0.0F, 1e-4F, "cross is normal to the right operand");
    Graphu64_AddVec3(&out, &a, &b);
    Math_CheckArray(&out.x, (const float[]){1, 3, 12.5F}, 3, 0.0F, "add");
    Graphu64_SubtractVectors(&out, &a, &b);
    Math_CheckArray(&out.x, (const float[]){5, -11, 11.5F}, 3, 0.0F, "subtract");
    Graphu64_MultiplyVectorComponents(&out, &a, &b);
    Math_CheckArray(&out.x, (const float[]){-6, -28, 6}, 3, 0.0F, "component product");
    Graphu64_ScaleVector(&out, &a, -2.0F);
    Math_CheckArray(&out.x, (const float[]){-6, 8, -24}, 3, 0.0F, "scale");
    Graphu64_InterpolateVector(&out, 0.5F, &a, &b);
    Math_CheckArray(&out.x, (const float[]){0.5F, 1.5F, 6.25F}, 3, 0.0F, "lerp");
    Math_CheckNear(Graphu64_GetSquaredDistance(&a.x, &b.x), 278.25F, 0.0F, "squared distance");
    Math_CheckNear(Graphu64_GetPointDistance(&a.x, &b.x), sqrtf(278.25F), 0.0F, "distance");

    Vec3 unit = a;
    Graphu64_NormalizeVec3(&unit.x);
    Math_CheckNear(Vec3_Length(unit), 1.0F, 1e-6F, "normalize");

    const float magnitudes[] = {0.0F, FLT_TRUE_MIN, FLT_MIN, 1e-30F, 1e30F, FLT_MAX};
    for (size_t i = 0; i < sizeof magnitudes / sizeof *magnitudes; ++i) {
        const float m = magnitudes[i];
        float v[3] = {m, -m, m};
        Graphu64_NormalizeVec3(v);
        Test_Check(Math_Finite(v, 3), "extreme normalize stays finite");
        float limited[3] = {m, -m, m};
        Graphu64_LimitVectorLength(limited, 1.0F);
        Test_Check(Math_Finite(limited, 3), "extreme limit stays finite");
        Vec3 motion = {m, -m, m};
        Graphu64_ClampMotionLength(&motion, 1.0F);
        Test_Check(Math_Finite(&motion.x, 3), "extreme clamp stays finite");
    }

    float limited[3] = {30, 40, 0};
    Test_Check(Graphu64_LimitVectorLength(limited, 5.0F) == 1, "limit reports a change");
    Math_CheckArray(limited, (const float[]){3, 4, 0}, 3, 1e-6F, "limited length");
    Test_Check(Graphu64_LimitVectorLength(limited, 50.0F) == 0, "limit leaves short vectors");
    Vec3 motion = {30, 40, 0};
    Graphu64_ClampMotionLength(&motion, 10.0F);
    Math_CheckArray(&motion.x, (const float[]){6, 8, 0}, 3, 1e-6F, "clamped motion");

    Vec3 normal = {0, 1, 0};
    Graphu64_ProjectVectorOntoPlane(&out, &a, &normal);
    Math_CheckArray(&out.x, (const float[]){3, 0, 12}, 3, 0.0F, "plane projection");
    Graphu64_ReflectVector(&out, &a, &normal, 1.0F);
    Math_CheckArray(&out.x, (const float[]){3, 4, 12}, 3, 0.0F, "reflection");
    out = Graphu64_ProjectVectorPreservingLength(&a, &normal);
    Math_CheckNear(Vec3_Length(out), 13.0F, 1e-5F, "projection keeps length");
    Math_CheckNear(out.y, 0.0F, 0.0F, "projection lies in the plane");
    out = Graphu64_ProjectVectorPreservingLength(&normal, &normal);
    Math_CheckNear(Vec3_Length(out), 0.0F, 0.0F, "vector along the normal projects to zero");
    Vec3 x = {1, 0, 0}, y = {0, 1, 0};
    Graphu64_ProjectOntoCrossNormal(&out, &a, &x, &y);
    Math_CheckArray(&out.x, (const float[]){0, 0, 12}, 3, 0.0F, "cross normal projection");
    Graphu64_ProjectOntoCrossNormal(&out, &a, &x, &x);
    Math_CheckArray(&out.x, (const float[]){0, 0, 0}, 3, 0.0F, "parallel cross normal");

    Vec3 low = {0, 0, 0}, high = {10, 10, 20};
    Graphu64_InterpolateAtHeight(&out, &low, &high, 2.5F);
    Math_CheckArray(&out.x, (const float[]){2.5F, 2.5F, 5}, 3, 0.0F, "height crossing");
    Graphu64_InterpolateAtHeight(&out, &low, &low, 2.5F);
    Math_CheckArray(&out.x, &low.x, 3, 0.0F, "flat segment returns its start");

    Mat4 m;
    Graphu64_BuildTranslationMatrix(m.m, 5, 0, 0);
    Graphu64_TransformDirection(m.m, &a, &out);
    Math_CheckArray(&out.x, &a.x, 3, 0.0F, "direction ignores translation");
    BuildYawMatrix(m.m, 0.6F);
    TranslateMatrix((char *)m.m, 1, 2, 3);
    Bounds box = {{-1, -2, -3}, {4, 5, 6}}, turned;
    float rows[4][4];
    memcpy(rows, m.m, sizeof rows);
    Graphu64_TransformBoundingBox(rows, &box, &turned);
    for (unsigned corner = 0; corner < 8; ++corner) {
        Vec3 p = {corner & 1U ? box.max[0] : box.min[0], corner & 2U ? box.max[1] : box.min[1],
                  corner & 4U ? box.max[2] : box.min[2]};
        Graphu64_TransformPoint(m.m, &p, &out);
        const float q[3] = {out.x, out.y, out.z};
        for (int axis = 0; axis < 3; ++axis)
            Test_Check(q[axis] >= turned.min[axis] - 1e-5F && q[axis] <= turned.max[axis] + 1e-5F,
                       "turned box holds every corner");
    }
}

static void CheckEdges(void) {
    Vec3 start = {0, 0, 0}, end = {3, 4, 12}, point = {1, 0, -1};
    Edge edge;
    Graphu64_InitializeEdge(&edge, &start, &end);
    Math_CheckArray(&edge.normal.x, (const float[]){12, 0, -3}, 3, 0.0F, "edge normal");
    Graphu64_NormalizeEdgeDirection(&edge);
    Math_CheckNear(Vec3_Length(edge.unit), 1.0F, 1e-6F, "edge unit direction");
    Graphu64_NormalizeEdgeHorizontal(&edge);
    Math_CheckNear(edge.unit.x * edge.unit.x + edge.unit.z * edge.unit.z, 1.0F, 1e-6F,
                   "edge horizontal direction");
    Test_Check(Graphu64_IsPointOnPositiveEdgeSide(&edge, &point) == 1, "positive side");
    Test_Check(Graphu64_IsPointOnPositiveEdgeSide(&edge, &start) == 0, "on the line");
    float parameter = 0.0F;
    Test_Check(
        Graphu64_GetHorizontalIntersectionParameter(&edge.start.x, &edge.start.x, &parameter) == 0,
        "parallel edges do not intersect");

    Graphu64_InitializeEdge(&edge, &start, &start);
    Graphu64_NormalizeEdgeDirection(&edge);
    Math_CheckNear(Vec3_Length(edge.unit), 0.0F, 0.0F, "zero length edge");
    Graphu64_NormalizeEdgeHorizontal(&edge);
    Math_CheckNear(Vec3_Length(edge.unit), 0.0F, 0.0F, "zero length horizontal edge");
}

static float Turns(float angle) {
    return remainderf(angle, TAU_F);
}

static void CheckAngles(void) {
    for (int i = -48; i <= 48; ++i)
        for (int j = -48; j <= 48; j += 7) {
            const float a = (float)i * 0.37F, b = (float)j * 0.53F;
            const float shortest = Turns(a - b);
            Math_CheckNear(Graphu64_GetAngleDistance(a, b), fabsf(shortest), 1e-4F,
                           "angle distance");
            const float difference = Graphu64_GetWrappedDifference(a, b);
            Test_Check(fabsf(difference) <= PI_F + 1e-4F, "wrapped difference is shortest");
            Math_CheckNear(Turns(difference - (a - b)), 0.0F, 1e-4F, "wrapped difference");
            const float negated = Graphu64_GetNegatedWrappedDifference(a, b);
            Test_Check(fabsf(negated) <= PI_F + 1e-4F, "negated difference is wrapped");
            Math_CheckNear(Turns(negated - (b - a)), 0.0F, 1e-4F, "negated difference");
            const float half = Graphu64_InterpolateWrappedValue(0.25F, a, b);
            Test_Check(fabsf(half) <= PI_F + 1e-4F, "interpolated angle is wrapped");
            Math_CheckNear(Turns(half - (a - 0.25F * shortest)), 0.0F, 1e-4F, "shortest arc lerp");
        }
    const float edges[] = {0.0F,   -0.0F,  PI_F,    -PI_F,    TAU_F,    -TAU_F,
                           1e-30F, 500.0F, -500.0F, 10000.0F, -10000.0F};
    for (size_t i = 0; i < sizeof edges / sizeof *edges; ++i) {
        float wrapped = edges[i];
        Graphu64_WrapPeriodicValue(&wrapped);
        Test_Check(wrapped >= -PI_F - 1e-6F && wrapped <= PI_F + 1e-6F, "wrap range");
        /* One period is taken off per step, so the rounding adds up over large angles. */
        Math_CheckNear(Turns(wrapped - edges[i]), 0.0F, 5e-2F, "wrap keeps the heading");
        Math_CheckNear(Turns(Graphu64_NegateWrappedValue(edges[i]) + wrapped), 0.0F, 5e-2F,
                       "negated wrap");
    }

    for (int i = -100; i <= 100; ++i) {
        const float c = (float)i / 100.0F;
        Math_CheckNear(Graphu64_ArcCos(c), acosf(c), 0.05F, "table arc cosine");
    }
    Test_Check(isfinite(Graphu64_ArcCos(1000.0F)) && isfinite(Graphu64_ArcCos(-1000.0F)),
               "out of domain cosine is clamped");

    const Vec3 directions[] = {{0, 0, 0},   {1, 0, 0},      {-1, 0, 0},       {0, 1, 0},
                               {0, -1, 0},  {0, 0, 1},      {0, 0, -1},       {1, 1, 1},
                               {-3, 2, -1}, {1e-30F, 0, 0}, {1e30F, 0, 1e30F}};
    for (size_t i = 0; i < sizeof directions / sizeof *directions; ++i) {
        Vec3 d = directions[i];
        const float heading = Graphu64_GetHorizontalAngle(&d);
        const float pitch = Graphu64_GetVerticalAngle(&d.x);
        Test_Check(isfinite(heading) && fabsf(heading) <= TAU_F, "horizontal angle");
        Test_Check(isfinite(pitch) && fabsf(pitch) <= PI_F, "vertical angle");
    }
}

/* Each decay must reach its target without passing it, in the step count the frame time implies. */
static int CheckRate(const TestMatrixRate *rate, void *user) {
    (void)user;
    const float dt = (float)TestMatrix_FrameSeconds(rate);
    g_frameElapsedTime = dt;
    const int expected = (int)rate->hz * 2;

    float positive = 10.0F, negative = -10.0F, approach = -4.0F;
    int steps = 0;
    while ((positive != 0.0F || negative != 0.0F || approach != 6.0F) && steps <= expected + 2) {
        const float p = Graphu64_DecayToZero(positive, 5.0F, g_frameElapsedTime);
        const float n = Graphu64_DecayToZero(negative, 5.0F, g_frameElapsedTime);
        const float a = Graphu64_ApproachValue(approach, 6.0F, 5.0F, g_frameElapsedTime);
        Test_Check(p >= 0.0F && p <= positive, rate->label);
        Test_Check(n <= 0.0F && n >= negative, rate->label);
        Test_Check(a >= approach && a <= 6.0F, rate->label);
        positive = p;
        negative = n;
        approach = a;
        ++steps;
    }
    Test_Check(abs(steps - expected) <= 2, rate->label);
    Math_CheckNear(Graphu64_DecayToZero(0.0F, 5.0F, g_frameElapsedTime), 0.0F, 0.0F, rate->label);
    Math_CheckNear(Graphu64_DecayToZero(FLT_MIN, FLT_MAX, g_frameElapsedTime), 0.0F, 0.0F, rate->label);

    float countdown = 1.0F;
    steps = 1;
    while (!Graphu64_UpdateCountdown(&countdown) && steps <= (int)rate->hz + 2)
        ++steps;
    Test_Check(abs(steps - (int)rate->hz) <= 1 && countdown == 0.0F, rate->label);

    float value = 0.0F, eased = 8.0F;
    for (int i = 0; i < (int)rate->hz * 4; ++i) {
        value = Graphu64_IntegrateBoundedValue(value, 3.0F, 2.0F, g_frameElapsedTime);
        Graphu64_EaseValueToward(&eased, -8.0F, 4.0F, g_frameElapsedTime);
        Test_Check(value <= 2.0F && eased >= -8.0F, rate->label);
    }
    Math_CheckNear(value, 2.0F, 0.0F, rate->label);
    Math_CheckNear(eased, -8.0F, 1e-3F, rate->label);
    Graphu64_EaseValueToward(&eased, 3.0F, 1.0F, g_frameElapsedTime);
    Math_CheckNear(eased, 3.0F, 0.0F, "unit ease rate snaps");

    /* The quaternion approach counts frame time in 60 Hz ticks. */
    g_frameElapsedTime = 60.0F * dt;
    Quat rotation = {0, 0, 0, 1};
    Quat target = Quat_AxisAngle((Vec3){1, 2, 3}, 2.0F);
    for (int i = 0; i < (int)rate->hz * 3; ++i) {
        Graphu64_ApproachQuaternion(&rotation, &target, g_frameElapsedTime);
        Test_Check(Math_Finite(&rotation.x, 4), rate->label);
    }
    const float dot = rotation.x * target.x + rotation.y * target.y + rotation.z * target.z +
                      rotation.w * target.w;
    Math_CheckNear(fabsf(dot), 1.0F, 1e-3F, rate->label);

    int32_t moved = 0;
    for (int i = 0; i < (int)rate->hz; ++i)
        moved = Graphu64_IntegrateBoundedInteger(moved, 10, 100000);
    printf("observed: %s IntegrateBoundedInteger velocity 10 over 60 ticks of frames moved %d\n",
           rate->label, (int)moved);
    return 0;
}

static float QuatDot(Quat a, Quat b) {
    return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}

/* Called by name: the units take their own quaternion type, which a function pointer may not
 * rename. */
static void Interpolate(int unit, Quat *out, float amount, Quat *from, Quat *to) {
    if (unit == 0)
        Graphu64_InterpolateQuaternionArc(out, amount, from, to);
    else
        Graphu64_InterpolateQuaternionWithLinearFallback(out, amount, from, to);
}

static void CheckQuaternions(void) {
    const Quat a = Quat_AxisAngle((Vec3){1, 2, 3}, 0.8F);
    const Quat b = Quat_AxisAngle((Vec3){-2, 0.5F, 1}, 2.4F);
    const Quat negated = {-b.x, -b.y, -b.z, -b.w};
    Quat from = a, to = b, far = negated, product, out, other;

    Mat4 ma, mb, mp, composed;
    MatrixFromQuaternion(&from.x, ma.m);
    MatrixFromQuaternion(&to.x, mb.m);
    MultiplyQuaternions(&product, &from, &to);
    MatrixFromQuaternion(&product.x, mp.m);
    Graphu64_MultiplyAffineMatrices(composed.m, ma.m, mb.m);
    Math_CheckArray(mp.m, composed.m, 16, 1e-6F, "quaternion product composes left then right");

    for (int f = 0; f < 2; ++f) {
        for (int i = 0; i <= 20; ++i) {
            const float t = (float)i / 20.0F;
            Interpolate(f, &out, t, &from, &to);
            Interpolate(f, &other, t, &from, &far);
            Math_CheckNear(QuatDot(out, out), 1.0F, 0.05F, "interpolation stays unit");
            Math_CheckArray(&out.x, &other.x, 4, 0.0F, "both signs take the shortest arc");
        }
        Interpolate(f, &out, 0.0F, &from, &to);
        Math_CheckArray(&out.x, &a.x, 4, 0.02F, "interpolation starts at from");
        Interpolate(f, &out, 1.0F, &from, &to);
        Math_CheckNear(fabsf(QuatDot(out, b)), 1.0F, 0.02F, "interpolation ends at to");
        Interpolate(f, &out, 0.5F, &from, &from);
        Math_CheckArray(&out.x, &a.x, 4, 0.02F, "coincident interpolation");
        Quat zero = {0, 0, 0, 0};
        Interpolate(f, &out, 0.5F, &zero, &zero);
        Test_Check(Math_Finite(&out.x, 4), "zero quaternion interpolation");
    }
    Graphu64_InterpolateQuaternionComponents(&out, 0.0F, &from, &to);
    Math_CheckArray(&out.x, &a.x, 4, 0.0F, "component lerp start");

    Quat scaled = {a.x * 7, a.y * 7, a.z * 7, a.w * 7};
    Graphu64_NormalizeQuaternion(&scaled.x);
    Math_CheckArray(&scaled.x, &a.x, 4, 1e-6F, "quaternion normalize");
    const float magnitudes[] = {0.0F, FLT_TRUE_MIN, 1e30F, FLT_MAX};
    for (int i = 0; i < 4; ++i) {
        Quat q = {magnitudes[i], -magnitudes[i], magnitudes[i], -magnitudes[i]};
        Graphu64_NormalizeQuaternion(&q.x);
        Test_Check(Math_Finite(&q.x, 4), "extreme quaternion normalize");
    }

    const Vec3 directions[] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {-3, 2, -1}, {0, 0, 0}};
    for (int i = 0; i < 5; ++i) {
        Vec3 d = directions[i], z = {0, 0, 1}, aimed;
        Quat q = Graphu64_BuildDirectionQuaternion(&d);
        Math_CheckNear(QuatDot(q, q), 1.0F, 1e-5F, "direction quaternion is unit");
        MatrixFromQuaternion(&q.x, ma.m);
        Graphu64_TransformDirection(ma.m, &z, &aimed);
        if (Vec3_Length(d) > 0.0F)
            Math_CheckNear(Vec3_Dot(aimed, d) / Vec3_Length(d), 1.0F, 1e-3F,
                           "direction quaternion aims Z");
    }

    /* Headings on the z axis and close to it, each way. */
    const float leans[] = {0.0F, 1e-6F, 1e-4F, 1e-3F, 4e-3F, 5e-3F, 0.02F, 0.1F};
    for (int i = 0; i < 16; ++i) {
        const float lean = leans[i / 2];
        Vec3 d = {0.6F * lean, -0.8F * lean, i % 2 == 0 ? 1.0F : -1.0F}, z = {0, 0, 1}, aimed;
        const float length = Vec3_Length(d);
        Quat q = Graphu64_BuildDirectionQuaternion(&d);
        Math_CheckNear(QuatDot(q, q), 1.0F, 1e-6F, "a heading near z gives a unit quaternion");
        MatrixFromQuaternion(&q.x, ma.m);
        Graphu64_TransformDirection(ma.m, &z, &aimed);
        Math_CheckNear(aimed.x, d.x / length, 1e-6F, "a heading near z keeps its x");
        Math_CheckNear(aimed.y, d.y / length, 1e-6F, "a heading near z keeps its y");
        Math_CheckNear(aimed.z, d.z / length, 1e-6F, "a heading near z keeps its side");
    }
}

/* Behaviour that looks wrong today. Reported, not asserted. */
static void ReportFindings(void) {
    volatile float huge = 1e20F;
    printf("observed: 1e20 - 2pi == 1e20 is %d, so the wrap loops cannot end\n",
           huge - TAU_F == huge);
    float tiny[3] = {1e-30F, 0, 0}, large[3] = {1e30F, 0, 0};
    Graphu64_NormalizeVec3(tiny);
    Graphu64_NormalizeVec3(large);
    printf("observed: NormalizeVec3 of 1e-30 gives %g and of 1e30 gives %g\n", (double)tiny[0],
           (double)large[0]);
}

int main(void) {
    CheckVectors();
    CheckEdges();
    CheckAngles();
    CheckQuaternions();
    Test_Check(TestMatrix_EachRate(CheckRate, NULL) == 0, "rate sweep");
    ReportFindings();
    return 0;
}
