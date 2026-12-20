/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_ui_filter.h"
#include <stdatomic.h>

static atomic_int ui_filter = N64C_UI_FILTER_SMOOTH;

void n64c_ui_filter_set(int mode)
{
    atomic_store(&ui_filter, mode == N64C_UI_FILTER_SHARP ? N64C_UI_FILTER_SHARP : N64C_UI_FILTER_SMOOTH);
}

int n64c_ui_filter_get(void)
{
    return atomic_load(&ui_filter);
}

int n64c_ui_filter_linear(void)
{
    return atomic_load(&ui_filter) == N64C_UI_FILTER_SMOOTH;
}
