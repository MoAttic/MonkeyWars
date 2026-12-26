/* SPDX-License-Identifier: GPL-3.0-or-later */
/* In-game EXPANSIONS menu screen: installed additive packs, live mod switch, ROM picker, refresh.
 */
#include "ui/screens/expansions_screen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/mwui_menu.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/rom_text.h"
#include "ui/ui_screen.h"

enum {
    EXP_ID_MOD = 1,
    EXP_ID_ADD_ROM = 2,
    EXP_ID_REFRESH = 3,
    EXP_ID_BACK = 4,
};

static ExpansionsHooks s_hooks;
static ExpansionsStatus s_status;
static char s_editions_line[160];
static char s_overrides_line[96];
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

    /* Format installed additive editions summary. */
    char list[128] = "";
    const struct {
        bool present;
        const char *label;
    } eds[] = {
        {s_status.has_us_rev1, "US 1.1"}, {s_status.has_us, "US 1.0"}, {s_status.has_eu, "EU"},
        {s_status.has_eu_x, "EU-X"},      {s_status.has_de, "DE"},
    };
    for (size_t i = 0; i < sizeof eds / sizeof eds[0]; ++i) {
        if (!eds[i].present)
            continue;
        const size_t used = strlen(list);
        (void)snprintf(list + used, sizeof list - used, "%s%s", used ? ", " : "", eds[i].label);
    }
    if (s_status.extra_pk3_count > 0) {
        const size_t used = strlen(list);
        const char *separator = used ? ", " : "";
        (void)snprintf(list + used, sizeof list - used, "%s+%zu PACK%s", separator,
                       s_status.extra_pk3_count, s_status.extra_pk3_count == 1 ? "" : "S");
    }
    (void)snprintf(s_editions_line, sizeof s_editions_line, "PACKS: %s", list[0] ? list : "NONE");
    (void)snprintf(s_overrides_line, sizeof s_overrides_line, "OVERRIDES: %zu FILE%s",
                   s_status.override_files, s_status.override_files == 1 ? "" : "S");
    (void)snprintf(s_mod_line, sizeof s_mod_line, "%s",
                   s_status.active_mod_label[0] ? s_status.active_mod_label : "VANILLA");
    (void)snprintf(s_notice_line, sizeof s_notice_line, "%s", s_status.notice);
}

void Expansions_Bind(const ExpansionsHooks *hooks) {
    s_hooks = hooks ? *hooks : (ExpansionsHooks){0};
}

static const MwuiNode *expansions_build(void *state, int *focus_id) {
    (void)state;
    refresh_snapshot();

    static MwuiNode kids[9];
    static MwuiNode panel;

    int n = 0;
    kids[n++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "exp.packs"};
    kids[n++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "exp.overrides"};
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
     * starts on ADD ROM. */
    if (*focus_id < EXP_ID_MOD || *focus_id > EXP_ID_BACK)
        *focus_id = EXP_ID_ADD_ROM;
    return ConsoleFrame_Wrap(&panel);
}

static const char *expansions_text(void *state, const char *key) {
    (void)state;
    if (!key)
        return nullptr;
    if (strcmp(key, "exp.packs") == 0)
        return s_editions_line;
    if (strcmp(key, "exp.overrides") == 0)
        return s_overrides_line;
    if (strcmp(key, "exp.notice") == 0)
        return s_notice_line;
    /* Expansions is a port page: the cartridge has no mod or ROM strings, so these three stay
     * literal. */
    if (strcmp(key, "exp.mod_cap") == 0)
        return "ACTIVE MOD:";
    if (strcmp(key, "exp.mod_val") == 0)
        return s_mod_line;
    if (strcmp(key, "exp.add_rom") == 0)
        return "ADD ROM / EXPANSION";
    if (strcmp(key, "exp.refresh") == 0)
        return "REFRESH MODS";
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
        .name = "Expansions",
        .type = &UI_SCREEN_MENU,
        .build = expansions_build,
        .text = expansions_text,
        .level = expansions_level,
        .state = nullptr,
    };
    const int status = UI_ScreenRegister(&def);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "expansions screen %d refused with status %d\n", def.owner, status);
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

    if (action->id == EXP_ID_MOD &&
        (action->kind == MWUI_ACT_ADJUST || action->kind == MWUI_ACT_ACTIVATE)) {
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
