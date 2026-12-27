/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Screen message line splitting, the emitter pool, the lens flare at the view centre and the cull and projection math on
 * shapes that have no finite factor, all on the real camera units. */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/LENS_FLARE.H"
#include "SYSTEM/LIST.H"
#include "CAMERA/CAMERA_LENS.H"

extern CCameraText *Gsky_PostScaledScreenMessage(void *owner, void *pool, u8 *text, f32 size);
extern CCameraText *Gsky_PostTargetedScreenMessage(void *owner, void *pool, u8 *text, intptr_t target, f32 size);
extern CCameraText *Sky_PostScreenMessage(void *owner, void *pool, u8 *text, s32 kind, f32 size, intptr_t target);
extern void Gsky_StartEmitter(char *obj, f32 a, f32 b, f32 c, f32 scale, s32 value, CVector3 pos);
extern void Sky_DrawLensFlare(const GameplayCamera *camera, f32 x, f32 y, f32 intensity, s32 special, s32 unused);

s32 g_hudReferenceViewportWidth = 320;
s32 g_hudReferenceViewportHeight = 240;
u8 *g_screenMessageSubstitutionSource;
char *g_screenMessageSubstitutionReplacement;
f32 k_cameraFadeResetValue[2] = {1.0f, 1.0f};
const FlareRadii k_lensFlareRadii = {{32.0f, 32.0f, 32.0f, 32.0f, 32.0f, 32.0f, 32.0f}};
const FlareAlphas k_lensFlareAlphas = {{100, 100, 100, 100, 100, 100, 100}};
const FlareColors k_lensFlareColors = {{0}};

static int s_sprites;
/* The view is no taller than its art, so a row of the picture is the row of the art. */
float Hud_SceneRow(float y);
float Hud_SceneRow(float y) {
    return y;
}

void OnScreen_DrawFlareSpriteNative(s32, s16, s16, f32, f32, const u8[4]) {
    s_sprites++;
}

enum { MESSAGES = 8 };
static struct ScreenMessageOwner s_owner;
static GameplayCamera s_pool;
static CCameraText *s_messages;

static void reset_pool(void) {
    memset(&s_owner, 0, sizeof s_owner);
    memset(&s_pool, 0, sizeof s_pool);
    free(s_messages);
    s_messages = calloc(MESSAGES, sizeof *s_messages);
    assert(s_messages != NULL);
    List_InitializeIntrusive(&s_owner.activeMessages, 0, sizeof(void *));
    List_InitializeIntrusive(&s_pool.objects, 0, sizeof(void *));
    for (int i = 0; i < MESSAGES; i++) {
        List_AppendIntrusive(&s_owner.activeMessages, &s_messages[i]);
    }
}

/* The posted messages hold the lines at the given offsets of the text, in order. */
static void expect_lines(const u8 *text, const int *offsets, int count) {
    assert(s_pool.objects.count == count);
    const CCameraText *message = s_pool.objects.head;
    for (int i = 0; i < count; i++, message = message->next) {
        assert(message != NULL && message->text == text + offsets[i]);
        assert(message->x == 160 && message->y == 160);
    }
}

static void check_lines(const char *source, const int *offsets, int count) {
    u8 text[32];
    memcpy(text, source, strlen(source) + 1);
    reset_pool();
    (void)Gsky_PostScaledScreenMessage(&s_owner, &s_pool, text, 1.0f);
    expect_lines(text, offsets, count);
    reset_pool();
    (void)Gsky_PostTargetedScreenMessage(&s_owner, &s_pool, text, 7, 1.0f);
    expect_lines(text, offsets, count);
    reset_pool();
    (void)Sky_PostScreenMessage(&s_owner, &s_pool, text, 2, 1.0f, -1);
    expect_lines(text, offsets, count);
}

static void check_messages(void) {
    check_lines("one", (const int[]){0}, 1);
    check_lines("one\ntwo", (const int[]){0, 4}, 2);
    check_lines("one\n\ntwo", (const int[]){0, 5}, 2);
    check_lines("\none", (const int[]){1}, 1);
    check_lines("one\n", (const int[]){0}, 1);
    check_lines("", NULL, 0);
    check_lines("\n\n", NULL, 0);
}

static void check_emitter_without_records(void) {
    static struct ScreenMessageOwner empty;
    List_InitializeIntrusive(&empty.entryList, 0, sizeof(void *));
    List_InitializeIntrusive(&empty.spareList, 0, sizeof(void *));
    Gsky_StartEmitter((char *)&empty, 1.0f, 1.0f, 1.0f, 1.0f, 1, (CVector3){0});
    assert(empty.entryList.count == 0 && empty.spareList.count == 0);
}

static void check_flare_at_centre(void) {
    static GameplayCamera camera;
    s_sprites = 0;
    Sky_DrawLensFlare(&camera, 160.0f, 120.0f, 1.0f, 0, 0);
    assert(s_sprites == 7);
}

static void check_extents_are_finite(float width, float height, float aspect) {
    float half_x = 10.0f, half_y = 10.0f;
    Camera_SetCullPane(width, height, aspect);
    (void)Camera_CullExtents(1000.0f, 60.0f, 4.0f / 3.0f, &half_x, &half_y);
    assert(isfinite(half_x) && isfinite(half_y) && half_x > 0.0f && half_y > 0.0f);
}

static void check_lens(void) {
    check_extents_are_finite(INFINITY, 1.0f, 1.0f);
    check_extents_are_finite(1.0f, INFINITY, 1.0f);
    check_extents_are_finite(INFINITY, INFINITY, 1.0f);
    check_extents_are_finite(1e-45f, 1e38f, 1.0f);
    check_extents_are_finite(NAN, 1.0f, 1.0f);
    check_extents_are_finite(20000.0f, 10984.0f, 4.0f / 3.0f);
    check_extents_are_finite(1337.0f, 777.0f, 4.0f / 3.0f);
    check_extents_are_finite(419.0f, 1999.0f, 4.0f / 3.0f);
    Camera_SetCullPane(0.0f, 0.0f, 1.0f);

    float matrix[16];
    uint16_t norm = 0;
    Camera_Perspective(matrix, &norm, 60.0f, 4.0f / 3.0f, 16.0f, NAN, 1.0f);
    assert(norm == 0xFFFFu);
}

int main(void) {
    check_messages();
    check_emitter_without_records();
    check_flare_at_centre();
    check_lens();
    free(s_messages);
    (void)puts("camera_text: passed");
    return 0;
}
