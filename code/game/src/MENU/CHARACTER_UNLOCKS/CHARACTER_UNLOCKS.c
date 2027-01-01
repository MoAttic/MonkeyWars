#include <math.h>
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
#include "ui/screens/bay_view.h"
#include "ui/screens/select_state.h"
#include "ui/ui_screen.h"
#include "motech/status.h"

#include "ui/preview_bay.h"
#include "ui/preview_blink.h"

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
#include "PORT/QUICKMATCH.H"
#include "PORT/SCREEN_SWITCH.H"
#include "PORT/TEAM_ASSIGN.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_MELEE.H"
#include "PORT/FIGHTER_ROSTER.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/FIGHTER_SOUND.H"
#include "PORT/TRIAL_PARTNER.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "assets/pack_cast.h"

extern s32 Selection_DestroyCharacterSelectionMenu(void);
extern void Random_NameSeat(Shared_PlayerSettingsRecord *player);
extern void Player_InitializeProfileSlot(s32 slot);

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileCharacterUnlockCounts ((u8 (*)[0x190])(ProfileStorage() + 0x57))


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotIndices ProfilePlayerBytes()


#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#define g_profileUnlockedTrialBits ((u8 *)(ProfileStorage() + 0x54))




extern s32 Player_TestAchievementFlag7(void *profile, s32 character);
extern s32 Defs_TestBit(void *bitArray, s32 index);

extern void Defs_SetBitValue(u8 *bits, s32 index, s32 value);

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileCharacterSelections ((unsigned char *)(ProfileStorage() + 0xf))

/** Takes every tint off what the model drawers draw next. */
static void clear_fill(void) {
    g_menuModelFillEnabled = 0;
    for (int i = 0; i < 4; i++) {
        g_menuModelFillColor[i] = 255.0f;
    }
}

/** The starters, by the corner that opens on each: Turok, the Mantid Drone, the Elite Guard and
 * Adon. They stand around the question mark and are open in every play mode, so no seat opens on a
 * character it may not choose. */
static const s32 k_starters[SELECT_CORNERS] = {0, 1, 7, 5};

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
            const Pack_Preview *const own = &Pack_CastByNumber(pack)->preview;
            subject = (PreviewSubject){.aside = own->right, .up = own->up};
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

/** One portrait to draw: the model of a seated player, and the light over its window. */
typedef struct Portrait {
    ModelPreview *model;
    float light; /* the alpha of the blink of its window, 0 for none */
    int pack;   /* the number of a pack character, drawn from its look and not from the model, 0 for none */
    float turn; /* degrees a pack character stands turned */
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

/** Shows the next fighter on every question mark, thirty a second as the cartridge does, and
 * forgets the walk of a fighter whose cursor left. A faster build steps the pose of the fighter on show in between. */
static void turn_wheels(void) {
    static float seconds;
    const bool due = Game_TimerStep(&seconds, (float)g_tickSeconds, Game_StepSeconds(GAME_AUTHORED_STEP));
    for (s32 player = 0; player < COM_SEAT_MAX; player++) {
        if (wheel_turns(player)) {
            if (due) {
                Menu_RandomizeCharacterPreview(player);
            }
        } else {
            s_wheels[player] = (RandomWheel){0};
        }
    }
}

/** The fighters of the Trials, of a paused match or of CAREER STATS, by corner. */
static BayFighter s_tree_fighters[BAY_CORNERS];
static_assert(BAY_CORNERS == SELECT_CORNERS, "the corners of character select");
/** Their 3D box: CAREER STATS has one of its own. */
static int s_tree_view = UI_SELECT_ID_TREE_VIEW;

void Menu_ShowTreeFighters(const BayFighter fighters[BAY_CORNERS]) {
    memcpy(s_tree_fighters, fighters, sizeof s_tree_fighters);
    s_tree_view = UI_SELECT_ID_TREE_VIEW;
}

void Menu_ShowCareerFighter(BayFighter fighter) {
    Menu_ShowTreeFighters((const BayFighter[BAY_CORNERS]){[PREVIEW_BAY_UPPER] = fighter});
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
 * Finds the light over the window of a seat: the blink of its fighter, or of one who was locked in in the same corner and gave the
 * window up at once, to the fighter who shares the corner or to the next set.
 * @param menu The page.
 * @param seat The seat, which is on show.
 * @return The alpha of the light, 0 for none.
 */
static float light_of(const SelectionScreenState *menu, int seat) {
    float light = 0.0f;
    for (int i = seat % SELECT_CORNERS; i < COM_SEAT_MAX; i += SELECT_CORNERS) {
        const int window = i - menu->first;
        const bool here = window >= 0 && window < UI_SELECT_SEATS; /* a fighter of the set on show */
        const bool shown = here && UI_SelectSeatOnShow(window);
        if (window == seat || !shown) {
            light = fmaxf(light, preview_blink_alpha(menu->players[i].blink));
        }
    }
    return light;
}

/**
 * Collects the portraits of the set of fighters the character page shows.
 * @param menu The page.
 * @param out Receives them, untouched for a free seat and for a fighter with no window now.
 */
static void collect_fighters(SelectionScreenState *menu, Portrait out[UI_SELECT_SEATS]) {
    for (int i = 0; i < UI_SELECT_SEATS; i++) {
        SelectionScreenPlayer *entry = &menu->players[menu->first + i];
        const bool drawn = entry->selectionState == 1 || entry->selectionState == 3;
        if (drawn && UI_SelectSeatOnShow(i)) {
            const int pack = entry->number >= PACK_CHARACTER_FIRST ? entry->number : 0;
            out[i] = (Portrait){.model = &entry->model, .light = light_of(menu, i), .pack = pack};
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
    if (top == UI_SELECT_OWNER_CHARACTER && menu != NULL) {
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
                /* The rack of the next player takes the corner in the frame of the OK, so the window blinks for both. */
                out[i].light = fmaxf(preview_blink_alpha(g_equipmentAndResultsScreen->panels[i].blink),
                                     preview_blink_alpha(g_equipmentAndResultsScreen->panels[i + SELECT_CORNERS].blink));
            }
        }
        return UI_SELECT_ID_EQUIP_VIEW;
    }
    bool stands = false;
    for (int i = 0; i < BAY_CORNERS; i++) {
        const BayFighter *fighter = &s_tree_fighters[i];
        out[i] = (Portrait){.model = fighter->model, .pack = fighter->pack, .turn = fighter->turn};
        stands = stands || fighter->model != NULL;
    }
    return stands ? s_tree_view : UI_SELECT_ID_NONE;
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
    const s32 number = menu->players[menu->first + seat].number;
    return s_bays[seat].shown.id == (number >= PACK_CHARACTER_FIRST ? (uint64_t)number : BAY_MODEL);
}

/**
 * Forgets the fighter of a bay that cannot be drawn any more: the model of a seat on the page before, or a look that a live
 * reload took away.
 * @param seat The bay.
 * @param view The id of the first player's 3D box on the page.
 */
static void forget_lost(int seat, int view) {
    const uint64_t shown = s_bays[seat].shown.id;
    const bool stale = shown == BAY_MODEL && view != s_bays_view;
    const bool unready = shown > BAY_MODEL && !Fighter_Ready((int)shown);
    if (stale || unready) {
        s_bays[seat] = (MoTechViewportBay){0};
    }
}

/** Finds what the bay of a portrait is asked to show: a pack character by its number, a preview model, or 0 for nobody. */
static uint64_t content_of(const Portrait *portrait) {
    if (portrait->model == NULL) {
        return 0;
    }
    return portrait->pack != 0 ? (uint64_t)portrait->pack : BAY_MODEL;
}

/**
 * Steps one bay to the fighter of its portrait and leaves in the portrait what the bay shows now: the fighter asked for, the one
 * before him while he loads, or none.
 * @param portrait The portrait.
 * @param seat The bay.
 * @param view The id of the first player's 3D box on the page.
 * @return True when the page has to be built again: the bay starts or ends to wait, or its look did not load and the player moves off it.
 */
static bool step_bay(Portrait *portrait, int seat, int view) {
    MoTechViewportBay *bay = &s_bays[seat];
    const MoTechBayContent wanted = {.id = content_of(portrait)};
    const int pack = wanted.id > BAY_MODEL ? (int)wanted.id : 0;
    forget_lost(seat, view);
    const bool ready = pack == 0 || Fighter_PortraitReady(pack, seat);
    uint64_t released = 0;
    const int status = motech_viewport_bay_step(bay, &wanted, ready, &released);
    if (status != MOTECH_OK) {
        G_Fatal("the bay of player %d does not step to character %d: %s", seat, pack, motech_status_name(status));
    }
    if (released > BAY_MODEL) {
        Fighter_LeavePortrait(seat);
    }
    if (bay->shown.id == 0) {
        portrait->model = NULL;
    }
    portrait->pack = bay->shown.id > BAY_MODEL ? (int)bay->shown.id : 0;
    const Pack_Character *character = pack != 0 && !ready ? Pack_CastByNumber(pack) : NULL;
    const bool hides = character != NULL && character->hidden && Menu_PlayerIsChoosing(Menu_FirstOnShow() + seat);
    return UI_SelectStateGet()->waiting[seat] != Menu_BayWaits(seat) || hides;
}

/**
 * Steps the bays to the fighters of the page. A bay with none shows the glass of a free seat, so the page is built again in the
 * frame a bay asks for it.
 * @param portraits The portraits.
 * @param view The id of the first player's 3D box on the page.
 */
static void step_bays(Portrait portraits[UI_SELECT_SEATS], int view) {
    const uint64_t upper = content_of(&portraits[PREVIEW_BAY_UPPER]);
    bool changed = false;
    for (int i = 0; i < UI_SELECT_SEATS; i++) {
        changed = step_bay(&portraits[i], i, view) || changed;
    }
    s_bays_view = view;
    /* the upper bay shows another fighter than the page asks for, or none yet */
    UI_SelectStateGet()->career_waits = view == UI_SELECT_ID_CAREER_VIEW && s_bays[PREVIEW_BAY_UPPER].shown.id != upper;
    const bool picking = view == UI_SELECT_ID_CHARACTER_VIEW || view == UI_SELECT_ID_EQUIP_VIEW;
    if (changed && picking) {
        const int status = UI_ScreenRefresh(UI_ScreenTop(UI_LAYER_MENU));
        if (status != MOTECH_OK) {
            G_Fatal("the select page does not build again: status %d", status);
        }
    }
}

/**
 * Draws the fighter of one bay inside it.
 * @param portrait The portrait, with a model.
 * @param seat The bay.
 * @param target The size of the picture.
 * @param bay The rectangle of the bay in it.
 * @param slides Whether the window of the bay slides in from the left edge.
 */
static void draw_portrait(const Portrait *portrait, int seat, MoTechViewportSize target, MwuiRect bay, bool slides) {
    if (!show_in_bay(portrait->model, portrait->pack, seat, target, bay)) {
        return;
    }
    g_selectPreviewState.scissor = (R_Scissor){(int32_t)bay.x0, (int32_t)bay.y0, (uint32_t)(bay.x1 - bay.x0), (uint32_t)(bay.y1 - bay.y0), true};
    g_selectPreviewState.preview = true;
    g_selectPreviewState.slides = slides;
    g_selectPreviewState.owner = (uint64_t)seat + 1u;
    clear_fill();
    /* The parts of a portrait share one depth, cleared of the world and of the portrait before. */
    Hud_DepthClear();
    if (portrait->pack != 0) {
        Fighter_DrawPortrait(portrait->pack, seat, portrait->turn);
    } else {
        Preview_DrawModelPreview(portrait->model);
    }
}

/**
 * Lays the light of a blink over the whole window of a bay, its fighter and the black around him.
 * @param bay The window in target pixels.
 * @param to The scale from there to the grid of the fills.
 * @param light The alpha of the light, 0 to 255, 0 for none.
 */
static void flash_bay(MwuiRect bay, BayScale to, float light) {
    if (light > 0.0f) {
        Hud_Fill(bay.x0 * to.x, bay.y0 * to.y, bay.x1 * to.x, bay.y1 * to.y, (uint8_t)PREVIEW_BLINK_RED, (uint8_t)PREVIEW_BLINK_GREEN,
                 (uint8_t)PREVIEW_BLINK_BLUE, (uint8_t)light);
    }
}

/**
 * Draws the bays of the character and loadout pages into the open frame: the bay of each seated player black, then the
 * portrait inside it and the light of a choice just made over both. A bay keeps its fighter until the next one is ready, and one with none yet keeps the glass of the page.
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
    const BayScale to = BayView_Scale((float)target_w, (float)target_h, g_hudReferenceViewportWidth, g_hudReferenceViewportHeight);
    const int seats = view == UI_SELECT_ID_CHARACTER_VIEW ? UI_SELECT_SEATS : SELECT_CORNERS;
    /* The window of CAREER STATS slides in from the left edge, so the black lies all the way under it. */
    const bool slides = view == UI_SELECT_ID_CAREER_VIEW;
    for (int i = 0; i < seats; i++) {
        const int status = UI_SelectViewportRect(view + i, (float)target_w, (float)target_h, &bays[i]);
        if (status != MOTECH_OK) {
            /* invariant: every view of the pages has a bay in a target with a size */
            G_Fatal("the select pages have no bay for player %d in a %ux%u target: status %d", i, (unsigned)target_w,
                    (unsigned)target_h, status);
        }
        if (portraits[i].model != NULL) {
            Hud_Fill(slides ? 0.0f : bays[i].x0 * to.x, bays[i].y0 * to.y, bays[i].x1 * to.x, bays[i].y1 * to.y, 0, 0, 0, 255);
        }
    }
    for (int i = 0; fighters && i < seats; i++) {
        if (portraits[i].model != NULL) {
            draw_portrait(&portraits[i], i, (MoTechViewportSize){target_w, target_h}, bays[i], slides);
            flash_bay(bays[i], to, portraits[i].light);
        }
    }
    clear_fill();
    g_selectPreviewState = (R_ModelState){0};
}

/** The busts of the cartridge: the class of their definitions, the number of the first character among those, the model id all of them
 * have and the animation of one who breathes. */
enum { BUST_CLASS = 9, BUST_CHARACTERS = 911, BUST_MODEL = 75, BUST_BREATHES = 24000 };

/**
 * Loads the bust of a roster row. The table of the cartridge gives its size, its place, its turn and its tilt for each corner, and the
 * bay frames it by its shape (Preview_Measure).
 * @param model Receives the preview.
 * @param row Row of the roster table.
 * @param corner The corner.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when the loaded world holds no such model.
 */
static int load_portrait(ModelPreview *model, const CharacterRosterRow *row, s32 corner) {
    const CVector3 scale = {row->scale[corner], row->scale[corner], row->scale[corner]};
    const bool loaded = Preview_InitModelPreview(model, BUST_CLASS, row->characterIndex + BUST_CHARACTERS, BUST_MODEL, BUST_BREATHES, scale,
                                                 row->position[corner], row->rotationY[corner], row->flags[corner]) != NULL;
    if (!loaded) {
        return MOTECH_ERR_NOT_FOUND;
    }
    model->swarm = row->characterIndex == CHARACTER_MANTID_MITES;
    return MOTECH_OK;
}

int Menu_LoadLoadoutPreview(ModelPreview *model, s32 character, s32 player) {
    if (model == NULL || player < 0 || player >= UI_SELECT_PLAYERS) {
        return MOTECH_ERR_INVALID;
    }
    if (!Fighter_OnRoster(character)) {
        return MOTECH_ERR_INVALID;
    }
    return load_portrait(model, &g_frontendKeyEntries[Fighter_RosterRow(character)], player % SELECT_CORNERS);
}

/**
 * Loads the preview model of the character a fighter's entry names, placed for the panel of its corner.
 * @param entry Entry of the fighter, with the number of its character set.
 * @param player Fighter of the match.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_NOT_FOUND.
 */
int Menu_LoadCharacterPreview(SelectionScreenPlayer *entry, s32 player) {
    if (entry == NULL || player < 0 || player >= COM_SEAT_MAX) {
        return MOTECH_ERR_INVALID;
    }
    if (entry->number >= PACK_CHARACTER_FIRST) {
        return Pack_CastByNumber(entry->number) != nullptr ? MOTECH_OK : MOTECH_ERR_INVALID;
    }
    return Menu_LoadLoadoutPreview(&entry->model, entry->number, player % SELECT_CORNERS);
}

/** Play modes of the two trials of the cartridge. */
static constexpr u8 SELECT_MODE_ONE_PLAYER_TRIAL = 1;
static constexpr u8 SELECT_MODE_TWO_PLAYER_TRIAL = 2;

bool Menu_InTrial(void) {
    const u8 mode = g_gameSettings.controllerMode;
    const bool cartridge = mode >= SELECT_MODE_ONE_PLAYER_TRIAL && mode <= TRIALS_PLAY_FRAG_FEST;
    return cartridge || mode == PLAY_MODE_TRIALS_GRAPH;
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
 * Works out which of the seventeen characters are open in the current trial kind: the starters and
 * those the profiles unlocked.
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
    for (i = 0; i < SELECT_CORNERS; i++) {
        Defs_SetBitValue(bits, Fighter_RosterRow(k_starters[i]), 1);
    }
    for (i = 0; i < UI_SELECT_ROSTER; i++) {
        const bool open = Defs_TestBit(bits, i) != 0;
        const TrialsShow show = TrialsRoster_Show(roster_in_force(), UI_SelectStateGet()->trial.campaign.pack, "", open);
        Defs_SetBitValue(bits, i, show == TRIALS_SHOW_OPEN);
    }
}

/** Selection states of a seated player. */
enum { SELECT_STATE_CHOOSING = 1, SELECT_STATE_CONFIRMED = 3 };
/** Page a one player trial opens after the character, the trial catalog. */
static constexpr int SELECT_NEXT_TRIAL_CATALOG = 10;
/** The map of the trials of two players. */
static constexpr int SELECT_NEXT_PAIR_CATALOG = 15;

/** True when the fighter has a seat in the open selection and that seat is in the state. */
static bool seat_in_state(const SelectionScreenState *menu, s32 player, s32 state) {
    if (menu == nullptr || player < 0 || player >= COM_SEAT_MAX) {
        return false;
    }
    return (s32)menu->players[player].selectionState == state;
}

/**
 * Finds the entry of a fighter whose character may still change.
 * @param player Fighter of the match.
 * @return The entry, or nullptr with no open selection, for a number out of range or for a fighter who is ready.
 */
static SelectionScreenPlayer *choosing_entry(s32 player) {
    SelectionScreenState *menu = g_characterSelectionMenu;
    if (!seat_in_state(menu, player, SELECT_STATE_CHOOSING)) {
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
    for (s32 row = 0; row < UI_SELECT_ROSTER; row++) {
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

/**
 * Finds the fighter the page puts a player on by itself: in the campaign of a pack its first own one that may be chosen.
 * @param character The character of the cartridge for every other play mode, and for a pack with nobody to choose, where the
 *                  confirm refuses it.
 * @return The number.
 */
static s32 fighter_of_campaign(s32 character) {
    for (int place = 0; roster_in_force() == TRIALS_ROSTER_PACK && place < Menu_OfferedPacks(); place++) {
        if (pack_open(place)) {
            return PACK_CHARACTER_FIRST + place;
        }
    }
    return character;
}

s32 Menu_FirstFighter(s32 player) {
    return fighter_of_campaign(k_starters[player % SELECT_CORNERS]);
}

bool Menu_SeatIsBot(s32 player) {
    const UI_SelectTrial *trial = &UI_SelectStateGet()->trial;
    const u8 mode = g_gameSettings.controllerMode;
    const bool pair = mode == SELECT_MODE_TWO_PLAYER_TRIAL || mode == PLAY_MODE_TRIALS_GRAPH;
    return pair && player == UI_SELECT_SECOND && trial->count.bots > 0;
}

/** Puts a bot of a match on the level it was set to, or for a character that does not play on it on the hardest one, where every
 * character plays. */
static void fit_level(SelectionScreenPlayer *entry) {
    if (entry->leveled) {
        entry->level = Join_PlaysTier(entry->number, entry->wanted) ? entry->wanted : UI_SELECT_LEVELS - 1;
    }
}

/**
 * Stands a fighter who is not ready on another character, in its first costume and on a level it plays. The number, the costume, the
 * level and the bust change together or not at all, so no bay shows somebody else than the seat gets.
 * @param entry The fighter.
 * @param player Its place in the match.
 * @param number The character.
 * @return MOTECH_OK, or the refusal of the bust.
 */
static int stand_on(SelectionScreenPlayer *entry, s32 player, s32 number) {
    const s32 before = entry->number, worn = entry->choice;
    entry->number = number;
    entry->choice = 0;
    const int status = Menu_LoadCharacterPreview(entry, player);
    if (status != MOTECH_OK) {
        entry->number = before;
        entry->choice = worn;
        (void)Menu_LoadCharacterPreview(entry, player); /* the bust it had, or an empty bay */
        return status;
    }
    fit_level(entry);
    return MOTECH_OK;
}

/** Tells whether a character may be chosen in the play mode in force. */
static bool offered(s32 number) {
    if (number >= PACK_CHARACTER_FIRST) {
        return number - PACK_CHARACTER_FIRST < Menu_OfferedPacks() && pack_open(number - PACK_CHARACTER_FIRST);
    }
    u8 unlocked[4] = {0};
    character_unlock_bits(unlocked);
    return Defs_TestBit(unlocked, Fighter_RosterRow(number)) != 0;
}

int Menu_ChoosePlayerCharacter(s32 player, s32 cell) {
    SelectionScreenPlayer *entry = choosing_entry(player);
    if (entry == nullptr || cell < 0 || cell >= UI_SELECT_ROSTER + Menu_OfferedPacks()) {
        return MOTECH_ERR_INVALID;
    }
    const s32 number = Fighter_OfCell(cell);
    if (!offered(number)) {
        return MOTECH_ERR_INVALID;
    }
    return entry->number == number ? MOTECH_OK : stand_on(entry, player, number); /* the costume stays with the character */
}

void Menu_LeaveHiddenCharacters(void) {
    for (s32 player = 0; player < COM_SEAT_MAX; player++) {
        SelectionScreenPlayer *entry = choosing_entry(player);
        if (entry == nullptr || entry->number < PACK_CHARACTER_FIRST || offered(entry->number)) {
            continue;
        }
        const int status = stand_on(entry, player, Menu_FirstFighter(player));
        if (status != MOTECH_OK) {
            G_Fatal("no preview model for the character of player %d: status %d", (int)player, status);
        }
    }
}

bool Menu_InCategory(SelectCategory category, s32 number) {
    switch (category) {
    case SELECT_CATEGORY_RAGE_WARS:
        return number < PACK_CHARACTER_FIRST;
    case SELECT_CATEGORY_MELEE_ONLY:
        return Fighter_IsMeleeOnly(number) != 0;
    case SELECT_CATEGORY_MODS:
        return number >= PACK_CHARACTER_FIRST;
    case SELECT_CATEGORY_ALL:
        break;
    }
    return true;
}

/** Tells whether a character of a category may be chosen. */
static bool offered_in(SelectCategory category, s32 number) {
    return Menu_InCategory(category, number) && offered(number);
}

/** No fighter: a category that has nobody to choose. */
static constexpr s32 SELECT_NO_FIGHTER = -1;

/** Finds the first fighter of a category that may be chosen, the roster before the cast, or SELECT_NO_FIGHTER. */
static s32 first_of(SelectCategory category) {
    for (s32 cell = 0; cell < UI_SELECT_ROSTER + Menu_OfferedPacks(); cell++) {
        const s32 number = Fighter_OfCell(cell);
        if (offered_in(category, number)) {
            return number;
        }
    }
    return SELECT_NO_FIGHTER;
}

/** Tells whether a category has a fighter who may be chosen. */
static bool has_fighters(SelectCategory category) {
    return first_of(category) != SELECT_NO_FIGHTER;
}

/** Shows a category from the start of its ring, which turns to the cursors again since every character may have another square. */
static void show_category(UI_SelectState *state, SelectCategory category) {
    state->category = category;
    state->ring.turn = 0;
    for (int seat = 0; seat < UI_SELECT_SEATS; seat++) {
        state->ring.column[seat] = -1;
    }
}

void Menu_TurnCategory(void) {
    UI_SelectState *state = UI_SelectStateGet();
    show_category(state, SelectCategory_Next(state->category, has_fighters));
}

/**
 * Moves the fighter of a seat into the category in force while somebody chooses its character.
 * @param state The select state.
 * @param seat The seat of the page.
 * @param first The first fighter of the category.
 */
static void keep_seat(UI_SelectState *state, s32 seat, s32 first) {
    const s32 fighter = Menu_FirstOnShow() + seat;
    SelectionScreenPlayer *entry = choosing_entry(fighter);
    const bool chosen = entry != nullptr && entry->step == SELECT_STEP_FIGHTER && !Menu_FighterIsIdle(fighter);
    if (!chosen || offered_in(state->category, entry->number)) {
        return;
    }
    const bool asks = state->cursor[seat] == UI_SELECT_ID_CHARACTER_RANDOM;
    if (asks) {
        Menu_RandomizeCharacterPreview(fighter);
    }
    if (offered_in(state->category, entry->number)) {
        return;
    }
    const int status = stand_on(entry, fighter, first);
    if (status != MOTECH_OK) {
        /* invariant: the first fighter of a category is on offer, and every fighter on offer has a preview */
        G_Fatal("no preview model for the character of player %d: status %d", (int)fighter, status);
    }
    if (!asks) {
        state->named = first >= PACK_CHARACTER_FIRST ? first - PACK_CHARACTER_FIRST : -1;
    }
}

void Menu_KeepToCategory(void) {
    UI_SelectState *state = UI_SelectStateGet();
    if (state->category == SELECT_CATEGORY_ALL) {
        return;
    }
    const s32 first = first_of(state->category);
    if (first == SELECT_NO_FIGHTER) {
        show_category(state, SELECT_CATEGORY_ALL);
        return;
    }
    for (s32 seat = 0; seat < UI_SELECT_SEATS; seat++) {
        keep_seat(state, seat, first);
    }
}

s32 Menu_CountCostumes(s32 player, s32 number) {
    if (!Fighter_OnRoster(number)) {
        return 1; /* a pack character has one look, and a profile counts costumes for the roster alone */
    }
    const SelectionScreenState *menu = g_characterSelectionMenu;
    const bool seated = menu != nullptr && player >= 0 && player < COM_SEAT_MAX;
    const bool match_bot = seated && menu->players[player].leveled;
    /* A profile counts no costume for a character it never earned one for: the first costume is always there. */
    s32 most = 1;
    for (s32 i = 0; i < UI_SELECT_PLAYERS; i++) {
        const bool person = match_bot && menu->players[i].selectionState > 0 && !menu->players[i].bot;
        if (i == player ? !match_bot : person) {
            const s32 earned = g_profileCharacterUnlockCounts[i][number];
            most = earned > most ? earned : most;
        }
    }
    return most;
}

/**
 * Turns a choosing player's costume through those the profile unlocked for the character.
 * @param player Player slot below UI_SELECT_PLAYERS.
 * @param way 1 for the next one, -1 for the one before.
 * @return MOTECH_OK or MOTECH_ERR_INVALID.
 */
int Menu_StepPlayerCostume(s32 player, s32 way) {
    SelectionScreenPlayer *entry = choosing_entry(player);

    if (entry == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    const s32 count = Menu_CountCostumes(player, entry->number);
    entry->choice = (entry->choice + count + way) % count;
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
        const s32 character = menu->players[i].number;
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
    if (!offered(entry->number)) {
        return false;
    }
    return entry->number < PACK_CHARACTER_FIRST || Fighter_Ready(entry->number);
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

s32 Menu_BarredTeam(s32 fighter) {
    static constexpr s32 NO_TEAM = -1;
    const SelectionScreenState *menu = g_characterSelectionMenu;
    s32 team = NO_TEAM;
    for (s32 i = 0; menu != nullptr && menu->teams > 1 && i < COM_SEAT_MAX; i++) {
        const SelectionScreenPlayer *other = &menu->players[i];
        if (i == fighter || other->selectionState == 0) {
            continue;
        }
        const bool ready = other->selectionState == SELECT_STATE_CONFIRMED, parted = team != NO_TEAM && other->team != team;
        if (!ready || parted) {
            return NO_TEAM;
        }
        team = other->team;
    }
    return team;
}

/** Turns a fighter to the next team it may join, or leaves it on its own for no way. */
static void turn_team(const SelectionScreenState *menu, s32 fighter, SelectionScreenPlayer *entry, s32 way) {
    const s32 barred = Menu_BarredTeam(fighter);
    entry->team = (entry->team + way + menu->teams) % menu->teams;
    if (entry->team == barred) {
        entry->team = (entry->team + (way != 0 ? way : 1) + menu->teams) % menu->teams;
    }
}

/** Moves every fighter who is not ready off the team it may not join since another one got ready. */
static void part_teams(SelectionScreenState *menu) {
    for (s32 i = 0; menu->teams > 1 && i < COM_SEAT_MAX; i++) {
        SelectionScreenPlayer *entry = choosing_entry(i);
        if (entry != nullptr) {
            turn_team(menu, i, entry, 0);
        }
    }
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
    if (!may_lock(entry)) {
        return MOTECH_ERR_INVALID;
    }
    if (entry->number >= PACK_CHARACTER_FIRST) {
        Fighter_PlaySelect(entry->number);
    }
    if (entry->leveled) {
        const int kept = Join_SeatBot(entry->request, entry->number, entry->level, entry->choice);
        if (kept != MOTECH_OK) {
            return kept;
        }
    }
    SelectionScreenState *menu = g_characterSelectionMenu;
    SelectCrew_Confirmed(&menu->crew, player_of(menu, player), player);
    entry->selectionState = SELECT_STATE_CONFIRMED;
    entry->step = SELECT_STEP_DONE;
    entry->blink = PREVIEW_BLINK_SECONDS;
    Menu_AssignPicks();
    part_teams(menu);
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

/** Runs the blinks of the fighters who were just locked in. */
static void step_blinks(SelectionScreenState *menu, double seconds) {
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        menu->players[i].blink = preview_blink_step(menu->players[i].blink, seconds);
    }
}

int G_MenuReadyStep(double seconds) {
    SelectionScreenState *menu = g_characterSelectionMenu;
    if (menu == nullptr || UI_ScreenTop(UI_LAYER_MENU) != UI_SELECT_OWNER_CHARACTER) {
        return MOTECH_OK;
    }
    step_blinks(menu, seconds);
    menu->all_ready = Menu_CountPendingCharacterSelections() == 0 ? menu->all_ready + seconds : 0.0;
    if (menu->all_ready < MENU_READY_SECONDS) {
        return MOTECH_OK;
    }
    menu->all_ready = 0.0;
    return leave_ready(menu);
}

/**
 * Finds the fighter a guest or a bot of the trials goes on with: the one character select puts it on, or the next one on the roster
 * that is open.
 * @param player The player.
 * @return The number, or -1 when none is open.
 */
static s32 first_open_fighter(s32 player) {
    const s32 number = Menu_FirstFighter(player);
    if (offered(number)) {
        return number;
    }
    for (int step = 1; step < UI_SELECT_ROSTER; step++) {
        const s32 next = Fighter_OfCell((Fighter_RosterRow(number) + step) % UI_SELECT_ROSTER);
        if (offered(next)) {
            return next;
        }
    }
    return -1;
}

/**
 * Finds the fighter a player of the trials goes on with: the one a loaded player played last, and an open one for anybody else.
 * @param player The player.
 * @return The number, or -1 for a player with no character that plays a trial.
 */
static s32 kept_fighter(s32 player) {
    const bool loaded = !Menu_SeatIsBot(player) && g_localPlayerProfiles[player].player >= 0;
    if (!loaded) {
        return first_open_fighter(player);
    }
    const s32 character = g_profileCharacterSelections[(size_t)player * 400];
    return Fighter_OnRoster(character) && offered(character) ? character : -1;
}

/**
 * Seats a player of the trials as character select does.
 * @param player The player.
 * @param number The fighter.
 */
static void seat_kept(s32 player, s32 number) {
    Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[player];
    seat->partner = Menu_SeatIsBot(player) ? PARTNER_CHOSEN : PARTNER_NONE;
    seat->locked = seat->partner != PARTNER_NONE;
    seat->watched = 0;
    seat->enabled = 1;
    seat->slot = (u8)player;
    seat->variant = 0;
    Fighter_Seat(seat, (int)number);
    if (seat->partner) {
        Random_NameSeat(seat); /* no profile names a bot */
    }
    if (g_localPlayerProfiles[player].player < 0) {
        Player_InitializeProfileSlot(player);
    }
}

int G_MenuContinueTrials(void) {
    const bool pair = g_gameSettings.controllerMode == SELECT_MODE_TWO_PLAYER_TRIAL;
    const s32 players = pair ? SELECT_MODE_TWO_PLAYER_TRIAL : SELECT_MODE_ONE_PLAYER_TRIAL;
    s32 fighters[SELECT_MODE_TWO_PLAYER_TRIAL];

    for (s32 i = 0; i < players; i++) {
        fighters[i] = kept_fighter(i);
        if (fighters[i] < 0) {
            (void)fprintf(stderr, "trials: player %d has a character that plays no trial\n", (int)i + 1);
            return MOTECH_ERR_INVALID;
        }
    }
    for (size_t i = 0; i < sizeof g_gameSettings.playerSettings / sizeof g_gameSettings.playerSettings[0]; i++) {
        g_gameSettings.playerSettings[i].enabled = 0;
    }
    for (s32 i = 0; i < players; i++) {
        seat_kept(i, fighters[i]);
    }
    if (!pair) {
        return UI_ScreenOpen(SELECT_NEXT_TRIAL_CATALOG);
    }
    /* Two players carry the racks the loadout page starts from. */
    const int racked = Equip_BeginSelection();
    if (racked != MOTECH_OK) {
        return racked;
    }
    Equip_ApplySelectedPlayerLoadouts();
    Equip_EndSelection();
    return UI_ScreenOpen(SELECT_NEXT_PAIR_CATALOG);
}

/** Tells which steps a fighter has past the choice of its character. */
static SelectNeeds needs_of(const SelectionScreenState *menu, s32 fighter) {
    const SelectionScreenPlayer *entry = &menu->players[fighter];
    return (SelectNeeds){.skin = Menu_CountCostumes(fighter, entry->number) > 1, .team = menu->teams > 1, .level = entry->leveled};
}

int Menu_ReopenPlayerCharacter(s32 player) {
    SelectionScreenState *menu = g_characterSelectionMenu;

    if (!seat_in_state(menu, player, SELECT_STATE_CONFIRMED)) {
        return MOTECH_ERR_NOT_FOUND;
    }
    SelectionScreenPlayer *entry = &menu->players[player];
    entry->selectionState = SELECT_STATE_CHOOSING;
    entry->step = SelectStep_Last(needs_of(menu, player));
    entry->blink = 0.0;
    return MOTECH_OK;
}

int Menu_AcceptStep(s32 fighter) {
    SelectionScreenPlayer *entry = choosing_entry(fighter);
    if (entry == nullptr || !may_lock(entry)) {
        return MOTECH_ERR_INVALID;
    }
    const SelectionScreenState *menu = g_characterSelectionMenu;
    const SelectStep next = SelectStep_After(entry->step, needs_of(menu, fighter));
    if (next == SELECT_STEP_DONE) {
        return Menu_ConfirmPlayerCharacter(fighter);
    }
    entry->step = next;
    return MOTECH_OK;
}

int Menu_CloseChoices(s32 fighter) {
    SelectionScreenPlayer *entry = choosing_entry(fighter);
    if (entry == nullptr || entry->step == SELECT_STEP_FIGHTER) {
        return MOTECH_ERR_NOT_FOUND;
    }
    entry->step = SELECT_STEP_FIGHTER;
    return MOTECH_OK;
}

SelectStep Menu_FighterStep(s32 fighter) {
    const SelectionScreenPlayer *entry = choosing_entry(fighter);
    return entry != nullptr ? entry->step : SELECT_STEP_DONE;
}

/** Turns a bot to the next level its character plays on. */
static void turn_level(SelectionScreenPlayer *entry, s32 way) {
    s32 level = entry->level;
    do {
        level = (level + way + UI_SELECT_LEVELS) % UI_SELECT_LEVELS;
    } while (level != entry->level && !Join_PlaysTier(entry->number, level));
    if (level != entry->level) { /* a character of one level leaves the bot the level it was set to */
        entry->wanted = level;
        entry->level = level;
    }
}

int Menu_TurnStep(s32 fighter, s32 way) {
    SelectionScreenPlayer *entry = choosing_entry(fighter);
    if (entry == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    const s32 one = way < 0 ? -1 : 1;
    switch (entry->step) {
    case SELECT_STEP_LEVEL:
        turn_level(entry, one);
        return MOTECH_OK;
    case SELECT_STEP_SKIN:
        return Menu_StepPlayerCostume(fighter, one);
    case SELECT_STEP_TEAM:
        turn_team(g_characterSelectionMenu, fighter, entry, one);
        return MOTECH_OK;
    case SELECT_STEP_FIGHTER: /* the grid chooses the fighter */
    case SELECT_STEP_DONE:
        break;
    }
    return MOTECH_ERR_INVALID;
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
    part_teams(menu);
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
 * Tells whether the question mark may show a fighter in this frame: one of the category in force that is open, and of the pack
 * characters one whose look is loaded. A worker reads the others meanwhile.
 * @param row The row of the roster, or UI_SELECT_ROSTER plus the place of a pack character in the cast.
 * @param unlocked One bit for each row of the roster.
 * @return True for a fighter that Menu_ConfirmPlayerCharacter takes.
 */
static bool showable(s32 row, u8 unlocked[4]) {
    if (!Menu_InCategory(UI_SelectStateGet()->category, Fighter_OfCell(row))) {
        return false;
    }
    if (row < UI_SELECT_ROSTER) {
        return Defs_TestBit(unlocked, row) != 0;
    }
    return pack_open(row - UI_SELECT_ROSTER) && Fighter_WheelReady(PACK_CHARACTER_FIRST + row - UI_SELECT_ROSTER);
}

void Menu_RandomizeCharacterPreview(s32 player) {
    SelectionScreenPlayer *entry = choosing_entry(player);
    u8 unlocked[4] = {0};

    if (entry == nullptr) {
        return;
    }
    const u32 rows = (u32)(UI_SELECT_ROSTER + Menu_OfferedPacks());
    RandomWheel *wheel = &s_wheels[player];
    if (wheel->rows != rows) {
        *wheel = draw_wheel(rows);
    }
    character_unlock_bits(unlocked);
    const s32 before = entry->number;
    for (u32 i = 0; i < rows && entry->number == before; i++) {
        wheel->at = (wheel->at + wheel->step) % rows;
        if (!showable((s32)wheel->at, unlocked)) {
            continue;
        }
        const int status = Menu_ChoosePlayerCharacter(player, (s32)wheel->at);
        if (status != MOTECH_OK) {
            G_Fatal("no preview for the random fighter %u of player %d: status %d", (unsigned)wheel->at, (int)player, status);
        }
    }
    if (entry->number != before) {
        entry->choice = (s32)((u32)Graphu64_NextRandom() % (u32)Menu_CountCostumes(player, entry->number));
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
