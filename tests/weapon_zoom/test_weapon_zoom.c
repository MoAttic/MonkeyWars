/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The sights of the Tek Bow and the Plasma Rifle, the two weapons whose second mode zooms, from the mode button to the lens.
 * The weapon records, the weapon states, the body update, the look and the camera are those of the game. A full sight on the
 * cartridge blends 0.7 of the way from its 75 degree lens to one of 3 degrees, a quarter of the way left in each of its thirty
 * frames a second, and slows the turn of the view by 0.99 of the blend. */
#include "camera_view.h"

#include "COMMON/AIPROFILE.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/PROBE.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/WEAPON_RECORD.H"
#include "input/in_look_host.h"

typedef struct ViewTuning {
    f32 yawScale, yawRate, pitchRate, pitchScale, downScale, upScale;
} ViewTuning;

extern s32 Actor_RequestActorState(void *actor, void *stateController, s32 action);
extern void Weaponai_UpdateCallbacksAndTimers(struct LevelActor *actor, struct Dest *state);
extern void Player_UpdateBodyMovementAndActions(SharedPlayer *player);
extern void Player_UpdatePlayerCamera(SharedPlayer *player, LevelActor *body);
extern void Player_UpdateViewAngles(SharedPlayer *player, LevelActor *body, ViewTuning *tuning, f32 frameStep);
extern void ContPad_BuildControllerState(void *input, void *player);
extern void Playerai_DrawProjectedAimIcon(GameplayCamera *view, CVector3 *point, s32 icon, f32 frame, f32 scale, f32 size);
extern float Hud_TextAspectScale(void);

/* What a player stands in while the body runs. */
#define QUIET(symbol)                                                                              \
    int quiet_##symbol(void) __asm__("__wrap_" #symbol);                                           \
    int quiet_##symbol(void) {                                                                     \
        return 0;                                                                                  \
    }
QUIET(Portal_UpdateActorCurrentNode)
QUIET(Scene_UpdateMovementTriggers)
QUIET(G_LevelThingsKill)
QUIET(G_EffectMix)
QUIET(G_SoundAt)
QUIET(Player_UpdatePlayerEffectLights)
QUIET(Playerai_UpdateModelBlend)
QUIET(Playerai_UpdateHeldWeaponModel)
QUIET(TeamSelect_UpdateDraftPanel)
QUIET(ItemMenu_UpdateToggleMenu)
QUIET(ContPad_PlaceController)
QUIET(Scene_ChangeInstanceModel)
QUIET(Gobjinst_UpdateActorGroundRotation)
QUIET(Gobjinst_UpdateActorRootDisplacement)
QUIET(Gobjinst_ChooseAnimationVariant)
QUIET(Gobjinst_RequestAnimationKind)
QUIET(Actor_ApplySupportingPlatformMotion)
QUIET(Unicol_MoveActorWithCollision)
QUIET(use_hd_weapon_models)
QUIET(use_hd_actor_weapon_models)

void *no_surface(void *actor) __asm__("__wrap_InstHdr_FindActorModelEntry");
void *no_surface(void *actor) {
    return (void)actor, nullptr;
}

s32 on_ground(void *actor) __asm__("__wrap_InstHdr_GetActorMotionState");
s32 on_ground(void *actor) {
    return (void)actor, 1;
}

typedef struct Sprite {
    s32 icon;
    f32 x, y;
} Sprite;
static Sprite sprite;

s32 note_sprite(s32 icon, s32 index, f32 x, f32 y, f32 scaleX, f32 scaleY, s32 scaled,
                u32 rgba) __asm__("__wrap_OnScreen_DrawSpriteResource");
s32 note_sprite(s32 icon, s32 index, f32 x, f32 y, f32 scaleX, f32 scaleY, s32 scaled, u32 rgba) {
    (void)index, (void)scaleX, (void)scaleY, (void)scaled, (void)rgba;
    sprite = (Sprite){icon, x, y};
    return 1;
}

enum { TEK_BOW = 2, RIFLE = 5, PLASMA = 7, STAND = 2, WEAPON_IDLE = 2, FULL = 100, SECOND = 30, MATCH_MODE = 13 };
enum : unsigned { MODE_BUTTON = 0x4000u };

static constexpr double DEGREE = 3.14159265358979323846 / 180.0;
static constexpr double SIGHT = 0.7;   /* the blend of a full sight */
static constexpr double SHARE = 0.25;  /* of the way left, in one frame of the cartridge */
static constexpr double AUTHORED = 75.0;
static constexpr double NARROWEST = 3.0;

static const int scoped[] = {TEK_BOW, PLASMA};
enum { SCOPED = sizeof scoped / sizeof *scoped };

typedef struct Picture {
    const char *name;
    uint32_t width, height;
} Picture;
static const Picture shapes[] = {
    {"4:3", 1600, 1200}, {"16:9", 1920, 1080}, {"3:2", 2160, 1440}, {"21:9", 3440, 1440}, {"5:4", 1280, 1024}};
enum { SHAPES = sizeof shapes / sizeof *shapes };

static SharedPlayer *const player = &view_players[0];
static GameplayCamera *const camera = &view_cams[0];
static AiController brain;
static _Alignas(16) u8 definition[1024];

/** Raises a weapon with ammunition in the hands of a player who stands still before a view. */
static void raise_weapon(int weapon, int hz) {
    view_world(1, (ViewSurface){320, 240}, Game_StepUnits(1.0 / hz));
    Game_AuthoredFrameNote(true);
    memset(&brain, 0, sizeof brain);
    memset(definition, 0, sizeof definition);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_cinemaSequenceState, 0, sizeof(struct Shared_MenuContext));
    ((struct Shared_MenuContext *)g_cinemaSequenceState)->resourceDC = -1;
    g_gameSession.mode = MATCH_MODE;
    g_gameSession.simFrozen = 0;
    g_world.frozen = 0;
    ((struct Model *)definition)->flags = 2;
    ((Resource_u1 *)definition)->value20 = 1.0f;
    view_records[0].yawSensitivity = view_records[0].sensitivity = 128;
    view_records[0].profileMode = 2;
    player->aiController = &brain;
    player->actor.kind = 1;
    player->actor.definition = player->weapon.definition = definition;
    player->actor.rotation.w = 1.0f;
    player->character = g_playerActionStateHandlers;
    player->controlKind = 1;
    player->actionState = STAND;
    player->animationId = player->previousAnimationId = 1;
    player->health = 25600;
    player->runType = 1;
    player->spin = 1.0f;
    player->ammo[0] = player->ammo[1] = FULL;
    player->selectedWeapon = -1;
    player->requestedWeapon = (s16)weapon;
    player->weapon.kind = 1;
    player->weapon.flags = 0x300000;
    struct Dest *const state = &player->weapon.behavior;
    state->animation = player;
    state->table = g_weaponInfoByType[weapon]->states;
    EXPECT(Actor_RequestActorState(&player->weapon, state, 0) && player->selectedWeapon == weapon, "weapon %d is not raised", weapon);
    EXPECT(Actor_RequestActorState(&player->weapon, state, WEAPON_IDLE), "weapon %d is not ready", weapon);
}

/** One tick of a match: the weapon reads the buttons, then the body and the view move. */
static void tick(unsigned pressed) {
    player->actionFlags = player->inputFlags = (s32)pressed;
    Weaponai_UpdateCallbacksAndTimers(&player->weapon, &player->weapon.behavior);
    Player_UpdateBodyMovementAndActions(player);
    Player_UpdatePlayerCamera(player, &player->actor);
}

static void run(int ticks) {
    for (int i = 0; i < ticks; ++i) tick(0);
}

/** The tangent of half the vertical angle the cartridge draws an angle of its lens with. */
static double half_slope(double degrees) {
    const double shape = (double)CAMERA_FOVY_SHAPE / (4.0 / 3.0);
    return tan(atan2(sin(degrees * DEGREE) * shape, cos(degrees * DEGREE)) / 2.0);
}

static double shown_slope(void) {
    return tan((double)camera->fovY * DEGREE / 2.0);
}

/** How many times larger a full sight draws the world. */
static double full_power(void) {
    return half_slope(AUTHORED) / half_slope(AUTHORED + SIGHT * (NARROWEST - AUTHORED));
}

static bool near_to(double got, double want, double within) {
    return fabs(got - want) <= within;
}

/** Raises and lowers the sight of a weapon and checks that it is as strong as on the cartridge. */
static void check_power(int weapon, const Picture *shape, int fov) {
    view_target_width = shape->width;
    view_target_height = shape->height;
    raise_weapon(weapon, SECOND);
    EXPECT(Camera_SetPlayerFov(0, fov) == 0, "no field of view of %d", fov);
    run(1);
    const double open = shown_slope();
    const float aspect = camera->aspect;
    tick(MODE_BUTTON);
    EXPECT(player->zoomed == 1, "weapon %d has no sight", weapon);
    EXPECT(shown_slope() < open && open / shown_slope() < 1.5, "weapon %d, %s, %d degrees: the first frame jumps %g times nearer",
           weapon, shape->name, fov, open / shown_slope());
    run(2 * SECOND);
    EXPECT(near_to(open / shown_slope() / full_power(), 1.0, 2e-3), "weapon %d, %s, %d degrees: the sight is %g times and not %g",
           weapon, shape->name, fov, open / shown_slope(), full_power());
    EXPECT(near_to(camera->aspect, aspect, 1e-4), "weapon %d, %s: the sight turns %g wide into %g", weapon, shape->name,
           aspect, camera->aspect);
    tick(MODE_BUTTON);
    EXPECT(player->zoomed == 0, "weapon %d keeps its sight", weapon);
    run(2 * SECOND);
    EXPECT(player->smoothedZoom == 0.0f && near_to(shown_slope(), open, 1e-5), "weapon %d, %s, %d degrees: the view stays at %g",
           weapon, shape->name, fov, shown_slope() / open);
}

/** The lens of the game, in every shape of picture. */
static void lens(void) {
    for (int w = 0; w < SCOPED; ++w)
        for (int s = 0; s < SHAPES; ++s) check_power(scoped[w], &shapes[s], 0);
    view_target_width = 640, view_target_height = 480;
    raise_weapon(PLASMA, SECOND);
    tick(MODE_BUTTON);
    run(2 * SECOND);
    const double want = atan(half_slope(AUTHORED + SIGHT * (NARROWEST - AUTHORED))) * 2.0 / DEGREE;
    EXPECT(near_to(camera->fovY, want, 0.01), "a full sight is a lens of %g degrees and not %g", camera->fovY, want);
}

/** A field of view a player chose changes the view at rest and never the power of a sight. */
static void wide_choice(void) {
    static const int degrees[] = {60, 76, 90, 110};
    for (int w = 0; w < SCOPED; ++w)
        for (int s = 0; s < SHAPES; ++s)
            for (size_t f = 0; f < sizeof degrees / sizeof *degrees; ++f) check_power(scoped[w], &shapes[s], degrees[f]);
}

/** A camera set up for a stage has a lens of its own, which the choice of the player leaves alone. */
static void stage(void) {
    float seen[2];
    static const int degrees[2] = {0, 110};
    for (int i = 0; i < 2; ++i) {
        view_world(1, (ViewSurface){320, 240}, GAME_AUTHORED_STEP);
        EXPECT(Camera_SetPlayerFov(0, degrees[i]) == 0, "no field of view of %d", degrees[i]);
        camera->bobSuppressed = 1;
        camera->zoomBlend = 1.0f;
        camera->zoomFov = 58.0f;
        Camera_UpdateViewProjectionAndEffects(camera);
        seen[i] = camera->fovY;
    }
    EXPECT(seen[0] == seen[1], "a stage is framed at %g and %g degrees", seen[0], seen[1]);
}

/** A sixth of a second moves a sight as far at any tick rate, up and down. */
static void pace(void) {
    static const int rates[] = {30, 60, 120, 144, 240};
    for (int w = 0; w < SCOPED; ++w) {
        for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r) {
            const int ticks = rates[r] / 6;
            raise_weapon(scoped[w], rates[r]);
            tick(MODE_BUTTON);
            run(ticks - 1);
            const double up = SIGHT * (1.0 - pow(1.0 - SHARE, 5));
            EXPECT(near_to(player->smoothedZoom, up, 1e-3), "%d ticks a second raise a sight to %g and not %g", rates[r],
                   player->smoothedZoom, up);
            EXPECT(camera->zoomBlend == player->smoothedZoom, "the camera shows a blend of %g and not %g", camera->zoomBlend,
                   player->smoothedZoom);
            tick(MODE_BUTTON);
            run(ticks - 1);
            const double down = up * pow(1.0 - SHARE, 5);
            EXPECT(near_to(player->smoothedZoom, down, 1e-3), "%d ticks a second lower a sight to %g and not %g", rates[r],
                   player->smoothedZoom, down);
        }
    }
}

static void raise_sight(int weapon) {
    raise_weapon(weapon, SECOND);
    run(1);
    tick(MODE_BUTTON);
    run(SECOND);
    EXPECT(player->zoomed == 1 && player->smoothedZoom > 0.69f, "weapon %d has no full sight", weapon);
}

/** The sight of a fighter that falls comes down with it. */
static void death(void) {
    for (int w = 0; w < SCOPED; ++w) {
        raise_weapon(scoped[w], SECOND);
        run(1);
        const float open = camera->fovY;
        raise_sight(scoped[w]);
        player->health = 0;
        tick(0);
        EXPECT(player->zoomed == 0, "a dead player looks through a sight");
        run(SECOND);
        EXPECT(player->smoothedZoom == 0.0f && camera->zoomBlend == 0.0f && camera->fovY == open,
               "a dead player sees %g degrees and not %g", camera->fovY, open);
    }
}

/** A weapon put away and one that ran dry take the sight down. */
static void switched(void) {
    for (int w = 0; w < SCOPED; ++w) {
        raise_sight(scoped[w]);
        player->requestedWeapon = RIFLE;
        tick(0);
        EXPECT(player->zoomed == 0, "a weapon put away keeps its sight");
        run(SECOND);
        EXPECT(player->zoomed == 0 && camera->zoomBlend == 0.0f, "the next weapon starts at a blend of %g", camera->zoomBlend);

        raise_sight(scoped[w]);
        player->ammo[1] = 0;
        tick(0);
        EXPECT(player->zoomed == 0, "a dry weapon keeps its sight");
        run(SECOND);
        EXPECT(camera->zoomBlend == 0.0f, "a dry weapon leaves a blend of %g", camera->zoomBlend);
    }
}

typedef struct Turn {
    double yaw, pitch;
} Turn;

/** One tick of the input of a player at a blend of the sight, and what it turned. */
static Turn turn_tick(float blend, IN_Stick aim, NativeMouseLook mouse) {
    ViewTuning tuning = {1.0f, 0.1f, 0.1f, 1.0f, -1.0f, 1.2f};
    const double yaw = player->actor.yaw, pitch = player->pitch;
    player->smoothedZoom = blend;
    IN_ModernInputSample(0, (IN_Stick){0}, aim, mouse);
    ContPad_BuildControllerState(player->tuning, player);
    view_pass_look(0);
    Player_UpdateViewAngles(player, &player->actor, &tuning, g_frameElapsedTime);
    IN_LookFrameBuilt();
    return (Turn){player->actor.yaw - yaw, player->pitch - pitch};
}

static void stand(void) {
    raise_weapon(PLASMA, 60);
    IN_LookClear(0);
    (void)turn_tick(0.0f, (IN_Stick){0}, (NativeMouseLook){0});
}

/** A mouse and a stick turn the view through a sight as much slower as the stick of the cartridge. */
static void look(void) {
    const double slowed = 1.0 - SIGHT * 0.99;
    static const struct {
        const char *name;
        IN_Stick aim;
        NativeMouseLook mouse;
    } devices[] = {{"mouse", {0}, {80.0, 40.0}}, {"stick", {30.0f, 15.0f}, {0}}};
    for (size_t d = 0; d < sizeof devices / sizeof *devices; ++d) {
        stand();
        const Turn open = turn_tick(0.0f, devices[d].aim, devices[d].mouse);
        stand();
        const Turn sighted = turn_tick((float)SIGHT, devices[d].aim, devices[d].mouse);
        EXPECT(open.yaw != 0.0 && open.pitch != 0.0, "a %s turns nothing", devices[d].name);
        EXPECT(near_to(sighted.yaw / open.yaw, slowed, 1e-3) && near_to(sighted.pitch / open.pitch, slowed, 1e-3),
               "a %s turns %g and %g as fast through a sight and not %g", devices[d].name, sighted.yaw / open.yaw,
               sighted.pitch / open.pitch, slowed);
    }
}

/** The pictures before a tick turn as far as the tick then does, or the view would spring back through a sight. */
static void late(void) {
    const NativeMouseLook counts = {80.0, 40.0};
    Turn turned[2];
    for (int i = 0; i < 2; ++i) {
        const float blend = i ? (float)SIGHT : 0.0f;
        stand();
        (void)turn_tick(blend, (IN_Stick){0}, (NativeMouseLook){0});
        IN_LookWaiting(0, counts);
        const NativeMouseLook shown = IN_LookLateOffset(0);
        turned[i] = turn_tick(blend, (IN_Stick){0}, counts);
        EXPECT(near_to(shown.x, turned[i].yaw, 1e-5) && near_to(shown.y, turned[i].pitch, 1e-5),
               "at a blend of %g the pictures turn %g, %g and the tick %g, %g", blend, shown.x, shown.y, turned[i].yaw, turned[i].pitch);
    }
    EXPECT(near_to(turned[1].yaw / turned[0].yaw, 1.0 - SIGHT * 0.99, 1e-3), "a sight slows nothing");
}

/** The ring of a sight stands on the middle of its pane, where the shot goes. */
static void crosshair(void) {
    static const s32 rings[] = {700, 740};
    static const float panes[][4] = {{0, 0, 320, 240}, {0, 120, 320, 120}, {160, 0, 160, 240}};
    const float half = 32.0f;
    raise_weapon(PLASMA, SECOND);
    for (size_t r = 0; r < sizeof rings / sizeof *rings; ++r) {
        for (size_t p = 0; p < sizeof panes / sizeof *panes; ++p) {
            CVector3 aside = {500.0f, 300.0f, -900.0f};
            camera->viewLeft = panes[p][0], camera->viewTop = panes[p][1];
            camera->viewWidth = panes[p][2], camera->viewHeight = panes[p][3];
            sprite = (Sprite){0};
            Playerai_DrawProjectedAimIcon(camera, &aside, rings[r], 0.0f, half, 1.0f);
            EXPECT(sprite.icon == rings[r] &&
                       near_to(sprite.x + (half - 1.0f) * Hud_TextAspectScale(), panes[p][0] + panes[p][2] / 2.0f, 1e-3) &&
                       near_to(sprite.y + half - 1.0f, panes[p][1] + panes[p][3] / 2.0f, 1e-3),
                   "ring %d of pane %zu stands at %g, %g", rings[r], p, sprite.x, sprite.y);
        }
    }
}

static const struct {
    const char *name;
    void (*run)(void);
} parts[] = {{"lens", lens},   {"wide_choice", wide_choice}, {"stage", stage}, {"pace", pace},          {"death", death},
             {"switch", switched}, {"look", look},           {"late", late},   {"crosshair", crosshair}};

int main(int argc, char **argv) {
    view_boot();
    bool known = false;
    for (size_t i = 0; argc == 2 && i < sizeof parts / sizeof *parts; ++i) {
        if (strcmp(argv[1], parts[i].name) == 0) {
            parts[i].run();
            known = true;
        }
    }
    EXPECT(known, "one part is named");
    return view_finish("weapon zoom");
}
