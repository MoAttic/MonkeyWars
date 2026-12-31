/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The engine under the level units: the heap, the pads, the camera setup and the player setup. No
 * game header is read here. A heap block starts filled with the byte of its run. */
#include "ui/menu_transition.h"
#include "input/in_players.h"
#include "level_seam.h"

#include <stdarg.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const struct NetSeam *g_netSeam;

float k_menuInitialCounterValue = 2.5f;
int32_t g_hudReferenceViewportWidth, g_hudReferenceViewportHeight;
int32_t g_cameraFramingTransitionTimer;
char g_camerasText[8] = "Cameras";
char g_screenMessageAllocationLabel[8] = "Lines";
const char s_playersText[8] = "Players";
char g_botControllerProfile[4096];
char g_controllerRumbleNodes[4096];
_Alignas(16) char g_playerActionStateHandlers[4096];
_Alignas(16) char g_controllerQueryStatus[1024];
char g_controllerPakFrontendState;
uint8_t g_controllerPresenceBits[8];
int32_t g_controllerAudioThreadId;
atomic_bool g_controllerReadLock;
short g_firstConnectedControllerPort;
uint8_t g_connectedControllerProfileCount;
int g_controllerPakState[IN_PLAYERS];
int32_t g_controllerPakReinitializePending[IN_PLAYERS];
int32_t g_controllerPakProbePending[IN_PLAYERS];
uint8_t g_controllerInputReady;

static uint32_t s_random;
static int s_pads;
static int s_blocks;
static unsigned char s_fill;

void Seam_Reset(uint32_t seed, int pads, unsigned char fill) {
    s_random = seed;
    s_pads = pads;
    s_fill = fill;
}

int Seam_LiveBlocks(void) {
    return s_blocks;
}

/* No results sweep runs, and every level is one of the cartridge, whose intro is mode 12. */
MenuSweepStage menu_sweep_stage(MenuCover cover) {
    (void)cover;
    return MENU_SWEEP_IDLE;
}

int32_t G_LevelIntroMode(int32_t key) {
    (void)key;
    return 12;
}

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;

    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    abort();
}

uint32_t Graphu64_NextRandom(void) {
    s_random = s_random * 1664525u + 1013904223u;
    return s_random >> 8u;
}

void *GetPackSection(void *table, int32_t section) {
    (void)table;
    return Test_PackSection(section);
}

float Graphu64_GetPointDistance(const float *a, const float *b) {
    const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];

    return x * x + y * y + z * z;
}

typedef struct Block {
    void *data;
} Block;

void *Cache_AllocateResource(int32_t cache, int32_t size, uint32_t tag, const void *name) {
    Block *block = malloc(sizeof *block);

    (void)cache;
    (void)name;
    if (block == NULL) {
        abort();
    }
    block->data = malloc((size_t)size);
    if (block->data == NULL) {
        abort();
    }
    memset(block->data, s_fill, (size_t)size);
    Seam_NoteInt(size > 0);
    Seam_NoteInt(tag);
    s_blocks++;
    return block;
}

void Cache_ReleaseResource(void *cache, void *resource) {
    Block *block = resource;

    (void)cache;
    free(block->data);
    free(block);
    s_blocks--;
}

void Cache_DrainAndCompactResources(int32_t wait) {
    Seam_NoteInt(wait);
}

void Control_SetControllerMode(int32_t mode) {
    Seam_NoteInt(mode);
}

void ContPad_InitControllerInput(void *tuning, void *profile) {
    Test_InitInput(tuning, profile);
}

void Scaled_InitPlayerState(void *controller, void *player) {
    Seam_NoteInt(controller != NULL && player != NULL);
}

void Playerai_InitializeMovementAndAim(void *player) {
    Seam_NoteInt(player != NULL);
}

void ItemMenu_ResetEntries(void *menu) {
    Seam_NoteInt(menu != NULL);
}

void Player_ResetPlayerForRound(void *player, int32_t character) {
    Test_ResetForRound(player, character);
}

void Rumble_FreeAllPoolNodes(void *pool) {
    Seam_NoteInt(pool != NULL);
}

void Playerai_ResetPlayerControllers(void *pool) {
    Seam_NoteInt(pool != NULL);
}

void Rumble_InitPoolNodes(void *pool, void *nodes, int32_t count) {
    Seam_NoteInt(pool != NULL && nodes != NULL);
    Seam_NoteInt(count);
}

void IN_PadStatusAll(void *status) {
    Seam_NoteInt(status != NULL);
}

uint8_t IN_PadPresence(void) {
    return (uint8_t)s_pads;
}

void Control_DisableControllerPak(int32_t port) {
    Seam_NoteInt(port);
}

int Control_IsControllerConnected(int port) {
    return (int)(((unsigned)s_pads >> (unsigned)port) & 1u);
}

void Sky_InitializeLensFlareState(void *camera) {
    Seam_NoteInt(camera != NULL);
}

void Graphu64_IdentityMatrix(float *matrix) {
    memset(matrix, 0, 16 * sizeof(float));
    matrix[0] = matrix[5] = matrix[10] = matrix[15] = 1.0f;
}

void Gsky_ResetFadeState(void *camera) {
    Seam_NoteInt(camera != NULL);
}

void Gsky_SetGameplayMode(void *camera, short mode) {
    Seam_NoteInt(camera != NULL);
    Seam_NoteInt(mode);
}

void Menu_InitMenuMessageList(void *list) {
    Seam_NoteInt(list != NULL);
}

void Gsky_InitializeMessageEntryPool(void *camera) {
    Seam_NoteInt(camera != NULL);
}

void Camera_UpdateViewProjectionAndEffects(void *camera) {
    Seam_NoteInt(camera != NULL);
}

void S_ListenerBody(int listener, intptr_t body) {
    (void)listener;
    (void)body;
}

void S_ListenersClear(void) {
    Seam_NoteInt(-1);
}

void S_ListenerSet(int listener, const float *position, const float *forward) {
    Seam_NoteInt(listener);
    Seam_NoteInt((int64_t)(position[0] + forward[2]));
}
