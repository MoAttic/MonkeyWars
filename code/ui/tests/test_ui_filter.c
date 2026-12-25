/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The 2D interface texture filter (GitHub 14): Sharp nearest or Smooth linear, held in ui_filter.c and read by the
 * native 2D sampler path. */
#include "ui/ui_filter.h"

#include <limits.h>

#include "../../../tests/test_check.h"

int main(void)
{
    Test_Check(UI_FilterGet() == UI_FILTER_SMOOTH && UI_FilterLinear(),
               "the interface starts smooth, as the menu art always drew");
    UI_FilterSet(UI_FILTER_SHARP);
    Test_Check(UI_FilterGet() == UI_FILTER_SHARP && !UI_FilterLinear(), "sharp samples nearest");
    UI_FilterSet(UI_FILTER_SMOOTH);
    Test_Check(UI_FilterGet() == UI_FILTER_SMOOTH && UI_FilterLinear(), "smooth samples linear");
    UI_FilterSet(UI_FILTER_SHARP);
    UI_FilterSet(7);
    Test_Check(UI_FilterGet() == UI_FILTER_SMOOTH, "a value that is no mode is smooth");
    UI_FilterSet(-1);
    Test_Check(UI_FilterGet() == UI_FILTER_SMOOTH && UI_FilterLinear(), "so is a negative one");
    UI_FilterSet(0);
    Test_Check(!UI_FilterLinear(), "0 is sharp, the value the cvar holds for it");
    UI_FilterSet(INT_MIN);
    Test_Check(UI_FilterGet() == UI_FILTER_SMOOTH, "the lowest value is smooth");
    UI_FilterSet(UI_FILTER_SHARP);
    UI_FilterSet(INT_MAX);
    Test_Check(UI_FilterGet() == UI_FILTER_SMOOTH && UI_FilterLinear(), "and so is the highest");
    return 0;
}
