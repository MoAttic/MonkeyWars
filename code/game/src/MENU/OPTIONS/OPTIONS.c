/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Dispatches every options screen action onto its row table, cvar and config.
 */
#include <string.h>

#include "PORT/MENU_SEAM.H"
#include "PORT/MENU_SOUND.H"
#include "motech/audio.h"
#include "motech/cvar.h"
#include "motech/status.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pause_ids.h"
#include "ui/ui_screen.h"

/**
 * Sounds a turned volume of the effects, as on the cartridge, where a turn of the music is heard in the music itself. The mixer
 * reads the volume cvars, so no row starts, fades or restarts a song.
 * @param row The row that turned.
 * @return MOTECH_OK or the refusal of the cue.
 */
static int volume_changed(const OptRow *row) {
    static const char *const effects[] = {MOTECH_CVAR_S_VOLUME, MOTECH_CVAR_S_SFXVOLUME, MOTECH_CVAR_S_VOICEVOLUME};
    for (size_t i = 0; row->cvar && i < sizeof effects / sizeof effects[0]; i++) {
        if (strcmp(row->cvar, effects[i]) == 0)
            return G_MenuSound(MENU_ACT_SLIDE, nullptr);
    }
    return MOTECH_OK;
}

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
    status = volume_changed(row);
    if (status != MOTECH_OK)
        return status;
    return UI_ScreenRefresh(owner);
}

int G_MenuOptionsSetLevel(int owner, int id, float level) {
    const OptPage *page = Options_PageFind(owner);
    if (!page)
        return MOTECH_ERR_NOT_FOUND;
    if (id == OPT_TAB_ID && page->tab_count > 0) {
        if (!(level >= 0.0f && level <= 1.0f))
            return MOTECH_ERR_INVALID;
        const int status = Options_TabSet(page, (int)(level * (float)(page->tab_count - 1) + 0.5f));
        return status != MOTECH_OK ? status : UI_ScreenRefresh(owner);
    }
    if (id < 1 || id > page->count)
        return MOTECH_ERR_INVALID;
    const OptRow *row = &page->rows[id - 1];
    int status = Options_RowSetLevel(row, level);
    if (status != MOTECH_OK)
        return status;
    status = G_OptionRowMirror(row);
    if (status != MOTECH_OK)
        return status;
    status = volume_changed(row);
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

int G_MenuOptionsAction(int owner, const MwuiAction *action) {
    const OptPage *page = Options_PageFind(owner);
    if (!page || !action)
        return page ? MOTECH_ERR_INVALID : MOTECH_ERR_NOT_FOUND;
    switch (action->kind) {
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
    if (action->id == OPT_TAB_ID && page->tab_count > 0) {
        const int delta = action->kind == MWUI_ACT_ADJUST ? action->delta : 1;
        int status = Options_TabAdjust(page, delta);
        if (status != MOTECH_OK)
            return status;
        return UI_ScreenRefresh(owner);
    }
    if (action->id < 1 || action->id > page->count)
        return MOTECH_ERR_INVALID;
    const OptRow *row = &page->rows[action->id - 1];
    switch (row->kind) {
    case OPT_ROW_LINK:
        return action->kind == MWUI_ACT_ACTIVATE ? UI_ScreenOpen(row->target) : MOTECH_OK;
    case OPT_ROW_PRESET:
        return action->kind == MWUI_ACT_ACTIVATE ? preset_press(owner, row) : MOTECH_OK;
    case OPT_ROW_BACK:
        return action->kind == MWUI_ACT_ACTIVATE ? page_leave(owner) : MOTECH_OK;
    case OPT_ROW_RANGE:
    case OPT_ROW_AUDIO_LEVEL:
        return action->kind == MWUI_ACT_ADJUST ? row_turn(owner, row, action->delta) : MOTECH_OK;
    case OPT_ROW_TOGGLE:
    case OPT_ROW_CHOICE:
    case OPT_ROW_CHEAT:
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
