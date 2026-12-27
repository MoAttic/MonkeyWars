/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_character_bays.c
 * @brief Character select draws a portrait in the bay of every seated player, loads it from the roster table and names it.
 */
#include <math.h>
#include <stdarg.h>
#include <string.h>

#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_FAIL.H"
#include "assets/pack_cast.h"
#include "motech/status.h"
#include "renderer/r_model.h"
#include "test_check.h"
#include "ui/bay_fit.h"
#include "ui/screens/select_state.h"
#include "ui/ui_screen.h"

enum { TARGET_W = 1920, TARGET_H = 1080, GRID_W = 320, GRID_H = 240 };

extern R_ModelState g_selectPreviewState;
extern MoTechSubViewportFit g_selectPreviewFit;

void *g_characterSelectionMenu;
EquipmentScreen *g_equipmentAndResultsScreen;
Shared_Game g_gameSettings;
s32 g_hudReferenceViewportWidth = GRID_W;
s32 g_hudReferenceViewportHeight = GRID_H;
s32 g_menuModelFillEnabled;
f32 g_menuModelFillColor[5];

static int s_top;
static int s_view; /* the id of the first player's box on the page the bays were asked of */
static int s_fills;
static int s_clears;
static int s_portraits;
static int s_loads;
static bool s_model_missing;
static MwuiRect s_fill[UI_SELECT_PLAYERS];

/** One portrait as the preview drawer saw it. */
static struct {
    const ModelPreview *model;
    R_ModelState state;
    MoTechSubViewportFit fit;
    s32 fill;
    int clears;
} s_portrait[UI_SELECT_PLAYERS];

/** The last model the loader asked for. */
static struct Load {
    s32 kind, character, model, extra;
    CVector3 scale, position;
    f32 angle;
    s32 pitch;
} s_load;

/** The bay of a player in target pixels. */
static MwuiRect bay_of(int player) {
    const float x = player % 2 ? 1255.0f : 332.0f, y = player / 2 ? 628.0f : 60.0f;
    return (MwuiRect){x, y, x + 332.0f, y + 400.0f};
}

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    abort();
}

int UI_ScreenTop(int layer) {
    return layer == UI_LAYER_MENU ? s_top : -1;
}

int UI_SelectViewportRect(int node_id, float target_w, float target_h, MwuiRect *out) {
    Test_Check(target_w == (float)TARGET_W && target_h == (float)TARGET_H, "the bays are asked for at the target size");
    static const int first[] = {UI_SELECT_ID_TREE_VIEW, UI_SELECT_ID_EQUIP_VIEW, UI_SELECT_ID_CHARACTER_VIEW};
    for (size_t i = 0; i < sizeof first / sizeof first[0]; i++) {
        if (node_id >= first[i] && node_id < first[i] + UI_SELECT_PLAYERS) {
            s_view = first[i];
            *out = bay_of(node_id - first[i]);
            return MOTECH_OK;
        }
    }
    return MOTECH_ERR_NOT_FOUND;
}

void Hud_TargetSize(uint32_t *width, uint32_t *height) {
    *width = TARGET_W;
    *height = TARGET_H;
}

void Hud_Fill(float x0, float y0, float x1, float y1, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    Test_Check(s_fills < UI_SELECT_PLAYERS && s_portraits == 0, "every bay is filled before the first portrait");
    Test_Check(r == 0 && g == 0 && b == 0 && a == 255, "a bay is opaque black behind its portrait");
    s_fill[s_fills++] = (MwuiRect){x0, y0, x1, y1};
}

void Hud_DepthClear(void) {
    s_clears++;
}

/** The line and the panel the last bust was measured on, and whether its model is there. */
static f32 s_axis, s_panel;
static bool s_no_shape;

bool Preview_Measure(ModelPreview *self, f32 axis, f32 panel) {
    (void)self;
    s_axis = axis;
    s_panel = panel;
    return !s_no_shape;
}

void Preview_DrawModelPreview(ModelPreview *self) {
    Test_Check(s_portraits < UI_SELECT_PLAYERS, "no more portraits than players");
    s_portrait[s_portraits].model = self;
    s_portrait[s_portraits].state = g_selectPreviewState;
    s_portrait[s_portraits].fit = g_selectPreviewFit;
    s_portrait[s_portraits].fill = g_menuModelFillEnabled;
    s_portrait[s_portraits].clears = s_clears;
    s_portraits++;
}

void *Preview_InitModelPreview(ModelPreview *self, s32 id, s32 modelKind, s32 previewModelId, s32 extra, CVector3 position,
                               CVector3 facing, f32 scale, s32 pitchDegrees) {
    s_loads++;
    s_load = (struct Load){.kind = id,
                           .character = modelKind,
                           .model = previewModelId,
                           .extra = extra,
                           .scale = position,
                           .position = facing,
                           .angle = scale,
                           .pitch = pitchDegrees};
    return s_model_missing ? NULL : &self->copy4;
}

/** The pack characters drawn since the last reset, with the preview state each was drawn under. */
static struct {
    int count, number, seat;
    R_ModelState state;
} s_looks;

static int s_resting; /* the pack character whose look is not there yet, 0 for none */
static int s_left[UI_SELECT_PLAYERS]; /* how often each bay took a pose down */
static UI_SelectState s_select;
static int s_refreshes;

UI_SelectState *UI_SelectStateGet(void) {
    return &s_select;
}

/* The page is built again and takes over which bays wait, as G_SelectSnapshot does. */
int UI_ScreenRefresh(int owner) {
    Test_Check(owner == s_top && s_fills == 0, "the page is built again before a bay is drawn");
    s_refreshes++;
    for (int i = 0; i < UI_SELECT_PLAYERS; i++) {
        s_select.waiting[i] = Menu_BayWaits(i);
    }
    return MOTECH_OK;
}

bool Fighter_Ready(int number) {
    return number != s_resting;
}

bool Fighter_PortraitReady(int number, int seat) {
    (void)seat;
    return number != s_resting;
}

void Fighter_LeavePortrait(int seat) {
    s_left[seat]++;
}

void Fighter_DrawPortrait(int number, int seat) {
    s_looks.count++;
    s_looks.number = number;
    s_looks.seat = seat;
    s_looks.state = g_selectPreviewState;
}

/** Clears what the fakes counted. */
static void reset(void) {
    s_fills = s_clears = s_portraits = s_loads = 0;
    s_looks.count = 0;
}

/** Gives a model the loader never saw the shape of a bust, with a head of a size. */
static void frame(ModelPreview *model, float head) {
    model->shape = (PortraitShape){.top = 0.1f, .chin = 0.1f + 0.1f * head, .floor = 0.5f, .middle = 0.17f, .width = 0.06f * head};
}

/** A seat with a pack character draws its look into its bay, on the character page and on the loadout page. */
static void check_looks(void) {
    static SelectionScreenState menu;
    static EquipmentScreen loadout;
    menu.phase = 3;
    menu.players[1].selectionState = 1;
    menu.players[1].kind = MENU_KIND_PACK + PACK_CHARACTER_FIRST;
    g_characterSelectionMenu = &menu;
    s_top = UI_SELECT_OWNER_CHARACTER;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_looks.count == 1 && s_looks.number == PACK_CHARACTER_FIRST && s_looks.seat == 1 && s_portraits == 0 &&
                   s_fills == 1 && s_looks.state.preview && s_looks.state.owner == 2 && s_looks.state.scissor.enabled,
               "a pack character is drawn from its look into the bay of its seat");
    Test_Check(!Menu_BayWaits(1), "and waits for nothing");

    /* The next look loads: the one before him stands in the bay until then, also when the cursor moves on again. */
    static const int next[] = {PACK_CHARACTER_FIRST + 1, PACK_CHARACTER_FIRST + 2};
    s_left[1] = s_refreshes = 0;
    for (int i = 0; i < 2; i++) {
        menu.players[1].kind = MENU_KIND_PACK + next[i];
        s_resting = next[i];
        reset();
        Menu_DrawCharacterPreviews(true);
        Test_Check(s_looks.count == 1 && s_looks.number == PACK_CHARACTER_FIRST && s_fills == 1 && !Menu_BayWaits(1) &&
                       s_refreshes == 0 && s_left[1] == 0,
                   "a bay keeps its fighter while the next one loads");
    }
    s_resting = 0;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_looks.count == 1 && s_looks.number == next[1] && s_left[1] == 1 && s_refreshes == 0,
               "the next one stands in the frame he is ready, and the one before him leaves");

    /* From a fighter of the cartridge to a look that loads, and back. */
    menu.players[1].kind = g_frontendKeyEntries[0].key;
    frame(&menu.players[1].model, 1.0f);
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_looks.count == 0 && s_portraits == 1 && s_left[1] == 2, "a fighter of the cartridge is there at once");
    menu.players[1].kind = MENU_KIND_PACK + PACK_CHARACTER_FIRST;
    s_resting = PACK_CHARACTER_FIRST;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_looks.count == 0 && s_portraits == 1 && s_portrait[0].model == &menu.players[1].model && s_fills == 1,
               "and he stays while a look loads");

    /* A bay that showed nobody yet waits behind the glass. */
    menu.players[1].selectionState = 0;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_fills == 0 && s_portraits == 0 && !Menu_BayWaits(1), "a free seat waits for nothing");
    menu.players[1].selectionState = 1;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_looks.count == 0 && s_portraits == 0 && s_fills == 0 && s_refreshes == 1 && s_select.waiting[1],
               "a bay whose first look is not ready keeps the glass of the page and is not black");
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_refreshes == 1 && s_fills == 0, "a page that shows the glass is not built again");
    s_resting = 0;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_looks.count == 1 && s_fills == 1 && s_refreshes == 2 && !s_select.waiting[1],
               "the fighter stands in its bay in the frame the glass goes");

    /* A live reload takes the look on show away: the bay has nothing to keep. */
    s_resting = PACK_CHARACTER_FIRST;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_looks.count == 0 && s_fills == 0 && s_select.waiting[1], "a look that is gone leaves the glass");
    s_resting = 0;
    g_characterSelectionMenu = NULL;

    loadout.panels[3].state = EQUIP_PANEL_CHOOSING;
    Fighter_Seat(&g_gameSettings.playerSettings[3], PACK_CHARACTER_FIRST);
    g_equipmentAndResultsScreen = &loadout;
    s_top = UI_SELECT_OWNER_EQUIPMENT;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_looks.count == 1 && s_looks.number == PACK_CHARACTER_FIRST && s_looks.seat == 3 && s_portraits == 0,
               "the loadout page draws the look too");
    g_equipmentAndResultsScreen = NULL;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
}

/** Two seated players get a portrait each, cut to their bays and fitted to them, and every bay is backed in black. */
static void check_draw(void) {
    static SelectionScreenState menu;
    memset(&menu, 0, sizeof menu);
    menu.phase = 3;
    menu.players[0].selectionState = 1;
    menu.players[2].selectionState = 3;
    menu.players[2].tintFramesLeft = 1;
    menu.players[0].kind = g_frontendKeyEntries[1].key; /* two fighters who fill a wide bay as they are */
    menu.players[2].kind = g_frontendKeyEntries[2].key;
    frame(&menu.players[0].model, 1.0f);
    frame(&menu.players[2].model, 0.5f);
    g_characterSelectionMenu = &menu;
    s_top = UI_SELECT_OWNER_CHARACTER;
    reset();
    Menu_DrawCharacterPreviews(true);
    static const int seats[2] = {0, 2};
    Test_Check(s_view == UI_SELECT_ID_CHARACTER_VIEW, "character select asks for its own bays");
    Test_Check(s_fills == 2, "the bays of the seated players are backed and a free seat keeps its glass");
    for (int i = 0; i < 2; i++) {
        const MwuiRect bay = bay_of(seats[i]);
        Test_Check(fabsf(s_fill[i].x0 * TARGET_W / GRID_W - bay.x0) < 0.01f && fabsf(s_fill[i].y1 * TARGET_H / GRID_H - bay.y1) < 0.01f,
                   "the backing is the bay");
    }
    Test_Check(s_portraits == 2 && s_portrait[0].model == &menu.players[0].model && s_portrait[1].model == &menu.players[2].model,
               "each seated player has a portrait and an empty seat has none");
    for (int i = 0; i < 2; i++) {
        const MwuiRect bay = bay_of(seats[i]);
        const R_Scissor cut = s_portrait[i].state.scissor;
        MoTechSubViewportFit fit;
        const MoTechViewportSize target = {(uint32_t)TARGET_W, (uint32_t)TARGET_H};
        PortraitFrame frame_of_bust;
        Test_Check(s_portrait[i].state.preview && s_portrait[i].state.owner == (uint64_t)seats[i] + 1 && !s_portrait[i].state.view.enabled,
                   "a portrait draws in the whole target as its own player");
        Test_Check(cut.enabled && (float)cut.x == bay.x0 && (float)cut.y == bay.y0 && (float)cut.width == bay.x1 - bay.x0 &&
                       (float)cut.height == bay.y1 - bay.y0,
                   "a portrait is cut to its bay");
        const MoTechSubViewportFit *drawn = &s_portrait[i].fit;
        const ModelPreview *model = &menu.players[seats[i]].model;
        Test_Check(Portrait_Place(&model->shape, (bay.x1 - bay.x0) / (bay.y1 - bay.y0), &frame_of_bust) == MOTECH_OK &&
                       bay_show(target, bay_of_box(bay), &frame_of_bust, &fit) == MOTECH_OK &&
                       fit.scale_x == drawn->scale_x && fit.scale_y == drawn->scale_y && fit.offset_x == drawn->offset_x &&
                       fit.offset_y == drawn->offset_y,
                   "a portrait is framed by its own shape for the shape of its bay");
        Test_Check(s_portrait[i].clears == i + 1, "one depth clear precedes each portrait");
    }
    Test_Check(s_portrait[0].fill == 0 && s_portrait[1].fill == 3 && menu.players[2].tintFramesLeft == 0,
               "a choice just confirmed flashes for its frame");
    Test_Check(!g_selectPreviewState.preview && !g_selectPreviewState.scissor.enabled && g_menuModelFillEnabled == 0,
               "nothing of the preview state is left for the next draw");

    /* A wide bay moves in on the four fighters whose cut arms or bare room it would show, so what is outside stays outside. */
    static const struct {
        int row;
        float left, top, width; /* of a bay 331 by 384 pixels large */
    } parts[] = {{0, 47, 7, 240},{10, 14, 32, 303}, {12, 48, 20, 265}, {16, 22, 51, 287}};
    for (int row = 0; row < UI_SELECT_ROSTER; row++) {
        const MwuiRect bay = bay_of(0);
        const float aspect = (bay.x1 - bay.x0) / (bay.y1 - bay.y0), open = aspect / (34.0f / 79.0f) - 1.0f;
        menu.players[0].kind = g_frontendKeyEntries[row].key;
        reset();
        Menu_DrawCharacterPreviews(true);
        PortraitFrame want;
        MoTechSubViewportFit fit;
        Test_Check(Portrait_Place(&menu.players[0].model.shape, aspect, &want) == MOTECH_OK, "the bust is placed");
        for (size_t p = 0; p < sizeof parts / sizeof parts[0]; p++) {
            const PortraitCrop crop = {parts[p].left / 331.0f, parts[p].top / 384.0f, parts[p].width / 331.0f};
            Test_Check(parts[p].row != row || Portrait_Crop(&want, &crop, aspect, fminf(open, 1.0f)) == MOTECH_OK, "and moved in");
        }
        Test_Check(bay_show((MoTechViewportSize){(uint32_t)TARGET_W, (uint32_t)TARGET_H}, bay_of_box(bay), &want, &fit) == MOTECH_OK &&
                       fabsf(fit.scale_x - s_portrait[0].fit.scale_x) < 1e-3f && fabsf(fit.offset_x - s_portrait[0].fit.offset_x) < 1e-3f &&
                       fabsf(fit.offset_y - s_portrait[0].fit.offset_y) < 1e-3f,
                   "every fighter has the part of the wide bay that is his");
    }

    Test_Check(fabsf(s_axis - 35.0f / 284.0f * 4.0f / 3.0f) < 1e-6f && fabsf(s_panel - 34.0f / 284.0f * 4.0f / 3.0f) < 1e-6f,
               "a bust is measured on the middle of its cartridge panel");
    s_no_shape = true;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_fills == 2 && s_portraits == 0, "a bust whose model is not there leaves its bay black");
    s_no_shape = false;

    s_top = 3;
    reset();
    Menu_DrawCharacterPreviews(true);
    g_characterSelectionMenu = NULL;
    s_top = UI_SELECT_OWNER_CHARACTER;
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_fills == 0 && s_portraits == 0, "another screen or no selection draws nothing");

    /* The loadout page shows the same portraits: the player who still chooses and the one who is done. */
    static EquipmentScreen loadout;
    memset(&loadout, 0, sizeof loadout);
    loadout.panels[1].state = EQUIP_PANEL_CHOOSING;
    loadout.panels[3].state = EQUIP_PANEL_CONFIRMED;
    frame(&loadout.panels[1].preview, 1.0f);
    frame(&loadout.panels[3].preview, 1.0f);
    g_equipmentAndResultsScreen = &loadout;
    s_top = UI_SELECT_OWNER_EQUIPMENT;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_fills == 2 && s_portraits == 2 && s_portrait[0].model == &loadout.panels[1].preview &&
                   s_portrait[1].model == &loadout.panels[3].preview && s_portrait[0].fill == 0,
               "the loadout page draws the portrait of every seated player");
    Test_Check(s_view == UI_SELECT_ID_EQUIP_VIEW, "the loadout page asks for its own bays");
    g_equipmentAndResultsScreen = NULL;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_fills == 0 && s_portraits == 0, "a loadout page with no state draws nothing");

    /* The fighters of the mission tree stand in the bays of the first and the third player, which stretch with its page. */
    static ModelPreview upper, lower;
    frame(&upper, 1.0f);
    frame(&lower, 1.0f);
    Menu_ShowTreeFighters((BayFighter){&upper, 0}, (BayFighter){&lower, 0});
    s_top = 3;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_portraits == 2 && s_portrait[0].model == &upper && s_portrait[1].model == &lower && s_view == UI_SELECT_ID_TREE_VIEW,
               "the mission tree asks for its own bays");
    reset();
    Menu_DrawCharacterPreviews(false);
    Test_Check(s_fills == 2 && s_portraits == 0, "the bays are black while the pictures of the page still fade in");
    Menu_ShowTreeFighters((BayFighter){&upper, PACK_CHARACTER_FIRST}, (BayFighter){0});
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_looks.count == 1 && s_looks.number == PACK_CHARACTER_FIRST && s_looks.seat == 0 && s_portraits == 0 && s_fills == 1,
               "a pack character of a bay is drawn from its look and the empty bay keeps what is under it");
    Menu_ShowTreeFighters((BayFighter){0}, (BayFighter){0});
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_looks.count == 0 && s_portraits == 0 && s_fills == 0, "bays with no fighter draw nothing");
}

/**
 * Draws one fighter of the cartridge alone on the character page.
 * @param row The row of the fighter in the roster.
 * @return How its camera was laid over the target.
 */
static MoTechSubViewportFit fit_of(int row) {
    static SelectionScreenState menu;
    menu.phase = 3;
    menu.players[0].selectionState = 1;
    menu.players[0].kind = g_frontendKeyEntries[row].key;
    frame(&menu.players[0].model, 1.0f);
    g_characterSelectionMenu = &menu;
    s_top = UI_SELECT_OWNER_CHARACTER;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_portraits == 1, "the fighter is drawn");
    g_characterSelectionMenu = NULL;
    return s_portrait[0].fit;
}

/** Turok stands closer in a wide bay than as he is, about the same line down the bay, with room for his head to rise. */
static void check_turok(void) {
    const MwuiRect bay = bay_of(0);
    const float aspect = (bay.x1 - bay.x0) / (bay.y1 - bay.y0);
    const float share = fminf(aspect / (34.0f / 79.0f) - 1.0f, 1.0f);
    const MoTechSubViewportFit turok = fit_of(0), plain = fit_of(1);
    Test_Check(share > 0.9f && share < 1.0f, "the bay under test is nearly wide open");
    const float closer = 1.0f / (1.0f + share * (240.0f / 331.0f - 1.0f));
    Test_Check(fabsf(turok.scale_x / plain.scale_x - closer) < 1e-4f && fabsf(turok.scale_y / plain.scale_y - closer) < 1e-4f,
               "he is larger by his part of the bay, alike across and down");

    static ModelPreview bust;
    frame(&bust, 1.0f);
    PortraitFrame whole;
    Test_Check(Portrait_Place(&bust.shape, aspect, &whole) == MOTECH_OK, "the bust is placed");
    PortraitFrame part = whole;
    const PortraitCrop crop = {47.0f / 331.0f, 7.0f / 384.0f, 240.0f / 331.0f};
    Test_Check(Portrait_Crop(&part, &crop, aspect, 1.0f) == MOTECH_OK, "and moved in");
    Test_Check(fabsf((part.x - whole.x) / (whole.height * aspect) - (167.0f / 331.0f - 0.5f)) < 1e-5f,
               "the middle of his part is 167 of 331 across the bay");
    /* A breathing head rises by 7 percent of the bay at most. */
    Test_Check(part.y - 0.5f * part.height < bust.shape.top - 0.07f * whole.height, "his head stays under the top of the bay");
}

/** The loader takes the model and the placement of the character's row, and stops on a character it cannot load. */
static void check_load(void) {
    static SelectionScreenPlayer entry;
    for (int i = 0; i < 17; i++) {
        const CharacterRosterRow *row = &g_frontendKeyEntries[i];
        entry.kind = row->key;
        for (int player = 0; player < UI_SELECT_PLAYERS; player++) {
            Test_Check(Menu_LoadCharacterPreview(&entry, player) == MOTECH_OK, "a roster character loads");
            Test_Check(s_load.kind == 9 && s_load.character == row->characterIndex + 911 && s_load.model == 75 && s_load.extra == 24000,
                       "the preview is the character's own model");
            const CVector3 *spot = &row->position[player];
            Test_Check(s_load.scale.x == row->scale[player] && s_load.scale.y == row->scale[player] && s_load.position.x == spot->x &&
                           s_load.position.y == spot->y && s_load.position.z == spot->z &&
                           s_load.angle == row->rotationY[player] && s_load.pitch == row->flags[player],
                       "the preview stands where the table puts it for the player's panel");
        }
    }
    reset();
    entry.kind = 9999;
    Test_Check(Menu_LoadCharacterPreview(&entry, 0) == MOTECH_ERR_INVALID && Menu_LoadCharacterPreview(&entry, 4) == MOTECH_ERR_INVALID &&
                   Menu_LoadCharacterPreview(NULL, 0) == MOTECH_ERR_INVALID && s_loads == 0,
               "a key outside the roster or a slot out of range loads nothing");
    entry.kind = 146;
    s_model_missing = true;
    Test_Check(Menu_LoadCharacterPreview(&entry, 0) == MOTECH_ERR_NOT_FOUND, "a model the world lacks is reported");
    s_model_missing = false;
    reset();
    entry.kind = MENU_KIND_PACK + PACK_CHARACTER_FIRST;
    Test_Check(Menu_LoadCharacterPreview(&entry, 0) == MOTECH_OK && s_loads == 0, "a pack character loads no preview model");
    entry.kind = MENU_KIND_PACK + PACK_CHARACTER_LAST;
    Test_Check(Menu_LoadCharacterPreview(&entry, 0) == MOTECH_ERR_INVALID, "a pack character the cast lacks is refused");
}

/** The name tables go by roster row, and the match settings hold the character number: each number finds its own row. */
static void check_names(void) {
    for (int i = 0; i < 17; i++) {
        Test_Check(Key_FindKeyIndex(g_frontendKeyEntries[i].characterIndex) == i, "a character number finds its own name");
        Test_Check(Key_FindCharacterPreviewRow(g_frontendKeyEntries[i].key) == i, "a character key finds its own row");
    }
    Test_Check(Key_FindKeyIndex(Key_GetCharacterPreviewModel(140)) == 5, "the fourth panel's character is not named as the first");
}

/**
 * Runs the bay checks.
 * @return 0 when every check passed
 */
int main(void) {
    check_draw();
    check_turok();
    check_looks();
    check_load();
    check_names();
    return 0;
}
