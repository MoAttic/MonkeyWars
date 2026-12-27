/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Which props of a level shine. The defects this guards against are a platform that shines outside Monkey Tag or once it is
 * used, a teleporter that shines while it is switched off, and any of them under Original lighting.
 */
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SCENERECAT10C0.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "renderer/r_lights.h"
#include "renderer/r_prop_lights.h"

#include "test_check.h"

void Scene_NativePropLights(f32 x, f32 y, f32 z);

Shared_World g_world;
Shared_Game g_gameSettings;
SceneSpecialActors g_sceneSpecialActorTables;
s32 g_screenImageResourcesEnabled = 1;

static LevelActor s_platform, s_teleporter;
static SceneSwitchDescriptor s_link = {.type = 13};

/** The lights one camera at the origin builds. */
static R_LightFrame lights(void) {
    R_LightFrame frame;
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    Scene_NativePropLights(0.0f, 0.0f, 0.0f);
    R_LightsCommitFrame();
    R_LightsSnapshot(&frame);
    return frame;
}

static void set_level(void) {
    s_platform.position0 = (CVector3){100.0f, 10.0f, 0.0f};
    s_platform.flags = 0x2100;
    s_platform.behavior.state = 0;
    s_teleporter.position0 = (CVector3){-200.0f, 20.0f, 0.0f};
    s_teleporter.definition = &s_link;
    s_link.flags = 0;
    g_sceneSpecialActorTables.platformActors[3] = &s_platform;
    g_world.objects[0] = &s_teleporter;
    g_world.count = 1;
    g_world.modelSections = &g_world;
    g_gameSettings.counters.m_bFragTagOn = 1;
    R_LightsReset();
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
}

int main(void) {
    set_level();
    R_LightFrame frame = lights();
    Test_Check(frame.count == 2, "a platform and a teleporter shine");
    Test_Check(frame.lights[0].pos[0] == 100.0f && frame.lights[0].color[0] > frame.lights[0].color[2],
               "the platform shines warm where it stands");
    Test_Check(frame.lights[1].pos[0] == -200.0f && frame.lights[1].color[2] > frame.lights[1].color[0],
               "the teleporter shines cold where it stands");

    R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
    Test_Check(lights().count == 0, "Original lighting adds no light");
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_LightsSetPropLighting(0);
    Test_Check(lights().count == 0, "prop lights off add no light");
    R_LightsSetPropLighting(1);

    s_platform.behavior.state = 1;
    Test_Check(lights().count == 1, "a used platform is dark");
    s_platform.behavior.state = 0;
    s_platform.flags = 0x100;
    Test_Check(lights().count == 1, "a hidden platform is dark");
    s_platform.flags = 0x2000;
    Test_Check(lights().count == 1, "a platform that takes no part is dark");
    s_platform.flags = 0x2100;
    g_gameSettings.counters.m_bFragTagOn = 0;
    frame = lights();
    Test_Check(frame.count == 1 && frame.lights[0].pos[0] == -200.0f, "outside Monkey Tag only the teleporter shines");
    s_link.flags = 4;
    Test_Check(lights().count == 0, "a teleporter that is switched off is dark");

    set_level();
    g_world.modelSections = 0;
    Test_Check(lights().count == 0, "no level has no props");
    return 0;
}
