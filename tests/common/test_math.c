/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_math.h"
#include "../test_check.h"
#include <math.h>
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
    Com_Random random = {0};
    const uint32_t states[] = {UINT32_C(0x58348c2d), UINT32_C(0xac13fdc4), UINT32_C(0x388c7eb9)};
    for (size_t i = 0; i < 3; ++i) {
        Test_Check(Com_RandomRange(&random, -0.0f, 0.0f) == 0 && random.state == states[i],
                   "zero-amplitude RNG still advances original stream");
    }
    /* us-rev1 0x80274B00, probe 20261018T034531720389Z.
     * The former 0.0001f scale produced 0x3fcb9ce3 instead. */
    random.state = UINT32_C(0x12345678);
    Test_Check(bits(Com_RandomRange(&random, -3.25f, 7.5f)) == UINT32_C(0x3fcb8983),
               "original nonzero random-range result bits");
    Test_Check(random.state == UINT32_C(0x98993d15), "original random-range state");
    puts("math: original numeric oracles, composition and native depth passed");
    return 0;
}
