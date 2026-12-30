/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The game side of the death stage (PORT/DEATH_STAGE.H). The takes and their clock live in fighter/death_takes.h.
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "TYPES.H"
#include "COMMON/AIPROFILE.H"
#include "PORT/MATCH_ROLES.H"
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
extern s32 CCollision_SweepPoint(void *actor, CVector3 from, CVector3 to, void *info);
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
static constexpr float CHEST = 1.0f;         /* metres over the ground, for the ways that have to be open */
static constexpr float OPEN_BEHIND = 1.5f;   /* metres from each fighter to the next wall */
static constexpr float OPEN_BESIDE = 2.2f;   /* the same past each end of the row */
/** The walls around a place load once the row and the camera are there. A turn on the same place has them. */
static constexpr double LOAD_SECONDS = 0.5, TURN_SECONDS = 0.1;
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
    bool found;     /* the spot is open, so the takes may begin */
    int32_t place;  /* the turn of the spot, counted through all places of the level */
    double waited;  /* seconds the row stands there */
    double wait;    /* seconds until its walls are there */
    double looked;  /* seconds spent on all places so far */
    SharedPlayer *victims[VICTIMS];
    int count;
    SharedPlayer *viewer;
} s_stage;
/* The lines of the view. A posted message keeps a pointer to its text. */
static u8 s_title[64], s_way[64];
static u8 s_released[] = "RELEASE";

/**
 * Turns a place or a way in metres into units of the game.
 * @param v The vector in metres.
 * @return The same in units.
 */
static CVector3 units(MoTechVec3 v) {
    return (CVector3){v.x * UNITS, v.y * UNITS, v.z * UNITS};
}

/**
 * Gives the place some way off another.
 * @param from The place in metres.
 * @param way The way, of length 1.
 * @param metres How far.
 * @return The place in metres.
 */
static MoTechVec3 beside(MoTechVec3 from, MoTechVec3 way, float metres) {
    return motech_vec3_add(from, motech_vec3_scale(way, metres));
}

/**
 * Gives the frames of the simulation in a second. Each tick builds one.
 * @return The frames.
 */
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
 * Tells where one of those who die stands.
 * @param spot Where the row stands.
 * @param number Its number in the row.
 * @return The place in metres.
 */
static MoTechVec3 mark_of(const Spot *spot, int number) {
    return beside(spot->middle, spot->along, ((float)number - 0.5f * (float)(s_stage.count - 1)) * SPACING);
}

/**
 * Tells where the camera stands.
 * @param spot Where the row stands.
 * @return The place in metres.
 */
static MoTechVec3 eye_of(const Spot *spot) {
    return beside(beside(spot->middle, spot->back, CAMERA_BACK), UP, CAMERA_HIGH);
}

/**
 * Tells whether nothing stands between two places but the fighter itself. A wall stops what meets
 * its front alone, so one who stands behind it is found on the way back.
 * @param fighter The fighter, which does not count.
 * @param from One place in metres.
 * @param to The other.
 * @return True when the way is open.
 */
static bool way_open(SharedPlayer *fighter, MoTechVec3 from, MoTechVec3 to) {
    return CCollision_SweepPoint(&fighter->actor, units(from), units(to), &g_particleCollisionProbeResult) == 0 &&
           CCollision_SweepPoint(&fighter->actor, units(to), units(from), &g_particleCollisionProbeResult) == 0;
}

/**
 * Tells whether the camera sees every fighter and past both ends of the row, and no wall is near. The floor alone does not tell: it goes on under
 * walls. The row has to stand on the spot, or its walls are not loaded.
 * @return True when it is so.
 */
static bool row_open(void) {
    const Spot *const spot = &s_stage.spot;
    if (s_stage.count < 1 || s_stage.count > VICTIMS)
        G_Fatal("the row of the death stage holds %d fighters", s_stage.count);
    for (int i = 0; i < s_stage.count; ++i) {
        const MoTechVec3 chest = beside(mark_of(spot, i), UP, CHEST);
        if (!way_open(s_stage.victims[i], chest, eye_of(spot)) ||
            !way_open(s_stage.victims[i], chest, beside(chest, spot->back, -OPEN_BEHIND)))
            return false;
    }
    const int last = s_stage.count - 1;
    const MoTechVec3 low = beside(mark_of(spot, 0), UP, CHEST), high = beside(mark_of(spot, last), UP, CHEST);
    const MoTechVec3 lower = beside(low, spot->along, -OPEN_BESIDE), higher = beside(high, spot->along, OPEN_BESIDE);
    const bool low_end = way_open(s_stage.victims[0], low, lower) && way_open(s_stage.victims[0], lower, eye_of(spot));
    return low_end && way_open(s_stage.victims[last], high, higher) &&
           way_open(s_stage.victims[last], higher, eye_of(spot));
}

/**
 * Moves on to the next turn of a place on the ways of the bots that has flat floor for the row.
 * @param after The turn it stands on, or -1 for the first. A level without another stops the run.
 */
static void next_spot(int32_t after) {
    const int32_t turns = (int32_t)g_navigationGraph.m_nNavNodes * TURNS;
    for (int32_t place = after + 1; place < turns; ++place) {
        const NavigationPoint *const point = navigationRecord(g_navigationGraph.points, place / TURNS);
        const float angle = FULL_TURN * (float)(place % TURNS) / (f32)TURNS;
        Spot spot = {.middle = {point->position.x / UNITS, point->position.y / UNITS, point->position.z / UNITS},
                     .along = {cosf(angle), 0.0f, sinf(angle)},
                     .back = {-sinf(angle), 0.0f, cosf(angle)}};
        if (room_at(&spot) < ROW_PLACES)
            continue;
        s_stage.spot = spot;
        s_stage.wait = after >= 0 && after / TURNS == place / TURNS ? TURN_SECONDS : LOAD_SECONDS;
        s_stage.waited = 0.0;
        s_stage.place = place;
        return;
    }
    G_Fatal("the death stage finds no open flat ground at %d places of this level", (int)g_navigationGraph.m_nNavNodes);
}

/**
 * Looks at the spot the row stands on once its walls are there, and moves on when it is not open.
 */
static void survey(void) {
    s_stage.waited += g_tickSeconds;
    s_stage.looked += g_tickSeconds;
    if (s_stage.waited < s_stage.wait)
        return;
    s_stage.found = row_open();
    if (!s_stage.found)
        next_spot(s_stage.place);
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

/**
 * Brings one of those who die back, holds it on its mark and kills it, as the take asks.
 * @param number Its number in the row.
 * @param take The take that runs.
 */
static void play_victim(int number, const DeathTake *take) {
    SharedPlayer *const victim = s_stage.victims[number];
    if (take->begins)
        Player_PlacePlayerForRound(victim);
    if (victim->health == 0) {
        victim->stateTime = 0.0f; /* the game brings a bot back by it */
        return;
    }
    stand(victim, mark_of(&s_stage.spot, number), s_stage.spot.along);
    if (take->kills) {
        victim->health = 0;
        Playerai_HandlePlayerDeath(victim, victim, 0, take->clip->state);
    }
}

/**
 * Takes every input away and plays the take.
 * @param take The take that runs.
 */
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

/** Sets the camera of the viewer on its place, with the row in the middle of the picture. */
static void aim_camera(void) {
    const Spot *const spot = &s_stage.spot;
    const MoTechVec3 eye = eye_of(spot);
    CVector3 way = units(motech_vec3_sub(beside(spot->middle, UP, LOOKS_AT), eye));
    const CVector3 at = units(eye);
    const Shared_Quad upright = {.f = {0.0f, 0.0f, 0.0f, 1.0f}};
    s_stage.viewer->controlKind = VIEW_SET;
    Gsky_SetPlayerViewInputs((GameplayCamera *)s_stage.viewer->view, 1, Graphu64_GetHorizontalAngle(&way),
                             -Graphu64_GetVerticalAngle(&way), 0.0f, 0.0f, at.x, at.y, at.z, 0.0f, upright, nullptr, 1.0f,
                             VIEW_DEGREES);
}

/** Takes every line off the view. */
static void clear_lines(void) {
    const GameplayCamera *const view = (const GameplayCamera *)s_stage.viewer->view;
    for (CCameraText *line = (CCameraText *)view->objects.head; line; line = (CCameraText *)line->next)
        Gsky_ClearScreenMessage(line);
}

/**
 * Shows a line on the view.
 * @param line The text, which has to stay as it is while it shows.
 * @param seconds How long it shows.
 */
static void post(u8 *line, float seconds) {
    (void)Gsky_PostScaledScreenMessage(g_gameSession.players, s_stage.viewer->view, line, seconds);
}

/**
 * Writes a line to the log at once. A log that cannot be written stops the run.
 * @param line The line with its line break.
 */
static void log_line(const char *line) {
    if (fputs(line, stdout) < 0 || fflush(stdout) != 0)
        G_Fatal("the death stage could not write its log");
}

/**
 * Writes which death animations the model of each fighter has. One without the clip keeps the pose
 * it died in.
 */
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
    char line[128];
    if (snprintf(line, sizeof line, "deathstage: started at %lld.%03d on turn %d of the places after %.2f seconds of looking\n",
                 (long long)(now / 1000), (int)(now % 1000), (int)s_stage.place, s_stage.looked) >= (int)sizeof line)
        G_Fatal("the time of the death stage does not fit its line");
    log_line(line);
}

/**
 * Names the take on the view and in the log.
 * @param take The take that begins.
 */
static void name_take(const DeathTake *take) {
    clear_lines();
    const DeathClip *const clip = take->clip;
    int length = snprintf((char *)s_title, sizeof s_title, "%d  %s", clip->clip, clip->cause);
    if (length >= 0 && length < (int)sizeof s_title && take->alone)
        length = snprintf((char *)s_way, sizeof s_way, "CLIP ALONE");
    else if (length >= 0 && length < (int)sizeof s_title)
        length = snprintf((char *)s_way, sizeof s_way, "RAGDOLL FROM %.1f SECONDS", take->release_seconds);
    if (length < 0 || length >= (int)sizeof s_way)
        G_Fatal("the name of a death take does not fit its line");
    post(s_title, TITLE_SECONDS);
    post(s_way, TITLE_SECONDS);
    log_line(take->alone ? "deathstage: the clip alone\n" : "deathstage: the clip with its release\n");
}

/* ---- the stage ---- */

/** Casts the match: the bot of the first camera holds the view and the next ones die. */
static void open_stage(void) {
    if (G_FragTagRuns())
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
    s_stage.found = false;
    s_stage.looked = 0.0;
    next_spot(-1);
    s_stage.on = true;
}

/**
 * Tells whether the match is past its intro and moves.
 * @return True when it is.
 */
static bool in_play(void) {
    const bool intro = Cinema_IsSequenceActive() != 0 || Cinema_IsSequenceInWindow() != 0;
    return !intro && g_world.frozen == 0 && g_gameSession.simFrozen == 0;
}

/**
 * Answers whether the stage holds the match in play.
 * @return True while it does.
 */
bool G_DeathStageOn(void) {
    return s_stage.on;
}

/**
 * Steps the stage by one built frame, before the players move.
 * @return True while it holds them, so nobody reads a pad or a bot.
 */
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
    const FighterRehearsal rehearsal = {.on = true, .clip_alone = take.alone};
    Fighter_FallenRehearse(&rehearsal);
    const bool leads = (double)s_stage.lead * g_tickSeconds < LEAD_SECONDS;
    if (leads)
        take.begins = s_stage.lead == 0;
    hold_players(&take);
    aim_camera();
    if (leads) {
        if (s_stage.lead == 0 || s_stage.found)
            ++s_stage.lead;
        else
            survey();
        return true;
    }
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
