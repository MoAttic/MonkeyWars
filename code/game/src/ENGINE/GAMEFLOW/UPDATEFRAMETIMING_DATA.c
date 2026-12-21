#include "include_asm.h"

/* 800CA538.CPP */
const float g_GameFlowUpdateframetimingWords1[9] = {
    1.0f, 255.0f, 1.0e-06f, 0.1f, 0.5f, 1.0f,
    -4.0f, 0.5f, 1.0f,
};

/* 800CA55C.CPP */
/* ROM-grounded us-rev1 data; explicit withholding in other holders. */
const float g_GameFlowUpdateframetimingWords2[2] = {
    1.0e-06f, 15.0f,
};

#if defined(VERSION_DE)
const unsigned int k_GameFlowUpdateframetimingEncodedWords[1] = {
    0x3F666666,
};
#endif
