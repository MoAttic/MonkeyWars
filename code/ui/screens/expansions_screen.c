/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Mods page: the live mod switch, the picker of a ROM or mod to install and the rescan. */
#include "ui/screens/expansions_screen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/mwui_menu.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/rom_text.h"
#include "ui/ui_screen.h"
#include "qcommon/com_format.h"

enum {
    EXP_ID_MOD = 1,
    EXP_ID_ADD_ROM = 2,
    EXP_ID_REFRESH = 3,
    EXP_ID_BACK = 4,
};

static ExpansionsHooks s_hooks;
static ExpansionsStatus s_status;
static char s_mod_line[128];
static char s_notice_line[144];

static void refresh_snapshot(void) {
    memset(&s_status, 0, sizeof s_status);
    if (s_hooks.query)
        s_hooks.query(s_hooks.ctx, &s_status);
    /* A hook that fills a string to the brim leaves no terminator. */
    s_status.active_mod[sizeof s_status.active_mod - 1] = '\0';
    s_status.active_mod_label[sizeof s_status.active_mod_label - 1] = '\0';
    s_status.notice[sizeof s_status.notice - 1] = '\0';

    /* A line too long for its row is cut and keeps its end. */
    if (!Com_Format(s_mod_line, sizeof s_mod_line, "%s", s_status.active_mod_label[0] ? s_status.active_mod_label : "VANILLA"))
        s_mod_line[sizeof s_mod_line - 1] = '\0';
    if (!Com_Format(s_notice_line, sizeof s_notice_line, "%s", s_status.notice))
        s_notice_line[sizeof s_notice_line - 1] = '\0';
}

void Expansions_Bind(const ExpansionsHooks *hooks) {
    s_hooks = hooks ? *hooks : (ExpansionsHooks){0};
}

static const MwuiNode *expansions_build(void *state, int *focus_id) {
    (void)state;
    refresh_snapshot();

    static MwuiNode kids[5];
    static MwuiNode panel;

    int n = 0;
    if (s_notice_line[0])
        kids[n++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "exp.notice"};
    kids[n++] = (MwuiNode){.kind = MWUI_CHOICE,
                           .id = EXP_ID_MOD,
                           .text_key = "exp.mod_cap",
                           .value_key = "exp.mod_val"};
    kids[n++] = (MwuiNode){.kind = MWUI_BUTTON, .id = EXP_ID_ADD_ROM, .text_key = "exp.add_rom"};
    kids[n++] = (MwuiNode){.kind = MWUI_BUTTON, .id = EXP_ID_REFRESH, .text_key = "exp.refresh"};
    kids[n++] = (MwuiNode){.kind = MWUI_BUTTON, .id = EXP_ID_BACK, .text_key = "exp.back"};

    panel = (MwuiNode){.kind = MWUI_PANEL, .min_w = 300.0f, .children = kids, .child_count = n};
    /* A rebuild keeps the row under the cursor. An opening (0) or a row the page does not have
     * starts on INSTALL ROM OR MOD. */
    if (*focus_id < EXP_ID_MOD || *focus_id > EXP_ID_BACK)
        *focus_id = EXP_ID_ADD_ROM;
    return ConsoleFrame_Wrap(&panel);
}

static const char *expansions_text(void *state, const char *key) {
    (void)state;
    if (!key)
        return nullptr;
    if (strcmp(key, "exp.notice") == 0)
        return s_notice_line;
    /* Mods is a port page: the cartridge has no mod or ROM strings, so these three stay literal. */
    if (strcmp(key, "exp.mod_cap") == 0)
        return "ACTIVE MOD:";
    if (strcmp(key, "exp.mod_val") == 0)
        return s_mod_line;
    if (strcmp(key, "exp.add_rom") == 0)
        return "INSTALL ROM OR MOD";
    if (strcmp(key, "exp.refresh") == 0)
        return "RESCAN";
    if (strcmp(key, "exp.back") == 0)
        return RomText(ROM_TEXT_GO_BACK);
    return nullptr;
}

static float expansions_level(void *state, int id) {
    (void)state;
    (void)id;
    return 0.0f;
}

void UI_ScreensExpansions(void) {
    const UI_ScreenDef def = {
        .owner = EXPANSIONS_SCREEN_OWNER,
        .backdrop = UI_BACKDROP_ROCK,
        .layer = UI_LAYER_MENU,
        .name = "Mod options",
        .type = &UI_SCREEN_MENU,
        .build = expansions_build,
        .text = expansions_text,
        .level = expansions_level,
        .state = nullptr,
    };
    const int status = UI_ScreenRegister(&def);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "mods screen %d refused with status %d\n", def.owner, status);
        abort();
    }
}

int Expansions_Action(const MwuiAction *action) {
    if (!action)
        return MOTECH_ERR_INVALID;
    if (action->kind == MWUI_ACT_NONE || action->kind == MWUI_ACT_FOCUS)
        return MOTECH_OK;
    if (action->kind == MWUI_ACT_BACK)
        return UI_ScreenClose(EXPANSIONS_SCREEN_OWNER);

    const bool turned = action->kind == MWUI_ACT_ADJUST || action->kind == MWUI_ACT_ACTIVATE;
    if (action->id == EXP_ID_MOD && turned) {
        const int delta = action->kind == MWUI_ACT_ADJUST ? action->delta : 1;
        if (s_hooks.cycle_mod)
            (void)s_hooks.cycle_mod(s_hooks.ctx, delta);
        return UI_ScreenRefresh(EXPANSIONS_SCREEN_OWNER);
    }
    if (action->kind != MWUI_ACT_ACTIVATE)
        return MOTECH_OK;

    switch (action->id) {
    case EXP_ID_ADD_ROM:
        if (s_hooks.add_rom)
            (void)s_hooks.add_rom(s_hooks.ctx);
        return UI_ScreenRefresh(EXPANSIONS_SCREEN_OWNER);
    case EXP_ID_REFRESH:
        if (s_hooks.refresh)
            (void)s_hooks.refresh(s_hooks.ctx);
        return UI_ScreenRefresh(EXPANSIONS_SCREEN_OWNER);
    case EXP_ID_BACK:
        return UI_ScreenClose(EXPANSIONS_SCREEN_OWNER);
    default:
        return MOTECH_OK;
    }
}
