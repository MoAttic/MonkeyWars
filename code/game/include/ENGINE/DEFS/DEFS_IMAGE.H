#ifndef ENGINE_DEFS_DEFS_IMAGE_H
#define ENGINE_DEFS_DEFS_IMAGE_H
#include <stdint.h>

int Defs_IsAddressInCodeRanges(uintptr_t address);
int Defs_IsAddressInStaticRanges(uintptr_t address);
#endif
