/* SPDX-License-Identifier: GPL-3.0-or-later */
/* How far a bot sees, over the real game and renderer: to the far plane of the view of its target or of the region that
 * target stands in, or to where the fog of the r_fog level hides it, and never past either. */
#include "bot_world.h"

#include "AI/NAV/SIGHT.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "CAMERA/FADE_AND_COLOR_BLEND_VIEWS.H"
#include "renderer/r_lights.h"
#include "renderer/r_public.h"
#include "renderer/r_rig.h"

#include <math.h>
#include <string.h>

extern s32 Nav_CollectEnemyTargets(AiController *brain);
extern s32 Target_UpdateTargetSelection(void *brain);
extern void Nav_UpdateTargetSteering(AiController *brain);

enum { REGIONS = 2, NO_FOG_START = 1000 };
#define FIRST_FAR 900.0f
#define SECOND_FAR 1400.0f

/* Section 0 of the world: two regions of a level, each with its own far plane. */
static struct {
    u32 sections, offset, end;
    u32 stride, count;
    ColorBlendRecord regions[REGIONS];
} s_level;
static GameplayCamera s_view;

/** Bot 0 looks at player 1 a distance ahead of it. */
static void face(int fill, f32 distance) {
    Bot_WorldInit(fill, 2, 5);
    memset(&s_level, 0, sizeof s_level);
    s_level.sections = 1;
    s_level.offset = offsetof(__typeof__(s_level), stride);
    s_level.end = sizeof s_level;
    s_level.stride = sizeof s_level.regions[0];
    s_level.count = REGIONS;
    s_level.regions[0].a = FIRST_FAR;
    s_level.regions[1].a = SECOND_FAR;
    s_level.regions[0].n = s_level.regions[1].n = NO_FOG_START;
    g_world.modelSections = &s_level;
    memset(&s_view, 0, sizeof s_view);
    Bot_SetPosition(0, 0.0f, 0.0f);
    Bot_SetPosition(1, 0.0f, -distance);
    bot_players[0].actor.yaw = 0.0f;
    bot_brains[0].target = NULL;
    R_RigClear();
    R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_OFF), "the fog is Off");
}

static s32 sees(void) {
    return Nav_CanSeeTarget(&bot_brains[0], &bot_players[1]);
}

static s32 notices(void) {
    Nav_CollectEnemyTargets(&bot_brains[0]);
    Target_UpdateTargetSelection(&bot_brains[0]);
    return bot_brains[0].target != NULL;
}

static void test_region(int fill) {
    static const u16 second = 1;
    face(fill, 1000.0f);
    Test_Check(Nav_SightLimit(&bot_players[1]) == FIRST_FAR, "off every floor the first region counts");
    Test_Check(!sees() && !notices(), "a target past the far plane of its region is not seen");
    bot_players[1].actor.model = (void *)&second;
    Test_Check(Nav_SightLimit(&bot_players[1]) == SECOND_FAR && sees() && notices(), "a longer region shows it");
    Bot_SetPosition(1, 0.0f, -SECOND_FAR);
    Test_Check(sees(), "sight reaches the far plane");
    Bot_SetPosition(1, 0.0f, -SECOND_FAR - 1.0f);
    Test_Check(!sees(), "and ends there");
    g_world.modelSections = NULL;
    Test_Check(isinf(Nav_SightLimit(&bot_players[1])) && sees(), "a world without regions has no far plane");
}

static void test_view(int fill) {
    face(fill, 1000.0f);
    bot_players[1].computerControlled = 0;
    bot_players[1].view = &s_view;
    s_view.fogNear = NO_FOG_START;
    s_view.farPlane = 1200.0f;
    Test_Check(sees() && notices(), "a player whose view reaches the bot is seen");
    s_view.farPlane = 999.0f;
    bot_brains[0].target = NULL;
    Test_Check(!sees() && !notices(), "one whose view ends before the bot is not, whatever its region shows");
    bot_brains[0].lastAttacker = &bot_players[1];
    bot_brains[0].attackedTimer = 500;
    Test_Check(!notices(), "not even after it hit the bot");
    s_view.farPlane += 1024.0f;
    Test_Check(sees(), "a zoomed view reaches farther, and so does the bot");
    bot_wall_x = 10.0f;
    Bot_SetPosition(1, 20.0f, -500.0f);
    Test_Check(!sees(), "a wall still hides a near target");
}

static void test_fog(int fill) {
    static const R_Rig haze = {.fog_near = 100.0f, .fog_far = 600.0f};
    face(fill, 1000.0f);
    bot_players[1].view = &s_view;
    s_view.fogNear = 900;
    s_view.farPlane = 1050.0f;
    Test_Check(sees(), "with the fog Off the bot sees to the far plane");
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_LINEAR), "the fog is Original");
    Test_Check(Nav_SightLimit(&bot_players[1]) < 1000.0f && !sees() && !notices(), "the original fog hides the bot sooner");

    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_RigSet(&haze);
    Test_Check(fabsf(Nav_SightLimit(&bot_players[1]) - 590.0f) < 1.0f && !sees(), "so does the haze of the level");
    s_view.farPlane = 9000.0f;
    Bot_SetPosition(1, 0.0f, -2500.0f);
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_VOLUMETRIC), "the fog is Volumetric");
    const f32 limit = Nav_SightLimit(&bot_players[1]);
    Test_Check(limit > 600.0f && limit < 2500.0f && !sees(), "volumetric fog ends sight before a distant far plane");
    s_view.farPlane = 300.0f;
    for (int level = R_FOG_LEVEL_OFF; level <= R_FOG_LEVEL_VOLUMETRIC; ++level)
        Test_Check(R_FogSetLevel(level) && Nav_SightLimit(&bot_players[1]) <= 300.0f, "no fog level sees past the far plane");
    R_RigClear();
    R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
    (void)R_FogSetLevel(R_FOG_LEVEL_OFF);
}

/** A bot that walks its route past a target works its weapon only within sight. */
static void test_no_shot_past_sight(int fill) {
    for (int near = 0; near < 2; ++near) {
        face(fill, near ? 800.0f : 1000.0f);
        AiController *bot = &bot_brains[0];
        bot->target = &bot_players[1];
        bot->jumpLinkActive = bot->kindFourLinkActive = bot->linkTraversalPhase = 0;
        bot->routeComplete = 1;
        bot->actionDelay = bot->actionDuration = bot->alternateCountdown = 5;
        bot->fireRequested = bot->actionFlagFrames = 0;
        Nav_UpdateTargetSteering(bot);
        Test_Check((bot->actionDelay == 4) == (near != 0), "the weapon runs within sight alone");
        Test_Check(near || (bot->fireRequested == 0 && bot->actionFlagFrames == 0), "no shot leaves past the far plane");
    }
}

int main(void) {
    static const int fills[] = {BOT_FILL_A, BOT_FILL_B};
    for (int i = 0; i < 2; ++i) {
        test_region(fills[i]);
        test_view(fills[i]);
        test_fog(fills[i]);
        test_no_shot_past_sight(fills[i]);
    }
    puts("bot_det_sight: ok");
    return 0;
}
