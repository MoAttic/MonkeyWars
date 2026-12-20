/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The 2D interface texture filter (GitHub 14): Sharp nearest or Smooth linear, held in native_ui_filter.c and read by the
 * native 2D sampler path. */
#include "../render/native_ui_filter.h"

#include "test_check.h"

int main(void)
{
    Test_Check(n64c_ui_filter_get() == N64C_UI_FILTER_SMOOTH && n64c_ui_filter_linear(),
               "the interface starts smooth, as the menu art always drew");
    n64c_ui_filter_set(N64C_UI_FILTER_SHARP);
    Test_Check(n64c_ui_filter_get() == N64C_UI_FILTER_SHARP && !n64c_ui_filter_linear(), "sharp samples nearest");
    n64c_ui_filter_set(N64C_UI_FILTER_SMOOTH);
    Test_Check(n64c_ui_filter_get() == N64C_UI_FILTER_SMOOTH && n64c_ui_filter_linear(), "smooth samples linear");
    n64c_ui_filter_set(N64C_UI_FILTER_SHARP);
    n64c_ui_filter_set(7);
    Test_Check(n64c_ui_filter_get() == N64C_UI_FILTER_SMOOTH, "a value that is no mode is smooth");
    n64c_ui_filter_set(-1);
    Test_Check(n64c_ui_filter_get() == N64C_UI_FILTER_SMOOTH && n64c_ui_filter_linear(), "so is a negative one");
    n64c_ui_filter_set(0);
    Test_Check(!n64c_ui_filter_linear(), "0 is sharp, the value the cvar holds for it");
    return 0;
}
