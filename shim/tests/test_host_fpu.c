/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The host FPU scope runs its block in the default environment and gives the guest environment back by every way out
 * of the block: an early return, a break and the end alike. The guest here is the rounding mode and an exception flag. */
#include "../core/n64c_host_fpu.h"
#include <stdio.h>

static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "FAIL:%d:%s\n", __LINE__, #x); exit(1); } } while (0)

static int host_round(void) { return fegetround(); }

/* Leaves the scope by return before its last statement. */
static int early_return(int leave_early)
{
    N64C_HOST_FPU_SCOPE();
    CHECK(host_round() == FE_TONEAREST);
    CHECK(feraiseexcept(FE_INEXACT) == 0); /* host work raises flags the guest must never see */
    if (leave_early) return 1;
    return 2;
}

static void nested(void)
{
    N64C_HOST_FPU_SCOPE();
    CHECK(fesetround(FE_DOWNWARD) == 0); /* the host work of this scope changes the mode for a moment */
    {
        N64C_HOST_FPU_SCOPE();
        CHECK(host_round() == FE_TONEAREST);
    }
    CHECK(host_round() == FE_DOWNWARD); /* the inner scope gave back what the outer one had */
}

int main(void)
{
    CHECK(fesetround(FE_UPWARD) == 0); /* the guest's rounding mode */
    CHECK(feclearexcept(FE_ALL_EXCEPT) == 0);

    CHECK(early_return(1) == 1);
    CHECK(host_round() == FE_UPWARD && fetestexcept(FE_ALL_EXCEPT) == 0);
    CHECK(early_return(0) == 2);
    CHECK(host_round() == FE_UPWARD && fetestexcept(FE_ALL_EXCEPT) == 0);

    for (int i = 0; i < 2; i++) {
        N64C_HOST_FPU_SCOPE();
        if (i == 0) break;
    }
    CHECK(host_round() == FE_UPWARD);

    nested();
    CHECK(host_round() == FE_UPWARD);

    printf("n64c_test_host_fpu: %u checks\n", checks);
    return 0;
}
