/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Dispatches every options screen action onto its row table, cvar and config.
 */
#include "PORT/MENU_SEAM.H"
#include "motech/status.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pause_ids.h"
#include "ui/ui_screen.h"

/**
 * Changes the setting of a row and refreshes the page that shows it.
 * @param owner Screen owner id.
 * @param row Row table entry.
 * @param delta Minus one or one.
 * @return MOTECH_OK or the first negative status.
 */
static int row_turn(int owner, const OptRow *row, int delta) {
    int status = Options_RowAdjust(row, delta);
    if (status != MOTECH_OK)
        return status;
    status = G_OptionRowMirror(row);
    if (status != MOTECH_OK)
        return status;
    return UI_ScreenRefresh(owner);
}

int G_MenuOptionsSetLevel(int owner, int id, float level) {
    const OptPage *page = Options_PageFind(owner);
    if (!page)
        return MOTECH_ERR_NOT_FOUND;
    if (id == OPT_TAB_ID && Options_TabCount(page) > 0) {
        if (!(level >= 0.0f && level <= 1.0f))
            return MOTECH_ERR_INVALID;
        const int status = Options_TabSet(page, (int)(level * (float)(Options_TabCount(page) - 1) + 0.5f));
        return status != MOTECH_OK ? status : UI_ScreenRefresh(owner);
    }
    if (id < 1 || id > page->count)
        return MOTECH_ERR_INVALID;
    const OptRow *row = &page->rows[id - 1];
    int status = Options_RowSetLevel(row, level);
    if (status != MOTECH_OK)
        return status;
    status = G_OptionRowMirror(row);
    return status != MOTECH_OK ? status : UI_ScreenRefresh(owner);
}

/**
 * Writes config.cfg and closes a page. The Options page over a paused match closes behind the whoosh sweep that leads back
 * to the pause bay.
 * @param owner Screen owner id.
 * @return MOTECH_OK or the first negative status.
 */
static int page_leave(int owner) {
    const OptPage *page = Options_PageFind(owner);
    Options_TabReset(page);
    int status = Options_Save();
    if (status != MOTECH_OK)
        return status;
    if (owner == PAUSE_PAGE_OPTIONS && G_MatchPaused())
        return G_PauseSweepBack(owner);
    return UI_ScreenClose(owner);
}

/**
 * Writes a preset, lets the running match follow it, and closes the page that asked.
 * @param owner Screen owner id.
 * @param row Preset row.
 * @return MOTECH_OK or the first negative status.
 */
static int preset_press(int owner, const OptRow *row) {
    int status = Options_RowAdjust(row, 1);
    if (status != MOTECH_OK)
        return status;
    status = G_OptionRowMirror(row);
    if (status != MOTECH_OK)
        return status;
    return page_leave(owner);
}

/* A row that opens or leaves something acts on a press alone. */
static int row_open(int owner, const OptRow *row) {
    switch ((int)row->kind) {
    case OPT_ROW_LINK:
        return UI_ScreenOpen(row->target);
    case OPT_ROW_PRESET:
        return preset_press(owner, row);
    default:
        return page_leave(owner);
    }
}

/* A row with a value turns it: a range by a step alone, any other also by a press. */
static int row_change(int owner, const OptRow *row, const MwuiAction *action) {
    switch ((int)row->kind) {
    case OPT_ROW_RANGE:
    case OPT_ROW_AUDIO_LEVEL:
        return action->kind == MWUI_ACT_ADJUST ? row_turn(owner, row, action->delta) : MOTECH_OK;
    case OPT_ROW_TOGGLE:
    case OPT_ROW_CHOICE:
    case OPT_ROW_CHEAT:
    case OPT_ROW_MOD_UNLOCK:
    case OPT_ROW_RESOLUTION:
    case OPT_ROW_FRAME_LIMIT:
    case OPT_ROW_SYNC:
    case OPT_ROW_MONITOR:
    case OPT_ROW_ANTIALIAS:
    case OPT_ROW_AUDIO:
        return row_turn(owner, row, action->kind == MWUI_ACT_ADJUST ? action->delta : 1);
    default:
        return MOTECH_OK;
    }
}

/**
 * Answers a press or a turn of a row.
 * @param owner Screen owner id.
 * @param row Row table entry.
 * @param action The press or the turn.
 * @return MOTECH_OK or the first negative status.
 */
static int row_press(int owner, const OptRow *row, const MwuiAction *action) {
    switch ((int)row->kind) {
    case OPT_ROW_LINK:
    case OPT_ROW_PRESET:
    case OPT_ROW_BACK:
        return action->kind == MWUI_ACT_ACTIVATE ? row_open(owner, row) : MOTECH_OK;
    default:
        return row_change(owner, row, action);
    }
}

int G_MenuOptionsAction(int owner, const MwuiAction *action) {
    const OptPage *page = Options_PageFind(owner);
    if (!page || !action)
        return page ? MOTECH_ERR_INVALID : MOTECH_ERR_NOT_FOUND;
    switch ((int)action->kind) {
    case MWUI_ACT_NONE:
    case MWUI_ACT_FOCUS:
        return MOTECH_OK;
    case MWUI_ACT_BACK:
        return page_leave(owner);
    case MWUI_ACT_ADJUST:
    case MWUI_ACT_ACTIVATE:
        break;
    default:
        return MOTECH_ERR_INVALID;
    }
    if (action->id == OPT_TAB_ID && Options_TabCount(page) > 0) {
        const int delta = action->kind == MWUI_ACT_ADJUST ? action->delta : 1;
        int status = Options_TabAdjust(page, delta);
        if (status != MOTECH_OK)
            return status;
        return UI_ScreenRefresh(owner);
    }
    if (action->id < 1 || action->id > page->count)
        return MOTECH_ERR_INVALID;
    const OptRow *row = &page->rows[action->id - 1];
    return row_press(owner, row, action);
}
