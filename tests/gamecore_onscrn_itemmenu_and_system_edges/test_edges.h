/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The recording renderer, resource loader and globals the units under test run over. */
#ifndef TEST_EDGES_H
#define TEST_EDGES_H
#include <setjmp.h>
#include <stdint.h>

#include "test_check.h"

/** What the fakes of the renderer and the loader recorded. */
typedef struct Recording {
    int fills, images, texts, begins, ends, textures, unlocks, cells, remembered, fatals;
    int pictures; /* the images drawn as whole pictures, which images counts too */
    float fill[4];
    float quad[4];
    float uv[4];
    uint8_t color[4];
    float textX, textY, textScaleX, textScaleY;
    char text[1100];
    float viewX, viewY, viewWidth, viewHeight;
    int resource;
    uint32_t textureWidth, textureHeight;
    uint8_t texels[256];
} Recording;

extern Recording g_record;
/** Size the fake window reports as its render target. */
extern uint32_t g_targetWidth, g_targetHeight;
/** Resource the fake loader hands out, NULL for a missing resource. */
extern void *g_resourceTable;
/** Where G_Fatal returns to while a test expects it. */
extern jmp_buf g_fatalJump;
extern int g_fatalArmed;

/** Runs a statement and checks that it ends in G_Fatal. */
#define CHECK_FATAL(statement, description)                                                        \
    do {                                                                                           \
        const int before = g_record.fatals;                                                        \
        g_fatalArmed = 1;                                                                          \
        if (setjmp(g_fatalJump) == 0) {                                                            \
            statement;                                                                             \
        }                                                                                          \
        g_fatalArmed = 0;                                                                          \
        Test_Check(g_record.fatals == before + 1, description);                                    \
    } while (0)

/** Clears the recording. */
void Test_Reset(void);
/** Opens a frame on a target of a size, over a 480 by 360 reference viewport. */
void Test_Frame(uint32_t width, uint32_t height);
/** Drops the open frame. */
void Test_FrameEnd(void);

void Test_Hud(void);
void Test_Onscrn(void);
void Test_ItemMenu(void);
void Test_Data(void);
#endif
