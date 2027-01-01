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

#include "assets/pack_cheats.h"
#include "motech/audio_options.h"
#include "motech/config.h"
#include "motech/cvar.h"
#include "motech/frame_limit.h"
#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Most rows one options page holds. */
#define OPT_MAX_ROWS 32
/** Node id of a tabbed options page's top tab selector. */
#define OPT_TAB_ID 100
/** Most bytes of one row value text. */
#define OPT_VALUE_BYTES 48
/** Owner of the credits roll the Cheats page opens. */
#define OPT_PAGE_CREDITS 20033
/** Owner of the question RESET TO N64 EXPERIENCE asks. */
#define OPT_PAGE_N64_RESET 20046
/** Lines of the credits shown at once. */
#define OPT_CREDITS_SHOWN 10
/** Game frames a credits line stands before the roll moves up by one. */
#define OPT_CREDITS_SECONDS (1.2)
/** Most monitors the rows list. */
#define OPT_OUTPUT_MAX 16
/** Most bytes of a monitor name. */
#define OPT_OUTPUT_NAME 128
/** Most display modes of one monitor the rows take. */
#define OPT_MODE_MAX 1024

/** What a row does. */
typedef enum OptRowKind {
    OPT_ROW_LABEL = 0, /**< Caption only, never focused. */
    OPT_ROW_TOGGLE,    /**< A cvar shown as OFF at 0 and ON from 1. A turn writes 0 or 1. */
    OPT_ROW_RANGE,     /**< A whole number cvar from min to max in steps, drawn as a slider. */
    OPT_ROW_AUDIO_LEVEL, /**< A slider of the audio options table, shown in percent. */
    OPT_ROW_CHOICE,    /**< A cvar that takes one of the labels, by index or by the matching values text. */
    OPT_ROW_CHEAT,     /**< One of the game cheats, read and written through the bound cheat hooks. */
    OPT_ROW_MOD_UNLOCK, /**< Unlock All of one list of the mod whose tab shows, over the bound mods. */
    OPT_ROW_RESOLUTION, /**< The window size over the two size cvars, greyed with the display's size outside a window. */
    OPT_ROW_FRAME_LIMIT, /**< The frame cap over its cvar and the unlock that lets it hold. */
    OPT_ROW_SYNC,       /**< How a picture waits for the display, over the vsync and the variable refresh cvars. */
    OPT_ROW_MONITOR,    /**< The monitor by number and name, greyed in a window and with one monitor. */
    OPT_ROW_ANTIALIAS,  /**< The antialiasing method over its cvar and the samples a sampled method needs. */
    OPT_ROW_AUDIO,      /**< A toggle or choice of the audio options table. */
    OPT_ROW_CREDIT,    /**< One line of the credits roll, target lines below its top. Never focused. */
    OPT_ROW_LINK,      /**< Opens the options screen named by target. */
    OPT_ROW_PRESET,    /**< A button that resets the controls, writes its preset, saves config.cfg and closes the page. */
    OPT_ROW_BACK       /**< Writes config.cfg and closes the page. */
} OptRowKind;

/** The setting a row hangs on. While that setting is off the row reads OFF, is greyed and takes no change. */
typedef enum OptNeeds {
    OPT_NEEDS_NOTHING = 0,
    OPT_NEEDS_LIGHTING, /**< Dynamic lighting. */
    OPT_NEEDS_SAMPLES   /**< An antialiasing method that draws samples. */
} OptNeeds;

/**
 * The words of a row: the cartridge string of a given id, or for a word the cartridge lacks the port's literal. A caption
 * sets one of the two and the builder fails on a row that sets neither or a string id the cartridge table does not hold.
 * A credits line alone sets neither, since its words come from the roll.
 */
typedef struct OptCaption {
    const char *text; /**< A port word the cartridge has no string for, or nullptr. */
    int rom_id;       /**< A cartridge string id (rom_text.h), or 0. */
} OptCaption;

/** One setting a preset row writes. */
typedef struct OptPresetValue {
    const char *cvar;  /**< Cvar name, or nullptr to end a preset. */
    const char *value; /**< Cvar text the preset writes. */
} OptPresetValue;

/** One row of a page table. */
typedef struct OptRow {
    const char *cvar;               /**< The cvar the row binds, or nullptr. An audio row names its option id. */
    const char *const *labels;      /**< Choice labels, nullptr terminated. */
    const char *const *values;      /**< Choice cvar texts, or nullptr when the cvar holds the label index. */
    /** The settings an OPT_ROW_PRESET button writes, or nullptr. They stay ordinary rows the player can change afterwards. */
    const OptPresetValue *preset;
    const OptPresetValue *seat_preset; /**< The settings it writes for every seat, named without the number, or nullptr. */
    OptCaption caption;             /**< The words of the row. */
    OptRowKind kind;
    OptNeeds needs;                 /**< The setting the row hangs on. */
    int min, max, step;             /**< Range limits and step. */
    int target;                     /**< Screen owner a link opens, the cheat index, the credits line or the Pack_List. */
    int section;                    /**< Tab index on a tabbed page, or -1 to show on every tab. */
    bool percent;                   /**< Format a whole range value with a trailing percent sign. */
    bool foot;                      /**< Stands in the group at the foot of its page, which GO BACK ends. */
} OptRow;

/** One options screen: its owner id, optional tabs and its rows. */
typedef struct OptPage {
    const char *name;
    const char *const *tabs;
    const OptRow *rows;
    int owner;
    int tab_count;
    float min_w;
    int count;
    float row_h;                    /**< Height of a row in design units, 0 for the row height of the theme. */
    float letters;                  /**< How many times larger the words are than the theme's, 0 for 1. */
    bool by_mod;                    /**< Its tabs are the game and each bound mod, and it has none while no mod is bound. */
    bool start_on_back;             /**< The cursor opens on the last row, GO BACK or CANCEL, in place of the first. */
} OptPage;

/** The outputs of the machine, as the rows show them. */
typedef struct OptOutputs {
    int monitor_count;                             /**< Monitors named, 0 with no window. */
    char monitor[OPT_OUTPUT_MAX][OPT_OUTPUT_NAME]; /**< Names in the order the display cvar counts. */
    unsigned display_w, display_h;                 /**< Size of the display the window is on, 0 when unknown. */
    MoTechDisplayMode mode[OPT_MODE_MAX];          /**< Modes of that display, in the units of the window size. */
    int mode_count;                                /**< Modes listed, 0 with no window. */
    uint32_t current_mhz;                          /**< Its refresh rate in millihertz, 0 when unknown. */
} OptOutputs;

/** The mods of the Cheats page, each with a tab. Every member is required. */
typedef struct OptMods {
    int (*count)(void);                                  /**< Mods with a tab. */
    const char *(*title)(int mod);                       /**< Its title, for a mod below the count. */
    Pack_Switch (*state)(int mod, Pack_List list);       /**< Its Unlock All of a list. */
    int (*set)(int mod, Pack_List list, bool on);        /**< Turns it. MOTECH_OK or the refusal. */
} OptMods;

/** Hooks and stores the options rows read and write. Every member is required. */
typedef struct OptBinding {
    MoTechCvarRegistry *cvars;
    MoTechConfig *config;
    int (*cheat_is_on)(int index);
    void (*cheat_set)(int index, int on);
    int (*cheat_is_locked)(int index);
    OptMods mods;
    /** Fills the outputs of the machine as they are now. The struct comes zeroed. */
    void (*outputs)(OptOutputs *out);
    /** Gives a line of the credits, or nullptr for the one past the last. No call goes further. */
    const char *(*credits_line)(int index);
    /** Gives the audio options table, or nullptr while no audio is open, which greys the device and the speakers. */
    MoTechAudioOptions *(*audio)(void);
    /** Restores the factory binds and the default input tuning of every player. False when a part was refused. */
    bool (*controls_reset)(void);
} OptBinding;

/**
 * Binds the options rows to the live registry, config and cheat hooks.
 * @param binding Borrowed binding that outlives every options screen.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when a member is missing.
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
 * Finds the row that turns a cvar.
 * @param cvar Cvar name.
 * @return The row, or nullptr when no page has one.
 */
const OptRow *Options_RowFind(const char *cvar);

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
 * @param focus_id Holds the id the cursor stands on, 0 for a page that opens. Receives the same id while a row that
 *        takes the cursor has it, else the row the page opens on.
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
 * Changes one row by a step. A slider stops at its ends and a list goes around. A turn of
 * dynamic lighting turns the weapon lights, the prop lights and the shadows with it. A preset row writes every one of its
 * settings, or none when one of them is not registered.
 * @param row Row table entry.
 * @param delta Minus one or one.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a missing cvar, MOTECH_ERR_UNSUPPORTED for a greyed row, or the
 *         status the cvar validator refused with.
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
 * Counts the tabs a page has now.
 * @param page Page table.
 * @return The count, 0 for a page with none.
 */
int Options_TabCount(const OptPage *page);

/**
 * Gives the name of a tab.
 * @param page Page table.
 * @param index Tab index below Options_TabCount.
 * @return The name, valid until the next call, or nullptr past the last tab.
 */
const char *Options_TabName(const OptPage *page, int index);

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

/** Puts the credits roll back to its first line, as when its page opens. */
void Options_CreditsReset(void);

/**
 * Moves the credits roll by a time. It stops with the last line at the bottom.
 * @param seconds Length of the step.
 */
void Options_CreditsStep(double seconds);

/**
 * Copies the cvar a row just changed into the game setting that still holds the same option for the running match: the blood
 * color and the brightness. A preset row copies every setting it wrote.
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
