#include "include_asm.h"
#include "COMMON/RESULTS.H"
#include "RENDER/ONWORLDVIEWDRAW.H"

/** Perform the no-op callback at VRAM 0x802909D0. */
void OnWorldViewDraw(void) {
}

#if defined(VERSION_US)
unsigned int k_GameFlowOnworldviewdrawEncodedWords[2] = {
    0x1C180134, 0x433A5C50,
};
#endif
