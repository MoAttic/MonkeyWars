/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ui_filter.h"
#include <stdatomic.h>

static atomic_int ui_filter = UI_FILTER_SMOOTH;

void UI_FilterSet(int mode)
{
    atomic_store(&ui_filter, mode == UI_FILTER_SHARP ? UI_FILTER_SHARP : UI_FILTER_SMOOTH);
}

int UI_FilterGet(void)
{
    return atomic_load(&ui_filter);
}

int UI_FilterLinear(void)
{
    return atomic_load(&ui_filter) == UI_FILTER_SMOOTH;
}
