/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Options persistence test (test_settings_persistence.c) is three units, so the page code and the host code keep
 * their own private names: the pages (persist_pages.c includes code/ui/native_options.c against a mocked game menu),
 * the host (persist_host.c includes code/sys/n64/game_entry.c, the real settings host, with the platform stubbed), and
 * the scenarios. This header is what they share. */
#ifndef PERSIST_H
#define PERSIST_H
#include "qcommon/com_public.h"
#include "ui/n64c_menu.h"
#include <stdbool.h>
#include <stddef.h>

/* ---- the scenarios (test_settings_persistence.c) ---- */
void Persist_Check(bool ok, const char *what);
/* The body of the game run: called by the host's n64c_game_main once entry_main has loaded the settings. */
int Persist_RunGame(Com_Context *common);

/* ---- the host (persist_host.c) ---- */
/* entry_main of code/sys/n64/game_entry.c, the program's own start and stop around n64c_game_main. */
int Persist_GameEntryMain(int argc, char **argv);
/* What the window thread does each tick: the options take, the controls mailboxes, and the work posted to the main
 * thread (a Pak setting save, a mod choice save). */
void Persist_WindowTick(void);
/* The window as the frame module opens it: the bound host's options, observed and configured on the menu. */
void Persist_OpenWindow(N64cOptions *options);
/* A fresh program start into a new context: the same cvars entry_main registers, then NativeSettings_Load. */
bool Persist_FreshLoad(Com_Context *fresh, const char *user);
/* The options a start reads from a context's cvars (load_settings of game_entry.c). */
bool Persist_ReadOptions(Com_Context *common, N64cOptions *options);
/* The shim's assignment table as the test set it: the devices the Assign and Configure pages list. */
void Persist_AddDevice(const char *id, const char *name, int player);
/* The window thread delays each fsync while this is set, so a save the writer has not finished stays off the disk. */
void Persist_SlowDisk(bool slow);
/* The bind the next capture reads. */
void Persist_NextCapture(N64cBind bind);

/* ---- the pages (persist_pages.c) ---- */
enum { PERSIST_GO_BACK_ROW = -1 };
/* The confirmation pages, as code/ui/native_options.c numbers them (asserted there). */
enum { PERSIST_PAGE_BINDINGS = 20003, PERSIST_PAGE_BINDINGS_RESET = 20013, PERSIST_PAGE_FIDELITY_RESET = 20016 };
/* What a row of a page is, for the guard that every setting row is checked:
 *   SETTING  a value the player changes (lists, bars, Pak and mod rows, the assignment's value rows)
 *   ACTION   a row that opens a page or a screen, or runs an action (checked by caption when it changes settings)
 *   SELECTOR a row that chooses what the page shows (the input of Select Players and Configure, Configure's slots)
 *   BINDING  a row of Game Bindings (checked by the bindings scenario)
 *   BACK     Go Back */
typedef enum { PERSIST_SETTING, PERSIST_ACTION, PERSIST_SELECTOR, PERSIST_BINDING, PERSIST_BACK } PersistKind;
typedef struct {
    int page, row;
    PersistKind kind;
    const char *caption;
    bool host; /* the row's change reaches the settings host (a `what`, or a Pak, mod or assignment row) */
} PersistRow;
/* Every row of every Options page, configure items and binding rows aside: count is the number written. */
size_t Persist_PageRows(PersistRow *rows, size_t capacity);
/* The captions of the Configure page's items, pad then keyboard and mouse. */
size_t Persist_ConfigureCaptions(const char **captions, size_t capacity);
void Persist_Open(int page);
void Persist_Close(void);
void Persist_Frame(void);
/* The open page's row by its caption, -1 when the page has none. */
int Persist_RowOf(const char *caption);
/* The player moves list row to entry index (left, right or a click: the widget tells the page). */
void Persist_MoveList(int row, int index);
int Persist_ListEntries(int row);
int Persist_ListShown(int row);
const char *Persist_ListEntry(int row, int index);
/* The player drags a bar to a level. */
void Persist_SetSlider(int row, int level);
/* The player presses A, B, left or right on a row. */
void Persist_Accept(int row);
void Persist_Direction(int row, int right);
void Persist_Back(void);
/* The closing fade ends: the next frame may leave. */
void Persist_FadeClosed(void);
/* How many times a page went back to the screen before it or switched to another one. */
int Persist_Leaves(void);
/* The Configure page's row of an item by its caption, and the text it shows. */
int Persist_ConfigureRow(const char *caption);
const char *Persist_ConfigureText(int row);
/* The game's own options record bytes the pages read and write: N64C_GAME_* order. */
int Persist_GameByte(int setting);
void Persist_SetGameByte(int setting, int value);
/* The confirmation page answers YES. */
void Persist_ConfirmYes(int page);
/* APPLY CHANGES? and how a confirmation page is answered: YES, NO, or B (the question is put away). */
enum { PERSIST_PAGE_APPLY_CHANGES = 20030, PERSIST_YES = 1, PERSIST_NO = 0, PERSIST_B = -1 };
void Persist_Confirm(int page, int answer);
/* How many times a screen asked APPLY CHANGES? (it opens over the screen, which stays). */
int Persist_AppliesAsked(void);
/* The text GO BACK of the open page shows, and that of the Cheats screen. */
const char *Persist_BackCaption(void);
const char *Persist_CheatsBackCaption(void);
/* The cartridge closed the Cheats screen: nonzero while the port holds it (NativeOptions_HoldCheatsLeave). */
int Persist_CheatsLeave(void);
/* The transition mode of the page's fade (FADE_* of native_options.c: 1 opening, 2 closing, 3 open, 4 closed). */
int Persist_FadeMode(void);
/* The cartridge's Cheats screen (28) with the port's ENABLE ALL CHEATS (0) and ENABLE ALL UNLOCKS (1) rows. */
void Persist_OpenCheats(void);
void Persist_MoveCheat(int k, int index);
int Persist_CheatShown(int k);
void Persist_UpdateCheats(void);
void Persist_CloseCheats(void);
/* The cartridge's match volume screen (13): opened, its bytes changed by the game, closed. */
void Persist_OpenMatchVolume(void);
void Persist_CloseMatchVolume(void);
/* The game's memory blocks the pages hold. */
int Persist_Blocks(void);
/* The player the Configure and Bindings pages open on (0 to 3). */
void Persist_SetSelectedPlayer(int player);
/* The rows of the open Bindings page: the first action row, inline clear, and RESET DEFAULTS. */
int Persist_BindingFirstRow(void);
void Persist_ClearFirstBinding(void);
int Persist_BindingResetRow(void);
/* The input the first action row's focused cell holds now. */
N64cBind Persist_FirstBinding(void);

#endif
