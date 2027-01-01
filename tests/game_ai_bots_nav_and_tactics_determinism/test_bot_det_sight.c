/* SPDX-License-Identifier: GPL-3.0-or-later */
/* How far a bot sees, over the real game and renderer: across the full unfogged arena when fog is Off (even on short-fog
 * levels such as Turok 1), and under Original or Enhanced fog to the far plane or where fog hides the target, never past
 * either. Walls always block sight. A match of bots is the same under Authentic and Dynamic lighting. */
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
extern void Nav_RunBehaviorHandler(void *brain);
extern s32 Portal_FindNearestPointIndex(CNavData *graph, void *point);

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

/** Bot 0 looks at player 1 a distance ahead of it. Starts with Original fog so far-plane bounds apply unless Off is set. */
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
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_LINEAR), "the fog is Original");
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
    bot_brains[0].attackedSeconds = 5.0f / 3.0f;
    Test_Check(!notices(), "not even after it hit the bot");
    s_view.farPlane += 1024.0f;
    Test_Check(sees(), "a zoomed view reaches farther, and so does the bot");
    Bot_SetPosition(1, 0.0f, -500.0f);
    Test_Check(Nav_CanSeePlayer(&bot_players[1], &bot_players[0]), "a person sees the bot by the same rule");
    bot_wall_x = 10.0f;
    Bot_SetPosition(1, 20.0f, -500.0f);
    Test_Check(!sees(), "a wall still hides a near target");
    Test_Check(!Nav_CanSeePlayer(&bot_players[1], &bot_players[0]), "from either side");
    Test_Check(!Nav_CanSeeTarget(NULL, &bot_players[1]) && !Nav_CanSeeTarget(&bot_brains[0], NULL), "nobody sees nobody");
}

static void test_fog(int fill) {
    static const R_Rig haze = {.fog_near = 100.0f, .fog_far = 600.0f};
    face(fill, 1000.0f);
    bot_players[1].view = &s_view;
    s_view.fogNear = 900;
    s_view.farPlane = 1050.0f;
    const f32 original = Nav_SightLimit(&bot_players[1]);
    Test_Check(original < 1000.0f && !sees() && !notices(), "the original fog hides the bot sooner");

    R_RigSet(&haze);
    Test_Check(Nav_SightLimit(&bot_players[1]) == original, "the atmosphere of the level moves no sight");
    s_view.farPlane = 9000.0f;
    Bot_SetPosition(1, 0.0f, -4000.0f);
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_ENHANCED), "the fog is Enhanced");
    const f32 limit = Nav_SightLimit(&bot_players[1]);
    Test_Check(limit > 2000.0f && limit < 3000.0f && !sees(), "enhanced fog hides the bot before the far plane");
    s_view.farPlane = 300.0f;
    for (int level = R_FOG_LEVEL_LINEAR; level <= R_FOG_LEVEL_ENHANCED; ++level)
        Test_Check(R_FogSetLevel(level) && Nav_SightLimit(&bot_players[1]) <= 300.0f,
                   "active fog levels never see past the far plane");

    /* FOG OFF unlocks full-arena AI sight even on short-fog levels (e.g. Turok 1 farPlane 300), while walls still block. */
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_OFF), "the fog is Off");
    Test_Check(isinf(Nav_SightLimit(&bot_players[1])) && sees(),
               "with FOG OFF bots see across the full unfogged arena past short farPlane");
    Bot_SetPosition(1, 0.0f, -1200.0f);
    bot_brains[0].target = NULL;
    Test_Check(sees() && notices(),
               "with FOG OFF bots acquire targets past short farPlane");
    bot_wall_x = 10.0f;
    Bot_SetPosition(1, 20.0f, -2500.0f);
    Test_Check(!sees(), "walls still block line of sight when FOG is OFF");

    R_RigClear();
    (void)R_FogSetLevel(R_FOG_LEVEL_OFF);
}

enum { MATCH_TICKS = 300, MATCH_BOTS = 4, LIGHT_CYCLES = 3, CYCLE_TICKS = 20 };

/* What a match of bots leaves behind: every decision of every tick, and the shared random record at its end. */
typedef struct MatchEnd {
    BotDigest digest;
    uint8_t random[COM_RNG_SNAPSHOT_BYTES];
} MatchEnd;

/** Plays one match of bots that walk, look for each other and fight. A light of LIGHT_CYCLES - 1 switches the mode over and
 * over, as the lighting key does. */
static MatchEnd play(int fill, int light, int fog, const R_Rig *rig) {
    MatchEnd end = {.digest = Bot_DigestStart()};
    face(fill, 0.0f);
    for (int bot = 0; bot < BOT_SEATS; ++bot) {
        f32 *weights = (f32 *)(Bot_Definition(bot) + 0x40);
        weights[0] = weights[1] = weights[2] = 1.0f;
        bot_players[bot].next = bot + 1 < MATCH_BOTS ? &bot_players[bot + 1] : 0;
        bot_players[bot].actor.position0 = Bot_NodePosition(bot * 5 % BOT_NODES);
    }
    g_gameSession.menu[0].m_ActiveList.count = MATCH_BOTS;
    s_level.regions[0].n = s_level.regions[1].n = 0; /* a fog that ends sight well inside the arena */
    s_level.regions[0].a = 1050.0f;
    g_frameElapsedTime = 2.0f;
    R_RigSet(rig);
    Test_Check(R_FogSetLevel(fog), "the fog of the match");
    for (int tick = 0; tick < MATCH_TICKS; ++tick) {
        const bool cycled = tick / CYCLE_TICKS % 2 != 0;
        R_LightsSetMode(light == LIGHT_CYCLES - 1 ? (int)cycled : light);
        const int hurt = Graphu64_NextRandom() % MATCH_BOTS;
        bot_players[hurt].health = (Graphu64_NextRandom() % BOT_HEALTH + 1) * 256;
        for (int bot = 0; bot < MATCH_BOTS; ++bot) {
            AiController *brain = &bot_brains[bot];
            SharedPlayer *player = &bot_players[bot];
            brain->previous = brain->current;
            brain->current = Portal_FindNearestPointIndex(&g_navigationGraph, &player->actor.position0);
            player->actionFlags = 0;
            Nav_CollectEnemyTargets(brain);
            Target_UpdateTargetSelection(brain);
            Nav_RunBehaviorHandler(brain);
            brain->behaviour->update(player);
            if (brain->queue[0] >= 0 && (tick + bot) % 8 == 0)
                player->actor.position0 = Bot_NodePosition(brain->queue[0]);
            Bot_DigestBrain(&end.digest, bot);
        }
    }
    Test_Check(Com_RngSharedWrite(end.random) == 0, "the record at the end");
    R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
    R_RigClear();
    (void)R_FogSetLevel(R_FOG_LEVEL_OFF);
    return end;
}

/** One seed gives one match of 300 ticks, whichever way the level is lit and however often that changes. */
static void test_lighting_changes_no_match(void) {
    static const R_Rig rigs[] = {{.fog_near = 100.0f, .fog_far = 450.0f}, {0}};
    BotDigest hazy[R_FOG_LEVEL_ENHANCED + 1];
    for (int fog = R_FOG_LEVEL_OFF; fog <= R_FOG_LEVEL_ENHANCED; ++fog) {
        for (size_t rig = 0; rig < sizeof rigs / sizeof *rigs; ++rig) {
            const MatchEnd authentic = play(BOT_FILL_A, R_LIGHT_MODE_AUTHENTIC, fog, &rigs[rig]);
            if (rig == 0)
                hazy[fog] = authentic.digest;
            for (int light = R_LIGHT_MODE_DYNAMIC; light < LIGHT_CYCLES; ++light) {
                const MatchEnd other = play(BOT_FILL_A, light, fog, &rigs[rig]);
                Test_Check(other.digest == authentic.digest, "the bots do the same under every light");
                Test_Check(memcmp(other.random, authentic.random, sizeof other.random) == 0,
                           "and leave the same shared random record");
            }
        }
    }
    Test_Check(hazy[R_FOG_LEVEL_LINEAR] != hazy[R_FOG_LEVEL_OFF], "the sight of the bots reaches the digest");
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
    test_lighting_changes_no_match();
    for (int i = 0; i < 2; ++i) {
        test_region(fills[i]);
        test_view(fills[i]);
        test_fog(fills[i]);
        test_no_shot_past_sight(fills[i]);
    }
    puts("bot_det_sight: ok");
    return 0;
}
