/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The turning models of the loadout page and of the arena page are drawn through the menu camera laid over the page box.
 * The defect this guards against is a picture that does not lie over its page, which leaves the heads and the items beside
 * the boxes they belong to. The heads stand on a page that stretches, whose box is faked: one that fills the window and a
 * centred 4:3 one. The items stand on a page that keeps its shape, which names the box of its picture itself. The model draw
 * records the projection the fit makes.
 */
#include <math.h>
#include <string.h>

#include "CINEMA/CINEMA.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "MENU/MENU_MODELS.H"
#include "ONSCRN/HUD_DRAW.H"
#include "motech/status.h"
#include "renderer/r_model.h"
#include "ui/preview_fit.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/select_state.h"
#include "ui/ui_screen.h"

#include "../test_check.h"

/* Defined in the game's frontend data at this alignment, which the compiler must not assume to be wider. */
extern _Alignas(8) unsigned char g_menuModelPreviewLighting[24];

R_ModelState g_selectPreviewState;
PreviewFit g_selectPreviewFit;
Shared_Game g_gameSettings;
Shared_World g_world;
GameSession g_gameSession;
EquipmentScreen *g_equipmentAndResultsScreen;
TrialCatalogue g_trialCatalogue;
s32 g_selectedLevelId;
s32 g_hudReferenceViewportWidth = 320;
s32 g_hudReferenceViewportHeight = 240;

static uint32_t s_width, s_height;
static bool s_wide_page; /* the page box fills the window, else it is the centred 4:3 of it */
static int s_top;
static int s_draws;
static int s_left_held; /* the models held with the left console */
static MatchState s_match;

/** The box of the whole page in the window of the case under test. */
static MwuiRect page_of_window(void) {
    const float w = (float)s_width, h = (float)s_height;
    if (s_wide_page) {
        return (MwuiRect){0.0f, 0.0f, w, h};
    }
    const float unit = fminf(w / 4.0f, h / 3.0f);
    return (MwuiRect){(w - 4.0f * unit) * 0.5f, (h - 3.0f * unit) * 0.5f, (w + 4.0f * unit) * 0.5f,
                      (h + 3.0f * unit) * 0.5f};
}

MwuiRect mwui_page_box(MwuiRect page, MwuiCells cells) {
    (void)page;
    const MwuiRect box = page_of_window();
    const float cell_w = (box.x1 - box.x0) / (float)MWUI_PAGE_COLUMNS;
    const float cell_h = (box.y1 - box.y0) / (float)MWUI_PAGE_ROWS;
    return (MwuiRect){box.x0 + cells.x * cell_w, box.y0 + cells.y * cell_h, box.x0 + (cells.x + cells.w) * cell_w,
                      box.y0 + (cells.y + cells.h) * cell_h};
}

/** A console page keeps its cells square. The camera's picture, 296 cells wide, lands on the page box of the case under
 * test. */
MwuiRect mwui_square_box(MwuiRect page, const MwuiWiden *widen, MwuiCells cells, MwuiHold hold) {
    (void)widen;
    s_left_held += hold == MWUI_HOLD_LEFT && cells.w == (float)(MWUI_PAGE_ROWS * 4 / 3);
    return cells.w == (float)(MWUI_PAGE_ROWS * 4 / 3) ? page_of_window() : mwui_page_box(page, cells);
}

/** The box of the picture of the loadout items: a 4:3 one beside the middle, so it is never the page box. */
static MwuiRect item_picture(void) {
    return (MwuiRect){10.0f, 20.0f, 10.0f + (float)s_height * 0.4f, 20.0f + (float)s_height * 0.3f};
}

int UI_SelectItemPicture(float target_w, float target_h, MwuiRect *out) {
    if (!(target_w > 0.0f) || !(target_h > 0.0f)) {
        return MOTECH_ERR_INVALID;
    }
    *out = item_picture();
    return MOTECH_OK;
}

void Hud_TargetSize(uint32_t *width, uint32_t *height) {
    *width = s_width;
    *height = s_height;
}

/** Checks that the corners of the menu camera's picture land on the corners of the box it belongs to. */
void Preview_DrawMenuModelItem(MenuModelItem *item) {
    static const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    float m[16];
    const MwuiRect page = s_top == UI_SELECT_OWNER_EQUIPMENT ? item_picture() : page_of_window();
    const float w = (float)s_width, h = (float)s_height, slack = 1e-5f * fmaxf(w, h) + 1e-3f;

    (void)item;
    Test_Check(g_selectPreviewState.preview && g_selectPreviewState.overlay, "a model is drawn in front of the page");
    preview_fit_project(&g_selectPreviewFit, identity, m);
    const float left = (m[12] - m[0] + 1.0f) * 0.5f * w, right = (m[12] + m[0] + 1.0f) * 0.5f * w;
    const float top = (1.0f - (m[13] + m[5])) * 0.5f * h, bottom = (1.0f - (m[13] - m[5])) * 0.5f * h;
    Test_Check(fabsf(left - page.x0) <= slack && fabsf(right - page.x1) <= slack, "the picture spans the page box across");
    Test_Check(fabsf(top - page.y0) <= slack && fabsf(bottom - page.y1) <= slack, "the picture spans the page box down");
    ++s_draws;
}

int UI_ScreenTop(int layer) {
    return layer == UI_LAYER_MENU ? s_top : 0;
}

MatchState *Match_StateGet(void) {
    return &s_match;
}

const ConsoleFrame *ConsoleFrame_Get(void) {
    static const ConsoleFrame frame;
    return &frame;
}

s32 Frontend_InitModelPreviewTransform(StateFrontendInitModelPreviewTransform *preview, s32 modelId, CVector3 scale,
                                       CVector3 position) {
    (void)preview;
    (void)modelId;
    (void)scale;
    (void)position;
    return 0;
}

void Frontend_SetPreviewRotation(MenuModelItem *item, CVector3 rotation) {
    (void)item;
    (void)rotation;
}

void Frontend_SetPreviewRotationSpeed(MenuModelItem *item, CVector3 speed) {
    (void)item;
    (void)speed;
}

s32 Model_SetPreviewModel(MenuModelItem *item, s32 model) {
    (void)item;
    (void)model;
    return 0;
}

s32 ScenarioSetup_ResolveArenaFromSelection(s32 gameMode, s32 arenaSelection) {
    (void)gameMode;
    return arenaSelection;
}

int ScenarioSetup_CategoryToList(int category) {
    return category;
}

void Cinema_SetLoopMode(int loopMode) {
    (void)loopMode;
}

void Cinema_SetResponse(float responseValue) {
    (void)responseValue;
}

void Cinema_SetViewport(int, int, int, int) {
}

void Cinema_ReleaseSequenceContext(void) {
}

void Pools_ResetActorPools(void *players, s32 count) {
    (void)players;
    (void)count;
}

void Player_InitializePlayerPool(void *menu, s32 count, s32 flags) {
    (void)menu;
    (void)count;
    (void)flags;
}

s32 Track_RequestTrackByKey(s32 key) {
    return key;
}

void Scene_SetSelection(void *world, s32 track, s32 flags) {
    (void)world;
    (void)track;
    (void)flags;
}

s32 Cache_GetResourceActivityState(void) {
    return 1;
}

void Cache_SetResourceActivityState(unsigned int state) {
    (void)state;
}

int Menu_LoadLoadoutPreview(struct ModelPreview *model, s32 character, s32 player) {
    (void)model;
    (void)character;
    (void)player;
    return MOTECH_OK;
}

void Menu_ShowTreeFighters(struct ModelPreview *upper, struct ModelPreview *lower) {
    (void)upper;
    (void)lower;
}

void Menu_ReleaseOptionsScene(void) {
}

void Menu_SetOptionsSceneSelection(int key) {
    (void)key;
}

/** Draws the item of the one player who chooses a loadout, and the four heads and the bay head of the arena page. */
static void check_window(void) {
    static EquipmentScreen equipment;

    equipment.panels[0].state = EQUIP_PANEL_CHOOSING;
    equipment.panels[0].mode = EQUIP_MODE_FREE;
    g_equipmentAndResultsScreen = &equipment;
    Menu_PlaceLoadoutItem((struct MenuModelItem *)equipment.badges[0], 0);
    s_top = UI_SELECT_OWNER_EQUIPMENT;
    s_draws = 0;
    Menu_DrawModels();
    Test_Check(s_draws == 1, "the loadout page draws the item of the choosing player");

    s_top = MATCH_SCREEN_SCENARIO;
    Menu_StepArenaView();
    s_draws = 0;
    s_left_held = 0;
    Menu_DrawModels();
    Test_Check(s_draws == MATCH_CATEGORY_COUNT + 1, "the arena page draws the category heads and the bay head");
    Test_Check(s_left_held == 1, "the bay head alone stays with the left console");
}

/**
 * Runs the checks over the size matrix, with a page box that fills the window and with a 4:3 one.
 * @return 0 when every check passed
 */
int main(void) {
    static const unsigned char lighting[24] = {150, 150, 150, 0, 150, 150, 150, 0, 200, 200, 200, 0,
                                               200, 200, 200, 0, 0,   0,   50,  0, 0,   0,   0,   0};
    static const uint32_t sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {1920, 1080}};

    for (int wide = 0; wide < 2; wide++) {
        s_wide_page = wide != 0;
        for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
            s_width = sizes[i][0];
            s_height = sizes[i][1];
            check_window();
        }
    }
    s_width = 0;
    s_height = 0;
    s_draws = 0;
    s_top = MATCH_SCREEN_SCENARIO;
    Menu_DrawModels();
    s_top = UI_SELECT_OWNER_EQUIPMENT;
    Menu_DrawModels();
    Test_Check(s_draws == 0, "a window with no pixel draws no model");
    Test_Check(memcmp(g_menuModelPreviewLighting, lighting, sizeof lighting) == 0,
               "the menu preview lights keep their shading from the bottom right");
    return 0;
}
