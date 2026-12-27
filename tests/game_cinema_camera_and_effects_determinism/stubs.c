/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The shared records and scalars the units read, and the seams that record what they draw or play.
 */
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "determinism.h"
#include "qcommon/com_rng.h"
#include <stdio.h>

Shared_World g_world;
GameSession g_gameSession;
Shared_Game g_gameSettings;

uint64_t *g_seamDigest;
int g_seamCalls;

float g_frameElapsedTime;
s32 g_hudReferenceViewportWidth;
s32 g_hudReferenceViewportHeight;

/* Tuning values the cartridge keeps in its data files. */
float g_cameraViewportTopInset = 6.0f, g_cameraViewportBottomInset = 6.0f;
float g_cameraViewportLeftInset = 4.0f, g_cameraViewportRightInset = 4.0f;
float g_weaponShakeInitialAngle = 0.5f, g_weaponShakeAngleRate = 3.0f;
float g_weaponShakeActiveDecay = 6.0f, g_weaponShakeIdleDecay = 6.0f;
float g_cameraShakeDistanceComplement = 1.0f;
float g_cameraShakeXAngleScale = 1.0f, g_cameraShakeYAngleScale = 2.0f,
      g_cameraShakeZAngleScale = 3.0f;
float g_cosineEaseUpperBound = 1.0f, g_cosineEaseAngleScale = 3.14159265f;
float g_cosineEaseOutputConstants[2] = {1.0f, 0.5f};

void *GetPackSection(void *table, s32 index) {
    Test_Check(table != nullptr && index >= 0 && index < 8, "a pack section within the table");
    return ((PackTable *)table)->item[index];
}

void Hud_Fill(float left, float top, float right, float bottom, int red, int green, int blue,
              int alpha) {
    const float rect[4] = {left, top, right, bottom};
    const int color[4] = {red, green, blue, alpha};
    DIGEST(g_seamDigest, rect);
    DIGEST(g_seamDigest, color);
    g_seamCalls++;
}

void Hud_AnchorBegin(int column, int row);
void Hud_AnchorEnd(void);
void Hud_AnchorBegin(int column, int row) {
    (void)column;
    (void)row;
}
void Hud_AnchorEnd(void) {}

void stubs_reset(uint8_t poison) {
    memset(&g_world, poison, sizeof g_world);
    memset(&g_gameSession, poison, sizeof g_gameSession);
    /* The settings are a zeroed static in the game. */
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_world.frozen = 0;
    g_gameSession.clockPaused = 0;
    g_seamDigest = nullptr;
    g_seamCalls = 0;
    g_hudReferenceViewportWidth = 640;
    g_hudReferenceViewportHeight = 480;
    g_frameElapsedTime = 0.0f;
    Com_RngReseed(UINT64_C(0x1234));
}
