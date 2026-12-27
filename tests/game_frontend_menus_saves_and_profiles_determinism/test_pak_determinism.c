/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_pak_determinism.c
 * @brief The Controller Pak pages on the real Input plugin over a memory file system: a blank card
 * gets its players, a name is edited and saved, a trial loads that player, the profile goes back to
 * the card, and the pages lay out at the window size. Character select is a stand in.
 */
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
#include "ui/screens/pak_pages.h"
#include "ui/screens/title_state.h"
#include "ui/tests/ui_test_pack.h"
#include "ui/ui_screen.h"

enum { BOXES = 256, SLOT = 1, TICKS_PER_SECOND_DIVISOR = 16 };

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

/** Adds the state the pages show, its texts up to their end marks. */
static void record_state(Det *det) {
    const PakState *state = Pak_State();
    det_int(det, state->page);
    det_int(det, state->slot);
    det_int(det, state->profile);
    det_int(det, state->present);
    det_int(det, state->profile_ok);
    det_int(det, state->players);
    det_int(det, state->players_note);
    det_int(det, state->cursor);
    det_int(det, state->finished);
    det_int(det, state->trials);
    det_text(det, state->name);
    det_text(det, state->message);
    for (int i = 0; i < PAK_PROFILES; i++) {
        det_text(det, state->profile_names[i]);
    }
}

/** Lays the page on top out at the window size and adds the boxes and their words. */
static void record_layout(Det *det, const DetInput *input) {
    static MwuiBox boxes[BOXES];
    int focus = 0;
    det_poison_stack(input->fill);
    const MwuiNode *root = Pak_PageBuild(nullptr, &focus);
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
        det_text(det, node->text_key && node->kind != MWUI_IMAGE
                          ? Pak_PageText(nullptr, node->text_key)
                          : "");
    }
}

/** Sends one action to the page, runs the menus for a sixteenth of a second of ticks and records
 * what came of it. */
static void act(Det *det, const DetInput *input, MwuiActionKind kind, int id, int delta) {
    const MwuiAction action = {.kind = kind, .id = id, .delta = delta};
    det_poison_stack(input->fill);
    det_int(det, G_MenuPakAction(Pak_PageOwner(Pak_State()->page), &action));
    for (int tick = 0; tick < input->hz / TICKS_PER_SECOND_DIVISOR; tick++) {
        Test_Check(UI_ScreenTick(silent) == MOTECH_OK, "the menus tick");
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
    Test_Check(motech_cvar_set(motech_engine_cvars(engine), "in_pak2", CARD_FILE) == MOTECH_OK,
               "slot two takes the card");
    Test_Check(IN_PakReload(SLOT) == MOTECH_OK, "the card loads");

    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    g_localPlayerProfiles[0].player = -1;
    Pak_Begin();
    Test_Check(UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK, "the pages open");
    record_layout(det, input);
    click(det, input, PAK_ID_PLAYER);
    record_layout(det, input);
    Test_Check(Pak_State()->slot == SLOT && Pak_State()->present, "the selector reaches the card");

    /* The seed picks the slot of the card and the letters. */
    for (int turn = 0; turn < input->seed; turn++) {
        act(det, input, MWUI_ACT_ADJUST, PAK_ID_SLOT, 1);
    }
    Test_Check(Pak_State()->profile == input->seed, "the slot turns to the one of the seed");
    click(det, input, PAK_ID_CREATE);
    Test_Check(Pak_State()->page == PAK_PAGE_NAME, "an empty slot makes a player and asks for a name");
    record_layout(det, input);
    for (int letter = 0; letter < 3; letter++) {
        click(det, input, PAK_ID_NAME_KEY + input->seed * 2 + letter);
    }
    click(det, input, PAK_ID_NAME_ERASE);
    click(det, input, PAK_ID_NAME_OK);
    Test_Check(Pak_State()->page == PAK_PAGE_CARD, "the name is saved");
    record_layout(det, input);
    record_card(det, input->fill);
    click(det, input, PAK_ID_BACK);
    Test_Check(Pak_State()->finished, "back leaves the pages");

    /* A one player trial loads the saved player and writes it back with its progress. */
    UI_ScreensTitle();
    Pak_BeginTrials(SLOT);
    Test_Check(UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK, "the pages of a trial open");
    click(det, input, PAK_ID_LOAD);
    Profile *player = &g_localPlayerProfiles[0];
    Test_Check(player->player == SLOT && player->owner == input->seed,
               "the trial loads the chosen player");
    det_int(det, s_selections);

    player->wins = 7 + input->seed;
    player->levelFlags[0][0] = 5;
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];
    static_assert(sizeof *player == sizeof record, "a card holds the profile record of the game");
    memcpy(record, player, sizeof record);
    Test_Check(Pak_PlayerSave(SLOT, input->seed, record) == MOTECH_OK,
               "the player goes back to its card");
    Test_Check(IN_PakShutdown() == MOTECH_OK, "the cards are dropped from memory");
    uint8_t read[IN_PAKFMT_PROFILE_BYTES];
    memset(read, input->fill, sizeof read);
    Test_Check(Pak_Load(SLOT) == MOTECH_OK && Pak_ProfileRead(input->seed, read) == MOTECH_OK,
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
    det_matrix(argc, argv, "pak", scenario, (DetReads){.size = true, .rate = false});
    IN_Shutdown();
    InTest_Destroy();
    return 0;
}
