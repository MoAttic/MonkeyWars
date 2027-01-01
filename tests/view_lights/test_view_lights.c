/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Every view of a frame gets its lights, however many views there are. The test burns a light in more views than there
 * are seats: no view may be refused or come up short. */
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/LIGHTDATA.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_FAIL.H"
#include "renderer/r_lights.h"
#include "renderer/r_particle_lights.h"
#include "test_check.h"

#include <stdlib.h>
#include <string.h>

enum { FRAMES = 5, VIEWS = 257 };

Shared_World g_world;
static int s_added;

void Defs_SetupPointLights(char *view);

static LightData s_light;
static struct CDLight_t s_node = {.m_pROMLight = &s_light, .m_ColorFade = 1.0f, .m_bEnabled = 1};
static const R_WorldLightProfile s_profile;

/* The scene, the pool of lights and the renderer the setup reaches. */

void *Gdynlight_GetFirstLight(void *list) {
    (void)list;
    return &s_node;
}
void *Gdynlight_GetNextLight(void *pool, void *node) {
    (void)pool;
    return node;
}
s32 Player_EffectLightKind(const void *pattern) {
    (void)pattern;
    return R_WORLD_LIGHT_PLAYER_MODE + 1;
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
    s_added++;
}
void R_LightsAddShot(uintptr_t source, uint64_t shooter, const float position[3],
                     const R_Shot *shot, const float color[3], float share) {
    Test_Check(false, "nobody carries a lamp");
}
const R_WorldLightProfile *R_WorldLightProfileFor(unsigned kind) {
    (void)kind;
    return &s_profile;
}
const R_Shot *R_ShotCarriedLamp(void) {
    return nullptr;
}
void R_ShotLinear(const float shown[3], float linear[3]) {
    memcpy(linear, shown, 3 * sizeof *linear);
}
_Noreturn void G_Fatal(const char *format, ...) {
    Test_Check(false, "no number of views is refused");
    abort();
}

int main(void) {
    static GameplayCamera view;
    for (int frame = 1; frame <= FRAMES; frame++) {
        for (int seat = 0; seat < VIEWS; seat++) {
            const int before = s_added;
            Defs_SetupPointLights((char *)&view);
            Test_Check(s_added - before == POINT_LIGHTS_EACH_VIEW, "every view of the frame gets its lights");
        }
    }
    return 0;
}
