/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Gsky_DrawObjectFlares walks the particle draw list of the world: it draws a flare for each particle this view sees whose
 * effect carries the flag, as bright as the particle is opaque. The real unit runs, its draws are recorded here. */
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/LENS_FLARE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "qcommon/com_seat.h"
#include "test_check.h"

#include <string.h>

extern void Gsky_DrawObjectFlares(GameplayCamera *view);

/* A view sees a particle by the bit of its index, which every view of a full match has. */
enum { SPRITES = 7, PARTICLES = 5 };

Shared_World g_world;
s32 g_hudReferenceViewportWidth = 320;
s32 g_hudReferenceViewportHeight = 240;
const FlareRadii k_lensFlareRadii = {{32, 32, 32, 32, 32, 32, 32}};
const FlareAlphas k_lensFlareAlphas = {{100, 100, 100, 100, 100, 100, 100}};
const FlareColors k_lensFlareColors;

static GameplayCamera view;
static struct EffectEntry flaring = {.flags = PARTICLE_EFFECT_OPACITY_SIZE}, dull;
static Shared_Particle particles[PARTICLES];
static const void *projected[PARTICLES];
static int projections, sprites, alphas[PARTICLES * SPRITES];

/** Puts every point left of the middle of the view, where all sprites of a flare fit. */
void Graphu64_ProjectPoint(void *matrix, void *point, CVector3 *out)
{
    Test_Check(matrix == view.viewProjection, "a flare is projected through its view");
    projected[projections++] = point;
    *out = (CVector3){-0.5f, 0.0f, 0.0f};
}

/* The view is no taller than its art, so a row of the picture is the row of the art. */
float Hud_SceneRow(float y);
float Hud_SceneRow(float y) {
    return y;
}

void OnScreen_DrawFlareSpriteNative(s32 resource, s16, s16, f32, f32, const u8 env[4])
{
    Test_Check(resource == 601, "a flare draws the flare sprite");
    alphas[sprites++] = env[3];
}

static void place(int index, struct EffectEntry *effect, Com_SeatMask seen, float alpha)
{
    particles[index].desc = effect;
    particles[index].seenBy = seen;
    particles[index].alpha = alpha;
    particles[index].groupNext = index + 1 < PARTICLES ? &particles[index + 1] : nullptr;
}

static void check_view(int index)
{
    const Com_SeatMask seen = Com_SeatBit(index), seen_by_other = Com_SeatBit((index + 1) % COM_SEAT_MAX);
    projections = sprites = 0;
    view.index = index;
    g_world.batchSlotPool.groups.head = nullptr;
    Gsky_DrawObjectFlares(&view);
    Test_Check(sprites == 0, "an empty draw list draws no flare");

    place(0, &dull, seen, 255.0f);
    place(1, &flaring, seen, 255.0f);
    place(2, &flaring, seen_by_other, 255.0f);
    place(3, &flaring, seen, 0.0f);
    place(4, &flaring, seen | seen_by_other, 127.5f);
    g_world.batchSlotPool.groups.head = particles;
    Gsky_DrawObjectFlares(&view);
    Test_Check(projections == 3 && projected[0] == &particles[1].inst.pos && projected[1] == &particles[3].inst.pos &&
                   projected[2] == &particles[4].inst.pos,
               "the flaring particles this view sees are placed where they are");
    Test_Check(sprites == 2 * SPRITES, "a clear particle draws no flare");
    /* The source is 80 of 200 units off the middle, so a full flare keeps six tenths of its sprites' alpha. */
    Test_Check(alphas[0] >= 59 && alphas[0] <= 60, "an opaque particle flares in full");
    Test_Check(alphas[SPRITES] >= 29 && alphas[SPRITES] <= 30, "a half clear particle flares half as bright");
}

int main(void)
{
    for (int index = 0; index < COM_SEAT_MAX; index++)
        check_view(index);
    puts("object_flares: ok");
    return 0;
}
