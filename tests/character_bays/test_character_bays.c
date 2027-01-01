/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_character_bays.c
 * @brief Character select draws a portrait in the bay of every seated player, loads it from the roster table and names it.
 */
#include <math.h>
#include <stdarg.h>
#include <string.h>

#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_MELEE.H"
#include "PORT/FIGHTER_ROSTER.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_OPTIONS.H"
#include "COMMON/PROFILE_FIELDS.H"
#include "assets/pack_cast.h"
#include "motech/status.h"
#include "renderer/r_model.h"
#include "test_check.h"
#include "ui/preview_bay.h"
#include "ui/preview_blink.h"
#include "ui/screens/select_state.h"
#include "ui/ui_screen.h"

enum { TARGET_W = 1920, TARGET_H = 1080, GRID_W = 320, GRID_H = 240 };

extern R_ModelState g_selectPreviewState;
extern PreviewBay g_selectPreviewBay;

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
static MwuiRect s_fill[UI_SELECT_SEATS];

/** One portrait as the preview drawer saw it. */
static struct {
    const ModelPreview *model;
    R_ModelState state;
    MoTechSubViewportFit fit;
    s32 fill;
    int clears;
    f32 yaw, angle;
} s_portrait[UI_SELECT_SEATS];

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
    static const int first[] = {UI_SELECT_ID_TREE_VIEW, UI_SELECT_ID_CAREER_VIEW, UI_SELECT_ID_EQUIP_VIEW, UI_SELECT_ID_CHARACTER_VIEW};
    for (size_t i = 0; i < sizeof first / sizeof first[0]; i++) {
        const int count = first[i] == UI_SELECT_ID_CHARACTER_VIEW ? UI_SELECT_SEATS : SELECT_CORNERS;
        if (node_id >= first[i] && node_id < first[i] + count) {
            s_view = first[i];
            *out = bay_of((node_id - first[i]) % SELECT_CORNERS);
            return MOTECH_OK;
        }
    }
    return MOTECH_ERR_NOT_FOUND;
}

static unsigned s_unseen; /* a bit for each seat with no window now, as the page tells */

bool UI_SelectSeatOnShow(int seat) {
    Test_Check(seat >= 0 && seat < UI_SELECT_SEATS, "a seat of the page is asked about");
    return (s_unseen >> (unsigned)seat & 1U) == 0;
}

void Hud_TargetSize(uint32_t *width, uint32_t *height) {
    *width = TARGET_W;
    *height = TARGET_H;
}

/** The pack characters drawn since the last reset, with the preview state each was drawn under. */
static struct {
    int count, number, seat;
    R_ModelState state;
    MoTechSubViewportFit fit;
} s_looks;

/** The windows a blink lit since the last reset. */
static MwuiRect s_flash[UI_SELECT_SEATS];
static int s_flashes;

void Hud_Fill(float x0, float y0, float x1, float y1, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (r != 0) {
        Test_Check(s_flashes < UI_SELECT_SEATS && a > 0 && a <= (uint8_t)PREVIEW_BLINK_ALPHA && r == (uint8_t)PREVIEW_BLINK_RED &&
                       g == (uint8_t)PREVIEW_BLINK_GREEN && b == (uint8_t)PREVIEW_BLINK_BLUE,
                   "what is laid over a bay is the light of a blink");
        s_flash[s_flashes++] = (MwuiRect){x0, y0, x1, y1};
        return;
    }
    Test_Check(s_fills < UI_SELECT_SEATS && s_portraits + s_looks.count + s_flashes == 0, "every bay is filled before the first portrait");
    Test_Check(r == 0 && g == 0 && b == 0 && a == 255, "a bay is opaque black behind its portrait");
    s_fill[s_fills++] = (MwuiRect){x0, y0, x1, y1};
}

void Hud_DepthClear(void) {
    s_clears++;
}

/** The line and the panel the last bust was measured on, and whether its model is there. */
static f32 s_axis, s_panel;
static bool s_no_shape;

/** Opens the bay of a seat as the page has it, shows a fighter in it and gives how the camera is laid over the target. */
static PreviewBay bay_with(int seat, const PreviewSubject *subject) {
    const MenuScissorRect *panel = &g_menuPlayerScissorRects[seat];
    const MwuiRect cells = {(float)panel->left, (float)panel->top, (float)panel->right, (float)panel->bottom};
    PreviewBay bay;
    Test_Check(PreviewBay_Open((MoTechViewportSize){TARGET_W, TARGET_H}, bay_of(seat), cells, &bay) == MOTECH_OK &&
                   PreviewBay_Show(&bay, subject) == MOTECH_OK,
               "the bay shows the fighter");
    return bay;
}

/** Tells whether the camera is laid over the target alike. */
static bool same_fit(const MoTechSubViewportFit *a, const MoTechSubViewportFit *b) {
    return a->scale_x == b->scale_x && a->scale_y == b->scale_y && a->offset_x == b->offset_x && a->offset_y == b->offset_y;
}

/** Three pack characters of the test: the one of the cast and two whose looks load. */
static Pack_Character s_cast[3];

const Pack_Character *Pack_CastByNumber(int number) {
    return number >= PACK_CHARACTER_FIRST && number < PACK_CHARACTER_FIRST + 3 ? &s_cast[number - PACK_CHARACTER_FIRST] : NULL;
}

bool Preview_Measure(ModelPreview *self, const PreviewBay *bay) {
    (void)self;
    s_axis = 0.5f * (bay->panel.x0 + bay->panel.x1);
    s_panel = bay->panel.x1 - bay->panel.x0;
    return !s_no_shape;
}

void Preview_DrawModelPreview(ModelPreview *self) {
    Test_Check(s_portraits < UI_SELECT_SEATS, "no more portraits than seats");
    s_portrait[s_portraits].model = self;
    s_portrait[s_portraits].state = g_selectPreviewState;
    s_portrait[s_portraits].fit = g_selectPreviewBay.fit;
    s_portrait[s_portraits].fill = g_menuModelFillEnabled;
    s_portrait[s_portraits].clears = s_clears;
    s_portrait[s_portraits].yaw = self->sub190.yaw;
    s_portrait[s_portraits].angle = self->angleDegrees;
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
    self->angleDegrees = scale;
    return s_model_missing ? NULL : &self->copy4;
}

static int s_resting; /* the pack character whose look is not there yet, 0 for none */
static int s_left[UI_SELECT_SEATS]; /* how often each bay took a pose down */
static UI_SelectState s_select;
static int s_refreshes;

UI_SelectState *UI_SelectStateGet(void) {
    return &s_select;
}

/* The page is built again and takes over which bays wait, as G_SelectSnapshot does. */
int UI_ScreenRefresh(int owner) {
    Test_Check(owner == s_top && s_fills == 0, "the page is built again before a bay is drawn");
    s_refreshes++;
    for (int i = 0; i < UI_SELECT_SEATS; i++) {
        s_select.waiting[i] = Menu_BayWaits(i);
    }
    return MOTECH_OK;
}

/* Whether the built frame is one of the thirty a second of the cartridge. */
static bool s_authored = true;

bool Game_AuthoredFrameDue(void) {
    return s_authored;
}

bool Join_PlaysTier(s32 id, s32 tier) {
    (void)id;
    return tier >= 0 && tier < UI_SELECT_LEVELS;
}

bool Fighter_Ready(int number) {
    return number != s_resting;
}

bool Fighter_PortraitReady(int number, int seat) {
    (void)seat;
    return number != s_resting;
}

bool Fighter_WheelReady(int number) {
    return number != s_resting;
}

void Fighter_LeavePortrait(int seat) {
    s_left[seat]++;
}

void Fighter_DrawPortrait(int number, int seat, float turn) {
    (void)turn;
    s_looks.count++;
    s_looks.number = number;
    s_looks.seat = seat;
    s_looks.state = g_selectPreviewState;
    s_looks.fit = g_selectPreviewBay.fit;
}

/** The world, which holds the weapons of every character: the last two of the roster have melee weapons alone. */
Shared_World g_world;
struct Model *Scene_FindActorDefinition(Shared_World *world, s32 kind, s32 character) {
    static struct Model model;
    Test_Check(world == &g_world && kind == 11, "the weapons of a playable character are asked for");
    const bool beast = Fighter_Cell(character) >= UI_SELECT_ROSTER - 2;
    model.slots[0] = WEAPON_MODEL_ID_BASE + (beast ? WEAPON_MELEE_RAPTOR_CLAW : 5);
    return &model;
}

/* The random numbers the question mark draws its walk from, and the fighters the first profile unlocked. */
static s32 s_random;
static u32 s_open;

struct Profile g_localPlayerProfiles[UI_SELECT_PLAYERS];

unsigned char *ProfileStorage(void) {
    return (unsigned char *)&g_localPlayerProfiles;
}

signed char *ProfilePlayerBytes(void) {
    return (signed char *)&g_localPlayerProfiles[0].player;
}

MoTechEngine *Sys_Engine(void) {
    return NULL;
}

MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return NULL;
}

int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry;
    Test_Check(strcmp(name, "g_unlockAllCharacters") == 0, "the page asks for the one option that opens every fighter");
    *value = 0;
    return MOTECH_OK;
}

s32 Graphu64_NextRandom(void);
s32 Graphu64_NextRandom(void) {
    s_random = (s32)((u32)s_random * 1103515245u + 12345u);
    return (s32)((u32)s_random >> 16U);
}

s32 Player_TestAchievementFlag7(void *profile, s32 character);
s32 Player_TestAchievementFlag7(void *profile, s32 character) {
    (void)profile;
    return (s32)(s_open >> (u32)Fighter_RosterRow(character) & 1u);
}

s32 Defs_TestBit(void *bits, s32 index);
s32 Defs_TestBit(void *bits, s32 index) {
    return (s32)(((unsigned)((const u8 *)bits)[index / 8] >> (unsigned)(index % 8)) & 1u);
}

void Defs_SetBitValue(u8 *bits, s32 index, s32 value);
void Defs_SetBitValue(u8 *bits, s32 index, s32 value) {
    const unsigned mask = 1u << (unsigned)(index % 8);
    bits[index / 8] = (u8)(value ? (unsigned)bits[index / 8] | mask : (unsigned)bits[index / 8] & ~mask);
}

/** Clears what the fakes counted. */
static void reset(void) {
    s_fills = s_clears = s_portraits = s_loads = s_flashes = 0;
    s_looks.count = 0;
}

/** Gives a model the loader never saw the shape of a bust, with a head of a size. */
static void frame(ModelPreview *model, float head) {
    model->shape = (PreviewShape){.top = 0.1f, .chin = 0.1f + 0.1f * head, .floor = 0.5f, .middle = 0.17f, .width = 0.06f * head,
                                   .left = 0.17f - 0.1f * head, .right = 0.17f + 0.1f * head};
}

/** Tells whether a light covers the whole bay of a corner, to its edges. */
static bool lit(int flash, int corner) {
    const MwuiRect bay = bay_of(corner), at = s_flash[flash];
    const float x = (float)TARGET_W / GRID_W, y = (float)TARGET_H / GRID_H;
    return fabsf(at.x0 * x - bay.x0) < 0.01f && fabsf(at.x1 * x - bay.x1) < 0.01f && fabsf(at.y0 * y - bay.y0) < 0.01f &&
           fabsf(at.y1 * y - bay.y1) < 0.01f;
}

/** A seat with a pack character draws its look into its bay, on the character page and on the loadout page. */
static void check_looks(void) {
    static SelectionScreenState menu;
    static EquipmentScreen loadout;
    menu.crew.picks[1] = 1; /* the second player chooses the own fighter */
    menu.players[1].selectionState = 1;
    menu.players[1].number = PACK_CHARACTER_FIRST;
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
        menu.players[1].number = next[i];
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
    menu.players[1].number = g_frontendKeyEntries[0].characterIndex;
    frame(&menu.players[1].model, 1.0f);
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_looks.count == 0 && s_portraits == 1 && s_left[1] == 2, "a fighter of the cartridge is there at once");
    menu.players[1].number = PACK_CHARACTER_FIRST;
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
    menu.players[0].selectionState = 1;
    menu.players[2].selectionState = 3;
    menu.players[2].blink = 0.75 * PREVIEW_BLINK_SECONDS;
    menu.players[0].number = g_frontendKeyEntries[1].characterIndex;
    menu.players[2].number = g_frontendKeyEntries[2].characterIndex;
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
        Test_Check(s_portrait[i].state.preview && s_portrait[i].state.owner == (uint64_t)seats[i] + 1 && !s_portrait[i].state.view.enabled,
                   "a portrait draws in the whole target as its own player");
        Test_Check(cut.enabled && (float)cut.x == bay.x0 && (float)cut.y == bay.y0 && (float)cut.width == bay.x1 - bay.x0 &&
                       (float)cut.height == bay.y1 - bay.y0,
                   "a portrait is cut to its bay");
        const ModelPreview *model = &menu.players[seats[i]].model;
        const PreviewBay want = bay_with(seats[i], &(PreviewSubject){.bust = &model->shape});
        Test_Check(same_fit(&want.fit, &s_portrait[i].fit), "a portrait is framed by its own shape for the shape of its bay");
        Test_Check(s_portrait[i].clears == i + 1, "one depth clear precedes each portrait");
        Test_Check(s_portrait[i].angle == model->angleDegrees, "a fighter who was chosen stands still");
    }
    Test_Check(s_portrait[0].fill == 0 && s_portrait[1].fill == 0, "no model is tinted");
    Test_Check(s_flashes == 1 && lit(0, 2) && menu.players[2].blink == 0.75 * PREVIEW_BLINK_SECONDS,
               "the whole window of a fighter just locked in blinks, no other does, and a draw takes nothing from the blink");
    Test_Check(!g_selectPreviewState.preview && !g_selectPreviewState.scissor.enabled && g_menuModelFillEnabled == 0,
               "nothing of the preview state is left for the next draw");

    Test_Check(fabsf(s_axis - 35.0f / 284.0f * 4.0f / 3.0f) < 1e-6f && fabsf(s_panel - 34.0f / 284.0f * 4.0f / 3.0f) < 1e-6f,
               "a bust is measured on the middle of its cartridge panel");
    s_no_shape = true;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_fills == 2 && s_portraits == 0 && s_flashes == 1, "a bust whose model is not there leaves its bay black, and its window blinks");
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
    Test_Check(s_flashes == 0, "and no window blinks before an OK");
    loadout.panels[3].blink = 0.75 * PREVIEW_BLINK_SECONDS;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_flashes == 1 && lit(0, 3), "the whole window of a player who pressed OK blinks");
    loadout.panels[3].blink = 0.0;
    loadout.panels[1].state = EQUIP_PANEL_CONFIRMED;
    loadout.panels[1].blink = 0.75 * PREVIEW_BLINK_SECONDS;
    loadout.panels[1 + SELECT_CORNERS].state = EQUIP_PANEL_CHOOSING;
    frame(&loadout.panels[1 + SELECT_CORNERS].preview, 1.0f);
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_portrait[0].model == &loadout.panels[1 + SELECT_CORNERS].preview && s_flashes == 1 && lit(0, 1),
               "also when the next player takes the corner at once");
    loadout.panels[1].blink = 0.0;
    g_equipmentAndResultsScreen = NULL;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_fills == 0 && s_portraits == 0, "a loadout page with no state draws nothing");

    /* The fighters of the mission tree stand in the bays of the first and the third player, which stretch with its page. */
    static ModelPreview upper, lower;
    frame(&upper, 1.0f);
    frame(&lower, 1.0f);
    Menu_ShowTreeFighters((const BayFighter[BAY_CORNERS]){[0] = {&upper, 0}, [2] = {&lower, 0}});
    s_top = 3;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_portraits == 2 && s_portrait[0].model == &upper && s_portrait[1].model == &lower && s_view == UI_SELECT_ID_TREE_VIEW,
               "the mission tree asks for its own bays");
    reset();
    Menu_DrawCharacterPreviews(false);
    Test_Check(s_fills == 2 && s_portraits == 0, "the bays are black while the pictures of the page still fade in");
    Menu_ShowTreeFighters((const BayFighter[BAY_CORNERS]){{&upper, PACK_CHARACTER_FIRST}});
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_looks.count == 1 && s_looks.number == PACK_CHARACTER_FIRST && s_looks.seat == 0 && s_portraits == 0 && s_fills == 1,
               "a pack character of a bay is drawn from its look and the empty bay keeps what is under it");
    Test_Check(!s_looks.state.slides && s_fill[0].x0 > 0.0f, "whose bays stand with the doors shut");

    /* The window of CAREER STATS slides with its console, over a black that reaches the edge it comes from. */
    Menu_ShowCareerFighter((BayFighter){&upper, 0});
    s_top = 3;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_portraits == 1 && s_portrait[0].model == &upper && s_portrait[0].state.slides && s_view == UI_SELECT_ID_CAREER_VIEW,
               "CAREER STATS keeps its own window and fighter with any page on top");
    Test_Check(s_fills == 1 && s_fill[0].x0 == 0.0f && s_fill[0].x1 > 0.0f && !s_select.career_waits, "with black under the whole slide");
    s_resting = PACK_CHARACTER_FIRST;
    Menu_ShowCareerFighter((BayFighter){&upper, PACK_CHARACTER_FIRST});
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_select.career_waits, "a fighter that loads keeps the window waiting");
    s_resting = 0;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(!s_select.career_waits && s_looks.count == 1 && s_looks.state.slides, "until it is there");

    Menu_ShowTreeFighters((const BayFighter[BAY_CORNERS]){{0}});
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
    menu.players[0].selectionState = 1;
    menu.players[0].number = g_frontendKeyEntries[row].characterIndex;
    frame(&menu.players[0].model, 1.0f);
    g_characterSelectionMenu = &menu;
    s_top = UI_SELECT_OWNER_CHARACTER;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_portraits == 1, "the fighter is drawn");
    g_characterSelectionMenu = NULL;
    return s_portrait[0].fit;
}

/** Every fighter of the roster is framed by the one rule for his own bust, and a pack character moves in as they do. */
static void check_occupancy(void) {
    static ModelPreview bust;
    frame(&bust, 1.0f);
    const PreviewBay want = bay_with(0, &(PreviewSubject){.bust = &bust.shape});
    for (int row = 0; row < UI_SELECT_ROSTER; row++) {
        const MoTechSubViewportFit fit = fit_of(row);
        Test_Check(same_fit(&fit, &want.fit), "no fighter has a framing of his own");
    }
    /* A breathing head rises by 7 percent of the bay at most. */
    Test_Check(want.frame.y - 0.5f * want.frame.height < bust.shape.top - 0.07f * want.frame.height, "the head stays under the top of the bay");

    static SelectionScreenState menu;
    menu.players[0].selectionState = 1;
    menu.players[0].number = PACK_CHARACTER_FIRST;
    g_characterSelectionMenu = &menu;
    s_top = UI_SELECT_OWNER_CHARACTER;
    reset();
    Menu_DrawCharacterPreviews(true);
    const float closer = PreviewBay_Closer(&want);
    Test_Check(closer > 1.3f && s_looks.count == 1, "the bay under test is wide and holds a pack character");
    const PreviewBay pack = bay_with(0, &(PreviewSubject){.aside = 0.0f});
    const float down = pack.panel.y1 - pack.panel.y0, across = pack.panel.x1 - pack.panel.x0;
    Test_Check(same_fit(&s_looks.fit, &pack.fit) && fabsf(pack.frame.height * closer - down) < 1e-3f,
               "a pack character is as much larger, alike across and down");
    s_cast[0].preview.right = 0.25f;
    s_cast[0].preview.up = 0.125f;
    reset();
    Menu_DrawCharacterPreviews(true);
    /* Where its head stands from the middle of the bay, in heights of the bay, beside that in a bay that shows the whole panel. */
    const PreviewBay aside = bay_with(0, &(PreviewSubject){.aside = 0.25f, .up = 0.125f});
    const float head = 0.5f * (pack.panel.x0 + pack.panel.x1) + 0.25f * across;
    Test_Check(same_fit(&s_looks.fit, &aside.fit) && fabsf((head - aside.frame.x) / aside.frame.height - 0.25f * across / down) < 1e-3f,
               "and its head keeps the place across the bay its pack gave it");
    s_cast[0].preview.right = s_cast[0].preview.up = 0.0f;
    g_characterSelectionMenu = NULL;
}

/** Draws a page of the first player's question mark for some built frames and counts the changes of fighter, by roster row and the
 * pack character after them. */
static int watch(SelectionScreenState *menu, int frames, int shown[UI_SELECT_ROSTER + 1]) {
    int changes = 0;
    for (int f = 0; f < frames; f++) {
        const s32 before = menu->players[0].number;
        frame(&menu->players[0].model, 1.0f);
        reset();
        Menu_DrawCharacterPreviews(true);
        const s32 number = menu->players[0].number;
        shown[Fighter_Cell(number)] += number != before;
        changes += number != before;
        Test_Check(number >= PACK_CHARACTER_FIRST ? s_looks.count == 1 : fabsf(s_portrait[0].angle - menu->players[0].model.angleDegrees) < 1e-5f,
                   "each frame draws the fighter as it stands in its bay");
    }
    return changes;
}

/** On the question mark the bay runs through every fighter who may be played, a new one in every frame of the cartridge. */
static void check_random(void) {
    static SelectionScreenState menu;
    memset(&menu, 0, sizeof menu);
    menu.players[0].selectionState = 1;
    menu.players[0].number = g_frontendKeyEntries[0].characterIndex;
    menu.players[1].selectionState = 1;
    menu.players[1].number = g_frontendKeyEntries[2].characterIndex;
    frame(&menu.players[1].model, 1.0f);
    g_characterSelectionMenu = &menu;
    s_top = UI_SELECT_OWNER_CHARACTER;
    s_open = 0x1FFFFu;
    g_localPlayerProfiles[0].player = 0;
    enum { FIGHTERS = UI_SELECT_ROSTER + 1 };

    int shown[FIGHTERS] = {0};
    Test_Check(watch(&menu, 30, shown) == 0, "away from the question mark nothing changes");

    s_select.cursor[0] = UI_SELECT_ID_CHARACTER_RANDOM;
    for (int round = 0; round < 20; round++) { /* each time a walk of its own */
        memset(shown, 0, sizeof shown);
        Menu_RandomizeCharacterPreview(0);
        Test_Check(watch(&menu, FIGHTERS, shown) == FIGHTERS, "a new fighter comes in every built frame");
        for (int i = 0; i < FIGHTERS; i++) {
            Test_Check(shown[i] == 1, "one lap shows every fighter of the roster and of the packs");
        }
        s_select.cursor[0] = UI_SELECT_ID_NONE;
        (void)watch(&menu, 1, shown);
        s_select.cursor[0] = UI_SELECT_ID_CHARACTER_RANDOM;
    }
    Test_Check(menu.players[1].number == g_frontendKeyEntries[2].characterIndex, "the bay of another player keeps its fighter");

    /* A build at 60 frames a second changes the fighter in every other one, as the cartridge does at 30. */
    int turned = 0;
    for (int f = 0; f < 60; f++) {
        s_authored = f % 2 == 0;
        turned += watch(&menu, 1, shown);
    }
    s_authored = true;
    Test_Check(turned == 30, "a faster build does not run through the fighters faster");

    s_resting = PACK_CHARACTER_FIRST;
    memset(shown, 0, sizeof shown);
    Test_Check(watch(&menu, 3 * FIGHTERS, shown) == 3 * FIGHTERS && shown[UI_SELECT_ROSTER] == 0,
               "a fighter whose look is still read is passed over, and the wheel turns on");
    s_resting = 0;
    memset(shown, 0, sizeof shown);
    Test_Check(watch(&menu, FIGHTERS, shown) == FIGHTERS && shown[UI_SELECT_ROSTER] == 1, "once it is there it has its turn");

    static const struct {
        SelectCategory category;
        int first, last; /* the cells of its fighters */
    } categories[] = {{SELECT_CATEGORY_RAGE_WARS, 0, UI_SELECT_ROSTER - 1},
                      {SELECT_CATEGORY_MELEE_ONLY, UI_SELECT_ROSTER - 2, UI_SELECT_ROSTER - 1},
                      {SELECT_CATEGORY_MODS, UI_SELECT_ROSTER, UI_SELECT_ROSTER}};
    for (size_t c = 0; c < sizeof categories / sizeof categories[0]; c++) {
        s_select.category = categories[c].category;
        memset(shown, 0, sizeof shown);
        (void)watch(&menu, 2 * FIGHTERS, shown);
        for (int i = 0; i < FIGHTERS; i++) {
            const bool in = i >= categories[c].first && i <= categories[c].last;
            Test_Check((shown[i] > 0) == in, "the wheel shows every fighter of the category on the page and nobody else");
        }
    }
    s_select.category = SELECT_CATEGORY_ALL;

    s_open = 1u << 10U; /* and the four starters, which are always open */
    memset(shown, 0, sizeof shown);
    (void)watch(&menu, 4 * FIGHTERS, shown);
    for (int i = 1; i < FIGHTERS; i++) {
        const bool open = i == 1 || i == 5 || i == 7 || i == 10 || i == UI_SELECT_ROSTER;
        Test_Check((shown[i] > 0) == open, "a locked fighter never comes up");
    }

    menu.players[0].selectionState = 3;
    memset(shown, 0, sizeof shown);
    Test_Check(watch(&menu, 30, shown) == 0, "a player who has confirmed keeps his fighter");
    s_select.cursor[0] = UI_SELECT_ID_NONE;
    g_characterSelectionMenu = NULL;
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
}

/** Two fighters who are ready share a corner and both are drawn, and one the page has no window for is not. */
static void check_pairs(void) {
    static SelectionScreenState menu;
    memset(&menu, 0, sizeof menu);
    for (int i = 0; i < UI_SELECT_SEATS; i++) {
        menu.players[i].selectionState = 3;
        menu.players[i].number = g_frontendKeyEntries[i].characterIndex;
        frame(&menu.players[i].model, 1.0f);
    }
    g_characterSelectionMenu = &menu;
    s_top = UI_SELECT_OWNER_CHARACTER;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_portraits == UI_SELECT_SEATS && s_fills == UI_SELECT_SEATS, "eight who are ready are all on show");
    menu.players[4].selectionState = 1;
    menu.players[4].bot = true;
    s_unseen = 1U << 4U;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_portraits == UI_SELECT_SEATS - 1, "a bot nobody chooses for yet does not show");
    Menu_AssignPicks();
    Test_Check(menu.crew.picks[0] == 4 && Menu_DrivenSeat(0) == 4 && !Menu_FighterIsIdle(4), "the first player chooses for it");
    s_unseen = 1U;
    reset();
    Menu_DrawCharacterPreviews(true);
    bool first = false, second = false;
    for (int i = 0; i < s_portraits; i++) {
        first = first || s_portrait[i].model == &menu.players[0].model;
        second = second || s_portrait[i].model == &menu.players[4].model;
    }
    Test_Check(s_portraits == UI_SELECT_SEATS - 1 && second && !first, "and it takes the corner from the one who is ready");
    Test_Check(s_flashes == 0, "with no blink over");
    menu.players[0].blink = 0.75 * PREVIEW_BLINK_SECONDS;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_flashes == 1 && lit(0, 0), "whose blink lights the window it gave up");
    s_unseen = 0;
    reset();
    Menu_DrawCharacterPreviews(true);
    Test_Check(s_flashes == 1, "and its own window alone while both have one");
    menu.players[0].blink = 0.0;
    menu.players[1].selectionState = 1;
    menu.players[1].bot = true;
    menu.players[5].selectionState = 0;
    s_unseen = 1U | 1U << 1U;
    reset();
    Menu_DrawCharacterPreviews(true);
    for (int i = 0; i < s_portraits; i++) {
        Test_Check(s_portrait[i].model != &menu.players[1].model, "a bot alone in its corner waits for its turn unseen");
    }
    Test_Check(s_fills == s_portraits && s_portraits == UI_SELECT_SEATS - 3, "and its bay keeps the glass of the page");
    s_unseen = 0;
    g_characterSelectionMenu = NULL;
}

/** The loader takes the model and the placement of the character's row, and stops on a character it cannot load. */
static void check_load(void) {
    static SelectionScreenPlayer entry;
    for (int i = 0; i < 17; i++) {
        const CharacterRosterRow *row = &g_frontendKeyEntries[i];
        entry.number = row->characterIndex;
        for (int fighter = 0; fighter < COM_SEAT_MAX; fighter++) {
            const int player = fighter % SELECT_CORNERS; /* the corner it stands in */
            Test_Check(Menu_LoadCharacterPreview(&entry, fighter) == MOTECH_OK, "a roster character loads");
            Test_Check(s_load.kind == 9 && s_load.character == row->characterIndex + 911 && s_load.model == 75 && s_load.extra == 24000,
                       "the preview is the character's own bust of the cartridge");
            const CVector3 *spot = &row->position[player];
            Test_Check(s_load.scale.x == row->scale[player] && s_load.scale.y == row->scale[player] && s_load.scale.z == row->scale[player] &&
                           s_load.position.x == spot->x && s_load.position.y == spot->y && s_load.position.z == spot->z &&
                           s_load.angle == row->rotationY[player] && s_load.pitch == row->flags[player],
                       "it stands where the table puts it for the panel of its corner, whatever skin is chosen");
            Test_Check(entry.model.swarm == (row->characterIndex == 18), "only Mantid Mites is measured as a swarm");
            entry.choice = (entry.choice + 1) % 3;
        }
    }
    reset();
    entry.number = 16;
    Test_Check(Menu_LoadCharacterPreview(&entry, 0) == MOTECH_ERR_INVALID && Menu_LoadCharacterPreview(&entry, COM_SEAT_MAX) == MOTECH_ERR_INVALID &&
                   Menu_LoadCharacterPreview(NULL, 0) == MOTECH_ERR_INVALID && s_loads == 0,
               "a number off the roster or a slot out of range loads nothing");
    entry.number = 0;
    s_model_missing = true;
    Test_Check(Menu_LoadCharacterPreview(&entry, 0) == MOTECH_ERR_NOT_FOUND, "a model the world lacks is reported");
    s_model_missing = false;
    reset();
    entry.number = PACK_CHARACTER_FIRST;
    Test_Check(Menu_LoadCharacterPreview(&entry, 0) == MOTECH_OK && s_loads == 0, "a pack character loads no preview model");
    entry.number = PACK_CHARACTER_LAST;
    Test_Check(Menu_LoadCharacterPreview(&entry, 0) == MOTECH_ERR_INVALID, "a pack character the cast lacks is refused");
}

/** Every number of the roster and of the cast has one cell, and the cell leads back to it. */
static void check_names(void) {
    for (int cell = 0; cell < UI_SELECT_ROSTER + 3; cell++) {
        const s32 number = Fighter_OfCell(cell);
        Test_Check(Fighter_Cell(number) == cell, "a fighter stands in its own cell");
        Test_Check((number >= PACK_CHARACTER_FIRST) == (cell >= UI_SELECT_ROSTER), "the cast comes after the roster");
        Test_Check(Fighter_OnRoster(number) == (cell < UI_SELECT_ROSTER), "and is not on it");
    }
    Test_Check(Fighter_RosterRow(5) == 5 && Fighter_RosterRow(18) == UI_SELECT_ROSTER - 1, "a character finds the row of its own name");
    Test_Check(!Fighter_OnRoster(-1) && !Fighter_OnRoster(15) && !Fighter_OnRoster(16) && !Fighter_OnRoster(19), "nobody else has a row");
}

/** A bust the world refuses leaves the player on the fighter, the costume and the bust it had: the bay never shows another fighter than
 * the seat gets. */
static void check_refused_choice(void) {
    static SelectionScreenState menu;
    memset(&menu, 0, sizeof menu);
    menu.players[0].selectionState = 1;
    menu.players[0].choice = 1;
    g_characterSelectionMenu = &menu;
    s_open = 0x1FFFFu;
    g_localPlayerProfiles[0].player = 0;
    s_model_missing = true;
    reset();
    Test_Check(Menu_ChoosePlayerCharacter(0, 1) == MOTECH_ERR_NOT_FOUND, "a Mantid Drone with no bust is refused");
    Test_Check(menu.players[0].number == 0 && menu.players[0].choice == 1, "and the player stays on Turok in his costume");
    Test_Check(s_loads == 2 && s_load.character == 911, "whose model is asked for again");
    s_model_missing = false;
    Test_Check(Menu_ChoosePlayerCharacter(0, 1) == MOTECH_OK && menu.players[0].number == 1 && s_load.character == 912 &&
                   menu.players[0].choice == 0,
               "the bust that loads is the one of the fighter chosen");
    g_characterSelectionMenu = NULL;
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
}

/**
 * Runs the bay checks.
 * @return 0 when every check passed
 */
int main(void) {
    check_draw();
    check_occupancy();
    check_random();
    check_pairs();
    check_looks();
    check_load();
    check_names();
    check_refused_choice();
    return 0;
}
