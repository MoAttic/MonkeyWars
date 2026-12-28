/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The game side of the death stage (PORT/DEATH_STAGE.H). The takes and their clock live in fighter/death_takes.h.
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "TYPES.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/DEATH_STAGE.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_FALLEN.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_OPTIONS.H"
#include "fighter/death_takes.h"
#include "motech/vec3.h"
#include "sys/sys_public.h"

extern CNavData g_navigationGraph;
extern s32 Gobjinst_ChooseAnimationVariant(void *actor, s32 animationKind, s32 excluded);
extern s32 Cinema_IsSequenceActive(void);
extern f32 Region_GetPolygonHeight(void *polygon, f32 x, f32 z);
extern s32 Cinema_IsSequenceInWindow(void);
extern void ContPad_ClearControllerInput(void *input);
extern void Player_PlacePlayerForRound(SharedPlayer *player);
extern void Playerai_HandlePlayerDeath(SharedPlayer *player, void *attacker, s32 damageFlags, s32 state);
extern CCameraText *Gsky_PostScaledScreenMessage(void *owner, void *pool, u8 *text, f32 size);
extern void Gsky_ClearScreenMessage(void *message);
extern void Gsky_SetPlayerViewInputs(GameplayCamera *camera, s32 bobSuppression, f32 yaw, f32 pitch, f32 sway, f32 roll,
                                     f32 x, f32 y, f32 z, f32 height, Shared_Quad rotation, void *floorPolygon,
                                     f32 zoomBlend, f32 zoomFov);
extern f32 Graphu64_GetHorizontalAngle(CVector3 *direction);
extern f32 Graphu64_GetVerticalAngle(CVector3 *direction);

/** At VIEW_SET as controlKind the camera of a player stays where it was set. */
enum { VICTIMS = 3, TURNS = 16, VIEW_SET = 0 };
static constexpr float UNITS = FIGHTER_UNITS_PER_METRE;
static constexpr float FULL_TURN = 6.2831853f;
static constexpr float SPACING = 2.4f;       /* metres between two fighters, so nobody falls on the next */
static constexpr float GRID = 0.5f;          /* metres between two places that are looked at */
/* Steps of the grid: to each end of the row, to its front and back, and from it to the one behind the camera. */
enum { ROW_STEPS = 8, ROW_PLACES = 2 * ROW_STEPS + 1, FRONT_STEPS = 3, CAMERA_STEPS = 13 };
static constexpr float FLOOR_REACH = 1.5f;   /* metres between a place and its floor */
static constexpr float LEVEL_WITHIN = 0.04f; /* metres. Floor that differs more is not flat */
static constexpr float LANE_WITHIN = 0.8f;   /* metres, for the floor under the camera */
static constexpr float CAMERA_BACK = 5.5f;   /* metres from the row */
static constexpr float CAMERA_HIGH = 1.3f;
static constexpr float LOOKS_AT = 0.2f;    /* metres over the ground, so the lines stand under the fighters */
static constexpr float VIEW_DEGREES = 58.0f; /* from the lower to the upper edge */
static constexpr float VIEWER_BACK = 1.0f; /* the one who holds the view stands that far behind the camera */
/** The match fades in and the camera draws the place, before the first take. */
static constexpr double LEAD_SECONDS = 1.5;
static constexpr float TITLE_SECONDS = 3.0f;
static constexpr float RELEASE_SECONDS = 0.5f;
static const MoTechVec3 UP = {0.0f, 1.0f, 0.0f};

/** Where the row stands, in metres. */
typedef struct Spot {
    MoTechVec3 middle, along, back; /* along the row, and from it to the camera */
} Spot;

static struct {
    bool on, over;
    uint32_t lead, frame; /* frames before the first take, and since it began */
    Spot spot;
    SharedPlayer *victims[VICTIMS];
    int count;
    SharedPlayer *viewer;
} s_stage;
/* The lines of the view. A posted message keeps a pointer to its text. */
static u8 s_title[64], s_way[64];
static u8 s_released[] = "RELEASE";

static CVector3 units(MoTechVec3 v) {
    return (CVector3){v.x * UNITS, v.y * UNITS, v.z * UNITS};
}

static MoTechVec3 beside(MoTechVec3 from, MoTechVec3 way, float metres) {
    return motech_vec3_add(from, motech_vec3_scale(way, metres));
}

/** Gives the frames of the simulation in a second. Each tick builds one. */
static uint32_t frames_per_second(void) {
    return (uint32_t)lround(1.0 / g_tickSeconds);
}

/* ---- the place ---- */

/**
 * Finds the floor under a place. The floor polygons hold for the whole level, while its props are there only once a camera
 * drew them.
 * @param place The place in metres.
 * @param height Receives the height of the floor in metres.
 * @return False when no floor is there.
 */
static bool floor_at(MoTechVec3 place, float *height) {
    CVector3 at = units(place);
    void *const polygon = Scene_FindFloorPolygon(&g_world, &at);
    if (!polygon)
        return false;
    *height = Region_GetPolygonHeight(polygon, at.x, at.z) / UNITS;
    return fabsf(*height - place.y) < FLOOR_REACH;
}

/**
 * Tells whether one line across the row has room: flat floor for the fighters, and floor all the way to the camera, so no
 * wall stands between.
 * @param spot The spot, on its floor.
 * @param lane The place of the line in the row.
 * @return True when it has.
 */
static bool lane_free(const Spot *spot, MoTechVec3 lane) {
    float height = 0.0f;
    for (int step = -FRONT_STEPS; step <= CAMERA_STEPS; ++step) {
        const float most = step <= FRONT_STEPS ? LEVEL_WITHIN : LANE_WITHIN;
        if (!floor_at(beside(lane, spot->back, (float)step * GRID), &height) || fabsf(height - spot->middle.y) > most)
            return false;
    }
    return true;
}

/**
 * Sets a spot on its floor and counts the places along the row that have room.
 * @param spot The spot.
 * @return The places up to the first without room, ROW_PLACES when the whole row fits.
 */
static int room_at(Spot *spot) {
    if (!floor_at(spot->middle, &spot->middle.y))
        return 0;
    for (int place = 0; place < ROW_PLACES; ++place) {
        if (!lane_free(spot, beside(spot->middle, spot->along, (float)(place - ROW_STEPS) * GRID)))
            return place;
    }
    return ROW_PLACES;
}

/**
 * Finds the first place on the ways of the bots that has room, turned to any side.
 * @return The spot. A level without one stops the run.
 */
static Spot find_spot(void) {
    int most = 0;
    for (s32 i = 0; i < g_navigationGraph.m_nNavNodes; ++i) {
        const NavigationPoint *const point = navigationRecord(g_navigationGraph.points, i);
        const MoTechVec3 at = {point->position.x / UNITS, point->position.y / UNITS, point->position.z / UNITS};
        for (int turn = 0; turn < TURNS; ++turn) {
            const float angle = FULL_TURN * (float)turn / TURNS;
            Spot spot = {.middle = at,
                         .along = {cosf(angle), 0.0f, sinf(angle)},
                         .back = {-sinf(angle), 0.0f, cosf(angle)}};
            const int room = room_at(&spot);
            if (room == ROW_PLACES)
                return spot;
            most = room > most ? room : most;
        }
    }
    G_Fatal("the death stage finds no flat ground at %d places of this level, the best has %d of %d",
            (int)g_navigationGraph.m_nNavNodes, most, (int)ROW_PLACES);
}

/* ---- the players ---- */

/**
 * Stands a player still at a place.
 * @param player The player.
 * @param place The place in metres.
 * @param facing The way it faces.
 */
static void stand(SharedPlayer *player, MoTechVec3 place, MoTechVec3 facing) {
    CVector3 way = units(facing);
    const CVector3 at = units(place);
    player->actor.position0 = at;
    player->weapon.position0 = at;
    player->movementPosition = at;
    player->movementSpeed = 0.0f;
    player->sideSpeed = 0.0f;
    player->actor.position1 = (CVector3){0.0f, 0.0f, 0.0f};
    player->actor.yaw = Graphu64_GetHorizontalAngle(&way);
    player->weapon.yaw = player->actor.yaw;
    player->pitch = 0.0f;
    player->actor.model = Scene_FindFloorPolygon(&g_world, &player->actor.position0);
    player->weapon.model = player->actor.model;
}

/** Brings one of those who die back, holds it on its mark and kills it, as the take asks. */
static void play_victim(int number, const DeathTake *take) {
    SharedPlayer *const victim = s_stage.victims[number];
    if (take->begins)
        Player_PlacePlayerForRound(victim);
    if (victim->health == 0) {
        victim->stateTime = 0.0f; /* the game brings a bot back by it */
        return;
    }
    const float place = ((float)number - 0.5f * (float)(s_stage.count - 1)) * SPACING;
    stand(victim, beside(s_stage.spot.middle, s_stage.spot.along, place), s_stage.spot.along);
    if (take->kills) {
        victim->health = 0;
        Playerai_HandlePlayerDeath(victim, victim, 0, take->clip->state);
    }
}

/** Takes every input away and plays the take. */
static void hold_players(const DeathTake *take) {
    for (SharedPlayer *player = g_transientPlayerList; player; player = player->next) {
        ContPad_ClearControllerInput(player->tuning);
        player->aiController->fireRequested = 0;
        player->aiController->actionFlagFrames = 0;
        /* A bot fires as long as it has rounds, and one that dies with rounds leaves a pickup in the picture. */
        player->ammo[0] = player->ammo[1] = player->ammo[2] = 0;
    }
    const Spot *const spot = &s_stage.spot;
    stand(s_stage.viewer, beside(spot->middle, spot->back, CAMERA_BACK + VIEWER_BACK), spot->back);
    for (int i = 0; i < s_stage.count; ++i)
        play_victim(i, take);
}

/* ---- the picture ---- */

static void aim_camera(void) {
    const Spot *const spot = &s_stage.spot;
    const MoTechVec3 eye = beside(beside(spot->middle, spot->back, CAMERA_BACK), UP, CAMERA_HIGH);
    CVector3 way = units(motech_vec3_sub(beside(spot->middle, UP, LOOKS_AT), eye));
    const CVector3 at = units(eye);
    const Shared_Quad upright = {.f = {0.0f, 0.0f, 0.0f, 1.0f}};
    s_stage.viewer->controlKind = VIEW_SET;
    Gsky_SetPlayerViewInputs((GameplayCamera *)s_stage.viewer->view, 1, Graphu64_GetHorizontalAngle(&way),
                             -Graphu64_GetVerticalAngle(&way), 0.0f, 0.0f, at.x, at.y, at.z, 0.0f, upright, nullptr, 1.0f,
                             VIEW_DEGREES);
}

static void clear_lines(void) {
    const GameplayCamera *const view = (const GameplayCamera *)s_stage.viewer->view;
    for (CCameraText *line = (CCameraText *)view->objects.head; line; line = (CCameraText *)line->next)
        Gsky_ClearScreenMessage(line);
}

static void post(u8 *line, float seconds) {
    (void)Gsky_PostScaledScreenMessage(g_gameSession.players, s_stage.viewer->view, line, seconds);
}

static void log_line(const char *line) {
    if (fputs(line, stdout) < 0 || fflush(stdout) != 0)
        G_Fatal("the death stage could not write its log");
}

/** Writes which death animations the model of each fighter has. One without the clip keeps the pose it died in. */
static void log_clips(void) {
    DeathTake take = {.clip = nullptr};
    for (int i = 0; i < s_stage.count; ++i) {
        for (int number = 1; DeathTakes_At(number, 0, frames_per_second(), &take); ++number) {
            const bool has = Gobjinst_ChooseAnimationVariant(s_stage.victims[i], take.clip->clip, -1) != -1;
            char line[96];
            if (snprintf(line, sizeof line, "deathstage: character %d %s %d\n", s_stage.victims[i]->record->character,
                         has ? "has" : "lacks", take.clip->clip) >= (int)sizeof line)
                G_Fatal("a clip of the death stage does not fit its line");
            log_line(line);
        }
    }
}

/** Writes the time of the first take, which places it in a recording of the screen. */
static void log_start(void) {
    int64_t now = 0;
    if (!Sys_WallMilliseconds(&now))
        G_Fatal("the death stage could not read the time");
    char line[64];
    if (snprintf(line, sizeof line, "deathstage: started at %lld.%03d\n", (long long)(now / 1000), (int)(now % 1000)) >=
        (int)sizeof line)
        G_Fatal("the time of the death stage does not fit its line");
    log_line(line);
}

/** Names the take on the view and in the log. */
static void name_take(const DeathTake *take) {
    clear_lines();
    const DeathClip *const clip = take->clip;
    int length = snprintf((char *)s_title, sizeof s_title, "%d  %s", clip->clip, clip->cause);
    if (length >= 0 && length < (int)sizeof s_title && take->alone)
        length = snprintf((char *)s_way, sizeof s_way, "CLIP ALONE");
    else if (length >= 0 && length < (int)sizeof s_title)
        length = snprintf((char *)s_way, sizeof s_way, "RAGDOLL FROM %.1f SECONDS", (double)clip->release);
    if (length < 0 || length >= (int)sizeof s_way)
        G_Fatal("the name of a death take does not fit its line");
    post(s_title, TITLE_SECONDS);
    post(s_way, TITLE_SECONDS);
    log_line(take->alone ? "deathstage: the clip alone\n" : "deathstage: the clip with its release\n");
}

/* ---- the stage ---- */

/** Casts the match: the bot of the first camera holds the view and the next ones die. */
static void open_stage(void) {
    if (g_gameSettings.counters.m_bFragTagOn != 0)
        G_Fatal("the death stage needs a match without frag tag, which turns a fighter into the monkey");
    s_stage.lead = 0;
    s_stage.frame = 0;
    s_stage.count = 0;
    s_stage.viewer = nullptr;
    for (SharedPlayer *player = g_transientPlayerList; player; player = player->next) {
        if (player->view && !s_stage.viewer)
            s_stage.viewer = player;
        else if (s_stage.count < VICTIMS)
            s_stage.victims[s_stage.count++] = player;
    }
    if (!s_stage.viewer || s_stage.count == 0)
        G_Fatal("the death stage needs a match with a view and one more fighter");
    s_stage.spot = find_spot();
    s_stage.on = true;
}

/** Tells whether the match is past its intro and moves. */
static bool in_play(void) {
    return Cinema_IsSequenceActive() == 0 && Cinema_IsSequenceInWindow() == 0 && g_world.frozen == 0 &&
           g_gameSession.simFrozen == 0;
}

bool G_DeathStageOn(void) {
    return s_stage.on;
}

bool G_DeathStageStep(void) {
    const int number = G_OptionInt("g_deathStage");
    if (number == 0)
        return false;
    if (!in_play())
        return s_stage.on;
    if (!s_stage.on)
        open_stage();
    DeathTake take = {.clip = nullptr};
    if (!DeathTakes_At(number, s_stage.frame, frames_per_second(), &take)) {
        if (!s_stage.over)
            log_line("deathstage: over\n");
        s_stage.over = true;
        return true;
    }
    const FighterRehearsal rehearsal = {.on = true, .clip_alone = take.alone, .release = take.clip->release};
    Fighter_FallenRehearse(&rehearsal);
    const bool leads = (double)s_stage.lead * g_tickSeconds < LEAD_SECONDS;
    if (leads)
        take.begins = s_stage.lead++ == 0;
    hold_players(&take);
    aim_camera();
    if (leads)
        return true;
    if (s_stage.frame == 0) {
        log_clips();
        log_start();
    }
    if (take.begins)
        name_take(&take);
    if (take.releases)
        post(s_released, RELEASE_SECONDS);
    ++s_stage.frame;
    return true;
}
