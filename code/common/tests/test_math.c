/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_math.h"
#include "test_check.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint32_t bits(float value) {
    uint32_t result;
    memcpy(&result, &value, sizeof(result));
    return result;
}
static bool close_to(float a, float b) {
    return fabsf(a - b) < 0.00001f;
}
int main(void) {
    Com_Mat4 rotate, translate, combined, inverse, identity;
    Com_Mat4RotateY(&rotate, 1.5707963267948966f);
    Com_Mat4Identity(&translate);
    translate.elements[12] = 3;
    Com_Mat4Multiply(&combined, &translate, &rotate);
    Com_Vec3 result = Com_Mat4Point(&combined, (Com_Vec3){1, 0, 0});
    Test_Check(close_to(result.x, 3) && close_to(result.z, -1), "column-vector multiply order");
    Test_Check(Com_Mat4InverseAffine(&inverse, &combined), "invert translated rotation");
    Com_Mat4Multiply(&identity, &inverse, &combined);
    result = Com_Mat4Point(&identity, (Com_Vec3){4, 5, 6});
    Test_Check(close_to(result.x, 4) && close_to(result.y, 5) && close_to(result.z, 6),
               "affine inverse");
    Com_Quat yaw = {0, sinf(.4f), 0, cosf(.4f)}, pitch = {sinf(.3f), 0, 0, cosf(.3f)};
    Com_Mat4 a, b, product;
    Com_QuatMatrix(&a, yaw);
    Com_QuatMatrix(&b, pitch);
    Com_Mat4Multiply(&product, &a, &b);
    Com_QuatMatrix(&combined, Com_QuatMultiply(yaw, pitch));
    for (size_t i = 0; i < 16; ++i)
        Test_Check(close_to(product.elements[i], combined.elements[i]),
                   "Hamilton order agrees with matrix product");
    /* Actual pinned original numeric oracle: computed FOV, not raw75degrees. */
    float radians = 75.0f * 0.017453294f;
    float horizontal = (sinf(radians) / cosf(radians)) * 1.2792794f;
    float vertical = horizontal / 1.333333f;
    float fov = Com_Acos(sqrtf(1.0f / (vertical * vertical + 1.0f))) * 57.295776f;
    Test_Check(bits(fov) == UINT32_C(0x4294cb02), "original cold FOV oracle bits");
    Test_Check(Com_Mat4Perspective(&combined, fov, horizontal / vertical, 16, 1024),
               "native perspective");
    /* Native libc trig differs from the original polynomial by one ULP here;
     * preserve the measured optical tolerance, not a hardware rounding cache. */
    Test_Check(bits(combined.elements[0]) >= UINT32_C(0x3f7cf77d) &&
                   bits(combined.elements[0]) <= UINT32_C(0x3f7cf77f) &&
                   bits(combined.elements[5]) >= UINT32_C(0x3fa8a4fb) &&
                   bits(combined.elements[5]) <= UINT32_C(0x3fa8a4fd),
               "original perspective xy oracle within one ULP");
    float near_depth = (combined.elements[10] * -16 + combined.elements[14]) / 16;
    float far_depth = (combined.elements[10] * -1024 + combined.elements[14]) / 1024;
    Test_Check(close_to(near_depth, 0) && close_to(far_depth, 1),
               "native depth0..1 without packed matrices");
    Test_Check(Com_Acos(1) == 0 && close_to(Com_Acos(-1), 3.1415927f) && isnan(Com_Acos(NAN)),
               "acos boundary contract");
    float midpoint = 0x1.304c14p-7f; /* Actual original oracle midpoint counterexample. */
    Test_Check(Com_Acos(midpoint) != acosf(midpoint),
               "sample interpolation is not a libc shortcut");
    Test_Check(isnan(Com_Acos(INFINITY)) && isnan(Com_Acos(-INFINITY)) && Com_Acos(2) == 0 &&
                   close_to(Com_Acos(-2), 3.1415927f),
               "acos of a hostile cosine");
    static const float hostile[] = {NAN, INFINITY, -INFINITY, 0.0f, -1.0f};
    const Com_Mat4 before = combined;
    for (size_t i = 0; i < sizeof hostile / sizeof *hostile; ++i)
        Test_Check(!Com_Mat4Perspective(&combined, hostile[i], 1, 1, 2) &&
                       !Com_Mat4Perspective(&combined, 60, hostile[i], 1, 2) &&
                       !Com_Mat4Perspective(&combined, 60, 1, hostile[i], 2) &&
                       !Com_Mat4Perspective(&combined, 60, 1, 1, hostile[i]),
                   "a hostile perspective number is refused");
    Test_Check(!Com_Mat4Perspective(&combined, 180, 1, 1, 2) && !Com_Mat4Perspective(&combined, 60, 1, 2, 2),
               "a straight angle and an empty depth are refused");
    for (size_t i = 0; i < 16; ++i)
        Test_Check(bits(before.elements[i]) == bits(combined.elements[i]), "a refused perspective writes nothing");
    Com_Mat4 flat = {0};
    Test_Check(!Com_Mat4InverseAffine(&inverse, &flat), "a flat matrix has no inverse");
    flat.elements[0] = NAN;
    Test_Check(!Com_Mat4InverseAffine(&inverse, &flat), "a matrix with no number has no inverse");
    const Com_Vec3 here = {1, 2, 3}, up = {0, 1, 0};
    Test_Check(!Com_Mat4LookAt(&combined, here, here, up) && !Com_Mat4LookAt(&combined, here, (Com_Vec3){1, 9, 3}, up) &&
                   !Com_Mat4LookAt(&combined, here, (Com_Vec3){NAN, 2, 3}, up),
               "a camera with no direction is refused");
    Com_Plane plane;
    Test_Check(!Com_PlaneFromPoints(&plane, here, here, here) &&
                   !Com_PlaneFromPoints(&plane, here, up, (Com_Vec3){INFINITY, 0, 0}),
               "points with no plane are refused");
    Com_Bounds bounds = {{1, 1, 1}, {1, 1, 1}};
    Com_PointBounds(&bounds, NULL, 0);
    Test_Check(bounds.min.x == 0 && bounds.max.z == 0, "no points have empty bounds");
    puts("math: original numeric oracles, composition and native depth passed");
    return 0;
}
