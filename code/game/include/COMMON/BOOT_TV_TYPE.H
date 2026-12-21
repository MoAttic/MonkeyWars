#ifndef COMMON_BOOT_TV_TYPE_H
#define COMMON_BOOT_TV_TYPE_H
#include "acmd.h"
#include "TYPES.H"

/* The television standard of the version being built: 0 is PAL (the European and German versions), 1 is NTSC (the US
 * versions). The console read it from a boot word, and a version only ever runs on its own standard. */
#if defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_DE)
#define CONSOLE_TV_TYPE 0
#else
#define CONSOLE_TV_TYPE 1
#endif
#endif
