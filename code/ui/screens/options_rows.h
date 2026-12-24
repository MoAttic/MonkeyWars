/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Row tables for the options screens, bound to the MoTech cvar registry and config.
 *
 * Every options page is a table of rows. One builder turns a table into a MwuiNode tree and one adjuster applies a
 * row to its cvar, so no page holds layout or pixel code of its own.
 */
#ifndef UI_SCREENS_OPTIONS_ROWS_H
#define UI_SCREENS_OPTIONS_ROWS_H

#include <stdbool.h>
#include <stddef.h>

#include "motech/config.h"
#include "motech/cvar.h"
#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Most rows one options page holds. */
#define OPT_MAX_ROWS 24
/** Node id of a tabbed options page's top tab selector. */
#define OPT_TAB_ID 100
/** Most bytes of one row value text. */
#define OPT_VALUE_BYTES 48
/** Cue played when a slider row turns. */
#define OPT_CUE_TICK 1120u
/** Music track the options pages play. */
#define OPT_TRACK_MENU 52u

/** What a row does. */
typedef enum OptRowKind {
    OPT_ROW_LABEL = 0, /**< Caption only, never focused. */
    OPT_ROW_TOGGLE,    /**< A cvar of 0 or 1 shown as OFF or ON. */
    OPT_ROW_RANGE,     /**< A whole number cvar from min to max in steps, drawn as a slider. */
    OPT_ROW_FRACTION,  /**< A cvar from 0 to 1 in tenths, drawn as a slider shown in percent. */
    OPT_ROW_CHOICE,    /**< A cvar that takes one of the labels, by index or by the matching values text. */
    OPT_ROW_CHEAT,     /**< One of the game cheats, read and written through the bound cheat hooks. */
    OPT_ROW_LINK,      /**< Opens the options screen named by target. */
    OPT_ROW_SAVE,      /**< Writes config.cfg and closes the page. */
    OPT_ROW_BACK       /**< Writes config.cfg and closes the page. */
} OptRowKind;

/**
 * The words of a row: the cartridge string of a given id, or for a word the cartridge lacks the port's literal. A caption
 * sets one of the two and the builder fails on a row that sets neither or a string id the cartridge table does not hold.
 */
typedef struct OptCaption {
    const char *text; /**< A port word the cartridge has no string for, or nullptr. */
    int rom_id;       /**< A cartridge string id (rom_text.h), or 0. */
} OptCaption;

/** One row of a page table. */
typedef struct OptRow {
    OptRowKind kind;
    OptCaption caption;             /**< The words of the row. */
    const char *cvar;               /**< The cvar the row binds, or nullptr. */
    int min, max, step;             /**< Range limits and step. */
    const char *const *labels;      /**< Choice labels, nullptr terminated. */
    const char *const *values;      /**< Choice cvar texts, or nullptr when the cvar holds the label index. */
    int target;                     /**< Screen owner a link opens or the cheat index. */
    int section;                    /**< Tab index on a tabbed page, or -1 to show on every tab. */
    bool percent;                   /**< Format a whole range value with a trailing percent sign. */
    bool experimental;              /**< The row is marked Experimental in its caption. */
} OptRow;

/** One options screen: its owner id, optional tabs and its rows. */
typedef struct OptPage {
    int owner;
    const char *name;
    const char *const *tabs;
    int tab_count;
    float min_w;
    const OptRow *rows;
    int count;
} OptPage;

/** Hooks and stores the options rows read and write. */
typedef struct OptBinding {
    MoTechCvarRegistry *cvars;
    MoTechConfig *config;
    int (*cheat_is_on)(int index);
    void (*cheat_set)(int index, int on);
} OptBinding;

/**
 * Binds the options rows to the live registry, config and cheat hooks.
 * @param binding Borrowed binding that outlives every options screen.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when the registry or config is missing.
 */
int Options_Bind(const OptBinding *binding);

/**
 * Finds the page table of one options screen.
 * @param owner Screen owner id from screens.h.
 * @return The page, or nullptr when the owner is not an options screen.
 */
const OptPage *Options_PageFind(int owner);

/**
 * Returns how many options pages exist.
 * @return The page count.
 */
int Options_PageCount(void);

/**
 * Returns one page by position.
 * @param index Zero based position below Options_PageCount.
 * @return The page, or nullptr past the end.
 */
const OptPage *Options_PageAt(int index);

/**
 * Gives the words of a row.
 * @param row Row table entry.
 * @return The cartridge string of the caption's id, or its port literal, or nullptr for a caption that names both or
 *         neither or a string id the cartridge table does not hold.
 */
const char *Options_RowCaption(const OptRow *row);

/**
 * Builds the node tree of a page from its table.
 * @param page Page table.
 * @param focus_id Receives the id of the first focusable row.
 * @return The root node, valid until the next build of the same page, or nullptr for an unknown page.
 */
const MwuiNode *Options_PageBuild(const OptPage *page, int *focus_id);

/**
 * Writes the value text of a row.
 * @param row Row table entry.
 * @param out Destination text.
 * @param capacity Byte capacity of out.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND when the cvar is missing, or MOTECH_ERR_INVALID for an unreadable value.
 */
int Options_RowValue(const OptRow *row, char *out, size_t capacity);

/**
 * Reads the slider level of a row.
 * @param row Row table entry.
 * @return A level from 0 to 1, or 0 when the value cannot be read.
 */
float Options_RowLevel(const OptRow *row);

/**
 * Turns one row by a step.
 * @param row Row table entry.
 * @param delta Minus one or one.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a missing cvar, or the status the cvar validator refused with.
 */
int Options_RowAdjust(const OptRow *row, int delta);

/**
 * Sets a row straight to a level, the way a press or drag on a slider track does.
 * @param row Row table entry: a range, fraction, toggle, choice or cheat row.
 * @param level A level from 0 to 1. A range lands on the nearest step, a fraction on the nearest tenth, a toggle or choice
 *        on the nearest label and a cheat is on from one half up.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a missing cvar, MOTECH_ERR_INVALID for a level outside 0 to 1 or a row
 *         that holds no level, or the status the cvar validator refused with.
 */
int Options_RowSetLevel(const OptRow *row, float level);

/**
 * Reads the label index a choice or toggle row holds.
 * @param row Row table entry.
 * @return The index, or -1 for a row that is no choice or whose cvar holds no label.
 */
int Options_RowIndex(const OptRow *row);

/**
 * Sets the active tab of a tabbed page directly.
 * @param page Page table.
 * @param index Tab index from 0 to tab_count minus one.
 * @return MOTECH_OK or MOTECH_ERR_INVALID when the page has no tabs or the index is out of range.
 */
int Options_TabSet(const OptPage *page, int index);

/**
 * Advances the active tab of a tabbed page by delta (-1 or 1).
 * @param page Page table.
 * @param delta Minus one or one.
 * @return MOTECH_OK or MOTECH_ERR_INVALID when the page has no tabs or delta is out of range.
 */
int Options_TabAdjust(const OptPage *page, int delta);

/**
 * Resets the active tab of a page back to its first tab.
 * @param page Page table.
 */
void Options_TabReset(const OptPage *page);

/**
 * Copies the cvar a row just changed into the game setting that still holds the same option for the running match: the blood
 * color and the brightness.
 * @param row The row.
 * @return MOTECH_OK, also for a row with no such setting, or MOTECH_ERR_INVALID when the blood cvar holds no label.
 * @behavior Implemented by the game in code/game/src/MENU/SETTINGS/SETTINGS_ACTION.c.
 */
int G_OptionRowMirror(const OptRow *row);

/**
 * Writes config.cfg through the bound config.
 * @return MOTECH_OK or the negative status of the save.
 */
int Options_Save(void);

#ifdef __cplusplus
}
#endif

#endif
