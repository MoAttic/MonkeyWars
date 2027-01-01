/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_pak_determinism.c
 * @brief The Controller Pak pages on the real Input plugin over a memory file system: a blank card
 * gets its players, a name is edited and saved, a trial loads that player, the profile goes back to
 * the card, and the pages lay out at the window size. Character select is a stand in.
 */
#include "../test_menu_steps.h"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/MENU_SEAM.H"
#include "det.h"
#include "in_cpak.h"
#include "in_life.h"
#include "in_pak.h"
#include "in_pakfmt.h"
#include "in_plugin.h"
#include "in_test_support.h"
#include "motech/status.h"
#include "ui/screens/pak_card.h"
#include "ui/screens/player_select.h"
#include "ui/screens/title_state.h"
#include "ui/tests/ui_test_pack.h"
#include "ui/ui_screen.h"

enum { BOXES = 256, SLOT = 0, TICKS_PER_SECOND_DIVISOR = 16 };

static const char *const CARD_FILE = "det.mpk";
static int s_selections;

int G_MenuOpenCharacterSelect(void) {
    s_selections++;
    return MOTECH_OK;
}

static int silent(uint32_t cue) {
    (void)cue;
    return MOTECH_OK;
}

/** A clock that stands still, so each run gives its new player the same identity. */
static uint64_t still_clock(void) {
    return 1;
}

/** Adds the state of the one player, its texts up to their end marks. */
static void record_state(Det *det) {
    const PlayerSelectPanel *panel = &PlayerSelect_State()->panel[0];
    det_int(det, panel->phase);
    det_int(det, panel->slot);
    det_int(det, panel->row);
    det_int(det, panel->top);
    det_int(det, panel->cursor);
    det_int(det, panel->pak.condition);
    det_int(det, panel->pak.count);
    det_int(det, panel->pak.room);
    det_text(det, panel->name);
    det_text(det, panel->notice ? panel->notice : "");
    for (int i = 0; i < PAK_PLAYERS; i++) {
        det_text(det, panel->pak.name[i]);
    }
}

/** Lays the page on top out at the window size and adds the boxes and their words. */
static void record_layout(Det *det, const DetInput *input) {
    static MwuiBox boxes[BOXES];
    int focus = 0;
    det_poison_stack(input->fill);
    const MwuiNode *root = PlayerSelect_Build(nullptr, &focus);
    Test_Check(root != nullptr, "the page builds");
    memset(boxes, input->fill, sizeof boxes);
    const int count = mwui_layout(root, mwui_theme_shared(),
                                  (MwuiRect){0, 0, (float)input->width, (float)input->height},
                                  (float)input->height / 360.0f, boxes, BOXES);
    Test_Check(count > 0, "the page lays out");
    det_int(det, focus);
    for (int i = 0; i < count; i++) {
        const MwuiNode *node = boxes[i].node;
        det_int(det, node->id);
        det_int(det, boxes[i].focusable);
        det_bytes(det, &boxes[i].rect, sizeof boxes[i].rect);
        det_text(det, node->text_key && node->kind != MWUI_IMAGE ? node->text_key : "");
    }
}

/** Sends one action to the page, runs the menus for a sixteenth of a second of ticks and records
 * what came of it. */
static void act(Det *det, const DetInput *input, MwuiActionKind kind, int row, int delta) {
    const MwuiAction action = {.kind = kind, .id = PlayerSelect_Id(0, row), .delta = delta};
    det_poison_stack(input->fill);
    det_int(det, G_MenuPakAction(PLAYER_SELECT_OWNER, &action));
    for (int tick = 0; tick < input->hz / TICKS_PER_SECOND_DIVISOR; tick++) {
        Test_Check(UI_ScreenStep(MENU_STEP, silent) == MOTECH_OK, "the menus tick");
    }
    record_state(det);
}

/** Presses one row. */
static void click(Det *det, const DetInput *input, int id) {
    act(det, input, MWUI_ACT_ACTIVATE, id, 0);
}

/** Adds every byte of the card of the slot. */
static void record_card(Det *det, int fill) {
    static uint8_t image[IN_CPAK_BYTES];
    memset(image, fill, sizeof image);
    Test_Check(Pak_CardRead(SLOT, image) == MOTECH_OK, "the card reads");
    det_bytes(det, image, sizeof image);
}

static void scenario(const DetInput *input, Det *det) {
    static uint8_t blank[IN_CPAK_BYTES];
    MoTechEngine *engine = InTest_Engine();
    const MoTechFs *fs = motech_engine_fs(engine);
    memset(blank, input->fill, sizeof blank);
    IN_CpakFormat(blank);
    Test_Check(fs->write(fs->self, CARD_FILE, blank, sizeof blank) == MOTECH_OK,
               "the card file is written");
    Test_Check(motech_cvar_set(motech_engine_cvars(engine), "in_pak1", CARD_FILE) == MOTECH_OK,
               "the shared slot takes the card");
    Test_Check(IN_PakReload(SLOT) == MOTECH_OK, "the card loads");

    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    g_localPlayerProfiles[0].player = -1;
    UI_ScreensTitle();
    g_gameSettings.controllerMode = 1;
    Test_Check(G_MenuOpenPlayerSelect(1) == MOTECH_OK, "the page opens");
    record_layout(det, input);

    /* The seed picks the letters. */
    click(det, input, PLAYER_ROW_CREATE);
    Test_Check(PlayerSelect_State()->panel[0].phase == PLAYER_NAMING, "a new player asks for a name");
    record_layout(det, input);
    for (int letter = 0; letter < 3; letter++) {
        for (int turn = 0; turn <= input->seed + letter; turn++) {
            act(det, input, MWUI_ACT_FOCUS, PLAYER_ROW_LETTER_UP, 0);
        }
        act(det, input, MWUI_ACT_ADJUST, PLAYER_ROW_LETTER, 1);
    }
    record_layout(det, input);
    click(det, input, PLAYER_ROW_DONE);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_NEW_GAME, "the player is made and goes on");
    record_card(det, input->fill);

    /* A one player trial loads the saved player and writes it back with its progress. */
    Test_Check(G_MenuOpenPlayerSelect(1) == MOTECH_OK, "the page opens again");
    record_layout(det, input);
    click(det, input, 0);
    Profile *player = &g_localPlayerProfiles[0];
    Test_Check(player->player == SLOT && player->owner == 0,
               "the trial loads the chosen player");
    det_int(det, s_selections);

    player->wins = 7 + input->seed;
    player->levelFlags[0][0] = 5;
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];
    static_assert(sizeof *player == sizeof record, "a card holds the profile record of the game");
    memcpy(record, player, sizeof record);
    Test_Check(Pak_PlayerSave(SLOT, 0, record) == MOTECH_OK,
               "the player goes back to its card");
    Test_Check(IN_PakShutdown() == MOTECH_OK, "the cards are dropped from memory");
    uint8_t read[IN_PAKFMT_PROFILE_BYTES];
    memset(read, input->fill, sizeof read);
    Test_Check(Pak_PlayerRead(SLOT, 0, read) == MOTECH_OK,
               "the card reads back");
    Profile loaded;
    memcpy(&loaded, read, sizeof loaded);
    Test_Check(loaded.wins == player->wins && loaded.levelFlags[0][0] == 5 &&
                   memcmp(loaded.name, player->name, sizeof loaded.name) == 0,
               "the card holds what was saved");
    det_bytes(det, read, sizeof read);
    record_state(det);
    record_card(det, input->fill);
}

/**
 * Runs the Controller Pak checks over the determinism matrix.
 * @return 0 when every check passed
 */
int main(int argc, char **argv) {
    ui_test_pack_load();
    Test_Check(InTest_Engine() != nullptr, "the engine is created");
    const MoTechPluginInfo info = IN_Plugin();
    Test_Check(info.kind == MOTECH_PLUGIN_INPUT, "the input plugin is one");
    UI_ScreensPak();
    Pak_SetClock(still_clock);
    det_matrix(argc, argv, "pak", scenario, (DetReads){.size = true, .rate = false});
    IN_Shutdown();
    InTest_Destroy();
    return 0;
}
