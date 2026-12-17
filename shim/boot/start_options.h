/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_BOOT_START_OPTIONS_H
#define N64C_BOOT_START_OPTIONS_H

#include "ui/n64c_menu.h"
#include <stdio.h>

/* The start options in one order: the defaults, then the saved settings, then the command line flags that were given.
 * `window_set` is the one flag that names a size, so it is the only overlay. A load that fails is said, and the
 * command line size then stands in for the saved one. Returns whether the saved settings were read. */
static inline bool n64c_boot_load_options(N64cOptions *options,u32 width,u32 height,int window_set)
{
    n64c_options_default(options);
    const bool loaded=n64c_settings_load(options);
    if (!loaded) fprintf(stderr,"boot-options: no saved settings were loaded, using the defaults\n");
    if (window_set || !loaded) {
        options->display.width=width;
        options->display.height=height;
    }
    return loaded;
}

#endif
