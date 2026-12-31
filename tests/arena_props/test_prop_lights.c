/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Which props of a level shine and glow. The defects this guards against are a platform that shines outside Monkey Tag or
 * once it is used, a teleporter that shines while it is switched off, a flag that shines or glows while it is carried, and
 * any of them under Original lighting.
 */
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RESULTS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SCENERECAT10C0.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "renderer/r_lava_lights.h"
#include "renderer/r_lights.h"
#include "renderer/r_prop_glow.h"

#include "test_check.h"
#include "match_roles.h"

#include <string.h>

void Scene_NativePropLights(f32 x, f32 y, f32 z);

Shared_World g_world;
Shared_Game g_gameSettings;
SceneSpecialActors g_sceneSpecialActorTables;
s32 g_screenImageResourcesEnabled = 1;

static LevelActor s_platform, s_teleporter;
static SceneSwitchDescriptor s_link = {.type = 13};
static SceneEffect s_flag, s_health;

/** The model index of a pickup is its place in the level's table: 1 is the flag here. */
int Scene_GetModelIdAtIndex(void *world, int modelIndex) {
    return modelIndex == 1 ? 3031 : 1702;
}

/** The glows the view of the last camera draws. */
static int glows(void) {
    static R_GlowShape shapes[R_GLOW_MAX_SHAPES];
    return (int)(R_PropGlow_Kept(shapes, R_GLOW_MAX_SHAPES) / R_GLOW_SHAPES_PER_PROP);
}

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
    Test_Roles(ROLES_FRAG_TAG);
    g_world.system11778.head = 0;
    R_LavaReset();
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
    Test_Roles(ROLES_NONE);
    frame = lights();
    Test_Check(frame.count == 1 && frame.lights[0].pos[0] == -200.0f, "outside Monkey Tag only the teleporter shines");
    s_link.flags = 4;
    Test_Check(lights().count == 0, "a teleporter that is switched off is dark");

    set_level();
    g_world.modelSections = 0;
    Test_Check(lights().count == 0 && glows() == 0, "no level has no props");

    set_level();
    Test_Check(lights().count == 2 && glows() == 2, "the platform and the teleporter glow");
    /* A health pickup, then the flag on its stand, in Capture the Flag, where the platform is dark. */
    Test_Roles(ROLES_CAPTURE_THE_FLAG);
    s_health = (SceneEffect){.model = 0, .position = {60.0f, 0.0f, 0.0f}, .next = &s_flag};
    s_flag = (SceneEffect){.model = 1, .position = {0.0f, 0.0f, 300.0f}};
    g_world.system11778.head = &s_health;
    frame = lights();
    Test_Check(frame.count == 2 && glows() == 2, "a flag on its stand shines and glows");
    Test_Check(frame.lights[1].pos[2] == 300.0f && (frame.lights[1].flags & R_LIGHT_SHADOW) != 0 &&
                   frame.lights[1].color[1] > frame.lights[1].color[0],
               "green where it stands, and it casts");
    s_flag.position = (CVector3){-500.0f, 0.0f, 80.0f};
    frame = lights();
    Test_Check(frame.count == 2 && glows() == 2 && frame.lights[1].pos[0] == -500.0f,
               "a dropped flag shines where it lies");
    Test_Check(G_FlagClaim(&g_gameSettings.playerSettings[0]), "a player takes the flag");
    Test_Check(lights().count == 1 && glows() == 1, "a carried flag does neither");
    Test_Roles(ROLES_FRAG_TAG);

    const float a[3] = {0.0f, 0.0f, 0.0f}, b[3] = {128.0f, 0.0f, 0.0f}, c[3] = {0.0f, 0.0f, 128.0f};
    R_LavaScanBegin(1u);
    R_LavaAddTriangle(a, b, c);
    R_LavaScanEnd();
    Test_Check(lights().count == 3 && glows() == 4, "a pool of lava glows");

    R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
    Test_Check(lights().count == 0 && glows() == 0, "Original lighting has no glow");
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    Test_Check(glows() == 0, "and keeps no place for Dynamic");
    R_LightsSetPropLighting(0);
    Test_Check(lights().count == 0 && glows() == 0, "prop lights off have no glow");
    return 0;
}
