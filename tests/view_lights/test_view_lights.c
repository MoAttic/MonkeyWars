/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Every view of a frame takes its own slots for the point lights. The test burns a light in as many
 * views as there are seats over several frames: no view may run out of slots, and a frame may not
 * write over the one before it. */
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/LIGHTDATA.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_FAIL.H"
#include "SYSTEM/DEFS_TOGGLESAVEDFLAG.H"
#include "renderer/r_lights.h"
#include "renderer/r_particle_lights.h"
#include "test_check.h"

#include <string.h>

enum { FRAMES = 5 };

Shared_World g_world;
s32 g_pointLightBufferOffset;
s32 g_pointLightSavedBufferOffset;
extern UnitLight g_pointLightBuffer[];

void Defs_SetupPointLights(char *view);

static LightData s_light;
static struct CDLight_t s_node = {.m_pROMLight = &s_light, .m_ColorFade = 1.0f, .m_bEnabled = 1};

/* The scene, the pool of lights and the renderer the setup reaches. */

void *Gdynlight_GetFirstLight(void *list) {
    (void)list;
    return &s_node;
}
void *Gdynlight_GetNextLight(void *pool, void *node) {
    (void)pool;
    return node;
}
void Graphu64_TransformPoint(void *matrix, void *point, void *transformed) {
    (void)matrix;
    memcpy(transformed, point, 3 * sizeof(f32));
}
s32 Player_EffectLightKind(const void *pattern) {
    (void)pattern;
    return R_WORLD_LIGHT_PLAYER_MODE;
}
void Scene_NativeLavaLights(f32 x, f32 y, f32 z) {
    (void)x;
    (void)y;
    (void)z;
}
void Scene_NativePropLights(f32 x, f32 y, f32 z) {
    (void)x;
    (void)y;
    (void)z;
}
void R_LightsBeginFrame(void) {}
void R_LightsSetCamera(const float position[3], const float forward[3]) {
    (void)position;
    (void)forward;
}
/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the renderer's own signature. */
void R_LightsAddWorld(uintptr_t source, float x, float y, float z, float radius, float r, float g,
                      float b, float intensity, float falloff, float wrap, float spec_scale,
                      unsigned flags) {
    Test_Check(false, "the mark of a mode lights nothing");
}
void R_LightsAddShot(uintptr_t source, uint64_t shooter, const float position[3],
                     const R_Shot *shot, const float color[3], float share) {
    Test_Check(false, "nobody carries a lamp");
}
const R_WorldLightProfile *R_WorldLightProfileFor(unsigned kind) {
    (void)kind;
    return nullptr;
}
const R_Shot *R_ShotCarriedLamp(void) {
    return nullptr;
}
void R_ShotLinear(const float shown[3], float linear[3]) {
    memcpy(linear, shown, 3 * sizeof *linear);
}
_Noreturn void G_Fatal(const char *format, ...) {
    Test_Check(false, "every view finds free slots");
    abort();
}

/** Tells whether all slots of a frame hold the light of that frame. */
static bool holds(int first, int frame) {
    for (int slot = first; slot < first + POINT_LIGHTS_EACH_FRAME; slot++) {
        if (g_pointLightBuffer[slot].falloff != frame) {
            return false;
        }
    }
    return true;
}

int main(void) {
    static GameplayCamera view;
    int before = -1;
    for (int frame = 1; frame <= FRAMES; frame++) {
        Defs_ToggleSavedFlag();
        const int first = g_pointLightBufferOffset;
        Test_Check(first != before && first + POINT_LIGHTS_EACH_FRAME <= POINT_LIGHT_SLOTS,
                   "two frames take turns inside the slots");
        s_light.falloff = (u16)frame;
        for (int seat = 0; seat < COM_SEAT_MAX; seat++) {
            Test_Check(g_pointLightBufferOffset == first + seat * POINT_LIGHTS_EACH_VIEW,
                       "each view starts after the one before it");
            Defs_SetupPointLights((char *)&view);
        }
        Test_Check(holds(first, frame), "every view of the frame keeps its lights");
        Test_Check(before < 0 || holds(before, frame - 1), "and the frame before it keeps its own");
        before = first;
    }
    return 0;
}
