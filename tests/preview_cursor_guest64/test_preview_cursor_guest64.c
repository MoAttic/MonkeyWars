/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Preview_DrawMenuModelItem submits the preview projection natively through R_CaptureViewProjection without writing
   display list commands or disturbing g_displayListCursor and its neighbor guard word. */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/WORLD.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/TEXTURE.H"
#include "COMMON/OBJECTRECAT28.H"
#include "abi.h"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void Preview_DrawMenuModelItem(MenuModelItem *item);

#define GUEST_BASE 0x1000u
#define FRAME_WORD 0x7000u
#define GUARD 0xA5A5A5A5u

/* The guest display list lives in one arena so a 4 byte guest word maps to a host pointer and back. */
static struct {
    char low[0x100];
    unsigned long long list[16];
} arena;

void *guest_pointer(unsigned int word) {
    if (word == 0) return 0;
    assert(word >= GUEST_BASE && word - GUEST_BASE < sizeof arena);
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    if ((const char *)host >= (const char *)&arena && (const char *)host <= (const char *)&arena + sizeof arena)
        return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
    return FRAME_WORD;
}

/* The cursor and the word after it. The game names the cursor g_displayListCursor. */
struct {
    N64cGuestPtr cursor;
    unsigned int guard;
} g_cursorBlock;
extern N64cGuestPtr g_displayListCursor __attribute__((alias("g_cursorBlock")));

s32 g_geometryFogEffectEnabled;
s32 g_lightingBufferIndex;
s32 g_hudReferenceViewportWidth = 320, g_hudReferenceViewportHeight = 240;
float g_menuModelPreviewPitchSpeedScale = 1.0f;
float g_menuModelPreviewYawSpeedScale = 1.0f;
float g_menuModelPreviewRollAndRotationScales[4] = {1.0f, 1.0f, 1.0f, 1.0f};
char g_fallbackScreenMessageEmitter[0x600] __attribute__((aligned(16)));
Shared_World g_world;
Shared_ParticleLighting g_defaultParticleLighting;

static int modelBatches;
static int projectionCalls;
static int previewBegins, previewEnds;
static const void *lastProjection;

void R_CaptureViewProjection(const void *record) {
    projectionCalls++;
    lastProjection = record;
}

void R_CapturePreview(_Bool active) {
    if (active)
        previewBegins++;
    else
        previewEnds++;
}

void Combine_ConfigurePrimitiveRenderFlags(s32 flags) { (void)flags; }
void Geometry_InitializeModelRenderState(void) {}
void Graphu64_TransformPoint(void *matrix, void *in, void *out) { (void)matrix; memcpy(out, in, 12); }
void Graphu64_BuildTranslationMatrix(void *matrix, f32 x, f32 y, f32 z) { (void)matrix; (void)x; (void)y; (void)z; }
int N64Eng_GetFrameCounter(void) { return 0; }
void PitchMatrixLocal(void *m, f32 a) { (void)m; (void)a; }
void YawMatrixLocal(void *m, f32 a) { (void)m; (void)a; }
void RollMatrixLocal(void *m, f32 a) { (void)m; (void)a; }
void ScaleMatrixLocal(void *m, f32 x, f32 y, f32 z) { (void)m; (void)x; (void)y; (void)z; }
void SwapMatrixUpForward(void *m) { (void)m; }
void Graphu64_ConvertMatrixToFixed(void *m, void *out) { (void)m; (void)out; }
s32 Scene_GetIndexedModelResource(void *world, s32 index) { (void)world; return index; }
void Geometry_BeginModelBatch(void) {}
void Geometry_QueueDirectModel(s32 model, void *matrix, void *light, s32 a, s32 flags) {
    (void)model; (void)matrix; (void)light; (void)a; (void)flags;
    modelBatches++;
}
void Geometry_FlushModelBatch(void) {}
s32 Model_SetPreviewModel(void *preview, s32 model) { (void)preview; return model; }
void Model_SetPreviewRenderFlags(struct ObjectB8 *preview, s32 flags) { (void)preview; (void)flags; }

static int listWordIsZero(int index) {
    static const char zero[sizeof(unsigned long long)];
    return memcmp(&arena.list[index], zero, sizeof(unsigned long long)) == 0;
}

int main(void) {
    static MenuModelItem item;
    unsigned int start = GUEST_BASE + (unsigned int)((char *)arena.list - (char *)&arena);
    const void *expectedProjection =
        (const char *)g_fallbackScreenMessageEmitter + offsetof(GameplayCamera, projection) +
        64u * (size_t)g_lightingBufferIndex;
    int i;

    assert(sizeof(N64cGuestPtr) == 4);
    assert(sizeof(unsigned long long) == 8);
    assert((char *)&g_cursorBlock.guard - (char *)&g_displayListCursor == 4);

    item.model = 3;
    g_cursorBlock.cursor.gword = start;
    g_cursorBlock.guard = GUARD;
    Preview_DrawMenuModelItem(&item);
    assert(projectionCalls == 1 && lastProjection == expectedProjection);
    assert(g_cursorBlock.cursor.gword == start);
    assert(g_cursorBlock.guard == GUARD);
    for (i = 0; i < 16; i++) assert(listWordIsZero(i));
    assert(modelBatches == 1 && previewBegins == 1 && previewEnds == 1);

    /* A model of minus one draws nothing and leaves projection, cursor and guard alone. */
    item.model = -1;
    Preview_DrawMenuModelItem(&item);
    assert(projectionCalls == 1);
    assert(g_cursorBlock.cursor.gword == start);
    assert(g_cursorBlock.guard == GUARD);
    assert(modelBatches == 1 && previewBegins == 1 && previewEnds == 1);

    puts("preview_cursor_guest64: ok");
    return 0;
}
