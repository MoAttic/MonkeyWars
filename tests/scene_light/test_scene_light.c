/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Scene_LoadSceneLight copies the ambient colour, the directional colour and the direction of a level into the light
 * globals. The real loader writes the real globals of resident.c, so a sanitizer build reports a global that is too small. */
#include "COMMON/OBJB.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <string.h>

extern void Scene_LoadSceneLight(Shared_World *scene);

Shared_ParticleLighting g_playerModelLighting[1];

static Shared_World scene;

static bool colour_is(const u8 colour[4], int red, int green, int blue)
{
    return colour[0] == red && colour[1] == green && colour[2] == blue && colour[3] == 0;
}

int main(void)
{
    Test_Check(colour_is(g_savedPlayerModelLighting, 56, 56, 56), "the first ambient colour is grey");
    Test_Check(colour_is(g_savedSecondaryMenuByteOptions, 255, 255, 255), "the first directional colour is white");

    struct CROMLevel_t level = {
        .m_AmbientLight = {10, 20, 30}, .m_DirectionalLight = {200, 210, 220}, .m_Direction = {0, -30, 40}};
    scene.levelInfo = &level;
    Scene_LoadSceneLight(&scene);
    Test_Check(colour_is(g_savedPlayerModelLighting, 10, 20, 30), "the ambient colour is saved");
    Test_Check(colour_is(g_savedSecondaryMenuByteOptions, 200, 210, 220), "the directional colour is saved");
    Test_Check(memcmp(g_sceneLightDirection, level.m_Direction, 3) == 0, "the direction is saved");
    Test_Check(memcmp(g_playerModelLighting[0].ambient, level.m_AmbientLight, 3) == 0 &&
                   memcmp(g_playerModelLighting[0].diffuse, level.m_DirectionalLight, 3) == 0,
               "the live light takes both colours");
    /* The direction is 50 long and is scaled to 127. */
    Test_Check(scene.lightDirection[0] == 0 && scene.lightDirection[1] == -76 && scene.lightDirection[2] == 101,
               "the scene keeps the direction at full length");

    memset(level.m_Direction, 0, sizeof level.m_Direction);
    Scene_LoadSceneLight(&scene);
    Test_Check(scene.lightDirection[1] == -76 && scene.lightDirection[2] == 101, "a level with no direction keeps the last one");

    /* The ends of the signed bytes and a direction of length one all come out at the full length. */
    static const struct {
        signed char in[3];
        short out[3];
    } ends[] = {
        {{-128, 0, 0}, {-127, 0, 0}},
        {{0, 127, 0}, {0, 127, 0}},
        {{0, 0, -1}, {0, 0, -127}},
        {{-128, -128, -128}, {-73, -73, -73}},
    };
    for (size_t i = 0; i < sizeof ends / sizeof ends[0]; i++) {
        memcpy(level.m_Direction, ends[i].in, sizeof level.m_Direction);
        memset(level.m_AmbientLight, 0, sizeof level.m_AmbientLight);
        memset(level.m_DirectionalLight, 255, sizeof level.m_DirectionalLight);
        Scene_LoadSceneLight(&scene);
        Test_Check(scene.lightDirection[0] == ends[i].out[0] && scene.lightDirection[1] == ends[i].out[1] &&
                       scene.lightDirection[2] == ends[i].out[2],
                   "an extreme direction is scaled to full length");
        Test_Check(colour_is(g_savedPlayerModelLighting, 0, 0, 0) && colour_is(g_savedSecondaryMenuByteOptions, 255, 255, 255),
                   "black and white are saved whole");
    }
    puts("scene_light: ok");
    return 0;
}
