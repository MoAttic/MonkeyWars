/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The turning models of the Create Match pages, the fighters of the mission tree and the live view of the arena.
 *
 * The cartridge draws both through the one full screen camera of the menu, so a model stands where its table puts it on the
 * 284 by 222 grid. The fit lays the camera's 4:3 picture over the square cells of the console page, so the models keep their
 * shape and land in front of the page at any window shape.
 */
#include "MENU/MENU_MODELS.H"

#include <string.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "CINEMA/CINEMA.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "ONSCRN/HUD_DRAW.H"
#include "motech/status.h"
#include "renderer/r_model.h"
#include "ui/preview_fit.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/console_page.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

extern R_ModelState g_selectPreviewState;
extern PreviewFit g_selectPreviewFit;
extern s32 g_hudReferenceViewportWidth;

extern s32 Frontend_InitModelPreviewTransform(StateFrontendInitModelPreviewTransform *preview, s32 modelId, CVector3 scale,
                                              CVector3 position);
extern void Frontend_SetPreviewRotation(MenuModelItem *item, CVector3 rotation);
extern void Frontend_SetPreviewRotationSpeed(MenuModelItem *item, CVector3 speed);
extern void Preview_DrawMenuModelItem(MenuModelItem *item);
extern s32 Model_SetPreviewModel(MenuModelItem *item, s32 model);
extern s32 ScenarioSetup_ResolveArenaFromSelection(s32 gameMode, s32 arenaSelection);
extern int ScenarioSetup_CategoryToList(int category);
extern void Pools_ResetActorPools(void *, s32);
extern void Player_InitializePlayerPool(void *, s32, s32);
extern s32 Track_RequestTrackByKey(s32);
extern void Scene_SetSelection(void *, s32, s32);
extern void Cinema_ReleaseSequenceContext(void);
extern s32 Cache_GetResourceActivityState(void);
extern void Cache_SetResourceActivityState(unsigned int);
extern void Menu_ReleaseOptionsScene(void);
extern void Menu_SetOptionsSceneSelection(int key);

/** The degrees a model turns in a built frame. */
static constexpr f32 MODEL_TURN = 5.0f;

/** Placement of the loadout items, by seat. */
static constexpr f32 ITEM_SCALE = 0.0035f;
static constexpr f32 ITEM_DEPTH = -100.0f;
static const f32 k_item_y[UI_SELECT_PLAYERS] = {28.0f, 12.0f, -3.0f, -18.0f};
/** The angle between the items of two seats, so they do not turn as one. */
static constexpr f32 ITEM_SEAT_ANGLE = 45.0f;

/** The head of category 0. The heads follow each other in category order. */
static constexpr s32 HEAD_MODEL = 3750;
static constexpr f32 HEAD_DEPTH = -50.0f;
static constexpr f32 HEAD_SCALE = 0.018f;
static constexpr f32 HEAD_Y = 13.0f;
static const f32 k_head_x[MATCH_CATEGORY_COUNT] = {0.0f, -6.0f, -13.0f, -19.0f};
/** The large head in the lower bay. */
static constexpr f32 BAY_HEAD_SCALE = 0.04f;
static constexpr f32 BAY_HEAD_X = 17.0f;
static constexpr f32 BAY_HEAD_Y = -10.0f;

/** The lower bay in cells of the menu grid, where the arena shows. */
static const MwuiCells k_arena_bay = CONSOLE_BAY_ARENA;
/** The camera lens of the arena view, in degrees. */
static constexpr float ARENA_LENS = 45.0f;
/** The camera track an empty view waits on, and the track of arena 0. */
static constexpr s32 TRACK_IDLE = 637;
static constexpr s32 TRACK_FIRST_ARENA = 601;
/** The built frames the cursor rests on an arena before the view loads it. */
static constexpr int ARENA_REST_FRAMES = 20;

static MenuModelItem s_heads[MATCH_CATEGORY_COUNT];
static MenuModelItem s_bay_head;
static bool s_view_open;
static bool s_view_tree;      /* the open view is the one of the mission tree, not of the match setup */
static int s_view_level = -1; /* the arena the view was asked for, -1 for none */
static int s_view_rest;

/** The seats of a match that can hold a player of the mission tree, and the roster placement of each of its two bays. */
static constexpr int TREE_SEATS = 4;
static const s32 k_fighter_placement[TRIALS_FIGHTERS] = {0, 2};
/** The fighters of the mission tree, and which of them the loaded world has given a model. */
static ModelPreview s_fighters[TRIALS_FIGHTERS];
static bool s_fighter_loaded[TRIALS_FIGHTERS];

/**
 * Places a turning model.
 * @param item Receives the placement.
 * @param model Model id, 0 for none yet.
 * @param scale Its scale on every axis.
 * @param position Where it stands before the menu camera.
 * @param angle The angle it starts from, in degrees.
 */
static void place(MenuModelItem *item, s32 model, f32 scale, CVector3 position, f32 angle) {
    memset(item, 0, sizeof *item);
    (void)Frontend_InitModelPreviewTransform((StateFrontendInitModelPreviewTransform *)item, model,
                                             (CVector3){scale, scale, scale}, position);
    Frontend_SetPreviewRotation(item, (CVector3){0.0f, angle, 0.0f});
    Frontend_SetPreviewRotationSpeed(item, (CVector3){0.0f, MODEL_TURN, 0.0f});
}

void Menu_PlaceLoadoutItem(MenuModelItem *item, s32 player) {
    place(item, 0, ITEM_SCALE, (CVector3){0.0f, k_item_y[player], ITEM_DEPTH}, ITEM_SEAT_ANGLE * (f32)player);
}

/**
 * Draws a model in front of the page.
 * @param item The model.
 * @param page The box the camera's picture covers edge for edge, in target pixels.
 * @param w The width of the target.
 * @param h The height of the target.
 */
static void draw_model_in(MenuModelItem *item, MwuiRect page, float w, float h) {
    if (!(page.x1 > page.x0) || !(page.y1 > page.y0)) {
        return; /* the target is so small that the page holds no pixel */
    }
    g_selectPreviewFit = (PreviewFit){.scale_x = (page.x1 - page.x0) / w,
                                      .scale_y = (page.y1 - page.y0) / h,
                                      .offset_x = (page.x0 + page.x1) / w - 1.0f,
                                      .offset_y = 1.0f - (page.y0 + page.y1) / h};
    g_selectPreviewState = (R_ModelState){.preview = true, .overlay = true, .owner = 1};
    Preview_DrawMenuModelItem(item);
    g_selectPreviewState = (R_ModelState){0};
}

/**
 * Draws a model in front of a console page. The camera's picture is 4:3 and as tall as the page, so it is 12 cells wider than
 * the grid.
 * @param item The model.
 * @param hold Where the model stays on a wide window.
 */
static void draw_model(MenuModelItem *item, MwuiHold hold) {
    static const MwuiCells picture = {-6, 0, MWUI_PAGE_ROWS * 4 / 3, MWUI_PAGE_ROWS};
    uint32_t target_w = 0, target_h = 0;

    Hud_TargetSize(&target_w, &target_h);
    const float w = (float)target_w, h = (float)target_h;
    draw_model_in(item, mwui_square_box((MwuiRect){0.0f, 0.0f, w, h}, &k_console_widen, picture, hold), w, h);
}

/** Draws the item under the cursor of every player who still chooses a loadout. */
static void draw_loadout_items(void) {
    uint32_t target_w = 0, target_h = 0;
    MwuiRect picture;

    Hud_TargetSize(&target_w, &target_h);
    if (UI_SelectItemPicture((float)target_w, (float)target_h, &picture) != MOTECH_OK) {
        return; /* a target with no pixels shows no item */
    }
    for (s32 i = 0; g_equipmentAndResultsScreen != nullptr && i < UI_SELECT_PLAYERS; i++) {
        const EquipmentPanel *panel = &g_equipmentAndResultsScreen->panels[i];
        if (panel->state == EQUIP_PANEL_CHOOSING && panel->mode != EQUIP_MODE_FIXED &&
            panel->selection < UI_SELECT_EQUIP_COLUMNS) {
            draw_model_in((MenuModelItem *)g_equipmentAndResultsScreen->badges[i], picture, (float)target_w, (float)target_h);
        }
    }
}

/**
 * Tells whether a screen is a page of the match setup.
 * @param owner The screen.
 * @return True for the arena page and the match options.
 */
static bool setup_page(int owner) {
    return owner == MATCH_SCREEN_SCENARIO || owner == MATCH_SCREEN_OPTIONS;
}

/**
 * Tells whether the match start notice of a trial is up. The one of a match set up by hand stands over a setup page.
 * @return True while it is.
 */
static bool trial_notice(void) {
    return UI_ScreenTop(UI_LAYER_NOTICE) == PAUSE_SCREEN_START && g_gameSettings.controllerMode != 0;
}

void Menu_DrawModels(void) {
    const int top = UI_ScreenTop(UI_LAYER_MENU);

    if (top == UI_SELECT_OWNER_EQUIPMENT) {
        draw_loadout_items();
        return;
    }
    if (!s_view_open || s_view_tree || !setup_page(top)) {
        return;
    }
    if (top == MATCH_SCREEN_SCENARIO) {
        for (int i = 0; i < MATCH_CATEGORY_COUNT; i++) {
            draw_model(&s_heads[i], MWUI_HOLD_CENTRE);
        }
    }
    if (Match_StateGet()->selection == 0) {
        draw_model(&s_bay_head, MWUI_HOLD_LEFT);
    }
}

/** Puts the arena view over the lower bay. The camera takes its box on the reference screen the target stretches. */
static void place_view(void) {
    uint32_t target_w = 0, target_h = 0;

    Hud_TargetSize(&target_w, &target_h);
    const MwuiRect bay = mwui_square_box((MwuiRect){0.0f, 0.0f, (float)target_w, (float)target_h}, &k_console_widen,
                                         k_arena_bay, MWUI_HOLD_LEFT);
    const float to_x = (float)g_hudReferenceViewportWidth / (float)target_w;
    const float to_y = (float)g_hudReferenceViewportHeight / (float)target_h;
    Cinema_SetViewport((int)((bay.x1 - bay.x0) * to_x + 0.5f), (int)((bay.y1 - bay.y0) * to_y + 0.5f),
                       (int)(bay.x0 * to_x + 0.5f), (int)(bay.y0 * to_y + 0.5f));
}

/** Opens the scene of the arena view: the heads in place, the camera over the lower bay and one actor pool on the idle track. */
static void open_view(void) {
    for (int i = 0; i < MATCH_CATEGORY_COUNT; i++) {
        place(&s_heads[i], HEAD_MODEL + i, HEAD_SCALE, (CVector3){k_head_x[i], HEAD_Y, HEAD_DEPTH}, 0.0f);
    }
    place(&s_bay_head, HEAD_MODEL, BAY_HEAD_SCALE, (CVector3){BAY_HEAD_X, BAY_HEAD_Y, HEAD_DEPTH}, 0.0f);
    Cinema_SetLoopMode(1);
    Cinema_SetResponse(ARENA_LENS);
    place_view();
    Pools_ResetActorPools(g_gameSession.players, 1);
    Player_InitializePlayerPool(g_gameSession.menu, 1, 0);
    Scene_SetSelection(&g_world, -Track_RequestTrackByKey(TRACK_IDLE) - 1, 0);
    if (Cache_GetResourceActivityState() == 0) { /* an idle cache loads nothing the scene asks for */
        Cache_SetResourceActivityState(1);
    }
    s_view_open = true;
    s_view_level = -1;
    s_view_rest = 0;
}

void Menu_CloseArenaView(void) {
    if (s_view_open) {
        s_view_open = false;
        s_view_tree = false;
        Menu_ShowTreeFighters(nullptr, nullptr);
        Menu_ReleaseOptionsScene();
    }
}

/**
 * Shows the fighters of the mission tree: the first seated player in the upper bay, and in a two player trial the second one
 * in the lower. A model the world does not hold yet is asked for again at the next step.
 */
static void show_fighters(void) {
    const int wanted = g_gameSettings.controllerMode == 2 ? TRIALS_FIGHTERS : 1;
    int shown = 0;
    for (int seat = 0; seat < TREE_SEATS && shown < wanted; seat++) {
        if (g_gameSettings.playerSettings[seat].enabled != 1) {
            continue;
        }
        if (!s_fighter_loaded[shown]) {
            s_fighter_loaded[shown] = Menu_LoadLoadoutPreview(&s_fighters[shown], g_gameSettings.playerSettings[seat].character,
                                                              k_fighter_placement[shown]) == MOTECH_OK;
        }
        shown++;
    }
    Menu_ShowTreeFighters(shown > 0 && s_fighter_loaded[0] ? &s_fighters[0] : nullptr,
                          shown > 1 && s_fighter_loaded[1] ? &s_fighters[1] : nullptr);
}

/**
 * Finds the arena the page on top shows.
 * @param tree True on the mission tree.
 * @param notice True under the match start notice of a trial.
 * @return The level, or -1 for a page that shows none: a Gauntlet, or a two player trial with a fighter in each bay.
 */
static int view_level(bool tree, bool notice) {
    const MatchState *match = Match_StateGet();
    if (notice) {
        return g_selectedLevelId;
    }
    if (tree) {
        return g_gameSettings.controllerMode == 2 ? -1 : g_trialCatalogue.selection;
    }
    return match->selection == 0 ? -1
                                 : ScenarioSetup_ResolveArenaFromSelection(ScenarioSetup_CategoryToList(match->category),
                                                                           match->selection);
}

void Menu_StepArenaView(void) {
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    /* The options that open over the mission tree wear its console and keep its fighter and its arena in the bays. */
    const bool tree = top == TRIALS_OWNER_CATALOG || top == TRIALS_OWNER_OPTIONS || ConsoleFrame_Get()->turning;
    const bool notice = trial_notice();

    if (!tree && !setup_page(top) && !notice) {
        /* The bot configuration page lies over the options and comes back to them. */
        if (top != UI_SELECT_OWNER_JOIN) {
            Menu_CloseArenaView();
        }
        return;
    }
    if (s_view_open && s_view_tree != tree) {
        Menu_CloseArenaView();
    }
    if (!s_view_open) {
        open_view();
        s_view_tree = tree;
        memset(s_fighter_loaded, 0, sizeof s_fighter_loaded);
    }
    if (notice) {
        Menu_ShowTreeFighters(nullptr, nullptr); /* the notice of a trial has glass where the tree has its fighter */
    } else if (tree) {
        show_fighters();
    }
    if (!tree) {
        (void)Model_SetPreviewModel(&s_bay_head, HEAD_MODEL + Match_StateGet()->category);
    }
    const int level = view_level(tree, notice);
    if (level != s_view_level) {
        s_view_level = level;
        s_view_rest = 0;
        Cinema_ReleaseSequenceContext();
        return;
    }
    if (level >= 0 && s_view_rest < ARENA_REST_FRAMES) {
        s_view_rest++;
        if (s_view_rest == ARENA_REST_FRAMES) {
            place_view();
            Menu_SetOptionsSceneSelection(level + TRACK_FIRST_ARENA);
        }
    }
}
