/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The menus of the dedicated server that hold no state: pictures, options rows, card pages
 * and player pages. No menu shows and nobody presses a row, so every page is missing and every
 * measure is refused. The screens that the game flow waits on live in sv_null_screens.c.
 */
#include "motech/status.h"
#include "ui/binding_menu.h"
#include "ui/mwui_menu.h"
#include "ui/model_sweep.h"
#include "ui/preview_bay.h"
#include "ui/screens/bay_view.h"
#include "ui/screens/honors_screens.h"
#include "ui/screens/trials_screens.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/content_screen.h"
#include "ui/screens/match_heads.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pack_screen.h"
#include "ui/screens/pak_card.h"
#include "ui/screens/player_select.h"
#include "ui/screens/players_state.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trial_map.h"
#include "ui/ui_boot_notice.h"
#include "ui/ui_fade.h"
#include "ui/ui_screen.h"

/**
 * Tells that there is no key to reset.
 *
 * @return False.
 */
bool UI_BindingReset(void) {
    return false;
}

/**
 * Gives the reason of the last refused key.
 *
 * @return The reason.
 */
const char *UI_BindingError(void) {
    return "a dedicated server has no keys";
}

/**
 * Refuses the place of the square with the arena.
 *
 * @param node_id Not read.
 * @param narrow Not read.
 * @param target_w Not read.
 * @param target_h Not read.
 * @param out Not written.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int UI_ArenaViewportRect(int node_id, bool narrow, float target_w, float target_h, MwuiRect *out) {
    (void)node_id;
    (void)narrow;
    (void)target_w;
    (void)target_h;
    (void)out;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Refuses to measure a bust.
 *
 * @param bust Not read.
 * @param axis Not read.
 * @param panel Not read.
 * @param out Not written.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int PreviewShape_Measure(const PreviewMesh *bust, float axis, float panel, PreviewShape *out) {
    (void)bust;
    (void)axis;
    (void)panel;
    (void)out;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Refuses to measure a swarm.
 *
 * @param bust Not read.
 * @param out Not written.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int PreviewShape_MeasureSwarm(const PreviewMesh *bust, PreviewShape *out) {
    (void)bust;
    (void)out;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Opens an empty room for a model.
 *
 * @param x Not read.
 * @param z Not read.
 * @return A cylinder of no size.
 */
ModelSweep ModelSweep_Open(float x, float z) {
    (void)x;
    (void)z;
    return (ModelSweep){0};
}

/**
 * Takes a point of a model.
 *
 * @param sweep Not written.
 * @param at Not read.
 */
void ModelSweep_Take(ModelSweep *sweep, const float at[3]) {
    (void)sweep;
    (void)at;
}

/**
 * Refuses the box of a model.
 *
 * @param sweep Not read.
 * @param projection Not read.
 * @param out Not written.
 * @return False.
 */
bool ModelSweep_Project(const ModelSweep *sweep, const float projection[16], MwuiRect *out) {
    (void)sweep;
    (void)projection;
    (void)out;
    return false;
}

/**
 * Refuses to open a bay.
 *
 * @param target Not read.
 * @param box Not read.
 * @param panel Not read.
 * @param out Not written.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int PreviewBay_Open(MoTechViewportSize target, MwuiRect box, MwuiRect panel, PreviewBay *out) {
    (void)target;
    (void)box;
    (void)panel;
    (void)out;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Refuses to open the bay of a page.
 *
 * @param target Not read.
 * @param box Not read.
 * @param out Not written.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int PreviewBay_OpenPage(MoTechViewportSize target, MwuiRect box, PreviewBay *out) {
    (void)target;
    (void)box;
    (void)out;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Refuses to show a fighter in a bay.
 *
 * @param bay Not written.
 * @param subject Not read.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int PreviewBay_Show(PreviewBay *bay, const PreviewSubject *subject) {
    (void)bay;
    (void)subject;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Refuses to stand a pack character in a bay.
 *
 * @param bay Not read.
 * @param figure Not read.
 * @param out Not written.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int PreviewBay_Stand(const PreviewBay *bay, const PreviewFigure *figure, PreviewStand *out) {
    (void)bay;
    (void)figure;
    (void)out;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Takes the frame of the machine console.
 *
 * @param frame Not read.
 */
void ConsoleFrame_Set(const ConsoleFrame *frame) {
    (void)frame;
}

/**
 * Reads the frame of the machine console, which no page of the server wears.
 *
 * @return A frame that is not up.
 */
const ConsoleFrame *ConsoleFrame_Get(void) {
    static const ConsoleFrame none;
    return &none;
}

/**
 * Refuses a row of Content Options.
 *
 * @param action Not read.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int Content_Action(const MwuiAction *action) {
    (void)action;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Tells that no pak changed.
 *
 * @return 0.
 */
unsigned Content_TakeSwapped(void) {
    return 0;
}

/**
 * Tells that no player of a pak changed.
 *
 * @return 0.
 */
unsigned Content_TakeEdited(void) {
    return 0;
}

/**
 * Takes no typed key, since the server has no page.
 *
 * @return MOTECH_OK.
 */
int Content_Keys(void) {
    return MOTECH_OK;
}

/**
 * Refuses the place of the model of the mode.
 *
 * @param target_w Not read.
 * @param target_h Not read.
 * @param out Not written.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int UI_MatchHeadPicture(float target_w, float target_h, MwuiRect *out) {
    (void)target_w;
    (void)target_h;
    (void)out;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Refuses the place of the head of the options.
 *
 * @param target_w Not read.
 * @param target_h Not read.
 * @param out Not written.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int UI_MatchBayHeadPicture(float target_w, float target_h, MwuiRect *out) {
    (void)target_w;
    (void)target_h;
    (void)out;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Refuses the place of the emblem of the map page.
 * @param target_w Not read.
 * @param target_h Not read.
 * @param out Not written.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int UI_MatchEmblemPicture(float target_w, float target_h, MwuiRect *out) {
    (void)target_w;
    (void)target_h;
    (void)out;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Scrolls no arenas, as there is no map page.
 * @param rows Not read.
 */
void UI_MatchMapScroll(int rows) {
    (void)rows;
}

/**
 * Tells that no emblem fades in.
 * @return 0.
 */
float UI_MatchEmblemShare(void) {
    return 0.0f;
}

/**
 * Refuses the place of the model of the results.
 *
 * @param target_w Not read.
 * @param target_h Not read.
 * @param out Not written.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int UI_ResultsModelPicture(float target_w, float target_h, MwuiRect *out) {
    (void)target_w;
    (void)target_h;
    (void)out;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Tells that no fighter has a window.
 *
 * @param seat Not read.
 * @return False.
 */
bool UI_SelectSeatOnShow(int seat) {
    (void)seat;
    return false;
}

/**
 * Refuses the place of a fighter bay.
 *
 * @param node_id Not read.
 * @param target_w Not read.
 * @param target_h Not read.
 * @param out Not written.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int UI_SelectViewportRect(int node_id, float target_w, float target_h, MwuiRect *out) {
    (void)node_id;
    (void)target_w;
    (void)target_h;
    (void)out;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Refuses the place of an item.
 *
 * @param target_w Not read.
 * @param target_h Not read.
 * @param out Not written.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int UI_SelectItemPicture(float target_w, float target_h, MwuiRect *out) {
    (void)target_w;
    (void)target_h;
    (void)out;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Gives the square of an item of a run, which has no page.
 *
 * @param item Not read.
 * @return A square with no size.
 */
MwuiCells UI_SelectBagCells(int item) {
    (void)item;
    return (MwuiCells){0};
}

/**
 * Holds the camera of the map of a run, which has no picture.
 *
 * @param holds Not read.
 */
void TrialMap_Hold(bool holds) {
    (void)holds;
}

/**
 * Takes a peek at the map of a run, which has no picture.
 *
 * @param floors Not read.
 */
void TrialMap_Peek(int floors) {
    (void)floors;
}

/** Ends a peek at the map of a run, which has no picture. */
void TrialMap_EndPeek(void) {
}

/**
 * Takes a picture made at run time.
 *
 * @param key Not read.
 * @param image Not read.
 * @return MOTECH_OK.
 */
int UI_ScreenImageAdd(const char *key, const MoTechImage *image) {
    (void)key;
    (void)image;
    return MOTECH_OK;
}

/**
 * Gives back a picture made at run time.
 *
 * @param key Not read.
 * @return MOTECH_OK.
 */
int UI_ScreenImageRemove(const char *key) {
    (void)key;
    return MOTECH_OK;
}

/**
 * Refuses a row of the page of a content pack.
 *
 * @param action Not read.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int PackScreen_Action(const MwuiAction *action) {
    (void)action;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Takes the alpha of the veil.
 *
 * @param alpha Not read.
 */
void UI_FadeBuilt(uint8_t alpha) {
    (void)alpha;
}

/**
 * Takes whether the boot notice shows.
 *
 * @param active Not read.
 */
void UI_BootNoticeSet(bool active) {
    (void)active;
}

/**
 * Tells that there is no options page.
 *
 * @param owner Not read.
 * @return Null.
 */
const OptPage *Options_PageFind(int owner) {
    (void)owner;
    return nullptr;
}

/**
 * Tells that there is no options row.
 *
 * @param cvar Not read.
 * @return Null.
 */
const OptRow *Options_RowFind(const char *cvar) {
    (void)cvar;
    return nullptr;
}

/**
 * Counts the tabs of a page, which no page of the server has.
 *
 * @param page Not read.
 * @return 0.
 */
int Options_TabCount(const OptPage *page) {
    (void)page;
    return 0;
}

/**
 * Refuses to turn a row.
 *
 * @param row Not read.
 * @param delta Not read.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int Options_RowAdjust(const OptRow *row, int delta) {
    (void)row;
    (void)delta;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Refuses to set a row.
 *
 * @param row Not read.
 * @param level Not read.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int Options_RowSetLevel(const OptRow *row, float level) {
    (void)row;
    (void)level;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Tells that a row holds no choice.
 *
 * @param row Not read.
 * @return -1.
 */
int Options_RowIndex(const OptRow *row) {
    (void)row;
    return -1;
}

/**
 * Refuses to turn to a tab.
 *
 * @param page Not read.
 * @param index Not read.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int Options_TabSet(const OptPage *page, int index) {
    (void)page;
    (void)index;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Refuses to turn a tab.
 *
 * @param page Not read.
 * @param delta Not read.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int Options_TabAdjust(const OptPage *page, int delta) {
    (void)page;
    (void)delta;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Puts a page back on its first tab.
 *
 * @param page Not read.
 */
void Options_TabReset(const OptPage *page) {
    (void)page;
}

/**
 * Puts the credits back on their first line.
 */
void Options_CreditsReset(void) {
}

/**
 * Steps the credits.
 *
 * @param seconds Length of the step.
 */
void Options_CreditsStep(double seconds) {
    (void)seconds;
}

/**
 * Refuses to save the options, which only the operator changes.
 *
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int Options_Save(void) {
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Refuses to start Player Select.
 *
 * @param players Not read.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int PlayerSelect_Begin(int players) {
    (void)players;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Refuses an action of Player Select.
 *
 * @param action Not read.
 * @param answer Receives no wish.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int PlayerSelect_Act(const MwuiAction *action, PlayerSelectAnswer *answer) {
    (void)action;
    *answer = (PlayerSelectAnswer){0};
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Takes the pick of a player.
 *
 * @param player Not read.
 * @param pick Not read.
 */
void PlayerSelect_Ready(int player, int pick) {
    (void)player;
    (void)pick;
}

/**
 * Takes a pick that failed.
 *
 * @param player Not read.
 * @param why Not read.
 */
void PlayerSelect_Refuse(int player, const char *why) {
    (void)player;
    (void)why;
}

/**
 * Tells that no pak holds a player.
 *
 * @param player Not read.
 * @param place Not read.
 * @param record Not written.
 * @return MOTECH_ERR_NOT_FOUND.
 */
int Pak_PlayerRead(int player, int place, uint8_t record[IN_PAKFMT_PROFILE_BYTES]) {
    (void)player;
    (void)place;
    (void)record;
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Tells that no pak holds a player.
 *
 * @param player Not read.
 * @param place Not read.
 * @param record Not written.
 * @return MOTECH_ERR_NOT_FOUND.
 */
int Pak_PlayerIdentify(int player, int place, uint8_t record[IN_PAKFMT_PROFILE_BYTES]) {
    (void)player;
    (void)place;
    (void)record;
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Tells that no pak takes a player.
 *
 * @param player Not read.
 * @param place Not read.
 * @param record Not read.
 * @return MOTECH_ERR_NOT_FOUND.
 */
void Pak_PlayersList(int player, PakPlayers *out) {
    (void)player;
    *out = (PakPlayers){.condition = PAK_UNPLUGGED};
}

void Pak_ShownName(const char *path, char out[PAK_SHOWN_TEXT]) {
    (void)path;
    out[0] = '\0';
}

int Pak_PlayerSave(int player, int place, const uint8_t record[IN_PAKFMT_PROFILE_BYTES]) {
    (void)player;
    (void)place;
    (void)record;
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Opens the player page.
 *
 * @param in_match Not read.
 */
void Players_PageEnter(bool in_match) {
    (void)in_match;
}

/**
 * Gives the seat of the controller of the page.
 *
 * @return 0.
 */
int Players_DeviceSeat(void) {
    return 0;
}

/**
 * Turns to another player.
 *
 * @param owner Not read.
 * @param delta Not read.
 */
void Players_PlayerTurn(int owner, int delta) {
    (void)owner;
    (void)delta;
}

/**
 * Refuses to plug a controller.
 *
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int Players_PlugTurn(void) {
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Refuses to turn the input of a player.
 *
 * @param delta Not read.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int Players_InputTurn(int delta) {
    (void)delta;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Looks for controllers, of which there are none.
 */
void Players_InputsRefresh(void) {
}

/**
 * Turns to another controller.
 *
 * @param delta Not read.
 */
void Players_PadTurn(int delta) {
    (void)delta;
}

/**
 * Refuses to copy the settings of a controller.
 *
 * @return False.
 */
bool Players_PadApply(void) {
    return false;
}

/**
 * Refuses to test a motor.
 *
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int Players_VibrationTest(void) {
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Counts the rows of a device.
 *
 * @return 0.
 */
int Players_DeviceRows(void) {
    return 0;
}

/**
 * Refuses to turn a row of a device.
 *
 * @param row Not read.
 * @param delta Not read.
 * @return False.
 */
bool Players_DeviceAdjust(int row, int delta) {
    (void)row;
    (void)delta;
    return false;
}

/**
 * Turns to another page of a device.
 *
 * @param delta Not read.
 */
void Players_CategoryTurn(int delta) {
    (void)delta;
}

/**
 * Turns to the other tab of a gamepad page.
 */
void Players_PadTabTurn(void) {
}

/**
 * Tells that no key is awaited.
 *
 * @return False.
 */
bool Players_Capturing(void) {
    return false;
}

/**
 * Refuses to wait for a key.
 *
 * @param row Not read.
 * @param slot Not read.
 * @return False.
 */
bool Players_CaptureCell(int row, int slot) {
    (void)row;
    (void)slot;
    return false;
}

/**
 * Stops the wait for a key.
 */
void Players_CaptureCancel(void) {
}

/**
 * Takes the source of the awards, which no page of a server shows.
 *
 * @param source Not read.
 */
void Honors_SetSource(const HonorsSource *source) {
    (void)source;}

/**
 * Starts no page.
 *
 * @param owner Not read.
 */
void Honors_Enter(int owner) {
    (void)owner;}

/**
 * Names the fighter of no page.
 *
 * @return 0.
 */
int Honors_Fighter(void) {
    return 0;
}

/**
 * Answers no action.
 *
 * @param owner Not read.
 * @param action Not read.
 * @param wish Not written.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int Honors_Action(int owner, const MwuiAction *action, HonorsWish *wish) {
    (void)owner;
    (void)action;
    (void)wish;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Has no model on a page.
 *
 * @param owner Not read.
 * @param target_w Not read.
 * @param target_h Not read.
 * @param out Not written.
 * @return False.
 */
bool Honors_Model(int owner, float target_w, float target_h, HonorsModel *out) {
    (void)owner;
    (void)target_w;
    (void)target_h;
    (void)out;
    return false;
}

/**
 * Has no badge with a face.
 *
 * @param item Not read.
 * @param out Not written.
 * @return False.
 */
bool Honors_Face(int item, HonorsFace *out) {
    (void)item;
    (void)out;
    return false;
}

/**
 * Has no page that moves.
 *
 * @param seconds Not read.
 * @return MOTECH_OK.
 */
int Honors_Step(double seconds) {
    (void)seconds;
    return MOTECH_OK;
}

/**
 * Has no badge that turns.
 *
 * @param owner Not read.
 * @param target_w Not read.
 * @param target_h Not read.
 * @param index Not read.
 * @param out Not written.
 * @return False.
 */
bool Honors_Coin(int owner, float target_w, float target_h, int index, HonorsCoin *out) {
    (void)owner;
    (void)target_w;
    (void)target_h;
    (void)index;
    (void)out;
    return false;
}
