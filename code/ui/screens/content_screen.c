/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Content Options. See content_screen.h.
 */
#include "ui/screens/content_screen.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input/in_pak.h"
#include "input/in_pak_shelf.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/mwui_menu.h"
#include "ui/mwui_theme.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/expansions_screen.h"
#include "ui/screens/rom_text.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

static_assert((int)EXPANSIONS_ROW_END <= (int)CONTENT_ROW_BACK && (int)CONTENT_ROW_END <= (int)EXPANSIONS_ROW_PACK,
              "the rows of the mods have ids of their own");

/** The tabs of the page. */
typedef enum ContentTab { TAB_MODS = 0, TAB_PAK, TAB_COUNT } ContentTab;

/** The rows a tab has room for under the selector, so the box is as tall on both until the list of the packs is longer, and
 * the most nodes of a page. */
enum { TAB_ROWS = 4, PAGE_NODES = 12 };
static_assert(EXPANSIONS_NODES + 4 <= PAGE_NODES, "the rows of the mods fit the page");

/** The letters of the name of a pak that show, and its room with the words of the question around it. */
enum { PAK_NAME_SHOWN = 20, LINE_BYTES = 48 };

static ContentPakHost s_host;
static ContentTab s_tab;
static int s_player;        /* whose controller the Controller Pak tab shows */
static unsigned s_swapped;  /* the players whose pak changed */
static int s_focus;         /* the row the next build puts the cursor on, 0 for the one it is on */
static const char *s_notice; /* why the last change failed, or nullptr */
static char s_picked[CONTENT_PATH_BYTES]; /* the file the question is about, empty while there is none */
static char s_player_line[LINE_BYTES], s_pak_line[LINE_BYTES], s_question[LINE_BYTES];

void Content_PakHostSet(const ContentPakHost *host)
{
    s_host = host ? *host : (ContentPakHost){0};
}

unsigned Content_TakeSwapped(void)
{
    const unsigned swapped = s_swapped;
    s_swapped = 0;
    return swapped;
}

/**
 * Writes the name of a pak as the page shows it: its file name in capitals with no folder and no ending. A name cut short ends
 * in three dots.
 * @param path The path of the pak.
 * @param out Receives PAK_NAME_SHOWN characters and an end mark.
 */
static void pak_name(const char *path, char out[PAK_NAME_SHOWN + 1])
{
    const char *leaf = path;
    for (const char *at = path; *at; ++at)
        if (*at == '/' || *at == '\\')
            leaf = at + 1;
    const char *dot = strrchr(leaf, '.');
    const size_t length = dot && dot != leaf ? (size_t)(dot - leaf) : strlen(leaf);
    size_t shown = 0;
    for (; shown < length && shown < PAK_NAME_SHOWN; ++shown) {
        const unsigned char letter = (unsigned char)leaf[shown];
        const bool ascii = letter > ' ' && letter < 0x7F;
        const bool joins = letter == '-' || letter == '_'; /* the words of a file name stand apart */
        out[shown] = ascii && !joins ? (char)toupper(letter) : ' ';
    }
    out[shown] = '\0';
    if (length > PAK_NAME_SHOWN)
        memcpy(out + PAK_NAME_SHOWN - 3, "...", 3);
}

/** Writes the lines of the Controller Pak tab from the slots as they are now. */
static void pak_lines(void)
{
    char name[PAK_NAME_SHOWN + 1];
    const char *path = IN_PakShelfPath(s_player);
    pak_name(path, name);
    Com_Text(s_player_line, sizeof s_player_line, "PLAYER %d", s_player + 1);
    Com_Text(s_pak_line, sizeof s_pak_line, "%s", path[0] ? name : "UNPLUGGED");
    pak_name(s_picked, name);
    Com_Text(s_question, sizeof s_question, "OVERWRITE %s?", name);
}

/**
 * Builds the rows of the Controller Pak tab, or the question of an imported pak whose name is taken.
 * @param out Receives the rows.
 * @return How many there are.
 */
static int pak_rows(MwuiNode out[PAGE_NODES])
{
    int count = 0;
    pak_lines();
    if (s_picked[0]) {
        out[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "pak.question"};
        out[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONTENT_ROW_OVERWRITE, .text_key = "pak.overwrite"};
        out[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONTENT_ROW_KEEP_BOTH, .text_key = "pak.keep_both"};
        return count;
    }
    out[count++] = (MwuiNode){.kind = MWUI_TABS, .id = CONTENT_ROW_PLAYER, .text_key = "pak.player"};
    if (s_notice)
        out[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "pak.notice"};
    out[count++] = (MwuiNode){.kind = MWUI_CHOICE, .id = CONTENT_ROW_PAK, .text_key = "pak.caption", .value_key = "pak.name"};
    out[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONTENT_ROW_IMPORT, .text_key = "pak.import", .disabled = !s_host.pick};
    out[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONTENT_ROW_UNPLUG, .text_key = "pak.unplug",
                              .disabled = !IN_PakShelfPath(s_player)[0]};
    return count;
}

/**
 * Tells whether the cursor can stand on a row of a page, the packs in their list among them.
 * @param nodes The rows.
 * @param count How many.
 * @param id The row.
 * @return True for a row that is there and not greyed.
 */
static bool has_row(const MwuiNode *nodes, int count, int id)
{
    for (int i = 0; i < count; ++i)
        if (id != 0 && nodes[i].id == id && !nodes[i].disabled)
            return true;
    return s_tab == TAB_MODS && Expansions_Holds(id);
}

const MwuiNode *Content_Build(void *state, int *focus_id)
{
    static MwuiNode nodes[PAGE_NODES];
    static MwuiNode panel;
    (void)state;
    const bool asks = s_tab == TAB_PAK && s_picked[0];
    int count = 0;
    nodes[count++] = (MwuiNode){.kind = MWUI_TABS, .id = CONTENT_ROW_TAB, .text_key = "content.tab", .disabled = asks};
    nodes[count++] = (MwuiNode){.kind = MWUI_SPACER, .min_h = MWUI_SUBPAGE_HEAD_GAP};
    int lines = 0;
    if (s_tab == TAB_PAK) {
        lines = pak_rows(nodes + count);
        count += lines;
    } else {
        count += Expansions_Rows(nodes + count, &lines);
    }
    const MwuiSpacing *spacing = &mwui_theme_shared()->spacing;
    const float free = lines < TAB_ROWS ? (float)(TAB_ROWS - lines) * (spacing->compact_h + spacing->gap) : 0.0f;
    nodes[count++] = (MwuiNode){.kind = MWUI_SPACER, .min_h = MWUI_ACTIONS_GAP + free};
    if (asks)
        nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONTENT_ROW_CANCEL, .text_key = "pak.cancel"};
    else
        nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONTENT_ROW_BACK, .text_key = "content.back"};
    panel = (MwuiNode){.kind = MWUI_PANEL, .min_w = MWUI_SUBPAGE_W, .compact = 1, .children = nodes, .child_count = count};
    if (has_row(nodes, count, s_focus))
        *focus_id = s_focus;
    else if (!has_row(nodes, count, *focus_id))
        *focus_id = asks ? CONTENT_ROW_CANCEL : CONTENT_ROW_TAB;
    s_focus = 0;
    return ConsoleFrame_Wrap(&panel);
}

const char *Content_Words(void *state, const char *key)
{
    /* The page is the port's own: the cartridge has no words for it but GO BACK. */
    const struct {
        const char *key, *words;
    } lines[] = {{"content.tab", s_tab == TAB_PAK ? "CONTROLLER PAK" : "MODS & EXPANSIONS"},
                 {"content.back", RomText(ROM_TEXT_GO_BACK)},
                 {"pak.player", s_player_line},
                 {"pak.caption", "PAK:"},
                 {"pak.name", s_pak_line},
                 {"pak.notice", s_notice},
                 {"pak.import", "IMPORT PAK"},
                 {"pak.unplug", "UNPLUG"},
                 {"pak.question", s_question},
                 {"pak.overwrite", "OVERWRITE"},
                 {"pak.keep_both", "KEEP BOTH"},
                 {"pak.cancel", "CANCEL"}};
    (void)state;
    if (!key)
        return nullptr;
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; ++i)
        if (strcmp(key, lines[i].key) == 0)
            return lines[i].words;
    return Expansions_Words(key);
}

/**
 * Answers the level of a row. The page has no slider.
 * @param state Unused.
 * @param id Unused.
 * @return 0.
 */
static float content_level(void *state, int id)
{
    (void)state;
    (void)id;
    return 0.0f;
}

void UI_ScreensContent(void)
{
    static const UI_ScreenDef def = {
        .owner = CONTENT_SCREEN_OWNER,
        .backdrop = UI_BACKDROP_ROCK,
        .layer = UI_LAYER_MENU,
        .name = "Content options",
        .type = &UI_SCREEN_OPTIONS,
        .console_type = &UI_SCREEN_OPTIONS_STEEL,
        .build = Content_Build,
        .text = Content_Words,
        .level = content_level,
    };
    const int status = UI_ScreenRegister(&def);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "content screen %d refused with status %d\n", def.owner, status);
        abort();
    }
}

/**
 * Notes that the pak of the player shown changed, and has the settings saved.
 */
static void swapped(void)
{
    s_swapped |= 1u << (unsigned)s_player;
    s_notice = s_host.plugged && s_host.plugged() != MOTECH_OK ? "THE SETTINGS COULD NOT BE SAVED" : nullptr;
}

/**
 * Plugs a pak for the player shown.
 * @param path The path of the pak.
 * @return MOTECH_OK, or the refusal of the shelf, which the page then tells.
 */
static int plug(const char *path)
{
    const int status = IN_PakShelfPlug(s_player, path);
    if (status == MOTECH_OK)
        swapped();
    else
        s_notice = status == MOTECH_ERR_IO ? "THE OLD PAK COULD NOT BE SAVED" : "THAT PAK CANNOT BE USED";
    return status;
}

/**
 * Plugs the pak of the shelf after or before the one that is in. A file of the shelf that is no pak is passed over.
 * @param delta Plus or minus one.
 */
static void turn_pak(int delta)
{
    static IN_PakShelfFile files[IN_PAK_SHELF_FILES];
    const int count = IN_PakShelfList(files, IN_PAK_SHELF_FILES);
    if (count <= 0) {
        s_notice = "NO CONTROLLER PAKS FOUND";
        return;
    }
    int at = delta > 0 ? -1 : count; /* an unplugged player begins at the first one or at the last */
    for (int i = 0; i < count; ++i)
        if (strcmp(files[i].path, IN_PakShelfPath(s_player)) == 0)
            at = i;
    for (int tries = 0; tries < count; ++tries) {
        at = (at + delta + count) % count;
        const bool in = strcmp(files[at].path, IN_PakShelfPath(s_player)) == 0;
        if (in || plug(files[at].path) == MOTECH_OK)
            return;
    }
}

/** Takes the pak of the player shown out. */
static void unplug(void)
{
    if (IN_PakShelfUnplug(s_player) == MOTECH_OK)
        swapped();
    else
        s_notice = "THE PAK COULD NOT BE SAVED";
    s_focus = CONTENT_ROW_PAK;
}

/**
 * Reads a pak that was written over again for every player who has it.
 * @param path The path of the pak.
 */
static void reload(const char *path)
{
    for (int player = 0; player < IN_PAK_SLOTS; ++player) {
        if (strcmp(IN_PakShelfPath(player), path) != 0)
            continue;
        if (IN_PakReload(player) != MOTECH_OK)
            s_notice = "THAT PAK CANNOT BE USED";
        s_swapped |= 1u << (unsigned)player;
    }
}

/**
 * Copies the picked file onto the shelf and plugs the copy for the player shown.
 * @param overwrite True to write over the pak of the same name.
 */
static void copy_in(bool overwrite)
{
    char path[IN_PAK_SHELF_PATH] = "";
    s_focus = CONTENT_ROW_IMPORT;
    /* What a player still has in memory goes to its file before another pak takes the place. */
    if (overwrite && IN_PakFlush(1) != MOTECH_OK) {
        s_notice = "THE OLD PAK COULD NOT BE SAVED";
    } else if (s_host.copy(s_picked, overwrite, path, sizeof path) != MOTECH_OK) {
        s_notice = "THAT FILE IS NO CONTROLLER PAK";
    } else {
        if (overwrite)
            reload(path);
        (void)plug(path); /* a refusal is told on the page */
    }
    s_picked[0] = '\0';
}

/** Lets the player pick a pak file, and asks first when its name is taken. */
static void import(void)
{
    if (!s_host.pick)
        return;
    if (s_host.pick(s_picked, sizeof s_picked) != MOTECH_OK) {
        s_picked[0] = '\0';
        s_notice = "THAT FILE COULD NOT BE OPENED";
    } else if (s_picked[0] && !s_host.clashes(s_picked)) {
        copy_in(false);
    }
}

/** Forgets what the page showed and closes it. */
static int leave(void)
{
    s_tab = TAB_MODS;
    s_player = 0;
    s_notice = nullptr;
    s_picked[0] = '\0';
    return UI_ScreenClose(CONTENT_SCREEN_OWNER);
}

/**
 * Takes a press or a turn of a row of the Controller Pak tab.
 * @param action The action.
 * @param delta The way of a turn, plus one for a press.
 */
static void pak_act(const MwuiAction *action, int delta)
{
    const bool pressed = action->kind == MWUI_ACT_ACTIVATE;
    s_notice = nullptr;
    switch (action->id) {
    case CONTENT_ROW_PLAYER:
        s_player = (s_player + delta + IN_PAK_SLOTS) % IN_PAK_SLOTS;
        break;
    case CONTENT_ROW_PAK:
        turn_pak(delta);
        break;
    case CONTENT_ROW_IMPORT:
        if (pressed)
            import();
        break;
    case CONTENT_ROW_UNPLUG:
        if (pressed)
            unplug();
        break;
    default:
        break;
    }
}

/**
 * Answers the question of an imported pak.
 * @param id The row that was pressed.
 */
static void answer(int id)
{
    if (id == CONTENT_ROW_OVERWRITE || id == CONTENT_ROW_KEEP_BOTH) {
        copy_in(id == CONTENT_ROW_OVERWRITE);
    } else if (id == CONTENT_ROW_CANCEL) {
        s_picked[0] = '\0';
        s_focus = CONTENT_ROW_IMPORT;
    }
}

/**
 * Takes a press or a turn of a row of the tab that shows.
 * @param action The action.
 * @return True when a row took it, so the page is built again.
 */
static bool row_act(const MwuiAction *action)
{
    if (action->id == CONTENT_ROW_TAB) {
        s_tab = s_tab == TAB_PAK ? TAB_MODS : TAB_PAK;
        s_notice = nullptr;
        return true;
    }
    if (s_tab == TAB_MODS)
        return Expansions_Act(action);
    pak_act(action, action->kind == MWUI_ACT_ACTIVATE ? 1 : action->delta);
    return true;
}

/** Sounds the refusal of a change that failed, which the page tells in its notice. */
static void sound_refusal(void)
{
    if (s_notice)
        UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_REFUSE);
}

int Content_Action(const MwuiAction *action)
{
    if (!action)
        return MOTECH_ERR_INVALID;
    const bool pressed = action->kind == MWUI_ACT_ACTIVATE;
    const bool backs = action->kind == MWUI_ACT_BACK;
    if (!pressed && !backs && action->kind != MWUI_ACT_ADJUST)
        return MOTECH_OK;
    if (s_picked[0] != '\0') {
        answer(backs ? CONTENT_ROW_CANCEL : action->id);
        const int asked = UI_ScreenRefresh(CONTENT_SCREEN_OWNER);
        sound_refusal();
        return asked;
    }
    const bool leaves = pressed && action->id == CONTENT_ROW_BACK;
    if (backs || leaves)
        return leave();
    if (!row_act(action))
        return MOTECH_OK;
    const int shown = UI_ScreenRefresh(CONTENT_SCREEN_OWNER);
    sound_refusal();
    return shown;
}
