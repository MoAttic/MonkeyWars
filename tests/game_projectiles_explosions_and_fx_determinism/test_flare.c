/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The flares of the particles a view sees are projected and laid out the same at odd view sizes.
 * The real flare and projection units run, the sprites are recorded here. */
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/LENS_FLARE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "fxdet_digest.h"

#include <string.h>

extern void Gsky_DrawObjectFlares(GameplayCamera *view);

enum { SPRITE_LIMIT = 32 };

Shared_World g_world;
s32 g_hudReferenceViewportWidth;
s32 g_hudReferenceViewportHeight;
const float g_matrixClampAndProjectionConstants[4] = {1.0f, 1.0f, 1.0f, 1.0f};
const FlareRadii k_lensFlareRadii = {{16, 16, 24, 32, 16, 32, 48}};
const FlareAlphas k_lensFlareAlphas = {{24, 24, 24, 24, 24, 24, 24}};
const FlareColors k_lensFlareColors = {{255, 150, 150, 255, 255, 150, 150, 255, 150, 150, 255,
                                        255, 150, 150, 255, 200, 150, 255, 255, 150, 255}};

static uint64_t digest;
static int sprites;
static s16 last_x, last_y;

/* The view is no taller than its art, so a row of the picture is the row of the art. */
float Hud_SceneRow(float y);
float Hud_SceneRow(float y) {
    return y;
}

void OnScreen_DrawFlareSpriteNative(const s32 resourceId, s16 x, const s16 y, f32 scaleX,
                                    const f32 scaleY, const u8 env[4]) {
    Test_Check(sprites < SPRITE_LIMIT, "a flare has a bounded number of sprites");
    ++sprites;
    last_x = x;
    last_y = y;
    FXDET_FOLD(&digest, resourceId);
    FXDET_FOLD(&digest, x);
    FXDET_FOLD(&digest, y);
    FXDET_FOLD(&digest, scaleX);
    FXDET_FOLD(&digest, scaleY);
    Fxdet_Fold(&digest, env, 4);
}

static const struct {
    int width, height;
} k_sizes[] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};

/* Draws one view over a particle it sees, one that belongs to another view and one with no opacity
 * sizing. */
static uint64_t flares(int poison, int size) {
    static GameplayCamera view;
    static Shared_Particle seen, other_view, not_sized;
    static EffectEntry sized, plain;

    memset(&view, poison, sizeof view);
    memset(&seen, poison, sizeof seen);
    memset(&other_view, poison, sizeof other_view);
    memset(&not_sized, poison, sizeof not_sized);
    memset(&sized, 0, sizeof sized);
    memset(&plain, 0, sizeof plain);
    sized.flags = PARTICLE_EFFECT_OPACITY_SIZE;
    view.index = 1;
    view.monochrome = 0;
    memset(view.viewProjection, 0, sizeof view.viewProjection);
    view.viewProjection[0] = view.viewProjection[5] = view.viewProjection[10] =
        view.viewProjection[15] = 1.0f;

    seen.flags = (s32)(8U << 1U);
    seen.desc = &sized;
    seen.alpha = 200.0f;
    seen.inst.pos = (CVector3){-0.25f, 0.25f, 0.0f};
    seen.groupNext = &other_view;
    other_view = seen;
    other_view.flags = 8;
    other_view.groupNext = &not_sized;
    not_sized = seen;
    not_sized.desc = &plain;
    not_sized.groupNext = NULL;
    seen.groupNext = &other_view;
    g_world.batchSlotPool.groups.head = &seen;
    g_hudReferenceViewportWidth = k_sizes[size].width;
    g_hudReferenceViewportHeight = k_sizes[size].height;

    digest = FXDET_SEED;
    sprites = 0;
    Gsky_DrawObjectFlares(&view);
    Test_Check(sprites > 0 && sprites <= 7, "only the particle of this view flares");
    /* The sprites trail from the source toward the centre of the view. */
    Test_Check(last_x > k_sizes[size].width * 3 / 8 - 64 && last_y > 0,
               "the flare lies inside the view");

    view.monochrome = 1;
    const int drawn = sprites;
    Gsky_DrawObjectFlares(&view);
    Test_Check(sprites == drawn, "a grey view draws no flare");
    Fxdet_FoldInt(&digest, drawn);
    return digest;
}

int main(void) {
    static const int sizes[] = {0, 1, 2, 3};

    Fxdet_Matrix(flares, sizes, 4, "flare digests");
    puts("fxdet_flare: ok");
    return 0;
}
