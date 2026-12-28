/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The draw of a pack arena for one view of the world. A view that covers no pixel, as every view of the dedicated server,
 * draws no arena and the game goes on. The arena, the view and the draw of the arena are stand ins. */
#include "CAMERA/CAMERA_VIEW.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GLOBALS.H"
#include "COMMON/WORLD.H"
#include "level/level_build.h"
#include "test_check.h"

#include <stdalign.h>

extern s32 g_textureVariationBypassEnabled;
extern void Scene_DrawVisibleInstances(Shared_World *world, GameplayCamera *camera);

#define WRAPS(symbol) __asm__("__wrap_" #symbol)

static const Level *s_level;
static const CameraViewState *s_view;
static int s_draws, s_batches;
static R_ModelState s_drawn;

const Level *in_play(void) WRAPS(Level_InPlay);
const Level *in_play(void) { return s_level; }
const CameraViewState *active_view(void) WRAPS(Camera_ActiveViewState);
const CameraViewState *active_view(void) { return s_view; }
int draw_view(const Level *level, const float clip[16], float far, const R_ModelState *view) WRAPS(LevelDraw_View);
int draw_view(const Level *level, const float clip[16], float far, const R_ModelState *view) {
    (void)level, (void)clip, (void)far;
    s_drawn = *view;
    ++s_draws;
    return 0;
}
void begin_batch(void) WRAPS(Geometry_BeginModelBatch);
void begin_batch(void) { ++s_batches; }
void flush_batch(void) WRAPS(Geometry_FlushModelBatch);
void flush_batch(void) {}

/** Draws one view of a match whose cached geometry holds no prop, and gives how often the arena was drawn. */
static int draws(const Level *level, const CameraViewState *view) {
    static alignas(8) s32 cache[8] = {2, 24, 24, 32}; /* two sections: no resource and the end of the props */
    static CacheResourceNode handle;
    static Shared_World world;
    static GameplayCamera camera;

    world.geometryHandle = (void *)&handle;
    world.geometryCache = (void *)cache;
    g_textureVariationBypassEnabled = 0;
    g_gameSettings.local = 1;
    s_level = level;
    s_view = view;
    s_draws = s_batches = 0;
    Scene_DrawVisibleInstances(&world, &camera);
    Test_Check(s_batches == 2, "the props are drawn whatever becomes of the arena");
    return s_draws;
}

int main(void) {
    static const char arena;
    const Level *level = (const Level *)(const void *)&arena;
    const CameraViewState view = {.viewport = {.width = 320.0f, .height = 240.0f, .enabled = true}, .valid = true};

    Test_Check(draws(level, &view) == 1 && s_drawn.view.width == 320.0f, "a view with a picture draws the arena in it");
    Test_Check(draws(level, NULL) == 0, "a view that covers no pixel draws no arena and stops nothing");
    Test_Check(draws(NULL, &view) == 0, "a cartridge level has no arena");
    puts("pack_arena_view: ok");
    return 0;
}
