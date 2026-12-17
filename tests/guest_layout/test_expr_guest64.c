/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A record declared inside a game source keeps its guest layout on the 64 bit build. The test includes the source named
   by EXPR_SOURCE and checks that the expression EXPR_TEXT (a sizeof or an offsetof) has the value the guest lays. */
#include <stdio.h>
#include <stddef.h>

#include EXPR_SOURCE

#define TEXT(x) #x
#define NAME(x) TEXT(x)

int main(void)
{
    if ((long)(EXPR_TEXT) != (long)(EXPR_WANT)) {
        printf("%s: %ld, guest layout %ld\n", NAME(EXPR_TEXT), (long)(EXPR_TEXT), (long)(EXPR_WANT));
        return 1;
    }
    return 0;
}
