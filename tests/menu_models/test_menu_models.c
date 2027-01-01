/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The turning models of the loadout page and of the arena page are drawn through the menu camera laid over the page box.
 * The defect this guards against is a picture that does not lie over its page, which leaves the heads and the items beside
 * the boxes they belong to. The heads stand on a page that stretches, whose box is faked: one that fills the window and a
 * centred 4:3 one. The items stand on a page that keeps its shape, which names the box of its picture itself. The model draw
 * records the projection the fit makes.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "CINEMA/CINEMA.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "MENU/MENU_MODELS.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_FAIL.H"
#include "assets/builtin_art.h"
#include "PORT/PACK_ARMS.H"
#include "PORT/TRIAL_MATCHUP.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "assets/pack_additive.h"
#include "assets/pack_arsenal.h"
#include "assets/pack_cast.h"
#include "assets/pack_plan.h"
#include "motech/status.h"
#include "renderer/r_model.h"
#include "motech/viewport.h"
#include "ui/preview_bay.h"
#include "ui/screens/match_heads.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/pack_screen.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/honors_screens.h"
#include "ui/screens/select_state.h"
#include "ui/screens/console_frame.h"
#include "ui/menu_transition.h"
#include "ui/screens/trial_drawer.h"
#include "ui/screens/trial_matchup.h"
#include "ui/screens/trials_screens.h"
#include "ui/screens/map_preview.h"
#include "ui/ui_screen.h"

#include "../fake_jobs.h"
#include "../test_check.h"

R_ModelState g_selectPreviewState;
PreviewBay g_selectPreviewBay;
Shared_Game g_gameSettings;
Shared_World g_world;
GameSession g_gameSession;
EquipmentScreen *g_equipmentAndResultsScreen;
TrialCatalogue g_trialCatalogue;
s32 g_selectedLevelId;
s32 g_hudReferenceViewportWidth = 320;
s32 g_hudReferenceViewportHeight = 240;
f32 g_menuModelFillColor[5] = {255.0f, 255.0f, 255.0f, 255.0f, 255.0f};
s32 g_menuModelFillEnabled;

/* The one pack weapon, which turns 90 degrees a second from 30 and leans by 10. */
static constexpr uint32_t ARMS_KEY = 0x4F1234;
static const Pack_Weapon s_zapper = {
    .spec = {.preview = {.scale = 2.0f, .yaw = 30.0f, .pitch = -10.0f, .y_offset = 0.5f, .spin_speed = 90.0f}}};
static s32 s_shown = -1; /* the pack weapon the page shows */
static bool s_broken;    /* it does not load */
static int s_arms_draws, s_arms_placed;
static bool s_weapon_draw; /* a pack weapon is being drawn */
static CVector3 s_turn, s_spin, s_scale;

/* The mesh of the cartridge that the loadout page turns, in its own unit: the width it sweeps, its height, and how far its middle
 * stands over its origin. A width of 0 is a mesh that is not loaded. */
static f32 s_mesh_width, s_mesh_height, s_mesh_middle;
static bool s_attack_light; /* the last model was drawn as the attack of a body */
static CVector3 s_item_scale, s_item_position; /* how the last model was drawn */

s32 Equip_PackWeaponShown(s32 player) {
    return player == 0 ? s_shown : -1;
}

const Pack_Weapon *Pack_ArsenalByNumber(int number) {
    Test_Check(number >= PACK_WEAPON_FIRST, "only a pack weapon is asked for");
    return &s_zapper;
}

uint32_t PackArms_MenuModel(s32 number, float *size) {
    Test_Check(number >= PACK_WEAPON_FIRST, "only a pack weapon has a model of its own");
    *size = 2.0f;
    return s_broken ? 0 : ARMS_KEY;
}

/** What the finished trial gave, as the recorder says it. */
static TrialOutcome s_outcome = {.reward = -1};

const TrialOutcome *Achieve_TrialOutcome(void) {
    return &s_outcome;
}

static uint32_t s_width, s_height;
static bool s_wide_page; /* the page box fills the window, else it is the centred 4:3 of it */
static int s_top;
static int s_draws;
static MatchState s_match;
static int s_loads, s_adds, s_refreshes, s_views;
static bool s_waits;     /* the bay holds the glass of an arena that loads */
static bool s_plays;     /* the camera of the arena runs */
static int s_releases;   /* how often the camera of the arena view was let go */
static int s_resets;     /* how often the actors of the world were taken down */
static bool s_camera;    /* a player in play has a camera in the world */
static int s_previews;   /* how often a fighter was loaded */
static bool s_no_model;  /* the world holds no model yet */
static BayFighter s_upper, s_lower, s_right[2]; /* those on the left, and the rivals of a matchup on the right */
static float s_reward_alpha; /* the fade the reward was drawn with */

enum { ARENAS = 30 }; /* more arenas than plans are kept */
static Pack_Arena s_arenas[ARENAS];
static bool s_plan_held[ARENAS]; /* the plans the screens hold */
static int s_removes;

const Pack_Arena *Arenas_Pack(int type, int place) {
    const int index = place;
    (void)type;
    if (index < 0 || index >= ARENAS) {
        return nullptr;
    }
    s_arenas[index] = (Pack_Arena){
        .level = (uint32_t)(PACK_LEVEL_FIRST + 1 + index), .name = "fixture:yard", .directory = "levels/fixture/yard"};
    return &s_arenas[index];
}

/** The arena of a plan key. */
static int plan_index(const char *key) {
    char *end = nullptr;
    const long level = strncmp(key, "plan/", 5) == 0 ? strtol(key + 5, &end, 10) : -1;
    Test_Check(end != nullptr && *end == '\0' && level > PACK_LEVEL_FIRST && level <= PACK_LEVEL_FIRST + ARENAS,
               "a plan has the key of its level");
    return (int)level - PACK_LEVEL_FIRST - 1;
}

MoTechVfs *Geometry_ModelsVfs(void) {
    return nullptr;
}

int Pack_ArenaSolidLoad(MoTechVfs *vfs, const char *directory, Pack_ArenaFile *out, char *why, size_t capacity) {
    (void)vfs;
    (void)why;
    (void)capacity;
    Test_Check(strcmp(directory, "levels/fixture/yard") == 0, "the plan loads the arena of the row");
    *out = (Pack_ArenaFile){0};
    ++s_loads;
    return MOTECH_OK;
}

void Pack_ArenaFree(Pack_ArenaFile *file) {
    (void)file;
}

int Pack_PlanDraw(const Pack_ArenaFile *file, uint8_t *rgba, size_t size) {
    (void)file;
    memset(rgba, 255, size);
    return MOTECH_OK;
}

int UI_ScreenImageAdd(const char *key, const MoTechImage *image) {
    bool *held = &s_plan_held[plan_index(key)];
    Test_Check(image->width == PACK_PLAN_SIDE && image->rgba[0] == 255, "the drawn plan goes to the screens");
    ++s_adds;
    const int status = *held ? MOTECH_ERR_EXISTS : MOTECH_OK;
    *held = true;
    return status;
}

int UI_ScreenImageRemove(const char *key) {
    bool *held = &s_plan_held[plan_index(key)];
    Test_Check(*held, "only a held plan is taken back");
    *held = false;
    ++s_removes;
    return MOTECH_OK;
}

int UI_ScreenRefresh(int owner) {
    Test_Check(owner == MATCH_SCREEN_MAPS || owner == TRIALS_OWNER_CATALOG, "the map page is built again");
    ++s_refreshes;
    return MOTECH_OK;
}

_Noreturn void G_Fatal(const char *format, ...) {
    Test_Check(false, format);
    abort();
}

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

/** The width of the camera's picture in cells. */
enum { PICTURE_COLUMNS = MWUI_PAGE_ROWS * 4 / 3 };

/** A console page keeps its cells square. The camera's picture, 296 cells wide, lands on the page box of the case under
 * test. */
MwuiRect mwui_square_box(MwuiRect page, const MwuiWiden *widen, MwuiCells cells, MwuiHold hold) {
    (void)widen;
    (void)hold;
    return cells.w == (float)PICTURE_COLUMNS ? page_of_window() : mwui_page_box(page, cells);
}

/** The box of the picture of the loadout items: a 4:3 one beside the middle, so it is never the page box. */
static MwuiRect item_picture(void) {
    return (MwuiRect){10.0f, 20.0f, 10.0f + (float)s_height * 0.4f, 20.0f + (float)s_height * 0.3f};
}

/** The picture of the model of the mode: the page box of the case. Where it stands on a window is the test of the page. */
int UI_MatchHeadPicture(float target_w, float target_h, MwuiRect *out) {
    if (!(target_w > 0.0f) || !(target_h > 0.0f)) {
        return MOTECH_ERR_INVALID;
    }
    *out = page_of_window();
    return MOTECH_OK;
}

/** The picture of the trial reward: the page box of the case, as the heads take theirs. */
int UI_ResultsModelPicture(float target_w, float target_h, MwuiRect *out) {
    return UI_MatchHeadPicture(target_w, target_h, out);
}

/** The picture of the head in the bay of the options: the page box of the case, as the heads take theirs. */
int UI_MatchBayHeadPicture(float target_w, float target_h, MwuiRect *out) {
    return UI_MatchHeadPicture(target_w, target_h, out);
}

/** The picture of the emblem of a Gauntlet: the page box of the case, as the heads take theirs. */
int UI_MatchEmblemPicture(float target_w, float target_h, MwuiRect *out) {
    return UI_MatchHeadPicture(target_w, target_h, out);
}

static float s_emblem_share; /* how far the emblem of a Gauntlet is in */

float UI_MatchEmblemShare(void) {
    return s_emblem_share;
}

void Preview_DrawMenuModelItem(MenuModelItem *item);

void Preview_DrawMenuAttackItem(MenuModelItem *item);
void Preview_DrawMenuAttackItem(MenuModelItem *item) {
    Preview_DrawMenuModelItem(item);
    s_attack_light = true;
}

void Preview_DrawMenuPackModel(MenuModelItem *item, uint32_t key, int32_t face) {
    Test_Check(key == ARMS_KEY && face == 0, "a pack weapon is drawn by its key");
    ++s_arms_draws;
    s_weapon_draw = true;
    Preview_DrawMenuModelItem(item);
    s_weapon_draw = false;
}

MwuiCells UI_SelectBagCells(int item) {
    const int row = item / 3;
    return (MwuiCells){(float)(34 * (item - 3 * row)), (float)(34 * row), 34, 34};
}
static int s_career_fighter = 7;
int Honors_Fighter(void) {
    return s_career_fighter;
}
UI_SelectState *UI_SelectStateGet(void) {
    static UI_SelectState state;
    return &state;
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

    s_attack_light = false;
    s_item_scale = item->scale;
    s_item_position = item->position;
    if (s_top == RESULTS_OWNER_PREVIEW) {
        s_reward_alpha = g_menuModelFillEnabled != 0 ? g_menuModelFillColor[3] : -1.0f;
    }
    Test_Check(g_selectPreviewState.preview && g_selectPreviewState.overlay, "a model is drawn in front of the page");
    Test_Check(g_selectPreviewState.solid == (s_top == UI_SELECT_OWNER_EQUIPMENT || s_weapon_draw),
               "only a weapon is drawn solid");
    Test_Check(motech_viewport_embed_project(&g_selectPreviewBay.fit, identity, m) == MOTECH_OK, "the fit folds into the projection");
    const float left = (m[12] - m[0] + 1.0f) * 0.5f * w, right = (m[12] + m[0] + 1.0f) * 0.5f * w;
    const float top = (1.0f - (m[13] + m[5])) * 0.5f * h, bottom = (1.0f - (m[13] - m[5])) * 0.5f * h;
    Test_Check(fabsf(left - page.x0) <= slack && fabsf(right - page.x1) <= slack, "the picture spans the page box across");
    Test_Check(fabsf(top - page.y0) <= slack && fabsf(bottom - page.y1) <= slack, "the picture spans the page box down");
    ++s_draws;
}

int UI_ScreenTop(int layer) {
    return layer == UI_LAYER_MENU ? s_top : 0;
}

static int s_leaving = -1; /* a page off the stack that is still drawn */

int UI_SceneOwner(int layer) {
    (void)layer;
    return s_leaving >= 0 ? s_leaving : s_top;
}

MatchState *Match_StateGet(void) {
    return &s_match;
}

s32 Frontend_InitModelPreviewTransform(StateFrontendInitModelPreviewTransform *preview, s32 modelId, CVector3 scale,
                                       CVector3 position) {
    (void)modelId;
    memcpy(&preview->first, &scale, sizeof preview->first);
    memcpy(&preview->second, &position, sizeof preview->second);
    s_scale = scale;
    ++s_arms_placed;
    return 0;
}

void Frontend_SetPreviewRotation(MenuModelItem *item, CVector3 rotation) {
    (void)item;
    s_turn = rotation;
}

void Frontend_SetPreviewRotationSpeed(MenuModelItem *item, CVector3 speed) {
    (void)item;
    s_spin = speed;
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

static Shared_MenuContext s_context;
void *g_cinemaSequenceState = &s_context;
static s32 s_track;
static int s_loop;
static float s_lens;
static int s_view_width; /* the width of that box on the reference screen */
static TrialsRun s_run;  /* the run of the map of one, whose arena is the one of the mission tree */

TrialsRun *TrialsFlow_Run(void) {
    return &s_run;
}

int TrialsFlow_Level(void) {
    return g_trialCatalogue.selection;
}
static bool s_lower_bay; /* the camera shows in a box of the lower half of the picture, beside its right side */
static BayUnits s_view; /* the box of the camera on the reference screen */

void Cinema_SetLoopMode(int loopMode) {
    s_loop = loopMode;
}

void Cinema_SetResponse(float responseValue) {
    s_lens = responseValue;
}

void Cinema_ClearResponse(void) {
    s_lens = 0.0f;
}

void Cinema_SetViewport(int width, int height, int left, int top) {
    s_view_width = width;
    s_lower_bay = width > 0 && height > 0 && left >= 0 && left + width < g_hudReferenceViewportWidth &&
                  top > g_hudReferenceViewportHeight / 2 && top + height <= g_hudReferenceViewportHeight;
    s_view = (BayUnits){.left = left, .top = top, .width = width, .height = height};
}

void Cinema_ResetViewport(void) {
    s_lower_bay = false;
}

/** Tells whether the camera covers the square of a page with narrow or wide bays, as the page cuts it out. */
static bool over_square_of(int id, bool narrow) {
    MwuiRect square;
    Test_Check(UI_ArenaViewportRect(id, narrow, (float)s_width, (float)s_height, &square) == MOTECH_OK, "the page has the square");
    const BayUnits want = BayView_Cover(square, BayView_Scale((float)s_width, (float)s_height, g_hudReferenceViewportWidth, g_hudReferenceViewportHeight));
    return s_view.left == want.left && s_view.top == want.top && s_view.width == want.width && s_view.height == want.height;
}

/** Tells whether the camera covers the square of a page with narrow bays. */
static bool over_square(int id) {
    return over_square_of(id, true);
}

/** Tells whether the arena covers a share of the width of the window, and less than a unit of the reference screen more on each side. */
static bool covers(float share) {
    const float past = (float)s_view_width - share * (float)g_hudReferenceViewportWidth;
    const float pixel = (float)g_hudReferenceViewportWidth / (float)s_width; /* a bay is whole pixels, so a share is one off at most */
    return past > -pixel && past < 2.0f + pixel;
}

s32 Cinema_IsSequenceActive(void);
s32 Cinema_IsSequenceActive(void) {
    return s_plays;
}

void UI_SceneArenaWaits(bool waits) {
    s_waits = waits;
}

static int s_bounds;            /* how often the page was told where its model turns */
static UI_ModelBound s_bound;   /* what it was told last, with id 0 for no model */
static bool s_no_bound;         /* the model is not there yet */
static const MwuiRect k_turns = {0.25f, 0.25f, 0.5f, 0.75f};

bool Preview_MenuModelBound(const MenuModelItem *item, MwuiRect *out);
bool Preview_MenuModelBound(const MenuModelItem *item, MwuiRect *out) {
    Test_Check(item != nullptr && s_draws == 1, "the room of a model is asked for once it is drawn");
    if (s_no_bound) {
        return false;
    }
    *out = k_turns;
    return true;
}

void UI_SceneModelBound(int layer, const UI_ModelBound *model) {
    Test_Check(layer == UI_LAYER_MENU, "a model stands on the menu");
    s_bound = model != nullptr ? *model : (UI_ModelBound){.id = 0};
    ++s_bounds;
}

void Cinema_ReleaseSequenceContext(void) {
    s_plays = false;
    ++s_releases;
}

void Pools_ResetActorPools(void *players, s32 count) {
    (void)players;
    (void)count;
    s_camera = false;
    ++s_resets;
}

/** As in the game, a player in play takes a camera, and a free seat puts one in play only when it is forced to. */
void Player_InitializePlayerPool(void *menu, s32 count, s32 force_active) {
    (void)menu;
    for (s32 seat = 0; seat < count; seat++) {
        s_camera = s_camera || force_active != 0 || g_gameSettings.playerSettings[seat].enabled != 0;
    }
}

s32 Track_RequestTrackByKey(s32 key) {
    s_track = key;
    s_context.targetD8 = 77; /* the scene of the track, which a running match must not load */
    s_context.resourceDC = 5;
    s_context.pendingTrackId = 1;
    return s_context.targetD8;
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

static s32 s_bust = 7; /* the character whose bust a bay may ask for */

int Menu_LoadLoadoutPreview(struct ModelPreview *model, s32 character, s32 player) {
    Test_Check(model != nullptr && character == s_bust && player >= 0 && player < BAY_CORNERS,
               "a bay loads the fighter of its player at its own place");
    ++s_previews;
    return s_no_model ? MOTECH_ERR_NOT_FOUND : MOTECH_OK;
}

int Fighter_Number(const Shared_PlayerSettingsRecord *record) {
    return record->look != 0 ? PACK_CHARACTER_FIRST + record->look - 1 : record->character;
}

/** A pack character plays on the body of character 7 here, the one the previews of this test load. */
void Fighter_Seat(Shared_PlayerSettingsRecord *record, int number) {
    const bool pack = number >= PACK_CHARACTER_FIRST;
    record->character = (s8)(pack ? 7 : number);
    record->look = (u16)(pack ? number - PACK_CHARACTER_FIRST + 1 : 0);
}

void Menu_ShowTreeFighters(const BayFighter fighters[BAY_CORNERS]) {
    s_upper = fighters[0];
    s_lower = fighters[2];
    s_right[0] = fighters[1];
    s_right[1] = fighters[3];
}

/** Who stands in the corners of the matchup: the seat of each, -1 for a window with no body. */
static int s_corner[BAY_CORNERS] = {-1, -1, -1, -1};

const Shared_PlayerSettingsRecord *Matchup_Fighter(int corner) {
    Test_Check(s_top == TRIALS_OWNER_MATCHUP, "only a matchup is asked who stands in it");
    return s_corner[corner] >= 0 ? &g_gameSettings.playerSettings[s_corner[corner]] : nullptr;
}

void Menu_ShowCareerFighter(BayFighter fighter) {
    Menu_ShowTreeFighters((const BayFighter[BAY_CORNERS]){fighter});
}

void Menu_ReleaseOptionsScene(void) {
}

static bool s_lit = true;     /* the light of the arena is there */
static int s_light_asks;      /* how often it was asked for */
static uint32_t s_light_level;

bool Scene_LightReady(uint32_t level) {
    ++s_light_asks;
    s_light_level = level;
    return s_lit;
}

void Menu_SetOptionsSceneSelection(int key) {
    (void)key;
    Test_Check(s_lit, "no arena loads before its light is there");
    Test_Check(s_camera, "the arena has a camera, also while no seat is taken");
    ++s_views;
}

/** Steps the view and lets a worker finish what it does after each frame. */
static void step_and_work(int frames) {
    for (int frame = 0; frame < frames; frame++) {
        Menu_StepArenaView();
        FakeJobs_Run();
    }
}

/** A pack arena shows its plan once the cursor rested on it, loads it once in a run and asks for no live view. */
static void check_plan(void) {
    s_top = MATCH_SCREEN_MAPS;
    s_match.packed = true;
    s_match.level = -1;
    s_match.entry = MATCH_ENTRY_ARENA;
    s_match.plan[0] = '\0';
    s_views = 0;
    Menu_StepArenaView();
    s_refreshes = 0; /* the window has another size than in the checks before, which builds the page again */
    for (int frame = 1; frame < 19; frame++) {
        Menu_StepArenaView();
    }
    Test_Check(s_loads == 0 && s_jobs.started == 0 && s_match.plan[0] == '\0', "a cursor that moves on loads nothing");
    for (int frame = 0; frame < 30; frame++) {
        Menu_StepArenaView();
        Test_Check(s_match.plan[0] == '\0', "the frames go on while a worker draws the plan");
    }
    Test_Check(s_jobs.started == 1 && s_jobs.waited == 0, "which is asked for once, and nobody waits for it");
    step_and_work(2);
    Test_Check(s_loads == 1 && s_adds == 1 && s_refreshes == 1 && strcmp(s_match.plan, "plan/65") == 0, "one plan is drawn");
    s_match.plan[0] = '\0';
    Menu_StepArenaView();
    Test_Check(s_loads == 1 && s_adds == 2 && s_refreshes == 2 && s_match.plan[0] != '\0', "it is kept for the next visit");
    Test_Check(s_views == 0, "a pack arena asks for no live view");

    /* A walk through more arenas than plans are kept: the longest unused leave, the last ones are there at once. */
    for (int arena = 1; arena <= ARENAS; arena++) {
        s_match.entry = MATCH_ENTRY_ARENA + arena - 1;
        s_match.plan[0] = '\0';
        step_and_work(30);
        Test_Check(plan_index(s_match.plan) == arena - 1 && s_plan_held[arena - 1], "the plan of the row shows");
    }
    int held = 0;
    for (int i = 0; i < ARENAS; i++) {
        held += s_plan_held[i];
    }
    Test_Check(held == 12 && s_removes == ARENAS - 12 && !s_plan_held[0] && s_plan_held[ARENAS - 12], "twelve plans are kept");
    Test_Check(s_loads == ARENAS, "each arena was loaded once");
    s_match.entry = MATCH_ENTRY_ARENA + ARENAS - 12;
    s_match.plan[0] = '\0';
    Menu_StepArenaView();
    Test_Check(s_loads == ARENAS && s_match.plan[0] != '\0', "a kept plan is not drawn again");
    s_match.entry = MATCH_ENTRY_ARENA;
    s_match.plan[0] = '\0';
    step_and_work(30);
    Test_Check(s_loads == ARENAS + 1 && s_plan_held[0] && s_plan_held[ARENAS - 12] && !s_plan_held[ARENAS - 11],
               "a plan that left is drawn again in the place of the longest unused");

    /* A cursor that moves on while a plan is drawn gets the plan of its own arena, and the other one is kept. */
    s_match.entry = MATCH_ENTRY_ARENA + 1;
    s_match.plan[0] = '\0';
    for (int frame = 0; frame < 20; frame++) {
        Menu_StepArenaView();
    }
    Test_Check(s_jobs.run != nullptr, "a worker draws the second arena");
    s_match.entry = MATCH_ENTRY_ARENA + 2;
    step_and_work(30);
    Test_Check(plan_index(s_match.plan) == 2 && s_loads == ARENAS + 3, "the third one shows");
    s_match.entry = MATCH_ENTRY_ARENA + 1;
    s_match.plan[0] = '\0';
    Menu_StepArenaView();
    Test_Check(plan_index(s_match.plan) == 1 && s_loads == ARENAS + 3, "and the second one is there at once");

    /* Packs that are mounted again wait for the worker and drop its plan. */
    s_match.entry = MATCH_ENTRY_ARENA + 3;
    s_match.plan[0] = '\0';
    for (int frame = 0; frame < 20; frame++) {
        Menu_StepArenaView();
    }
    Test_Check(s_jobs.run != nullptr, "a worker draws the fourth arena");
    Menu_DropPlan();
    Test_Check(s_jobs.run == nullptr, "and has let go of the packs");
    s_match.entry = MATCH_ENTRY_ARENA + 1;
    step_and_work(2);
}

/** Steps the arena view and counts the arenas it asks for. */
static int arenas_in(int frames) {
    s_views = 0;
    for (int frame = 0; frame < frames; frame++) {
        Menu_StepArenaView();
    }
    return s_views;
}

/** A page asks for its arena as it opens, and the bay is glass from the frame a cursor moves on until the next arena stands. */
static void check_arena(void) {
    s_top = -1;
    Menu_StepArenaView();
    s_match = (MatchState){.entry = MATCH_ENTRY_ARENA, .level = 1};
    s_top = MATCH_SCREEN_MAPS;
    /* Create Match opens the map page before anybody has a seat. */
    for (size_t seat = 0; seat < sizeof g_gameSettings.playerSettings / sizeof g_gameSettings.playerSettings[0]; seat++) {
        Test_Check(g_gameSettings.playerSettings[seat].enabled == 0, "no seat is taken on the map page");
    }
    Test_Check(arenas_in(2) == 1 && s_waits, "the arena is asked for behind the doors that bring the page");
    Test_Check(arenas_in(3) == 0 && s_waits, "the bay is glass while the arena has no camera");
    s_plays = true;
    Menu_StepArenaView();
    Test_Check(s_waits, "and in the frame that was built before the camera ran");
    Menu_StepArenaView();
    Test_Check(!s_waits, "then the arena stands");
    Test_Check(over_square(MAP_PREVIEW_VIEW), "in the preview beside the map of Create Match");
    s_releases = 0;
    s_match.level = 2;
    Test_Check(arenas_in(20) == 0 && s_releases == 0 && s_waits, "the bay is glass from the frame the cursor moves on");
    Test_Check(arenas_in(1) == 1 && s_releases == 1 && s_waits, "the arena before goes when the next one is asked for");
    s_top = MATCH_SCREEN_MODE;
    Test_Check(arenas_in(1) == 0 && s_releases == 1, "the mode page before the map page keeps the view");
    s_top = MATCH_SCREEN_OPTIONS;
    s_plays = true;
    Test_Check(arenas_in(3) == 0 && !s_waits && over_square(MATCH_VIEW_ARENA), "the arena stands under the options, which give it the whole window");
    s_top = MATCH_SCREEN_MAPS;
    s_match.level = -1;
    Test_Check(arenas_in(30) == 0 && s_releases == 2 && s_waits, "a Gauntlet shows no arena and lets the last one go");
    s_match.level = 1;
    Test_Check(arenas_in(20) == 0 && s_waits, "from there the bay stays glass until the cursor has rested and the arena stands");

    /* The light of an arena is read ahead of its load, and a flick reads none. */
    s_light_asks = 0;
    for (int move = 0; move < 30; move++) {
        s_match.level = 2 + move % 8;
        Test_Check(arenas_in(4) == 0, "a flick loads no arena");
    }
    Test_Check(s_light_asks == 0, "and asks for no light");
    s_lit = false;
    s_match.level = 5;
    Test_Check(arenas_in(200) == 0 && s_waits && s_light_level == 5, "the glass stands while a worker reads the light");
    s_lit = true;
    Test_Check(arenas_in(1) == 1, "and the arena loads in the frame that has it");

    s_top = -1;
    Menu_StepArenaView();
    g_gameSettings.controllerMode = 1;
    g_trialCatalogue.selection = 3;
    g_selectedLevelId = 3;
    /* A second seat is taken, which a one player trial shows nowhere. */
    for (int seat = 0; seat < 2; seat++) {
        g_gameSettings.playerSettings[seat].enabled = 1;
        g_gameSettings.playerSettings[seat].character = 7;
    }
    s_top = TRIALS_OWNER_CATALOG;
    Test_Check(arenas_in(2) == 1, "the mission tree asks for its arena at once");
    Test_Check(s_upper.model != nullptr && s_lower.model == nullptr, "with its fighter in the upper bay alone");
    /* The arena follows the preview, which is 66 cells wide in every shape, while the window changes. */
    static const struct {
        uint32_t w, h;
        int cells;
    } windows[] = {{1440, 1080, 66}, {1920, 1080, 66}, {1080, 1920, 66}, {1920, 1080, 66}};
    for (size_t i = 0; i < sizeof windows / sizeof windows[0]; i++) {
        s_width = windows[i].w;
        s_height = windows[i].h;
        const MwuiRect page = page_of_window();
        const float share = (page.x1 - page.x0) / (float)s_width * (float)windows[i].cells / (float)MWUI_PAGE_COLUMNS;
        Test_Check(arenas_in(1) == 0 && covers(share),
                   "the arena fills its window in the frame after a change of the window");
    }
    s_resets = 0;
    s_top = TRIALS_OWNER_MATCHUP;
    s_corner[0] = 0;
    Test_Check(arenas_in(30) == 0 && s_resets == 0, "the matchup of the trial keeps the arena of the tree");
    Test_Check(s_upper.model != nullptr && s_lower.model == nullptr, "and its fighter, so no bay is empty on the way back");
    s_top = TRIALS_OWNER_CATALOG;
    Test_Check(arenas_in(30) == 0 && s_resets == 0, "and so does the way back");

    /* The options over the tree wear the console, whose bays keep the fighter and the arena of the tree. */
    ConsoleFrame_Set(&(ConsoleFrame){.up = true, .fighters = 1});
    static const int framed[] = {PAUSE_PAGE_OPTIONS, 20002};
    for (size_t i = 0; i < sizeof framed / sizeof framed[0]; i++) {
        s_top = framed[i];
        s_upper = (BayFighter){};
        Test_Check(arenas_in(30) == 0 && s_resets == 0, "the arena of the tree stays under the options");
        Test_Check(s_upper.model != nullptr && s_lower.model == nullptr, "and the fighter stands in the upper bay");
    }
    ConsoleFrame_Set(nullptr);
    s_top = TRIALS_OWNER_CATALOG;
    Test_Check(arenas_in(30) == 0 && s_resets == 0, "back on the tree nothing was taken down");

    /* The two fighters of a trial have a window each on the tree and under its options, and the arena stays loaded in the place of the drawer. */
    s_top = -1;
    Menu_StepArenaView();
    g_gameSettings.controllerMode = 2;
    s_resets = s_releases = 0;
    static const int pair[] = {TRIALS_OWNER_CATALOG, PAUSE_PAGE_OPTIONS, TRIALS_OWNER_CATALOG};
    for (size_t i = 0; i < sizeof pair / sizeof pair[0]; i++) {
        const bool tree = pair[i] == TRIALS_OWNER_CATALOG;
        s_top = pair[i];
        ConsoleFrame_Set(tree ? nullptr : &(ConsoleFrame){.up = true, .fighters = 2});
        s_upper = s_lower = (BayFighter){};
        Test_Check(arenas_in(30) == (i == 0) && s_releases <= 1, "a two player trial asks for its arena once and keeps it");
        Test_Check(UI_SelectStateGet()->narrow_bays && UI_SelectStateGet()->bays == UI_SELECT_BAYS_WIDE, "its fighters fill windows of the width of the cartridge");
        static const uint32_t shapes[][2] = {{1440, 1080}, {1920, 1080}, {3344, 2074}};
        for (size_t s = 0; s < sizeof shapes / sizeof shapes[0]; s++) {
            s_width = shapes[s][0];
            s_height = shapes[s][1];
            Test_Check(arenas_in(1) == 0 && over_square(MAP_PREVIEW_DRAWER_VIEW), "the arena is where the drawer shows it at every shape");
        }
        Test_Check(s_upper.model != nullptr && s_lower.model != nullptr && s_upper.model != s_lower.model, "both fighters stand");
    }
    ConsoleFrame_Set(nullptr);
    memset(g_gameSettings.playerSettings, 0, 2 * sizeof g_gameSettings.playerSettings[0]);
    g_gameSettings.controllerMode = 0;
    s_match = (MatchState){0};
    s_top = -1;
    Menu_StepArenaView();
    Test_Check(!s_waits, "no page, no glass: a paused match has the bay next");
}

static bool s_settled = true; /* the doors of the page have shut */
static int s_slides, s_lands;  /* the cues of the drawer */

bool UI_SceneSettled(int layer) {
    Test_Check(layer == UI_LAYER_MENU, "the menu is asked");
    return s_settled;
}

void UI_SceneRaise(int layer, int events) {
    Test_Check(layer == UI_LAYER_MENU && (events == MWUI_EVENT_SLIDE || events == MWUI_EVENT_LAND), "a drawer sounds its two ends alone");
    s_slides += events == MWUI_EVENT_SLIDE;
    s_lands += events == MWUI_EVENT_LAND;
}

/** Steps the drawer and the arena view some ticks, as the game does. */
static constexpr double TICK = 1.0 / 60.0;
static void tick(int ticks) {
    for (int i = 0; i < ticks; i++) {
        Menu_StepTrialDrawer(TICK);
        Menu_StepArenaView();
    }
}

/** The preview beside one fighter has the arena with no drawer to wait for, and it stays while the drawer slides over the map. That of two shows while the
 * drawer stands with a match, and its glass is shut before and after. */
static void check_trial_drawer(void) {
    static const struct {
        int mode, seats;
    } maps[] = {{1, 1}, {2, 2}, {PLAY_MODE_TRIALS_GRAPH, 1}, {PLAY_MODE_TRIALS_GRAPH, 2}};
    enum { OUT = 12, IN = 10 };
    s_width = 1920;
    s_height = 1080;
    for (int seat = 0; seat < 2; seat++) {
        g_gameSettings.playerSettings[seat].enabled = 1;
        g_gameSettings.playerSettings[seat].character = 7;
    }
    for (size_t m = 0; m < sizeof maps / sizeof maps[0]; m++) {
        s_top = -1;
        TrialDrawer_Shut();
        TrialDrawer_Clear(0.0f);
        tick(1);
        g_gameSettings.controllerMode = (u8)maps[m].mode;
        s_run.seats = maps[m].seats;
        s_top = TRIALS_OWNER_CATALOG;
        const bool pair = maps[m].seats == 2;
        const int square = pair ? MAP_PREVIEW_DRAWER_VIEW : MAP_PREVIEW_VIEW;
        tick(40);
        Test_Check(s_waits && over_square(square), "the arena loads behind the glass of the preview");
        s_plays = true; /* the camera of the arena that was asked for runs */
        tick(3);
        Test_Check(s_waits == pair, "and shows as soon as it runs with no drawer out, but beside two");
        s_refreshes = s_slides = s_lands = 0;
        tick(5);
        Test_Check(s_refreshes == 0 && s_slides == 0, "a map at rest is not built again");

        /* Another stage under the cursor: the glass goes dark at once. */
        g_trialCatalogue.selection++;
        tick(2);
        Test_Check(s_waits && s_refreshes == 0, "another stage shuts the glass");
        tick(40);
        Test_Check(s_waits, "for as long as its camera does not run");
        s_plays = true;
        tick(3);
        Test_Check(s_waits == pair, "until its arena stands");

        TrialDrawer_Show(pair ? TRIAL_DRAWER_MATCH : TRIAL_DRAWER_LIST);
        s_settled = false;
        tick(5);
        Test_Check(s_refreshes == 0 && s_slides == 0, "the doors of the page shut before the drawer moves");
        s_settled = true;
        tick(OUT - 1);
        Test_Check(s_waits == pair, "the arena of two waits until the drawer stands");
        tick(1);
        Test_Check(!s_waits && s_refreshes == OUT && s_slides == 1 && s_lands == 1 && over_square(square),
                   "each tick of a slide builds the page, and the arena stands in the preview");

        ConsoleFrame_Set(&(ConsoleFrame){.up = true, .narrow = true, .fighters = maps[m].seats});
        s_top = PAUSE_PAGE_OPTIONS;
        TrialDrawer_Hide();
        tick(3);
        Test_Check(!s_waits && TrialDrawer_Shows() && s_slides == 1, "a page over the map steps no drawer");
        ConsoleFrame_Set(nullptr);
        s_top = TRIALS_OWNER_CATALOG;
        s_slides = s_lands = 0;
        tick(IN);
        Test_Check(s_waits == pair && s_slides == 1 && s_lands == 1 && !TrialDrawer_Shows(), "back on the map it slides in within 10 ticks");
    }
    s_width = 0; /* a minimized window */
    s_refreshes = 0;
    TrialDrawer_Show(TRIAL_DRAWER_LIST);
    Menu_StepTrialDrawer(TICK);
    Test_Check(s_refreshes == 0, "a minimized window has no page to build");
    s_width = 1920;
    TrialDrawer_Shut();
    memset(g_gameSettings.playerSettings, 0, 2 * sizeof g_gameSettings.playerSettings[0]);
    g_gameSettings.controllerMode = 0;
    g_trialCatalogue.selection = 3;
    s_run = (TrialsRun){0};
    s_top = -1;
    Menu_StepArenaView();
    Test_Check(!s_waits, "no map, no glass");
}

/** The arena of the maps of one fighter is in the preview beside the map, in the lower bay of the options over it and in the middle of the matchup,
 * and that of two in the place of the drawer. One arena stays loaded through all of them. The matchup stands a body in each corner that has
 * one. */
static void check_map_views(void) {
    static const struct {
        int mode, seats;
        UI_SelectBays bays;
    } maps[] = {{1, 1, UI_SELECT_BAYS_RACKED}, {2, 2, UI_SELECT_BAYS_WIDE}, {PLAY_MODE_TRIALS_GRAPH, 1, UI_SELECT_BAYS_WIDE}, {PLAY_MODE_TRIALS_GRAPH, 2, UI_SELECT_BAYS_WIDE}};
    static const struct {
        int page, square;
    } pages[] = {{TRIALS_OWNER_CATALOG, MAP_PREVIEW_VIEW}, {PAUSE_PAGE_OPTIONS, TRIALS_ID_VIEW_LOWER},     {TRIALS_OWNER_CATALOG, MAP_PREVIEW_VIEW},
                 {TRIALS_OWNER_MATCHUP, TRIALS_ID_VIEW_MATCHUP}, {TRIALS_OWNER_CATALOG, MAP_PREVIEW_VIEW}};
    enum { RIVALS = 2, PACK_ARENA = PACK_LEVEL_FIRST };
    s_width = 1920;
    s_height = 1080;
    g_trialCatalogue.selection = 3;
    g_selectedLevelId = 3;
    for (size_t m = 0; m < sizeof maps / sizeof maps[0]; m++) {
        s_top = -1;
        Menu_StepArenaView();
        g_gameSettings.controllerMode = (u8)maps[m].mode;
        s_run.seats = maps[m].seats;
        const bool pair = maps[m].seats == 2;
        for (int seat = 0; seat < 2 + RIVALS; seat++) {
            g_gameSettings.playerSettings[seat].enabled = seat < maps[m].seats;
            g_gameSettings.playerSettings[seat].character = 7;
        }
        s_corner[0] = 0;
        s_corner[1] = 2;
        s_corner[2] = pair ? 1 : -1;
        s_corner[3] = pair ? 3 : -1;
        for (size_t p = 0; p < sizeof pages / sizeof pages[0]; p++) {
            const bool options = pages[p].page == PAUSE_PAGE_OPTIONS, matchup = pages[p].page == TRIALS_OWNER_MATCHUP;
            ConsoleFrame_Set(options ? &(ConsoleFrame){.up = true, .narrow = true, .fighters = maps[m].seats} : nullptr);
            s_top = pages[p].page;
            s_upper = s_lower = s_right[0] = s_right[1] = (BayFighter){};
            Test_Check(arenas_in(p == 0 ? 30 : 1) == (p == 0), "a map asks for its arena once and its pages keep it");
            Test_Check(UI_SelectStateGet()->narrow_bays && UI_SelectStateGet()->bays == (matchup ? UI_SELECT_BAYS_MATCHUP : maps[m].bays), "the fighters stand where the page has them");
            Test_Check(s_upper.model != nullptr && (s_lower.model != nullptr) == pair, "a second fighter stands for two alone");
            Test_Check((s_right[0].model != nullptr) == matchup && (s_right[1].model != nullptr) == (matchup && pair), "and rivals in the matchup alone");
            Test_Check(over_square(pair && !matchup ? (int)MAP_PREVIEW_DRAWER_VIEW : pages[p].square), "the arena fills the square of the page");
        }
        s_top = TRIALS_OWNER_MATCHUP;
        g_selectedLevelId = PACK_ARENA;
        Test_Check(arenas_in(40) == 0 && s_waits, "a pack arena has no camera track, so the glass stands");
        g_selectedLevelId = 3;
    }
    for (int corner = 0; corner < BAY_CORNERS; corner++) {
        s_corner[corner] = -1;
    }
    memset(g_gameSettings.playerSettings, 0, (2 + RIVALS) * sizeof g_gameSettings.playerSettings[0]);
    g_gameSettings.controllerMode = 0;
    s_run = (TrialsRun){0};
    s_top = -1;
    Menu_StepArenaView();
}

/** A match has a larger reference screen than the menus, which get theirs back some frames after a map has opened. The arena fills its
 * square on each of them, in every window and on every page that shows one. */
static void check_reference_screen(void) {
    static const s32 screens[][2] = {{480, 360}, {284, 222}, {480, 240}, {284, 222}};
    static const uint32_t windows[][2] = {{3140, 2074}, {1920, 1080}, {1440, 1080}, {2560, 1080}};
    static const struct {
        int page, square;
        bool narrow;
    } pages[] = {{TRIALS_OWNER_CATALOG, MAP_PREVIEW_VIEW, true},
                 {TRIALS_OWNER_MATCHUP, TRIALS_ID_VIEW_MATCHUP, true},
                 {MATCH_SCREEN_MAPS, MAP_PREVIEW_VIEW, false}};
    const s32 width = g_hudReferenceViewportWidth, height = g_hudReferenceViewportHeight;
    for (size_t w = 0; w < sizeof windows / sizeof windows[0]; w++) {
        s_width = windows[w][0];
        s_height = windows[w][1];
        for (size_t p = 0; p < sizeof pages / sizeof pages[0]; p++) {
            s_top = pages[p].page;
            for (size_t i = 0; i < sizeof screens / sizeof screens[0]; i++) {
                g_hudReferenceViewportWidth = screens[i][0];
                g_hudReferenceViewportHeight = screens[i][1];
                Menu_StepArenaView();
                Test_Check(over_square_of(pages[p].square, pages[p].narrow), "the arena fills its square on the reference screen in use");
            }
        }
    }
    g_hudReferenceViewportWidth = width;
    g_hudReferenceViewportHeight = height;
    s_top = -1;
    Menu_StepArenaView();
}

/** The page of a content pack has no bays.Over the options of a map and of a paused match it takes the fighters, the arena and the
 * flight down, and the options bring them back. */
static void check_pack_page(void) {
    s_top = -1;
    Menu_StepArenaView();
    g_gameSettings.controllerMode = 1;
    s_run.seats = 1;
    g_gameSettings.playerSettings[0].enabled = 1;
    g_gameSettings.playerSettings[0].character = 7;
    ConsoleFrame_Set(&(ConsoleFrame){.up = true, .narrow = true, .fighters = 1});
    for (int paused = 0; paused < 2; paused++) {
        if (paused) {
            Menu_ShowPauseFighter(&g_gameSettings.playerSettings[0]);
        }
        for (int visit = 0; visit < 2; visit++) {
            s_top = PAUSE_PAGE_OPTIONS;
            (void)arenas_in(30);
            Test_Check(s_upper.model != nullptr, "the options show the fighter");
            s_top = PACK_SCREEN_OWNER;
            s_draws = 0;
            Test_Check(arenas_in(30) == 0 && s_upper.model == nullptr && s_lower.model == nullptr, "the page of a pack shows none");
            Menu_DrawModels();
            Test_Check(s_draws == 0, "and no model");
        }
    }
    Menu_ShowPauseFighter(nullptr);
    ConsoleFrame_Set(nullptr);
    memset(g_gameSettings.playerSettings, 0, sizeof g_gameSettings.playerSettings[0]);
    g_gameSettings.controllerMode = 0;
    s_run = (TrialsRun){0};
    s_top = -1;
    Menu_StepArenaView();
}

/** CAREER STATS stands its fighter in the upper bay of a scene of its own, with no arena, and takes both down as it closes. */
static void check_career(void) {
    s_top = -1;
    Menu_StepArenaView();
    s_resets = s_releases = 0;
    s_upper = s_lower = (BayFighter){};
    s_top = HONORS_OWNER_CAREER;
    Test_Check(arenas_in(30) == 0 && s_resets == 1, "the page opens a scene for the camera and asks for no arena");
    Test_Check(s_upper.model != nullptr && s_lower.model == nullptr && s_upper.pack == 0 && !UI_SelectStateGet()->narrow_bays && UI_SelectStateGet()->bays == UI_SELECT_BAYS_RACKED,
               "one fighter stands in it");
    s_career_fighter = PACK_CHARACTER_FIRST;
    Test_Check(arenas_in(2) == 0 && s_upper.model != nullptr && s_upper.pack == PACK_CHARACTER_FIRST && s_resets == 1,
               "another player brings another fighter into the same scene");
    s_career_fighter = 7;
    s_top = HONORS_OWNER_HUB;
    s_leaving = HONORS_OWNER_CAREER;
    Test_Check(arenas_in(4) == 0 && s_upper.model != nullptr && s_resets == 1, "the fighter stands while the doors carry the page out");
    s_top = s_leaving = -1;
    Menu_StepArenaView();
    Test_Check(s_upper.model == nullptr, "and goes with the page");
    const int closed = s_resets;
    s_top = HONORS_OWNER_CAREER;
    Test_Check(arenas_in(1) == 0 && s_resets == closed + 1, "whose scene closed, so the next visit opens one again");
    s_top = -1;
    Menu_StepArenaView();
}

/** The options over a paused match show the fighter of the player who paused, and nothing of the match is taken down for it. */
static void check_pause(void) {
    Shared_PlayerSettingsRecord *player = &g_gameSettings.playerSettings[1];
    s_top = -1;
    Menu_StepArenaView(); /* the match starts with every view closed */
    s_resets = s_previews = s_views = 0;
    player->character = 7;
    Menu_ShowPauseFighter(player);
    s_top = PAUSE_SCREEN_ROOT;
    Menu_StepArenaView();
    Test_Check(s_upper.model == nullptr && s_previews == 0, "the pause bay itself has no fighter");
    s_top = PAUSE_PAGE_OPTIONS;
    s_no_model = true;
    Menu_StepArenaView();
    Test_Check(s_upper.model == nullptr && s_previews == 1, "a model that is not there leaves the bay empty");
    s_no_model = false;
    for (int frame = 0; frame < 3 * 30; frame++) {
        Menu_StepArenaView();
    }
    Test_Check(s_upper.model != nullptr && s_upper.pack == 0 && s_lower.model == nullptr && s_previews == 2,
               "the fighter is asked for until it is there, and loaded once");
    player->character = 1;
    s_bust = 1;
    Menu_StepArenaView();
    Menu_StepArenaView();
    Test_Check(s_upper.model != nullptr && s_previews == 3, "another character in the seat brings its own bust, once");
    s_bust = 7;
    player->look = 1;
    Menu_StepArenaView();
    Test_Check(s_upper.pack == PACK_CHARACTER_FIRST, "a pack character shows its own look");
    static const int bare[] = {PAUSE_SCREEN_ROOT, PAUSE_SCREEN_QUIT, PAUSE_SCREEN_SKIP, -1};
    for (size_t i = 0; i < sizeof bare / sizeof bare[0]; i++) {
        s_top = PAUSE_PAGE_OPTIONS;
        Menu_StepArenaView();
        Test_Check(s_upper.model != nullptr, "the fighter is back on an options page");
        s_top = bare[i];
        Menu_StepArenaView();
        Test_Check(s_upper.model == nullptr, "a screen with no console shows no fighter");
    }
    s_top = PAUSE_PAGE_OPTIONS;
    Menu_StepArenaView();
    Menu_ShowPauseFighter(nullptr);
    Test_Check(s_upper.model == nullptr, "the end of the pause lets the fighter go at once");
    Test_Check(s_resets == 0 && s_views == 0, "the paused match keeps its actors and its scene");
    memset(player, 0, sizeof *player);
}

/** Moves the camera as the track does. */
static void fly(GameplayCamera *camera) {
    camera->lensFlareInputOne = camera->lensFlareInputTwo = 9.0f;
    camera->floorSampleX = camera->floorSampleY = camera->floorSampleZ = 900.0f;
    camera->farPlane = 1.0f;
    camera->floorPoly = nullptr;
}

/** Tells whether two cameras stand at one place and look one way as far. */
static bool same_place(const GameplayCamera *a, const GameplayCamera *b) {
    const bool looks = a->lensFlareInputOne == b->lensFlareInputOne && a->lensFlareInputTwo == b->lensFlareInputTwo;
    const bool stands = a->floorSampleX == b->floorSampleX && a->floorSampleY == b->floorSampleY && a->floorSampleZ == b->floorSampleZ;
    return looks && stands && a->farPlane == b->farPlane && a->floorPoly == b->floorPoly;
}

/** The options over a paused match fly its camera through the level in the lower bay, and give it back where it stood. */
static void check_flight(void) {
    static GameplayCamera camera;
    static int polygon;
    const GameplayCamera stood = {.lensFlareInputOne = 1.0f, .lensFlareInputTwo = 2.0f, .floorSampleX = 3.0f, .floorSampleY = 4.0f,
                                  .floorSampleZ = 5.0f, .farPlane = 6.0f, .floorPoly = &polygon};
    camera = stood;
    g_gameSession.players->active.head = &camera;
    g_selectedLevelId = 7;
    s_track = 0;
    ConsoleFrame_Set(&(ConsoleFrame){.up = true, .narrow = true, .fighters = 1}); /* as G_PauseOpen does */
    Menu_ShowPauseFighter(&g_gameSettings.playerSettings[1]);
    g_gameSettings.playerSettings[1].character = 7;
    s_top = PAUSE_SCREEN_ROOT;
    Menu_StepArenaView();
    Test_Check(s_track == 0, "the pause bay shows the match where it stopped");
    s_top = PAUSE_PAGE_OPTIONS;
    Menu_StepArenaView();
    Test_Check(s_track == 601 + 7 && s_loop == 1 && s_lens == 45.0f, "the options fly the track of the level in a loop, with the lens of the menus");
    Test_Check(s_lower_bay, "the flight fills the lower bay alone");
    Test_Check(UI_SelectStateGet()->narrow_bays, "the fighter stands in a narrow bay");
    static const uint32_t shapes[][2] = {{1440, 1080}, {1920, 1080}, {3344, 2074}, {2560, 1080}, {1920, 1080}};
    for (size_t i = 0; i < sizeof shapes / sizeof shapes[0]; i++) {
        s_width = shapes[i][0];
        s_height = shapes[i][1];
        Menu_StepArenaView();
        const MwuiRect page = page_of_window();
        const float share = (page.x1 - page.x0) / (float)s_width * 66.0f / (float)MWUI_PAGE_COLUMNS;
        Test_Check(covers(share), "the flight is as wide as the narrow bay in every window");
    }
    Test_Check(s_context.targetD8 == -1 && s_context.pendingTrackId == 0 && s_context.resourceDC == 5,
               "the track loads, and neither a scene nor a reset of the players with it");
    s_track = 0;
    const int releases = s_releases;
    static const int pages[] = {20002, 20005, 20028, PAUSE_PAGE_OPTIONS};
    for (size_t i = 0; i < sizeof pages / sizeof pages[0]; i++) {
        fly(&camera);
        s_top = pages[i];
        Menu_StepArenaView();
    }
    Test_Check(s_track == 0 && s_releases == releases && camera.floorSampleX == 900.0f, "it flies on from page to page and starts once");
    s_top = PAUSE_SCREEN_ROOT;
    Menu_StepArenaView();
    Test_Check(s_releases == releases + 1 && s_context.resourceDC == -1 && s_loop == 0 && s_lens == 0.0f && !s_lower_bay,
               "Back to the bay ends the flight");
    Test_Check(same_place(&camera, &stood), "and the match shows from where it stopped");

    s_top = PAUSE_PAGE_OPTIONS;
    Menu_StepArenaView();
    fly(&camera);
    Menu_ShowPauseFighter(nullptr);
    Test_Check(s_track == 608 && s_loop == 0 && same_place(&camera, &stood), "the end of the pause ends the flight");

    Menu_ShowPauseFighter(&g_gameSettings.playerSettings[1]);
    Menu_StepArenaView();
    fly(&camera);
    g_gameSession.players->active.head = nullptr;
    Menu_ShowPauseFighter(nullptr);
    Test_Check(camera.floorSampleX == 900.0f && s_loop == 0, "a match torn down takes its camera along");
    ConsoleFrame_Set(nullptr);

    g_gameSession.players->active.head = &camera;
    g_selectedLevelId = PACK_LEVEL_FIRST;
    s_track = 0;
    Menu_ShowPauseFighter(&g_gameSettings.playerSettings[1]);
    Menu_StepArenaView();
    Test_Check(s_track == 0, "a pack arena has no track and its match stands in the bay");
    Menu_ShowPauseFighter(nullptr);
    g_gameSession.players->active.head = nullptr;
    g_selectedLevelId = 0;
    memset(&g_gameSettings.playerSettings[1], 0, sizeof g_gameSettings.playerSettings[1]);
}

bool Preview_MenuModelSize(const MenuModelItem *item, f32 *width, f32 *height, f32 *middle);
bool Preview_MenuModelSize(const MenuModelItem *item, f32 *width, f32 *height, f32 *middle) {
    if (!(s_mesh_width > 0.0f)) {
        return false;
    }
    *width = item->scale.x * s_mesh_width;
    *height = item->scale.y * s_mesh_height;
    *middle = item->scale.y * s_mesh_middle;
    return true;
}

/**
 * Draws the item of every seat of the loadout page and checks how large it stands, where its middle is and under which light.
 * @param width The width it has to sweep, in the units of the menu camera.
 * @param height The height it has to have.
 * @param attack True for the attack of a body, whose middle stands on the row of its seat and which has the light of one. Any other
 * model has its origin there.
 */
static void check_framed(float width, float height, bool attack) {
    static const float rows[SELECT_CORNERS] = {28.0f, 12.0f, -3.0f, -18.0f};
    static EquipmentScreen equipment;
    EquipmentScreen *const open = g_equipmentAndResultsScreen; /* the page of the other checks */
    for (int seat = 0; seat < SELECT_CORNERS; seat++) {
        equipment = (EquipmentScreen){0};
        equipment.panels[seat] = (EquipmentPanel){.state = EQUIP_PANEL_CHOOSING, .mode = EQUIP_MODE_FIXED};
        g_equipmentAndResultsScreen = &equipment;
        Menu_PlaceLoadoutItem((struct MenuModelItem *)(void *)equipment.badges[seat], seat);
        for (int frame = 0; frame < 2; frame++) {
            s_draws = 0;
            Menu_DrawModels();
            const float middle = s_item_position.y + (attack ? s_item_scale.y * s_mesh_middle : 0.0f);
            Test_Check(s_draws == 1, "the fixed kit of the seat is drawn");
            Test_Check(fabsf(s_item_scale.x * s_mesh_width - width) < 1e-3f, "its weapon stands at its width, at every frame");
            Test_Check(fabsf(s_item_scale.y * s_mesh_height - height) < 1e-3f, "and at its height");
            Test_Check(s_item_scale.x == s_item_scale.y && s_item_scale.y == s_item_scale.z, "and keeps its shape");
            Test_Check(fabsf(middle - rows[seat]) < 1e-3f && s_item_position.z == -100.0f, "on the row of its seat");
            Test_Check(s_attack_light == attack, "only the attack of a body has the light of one");
        }
    }
    g_equipmentAndResultsScreen = open;
}

/**
 * The claw of the Raptor and the bite of the Mites are made in a unit about 33 times that of the guns, which the reward page shows by its
 * scales of 0.3 and 0.009. At the one scale of the guns they were specks. Fitted by its longest side into a square, a long and thin
 * claw stayed half as tall as its room. An attack takes a box twice as wide as it is tall. A gun keeps the scale of the cartridge.
 */
static void check_item_sizes(void) {
    static const struct {
        float width, height, middle, wide, tall; /* the mesh, and the size it has to stand at */
    } attacks[] = {{149.0f, 75.0f, 40.0f, 25.82667f, 13.0f},  /* the shape of the claw: twice as long as it was */
                   {300.0f, 60.0f, 10.0f, 26.0f, 5.2f},       /* longer still: the width stops it */
                   {110.0f, 100.0f, 83.0f, 14.3f, 13.0f},     /* compact: its height stops it */
                   {20.0f, 200.0f, -20.0f, 1.3f, 13.0f},      /* upright */
                   {1.0f, 0.0f, 0.0f, 26.0f, 0.0f}};          /* flat */
    static const struct {
        float width, height;
    } guns[] = {{3700.0f, 900.0f}, {1900.0f, 700.0f}, {940.0f, 300.0f}, {500.0f, 940.0f}};
    s_top = UI_SELECT_OWNER_EQUIPMENT;
    for (size_t i = 0; i < sizeof attacks / sizeof attacks[0]; i++) {
        s_mesh_width = attacks[i].width;
        s_mesh_height = attacks[i].height;
        s_mesh_middle = attacks[i].middle;
        check_framed(attacks[i].wide, attacks[i].tall, true);
    }
    for (size_t i = 0; i < sizeof guns / sizeof guns[0]; i++) {
        s_mesh_width = guns[i].width;
        s_mesh_height = guns[i].height;
        s_mesh_middle = 200.0f;
        check_framed(0.0035f * guns[i].width, 0.0035f * guns[i].height, false);
    }
    s_mesh_width = s_mesh_height = s_mesh_middle = 0.0f;
    check_framed(0.0f, 0.0f, false);
    Test_Check(s_item_scale.x == 0.0035f, "a mesh that is not loaded yet is not measured");
}

/** Draws the item of the one player who chooses a loadout, and the model of the mode on the pages that have one. */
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
    equipment.panels[1] = (EquipmentPanel){.state = EQUIP_PANEL_CHOOSING, .mode = EQUIP_MODE_FREE};
    s_draws = 0;
    Menu_DrawModels();
    Test_Check(s_draws == 1, "one item turns, that of the player whose turn it is");
    equipment.panels[0].mode = EQUIP_MODE_FIXED;
    equipment.panels[0].selection = UI_SELECT_EQUIP_COLUMNS;
    s_draws = 0;
    Menu_DrawModels();
    Test_Check(s_draws == 1, "a fixed kit turns its own weapon");
    equipment.panels[0] = (EquipmentPanel){.state = EQUIP_PANEL_CHOOSING, .mode = EQUIP_MODE_FREE};
    equipment.panels[1] = (EquipmentPanel){0};

    /* The mode page stands the model of the mode on its glass and the options in their upper bay, and a mode of code/modes has none. */
    for (int page = 0; page < 2; page++) {
        s_top = page == 0 ? MATCH_SCREEN_MODE : MATCH_SCREEN_OPTIONS;
        Menu_StepArenaView();
        for (int model = -1; model <= MATCH_MODELS; model++) {
            s_match.mode.model = page == 0 ? model : -1;
            s_match.options.model = page == 1 ? model : -1;
            s_draws = 0;
            Menu_DrawModels();
            const bool drawn = model >= 0 && model < MATCH_MODELS;
            Test_Check(s_draws == drawn, "a page draws the model of its mode alone");
            Test_Check(page == 1 || (s_bound.id == (drawn ? MATCH_ROW_MODE : 0) && (!drawn || memcmp(&s_bound.box, &k_turns, sizeof k_turns) == 0)),
                       "the mode page learns where its model turns, and that a mode has none");
        }
    }
    s_match.mode.model = s_match.options.model = 0;
    s_top = MATCH_SCREEN_MODE;
    s_no_bound = true;
    s_draws = 0;
    Menu_DrawModels();
    Test_Check(s_draws == 1 && s_bound.id == 0, "a model that is not there yet has no room");
    s_no_bound = false;
    const int bounds = s_bounds;
    s_top = MATCH_SCREEN_MAPS;
    Menu_StepArenaView();
    s_draws = 0;
    Menu_DrawModels();
    Test_Check(s_draws == 0 && s_bounds == bounds, "the map page draws none before the emblem of the mode comes in, and names no choice for one");

    /* RANDOM and GAUNTLET stand the model of the mode in the lower window, once its fade has started. The page keeps it out for an arena. */
    static const float shares[] = {0.0f, 0.5f, 1.0f};
    for (size_t i = 0; i < sizeof shares / sizeof shares[0]; i++) {
        for (int model = -1; model <= MATCH_MODELS; model++) {
            s_emblem_share = shares[i];
            s_match.mode.model = model;
            s_draws = 0;
            Menu_DrawModels();
            Test_Check(s_draws == (shares[i] > 0.0f && model >= 0 && model < MATCH_MODELS), "the emblem is the model of the mode alone");
            Test_Check(g_menuModelFillEnabled == 0, "and leaves no fade for other models");
        }
    }
    s_match.mode.model = 0;
    s_emblem_share = 0.0f;
}

/** The trial results turn the reward of the trial, which fades in and holds. A trial that gave nothing draws no model. */
static void check_reward(void) {
    s_top = RESULTS_OWNER_PREVIEW;
    s_draws = 0;
    s_outcome = (TrialOutcome){.serial = 1, .reward = -1};
    Menu_DrawModels();
    Test_Check(s_draws == 0, "no reward, no model");
    s_outcome = (TrialOutcome){.serial = 2, .reward = 5002};
    Menu_DrawModels();
    Test_Check(s_draws == 1 && s_reward_alpha == 10.0f, "a new reward starts faint");
    Menu_DrawModels();
    Test_Check(s_reward_alpha == 12.0f, "and fades in by the frame");
    for (int frame = 0; frame < 100; frame++) {
        Menu_DrawModels();
    }
    Test_Check(s_reward_alpha == 150.0f && g_menuModelFillEnabled == 0 && g_menuModelFillColor[3] == 255.0f,
               "it holds there, and leaves no fade for other models");
    s_outcome.serial = 3;
    Menu_DrawModels();
    Test_Check(s_reward_alpha == 10.0f, "the next trial fades its reward in again");
    s_outcome = (TrialOutcome){.reward = -1};
}

/** A pack weapon turns on the loadout page and as a reward by its menu preview, placed once for each weapon shown. */
static void check_arms(void) {
    s_top = UI_SELECT_OWNER_EQUIPMENT;
    s_shown = PACK_WEAPON_FIRST;
    s_arms_draws = s_arms_placed = 0;
    Menu_DrawModels();
    Test_Check(s_arms_draws == 1 && s_arms_placed == 1, "the row shows the pack weapon");
    Test_Check(s_scale.x == 13.0f && s_turn.x == -10.0f && s_turn.y == 30.0f, "in the size, the lean and the turn of its preview");
    Test_Check(fabsf(s_spin.y * (f32)GAME_AUTHORED_HZ - s_zapper.spec.preview.spin_speed) < 1e-3f,
               "and it turns by the degrees a second its pack names, over the authored frames of a second");
    Menu_DrawModels();
    Test_Check(s_arms_draws == 2 && s_arms_placed == 1, "it turns on without being placed again");
    s_shown = PACK_WEAPON_FIRST + 1;
    Menu_DrawModels();
    Test_Check(s_arms_placed == 2, "the next weapon starts afresh");
    s_broken = true;
    Menu_DrawModels();
    Test_Check(s_arms_draws == 3, "one that does not load draws nothing");
    s_broken = false;
    s_shown = -1;

    s_top = RESULTS_OWNER_PREVIEW;
    s_outcome = (TrialOutcome){.serial = 9, .reward = -1, .pack_weapon = PACK_WEAPON_FIRST};
    Menu_DrawModels();
    Test_Check(s_arms_draws == 4 && s_scale.x == 60.0f, "a reward fills its page");
    s_outcome = (TrialOutcome){.reward = -1};
}

/**
 * Runs the checks over the size matrix, with a page box that fills the window and with a 4:3 one.
 * @return 0 when every check passed
 */
int main(void) {
    static const uint32_t sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {1920, 1080}};

    for (int wide = 0; wide < 2; wide++) {
        s_wide_page = wide != 0;
        for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
            s_width = sizes[i][0];
            s_height = sizes[i][1];
            check_window();
            check_reward();
        }
    }
    check_item_sizes();
    check_arms();
    check_plan();
    check_arena();
    check_trial_drawer();
    check_map_views();
    check_reference_screen();
    check_pack_page();
    check_career();
    check_pause();
    check_flight();
    s_match = (MatchState){0};
    static const uint32_t empty[][2] = {{0, 0}, {0, 1999}, {20000, 0}};
    for (size_t i = 0; i < sizeof empty / sizeof empty[0]; i++) {
        s_width = empty[i][0];
        s_height = empty[i][1];
        s_draws = 0;
        s_top = MATCH_SCREEN_MODE;
        Menu_DrawModels();
        s_top = UI_SELECT_OWNER_EQUIPMENT;
        Menu_DrawModels();
        Test_Check(s_draws == 0, "a window with no pixel on a side draws no model");
    }
    return 0;
}
