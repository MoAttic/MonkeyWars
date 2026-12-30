#include <stdio.h>

#include "COMMON/OBJRECAT4V7.H"
extern s32 Graphu64_NextRandom(void);
#include "include_asm.h"
#include "COMMON/VIDEO_DIMENSIONS.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "renderer/r_model.h"
#include "ui/screens/select_state.h"
#include "ui/ui_screen.h"
#include "motech/status.h"

#include "ui/preview_bay.h"

/** Model state the player preview draws with: its scissor is the solved MWUI_VIEWPORT box of the player being drawn. */
R_ModelState g_selectPreviewState;
/** That box, and how the menu camera is laid over the target for it. */
PreviewBay g_selectPreviewBay;
#include "TYPES.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "COMMON/FIXED_STEP.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/SCREEN_SWITCH.H"
#include "PORT/TEAM_ASSIGN.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/FIGHTER_SOUND.H"
#include "PORT/TRIAL_PARTNER.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "assets/pack_cast.h"

extern s32 Selection_DestroyCharacterSelectionMenu(void);
extern void Random_NameSeat(Shared_PlayerSettingsRecord *player);

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileCharacterUnlockCounts ((u8 (*)[0x190])(ProfileStorage() + 0x57))

/* Enables character choices unlocked by active players and highlights the selected profile's unlocked characters. */
#if defined(VERSION_DE)
enum { UNLOCK_MARK = 129 };
#elif defined(VERSION_EU_X)
enum { UNLOCK_MARK = 135 };
#else
enum { UNLOCK_MARK = 131 };
#endif


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotIndices ProfilePlayerBytes()


#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#define g_profileUnlockedTrialBits ((u8 *)(ProfileStorage() + 0x54))




extern s32 Player_TestAchievementFlag7(void *profile, s32 character);
extern s32 Defs_TestBit(void *bitArray, s32 index);

extern void Defs_SetBitValue(u8 *bits, s32 index, s32 value);


/* Activates player p's panel on the screen g_characterSelectionMenu: passes p and the frame item id from p's
   36-byte layout row g_characterSelectionMenuEntries, takes the row's cursor item into the word at 0x8
   of p's 0x4C8-byte entry, places it two units up and left of the frame item, shows it, sets the
   entry's state at 0x14 to one, redraws through Menu_RefreshPlayerCharacterVariants and hides the row's prompt item. */













extern CharacterScreenCell g_characterSelectionMenuOptionCells[][9];


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileCharacterSelections ((unsigned char *)(ProfileStorage() + 0xf))




/* Chooses a different enabled random character, updates its preview and selects an available costume. */















/* Counts how many of the four 0x4C8-byte entries g_characterSelectionMenu points to are in state 1 or 2. */





/**
 * Turns the fill the model drawers put over a preview to opaque white, or to the red flash of a choice just confirmed.
 * @param flash True for the flash.
 */
static void preview_fill(bool flash) {
    g_menuModelFillEnabled = flash ? 3 : 0;
    g_menuModelFillColor[0] = flash ? 150.0f : 255.0f;
    g_menuModelFillColor[1] = flash ? 0.0f : 255.0f;
    g_menuModelFillColor[2] = flash ? 0.0f : 255.0f;
    g_menuModelFillColor[3] = flash ? 100.0f : 255.0f;
    if (flash) {
        g_menuModelFillColor[4] = 100.0f;
    }
}

/** Characters of the roster table, and the row of the one that every play mode with pack characters keeps open. */
static constexpr s32 SELECT_ROSTER = 17;
static constexpr s32 SELECT_ROW_ALWAYS_OPEN = 1;

/**
 * Shows a fighter in the bay of a seat.
 * @param model The preview of the fighter.
 * @param pack The number of a pack character, 0 for a fighter of the cartridge.
 * @param seat The seat. The two seats of a corner share the panel of the cartridge.
 * @param target The target.
 * @param box The box of the bay, in target pixels.
 * @return True when g_selectPreviewBay shows it, false while the model of the fighter is not there or the bay has no pixel.
 */
static bool show_in_bay(ModelPreview *model, int pack, int seat, MoTechViewportSize target, MwuiRect box) {
    const MenuScissorRect *panel = &g_menuPlayerScissorRects[seat % SELECT_CORNERS];
    const MwuiRect cells = {(f32)panel->left, (f32)panel->top, (f32)panel->right, (f32)panel->bottom};
    if (!(box.x1 > box.x0) || !(box.y1 > box.y0)) {
        return false;
    }
    int status = PreviewBay_Open(target, box, cells, &g_selectPreviewBay);
    if (status == MOTECH_OK) {
        PreviewSubject subject = {.bust = &model->shape};
        if (pack != 0) {
            subject = (PreviewSubject){.aside = Pack_CastByNumber(pack)->preview.right};
        } else if (!Preview_Measure(model, &g_selectPreviewBay)) {
            return false;
        }
        status = PreviewBay_Show(&g_selectPreviewBay, &subject);
    }
    if (status != MOTECH_OK) {
        G_Fatal("the portrait of player %d has no framing: %s", seat, motech_status_name(status));
    }
    return true;
}

/** One portrait to draw: the model of a seated player, and the frames its flash has left. */
typedef struct Portrait {
    ModelPreview *model;
    s32 *flash; /* nullptr for a portrait that never flashes */
    int pack;   /* the number of a pack character, drawn from its look and not from the model, 0 for none */
} Portrait;

/** The walk of the question mark of one player through the fighters: a start and a step that shares no factor with their count
 * are drawn at random, so one lap shows each of them once. */
typedef struct RandomWheel {
    u32 rows;  /* the fighters it was drawn for, 0 for a wheel not drawn yet */
    u32 at, step;
} RandomWheel;
static RandomWheel s_wheels[COM_SEAT_MAX];

/** Tells whether the cursor of a fighter who is not ready stands on the question mark of the character page. */
static bool wheel_turns(s32 fighter) {
    const s32 seat = fighter - Menu_FirstOnShow();
    const bool shown = seat >= 0 && seat < UI_SELECT_SEATS && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER;
    return shown && Menu_PlayerIsChoosing(fighter) && UI_SelectStateGet()->cursor[seat] == UI_SELECT_ID_CHARACTER_RANDOM;
}

/** Shows the next fighter on every question mark, one each authored frame as the cartridge does at its thirty a second, and
 * forgets the walk of a fighter whose cursor left. A faster build steps the pose of the fighter on show in between. */
static void turn_wheels(void) {
    for (s32 player = 0; player < COM_SEAT_MAX; player++) {
        if (wheel_turns(player)) {
            if (Game_AuthoredFrameDue()) {
                Menu_RandomizeCharacterPreview(player);
            }
        } else {
            s_wheels[player] = (RandomWheel){0};
        }
    }
}

/** The fighters of the mission tree, of a paused match or of CAREER STATS, in the upper and the lower bay. */
static BayFighter s_tree_fighters[2];
/** Their 3D box: CAREER STATS has one of its own. */
static int s_tree_view = UI_SELECT_ID_TREE_VIEW;

void Menu_ShowTreeFighters(BayFighter upper, BayFighter lower) {
    s_tree_fighters[0] = upper;
    s_tree_fighters[1] = lower;
    s_tree_view = UI_SELECT_ID_TREE_VIEW;
}

void Menu_ShowCareerFighter(BayFighter fighter) {
    s_tree_fighters[0] = fighter;
    s_tree_fighters[1] = (BayFighter){0};
    s_tree_view = UI_SELECT_ID_CAREER_VIEW;
}

/**
 * Reads who is seated on the character page and who is ready.
 * @param menu The page.
 * @param out Receives every fighter of the match.
 */
static void read_fighters(const SelectionScreenState *menu, SelectFighter out[COM_SEAT_MAX]) {
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        const SelectionScreenPlayer *entry = &menu->players[i];
        out[i] = (SelectFighter){.seated = entry->selectionState > 0, .bot = entry->bot, .ready = entry->selectionState == 3};
    }
}

s32 Menu_FirstOnShow(void) {
    const SelectionScreenState *menu = g_characterSelectionMenu;
    return menu != NULL ? menu->first : 0;
}

void Menu_AssignPicks(void) {
    SelectionScreenState *menu = g_characterSelectionMenu;
    SelectFighter fighters[COM_SEAT_MAX];
    if (menu == NULL) {
        return;
    }
    read_fighters(menu, fighters);
    SelectCrew_Assign(&menu->crew, fighters);
    const s32 first = SelectCrew_First(fighters);
    if (first != menu->first) {
        UI_SelectState *state = UI_SelectStateGet();
        menu->first = first;
        memset(state->cursor, 0, sizeof state->cursor);
        memset(state->ring.seen, 0, sizeof state->ring.seen);
    }
}

s32 Menu_DrivenSeat(s32 player) {
    const SelectionScreenState *menu = g_characterSelectionMenu;
    SelectFighter fighters[COM_SEAT_MAX];
    if (menu == NULL) {
        return SELECT_NOBODY;
    }
    read_fighters(menu, fighters);
    /* Where one player chooses for everybody any pad is that player's, as on Player Select. */
    const bool one = SelectCrew_Hands(fighters) == 1 && player >= 0 && player < IN_PLAYERS;
    return SelectCrew_Seat(&menu->crew, fighters, one ? 0 : player);
}

/** Tells whether a player chooses for a fighter now. */
static bool is_picked(const SelectionScreenState *menu, s32 fighter) {
    bool picked = false;
    for (int player = 0; player < UI_SELECT_PLAYERS; player++) {
        picked = picked || menu->crew.picks[player] == fighter;
    }
    return picked;
}

bool Menu_FighterIsIdle(s32 fighter) {
    return Menu_PlayerIsChoosing(fighter) && !is_picked(g_characterSelectionMenu, fighter);
}

/**
 * Tells whether a fighter of the set on show has a place in its corner.
 * @param menu The page.
 * @param seat The seat of the page.
 * @return False while the other fighter of the corner stands there.
 */
static bool stands_in_corner(const SelectionScreenState *menu, int seat) {
    SelectPair pair[2];
    SelectPlace places[2];
    for (int i = 0; i < 2; i++) {
        const int fighter = menu->first + seat % SELECT_CORNERS + SELECT_CORNERS * i;
        const SelectionScreenPlayer *entry = &menu->players[fighter];
        pair[i] = (SelectPair){.seated = entry->selectionState > 0, .ready = entry->selectionState == 3,
                               .chosen = is_picked(menu, fighter)};
    }
    SelectCorner_Places(pair, places);
    return places[seat / SELECT_CORNERS] != SELECT_PLACE_NONE;
}

/**
 * Collects the portraits of the set of fighters the character page shows.
 * @param menu The page.
 * @param out Receives them, untouched for a free seat and for a fighter whose corner shows the other one.
 */
static void collect_fighters(SelectionScreenState *menu, Portrait out[UI_SELECT_SEATS]) {
    for (int i = 0; i < UI_SELECT_SEATS; i++) {
        SelectionScreenPlayer *entry = &menu->players[menu->first + i];
        const bool drawn = entry->selectionState == 1 || entry->selectionState == 3;
        if (drawn && stands_in_corner(menu, i)) {
            const int number = Menu_PackNumber(entry->kind);
            out[i] = (Portrait){&entry->model, &entry->tintFramesLeft, number > 0 ? number : 0};
        }
    }
}

/**
 * Collects the portraits of the character page or the loadout page, whichever is on top, or of the mission tree and CAREER STATS.
 * @param out Receives one portrait for each seat, with no model for a free one and for a fighter whose corner shows the other one.
 * @return The id of the first player's 3D box on the page that is up, or UI_SELECT_ID_NONE when no page with portraits is up
 *         and holds its state.
 */
static int collect_portraits(Portrait out[UI_SELECT_SEATS]) {
    SelectionScreenState *menu = g_characterSelectionMenu;
    const int top = UI_ScreenTop(UI_LAYER_MENU);

    for (int i = 0; i < UI_SELECT_SEATS; i++) {
        out[i] = (Portrait){0};
    }
    if (top == UI_SELECT_OWNER_CHARACTER && menu != NULL && menu->phase == 3) {
        collect_fighters(menu, out);
        return UI_SELECT_ID_CHARACTER_VIEW;
    }
    if (top == UI_SELECT_OWNER_EQUIPMENT && g_equipmentAndResultsScreen != NULL) {
        for (int i = 0; i < SELECT_CORNERS; i++) {
            const int player = Equip_CornerPlayer(g_equipmentAndResultsScreen, i);
            if (g_equipmentAndResultsScreen->panels[player].state != EQUIP_PANEL_EMPTY) {
                const int number = Fighter_Number(&g_gameSettings.playerSettings[player]);
                out[i].model = &g_equipmentAndResultsScreen->panels[player].preview;
                out[i].pack = number >= PACK_CHARACTER_FIRST ? number : 0;
            }
        }
        return UI_SELECT_ID_EQUIP_VIEW;
    }
    if (s_tree_fighters[0].model != NULL || s_tree_fighters[1].model != NULL) {
        out[PREVIEW_BAY_UPPER] = (Portrait){.model = s_tree_fighters[0].model, .pack = s_tree_fighters[0].pack};
        out[PREVIEW_BAY_LOWER] = (Portrait){.model = s_tree_fighters[1].model, .pack = s_tree_fighters[1].pack};
        return s_tree_view;
    }
    return UI_SELECT_ID_NONE;
}

/** The bays from frame to frame, and the page they were last drawn on. */
static MoTechViewportBay s_bays[UI_SELECT_SEATS];
static int s_bays_view = UI_SELECT_ID_NONE;
/** The content of a bay with a fighter of the cartridge: the model of the seat. A pack character is his number. */
static constexpr uint64_t BAY_MODEL = 1;
static_assert(PACK_CHARACTER_FIRST > 1, "no pack character has the number of the model of a seat");

bool Menu_BayWaits(int seat) {
    return s_bays[seat].phase == MOTECH_BAY_PENDING;
}

bool Menu_BayShows(int seat) {
    const SelectionScreenState *menu = g_characterSelectionMenu;
    if (menu == NULL || s_bays[seat].phase != MOTECH_BAY_LIVE) {
        return false;
    }
    if (UI_SelectStateGet()->cursor[seat] == UI_SELECT_ID_CHARACTER_RANDOM) {
        return true; /* another one in each frame */
    }
    const int pack = Menu_PackNumber(menu->players[menu->first + seat].kind);
    return s_bays[seat].shown.id == (pack > 0 ? (uint64_t)pack : BAY_MODEL);
}

/**
 * Forgets the fighter of a bay that cannot be drawn any more: the model of a seat on the page before, or a look that a live
 * reload took away.
 * @param seat The bay.
 * @param view The id of the first player's 3D box on the page.
 */
static void forget_lost(int seat, int view) {
    const uint64_t shown = s_bays[seat].shown.id;
    if ((shown == BAY_MODEL && view != s_bays_view) || (shown > BAY_MODEL && !Fighter_Ready((int)shown))) {
        s_bays[seat] = (MoTechViewportBay){0};
    }
}

/**
 * Steps the bays to the fighters of the page and leaves in each portrait what its bay shows now: the fighter asked for, the one
 * before him while he loads, or none. A bay with none shows the glass of a free seat, so the page is built again in the frame
 * a bay starts or ends to wait. It is built again too for a look that did not load, whose player then moves off it.
 * @param portraits The portraits.
 * @param view The id of the first player's 3D box on the page.
 */
static void step_bays(Portrait portraits[UI_SELECT_SEATS], int view) {
    bool changed = false, behind = false; /* the upper bay shows another fighter than the page asks for, or none yet */
    for (int i = 0; i < UI_SELECT_SEATS; i++) {
        MoTechViewportBay *bay = &s_bays[i];
        const int pack = portraits[i].model != NULL ? portraits[i].pack : 0;
        uint64_t content = 0;
        if (portraits[i].model != NULL)
            content = pack != 0 ? (uint64_t)pack : BAY_MODEL;
        const MoTechBayContent wanted = {.id = content};
        forget_lost(i, view);
        const bool ready = pack == 0 || Fighter_PortraitReady(pack, i);
        uint64_t released = 0;
        const int status = motech_viewport_bay_step(bay, &wanted, ready, &released);
        if (status != MOTECH_OK) {
            G_Fatal("the bay of player %d does not step to character %d: %s", i, pack, motech_status_name(status));
        }
        if (released > BAY_MODEL) {
            Fighter_LeavePortrait(i);
        }
        behind = i == PREVIEW_BAY_UPPER ? bay->shown.id != content : behind;
        if (bay->shown.id == 0) {
            portraits[i].model = NULL;
        }
        portraits[i].pack = bay->shown.id > BAY_MODEL ? (int)bay->shown.id : 0;
        const Pack_Character *character = pack != 0 && !ready ? Pack_CastByNumber(pack) : NULL;
        changed = changed || UI_SelectStateGet()->waiting[i] != Menu_BayWaits(i) ||
                  (character != NULL && character->hidden && Menu_PlayerIsChoosing(Menu_FirstOnShow() + i));
    }
    s_bays_view = view;
    UI_SelectStateGet()->career_waits = view == UI_SELECT_ID_CAREER_VIEW && behind;
    if (changed && (view == UI_SELECT_ID_CHARACTER_VIEW || view == UI_SELECT_ID_EQUIP_VIEW)) {
        const int status = UI_ScreenRefresh(UI_ScreenTop(UI_LAYER_MENU));
        if (status != MOTECH_OK) {
            G_Fatal("the select page does not build again: status %d", status);
        }
    }
}

/**
 * Draws the bays of the character and loadout pages into the open frame: the bay of each seated player black, then the
 * portrait inside it. A bay keeps its fighter until the next one is ready, and one with none yet keeps the glass of the page.
 * @param fighters True to draw the portraits, false for their black bays alone.
 */
void Menu_DrawCharacterPreviews(bool fighters) {
    Portrait portraits[UI_SELECT_SEATS];
    MwuiRect bays[UI_SELECT_SEATS];
    uint32_t target_w = 0;
    uint32_t target_h = 0;

    turn_wheels();
    const int view = collect_portraits(portraits);
    step_bays(portraits, view);
    if (view == UI_SELECT_ID_NONE) {
        return;
    }
    Hud_TargetSize(&target_w, &target_h);
    if (target_w == 0 || target_h == 0) {
        return; /* a minimized window has no bay */
    }
    const float to_grid_x = (float)g_hudReferenceViewportWidth / (float)target_w;
    const float to_grid_y = (float)g_hudReferenceViewportHeight / (float)target_h;
    const int seats = view == UI_SELECT_ID_CHARACTER_VIEW ? UI_SELECT_SEATS : SELECT_CORNERS;
    /* The window of CAREER STATS slides in from the left edge, so the black lies all the way under it. */
    const bool slides = view == UI_SELECT_ID_CAREER_VIEW;
    for (int i = 0; i < seats; i++) {
        const int status = UI_SelectViewportRect(view + i, (float)target_w, (float)target_h, &bays[i]);
        if (status != MOTECH_OK) {
            G_Fatal("the select pages have no bay for player %d in a %ux%u target: status %d", i, (unsigned)target_w,
                    (unsigned)target_h, status);
        }
        if (portraits[i].model != NULL) {
            Hud_Fill(slides ? 0.0f : bays[i].x0 * to_grid_x, bays[i].y0 * to_grid_y, bays[i].x1 * to_grid_x,
                     bays[i].y1 * to_grid_y, 0, 0, 0, 255);
        }
    }
    for (int i = 0; fighters && i < seats; i++) {
        s32 *flash = portraits[i].flash;

        if (portraits[i].model == NULL) {
            continue;
        }
        if (!show_in_bay(portraits[i].model, portraits[i].pack, i, (MoTechViewportSize){target_w, target_h}, bays[i])) {
            continue;
        }
        g_selectPreviewState.scissor =
            (R_Scissor){(int32_t)bays[i].x0, (int32_t)bays[i].y0, (uint32_t)(bays[i].x1 - bays[i].x0),
                        (uint32_t)(bays[i].y1 - bays[i].y0), true};
        g_selectPreviewState.preview = true;
        g_selectPreviewState.slides = slides;
        g_selectPreviewState.owner = (uint64_t)i + 1u;
        preview_fill(flash != NULL && *flash > 0);
        if (flash != NULL && *flash > 0) {
            (*flash)--;
        }
        /* The parts of a portrait share one depth, cleared of the world and of the portrait before. */
        Hud_DepthClear();
        if (portraits[i].pack != 0) {
            Fighter_DrawPortrait(portraits[i].pack, i);
        } else {
            Preview_DrawModelPreview(portraits[i].model);
        }
    }
    preview_fill(false);
    g_selectPreviewState = (R_ModelState){0};
}

/**
 * Loads the preview model of a roster row, placed by the roster table for a player's panel.
 * @param model Receives the preview.
 * @param row Row of the roster table.
 * @param player Player slot below UI_SELECT_PLAYERS.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when the loaded world holds no such model.
 */
static int load_portrait(ModelPreview *model, const CharacterRosterRow *row, s32 player) {
    const CVector3 scale = {row->scale[player], row->scale[player], row->scale[player]};
    return Preview_InitModelPreview(model, 9, row->characterIndex + 911, 75, 24000, scale, row->position[player],
                                    row->rotationY[player], row->flags[player]) != NULL
               ? MOTECH_OK
               : MOTECH_ERR_NOT_FOUND;
}

int Menu_LoadLoadoutPreview(ModelPreview *model, s32 character, s32 player) {
    if (model == NULL || player < 0 || player >= UI_SELECT_PLAYERS) {
        return MOTECH_ERR_INVALID;
    }
    const CharacterRosterRow *row = &g_frontendKeyEntries[Key_FindKeyIndex(character)];
    return row->characterIndex == character ? load_portrait(model, row, player % SELECT_CORNERS) : MOTECH_ERR_INVALID;
}

/**
 * Loads the preview model of the character a fighter's entry names, placed by the roster table for the panel of its corner.
 * @param entry Entry of the fighter, with its character key set.
 * @param player Fighter of the match.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_NOT_FOUND.
 */
int Menu_LoadCharacterPreview(SelectionScreenPlayer *entry, s32 player) {
    if (entry == NULL || player < 0 || player >= COM_SEAT_MAX) {
        return MOTECH_ERR_INVALID;
    }
    const int pack = Menu_PackNumber(entry->kind);
    if (pack >= 0) {
        return Pack_CastByNumber(pack) != nullptr ? MOTECH_OK : MOTECH_ERR_INVALID;
    }
    const CharacterRosterRow *row = &g_frontendKeyEntries[Key_FindCharacterPreviewRow(entry->kind)];
    if (row->key != entry->kind) {
        return MOTECH_ERR_INVALID;
    }
    return load_portrait(&entry->model, row, player % SELECT_CORNERS);
}

/** Play modes of the two trials of the cartridge. */
static constexpr u8 SELECT_MODE_ONE_PLAYER_TRIAL = 1;
static constexpr u8 SELECT_MODE_TWO_PLAYER_TRIAL = 2;

bool Menu_InTrial(void) {
    return g_gameSettings.controllerMode == SELECT_MODE_ONE_PLAYER_TRIAL ||
           g_gameSettings.controllerMode == SELECT_MODE_TWO_PLAYER_TRIAL ||
           g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH;
}

/**
 * Finds whose fighters the play mode in force is played with.
 * @return The roster of the campaign chosen, or every fighter outside the Trials.
 */
static TrialsRoster roster_in_force(void) {
    return Menu_InTrial() ? UI_SelectStateGet()->trial.campaign.roster : TRIALS_ROSTER_ANY;
}

/** Tells whether the play mode offers the characters a match set up by hand does, beside those of a profile. */
static bool offers_as_match(void) {
    return g_gameSettings.controllerMode == 0 || g_gameSettings.controllerMode == SELECT_MODE_TWO_PLAYER_TRIAL ||
           g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH;
}

/**
 * Works out which of the seventeen characters the profiles unlocked for the current trial kind.
 * @param bits Receives one bit per roster row.
 */
static void character_unlock_bits(u8 bits[4]) {
    s32 i;
    s32 j;
    s32 found;

    for (i = 0; i < 17; i++) {
        found = 0;
        for (j = 0; j < IN_PLAYERS && !found; j++) {
            if (g_profileSlotIndices[(size_t)j * 400] >= 0) {
                found = found || Player_TestAchievementFlag7(&g_localPlayerProfiles[j], g_frontendKeyEntries[i].characterIndex);
            }
        }
        if (offers_as_match()) {
            if (g_gameSettings.flags & 0x8000000u) {
                found = 1;
            }
        }
        if (G_OptionToggle("g_unlockAllCharacters")) {
            found = 1;
        }
        Defs_SetBitValue(bits, i, found);
    }
    if (g_gameSettings.controllerMode == 1) {
        Defs_SetBitValue(bits, 11, 0);
        Defs_SetBitValue(bits, 12, 0);
        Defs_SetBitValue(bits, 13, 0);
        Defs_SetBitValue(bits, 14, 0);
    }
    if (offers_as_match()) {
        Defs_SetBitValue(bits, SELECT_ROW_ALWAYS_OPEN, 1);
    }
    for (i = 0; i < SELECT_ROSTER; i++) {
        const bool open = Defs_TestBit(bits, i) != 0;
        const TrialsShow show = TrialsRoster_Show(roster_in_force(), UI_SelectStateGet()->trial.campaign.pack, "", open);
        Defs_SetBitValue(bits, i, show == TRIALS_SHOW_OPEN);
    }
}

/** Selection states of a seated player. */
enum { SELECT_STATE_CHOOSING = 1, SELECT_STATE_CONFIRMED = 3 };
/** Page a one player trial opens after the character, the trial catalog. */
static constexpr int SELECT_NEXT_TRIAL_CATALOG = 10;

/**
 * Finds the entry of a fighter whose character may still change.
 * @param player Fighter of the match.
 * @return The entry, or nullptr with no open selection, for a number out of range or for a fighter who is ready.
 */
static SelectionScreenPlayer *choosing_entry(s32 player) {
    SelectionScreenState *menu = g_characterSelectionMenu;
    if (menu == nullptr || player < 0 || player >= COM_SEAT_MAX ||
        menu->players[player].selectionState != SELECT_STATE_CHOOSING) {
        return nullptr;
    }
    return &menu->players[player];
}

/**
 * Tells whether a fighter is seated and not ready yet.
 * @param player Fighter of the match.
 * @return True while the character and costume of the fighter may change.
 */
bool Menu_PlayerIsChoosing(s32 player) {
    return choosing_entry(player) != nullptr;
}

void Menu_OpenCharacters(bool open[]) {
    u8 unlocked[4] = {0};

    character_unlock_bits(unlocked);
    for (s32 row = 0; row < SELECT_ROSTER; row++) {
        open[row] = Defs_TestBit(unlocked, row) != 0;
    }
}

int Menu_OfferedPacks(void) {
    return (int)Pack_CastCount();
}

TrialsShow Menu_PackShow(int place) {
    const Pack_Character *character = Pack_CastAt((size_t)place);
    if (character == nullptr || !Pack_CharacterOffered(character)) {
        return TRIALS_SHOW_HIDDEN; /* it did not load, or it is a body for bosses alone */
    }
    return TrialsRoster_Show(roster_in_force(), UI_SelectStateGet()->trial.campaign.pack, character->pack,
                             Pack_CastOpen((size_t)place));
}

/** Tells whether a pack character may be chosen. */
static bool pack_open(int place) {
    return Menu_PackShow(place) == TRIALS_SHOW_OPEN;
}

s32 Menu_FirstKind(s32 player) {
    for (int place = 0; roster_in_force() == TRIALS_ROSTER_PACK && place < Menu_OfferedPacks(); place++) {
        if (pack_open(place)) {
            return MENU_KIND_PACK + PACK_CHARACTER_FIRST + place;
        }
    }
    return (s32)((u32 *)g_characterSelectionMenuEntries)[(size_t)(player % SELECT_CORNERS) * 9u];
}

bool Menu_SeatIsBot(s32 player) {
    const UI_SelectTrial *trial = &UI_SelectStateGet()->trial;
    const u8 mode = g_gameSettings.controllerMode;
    const bool pair = mode == SELECT_MODE_TWO_PLAYER_TRIAL || mode == PLAY_MODE_TRIALS_GRAPH;
    return pair && player == UI_SELECT_SECOND && trial->count.bots > 0;
}

/** Finds the character number of a kind. */
static s32 kind_character(s32 kind) {
    const int pack = Menu_PackNumber(kind);
    return pack >= 0 ? pack : Key_GetCharacterPreviewModel(kind);
}

s32 Menu_FighterCharacter(s32 fighter) {
    return kind_character(((const SelectionScreenState *)g_characterSelectionMenu)->players[fighter].kind);
}

/** Puts a bot of a match on the level it was set to, or for a character that does not play on it on the hardest one, where every
 * character plays. */
static void fit_level(SelectionScreenPlayer *entry) {
    if (entry->leveled) {
        entry->level = Join_PlaysTier(kind_character(entry->kind), entry->wanted) ? entry->wanted : UI_SELECT_LEVELS - 1;
    }
}

int Menu_SetBotLevel(s32 fighter, s32 level) {
    SelectionScreenPlayer *entry = choosing_entry(fighter);
    if (entry == nullptr || !entry->leveled || !Join_PlaysTier(kind_character(entry->kind), level)) {
        return MOTECH_ERR_INVALID;
    }
    entry->wanted = level;
    entry->level = level;
    return MOTECH_OK;
}

int Menu_ChoosePlayerCharacter(s32 player, s32 row) {
    SelectionScreenPlayer *entry = choosing_entry(player);
    u8 unlocked[4] = {0};
    s32 kind;

    if (entry == nullptr || row < 0 || row >= SELECT_ROSTER + Menu_OfferedPacks()) {
        return MOTECH_ERR_INVALID;
    }
    if (row < SELECT_ROSTER) {
        character_unlock_bits(unlocked);
        if (!Defs_TestBit(unlocked, row)) {
            return MOTECH_ERR_INVALID;
        }
        kind = g_frontendKeyEntries[row].key;
    } else {
        if (!pack_open(row - SELECT_ROSTER)) {
            return MOTECH_ERR_INVALID;
        }
        kind = MENU_KIND_PACK + PACK_CHARACTER_FIRST + (row - SELECT_ROSTER);
    }
    if (entry->kind == kind) {
        return MOTECH_OK; /* the costume stays with the character */
    }
    entry->kind = kind;
    entry->choice = 0;
    fit_level(entry);
    return Menu_LoadCharacterPreview(entry, player);
}

void Menu_LeaveHiddenCharacters(void) {
    for (s32 player = 0; player < COM_SEAT_MAX; player++) {
        SelectionScreenPlayer *entry = choosing_entry(player);
        const int pack = entry != nullptr ? Menu_PackNumber(entry->kind) : -1;
        if (pack < 0 || pack_open(pack - PACK_CHARACTER_FIRST)) {
            continue;
        }
        entry->kind = g_frontendKeyEntries[SELECT_ROW_ALWAYS_OPEN].key;
        entry->choice = 0;
        fit_level(entry);
        const int status = Menu_LoadCharacterPreview(entry, player);
        if (status != MOTECH_OK) {
            G_Fatal("no preview model for the character of player %d: status %d", (int)player, status);
        }
    }
}

s32 Menu_CountCostumes(s32 player, s32 key) {
    if (Menu_PackNumber(key) >= 0) {
        return 1; /* a pack character has one look */
    }
    /* A profile counts no costume for a character it never earned one for: the first costume is always there. */
    if (player < 0 || player >= UI_SELECT_PLAYERS) {
        return 1;
    }
    const s32 earned = g_profileCharacterUnlockCounts[player][Key_GetCharacterPreviewModel(key)];

    return earned > 0 ? earned : 1;
}

/**
 * Steps a choosing player's costume to the next one the profile unlocked for the character.
 * @param player Player slot below UI_SELECT_PLAYERS.
 * @return MOTECH_OK or MOTECH_ERR_INVALID.
 */
int Menu_StepPlayerCostume(s32 player) {
    SelectionScreenPlayer *entry = choosing_entry(player);

    if (entry == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    entry->choice = (entry->choice + 1) % Menu_CountCostumes(player, entry->kind);
    return MOTECH_OK;
}

/**
 * Seats the match roster from the players who are ready. The seats past them hold nobody.
 * @param menu Selection whose fighters are all ready.
 */
static void seat_roster(const SelectionScreenState *menu) {
    for (s32 i = 0; i < (s32)(sizeof g_gameSettings.playerSettings / sizeof g_gameSettings.playerSettings[0]); i++) {
        Shared_PlayerSettingsRecord *slot = &g_gameSettings.playerSettings[i];

        slot->enabled = 0;
        /* the bots of a match take their seats from the join requests once it starts */
        if (i >= UI_SELECT_PLAYERS || menu->players[i].selectionState != SELECT_STATE_CONFIRMED || menu->players[i].leveled) {
            continue;
        }
        const s32 character = kind_character(menu->players[i].kind);
        slot->partner = Menu_SeatIsBot(i) ? PARTNER_CHOSEN : PARTNER_NONE;
        slot->locked = slot->partner != PARTNER_NONE;
        slot->watched = 0;
        slot->enabled = 1;
        slot->slot = (u8)i;
        Fighter_Seat(slot, (int)character);
        slot->variant = (u8)menu->players[i].choice;
        if (slot->partner) {
            Random_NameSeat(slot); /* no profile names a bot */
        }
        if (g_gameSettings.controllerMode == SELECT_MODE_ONE_PLAYER_TRIAL) {
            g_profileCharacterSelections[(size_t)i * 400] = (unsigned char)character;
        }
    }
}

/**
 * Tells whether the character a fighter stands on may be locked in: it is open, and the look of a pack character loads.
 * @param entry The fighter.
 * @return True for such a character.
 */
static bool may_lock(const SelectionScreenPlayer *entry) {
    const int pack = Menu_PackNumber(entry->kind);
    if (pack >= 0) {
        return pack - PACK_CHARACTER_FIRST < Menu_OfferedPacks() && pack_open(pack - PACK_CHARACTER_FIRST) && Fighter_Ready(pack);
    }
    u8 unlocked[4] = {0};
    character_unlock_bits(unlocked);
    return Defs_TestBit(unlocked, Key_FindCharacterPreviewRow(entry->kind)) != 0;
}

/** Hands the teams the fighters chose to the match, or none for a match without teams. */
static void take_teams(const SelectionScreenState *menu) {
    uint32_t teams[COM_SEAT_MAX] = {0};
    uint32_t people = 0, count = 0;
    for (int i = 0; menu->teams > 0 && i < COM_SEAT_MAX; i++) {
        if (menu->players[i].selectionState == SELECT_STATE_CONFIRMED) {
            teams[count++] = (uint32_t)menu->players[i].team;
            people += !menu->players[i].leveled;
        }
    }
    G_TeamsTake(teams, people, count);
}

/**
 * Finds the player who chooses for a fighter or made it ready. Anybody else's own fighter answers for itself.
 * @param menu The page.
 * @param fighter The fighter.
 * @return The player.
 */
static s32 player_of(const SelectionScreenState *menu, s32 fighter) {
    SelectFighter fighters[COM_SEAT_MAX];
    read_fighters(menu, fighters);
    const int player = SelectCrew_Player(&menu->crew, fighters, fighter);
    if (player != SELECT_NOBODY) {
        return player;
    }
    return fighter < UI_SELECT_PLAYERS && !menu->players[fighter].bot ? fighter : 0;
}

/**
 * Makes a fighter ready.
 * @param player Fighter of the match.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or the refusal of the join request.
 */
int Menu_ConfirmPlayerCharacter(s32 player) {
    SelectionScreenPlayer *entry = choosing_entry(player);

    if (entry == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    const int pack = Menu_PackNumber(entry->kind);
    if (!may_lock(entry)) {
        return MOTECH_ERR_INVALID;
    }
    if (pack >= 0) {
        Fighter_PlaySelect(pack);
    }
    if (entry->leveled) {
        const int kept = Join_SeatBot(entry->request, kind_character(entry->kind), entry->level);
        if (kept != MOTECH_OK) {
            return kept;
        }
    }
    SelectionScreenState *menu = g_characterSelectionMenu;
    SelectCrew_Confirmed(&menu->crew, player_of(menu, player), player);
    entry->selectionState = SELECT_STATE_CONFIRMED;
    entry->step = SELECT_STEP_DONE;
    entry->tintFramesLeft = 1;
    Preview_SetPreviewTransformUpdate(&entry->model, 0);
    Menu_AssignPicks();
    return MOTECH_OK;
}

/**
 * Seats the match roster from a page whose fighters are all ready and opens the page that follows.
 * @param menu The page.
 * @return MOTECH_OK or the refusal of that page.
 */
static int leave_ready(const SelectionScreenState *menu) {
    seat_roster(menu);
    take_teams(menu);
    if (g_gameSettings.controllerMode == SELECT_MODE_ONE_PLAYER_TRIAL) {
        (void)Selection_DestroyCharacterSelectionMenu();
        G_ScreenSwitch(SELECT_NEXT_TRIAL_CATALOG);
        return MOTECH_OK;
    }
    if (menu->players[0].leveled) { /* the people come first, so there are none, and bots choose no weapons */
        (void)Selection_DestroyCharacterSelectionMenu();
        const int closed = UI_ScreenClose(UI_SELECT_OWNER_CHARACTER);
        return closed != MOTECH_OK ? closed : G_MenuOpenMatchOptions();
    }
    const bool run = g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH;
    const int status = run ? TrialsFlow_Begin() : Equip_BeginSelection();
    if (status != MOTECH_OK) {
        return status;
    }
    (void)Selection_DestroyCharacterSelectionMenu();
    if (run) {
        G_ScreenSwitch(SELECT_NEXT_TRIAL_CATALOG); /* a run starts with the own weapons, so there is no rack to choose yet */
        return MOTECH_OK;
    }
    G_FrontendSetModeOne(1);
    G_ScreenSwitch(UI_SELECT_OWNER_EQUIPMENT);
    return MOTECH_OK;
}

int G_MenuReadyStep(double seconds) {
    SelectionScreenState *menu = g_characterSelectionMenu;
    if (menu == nullptr || UI_ScreenTop(UI_LAYER_MENU) != UI_SELECT_OWNER_CHARACTER) {
        return MOTECH_OK;
    }
    menu->all_ready = Menu_CountPendingCharacterSelections() == 0 ? menu->all_ready + seconds : 0.0;
    if (menu->all_ready < MENU_READY_SECONDS) {
        return MOTECH_OK;
    }
    menu->all_ready = 0.0;
    return leave_ready(menu);
}

int G_MenuContinueTrials(void) {
    const s32 character = g_profileCharacterSelections[0];
    const s32 row = Key_FindKeyIndex(character);
    u8 unlocked[4] = {0};

    g_gameSettings.controllerMode = SELECT_MODE_ONE_PLAYER_TRIAL;
    character_unlock_bits(unlocked);
    if (g_frontendKeyEntries[row].characterIndex != character || !Defs_TestBit(unlocked, row)) {
        (void)fprintf(stderr, "trials: the loaded player has character %d, which plays no trial\n", (int)character);
        return MOTECH_ERR_INVALID;
    }
    for (size_t i = 0; i < sizeof g_gameSettings.playerSettings / sizeof g_gameSettings.playerSettings[0]; i++) {
        g_gameSettings.playerSettings[i].enabled = 0;
    }
    Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[0];
    seat->locked = 0;
    seat->watched = 0;
    seat->enabled = 1;
    seat->slot = 0;
    seat->variant = 0;
    Fighter_Seat(seat, (int)character);
    return UI_ScreenOpen(SELECT_NEXT_TRIAL_CATALOG);
}

int Menu_ReopenPlayerCharacter(s32 player) {
    SelectionScreenState *menu = g_characterSelectionMenu;

    if (menu == nullptr || player < 0 || player >= COM_SEAT_MAX ||
        menu->players[player].selectionState != SELECT_STATE_CONFIRMED) {
        return MOTECH_ERR_NOT_FOUND;
    }
    SelectionScreenPlayer *entry = &menu->players[player];
    entry->selectionState = SELECT_STATE_CHOOSING;
    entry->step = SelectStep_Before(SELECT_STEP_DONE, entry->leveled, menu->teams > 0);
    entry->choice = 0;
    Preview_SetPreviewTransformUpdate(&menu->players[player].model, 1);
    return MOTECH_OK;
}

int Menu_AcceptStep(s32 fighter) {
    SelectionScreenPlayer *entry = choosing_entry(fighter);
    if (entry == nullptr || !may_lock(entry)) {
        return MOTECH_ERR_INVALID;
    }
    const SelectionScreenState *menu = g_characterSelectionMenu;
    const SelectStep next = SelectStep_After(entry->step, entry->leveled, menu->teams > 0);
    if (next == SELECT_STEP_DONE) {
        return Menu_ConfirmPlayerCharacter(fighter);
    }
    entry->step = next;
    return MOTECH_OK;
}

int Menu_StepBack(s32 fighter) {
    SelectionScreenPlayer *entry = choosing_entry(fighter);
    if (entry == nullptr || entry->step == SELECT_STEP_FIGHTER) {
        return MOTECH_ERR_NOT_FOUND;
    }
    entry->step = SelectStep_Before(entry->step, entry->leveled, true);
    return MOTECH_OK;
}

SelectStep Menu_FighterStep(s32 fighter) {
    const SelectionScreenPlayer *entry = choosing_entry(fighter);
    return entry != nullptr ? entry->step : SELECT_STEP_DONE;
}

void Menu_ReturnToGrid(s32 fighter) {
    SelectionScreenPlayer *entry = choosing_entry(fighter);
    if (entry != nullptr) {
        entry->step = SELECT_STEP_FIGHTER;
    }
}

int Menu_SetFighterTeam(s32 fighter, s32 team) {
    SelectionScreenPlayer *entry = choosing_entry(fighter);
    const bool chooses = entry != nullptr && entry->step == SELECT_STEP_TEAM;
    if (!chooses) {
        return MOTECH_ERR_INVALID;
    }
    const SelectionScreenState *menu = g_characterSelectionMenu;
    if (team < 0 || team >= menu->teams) {
        return MOTECH_ERR_INVALID;
    }
    entry->team = team;
    return MOTECH_OK;
}

int Menu_TakeChoiceBack(s32 fighter) {
    SelectionScreenState *menu = g_characterSelectionMenu;
    SelectFighter fighters[COM_SEAT_MAX];
    if (menu == nullptr || fighter < 0 || fighter >= COM_SEAT_MAX) {
        return MOTECH_ERR_NOT_FOUND;
    }
    const s32 player = player_of(menu, fighter);
    read_fighters(menu, fighters);
    const int last = SelectCrew_Last(&menu->crew, fighters, player, 0, COM_SEAT_MAX);
    if (last == SELECT_NOBODY) {
        return MOTECH_ERR_NOT_FOUND;
    }
    SelectCrew_Reopened(&menu->crew, player, last);
    const int status = Menu_ReopenPlayerCharacter(last);
    Menu_AssignPicks();
    return status;
}

/** Finds the greatest number that divides both of two numbers over zero. */
static u32 common_factor(u32 a, u32 b) {
    while (b != 0) {
        const u32 rest = a % b;
        a = b;
        b = rest;
    }
    return a;
}

/**
 * Draws the walk of a wheel through a count of fighters.
 * @param rows The count, over 1.
 * @return The wheel, before its first step.
 */
static RandomWheel draw_wheel(u32 rows) {
    RandomWheel wheel = {.rows = rows, .at = (u32)Graphu64_NextRandom() % rows, .step = 1 + (u32)Graphu64_NextRandom() % (rows - 1)};
    while (common_factor(wheel.step, rows) != 1) {
        wheel.step = wheel.step % (rows - 1) + 1;
    }
    return wheel;
}

/**
 * Tells whether the question mark may show a fighter in this frame: one that is open, and of the pack characters one whose look is
 * loaded. A worker reads the others meanwhile.
 * @param row The row of the roster, or SELECT_ROSTER plus the place of a pack character in the cast.
 * @param unlocked One bit for each row of the roster.
 * @return True for a fighter that Menu_ConfirmPlayerCharacter takes.
 */
static bool showable(s32 row, u8 unlocked[4]) {
    if (row < SELECT_ROSTER) {
        return Defs_TestBit(unlocked, row) != 0;
    }
    return pack_open(row - SELECT_ROSTER) && Fighter_WheelReady(PACK_CHARACTER_FIRST + row - SELECT_ROSTER);
}

void Menu_RandomizeCharacterPreview(s32 player) {
    SelectionScreenPlayer *entry = choosing_entry(player);
    u8 unlocked[4] = {0};

    if (entry == nullptr) {
        return;
    }
    const u32 rows = (u32)(SELECT_ROSTER + Menu_OfferedPacks());
    RandomWheel *wheel = &s_wheels[player];
    if (wheel->rows != rows) {
        *wheel = draw_wheel(rows);
    }
    character_unlock_bits(unlocked);
    const s32 before = entry->kind;
    for (u32 i = 0; i < rows && entry->kind == before; i++) {
        wheel->at = (wheel->at + wheel->step) % rows;
        if (!showable((s32)wheel->at, unlocked)) {
            continue;
        }
        const int status = Menu_ChoosePlayerCharacter(player, (s32)wheel->at);
        if (status != MOTECH_OK) {
            G_Fatal("no preview for the random fighter %u of player %d: status %d", (unsigned)wheel->at, (int)player, status);
        }
    }
    if (entry->kind != before) {
        entry->choice = entry->leveled ? 0 : (s32)((u32)Graphu64_NextRandom() % (u32)Menu_CountCostumes(player, entry->kind));
    }
}

s32 Menu_CountPendingCharacterSelections(void) {
    s32 count = 0;
    s32 i;

    for (i = 0; g_characterSelectionMenu != nullptr && i < COM_SEAT_MAX; i++) {
        if ((u32) (((SelectionScreenState *)(g_characterSelectionMenu))->players[i].selectionState - 1) < 2) {
            count++;
        }
    }
    return count;
}

#if defined(VERSION_US)
unsigned int k_CharacterUnlocksEncodedWords[1] = {
    0x595F3165,
};
#endif

#if defined(VERSION_EU_X)
unsigned int k_CharacterUnlocksEncodedWordsBlock2[1] = {
    0x0044333C,
};
#endif

#if defined(VERSION_EU)
unsigned int k_CharacterUnlocksEncodedWordsBlock3[1] = {
    0x01770178,
};
#endif

#if defined(VERSION_DE)
unsigned int k_CharacterUnlocksEncodedWordsBlock1[1] = {
    0x0042148C,
};
#endif
