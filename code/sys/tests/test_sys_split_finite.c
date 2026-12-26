/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The split camera's decisions (qcommon/com_split.h) refuse values that are not finite: a listener direction, an
 * aspect and the clamp of a view never come out as NaN or infinite. */
#include "qcommon/com_split.h"

#include <math.h>

#include "test_check.h"

static void forward_refuses_a_row_without_a_finite_direction(void) {
    static const float bad[] = {INFINITY, -INFINITY, NAN, 3.0e38f};
    for (int element = 2; element <= 10; element += 4) {
        for (int i = 0; i < 4; i++) {
            float matrix[16] = {0};
            float forward[3] = {5.0f, 6.0f, 7.0f};
            matrix[2] = 1.0f;
            matrix[element] = bad[i];
            Test_Check(!Com_SplitForward(matrix, forward), "a direction row that is not finite is refused");
            Test_Check(forward[0] == 5.0f && forward[1] == 6.0f && forward[2] == 7.0f, "a refusal writes no forward");
        }
    }
}

static void aspect_and_clamp_refuse_values_that_are_not_finite(void) {
    Test_Check(Com_SplitAspect(INFINITY, INFINITY) == 0.0f, "two infinite sides have no aspect");
    Test_Check(Com_SplitAspect(INFINITY, 240.0f) == 0.0f, "an infinite width has no aspect");
    Test_Check(Com_SplitAspect(3.0e38f, 1.0e-6f) == 0.0f, "an aspect that overflows is none");
    Com_SurfaceEdges out = {1.0f, 1.0f, 1.0f, 1.0f};
    Test_Check(!Com_SplitClamp(0.0f, 0.0f, 500.0f, 300.0f, NAN, 240.0f, &out) && out.right == 0.0f,
               "a NaN surface gives an empty rectangle");
    Test_Check(!Com_SplitClamp(0.0f, 0.0f, 10.0f, 10.0f, 427.0f, INFINITY, &out), "an infinite surface is refused");
    Test_Check(!Com_SplitClamp(0.0f, NAN, 10.0f, 10.0f, 427.0f, 240.0f, &out) && out.bottom == 0.0f,
               "a NaN view is refused");
}

int main(void) {
    forward_refuses_a_row_without_a_finite_direction();
    aspect_and_clamp_refuse_values_that_are_not_finite();
    return 0;
}
