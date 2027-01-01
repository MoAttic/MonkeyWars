/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Content Options. See content_screen.h.
 */
#include "ui/screens/content_screen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input/in_pak.h"
#include "input/in_pak_shelf.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/mwui_menu.h"
#include "ui/mwui_theme.h"
#include "ui/name_edit.h"
#include "ui/name_entry.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/expansions_screen.h"
#include "ui/screens/pack_screen.h"
#include "ui/screens/pak_card.h"
#include "ui/screens/rom_text.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "ui/ui_text.h"

static_assert((int)EXPANSIONS_ROW_END <= (int)CONTENT_ROW_BACK && (int)CONTENT_ROW_END <= (int)EXPANSIONS_ROW_PACK,
              "the rows of the mods have ids of their own");

/** The tabs of the page. */
typedef enum ContentTab { TAB_MODS = 0, TAB_PAK, TAB_COUNT } ContentTab;

/** The rows a tab has room for under the selector, so the box is as tall on both until the list of the packs is longer, and
 * the most nodes of a page. */
enum { TAB_ROWS = 4, PAGE_NODES = 12 };
static_assert(EXPANSIONS_NODES + 4 <= PAGE_NODES, "the rows of the mods fit the page");

/** What the Controller Pak tab shows. Every view but the list stands until it is answered. */
typedef enum PakView {
    VIEW_LIST = 0, /* the pak, the import and the saved profiles */
    VIEW_TAKEN,    /* the question of an imported pak whose name is taken */
    VIEW_PROFILE,  /* what can be done with one profile */
    VIEW_RENAME,
    VIEW_DELETE    /* the question before a profile goes */
} PakView;

/** The letters of the name of a pak that show, and its room with the words of the question around it. */
enum { LINE_BYTES = PAK_SHOWN_TEXT + 16 };

/** The most profiles of one column. More of them take more columns, so the actions stay on the screen. */
enum { PROFILE_COLUMN_ROWS = 4 };

/** The player the keyboard types for and the bits of every controller. */
enum { TYPIST = 0, EVERY_SLOT = (1 << IN_PAK_SLOTS) - 1 };

static ContentPakHost s_host;
static ContentTab s_tab;
static PakView s_view;
static PakPlayers s_players; /* the profiles of the pak as the last build read them */
static int s_place;         /* the profile the views of one profile are about */
static unsigned s_swapped;  /* the players whose pak changed */
static unsigned s_edited;   /* the places whose profile was renamed or deleted */
static int s_focus;         /* the row the next build puts the cursor on, 0 for the one it is on */
static const char *s_notice; /* why the last change failed, or nullptr */
static char s_picked[CONTENT_PATH_BYTES]; /* the file the question is about, empty while there is none */
static char s_name[COM_PAKNAME_TEXT];     /* the new name as typed so far */
static int s_cursor;                      /* the letter of it being typed */
static char s_pak_line[LINE_BYTES], s_question[LINE_BYTES], s_letter_line[LINE_BYTES], s_letter[COM_UTF8_MOST + 1];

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

unsigned Content_TakeEdited(void)
{
    const unsigned edited = s_edited;
    s_edited = 0;
    return edited;
}

int Content_Typist(void)
{
    return s_view == VIEW_RENAME ? TYPIST : -1;
}

/** Writes the lines of the Controller Pak tab from the pak and the view as they are now. */
static void pak_lines(void)
{
    char name[PAK_SHOWN_TEXT];
    const char *path = IN_PakShelfPath(PAK_SHARED_SLOT);
    Pak_ShownName(path, name);
    Com_Text(s_pak_line, sizeof s_pak_line, "%s", path[0] ? name : "UNPLUGGED");
    if (s_view == VIEW_TAKEN) {
        Pak_ShownName(s_picked, name);
        Com_Text(s_question, sizeof s_question, "OVERWRITE %s?", name);
    } else {
        Com_Text(s_question, sizeof s_question, "DELETE %s?", s_players.name[s_place]);
    }
    const uint32_t letter = NameEdit_Letter(s_name, s_cursor);
    Com_Text(s_letter_line, sizeof s_letter_line, "LETTER %d:", s_cursor + 1);
    memset(s_letter, 0, sizeof s_letter);
    if (letter != 0)
        (void)Com_Utf8Put(letter, s_letter);
}

/**
 * Gives the words for the letter at the cursor of the new name.
 * @return The letter, or a word for a space and for the place after the last letter, which show nothing of their own.
 */
static const char *letter_words(void)
{
    if (s_letter[0] == '\0')
        return "END";
    return s_letter[0] == ' ' ? "SPACE" : s_letter;
}

/**
 * Gives the words over the saved profiles.
 * @return Them.
 */
static const char *profiles_words(void)
{
    if (s_players.condition == PAK_DAMAGED)
        return "DAMAGED CONTROLLER PAK";
    return s_players.count > 0 ? "SAVED PROFILES" : "NO SAVED PROFILES";
}

/**
 * Builds the list of the saved profiles.
 * @param out Receives the one node of the list, when there are any.
 * @param lines Receives how many rows it stands high.
 * @return How many nodes there are.
 */
static int profile_rows(MwuiNode *out, int *lines)
{
    static char keys[PAK_PLAYERS][COM_PAKNAME_TEXT + 1];
    static MwuiNode rows[PAK_PLAYERS];
    int count = 0;
    for (int place = 0; place < PAK_PLAYERS; ++place) {
        if (s_players.name[place][0] == '\0')
            continue;
        Com_Text(keys[place], sizeof keys[place], "%c%s", MWUI_LITERAL_PREFIX, s_players.name[place]);
        rows[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONTENT_ROW_PROFILE + place, .text_key = keys[place]};
    }
    *lines = 0;
    if (count == 0)
        return 0;
    const int columns = (count + PROFILE_COLUMN_ROWS - 1) / PROFILE_COLUMN_ROWS;
    *out = (MwuiNode){.kind = MWUI_VBOX, .children = rows, .child_count = count};
    if (columns > 1) {
        out->kind = MWUI_GRID;
        out->columns = columns;
    }
    *lines = (count + columns - 1) / columns;
    return 1;
}

/**
 * Builds the pak in force, IMPORT PAK and the saved profiles.
 * @param out Receives the nodes.
 * @param lines Receives how many rows they stand high.
 * @return How many nodes there are.
 */
static int list_rows(MwuiNode out[PAGE_NODES], int *lines)
{
    int count = 0, high = 0;
    if (s_notice)
        out[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "pak.notice"};
    out[count++] = (MwuiNode){.kind = MWUI_CHOICE, .id = CONTENT_ROW_PAK, .text_key = "pak.caption", .value_key = "pak.name"};
    out[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONTENT_ROW_IMPORT, .text_key = "pak.import", .disabled = !s_host.pick};
    out[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "pak.profiles"};
    *lines = count;
    count += profile_rows(out + count, &high);
    *lines += high;
    return count;
}

/**
 * Builds the rows of the name of a profile.
 * @param out Receives the rows.
 * @return How many there are.
 */
static int rename_rows(MwuiNode out[PAGE_NODES])
{
    int count = 0;
    out[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = s_notice ? "pak.notice" : "pak.profile"};
    out[count++] = (MwuiNode){.kind = MWUI_CHOICE, .id = CONTENT_ROW_NAME, .text_key = "pak.name_caption", .value_key = "pak.typed"};
    out[count++] = (MwuiNode){.kind = MWUI_CHOICE, .id = CONTENT_ROW_LETTER, .text_key = "pak.letter_caption", .value_key = "pak.letter"};
    out[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONTENT_ROW_ERASE, .text_key = "pak.erase"};
    out[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONTENT_ROW_SAVE, .text_key = "pak.save"};
    return count;
}

/**
 * Builds the rows of the Controller Pak tab in the view it is in.
 * @param out Receives the nodes.
 * @param lines Receives how many rows they stand high.
 * @return How many nodes there are.
 */
static int pak_rows(MwuiNode out[PAGE_NODES], int *lines)
{
    int count = 0;
    pak_lines();
    switch (s_view) {
    case VIEW_LIST:
        return list_rows(out, lines);
    case VIEW_TAKEN:
        out[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "pak.question"};
        out[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONTENT_ROW_OVERWRITE, .text_key = "pak.overwrite"};
        out[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONTENT_ROW_KEEP_BOTH, .text_key = "pak.keep_both"};
        break;
    case VIEW_PROFILE:
        out[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "pak.profile"};
        out[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONTENT_ROW_RENAME, .text_key = "pak.rename"};
        out[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONTENT_ROW_DELETE, .text_key = "pak.delete"};
        break;
    case VIEW_RENAME:
        count = rename_rows(out);
        break;
    case VIEW_DELETE:
        out[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "pak.question"};
        out[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONTENT_ROW_CONFIRM, .text_key = "pak.delete"};
        break;
    }
    *lines = count;
    return count;
}

/** Reads the profiles of the pak for a build. A view of a profile that is there no more gives way to the list. */
static void pak_read(void)
{
    Pak_PlayersList(PAK_SHARED_SLOT, &s_players);
    const bool of_profile = s_view == VIEW_PROFILE || s_view == VIEW_RENAME || s_view == VIEW_DELETE;
    if (of_profile && s_players.name[s_place][0] == '\0')
        s_view = VIEW_LIST;
}

/**
 * Tells whether a row is that of a saved profile of the list that shows.
 * @param id The row.
 * @return True for one.
 */
static bool is_profile(int id)
{
    const int place = id - CONTENT_ROW_PROFILE;
    const bool listed = s_tab == TAB_PAK && s_view == VIEW_LIST;
    const bool in_range = place >= 0 && place < PAK_PLAYERS;
    return listed && in_range && s_players.name[place][0] != '\0';
}

/**
 * Tells whether the cursor can stand on a row of a page, the packs and the profiles in their lists among them.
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
    return s_tab == TAB_MODS ? Expansions_Holds(id) : is_profile(id);
}

const MwuiNode *Content_Build(void *state, int *focus_id)
{
    static MwuiNode nodes[PAGE_NODES];
    static MwuiNode panel;
    (void)state;
    if (s_tab == TAB_PAK)
        pak_read();
    const bool holds = s_tab == TAB_PAK && s_view != VIEW_LIST;
    const bool cancels = holds && s_view != VIEW_PROFILE;
    const int way_out = cancels ? CONTENT_ROW_CANCEL : CONTENT_ROW_BACK;
    int count = 0;
    nodes[count++] = (MwuiNode){.kind = MWUI_TABS, .id = CONTENT_ROW_TAB, .text_key = "content.tab", .disabled = holds};
    nodes[count++] = (MwuiNode){.kind = MWUI_SPACER, .min_h = MWUI_SUBPAGE_HEAD_GAP};
    int lines = 0;
    if (s_tab == TAB_PAK) {
        count += pak_rows(nodes + count, &lines);
    } else {
        count += Expansions_Rows(nodes + count, &lines);
    }
    const MwuiSpacing *spacing = &mwui_theme_shared()->spacing;
    const float free = lines < TAB_ROWS ? (float)(TAB_ROWS - lines) * (spacing->compact_h + spacing->gap) : 0.0f;
    nodes[count++] = (MwuiNode){.kind = MWUI_SPACER, .min_h = MWUI_ACTIONS_GAP + free};
    if (cancels)
        nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONTENT_ROW_CANCEL, .text_key = "pak.cancel"};
    else
        nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONTENT_ROW_BACK, .text_key = "content.back"};
    panel = (MwuiNode){.kind = MWUI_PANEL, .min_w = MWUI_SUBPAGE_W, .compact = 1, .children = nodes, .child_count = count};
    if (has_row(nodes, count, s_focus))
        *focus_id = s_focus;
    else if (!has_row(nodes, count, *focus_id))
        *focus_id = holds ? way_out : CONTENT_ROW_TAB;
    s_focus = 0;
    return ConsoleFrame_Wrap(&panel);
}

const char *Content_Words(void *state, const char *key)
{
    /* The page is the port's own: the cartridge has no words for it but GO BACK. */
    const char *tab = s_tab == TAB_PAK ? "CONTROLLER PAK" : "CONTENT PACKS";
    const char *typed = s_name[0] ? s_name : "NO NAME";
    const struct {
        const char *key, *words;
    } lines[] = {{"content.tab", tab},
                 {"content.back", RomText(ROM_TEXT_GO_BACK)},
                 {"pak.caption", "PAK:"},
                 {"pak.name", s_pak_line},
                 {"pak.notice", s_notice},
                 {"pak.import", "IMPORT PAK"},
                 {"pak.profiles", profiles_words()},
                 {"pak.profile", s_players.name[s_place]},
                 {"pak.rename", "RENAME"},
                 {"pak.delete", "DELETE"},
                 {"pak.name_caption", "NAME:"},
                 {"pak.typed", typed},
                 {"pak.letter_caption", s_letter_line},
                 {"pak.letter", letter_words()},
                 {"pak.erase", "ERASE"},
                 {"pak.save", "SAVE"},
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

/** Notes that the pak of every player changed, and has the settings saved. */
static void swapped(void)
{
    s_swapped |= EVERY_SLOT;
    s_notice = s_host.plugged && s_host.plugged() != MOTECH_OK ? "THE SETTINGS COULD NOT BE SAVED" : nullptr;
}

/**
 * Plugs a pak for every player.
 * @param path The path of the pak.
 * @return MOTECH_OK, or the refusal of the shelf, which the page then tells.
 */
static int plug(const char *path)
{
    int status = MOTECH_OK, plugged = 0;
    for (int slot = 0; slot < IN_PAK_SLOTS && status == MOTECH_OK; ++slot) {
        status = IN_PakShelfPlug(slot, path);
        plugged += status == MOTECH_OK;
    }
    if (plugged > 0)
        swapped();
    if (status != MOTECH_OK)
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
    int at = delta > 0 ? -1 : count; /* with none in, a turn begins at the first one or at the last */
    for (int i = 0; i < count; ++i)
        if (strcmp(files[i].path, IN_PakShelfPath(PAK_SHARED_SLOT)) == 0)
            at = i;
    for (int tries = 0; tries < count; ++tries) {
        at = (at + delta + count) % count;
        const bool in = strcmp(files[at].path, IN_PakShelfPath(PAK_SHARED_SLOT)) == 0;
        if (in || plug(files[at].path) == MOTECH_OK)
            return;
    }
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
 * Copies the picked file onto the shelf and plugs the copy for every player.
 * @param overwrite True to write over the pak of the same name.
 */
static void copy_in(bool overwrite)
{
    char path[IN_PAK_SHELF_PATH] = "";
    s_view = VIEW_LIST;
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
    } else if (s_picked[0] && s_host.clashes(s_picked)) {
        s_view = VIEW_TAKEN;
    } else if (s_picked[0]) {
        copy_in(false);
    }
}

/** Forgets what the page showed and closes it. */
static int leave(void)
{
    s_tab = TAB_MODS;
    s_view = VIEW_LIST;
    s_notice = nullptr;
    s_picked[0] = '\0';
    return UI_ScreenClose(CONTENT_SCREEN_OWNER);
}

/**
 * Notes a change of the chosen profile and shows the list again.
 * @param status The status of the change. A refused write may still stand in memory, so the seated players look at the pak again.
 */
static void profile_changed(int status)
{
    s_edited |= 1u << (unsigned)s_place;
    s_view = VIEW_LIST;
    s_notice = status == MOTECH_OK ? nullptr : "THE PAK COULD NOT BE SAVED";
}

/** Opens the name of the chosen profile with the cursor after its last letter. */
static void rename_open(void)
{
    s_cursor = NameEdit_Begin(s_name, s_players.name[s_place]);
    s_view = VIEW_RENAME;
    s_focus = CONTENT_ROW_LETTER;
}

/** Writes the new name to the pak. A name with no letter is told and stays open. */
static void rename_save(void)
{
    MoTechUtf8 name = {};
    const size_t length = NameEdit_Trim(s_name);
    if (length == 0) {
        s_cursor = 0;
        s_notice = "A NAME NEEDS A LETTER";
        return;
    }
    int status = motech_utf8_view(s_name, length, &name);
    if (status == MOTECH_OK)
        status = Pak_PlayerRename(PAK_SHARED_SLOT, s_place, name);
    profile_changed(status);
    s_focus = CONTENT_ROW_PROFILE + s_place;
}

/** Takes the chosen profile off the pak. The cursor goes to the first one that is left. */
static void profile_delete(void)
{
    profile_changed(Pak_PlayerDelete(PAK_SHARED_SLOT, s_place));
    Pak_PlayersList(PAK_SHARED_SLOT, &s_players);
    s_focus = CONTENT_ROW_IMPORT;
    for (int place = PAK_PLAYERS - 1; place >= 0; --place)
        if (s_players.name[place][0] != '\0')
            s_focus = CONTENT_ROW_PROFILE + place;
}

/** Goes one step back from a view to the one it was opened from, with the cursor on the row that opened it. */
static void view_back(void)
{
    switch (s_view) {
    case VIEW_TAKEN:
        s_picked[0] = '\0';
        s_view = VIEW_LIST;
        s_focus = CONTENT_ROW_IMPORT;
        break;
    case VIEW_PROFILE:
        s_view = VIEW_LIST;
        s_focus = CONTENT_ROW_PROFILE + s_place;
        break;
    case VIEW_RENAME:
    case VIEW_DELETE:
        s_focus = s_view == VIEW_RENAME ? CONTENT_ROW_RENAME : CONTENT_ROW_DELETE;
        s_view = VIEW_PROFILE;
        break;
    case VIEW_LIST:
        break;
    }
}

/**
 * Takes a press or a turn of a row of the list.
 * @param action The action.
 * @param delta The way of a turn, plus one for a press.
 */
static void list_act(const MwuiAction *action, int delta)
{
    const bool pressed = action->kind == MWUI_ACT_ACTIVATE;
    if (action->id == CONTENT_ROW_PAK) {
        turn_pak(delta);
    } else if (pressed && action->id == CONTENT_ROW_IMPORT) {
        import();
    } else if (pressed && is_profile(action->id)) {
        s_place = action->id - CONTENT_ROW_PROFILE;
        s_view = VIEW_PROFILE;
        s_focus = CONTENT_ROW_RENAME;
    }
}

/**
 * Takes a press or a turn of a row of the open name.
 * @param action The action.
 * @param delta The way of a turn, plus one for a press.
 */
static void rename_act(const MwuiAction *action, int delta)
{
    const bool pressed = action->kind == MWUI_ACT_ACTIVATE;
    if (action->id == CONTENT_ROW_NAME)
        NameEdit_Walk(s_name, &s_cursor, delta);
    else if (action->id == CONTENT_ROW_LETTER)
        NameEdit_Turn(s_name, s_cursor, delta, UI_FontHas, UI_ScreenFont());
    else if (pressed && action->id == CONTENT_ROW_ERASE)
        NameEdit_Erase(s_name, &s_cursor);
    else if (pressed && action->id == CONTENT_ROW_SAVE)
        rename_save();
}

/**
 * Takes a press of a row of a question or of the actions of a profile.
 * @param id The row.
 */
static void answer(int id)
{
    const bool copies = id == CONTENT_ROW_OVERWRITE || id == CONTENT_ROW_KEEP_BOTH;
    if (s_view == VIEW_TAKEN && copies) {
        copy_in(id == CONTENT_ROW_OVERWRITE);
    } else if (s_view == VIEW_PROFILE && id == CONTENT_ROW_RENAME) {
        rename_open();
    } else if (s_view == VIEW_PROFILE && id == CONTENT_ROW_DELETE) {
        s_view = VIEW_DELETE;
        s_focus = CONTENT_ROW_CANCEL;
    } else if (s_view == VIEW_DELETE && id == CONTENT_ROW_CONFIRM) {
        profile_delete();
    }
}

/**
 * Takes a press or a turn of a row of the Controller Pak tab in the view it is in.
 * @param action The action.
 */
static void pak_act(const MwuiAction *action)
{
    const bool pressed = action->kind == MWUI_ACT_ACTIVATE;
    const int delta = pressed ? 1 : action->delta;
    const int back_row = s_view == VIEW_PROFILE ? CONTENT_ROW_BACK : CONTENT_ROW_CANCEL;
    const bool leaves = pressed && action->id == back_row;
    s_notice = nullptr;
    if (leaves || action->kind == MWUI_ACT_BACK)
        view_back();
    else if (s_view == VIEW_LIST)
        list_act(action, delta);
    else if (s_view == VIEW_RENAME)
        rename_act(action, delta);
    else if (pressed)
        answer(action->id);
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
    if (s_tab == TAB_MODS) {
        const bool rebuild = Expansions_Act(action);
        /* The showcase of a pack opened over the page, which comes back with the cursor on that pack. */
        if (UI_ScreenTop(UI_LAYER_MENU) == PACK_SCREEN_OWNER)
            s_focus = action->id;
        return rebuild;
    }
    pak_act(action);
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
    if (s_view != VIEW_LIST) {
        pak_act(action);
        const int held = UI_ScreenRefresh(CONTENT_SCREEN_OWNER);
        sound_refusal();
        return held;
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

/**
 * Applies one typed key to the open name.
 * @param key The key.
 */
static void key_apply(const NameKey *key)
{
    const int row = UI_SceneFocus(UI_LAYER_MENU);
    s_notice = nullptr;
    switch (key->kind) {
    case NAME_KEY_CHAR:
        NameEdit_Type(s_name, &s_cursor, (uint32_t)key->ch);
        break;
    case UI_NAME_KEY_BACKSPACE:
        NameEdit_Erase(s_name, &s_cursor);
        break;
    case NAME_KEY_CONFIRM:
        if (row == CONTENT_ROW_CANCEL)
            view_back();
        else if (row == CONTENT_ROW_ERASE)
            NameEdit_Erase(s_name, &s_cursor);
        else
            rename_save();
        break;
    case UI_NAME_KEY_CANCEL:
        view_back();
        break;
    default:
        break;
    }
}

int Content_Keys(void)
{
    NameKey key;
    bool changed = false;
    name_entry_set_active(Content_Typist() == TYPIST ? 1u << (unsigned)TYPIST : 0u);
    /* A key that ends the name leaves the rest to whatever follows. */
    while (Content_Typist() == TYPIST && name_entry_take(TYPIST, &key)) {
        key_apply(&key);
        changed = true;
    }
    if (!changed)
        return MOTECH_OK;
    const int shown = UI_ScreenRefresh(CONTENT_SCREEN_OWNER);
    sound_refusal();
    return shown;
}
