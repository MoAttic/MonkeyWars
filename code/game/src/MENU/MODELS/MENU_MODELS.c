/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The turning models of the Create Match pages and of the trial reward, the fighters of the mission tree, the
 * fighter, weapon and level plans of the mod pack showcase and the live view of the arena.
 *
 * The cartridge draws both through the one full screen camera of the menu, so a model stands where its table puts it on the
 * 284 by 222 grid. The fit lays the camera's 4:3 picture over the square cells of the console page, so the models keep their
 * shape and land in front of the page at any window shape.
 */
#include "MENU/MENU_MODELS.H"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/WORLD.H"
#include "CINEMA/CINEMA.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "MENU/PAUSELOADOUT.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/ARENA_ROTATION.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/PACK_ARMS.H"
#include "COMMON/FIXED_STEP.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "RENDER/GEOMETRY_PART_LOOK.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "SCENE/LEVEL_LIGHT.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "assets/pack_additive.h"
#include "assets/pack_arsenal.h"
#include "assets/pack_cast.h"
#include "assets/pack_plan.h"
#include "motech/status.h"
#include "motech/viewport.h"
#include "ui/preview_bay.h"
#include "qcommon/com_format.h"
#include "qcommon/com_threads.h"
#include "renderer/r_model.h"
#include "sys/sys_jobs.h"
#include "ui/screens/bay_view.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/honors_screens.h"
#include "ui/screens/match_heads.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/pack_screen.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trial_drawer.h"
#include "ui/screens/trials_screens.h"
#include "ui/menu_transition.h"
#include "ui/ui_assets.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

extern R_ModelState g_selectPreviewState;
extern PreviewBay g_selectPreviewBay;
extern s32 g_hudReferenceViewportWidth;
extern u32 g_gameLoopFrameCount;

extern s32 Frontend_InitModelPreviewTransform(StateFrontendInitModelPreviewTransform *preview, s32 modelId, CVector3 scale,
                                              CVector3 position);
extern void Frontend_SetPreviewRotation(MenuModelItem *item, CVector3 rotation);
extern void Frontend_SetPreviewRotationSpeed(MenuModelItem *item, CVector3 speed);
extern void Preview_DrawMenuModelItem(MenuModelItem *item);
extern void Preview_DrawMenuAttackItem(MenuModelItem *item);
extern void Preview_DrawMenuPackModel(MenuModelItem *item, uint32_t packKey, int32_t face);
extern bool Preview_MenuModelBound(const MenuModelItem *item, MwuiRect *out);
extern bool Preview_MenuModelSize(const MenuModelItem *item, f32 *width, f32 *height, f32 *middle);
extern void Pools_ResetActorPools(void *, s32);
extern void Player_InitializePlayerPool(void *, s32, s32);
extern s32 Track_RequestTrackByKey(s32);
extern void Scene_SetSelection(void *, s32, s32);
extern void Cinema_ReleaseSequenceContext(void);
extern s32 Cache_GetResourceActivityState(void);
extern void Cache_SetResourceActivityState(unsigned int);
extern void Menu_ReleaseOptionsScene(void);
extern s32 Cinema_IsSequenceActive(void);
extern void Menu_SetOptionsSceneSelection(int key);

/** The degrees a model turns in a built frame. */
static constexpr f32 MODEL_TURN = 5.0f;

/** Placement of the loadout items, by corner. */
static constexpr f32 ITEM_SCALE = 0.0035f;
static constexpr f32 ITEM_DEPTH = -100.0f;
static const f32 k_item_y[SELECT_CORNERS] = {28.0f, 12.0f, -3.0f, -18.0f};
/** The angle between the items of two seats, so they do not turn as one. */
static constexpr f32 ITEM_SEAT_ANGLE = 45.0f;

/** The model of Blood Lust. Those of the other modes of the cartridge follow it. */
static constexpr s32 HEAD_MODEL = 3750;
static constexpr f32 HEAD_DEPTH = -50.0f;
static constexpr f32 HEAD_SCALE = 0.018f;
static constexpr f32 HEAD_Y = 13.0f;
/** The camera lens of the arena view, in degrees. */
static constexpr float ARENA_LENS = 45.0f;
/** The camera track an empty view waits on, and the track of arena 0. */
static constexpr s32 TRACK_IDLE = 637;
static constexpr s32 TRACK_FIRST_ARENA = 601;
/** The built frames the cursor rests on an arena before the view loads it, and those before a worker reads its light ahead, so a
 * flick over the arenas reads nothing. */
static constexpr int ARENA_REST_FRAMES = 20;
static constexpr int ARENA_AHEAD_FRAMES = 6;

/** The turning pack weapon of each seat of the loadout page and the one of a trial reward. The longest side of a model fills
 * this much of the row of a seat, in the units of the item table, at a scale of 1. */
static constexpr f32 ARMS_SIDE = 13.0f;
/** A cartridge item whose longest side at ITEM_SCALE is under this is made in another unit than the guns, which keep that scale. It is an
 * attack of a body. */
static constexpr f32 ITEM_LEAST = ARMS_SIDE / 4.0f;
/** The box an attack of a body is fitted into: as tall as the side of a pack weapon and twice as wide, which the room between the
 * consoles holds. A long thin one takes the width and a compact one stops at the height of its row. */
static constexpr f32 ATTACK_WIDE = 2.0f * ARMS_SIDE;
static constexpr f32 ATTACK_TALL = ARMS_SIDE;
static constexpr f32 ARMS_ROW = 15.0f;
static constexpr f32 ARMS_REWARD_SIDE = 60.0f;
static struct ArmsItem {
    MenuModelItem item;
    s32 weapon; /* 0 before the first one is placed */
} s_arms[SELECT_CORNERS], s_reward_arms, s_pack_arms;

/** The longest side of a weapon in the bay of the showcase, and the degrees its fighter turns in an engine tick. */
static constexpr f32 ARMS_PACK_SIDE = 19.0f;
static constexpr f32 PACK_TURN = 2.0f;

static MenuModelItem s_heads[MATCH_MODELS];

/**
 * The turning model of a trial reward, as Achieve_ConfigureResultModelPreview places it: the talismans are large, two of
 * them stand lower, and every other item is small. It fades in by REWARD_FADE_STEP a built frame and then holds.
 */
static constexpr f32 REWARD_LARGE_SCALE = 0.3f;
static constexpr f32 REWARD_SMALL_SCALE = 0.009f;
static constexpr f32 REWARD_TURN = 3.0f;
static constexpr f32 REWARD_Y = -5.0f;
static constexpr f32 REWARD_LOW_Y = -30.0f;
static constexpr f32 REWARD_DEPTH = -100.0f;
static constexpr f32 REWARD_FADE_FIRST = 10.0f;
static constexpr f32 REWARD_FADE_STEP = 2.0f;
static constexpr f32 REWARD_FADE_LAST = 150.0f;
static MenuModelItem s_reward;
static unsigned s_reward_serial; /* the trial result the model was placed for */
static f32 s_reward_fade;
static bool s_view_open;
static bool s_view_trial;     /* the open view is the one of the mission tree or of its notice, not of the match setup */
static bool s_view_fresh;     /* the open view was not stepped yet */
static bool s_view_played;    /* the camera of the arena ran at the step before, so the last built frame is its picture */
static int s_view_level = -1; /* the arena the view was asked for, -1 for none */
static int s_view_rest;
static MoTechViewportBay s_arena_bay; /* the lower bay on the way from an arena asked for to its picture */

/** The plans of the pack arenas last shown. The screens borrow their pixels, so a plan leaves them before its room is used
 * again. */
enum { PLAN_BYTES = PACK_PLAN_SIDE * PACK_PLAN_SIDE * 4, PLANS_KEPT = UI_ASSETS_PLANS };
static struct Plan {
    uint32_t level; /* 0 for a free place */
    uint32_t used;  /* the turn it was last shown */
    uint8_t pixels[PLAN_BYTES];
} s_plans[PLANS_KEPT];
static uint32_t s_plan_turn;
enum { PLAN_KEY_BYTES = 16 };
static uint32_t s_plan_level; /* the pack arena the cursor rests on, 0 for none */
static int s_plan_rest;
/** The plan a worker draws, one at a time. The game thread touches the rest only while the fence is done. */
static struct Drawing {
    uint32_t level; /* 0 while none is drawn */
    const char *name, *directory;
    uint8_t pixels[PLAN_BYTES];
    int status;
    char why[256];
    Sys_JobFence fence;
} s_drawing;

/** The fighters of the mission tree, the first of them that of CAREER STATS too, and which of them the loaded world has given a model. */
typedef struct StandIn {
    ModelPreview model;
    bool loaded;
    int number; /* whose bust it is, once it is loaded */
} StandIn;
static StandIn s_fighters[TRIALS_FIGHTERS];
/** The player who paused the running match, nullptr while none has, and that player's fighter. */
static const Shared_PlayerSettingsRecord *s_paused;
static StandIn s_paused_fighter;
/** The levels of the cartridge, which alone have a camera track. */
static constexpr s32 CARTRIDGE_LEVELS = 36;
/** The camera of the paused match while the pages over it fly it through the level, nullptr while it stands where the match left
 * it, and what the flight writes over: no player steps in a pause to put it back. */
static struct Flight {
    GameplayCamera *camera;
    f32 yaw, pitch, x, y, z, far_plane;
    void *floor;
} s_flight;

void Menu_PlaceModel(MenuModelItem *item, s32 model, f32 scale, CVector3 position, f32 angle, f32 turn) {
    memset(item, 0, sizeof *item);
    (void)Frontend_InitModelPreviewTransform((StateFrontendInitModelPreviewTransform *)item, model,
                                             (CVector3){scale, scale, scale}, position);
    Frontend_SetPreviewRotation(item, (CVector3){0.0f, angle, 0.0f});
    Frontend_SetPreviewRotationSpeed(item, (CVector3){0.0f, turn, 0.0f});
}

/** Places a model that turns as those of the match setup do. */
static void place(MenuModelItem *item, s32 model, f32 scale, CVector3 position, f32 angle) {
    Menu_PlaceModel(item, model, scale, position, angle, MODEL_TURN);
}

void Menu_PlaceLoadoutItem(MenuModelItem *item, s32 player) {
    if (item == nullptr || player < 0 || player >= UI_SELECT_PLAYERS) {
        return;
    }
    const s32 corner = player % SELECT_CORNERS;
    place(item, 0, ITEM_SCALE, (CVector3){0.0f, k_item_y[corner], ITEM_DEPTH}, ITEM_SEAT_ANGLE * (f32)corner);
}

void Menu_DrawModelIn(MenuModelItem *item, MwuiRect page, float w, float h, MenuModelLook look, bool solid, bool slides) {
    if (!(page.x1 > page.x0) || !(page.y1 > page.y0)) {
        return; /* the target is so small that the page holds no pixel */
    }
    const int status = PreviewBay_OpenPage((MoTechViewportSize){(uint32_t)w, (uint32_t)h}, page, &g_selectPreviewBay);
    if (status != MOTECH_OK) {
        G_Fatal("a model has no page to stand before: %s", motech_status_name(status));
    }
    g_selectPreviewState = (R_ModelState){.preview = true, .overlay = true, .solid = solid, .slides = slides, .owner = 1};
    if (look.pack_key != 0) {
        Preview_DrawMenuPackModel(item, look.pack_key, look.face);
    } else if (look.attack) {
        Preview_DrawMenuAttackItem(item);
    } else {
        Preview_DrawMenuModelItem(item);
    }
    g_selectPreviewState = (R_ModelState){0};
}

/**
 * Draws the model of a mode on a page of the match setup.
 * @param model The model, -1 for a mode with none, whose page has the faint head.
 * @param place Finds the picture of the menu camera that stands it on the page.
 * @return True when it is drawn.
 */
static bool draw_head(int model, int (*place_of)(float, float, MwuiRect *)) {
    uint32_t target_w = 0, target_h = 0;
    MwuiRect picture;

    Hud_TargetSize(&target_w, &target_h);
    const bool known = model >= 0 && model < MATCH_MODELS;
    if (!known || place_of((float)target_w, (float)target_h, &picture) != MOTECH_OK) { /* a target with no pixels shows none */
        return false;
    }
    Menu_DrawModelIn(&s_heads[model], picture, (float)target_w, (float)target_h, (MenuModelLook){0}, false, false);
    return true;
}

/** Draws the model of the mode page and tells the page the room it turns in, which a press accepts the mode on. */
static void draw_mode(void) {
    const int model = Match_StateGet()->mode.model;
    UI_ModelBound bound = {.id = MATCH_ROW_MODE};
    const bool drawn = draw_head(model, UI_MatchHeadPicture);
    const bool stands = drawn && Preview_MenuModelBound(&s_heads[model], &bound.box);
    UI_SceneModelBound(UI_LAYER_MENU, stands ? &bound : nullptr);
}

/** Draws the model of the mode in the lower window of the map page while RANDOM or GAUNTLET is chosen, as far as it has faded in. */
static void draw_emblem(void) {
    const float share = UI_MatchEmblemShare();
    if (!(share > 0.0f)) {
        return;
    }
    const f32 opaque = g_menuModelFillColor[3];
    if (share < 1.0f) {
        g_menuModelFillEnabled = GEOMETRY_FILL_FADE;
        g_menuModelFillColor[3] = share * 255.0f;
    }
    draw_head(Match_StateGet()->mode.model, UI_MatchEmblemPicture);
    g_menuModelFillEnabled = GEOMETRY_FILL_OFF;
    g_menuModelFillColor[3] = opaque;
}

/**
 * Draws the turning model of a pack weapon by its menu preview, placed afresh for a weapon that was not shown before.
 * @param shown The item, which keeps the weapon it was placed for.
 * @param weapon The weapon number.
 * @param side The length of its longest side at a scale of 1.
 * @param row The height that one y offset moves it by.
 * @param position Where its middle stands before the menu camera.
 * @param angle The angle it starts from beside its own, in degrees.
 * @param picture The box of the page.
 * @param target_w The width of the target.
 * @param target_h The height of the target.
 */
static void draw_arms(struct ArmsItem *shown, s32 weapon, f32 side, f32 row, CVector3 position, f32 angle, MwuiRect picture,
                      float target_w, float target_h) {
    float size = 0.0f;
    const uint32_t key = PackArms_MenuModel(weapon, &size);
    if (key == 0) {
        return; /* it does not load and is hidden */
    }
    if (shown->weapon != weapon) {
        const Pack_MenuPreview *preview = &Pack_ArsenalByNumber(weapon)->spec.preview;
        position.y += preview->y_offset * row;
        place(&shown->item, 0, side / size * preview->scale, position, 0.0f);
        Frontend_SetPreviewRotation(&shown->item, (CVector3){preview->pitch, preview->yaw + angle, 0.0f});
        /* A model turns once an authored frame, at any tick rate. */
        Frontend_SetPreviewRotationSpeed(&shown->item, (CVector3){0.0f, preview->spin_speed * (f32)GAME_AUTHORED_SECONDS, 0.0f});
        shown->weapon = weapon;
    }
    Menu_DrawModelIn(&shown->item, picture, target_w, target_h, (MenuModelLook){.pack_key = key}, true, false);
}

/**
 * Tells whether a reward that stands at the usual height is drawn large.
 * @param model The model of the reward.
 * @return True for one of the large models.
 */
static bool reward_is_large(s32 model) {
    switch (model) {
    case 5001:
    case 5002:
    case 5016:
    case 5023:
    case 5024:
    case 5053:
    case 5057:
        return true;
    default:
        return false;
    }
}

/**
 * Stands the reward of the cartridge on its page, once for each trial.
 * @param outcome The finished trial.
 */
static void place_reward(const TrialOutcome *outcome) {
    if (s_reward_serial == outcome->serial) {
        return;
    }
    const s32 model = outcome->reward;
    const bool low = model == 5008 || model == 5010;
    const bool large = low || reward_is_large(model);
    const f32 scale = large ? REWARD_LARGE_SCALE : REWARD_SMALL_SCALE;
    place(&s_reward, model, scale,
          (CVector3){0.0f, low ? REWARD_LOW_Y : REWARD_Y, REWARD_DEPTH}, 0.0f);
    Frontend_SetPreviewRotationSpeed(&s_reward, (CVector3){0.0f, REWARD_TURN, 0.0f});
    s_reward_serial = outcome->serial;
    s_reward_fade = REWARD_FADE_FIRST;
}

/** Draws the model of the reward the finished trial gave, in the middle of its results page. */
static void draw_reward(void) {
    const TrialOutcome *outcome = Achieve_TrialOutcome();
    uint32_t target_w = 0, target_h = 0;
    MwuiRect picture;

    if (outcome->reward < 0 && outcome->pack_weapon == 0) {
        return;
    }
    Hud_TargetSize(&target_w, &target_h);
    if (UI_ResultsModelPicture((float)target_w, (float)target_h, &picture) != MOTECH_OK) {
        return; /* a target with no pixels shows no model */
    }
    if (outcome->pack_weapon != 0) {
        draw_arms(&s_reward_arms, outcome->pack_weapon, ARMS_REWARD_SIDE, ARMS_REWARD_SIDE, (CVector3){0.0f, REWARD_Y, REWARD_DEPTH},
                  0.0f, picture, (float)target_w, (float)target_h);
        return;
    }
    place_reward(outcome);
    const f32 opaque = g_menuModelFillColor[3];
    g_menuModelFillEnabled = GEOMETRY_FILL_FADE;
    g_menuModelFillColor[3] = s_reward_fade;
    Menu_DrawModelIn(&s_reward, picture, (float)target_w, (float)target_h, (MenuModelLook){0}, false, false);
    g_menuModelFillEnabled = GEOMETRY_FILL_OFF;
    g_menuModelFillColor[3] = opaque;
    s_reward_fade = s_reward_fade + REWARD_FADE_STEP < REWARD_FADE_LAST ? s_reward_fade + REWARD_FADE_STEP : REWARD_FADE_LAST;
}

/** Draws the turning weapon the showcase of a mod pack stands on. */
static void draw_pack_weapon(void) {
    PackScreenShown shown;
    uint32_t target_w = 0, target_h = 0;
    MwuiRect picture;

    if (!PackScreen_Shown(&shown) || shown.part != PACK_PART_WEAPONS || shown.number < 0) {
        return;
    }
    Hud_TargetSize(&target_w, &target_h);
    if (PackScreen_WeaponPicture((float)target_w, (float)target_h, &picture) != MOTECH_OK) {
        return; /* a target with no pixels shows no weapon */
    }
    draw_arms(&s_pack_arms, shown.number, ARMS_PACK_SIDE, ARMS_PACK_SIDE, (CVector3){0.0f, 0.0f, ITEM_DEPTH}, 0.0f, picture,
              (float)target_w, (float)target_h);
}

/**
 * Frames the model of the cartridge that an item names now. The guns stand at ITEM_SCALE, so each keeps its size beside the others.
 * The attacks of a body are made in a far larger unit and would be a speck there, so a model too small to read is measured and
 * fitted to the box of an attack, with its middle on the row of its seat. The width and the height are fitted each for itself, or
 * a thin tail would leave the body of a long one small.
 * @param item The item of a seat.
 * @param corner The corner of the seat.
 * @return True for an attack of a body.
 */
static bool frame_item(MenuModelItem *item, s32 corner) {
    f32 width = 0.0f, height = 0.0f, middle = 0.0f;

    item->scale = (CVector3){ITEM_SCALE, ITEM_SCALE, ITEM_SCALE};
    item->position = (CVector3){0.0f, k_item_y[corner], ITEM_DEPTH};
    if (!Preview_MenuModelSize(item, &width, &height, &middle)) {
        return false;
    }
    const f32 longest = fmaxf(width, height);
    if (!(longest > 0.0f) || longest >= ITEM_LEAST) {
        return false;
    }
    const f32 fit = fminf(ATTACK_WIDE / width, ATTACK_TALL / height);
    item->scale = (CVector3){ITEM_SCALE * fit, ITEM_SCALE * fit, ITEM_SCALE * fit};
    item->position.y -= middle * fit;
    return true;
}

/** Draws the one item of the loadout page: the one under the cursor of the player whose turn it is, or that player's fixed kit. */
static void draw_loadout_items(void) {
    uint32_t target_w = 0, target_h = 0;
    MwuiRect picture;

    Hud_TargetSize(&target_w, &target_h);
    if (UI_SelectItemPicture((float)target_w, (float)target_h, &picture) != MOTECH_OK) {
        return; /* a target with no pixels shows no item */
    }
    for (s32 i = 0; g_equipmentAndResultsScreen != nullptr && i < SELECT_CORNERS; i++) {
        const s32 player = Equip_CornerPlayer(g_equipmentAndResultsScreen, i);
        const EquipmentPanel *panel = &g_equipmentAndResultsScreen->panels[player];
        const bool turn = player == Equip_TurnPlayer(g_equipmentAndResultsScreen);
        const bool item = panel->mode == EQUIP_MODE_FIXED || panel->selection < UI_SELECT_EQUIP_COLUMNS;
        if (turn && item) {
            const s32 weapon = Equip_PackWeaponShown(player);
            if (weapon >= 0) {
                draw_arms(&s_arms[i], weapon, ARMS_SIDE, ARMS_ROW, (CVector3){0.0f, k_item_y[i], ITEM_DEPTH},
                          ITEM_SEAT_ANGLE * (f32)i, picture, (float)target_w, (float)target_h);
                continue;
            }
            MenuModelItem *badge = (MenuModelItem *)(void *)g_equipmentAndResultsScreen->badges[player];
            const bool attack = frame_item(badge, i);
            Menu_DrawModelIn(badge, picture, (float)target_w, (float)target_h, (MenuModelLook){.attack = attack}, true, false);
        }
    }
}

/** Draws the model of every item of a run in its square of the page of the items. */
static void draw_bag_items(void) {
    /* A model of each kind of item, its size, and the grid cells it stands below the middle of its square: a pickup has its origin
     * at its foot, a head in its middle. The count of the square stays free under it. The three lifelines have no model of their
     * own, so they borrow one, and the ultra health has none that shows, so it wears the large medical pack. */
    static const struct {
        s32 model;
        f32 scale, drop;
    } looks[UI_SELECT_BAG_ITEMS] = {{HEAD_MODEL + 1, 0.022f, -2.0f}, {3033, 0.028f, 12.0f}, {HEAD_MODEL, 0.022f, -2.0f},
                                    {3014, 0.028f, 8.7f},            {3012, 0.028f, 10.8f}, {3016, 0.028f, 8.7f},
                                    {1723, 0.049f, 8.8f}};
    /* The grid cells of a unit of the camera at the depth of the items, and the cell its middle looks at. The camera has its x on
     * the left. */
    constexpr f32 CELLS = 2.695f, MIDDLE_X = 142.0f, MIDDLE_Y = 109.0f;
    static MenuModelItem items[UI_SELECT_BAG_ITEMS];
    static bool placed;
    uint32_t target_w = 0, target_h = 0;
    MwuiRect picture;

    Hud_TargetSize(&target_w, &target_h);
    if (UI_SelectItemPicture((float)target_w, (float)target_h, &picture) != MOTECH_OK) {
        return; /* a target with no pixels shows no item */
    }
    for (int i = 0; i < UI_SELECT_BAG_ITEMS; i++) {
        const MwuiCells at = UI_SelectBagCells(i);
        const f32 x = at.x + 0.5f * at.w, y = at.y + 0.5f * at.h + looks[i].drop;
        const CVector3 stand = {(MIDDLE_X - x) / CELLS, (MIDDLE_Y - y) / CELLS, ITEM_DEPTH};
        if (!placed) {
            place(&items[i], looks[i].model, looks[i].scale, stand, ITEM_SEAT_ANGLE * (f32)i);
        }
        if (UI_SelectStateGet()->bag.item[i].held > 0) {
            Menu_DrawModelIn(&items[i], picture, (float)target_w, (float)target_h, (MenuModelLook){0}, false, false);
        }
    }
    placed = true;
}

/**
 * Tells whether a screen is a page of the match setup.
 * @param owner The screen.
 * @return True for the mode page, the map page and the match options.
 */
static bool setup_page(int owner) {
    return owner == MATCH_SCREEN_MODE || owner == MATCH_SCREEN_MAPS || owner == MATCH_SCREEN_OPTIONS;
}

/**
 * Tells whether the match start notice of a trial is up. The one of a match set up by hand stands over a setup page.
 * @return True while it is.
 */
static bool trial_notice(void) {
    return UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_START && g_gameSettings.controllerMode != 0;
}

void Menu_DrawModels(void) {
    const int top = UI_ScreenTop(UI_LAYER_MENU);

    if (top == UI_SELECT_OWNER_EQUIPMENT) {
        draw_loadout_items();
        return;
    }
    if (top == UI_SELECT_OWNER_BAG) {
        draw_bag_items();
        return;
    }
    if (top == RESULTS_OWNER_PREVIEW) {
        draw_reward();
        return;
    }
    if (top == PACK_SCREEN_OWNER) {
        draw_pack_weapon();
        return;
    }
    if (!s_view_open || s_view_trial) {
        return;
    }
    if (top == MATCH_SCREEN_OPTIONS) {
        (void)draw_head(Match_StateGet()->options.model, UI_MatchBayHeadPicture);
    } else if (top == MATCH_SCREEN_MODE) {
        draw_mode();
    } else if (top == MATCH_SCREEN_MAPS) {
        draw_emblem();
    }
}

/** The target and the square the arena view was last placed on. */
static uint32_t s_placed_w, s_placed_h;
static int s_placed_square;

/** Tells whether a page is the mission tree or the map of a run. */
static bool map_page(int top) {
    return top == TRIALS_OWNER_CATALOG || top == TRIALS_OWNER_OPTIONS;
}

/** Names the square the arena shows in: its window in the drawer over a Trials map (trial_drawer_page.h), the lower bay beside the rack of the
 * options and the notice over one, and of the options over a match, or the bay of the match setup, which has no rack. The options and the
 * notice over a map of two have a fighter in that bay, so the arena stays behind their glass where the drawer was. */
static int arena_square(void) {
    const bool keeps_drawer = Menu_TrialPair() || map_page(UI_ScreenTop(UI_LAYER_MENU));
    if (s_view_trial && keeps_drawer) {
        return g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH ? TRIALS_ID_VIEW_PREVIEW : TRIALS_ID_VIEW_DRAWER;
    }
    return s_view_trial || s_flight.camera != nullptr ? TRIALS_ID_VIEW_LOWER : MATCH_VIEW_ARENA;
}

/** Tells whether the arena has to wait for the drawer over a Trials map, which shows it only while it stands. */
static bool behind_drawer(void) {
    return s_view_trial && map_page(UI_ScreenTop(UI_LAYER_MENU)) && !TrialDrawer_Stands();
}

/** Puts the arena view over its square. The camera takes its box on the reference screen the target stretches. */
static void place_view(void) {
    uint32_t target_w = 0, target_h = 0;

    Hud_TargetSize(&target_w, &target_h);
    s_placed_w = target_w;
    s_placed_h = target_h;
    s_placed_square = arena_square();
    if (target_w == 0 || target_h == 0) {
        return; /* a minimized window has no bay */
    }
    MwuiRect bay;
    const bool narrow = ConsoleFrame_Get()->narrow || s_view_trial;
    const int status = UI_ArenaViewportRect(s_placed_square, narrow, (float)target_w, (float)target_h, &bay);
    if (status != MOTECH_OK) {
        G_Fatal("the arena view has no bay in a %ux%u target: %s", (unsigned)target_w, (unsigned)target_h, motech_status_name(status));
    }
    const BayScale to = BayView_Scale((float)target_w, (float)target_h, g_hudReferenceViewportWidth, g_hudReferenceViewportHeight);
    const BayUnits units = BayView_Cover(bay, to);
    Cinema_SetViewport(units.width, units.height, units.left, units.top);
}

/** Follows a window that got another size and a page with the arena in another square: the arena view goes over its square, and in a new
 * window the map page spreads its arenas over the glass. */
static void follow_window(void) {
    static uint32_t last_w, last_h;
    uint32_t target_w = 0, target_h = 0;

    Hud_TargetSize(&target_w, &target_h);
    const bool other = target_w != last_w || target_h != last_h;
    const bool resized = last_w != 0 && other;
    last_w = target_w;
    last_h = target_h;
    const bool shown = s_view_open || s_flight.camera != nullptr;
    const bool moved = target_w != s_placed_w || target_h != s_placed_h || arena_square() != s_placed_square;
    if (shown && moved) {
        place_view();
    }
    if (resized && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_MAPS) {
        const int status = UI_ScreenRefresh(MATCH_SCREEN_MAPS);
        if (status != MOTECH_OK) {
            G_Fatal("the map page does not build again: %s", motech_status_name(status));
        }
    }
}

void Menu_StepTrialDrawer(double seconds) {
    static bool s_behind;
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    uint32_t target_w = 0, target_h = 0;

    Hud_TargetSize(&target_w, &target_h);
    const bool sized = target_w > 0 && target_h > 0; /* a minimized window has no page */
    if (map_page(top) && sized && UI_SceneSettled(UI_LAYER_MENU)) {
        static const MwuiWiden every = {0};
        const TrialDrawerStep step = TrialDrawer_Step(seconds, mwui_square_columns((float)target_w, (float)target_h, &every));
        if (step.leaves) {
            UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_SLIDE);
        }
        if (step.lands) {
            UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_LAND);
        }
        const int status = step.moved ? UI_ScreenRefresh(top) : MOTECH_OK;
        if (status != MOTECH_OK) {
            /* invariant: the map is the open page on top here, and the same trials built it when it opened */
            G_Fatal("the map does not build again: %s", motech_status_name(status));
        }
    }
    const bool behind = behind_drawer();
    if (s_view_open && behind != s_behind) {
        s_behind = behind;
        UI_SceneArenaWaits(behind || s_arena_bay.phase != MOTECH_BAY_LIVE);
    }
}

/**
 * Steps the bay of the arena. The world holds one arena at a time, so the arena before is let go of first, by a step with none,
 * and the glass of the empty bay stands until the next one has its picture.
 * @param level The arena the view shows, -1 for none.
 * @param ready True once the last built frame is its picture.
 */
static void step_arena_bay(int level, bool ready) {
    const MoTechBayContent wanted = {.id = (uint64_t)(level + 1)};
    const bool stood = s_arena_bay.phase == MOTECH_BAY_LIVE;
    uint64_t released = 0; /* the scene drops it when the next arena is asked for */
    const int status = motech_viewport_bay_step(&s_arena_bay, &wanted, ready, &released);
    if (status != MOTECH_OK) {
        G_Fatal("the bay of arena %d does not step: %s", level, motech_status_name(status));
    }
    const bool stands = s_arena_bay.phase == MOTECH_BAY_LIVE;
    if (level < 0 || stands != stood) {
        UI_SceneArenaWaits(!stands || behind_drawer());
    }
}

/** Opens the scene of the arena view: the heads in place, the camera over the lower bay and one actor pool on the idle track. The one
 * who sees the arena is in play whether or not seat 1 is taken, as a page may show it before anybody has a seat. */
static void open_view(void) {
    for (int i = 0; i < MATCH_MODELS; i++) {
        place(&s_heads[i], HEAD_MODEL + i, HEAD_SCALE, (CVector3){0.0f, HEAD_Y, HEAD_DEPTH}, 0.0f);
    }
    Cinema_SetLoopMode(1);
    Cinema_SetResponse(ARENA_LENS);
    place_view();
    Pools_ResetActorPools(g_gameSession.players, 1);
    Player_InitializePlayerPool(g_gameSession.menu, 1, 1);
    Scene_SetSelection(&g_world, -Track_RequestTrackByKey(TRACK_IDLE) - 1, 0);
    if (Cache_GetResourceActivityState() == 0) { /* an idle cache loads nothing the scene asks for */
        Cache_SetResourceActivityState(1);
    }
    s_view_open = true;
    s_view_fresh = true;
    step_arena_bay(-1, false);
    s_view_level = -1;
    s_view_rest = 0;
    s_plan_level = 0;
}

void Menu_CloseArenaView(void) {
    if (s_view_open) {
        s_view_open = false;
        s_view_trial = false;
        Menu_ShowTreeFighters((BayFighter){}, (BayFighter){});
        Menu_ReleaseOptionsScene();
        s_arena_bay = (MoTechViewportBay){0};
        UI_SceneArenaWaits(false); /* a paused match stands in the same bay */
    }
}

/** Forgets the busts of the mission tree, which the scene of the view before had. */
static void forget_busts(void) {
    for (int i = 0; i < TRIALS_FIGHTERS; i++) {
        s_fighters[i].loaded = false;
    }
}

/**
 * Stands the fighter of a player in a bay. The bust of a character of the cartridge is loaded unless this very one is there, and a
 * pack character is drawn from its look.
 * @param place The preview.
 * @param record The settings of the player.
 * @param bay The seat whose bay it is.
 * @return The fighter, with no model while it is not loaded. The next step asks for it again.
 */
static BayFighter stand_fighter(StandIn *place, const Shared_PlayerSettingsRecord *record, PreviewBaySeat bay) {
    const int number = Fighter_Number(record);
    if (number >= PACK_CHARACTER_FIRST) {
        return (BayFighter){&place->model, number, 0.0f};
    }
    if (!place->loaded || place->number != number) {
        place->loaded = Menu_LoadLoadoutPreview(&place->model, number, (s32)bay) == MOTECH_OK;
        place->number = number;
    }
    return place->loaded ? (BayFighter){&place->model, 0, 0.0f} : (BayFighter){};
}

/**
 * Flies the camera of the paused match along the track of its level in the lower bay, in a loop, as the cartridge does behind the
 * options of a match. A pack arena has no track, so its match stands in the bay.
 */
static void open_flight(void) {
    GameplayCamera *const camera = g_gameSession.players->active.head;
    const bool tracked = g_selectedLevelId >= 0 && g_selectedLevelId < CARTRIDGE_LEVELS;
    const bool grounded = s_flight.camera == nullptr && camera != nullptr;
    if (!tracked || !grounded) {
        return;
    }
    s_flight = (struct Flight){.camera = camera, .yaw = camera->lensFlareInputOne, .pitch = camera->lensFlareInputTwo,
                               .x = camera->floorSampleX, .y = camera->floorSampleY, .z = camera->floorSampleZ,
                               .far_plane = camera->farPlane, .floor = camera->floorPoly};
    Cinema_SetLoopMode(1);
    Cinema_SetResponse(ARENA_LENS);
    place_view();
    (void)Track_RequestTrackByKey(TRACK_FIRST_ARENA + g_selectedLevelId);
    /* The level stands loaded and its match goes on after the pause: the track loads no scene and lets no player go. */
    Shared_MenuContext *const track = g_cinemaSequenceState;
    track->targetD8 = -1;
    track->pendingTrackId = 0;
}

/** Ends the flight and puts the camera back where the match left it, unless the match took its cameras down. */
static void close_flight(void) {
    GameplayCamera *const camera = s_flight.camera;
    if (camera == nullptr) {
        return;
    }
    Cinema_ReleaseSequenceContext();
    ((Shared_MenuContext *)g_cinemaSequenceState)->resourceDC = -1; /* a track asked for and not loaded yet */
    Cinema_ClearResponse();
    Cinema_SetLoopMode(0);
    Cinema_ResetViewport();
    if (camera == g_gameSession.players->active.head) {
        camera->lensFlareInputOne = s_flight.yaw;
        camera->lensFlareInputTwo = s_flight.pitch;
        camera->floorSampleX = s_flight.x;
        camera->floorSampleY = s_flight.y;
        camera->floorSampleZ = s_flight.z;
        camera->farPlane = s_flight.far_plane;
        camera->floorPoly = s_flight.floor;
    }
    s_flight = (struct Flight){0};
}

void Menu_ShowPauseFighter(const Shared_PlayerSettingsRecord *record) {
    close_flight();
    s_paused = record;
    s_paused_fighter.loaded = false;
    Menu_ShowTreeFighters((BayFighter){}, (BayFighter){});
}

/**
 * Stands the fighter of the player who paused in the upper bay of the options pages over the match. The pause bay and its
 * confirmations have no console. The match keeps its actors and its scene:
 * only the preview is loaded, from the definitions every level holds, and its first camera flies through the lower bay.
 * @param top The screen on top.
 */
static void step_pause(int top) {
    const bool console = !PauseShowsHud(top);
    if (console) {
        open_flight();
    } else {
        close_flight();
    }
    UI_SelectStateGet()->narrow_bays = ConsoleFrame_Get()->narrow;
    UI_SelectStateGet()->wide_bays = false;
    Menu_ShowTreeFighters(console ? stand_fighter(&s_paused_fighter, s_paused, PREVIEW_BAY_UPPER)
                                  : (BayFighter){},
                          (BayFighter){});
}

/**
 * Finds the page whose bays are on show.
 * @return CAREER STATS until its doors have gone, for its fighter leaves with them, else the page on top.
 */
static int page_on_show(void) {
    return UI_SceneOwner(UI_LAYER_MENU) == HONORS_OWNER_CAREER ? HONORS_OWNER_CAREER : UI_ScreenTop(UI_LAYER_MENU);
}

/** Shows the most played fighter of the player on CAREER STATS in the upper bay. */
static void show_career(void) {
    static Shared_PlayerSettingsRecord s_seat;
    const int number = Honors_Fighter();
    if (number != Fighter_Number(&s_seat)) {
        Fighter_Seat(&s_seat, number);
    }
    UI_SelectStateGet()->narrow_bays = UI_SelectStateGet()->wide_bays = false;
    Menu_ShowCareerFighter(stand_fighter(&s_fighters[0], &s_seat, PREVIEW_BAY_UPPER));
}

/** Shows the fighter of CAREER STATS, or those of the mission tree: the first seated player in the upper bay, and in a trial for two the second one in
 * the lower. */
static void show_fighters(void) {
    if (page_on_show() == HONORS_OWNER_CAREER) {
        show_career();
        return;
    }
    BayFighter fighters[TRIALS_FIGHTERS] = {};
    int seats[MENU_TRIAL_FIGHTERS];
    const int seated = Menu_TrialSeats(seats);
    for (int i = 0; i < seated; i++) {
        fighters[i] = stand_fighter(&s_fighters[i], &g_gameSettings.playerSettings[seats[i]],
                                    i == 0 ? PREVIEW_BAY_UPPER : PREVIEW_BAY_LOWER);
    }
    UI_SelectStateGet()->narrow_bays = true;
    UI_SelectStateGet()->wide_bays = g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH;
    Menu_ShowTreeFighters(fighters[0], fighters[1]);
}

/**
 * Finds the arena the page on top shows.
 * @param framed True under the options over the mission tree.
 * @param tree True on the mission tree.
 * @param notice True under the match start notice of a trial.
 * @return The level, or -1 for a page that shows none, as RANDOM and a Gauntlet. The options and the notice of a trial for two have no window on
 *         it and keep it loaded behind them, since the fighters in their bays leave with it.
 */
static int view_level(bool framed, bool tree, bool notice) {
    if (page_on_show() == HONORS_OWNER_CAREER) {
        return -1;
    }
    if (framed && g_gameSettings.controllerMode != PLAY_MODE_TRIALS_GRAPH) {
        return g_trialCatalogue.selection;
    }
    if (notice) {
        return g_selectedLevelId;
    }
    if (tree && g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH) {
        const int level = TrialsFlow_Level();
        return level >= CARTRIDGE_LEVELS ? -1 : level; /* a pack arena has no camera track */
    }
    if (tree) {
        return g_trialCatalogue.selection;
    }
    return Match_StateGet()->level; /* a pack arena shows its plan, it has no camera track */
}

/**
 * Worker body: reads the solid mesh of a pack arena, draws its plan and lets the mesh go.
 * @param context The Drawing.
 */
static void draw_plan(void *context) {
    struct Drawing *drawing = context;
    Pack_ArenaFile file;

    drawing->status = Pack_ArenaSolidLoad(Geometry_ModelsVfs(), drawing->directory, &file, drawing->why, sizeof drawing->why);
    if (drawing->status != MOTECH_OK) {
        return;
    }
    drawing->status = Pack_PlanDraw(&file, drawing->pixels, PLAN_BYTES);
    Pack_ArenaFree(&file);
    if (drawing->status != MOTECH_OK) {
        Com_Text(drawing->why, sizeof drawing->why, "%s", motech_status_name(drawing->status));
    }
}

/**
 * Writes the picture key of a plan.
 * @param level The level number of the arena.
 * @param key Receives the key.
 */
static void plan_key(uint32_t level, char key[PLAN_KEY_BYTES]) {
    Com_Text(key, PLAN_KEY_BYTES, "plan/%u", (unsigned)level);
}

/**
 * Finds the plan of an arena.
 * @param level The level number of the arena.
 * @return The plan, nullptr while none is drawn.
 */
static struct Plan *plan_of(uint32_t level) {
    for (int i = 0; i < PLANS_KEPT; i++) {
        if (s_plans[i].level == level) {
            return &s_plans[i];
        }
    }
    return nullptr;
}

/**
 * Makes room for one more plan. The plan that was not shown for the longest time leaves. The page shows none now, since the
 * match has just moved to an arena without one.
 * @return A free place.
 */
static struct Plan *plan_room(void) {
    struct Plan *oldest = &s_plans[0];
    for (int i = 1; i < PLANS_KEPT && oldest->level != 0; i++) {
        if (s_plans[i].level == 0 || s_plan_turn - s_plans[i].used > s_plan_turn - oldest->used) {
            oldest = &s_plans[i];
        }
    }
    if (oldest->level != 0) {
        char key[PLAN_KEY_BYTES];
        plan_key(oldest->level, key);
        /* Neither page may name the picture once it is gone. */
        (void)PackScreen_PlanStands(oldest->level, false);
        if (strcmp(Match_StateGet()->plan, key) == 0) {
            Match_StateGet()->plan[0] = '\0';
        }
        const int status = UI_ScreenImageRemove(key);
        if (status != MOTECH_OK && status != MOTECH_ERR_NOT_FOUND) { /* a reload of the assets drops it before */
            G_Fatal("the plan %s does not leave the screens: %s", key, motech_status_name(status));
        }
        oldest->level = 0;
    }
    return oldest;
}

/**
 * Takes the plan a worker finished, and has the plan of an arena drawn when it was another one.
 * @param arena The arena the cursor rests on, whose plan is not kept.
 * @return Its plan, nullptr while a worker draws it.
 */
static struct Plan *drawn_plan(const Pack_Arena *arena) {
    if (!Sys_JobFenceDone(&s_drawing.fence)) {
        return nullptr;
    }
    if (s_drawing.level != 0) {
        if (s_drawing.status != MOTECH_OK) {
            G_Fatal("the plan of %s: %s", s_drawing.name, s_drawing.why);
        }
        struct Plan *plan = plan_room();
        memcpy(plan->pixels, s_drawing.pixels, PLAN_BYTES);
        plan->level = s_drawing.level;
        plan->used = ++s_plan_turn;
        s_drawing.level = 0;
        if (plan->level == arena->level) {
            return plan;
        }
    }
    Sys_Jobs *const jobs = Com_ThreadsJobs();
    if (jobs == nullptr) {
        G_Fatal("the plan of %s cannot be drawn: the job pool is not running", arena->name);
    }
    s_drawing.level = arena->level;
    s_drawing.name = arena->name;
    s_drawing.directory = arena->directory;
    Sys_JobsSubmitOrRun(jobs, draw_plan, &s_drawing, &s_drawing.fence);
    return nullptr;
}

void Menu_DropPlan(void) {
    if (!Sys_JobFenceDone(&s_drawing.fence)) {
        Sys_JobsWait(Com_ThreadsJobs(), &s_drawing.fence);
    }
    s_drawing.level = 0;
}

/**
 * Puts the plan of the pack arena the match is set to into the lower bay. A plan not drawn yet waits for the cursor to rest and
 * then for a worker.
 * @param top The setup page on top.
 */
static void step_plan(int top) {
    MatchState *match = Match_StateGet();
    if (!match->packed || match->plan[0] != '\0') {
        s_plan_level = 0;
        return;
    }
    const Pack_Arena *arena = Arenas_Pack(match->mode.type, match->entry - MATCH_ENTRY_ARENA);
    if (!arena) {
        G_Fatal("the map page names pack arena %d, which is not installed", match->entry);
    }
    struct Plan *plan = plan_of(arena->level);
    if (!plan) {
        if (s_plan_level != arena->level) {
            s_plan_level = arena->level;
            s_plan_rest = 0;
        }
        s_plan_rest += s_plan_rest < ARENA_REST_FRAMES;
        if (s_plan_rest < ARENA_REST_FRAMES) {
            return;
        }
        plan = drawn_plan(arena);
        if (!plan) {
            return;
        }
    }
    plan->used = ++s_plan_turn;
    static_assert(sizeof match->plan == PLAN_KEY_BYTES, "the match holds the key of a plan");
    plan_key(arena->level, match->plan);
    const MoTechImage image = {PACK_PLAN_SIDE, PACK_PLAN_SIDE, plan->pixels};
    int status = UI_ScreenImageAdd(match->plan, &image);
    if (status == MOTECH_OK || status == MOTECH_ERR_EXISTS) { /* the assets hold it from an earlier visit */
        status = UI_ScreenRefresh(top);
    }
    if (status != MOTECH_OK) {
        G_Fatal("the plan of %s: %s", arena->name, motech_status_name(status));
    }
}

/** Puts a drawn plan among the screen's pictures and builds the showcase again when it shows it now. */
static void publish_plan(struct Plan *plan) {
    char key[PLAN_KEY_BYTES];
    plan_key(plan->level, key);
    plan->used = ++s_plan_turn;
    const MoTechImage image = {PACK_PLAN_SIDE, PACK_PLAN_SIDE, plan->pixels};
    int status = UI_ScreenImageAdd(key, &image);
    if (status != MOTECH_OK && status != MOTECH_ERR_EXISTS) {
        G_Fatal("the plan %s: %s", key, motech_status_name(status));
    }
    const bool added = status == MOTECH_OK;
    if (PackScreen_PlanStands(plan->level, true) || added) {
        status = UI_ScreenRefresh(PACK_SCREEN_OWNER);
        if (status != MOTECH_OK) {
            G_Fatal("the showcase does not build again: %s", motech_status_name(status));
        }
    }
}

/** Has the plans of the levels on show drawn, one at a time, the drawn ones kept first so none of them makes room. */
static void step_pack_plans(const PackScreenShown *shown) {
    uint32_t missing = 0;
    for (int i = 0; i < shown->plan_count; i++) {
        struct Plan *plan = plan_of(shown->plans[i]);
        if (plan) {
            publish_plan(plan);
        } else if (missing == 0) {
            missing = shown->plans[i];
        }
    }
    if (missing == 0) {
        return;
    }
    const Pack_Arena *arena = Pack_ArenaByLevel(missing);
    if (!arena) {
        G_Fatal("the showcase names level %u, which is no pack arena", (unsigned)missing);
    }
    struct Plan *plan = drawn_plan(arena);
    if (plan) {
        publish_plan(plan);
    }
}

/**
 * Stands the fighter of the mod pack showcase in its bay, where it turns by the ticks since it was chosen, and draws the
 * plans of its levels. Takes the fighter off once the page is gone.
 * @return True while the showcase is on top.
 */
static bool step_pack(void) {
    static StandIn s_stand;
    static bool s_on;
    static int s_number = -1;
    static u32 s_since;
    PackScreenShown shown;

    if (!PackScreen_Shown(&shown)) {
        if (s_on) {
            Menu_ShowPackFighter((BayFighter){});
            s_on = false;
            s_number = -1;
        }
        return false;
    }
    Menu_CloseArenaView();
    s_on = true;
    BayFighter fighter = {};
    if (shown.part == PACK_PART_CHARACTERS && shown.number >= 0) {
        if (shown.number != s_number) {
            s_number = shown.number;
            s_since = (u32)g_gameLoopFrameCount;
        }
        const f32 turn = fmodf((f32)((u32)g_gameLoopFrameCount - s_since) * PACK_TURN, 360.0f);
        fighter = (BayFighter){&s_stand.model, shown.number, turn};
    } else {
        s_number = -1;
    }
    Menu_ShowPackFighter(fighter);
    step_pack_plans(&shown);
    return true;
}

bool Menu_ArenaShown(void) {
    const MatchState *match = Match_StateGet();
    if (match->packed) {
        return match->plan[0] != '\0';
    }
    if (match->level < 0) {
        return true;
    }
    return s_view_level == view_level(false, false, false) && s_arena_bay.phase == MOTECH_BAY_LIVE;
}

/**
 * Tells whether a page has a fighter in its bays without the options over it: the mission tree, or CAREER STATS, which has no arena.
 * @param top The page.
 * @return True for one of them.
 */
static bool fighter_page(int top) {
    return map_page(top) || top == HONORS_OWNER_CAREER;
}

/* A page that opens shows an arena no cursor moved to, so it is asked for at once. The glass of the empty bay stands over
   the arena before from the frame the cursor moves on, as on the cartridge. */
static void turn_to_level(int level, bool sharp) {
    step_arena_bay(-1, false);
    s_view_rest = sharp ? ARENA_REST_FRAMES - 1 : 0;
    s_view_level = level;
    if (level < 0) {
        Cinema_ReleaseSequenceContext();
    }
}

/* Waits for the cursor to rest, then places the view of the level. */
static void rest_on_level(int level) {
    /* The last frame of the rest lasts until the light is there, so the load that follows does not read it. */
    const bool lit = s_view_rest < ARENA_AHEAD_FRAMES || Scene_LightReady((uint32_t)level);
    s_view_rest += lit || s_view_rest < ARENA_REST_FRAMES - 1;
    if (s_view_rest == ARENA_REST_FRAMES) {
        Cinema_ReleaseSequenceContext();
        place_view();
        Menu_SetOptionsSceneSelection(level + TRACK_FIRST_ARENA);
        s_view_played = false;
    }
}

static void play_arena(int level) {
    /* The camera starts at the end of a built frame, so the first frame it runs has no picture of its own yet. */
    const bool plays = Cinema_IsSequenceActive() != 0;
    if (s_arena_bay.phase != MOTECH_BAY_LIVE) {
        step_arena_bay(level, plays && s_view_played);
    }
    s_view_played = plays;
}

/* Keeps a view open of the wanted width: the pages of a trial have the wider bay. */
static void ensure_view(bool trial) {
    if (s_view_open && s_view_trial != trial) {
        Menu_CloseArenaView();
    }
    if (!s_view_open) {
        s_view_trial = trial;
        open_view();
        forget_busts();
    }
}

void Menu_StepArenaView(void) {
    const int top = page_on_show();
    follow_window();
    if (step_pack()) {
        return;
    }
    if (s_paused) {
        step_pause(top);
        return;
    }
    /* No match is paused here, so a console in force is that of the options over the mission tree. */
    const bool framed = ConsoleFrame_Get()->up;
    const bool tree = framed || fighter_page(top);
    const bool notice = trial_notice();

    /* The notice of a match set up by hand keeps the view its setup page opened, a Quickmatch notice never opens one. */
    const bool kept = top == PAUSE_SCREEN_START && s_view_open;
    const bool noticed = notice || kept;
    const bool viewed = tree || setup_page(top);
    if (!viewed && !noticed) {
        Menu_CloseArenaView();
        return;
    }
    /* The notice of a trial keeps the view of the tree it opens over. */
    const bool trial = tree || notice;
    ensure_view(trial);
    if (trial) {
        show_fighters();
    } else {
        step_plan(top);
    }
    const bool fresh = s_view_fresh;
    s_view_fresh = false;
    const int level = view_level(framed, tree, notice);
    if (level != s_view_level) {
        turn_to_level(level, fresh || notice);
        return;
    }
    if (level < 0) {
        return;
    }
    if (s_view_rest < ARENA_REST_FRAMES) {
        rest_on_level(level);
        return;
    }
    play_arena(level);
}
