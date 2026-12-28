/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file engine_seam.h
 * @brief The faked engine under the character units: what it was asked goes into the digest of the
 * running fresh process.
 */
#ifndef CHARACTER_DETERMINISM_ENGINE_SEAM_H
#define CHARACTER_DETERMINISM_ENGINE_SEAM_H

#include <stddef.h>
#include <stdint.h>

/** Players the select pages seat, and the entries of the menu preview table. */
enum { SEAM_PLAYERS = 4, SEAM_PREVIEW_MODELS = 6 };

/** The inputs of one fresh run. */
typedef struct SeamInput {
    uint32_t width, height; /* the render target */
    int rate;               /* frames drawn each second */
    uint32_t seed;          /* the random stream */
    uint8_t fill;           /* the byte every block and static starts as */
} SeamInput;

/** What the faked engine saw of the preview poses, by seat. */
typedef struct SeamPose {
    float advanced; /* game ticks the pose advanced */
    int updates;    /* pose updates asked for */
    int draws;      /* portraits drawn */
} SeamPose;

/* Game globals that no public header of the units names. */
extern int32_t g_gameLoopFrameCount;
extern uint32_t g_gameFrameCounter;
extern int32_t g_geometryFogEffectEnabled;
extern int32_t g_hudReferenceViewportWidth;
extern int32_t g_hudReferenceViewportHeight;
extern int32_t g_lightingBufferIndex;
extern float g_frameElapsedTime;
extern int32_t g_menuModelFillEnabled;
extern float g_menuModelFillColor[5];
extern void *g_characterSelectionMenu;

extern SeamInput g_seam;
extern SeamPose g_seamPose[SEAM_PLAYERS];
/** The screen on top of the menu layer. */
extern int g_seamScreenTop;
/** The last mode the frontend was set to. */
extern int g_seamMode;
/** Characters the profiles unlocked, a bit for each character number. */
extern uint32_t g_seamUnlocked;

/** Adds bytes to the digest. */
void Seam_Mix(const void *bytes, size_t size);
/** Adds one integer to the digest. */
void Seam_MixInt(int64_t value);
/** Adds one float to the digest, bit for bit. */
void Seam_MixFloat(float value);
/** Reads the digest. */
uint64_t Seam_Digest(void);
/** Starts the fake engine of a fresh process: every static it and the game units read is filled,
 * then set up. */
void Seam_Start(const SeamInput *input);

#endif
