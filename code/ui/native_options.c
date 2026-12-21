/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native options pages. A page is
 * written here as a list of rows and is run by the game's own menu machinery: its nodes are a private copy of one
 * of the game's archive pages (the look: frame, fade, title flicker, focus bar, font), whose own option rows are
 * taken out and replaced by one copy of the archive's button row or list row per row of the list. The game's
 * widgets (button, list, fade, flicker) then wrap those nodes exactly as they wrap the archive's, so focus, sound,
 * transitions and drawing are the game's.
 *   layout   archive menu pages (measured from the archive) and menu widget machinery (events, widgets)
 *   mirror   Options_CreateOptionsPage, Frontend_HandleOptionsPageShortcut, Frontend_CloseOptionsPage,
 *            Frontend_UpdateOptionsPageExit: the game's page 4, whose handlers these follow step by step
 *   seam     menu.h: options_now / options_ask / options_answer (the host applies and stages),
 *            In_NativeSettingsStage / In_NativeSettingsDirty / In_NativeSettingsCommit / In_NativeSettingsDiscard (a
 *            page stages its changes, GO BACK shows an asterisk while they differ from the saved settings, and Go Back
 *            asks APPLY CHANGES? before YES saves them or NO puts the saved ones back)
 * Game symbols are plain externs; the link binds them. The game calls in through code/game/include/PORT/NATIVE_OPTIONS.H. */
#include "ui/menu.h"
#include "ui/options.h"
#include "ui/menu_pointer.h"
#include "ui/screens.h"
#include "ui/design.h"
#include "ui/hud.h"
#include "ui/mwui_screen_notice.h"
#include "ui/mwui_skin.h"
#include "ui/mwui_transition.h"
#include "render/native_ui_scene.h"
#include "sys/n64/native_controls.h"
#include "core/n64c_ranges.h"
#include "native_options_rows.h"
#include "sys/n64/mods.h"
#include "sys/n64/native_json.h"
#include <ctype.h>
#include "input/native_control_labels.h"
#include "input/native_assign.h"
#include "ui/steel_caps.h"
#include "input/native_look_host.h"
#include "../game/include/PORT/NATIVE_OPTIONS.H"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { OptNode node; u32 colors[4]; } OptGradient;
typedef struct { OptNode node; OptNodePtr links[4]; s32 linked_id; OptVoidPtr handler; } OptElement; /* a row: up, down, left, right */
typedef struct { OptElement element; OptVoidPtr owner; char entries[10][20]; s32 index, count; } OptList; /* MenuListWidget */
typedef struct { OptNode node; u32 words[5]; OptVoidPtr loaded; OptNodePtr focus; u32 tail; } OptRoot;
#if !defined(N64C_OPT_HOST_PTRS)
_Static_assert(offsetof(OptNode, id) == 0x0C, "node ID offset");
_Static_assert(offsetof(OptNode, flags) == 0x12, "node flags offset");
_Static_assert(offsetof(OptNode, y) == 0x16, "node Y offset");
_Static_assert(offsetof(OptNode, scale_x) == 0x20, "node horizontal scale offset");
_Static_assert(sizeof(OptNode) == 0x2C, "node size");
_Static_assert(sizeof(OptImage) == 0x30, "image node size");
_Static_assert(sizeof(OptGradient) == 0x3C, "gradient node size");
_Static_assert(sizeof(OptChoice) == 0x38, "choice node size");
_Static_assert(offsetof(OptText, align) == 0x32, "text alignment offset");
_Static_assert(offsetof(OptText, text) == 0x38, "text pointer offset");
_Static_assert(sizeof(OptText) == 0x3C, "text node size");
_Static_assert(offsetof(OptElement, links) == 0x2C, "row links offset");
_Static_assert(offsetof(OptElement, linked_id) == 0x3C, "row linked ID offset");
_Static_assert(sizeof(OptElement) == 0x44, "row node size");
_Static_assert(offsetof(OptList, entries) == 0x48, "list entries");
_Static_assert(offsetof(OptList, count) == 0x114, "list count");
_Static_assert(offsetof(OptRoot, focus) == 0x44, "root focus offset");
_Static_assert(sizeof(OptRoot) == 0x4C, "root node size");
#endif

extern void *Node_ReadArchiveEntryCopy(s32 index); /* NODE_ACQUIREARCHIVEENTRY.c: a private, rebased copy of an archive page */
extern void *Cache_AllocateMemory(s32 size);
extern void Cache_FreeMemory(void *allocation);
extern void *SmpFade_CreateFadeWidget(s32 frame, s32 item);
extern void *SmpFlicker_CreateFlickerWidget(s32 group, s32 alpha);
extern void SmpButton_WrapButtonWidget(s32 row);
extern void *Node_FindWidgetByResourceId(void *root, s32 id); /* the widget that wraps a row, after the create event */
extern void Widget_SetWidgetFlag08(void *node, int visible);
extern void Menu_SetFocusedElement(s32 id);
extern void *SmpButton_CreateListWidget(s32 row, s32 value);
extern void SmpButton_AppendListText(void *list, u8 *text); /* copies it: at most 10 entries of at most 19 letters */
extern void SmpButton_SelectListEntry(void *list, s32 index);
extern s32 SmpButton_GetListSelection(void *list);
extern s32 SmpButton_SelectNextListEntry(void *list, void *second, void *third, s32 active); /* the player's step: sound and observer */
extern void *SmpSlider_CreateSliderWidget(s32 row, s32 bar, s32 maximum);
extern void SmpSlider_SetSliderItem(void *slider, s32 value);
extern s32 SmpSlider_GetSliderItem(void *slider);
extern void SmpSlider_SetTransitionMode(void *fade, s32 mode);
extern s32 SmpSlider_GetTransitionMode(void *fade);
extern void MarkMenuEventHandled(void);
extern s16 Menu_GetFocusedElementId(void);
extern void SmXlate_SwitchScreen(s32 id);
extern void SmXlate_SwitchScreenLiteral(s32 id);
extern void Menu_ReturnToPreviousScreen(void);
extern s32 Menu_GetPreviousScreenOwner(s32 back); /* -1 the open screen, 0 the one under it, ...; -1 below the stack */
extern unsigned int Menu_GetScreenStackDepth(void);
extern void *Node_GetScreenData(s32 id);
extern s32 Node_MeasureTextPrefix(s32 font, u8 *text, s32 length);
extern char *Node_GetStringByIndex(s32 id); /* the running language's menu string */
extern void Random_SetMenuChoiceResult(s32 result);
extern s32 SoundElement_PlayFlatSound(s32 sound);

enum { EVENT_ACCEPT = 1, EVENT_BACK = 2, EVENT_UP = 5, EVENT_DOWN = 6, EVENT_LEFT = 7, EVENT_RIGHT = 8, EVENT_DESTROY = 0xE03, EVENT_CREATE = 0xE06, EVENT_FRAME = 0xE08 };
enum { FADE_OPENING = 1, FADE_CLOSING = 2, FADE_CLOSED = 4 };

/* The look: which archive page a page is made of and where that page keeps what a page needs. */
enum { OPT_ROWS = 20 }; /* the most rows a page lists, Go Back included (row ids OPT_ROW_ID to OPT_ROW_ID + 99) */
typedef struct OptLook {
    s32 archive_page;
    s16 panel, fade_item, flicker, flicker_alpha; /* the rows' parent; SmpFade_CreateFadeWidget(panel, fade_item); the title */
    s16 button, list, list_value, back;           /* the row templates and the original Back row */
    s16 slider, slider_bar;                      /* the archive brightness slider and its bar */
    s16 own_rows[OPT_ROWS];                       /* the archive page's own option rows, taken out; 0 ends */
} OptLook;
/* Archive page 4 supplies the frame and row templates in both contexts.
 * US, US-rev1, and EU share k_main_look (panel 77, list 81/82, slider 83/84).
 * DE omits Blood (89/90) and places the slider on 85/86 (k_main_look_de).
 * EU-X shifts panel to 79..81, back to 92, list to 83/84, slider to 90/91 (k_main_look_eux). */
static const OptLook k_main_look = {4, 77, 78, 79, 110, 87, 81, 82, 80, 83, 84, {87, 88, 89, 85, 81, 83, 0}};
static const OptLook k_main_look_de = {4, 77, 78, 79, 110, 87, 81, 82, 80, 85, 86, {87, 88, 85, 81, 83, 0}};
static const OptLook k_main_look_eux = {4, 79, 80, 81, 110, 82, 83, 84, 92, 90, 91, {82, 83, 85, 86, 88, 90, 93, 0}};

static OptNode *find(OptNode *node, int id);
static void archive_back_show(void *root, s32 screen, const char *text);
/* Archive page 4 measurements: slider frame width is 68 (bar inset 2 each side, 64 wide);
 * panel margin (4) and column gap (5) match page 4's label/value spacing (110 + 5 = 115). */
enum { OPT_LABEL_X = 4, OPT_VALUE_X = 115, OPT_MARGIN = 4,
       OPT_COLUMN_GAP = 5, OPT_SLIDER_WIDTH = 68,
       OPT_MENU_SURFACE_W = DESIGN_MENU_W, OPT_MENU_SURFACE_H = DESIGN_MENU_H /* the menu surface every page is laid out on */ };

/* Go Back (or B) on its way out of the Options session (options_leave_step): BACK_* how far it went, the window
 * thread's take count it waits past, and the end it posted (N64C_SETTINGS_*), 0 for none. */
typedef struct {
    int state;
    unsigned take;
    int ending;
    s32 screen; /* the screen on its way out: APPLY CHANGES? answers it even when the game made it again meanwhile */
} OptLeave;

typedef struct OptPage {
    s32 id; /* the screen id: above the archive's pages, and the root node's id (the game's event rows match on it) */
    const char *name;
    const OptLook *look;
    const OptRow *rows; /* Back last */
    int row_count;
    const struct OptPageHooks *hooks; /* what the page does beyond the shared rows, NULL for none */
} OptPage;


enum { OPT_PAGE_BINDINGS = NATIVE_EDIT_BINDINGS_PAGE, OPT_PAGE_BINDINGS_RESET = 20013,
       OPT_PAGE_APPLY_CHANGES = 20030 };
enum { BIND_CATEGORY, BIND_FIRST,
       BIND_VISIBLE = NATIVE_BINDING_PAGE_ROWS, BIND_RESET = BIND_FIRST + BIND_VISIBLE };
/* Trials, Arcade Mode, and Main Menu Options are sized like the main menu: its panel width, row width and row slot. */
enum { BIND_STATUS_ID = 3200, CONFIRM_YES = 986, CONFIRM_NO = 987, CONFIRM_ARCHIVE = 33 };
/* What a confirmation page answered: YES, NO, or B (the question is put away and nothing is chosen). */
enum { CONFIRM_ANSWER_BACK = -1, CONFIRM_ANSWER_NO = 0, CONFIRM_ANSWER_YES = 1 };
enum { BIND_SECOND_ID = 3140, BIND_PRIMARY_HEADING = 3210, BIND_SECONDARY_HEADING = 3211, BIND_CLEAR_MARK_ID = 3212 };
static const OptRow k_bindings_rows[] = {
    {.kind = ROW_BINDING_VALUE, .caption = ""},
    {.kind = ROW_BINDING_VALUE, .caption = ""},
    {.kind = ROW_BINDING_VALUE, .caption = ""},
    {.kind = ROW_BINDING_VALUE, .caption = ""},
    {.kind = ROW_BINDING_VALUE, .caption = ""},
    {.kind = ROW_BINDING_VALUE, .caption = ""},
    {.kind = ROW_BINDING_VALUE, .caption = ""},
    {.kind = ROW_BINDING_BUTTON, .caption = "RESET DEFAULTS"},
    {.kind = ROW_BACK},
};
enum { OPT_ROW_ID = 3000, OPT_VALUE_ID = 3100, OPT_SLIDER_FRAME_ID = 3300,
       OPT_SLIDER_BAR_ID = 3400, OPT_SLIDER_TEXT_ID = 3500 }; /* node ids of the rows and their value/slider nodes: above every archive id */
enum { GAME_PAGE_OPTIONS = 4, GAME_PAGE_PLAYER = 5, GAME_PAGE_RUMBLE_NOTICE = 25, GAME_PAGE_CHEATS = 28 };

#include "native_options_carts.h"

/* A node the cart's table names on a screen. The screen lacking it is a stop that names the cart and the node. */
static OptNode *cart_need(const char *what, const OptCart *cart, OptNode *from, int id)
{
    OptNode *node = find(from, id);
    if (!node) {
        fprintf(stderr, "boot-options: %s refused: cart %s has no node %d\n", what, cart->id, id);
        abort();
    }
    return node;
}

/* The port's ids for the selector it takes from the Player Options screen, which names its row and caption differently
 * on each cart (OptSelectorIds). They sit above every archive id, as the arrowheads' do. */
enum { SECTION_ROW = 3600, SECTION_LABEL = 3601 };

/* The child of a row at a place counted from 0, when it is an image. */
static OptNode *selector_child_image(OptNode *row, int place)
{
    OptNode *child = opt_child(row);
    for (; child && place > 0; --place) child = opt_next(child);
    return child && child->kind == KIND_IMAGE ? child : NULL;
}

/* Names the selector's two arrowheads with the port's ids, from the places the cart's table gives them. The archive
 * gives them no id. Returns 0, naming nothing, when the row has no image at either place. */
static int selector_tag_arrows(const OptSelectorIds *ids, OptNode *row)
{
    OptNode *left = selector_child_image(row, ids->arrow_left);
    OptNode *right = selector_child_image(row, ids->arrow_right);
    if (!left || !right || left == right) return 0;
    left->id = OPT_ARROW_LEFT_ID;
    right->id = OPT_ARROW_RIGHT_ID;
    return 1;
}

/* Takes the Player Options selector out of a copy of screen 5: its row and caption by the running cart's ids, which the
 * port renames to its own, and its arrowheads by their places in the row. A screen without them is a stop. */
static OptNode *selector_open(const char *what, OptRoot *archive, OptText **caption)
{
    const OptCart *cart = running_cart(what);
    OptNode *row = cart_need(what, cart, opt_child(&archive->node), cart->selector->row);
    OptNode *label = cart_need(what, cart, opt_child(row), cart->selector->label);
    if (row->kind != KIND_ELEMENT || label->kind != KIND_TEXT || !selector_tag_arrows(cart->selector, row)) {
        fprintf(stderr, "boot-options: %s refused: cart %s selector row %d lacks its caption or its arrow nodes %d and %d\n",
                what, cart->id, cart->selector->row, cart->selector->arrow_left, cart->selector->arrow_right);
        abort();
    }
    row->id = SECTION_ROW;
    label->id = SECTION_LABEL;
    if (caption) *caption = (OptText *)(void *)label;
    return row;
}

/* A page on a look of archive page 4 takes the look of the running cart. */
static const OptLook *resolve_look(const OptPage *page, const OptLook *base)
{
    return !base || base->archive_page != 4 ? base : running_cart(page->name)->page4;
}


#include "native_options_game.c"
#include "native_options_assign.c"
#include "native_options_configure.c"

static const OptRow k_root_rows[] = {
    {.kind = ROW_OPEN, .caption = "VIDEO OPTIONS", .opens = OPT_PAGE_VIDEO},
    {.kind = ROW_OPEN, .caption = "SOUND OPTIONS", .opens = OPT_PAGE_SOUND},
    {.kind = ROW_OPEN, .caption = "PLAYER OPTIONS", .opens = OPT_PAGE_CONTROL},
    {.kind = ROW_OPEN, .caption = "GAME OPTIONS", .opens = OPT_PAGE_GAME},
    {.kind = ROW_OPEN, .caption = "CHEATS", .opens = GAME_PAGE_CHEATS},
    {.kind = ROW_BACK},
};

enum { OPT_MAX_SECTIONS = 4 };
typedef struct OptSections OptSections;
typedef struct OptLive OptLive;
/* What a host page's row shows now when the page decides it as it runs: its words, the kind of row it is (0 for the row's
 * own kind) and the level of a bar from 0 to 1. A row it names with a NULL caption or value keeps the row's own. */
typedef struct HostRow {
    const char *caption, *value;
    int kind;
    float level;
} HostRow;
/* A page of tabs. The shared tab code asks the spec for what differs: which rows a tab shows, how many rows the
 * panel makes room for, how the rows are laid out and what a turn of the selector does. NULL is the shared default. */
typedef struct SectionSpec {
    int count;
    const char *names[OPT_MAX_SECTIONS];
    int status_id;                                  /* a line under Back that the page writes, 0 for none */
    int pinned_top;                                 /* a row that sits beside the selector at the top, 0 for none */
    int (*initial)(void);                           /* the tab shown first, NULL for the first */
    int (*tab_enabled)(int tab);                    /* NULL: every tab is selectable */
    int (*row_shown)(const OptSections *sections, int slot, int current); /* NULL: the tab the row belongs to */
    int (*max_rows)(const OptSections *sections);   /* NULL: the rows of the fullest tab */
    int (*can_turn)(void);                          /* NULL: always */
    void (*turned)(OptLive *live, int tab);         /* the selector moved to this tab */
    void (*layout)(OptSections *sections, OptNode *selector, OptNode **middle, size_t middle_count, OptNode *back);
    void (*selector_placed)(const struct OptPage *page, OptNode *panel, OptNode *selector, u8 **room);
} SectionSpec;

struct OptSections {
    const SectionSpec *spec;
    OptRoot *archive;
    OptNode *panel, *pattern;
    OptImage *stripes;
    OptText *caption;
    struct { s16 id; u8 section; } slots[OPT_ROWS + 3];
    int count, back_id, status_id, fade_id, current, slot_height, max_rows;
};

static void prepare_sections(OptSections *sections, const SectionSpec *spec, const OptPage *page, OptRoot *root,
                             OptNode *panel, OptNode *pattern, OptImage *stripes,
                             OptNode *const *layout, size_t count, u8 **room);
static void show_section(OptSections *sections, int current);

static int turn_section(OptLive *live, int event, int press);
static void host_disabled_sync(OptLive *live);
static void host_refresh(OptLive *live);
static int page_focused_id(const OptLive *live);
static void host_turn(const OptPage *page, OptLive *live, int step);
static int widest_label(const OptText *text, const char *const *labels);
static void list_moved(void *list, int index, void *context);

_Static_assert(sizeof k_video_rows / sizeof k_video_rows[0] <= OPT_ROWS, "video rows fit the page");
_Static_assert(sizeof k_game_locale_base_rows / sizeof k_game_locale_base_rows[0] <= OPT_ROWS, "game rows fit the page");
/* The archive nodes a page's rows are copied from, for the hooks that size and add nodes. */
typedef struct OptTemplates {
    OptNode *text, *slider_frame, *slider_bar;
} OptTemplates;
/* How a page takes its panel width. */
enum { PANEL_FROM_ROWS, PANEL_FROM_PAGE, PANEL_MAIN_MENU, PANEL_MAIN_MENU_UNLESS_OVERLAY };
/* What a page does beyond the shared rows, declared once here. The shared page code asks the page and never tests which
 * page it is. */
typedef struct OptPageHooks {
    void (*prepare)(void);                                      /* runs before the page's nodes are built: fills the lists a row shows */
    const SectionSpec *sections;                                /* the page is tabs: see SectionSpec */
    const char *const *notes;                                   /* a host page: lines of plain text before Go Back, ended by NULL */
    int (*host_row)(const OptPage *page, OptLive *live, int row, HostRow *out); /* a host row decided as the page runs: nonzero when it did */
    void (*host_slide)(OptLive *live, int row, int level);      /* a host bar of the page's own set to a level, 0 to 100, by the pointer */
    int (*host_view)(const OptPage *page, OptLive *live, MwuiNode *out, int n, int buffer); /* a host page that lays out its own rows: it fills out from n and answers the count */
    const char *(*host_word)(OptLive *live, const char *key);   /* the words of the keys that page's own rows use, NULL for none */
    int host_min_w;                                             /* a host page wider than the Main Menu's panel */
    const OptRow *(*rows_now)(void);                            /* the page has several row lists under one id: the one in use now */
    int overlay_child;                                          /* a screen that hosts overlays opens this page as one */
    int panel;                                                  /* PANEL_FROM_ROWS: the widest row, PANEL_FROM_PAGE: measure alone */
    int (*measure)(const OptText *caption, const OptText *value, const OptText *button); /* the width the page needs */
    int (*row_locked)(const OptRow *row);                       /* the row builds disabled and keeps its colour */
    size_t (*row_room)(const OptPage *page, int row, const OptTemplates *templates); /* bytes a row adds beyond its copy */
    size_t (*page_room)(const OptPage *page, const OptTemplates *templates);         /* bytes the page adds beyond its rows */
    void (*row_built)(const OptPage *page, OptLive *live, OptNode *node, int row, const OptTemplates *templates,
                      OptNode *panel, u8 **room);               /* a row's node is finished */
    void (*add_nodes)(const OptPage *page, OptLive *live, OptRoot *root, OptNode *panel, OptNode **layout,
                      size_t *slots, u8 **room);                /* nodes the page adds after its rows, before Back */
    OptNode *(*after_back)(OptNode *panel);                     /* the node laid out after Back, NULL for none */
    void (*build)(OptLive *live, OptRoot *root, OptNode *panel, OptNode *pattern, OptElement *const *rows); /* the page lays out and links its own rows */
    void (*create)(const OptPage *page, OptLive *live);         /* the create event: the widgets the page owns */
    int (*focus_locked)(void);                                  /* the pointer may not move the focus */
    int (*gate)(OptLive *live);                                 /* each frame first: zero holds the frame back */
    void (*frame)(OptLive *live);                               /* each frame while the page is open and not closing */
    int (*accept)(const OptPage *page, OptLive *live, int row); /* A on a row: nonzero when the page took it */
    int (*back)(OptLive *live);                                 /* B: nonzero when the page took it */
    void (*direction)(OptLive *live, s32 event, s32 press);     /* left, right, up and down */
    void (*destroy)(OptLive *live);                             /* the page's widgets go */
    int (*settling)(void);                                      /* nonzero while an edit the page asked is unanswered */
    int (*value_row)(int row);                                  /* the pointer steps this row's value */
    int (*edge_arrows)(int row);                                /* this row's arrowheads sit in the list's edge zones */
    /* The pointer over row (-1 for none) at across, a fraction of the row's width, before the menu moves the focus or
     * confirms: nonzero when the page took the pointer action itself. */
    int (*pointer_cell)(OptLive *live, int row, float across, int action);
    /* A bar the page owns beyond the ROW_SLIDER rows: x is the pointer in the row's own units. SLIDE_PROBE answers
     * whether the row shows a bar now, SLIDE_PRESS also takes the bar when x is on it, SLIDE_DRAG sets it clamped. */
    int (*slide)(OptLive *live, int row, float x, int mode);
    void (*confirmed)(void);                                   /* a confirmation page answered YES */
    void (*answered)(int answer);                               /* a confirmation page's answer: CONFIRM_ANSWER_* */
    const char *prompt;                                         /* a confirmation page's question */
    int pulses_controls;                                        /* leaving the page stops the controller pulse */
    int host;                                                   /* the page's rows only open a screen or go back: a host scene draws it */
} OptPageHooks;
static void bindings_frame(OptLive *live);
static void bindings_direction(OptLive *live, s32 event, s32 press);
static int bindings_hook_accept(const OptPage *page, OptLive *live, int row);
static int bindings_hook_back(OptLive *live);
static void bindings_hook_destroy(OptLive *live);
static int bindings_hook_value_row(int row);
static int bindings_hook_settling(void);
static int bindings_pointer_cell(OptLive *live, int row, float across, int action);
enum { SLIDE_DRAG, SLIDE_PRESS, SLIDE_PROBE }; /* OptPageHooks.slide modes */
static int configure_hook_slide(OptLive *live, int row, float x, int mode);
static void bindings_reset_confirmed(void);
static void assign_frame(OptLive *live);
static void assign_direction(OptLive *live, s32 event, s32 press);
static int assign_hook_accept(const OptPage *page, OptLive *live, int row);
static void assign_hook_destroy(OptLive *live);
static int assign_hook_value_row(int row);
static int assign_hook_settling(void);
static void configure_frame(OptLive *live);
static int bindings_host_view(const OptPage *page, OptLive *live, MwuiNode *out, int n, int buffer);
static const char *bindings_host_word(OptLive *live, const char *key);
static int configure_host_row(const OptPage *page, OptLive *live, int row, HostRow *out);
static void configure_host_slide(OptLive *live, int row, int level);
static void configure_direction(OptLive *live, s32 event, s32 press);
static int configure_hook_accept(const OptPage *page, OptLive *live, int row);
static void configure_hook_destroy(OptLive *live);
static int configure_hook_value_row(int row);
static int configure_hook_edge_arrows(int row);
static int configure_hook_settling(void);
static void assign_build(OptLive *live, OptRoot *root, OptNode *panel, OptNode *pattern, OptElement *const *rows);
static int configure_measure_panel_width(const OptText *sample_cap, const OptText *sample_val, const OptText *sample_btn);
static int game_hook_gate(OptLive *live);
static int game_hook_row_locked(const OptRow *row);
static int game_row_shown(const OptSections *sections, int slot, int current);
static const OptRow *game_rows_now(void);
static const OptRow *quickmatch_rows_now(void);
static void bindings_hook_create(const OptPage *page, OptLive *live);
static int bindings_hook_focus_locked(void);
static int bindings_measure(const OptText *caption, const OptText *value, const OptText *button);
static size_t bindings_page_room(const OptPage *page, const OptTemplates *templates);
static void bindings_add_nodes(const OptPage *page, OptLive *live, OptRoot *root, OptNode *panel, OptNode **layout,
                               size_t *slots, u8 **room);
static OptNode *bindings_after_back(OptNode *panel);
static int bindings_initial_player(void);
static int bindings_tab_enabled(int tab);
static int bindings_row_shown(const OptSections *sections, int slot, int current);
static int bindings_max_rows(const OptSections *sections);
static int bindings_can_turn_player(void);
static void bindings_player_changed(OptLive *live, int player);
static void bindings_selector_placed(const OptPage *page, OptNode *panel, OptNode *selector, u8 **room);
static void bindings_section_layout(OptSections *sections, OptNode *selector, OptNode **middle, size_t middle_count,
                                    OptNode *back);
static void assign_hook_create(const OptPage *page, OptLive *live);
static void assign_row_built(const OptPage *page, OptLive *live, OptNode *node, int row,
                             const OptTemplates *templates, OptNode *panel, u8 **room);
static void configure_hook_create(const OptPage *page, OptLive *live);
static size_t configure_row_room(const OptPage *page, int row, const OptTemplates *templates);
static void configure_row_built(const OptPage *page, OptLive *live, OptNode *node, int row,
                                const OptTemplates *templates, OptNode *panel, u8 **room);
static int configure_row_shown(const OptSections *sections, int slot, int current);
static int configure_max_rows(const OptSections *sections);
static void configure_player_changed(OptLive *live, int player);
static void configure_selector_placed(const OptPage *page, OptNode *panel, OptNode *selector, u8 **room);

static int video_row_shown(const OptSections *sections, int slot, int current)
{
    if (sections->slots[slot].section != current) return 0;
    if (sections->slots[slot].id == OPT_ROW_ID + OPT_VIDEO_DISPLAY_FIRST &&
        (options_video_features() & VIDEO_NO_DISPLAY_MODE))
        return 0;
    return 1;
}

static int player_settings_row_shown(const OptSections *sections, int slot, int current)
{
    (void)sections;
    (void)slot;
    (void)current;
    return 1;
}

static int player_settings_max_rows(const OptSections *sections)
{
    (void)sections;
    return OPT_PLAYER_SETTINGS_ROWS - 1;
}

static void player_settings_turned(OptLive *live, int player);

static const SectionSpec k_video_sections = {.count = 3, .names = {"DISPLAY", "GRAPHICS", "INTERFACE"},
    .row_shown = video_row_shown};
static const SectionSpec k_game_sections = {.count = 3, .names = {"MATCH", "GENERAL", "N64"},
    .row_shown = game_row_shown};
static const SectionSpec k_player_settings_sections = {.count = 4,
    .names = {"PLAYER 1", "PLAYER 2", "PLAYER 3", "PLAYER 4"},
    .initial = NativeControlOptions_SelectedPlayer,
    .row_shown = player_settings_row_shown, .max_rows = player_settings_max_rows,
    .turned = player_settings_turned};
static const SectionSpec k_configure_sections = {.count = 4, .names = {"PLAYER 1", "PLAYER 2", "PLAYER 3", "PLAYER 4"},
    .pinned_top = OPT_ROW_ID + CONFIGURE_DEVICE_ROW, .initial = NativeControlOptions_SelectedPlayer,
    .row_shown = configure_row_shown, .max_rows = configure_max_rows, .turned = configure_player_changed,
    .selector_placed = configure_selector_placed};
static const SectionSpec k_bindings_sections = {.count = 4, .names = {"PLAYER 1", "PLAYER 2", "PLAYER 3", "PLAYER 4"},
    .status_id = BIND_STATUS_ID, .initial = bindings_initial_player, .tab_enabled = bindings_tab_enabled,
    .row_shown = bindings_row_shown, .max_rows = bindings_max_rows, .can_turn = bindings_can_turn_player,
    .turned = bindings_player_changed, .layout = bindings_section_layout, .selector_placed = bindings_selector_placed};

static const OptPageHooks k_main_menu_hooks = {.panel = PANEL_MAIN_MENU, .host = 1};
static const OptPageHooks k_quickmatch_hooks = {.panel = PANEL_MAIN_MENU, .rows_now = quickmatch_rows_now, .host = 1};
static const char *const k_trial_input_lines[] = {"CONNECT A SECOND GAMEPAD", "OR BIND PLAYER 2 INPUT", NULL};
static const OptPageHooks k_trial_input_hooks = {.notes = k_trial_input_lines, .host = 1};
static const OptPageHooks k_root_hooks = {.overlay_child = 1, .panel = PANEL_MAIN_MENU_UNLESS_OVERLAY, .host = 1};
static void video_prepare(void);
static void video_frame(OptLive *live);
static void sound_frame(OptLive *live);
static const OptPageHooks k_video_hooks = {.overlay_child = 1, .sections = &k_video_sections,
    .prepare = video_prepare, .frame = video_frame, .host = 1};
static const OptPageHooks k_sound_hooks = {.overlay_child = 1, .host = 1};
static const OptPageHooks k_sound_output_hooks = {.prepare = options_sound_prepare, .frame = sound_frame, .host = 1};
static const OptPageHooks k_control_hooks = {.overlay_child = 1, .host = 1};
static const OptPageHooks k_player_settings_hooks = {.sections = &k_player_settings_sections, .host = 1};
static const OptPageHooks k_bindings_hooks = {.frame = bindings_frame, .accept = bindings_hook_accept,
    .back = bindings_hook_back, .direction = bindings_direction, .destroy = bindings_hook_destroy,
    .value_row = bindings_hook_value_row, .edge_arrows = bindings_hook_value_row, .pulses_controls = 1,
    .pointer_cell = bindings_pointer_cell, .host = 1, .host_view = bindings_host_view, .host_word = bindings_host_word,
    .host_min_w = 224,
    .sections = &k_bindings_sections,
    .panel = PANEL_FROM_PAGE, .measure = bindings_measure, .page_room = bindings_page_room,
    .add_nodes = bindings_add_nodes, .after_back = bindings_after_back, .create = bindings_hook_create,
    .focus_locked = bindings_hook_focus_locked, .settling = bindings_hook_settling};
static const OptPageHooks k_assign_hooks = {.frame = assign_frame, .accept = assign_hook_accept,
    .direction = assign_direction, .destroy = assign_hook_destroy, .value_row = assign_hook_value_row,
    .pulses_controls = 1, .build = assign_build, .row_built = assign_row_built, .create = assign_hook_create,
    .settling = assign_hook_settling, .host = 1};
static const OptPageHooks k_configure_hooks = {.frame = configure_frame, .accept = configure_hook_accept,
    .direction = configure_direction, .destroy = configure_hook_destroy, .value_row = configure_hook_value_row,
    .settling = configure_hook_settling,
    .edge_arrows = configure_hook_edge_arrows, .pulses_controls = 1, .sections = &k_configure_sections,
    .measure = configure_measure_panel_width, .row_room = configure_row_room, .row_built = configure_row_built,
    .create = configure_hook_create, .slide = configure_hook_slide, .host_row = configure_host_row,
    .host_slide = configure_host_slide, .host = 1};
static const OptPageHooks k_game_hooks = {.gate = game_hook_gate, .overlay_child = 1, .sections = &k_game_sections,
    .rows_now = game_rows_now, .row_locked = game_hook_row_locked, .host = 1};
static const OptPageHooks k_bindings_reset_hooks = {.confirmed = bindings_reset_confirmed, .prompt = "RESET BINDINGS?"};
static void apply_changes_answered(int answer);
static const OptPageHooks k_apply_changes_hooks = {.answered = apply_changes_answered, .prompt = "APPLY CHANGES?"};
static const OptPage k_pages[] = {
    {OPT_PAGE_MULTIPLAYER, "multiplayer", &k_main_look, k_multiplayer_rows, sizeof k_multiplayer_rows / sizeof k_multiplayer_rows[0], &k_main_menu_hooks},
    {OPT_PAGE_QUICKMATCH_PLAYERS, "quickmatch players", &k_main_look, k_quickmatch_2p_rows, sizeof k_quickmatch_2p_rows / sizeof k_quickmatch_2p_rows[0], &k_quickmatch_hooks},
    {OPT_PAGE_QUICKMATCH_PLAYERS, "quickmatch players", &k_main_look, k_quickmatch_3p_rows, sizeof k_quickmatch_3p_rows / sizeof k_quickmatch_3p_rows[0], &k_quickmatch_hooks},
    {OPT_PAGE_QUICKMATCH_PLAYERS, "quickmatch players", &k_main_look, k_quickmatch_4p_rows, sizeof k_quickmatch_4p_rows / sizeof k_quickmatch_4p_rows[0], &k_quickmatch_hooks},
    {OPT_PAGE_TRIALS, "trials", &k_main_look, k_trials_rows, sizeof k_trials_rows / sizeof k_trials_rows[0], &k_main_menu_hooks},
    {OPT_PAGE_TRIAL_INPUT, "trial input", &k_main_look, k_trial_input_rows, 1, &k_trial_input_hooks},
    {OPT_PAGE_ROOT, "options", &k_main_look, k_root_rows, sizeof k_root_rows / sizeof k_root_rows[0], &k_root_hooks},
    {OPT_PAGE_VIDEO, "video", &k_main_look, k_video_rows, sizeof k_video_rows / sizeof k_video_rows[0], &k_video_hooks},
    {OPT_PAGE_SOUND, "sound", &k_main_look, k_sound_rows, sizeof k_sound_rows / sizeof k_sound_rows[0], &k_sound_hooks},
    {OPT_PAGE_SOUND_OUTPUT, "audio output", &k_main_look, k_sound_output_rows, sizeof k_sound_output_rows / sizeof k_sound_output_rows[0], &k_sound_output_hooks},
    {OPT_PAGE_BINDINGS, "bindings", &k_main_look, k_bindings_rows, sizeof k_bindings_rows / sizeof k_bindings_rows[0], &k_bindings_hooks},
    {OPT_PAGE_CONTROL, "player", &k_main_look, k_control_rows, sizeof k_control_rows / sizeof k_control_rows[0], &k_control_hooks},
    {OPT_PAGE_CONTROL_ASSIGN, "assign", &k_main_look, k_assign_rows, ASSIGN_ROW_COUNT, &k_assign_hooks},
    {OPT_PAGE_PLAYER_SETTINGS, "player settings", &k_main_look, k_player_settings_rows, OPT_PLAYER_SETTINGS_ROWS, &k_player_settings_hooks},
    {OPT_PAGE_CONTROL_SETTINGS, "configure", &k_main_look, k_configure_rows, CONFIGURE_ROW_COUNT, &k_configure_hooks},
    {OPT_PAGE_GAME, "game", &k_main_look, k_game_rows, sizeof k_game_rows / sizeof k_game_rows[0], &k_game_hooks},
    {OPT_PAGE_GAME, "game", &k_main_look, k_game_cart_rows, sizeof k_game_cart_rows / sizeof k_game_cart_rows[0], &k_game_hooks},
    {OPT_PAGE_GAME, "game", &k_main_look, k_game_cart_base_rows, sizeof k_game_cart_base_rows / sizeof k_game_cart_base_rows[0], &k_game_hooks},
    {OPT_PAGE_GAME, "game", &k_main_look, k_game_locale_rows, sizeof k_game_locale_rows / sizeof k_game_locale_rows[0], &k_game_hooks},
    {OPT_PAGE_GAME, "game", &k_main_look, k_game_locale_base_rows, sizeof k_game_locale_base_rows / sizeof k_game_locale_base_rows[0], &k_game_hooks},
    {OPT_PAGE_BINDINGS_RESET, "bindings reset", NULL, NULL, 0, &k_bindings_reset_hooks},
    {OPT_PAGE_APPLY_CHANGES, "apply changes", NULL, NULL, 0, &k_apply_changes_hooks},
};
enum { OPT_PAGES = sizeof k_pages / sizeof k_pages[0] };

/* A game screen whose switches open a page of ours instead. */
static const struct { s32 game_page, page; } k_gateways[] = {{GAME_PAGE_OPTIONS, OPT_PAGE_ROOT}};

/* What a list widget's observer is given back: the page and its live nodes, and the row the widget belongs to. */
typedef struct {
    const OptPage *page;
    OptLive *live;
    int row;
} OptWatch;

struct OptLive {
    OptSections sections;
    int uses;      /* acquires not yet released; the nodes exist while it is above 0 */
    OptRoot *root; /* the copy of the archive page */
    void *rows;    /* the block the copied rows are in */
    const OptLook *look;
    bool compact;
    bool covers_preview; /* this page holds the options screen's 3D map preview hidden (Cinema_SuspendViewport) while it is up */
    OptImage stripes[OPT_EXTRA_STRIPES];
    OptNode *hidden_parent;
    OptLive *hidden_owner; /* the page whose panel hidden_parent is: its release lets go of the panel, so nothing writes to it later */
    OptLive *parent_live;
    int confirm_answer; /* a confirmation closing: the answer it gives once its fade has closed (CONFIRM_ANSWER_*) */
    int closing;  /* close requested on a page */
    int unseen;   /* made again under APPLY CHANGES? NO: it stays hidden and leaves with no fade of its own */
    void *fade;    /* set from create to destroy */
    bool host;     /* a host page: its rows are a scene the host draws and there are no nodes of its own (native_options_host.c) */
    MwuiTransition view; /* a host page's panel, opening and closing on the cartridge's fade curve */
    int host_focus;      /* where the focus stood when the page's scene went down under another page or a question */
    bool host_down;      /* its scene is down under another page or a question and comes back when that goes */
    struct {             /* a host page's scene, its own so a page over it never writes the page below */
        MwuiNode rows[OPT_ROWS];
        MwuiNode root;
        char key[OPT_ROWS][12];
        char vkey[OPT_ROWS][12];
        char nkey[4][8];
        const OptPage *page;
        /* What the engine draws: the rows of the tab shown, in two buffers so a turn of the tabs never writes the tree a
         * frame in flight is reading. */
        MwuiNode vrows[2][OPT_ROWS + 5];
        MwuiNode vroot[2];
        int vactive;
        bool vbuilt;
        MwuiNode bcell[2][BIND_VISIBLE + 1][3]; /* a page that lays out its own rows: the cells of each row, per buffer */
        MwuiNode brow[2][BIND_VISIBLE + 1];     /* and the row boxes that hold them */
        char bkey[BIND_VISIBLE][3][8];
    } hs;
    OptList host_list[OPT_ROWS]; /* a host page's lists: the page writes their entries as it does a guest list's */
    int host_level[OPT_ROWS];    /* a host page's sliders */
    OptList *lists[OPT_ROWS];
    int shown[OPT_ROWS]; /* the widget index each list last showed */
    int long_value[OPT_ROWS]; /* current setting index at the center of a long list */
    int asked;           /* the list whose request the host has not answered yet, -1 for none */
    OptWatch watch[OPT_ROWS];
    unsigned waiting;    /* the lists the player moved while a request was unanswered: each is asked in turn */
    unsigned disabled_rows, video_features;
    int value_x; /* where this page's default value column starts */
    int row_value_x[OPT_ROWS]; /* per row centered value column x */
    int row_value_w[OPT_ROWS]; /* per row centered value column width */
    int track_x[OPT_ROWS], track_w[OPT_ROWS]; /* a ROW_SLIDER's bar track in its row's units: where 0 and 100 percent are */
    u32 shown_width, shown_height;
    void *sliders[OPT_ROWS];    /* the widget of each slider row, NULL for any other row */
    int slider_level[OPT_ROWS]; /* the level each bar last showed */
    char slider_text[OPT_ROWS][16];
    s32 leaves_to;       /* the screen the closing fade ends in, -1 for the one before */
    OptLeave leave;      /* Go Back (or B) on its way out of the Options session */
    int back_dirty;      /* what GO BACK shows: 1 with its asterisk, 0 without, -1 not shown yet */
    void (*launch)(void); /* run when the closing fade ends, instead of leaving to a screen */
};
static OptLive s_live[OPT_PAGES];

static const OptPage *page_of(s32 id)
{
    const OptRow *wanted_rows = NULL;
    int i, first = -1;
    for (i = 0; i < OPT_PAGES && first < 0; i++)
        if (k_pages[i].id == id) first = i;
    if (first < 0) return NULL;
    /* A page with several row lists under its id keeps the list it opened with, then takes the one in use now. */
    if (k_pages[first].hooks && k_pages[first].hooks->rows_now) {
        for (i = 0; i < OPT_PAGES; i++)
            if (k_pages[i].id == id && s_live[i].uses > 0)
                return &k_pages[i];
        wanted_rows = k_pages[first].hooks->rows_now();
    }
    for (i = 0; i < OPT_PAGES; i++)
        if (k_pages[i].id == id && (!wanted_rows || k_pages[i].rows == wanted_rows))
            return &k_pages[i];
    return NULL;
}

/* A state that must not happen, said once and stopped on (the game's widgets have no stderr of their own). */
void NativeOptions_Stop(const char *what)
{
    fprintf(stderr, "boot-options: stopped: %s\n", what);
    abort();
}

static const OptRow *quickmatch_rows_now(void)
{
    const int players = quickmatch_assigned_players();
    return players >= 4 ? k_quickmatch_4p_rows : players == 3 ? k_quickmatch_3p_rows : k_quickmatch_2p_rows;
}

static const OptRow *game_rows_now(void)
{
    const int choice = base_version_count() > 1;
    return language_count() > 0 ? (choice ? k_game_locale_base_rows : k_game_locale_rows) :
        mwui_censored_models_capability() != CENSORED_HIDDEN ?
            (choice ? k_game_cart_base_rows : k_game_cart_rows) : k_game_rows;
}

static const SectionSpec *page_sections(const OptPage *page)
{
    return page && page->hooks ? page->hooks->sections : NULL;
}

/* Trials, Arcade Mode and Main Menu Options are sized like the main menu; Options is not when it is an overlay. */
static int page_menu_sized(const OptPage *page, int compact)
{
    const OptPageHooks *hooks = page->hooks;
    return hooks && (hooks->panel == PANEL_MAIN_MENU || (hooks->panel == PANEL_MAIN_MENU_UNLESS_OVERLAY && !compact));
}

/* The page this one opens as an overlay over a screen that hosts them: the pause tabs and the compact options screen.
 * Control Options is reached from the pause menu through the game's choice 12. */
static bool opens_as_overlay(const OptPage *page, s32 parent)
{
    const MwuiScreen *host = screen_find(parent);
    return host && (host->needs & NEEDS_OVERLAY_CHILDREN) && page->hooks && page->hooks->overlay_child;
}

/* A page that cannot be built is a defect of this file or a different archive: stop with its name. */
static void refuse(const OptPage *page, const char *what, int value)
{
    fprintf(stderr, "boot-options: page %s refused: %s %d\n", page->name, what, value);
    abort();
}

static OptNode *find(OptNode *node, int id)
{
    for (; node; node = opt_next(node)) {
        OptNode *hit;
        if (node->id == id) return node;
        if ((hit = find(opt_child(node), id)) != NULL) return hit;
    }
    return NULL;
}

/* Every node with the id under node, in tree order, at most cap of them; returns how many it found. The archive repeats
 * some rows, such as the four copies of Back rows 679 and 682 on Screen 19 of the us carts. */
static size_t find_all(OptNode *node, int id, OptNode **out, size_t cap, size_t count)
{
    for (; node; node = opt_next(node)) {
        if (node->id == id) {
            if (count < cap) out[count] = node;
            ++count;
            if (node->kind == KIND_BUTTON) continue; /* its child is the same row, wrapped */
        }
        count = find_all(opt_child(node), id, out, cap, count);
    }
    return count;
}

static OptNode *need(const OptPage *page, OptRoot *root, int id, int kind)
{
    OptNode *node = find(opt_child(&root->node), id);
    if (!node || node->kind != kind) refuse(page, "the archive page has no such node", id);
    return node;
}

static size_t node_size(const OptPage *page, const OptNode *node)
{
    switch (node->kind) {
    case KIND_GROUP: return sizeof(OptNode);
    case KIND_IMAGE: return sizeof(OptImage);
    case KIND_TEXT: return sizeof(OptText);
    case KIND_GRADIENT: return sizeof(OptGradient);
    case KIND_CHOICE: return sizeof(OptChoice);
    case KIND_ELEMENT: return sizeof(OptElement);
    }
    refuse(page, "a row holds a node of unknown kind", node->kind);
    return 0;
}

static size_t tree_size(const OptPage *page, const OptNode *node)
{
    size_t size = node_size(page, node);
    const OptNode *child;
    for (child = opt_child(node); child; child = opt_next(child)) size += tree_size(page, child);
    return size;
}

/* Copies node and everything under it into *room, which it advances; the copy has no parent and no next. */
static OptNode *copy_tree(const OptPage *page, const OptNode *from, OptNode *parent, u8 **room)
{
    size_t size = node_size(page, from);
    OptNode *node = (OptNode *)(void *)*room;
    OptNodePtr *tail = &node->child;
    const OptNode *child;
    memcpy(node, from, size);
    *room += size;
    opt_set_parent(node, parent);
    opt_set_next(node, NULL);
    opt_set_child(node, NULL);
    for (child = opt_child(from); child; child = opt_next(child)) {
        OptNode *copied = copy_tree(page, child, node, room);
        *tail = opt_node_set(copied);
        tail = &copied->next;
    }
    return node;
}

static void take_out(OptNode *node)
{
    OptNodePtr *at = &opt_parent(node)->child;
    while (opt_node_get(*at) != node) at = &opt_node_get(*at)->next;
    *at = node->next;
    opt_set_next(node, NULL);
    opt_set_parent(node, NULL);
}

static void put_last(OptNode *parent, OptNode *node)
{
    OptNodePtr *at = &parent->child;
    while (opt_node_get(*at)) at = &opt_node_get(*at)->next;
    *at = opt_node_set(node);
    opt_set_parent(node, parent);
}

static OptText *caption_of(OptNode *row)
{
    OptNode *child;
    for (child = opt_child(row); child; child = opt_next(child))
        if (child->kind == KIND_TEXT && child->id == -1) return (OptText *)(void *)child;
    return NULL;
}

/* The caption of a gateway button row, before or after the game wraps it (KIND_BUTTON). The row lacking one is a stop
 * that names the row: the screen is not the one the cart's table describes. */
static OptText *button_caption(const char *what, OptNode *row)
{
    OptText *caption = caption_of(row->kind == KIND_BUTTON ? opt_child(row) : row);
    if (!caption) {
        fprintf(stderr, "boot-options: %s refused: row %d has no caption\n", what, row->id);
        abort();
    }
    return caption;
}

static OptNode *opt_choice_look(const OptChoice *choice, int index)
{
    return opt_choice_look_get(choice, index);
}

static s16 max_child_right(const OptNode *node)
{
    s16 right = 0;
    for (const OptNode *child = opt_child(node); child; child = opt_next(child)) {
        const s16 end = (s16)(child->x + child->w);
        if (end > right) right = end;
    }
    return right;
}

static void scale_look_children(OptNode *node, s16 old_w, s16 new_w)
{
    if (!node || old_w <= 0 || new_w <= 0 || old_w == new_w) return;
    for (OptNode *child = opt_child(node); child; child = opt_next(child)) {
        const s16 prev_w = child->w;
        const s32 x0 = ((s32)child->x * (s32)new_w) / (s32)old_w;
        const s32 x1 = ((s32)(child->x + child->w) * (s32)new_w) / (s32)old_w;
        child->x = (s16)x0;
        child->w = (s16)(x1 - x0);
        child->offset_x = 0;
        child->scale_x = 1.0f;
        if (opt_child(child) && prev_w > 0 && child->w > 0)
            scale_look_children(child, prev_w, child->w);
    }
}

static void fit_choice_bar(OptChoice *choice, s16 new_w)
{
    if (!choice || new_w <= 0) return;
    choice->node.x = 0;
    choice->node.offset_x = 0;
    choice->node.w = new_w;
    choice->node.scale_x = 1.0f;
    for (int k = 0; k < 3; ++k) {
        OptNode *look = opt_choice_look(choice, k);
        if (!look) continue;
        const s16 look_old_w = look->w > 0 ? look->w : max_child_right(look);
        if (look_old_w > 0 && look_old_w != new_w) {
            scale_look_children(look, look_old_w, new_w);
            look->w = new_w;
        } else if (look->w <= 0) {
            look->w = new_w;
        }
        look->offset_x = 0;
        look->scale_x = 1.0f;
    }
}

static void fit_row_choice_bars(OptNode *row, s16 new_w)
{
    if (!row || new_w <= 0) return;
    for (OptNode *child = opt_child(row); child; child = opt_next(child))
        if (child->kind == KIND_CHOICE)
            fit_choice_bar((OptChoice *)(void *)child, new_w);
}

static void widen_node_tree(OptNode *node, s16 old_w, s16 new_w)
{
    if (!node || old_w == new_w) return;
    if (node->kind == KIND_CHOICE) {
        fit_choice_bar((OptChoice *)(void *)node, new_w);
        return;
    }
    if (node->w == old_w) node->w = new_w;
    for (OptNode *child = opt_child(node); child; child = opt_next(child))
        widen_node_tree(child, old_w, new_w);
}

static void set_button_caption(OptText *caption, const char *text, s16 width)
{
    opt_set_text(caption, text);
    caption->node.offset_x = 0;
    caption->node.x = 0;
    caption->node.w = width;
    caption->node.scale_x = 1.0f;
    caption->align = (u8)((caption->align & ~ALIGN_MASK) | ALIGN_CENTRE);
}

#define ASSIGN_RUNTIME 1
#include "native_options_assign.c"
#define CONFIGURE_RUNTIME 1
#include "native_options_configure.c"

/* Transplant the whole Player Options selector. Its focus art can reference other
 * nodes in the rebased archive, so retain that private copy until page release. */
static void prepare_sections(OptSections *sections, const SectionSpec *spec, const OptPage *page, OptRoot *root,
                             OptNode *panel, OptNode *pattern, OptImage *stripes,
                             OptNode *const *layout, size_t count, u8 **room)
{
    int per_section[OPT_MAX_SECTIONS] = {0};
    sections->spec = spec;
    sections->archive = Node_ReadArchiveEntryCopy(GAME_PAGE_PLAYER);
    OptNode *selector = selector_open(page->name, sections->archive, &sections->caption);
    take_out(selector);
    OptNodePtr *position = &panel->child;
    while (opt_node_get(*position) != layout[0]) position = &opt_node_get(*position)->next;
    opt_set_parent(selector, panel);
    selector->next = *position;
    *position = opt_node_set(selector);
    if (selector->w != panel->w) widen_node_tree(selector, selector->w, panel->w);
    options_center_selector(panel, selector, sections->caption);
    if (spec->selector_placed) spec->selector_placed(page, panel, selector, room);
    OptElement *row = (OptElement *)selector;
    memset(row->links, 0, sizeof row->links);
    row->linked_id = 0;
    root->focus = opt_node_set(selector);

    sections->panel = panel;
    sections->pattern = pattern;
    sections->stripes = stripes;
    sections->back_id = s_live[page - k_pages].look ? s_live[page - k_pages].look->back : page->look->back;
    sections->fade_id = s_live[page - k_pages].look ? s_live[page - k_pages].look->fade_item : page->look->fade_item;
    sections->status_id = spec->status_id;
    sections->count = 0;
    sections->slot_height = OPT_ROW_SLOT;
    sections->max_rows = 0;
    for (size_t i = 0; i < count; ++i)
        if (layout[i]->h > sections->slot_height) sections->slot_height = layout[i]->h;
    for (size_t i = 0; i < count; ++i) {
        if (layout[i]->id == sections->back_id || (sections->status_id && layout[i]->id == sections->status_id))
            continue;
        u8 s = 0;
        if (layout[i]->id >= OPT_ROW_ID && layout[i]->id < OPT_ROW_ID + page->row_count - 1)
            s = page->rows[layout[i]->id - OPT_ROW_ID].section;
        sections->slots[sections->count].id = layout[i]->id;
        sections->slots[sections->count].section = s;
        ++sections->count;
        if (s < OPT_MAX_SECTIONS && ++per_section[s] > sections->max_rows)
            sections->max_rows = per_section[s];
    }
    if (spec->max_rows) sections->max_rows = spec->max_rows(sections);
}

static int section_enabled_count(const SectionSpec *spec)
{
    if (!spec || !spec->tab_enabled) return spec ? spec->count : 0;
    int enabled = 0;
    for (int t = 0; t < spec->count; ++t)
        if (spec->tab_enabled(t)) ++enabled;
    return enabled;
}

static int section_first_enabled(const SectionSpec *spec, int preferred)
{
    if (!spec || spec->count <= 0) return 0;
    if (preferred < 0 || preferred >= spec->count) preferred = 0;
    if (!spec->tab_enabled || spec->tab_enabled(preferred)) return preferred;
    for (int t = 0; t < spec->count; ++t)
        if (spec->tab_enabled(t)) return t;
    return 0;
}

/* Rebuild navigation on the outer, wrapped widgets. Their values and any host
 * request in flight survive the turn. Pin the selector at the top, pin Go Back
 * at the bottom, and vertically center the tab's option rows between them. */
static void show_section(OptSections *sections, int current)
{
    OptNode *middle[OPT_ROWS + 2], *focusable[OPT_ROWS + 2];
    OptNode *children = opt_child(sections->panel);
    OptNode *selector = find(children, SECTION_ROW);
    OptNode *back = find(children, sections->back_id);
    size_t mid_count = 0, links = 1;
    focusable[0] = selector;
    current = section_first_enabled(sections->spec, current);
    sections->current = current;
    opt_set_text(sections->caption, sections->spec->names[current]);
    options_center_selector(sections->panel, selector, sections->caption);
    if (sections->spec->tab_enabled)
        options_set_selector_arrows(selector, section_enabled_count(sections->spec) > 1);
    OptNode *second_top = NULL;
    for (int i = 0; i < sections->count; ++i) {
        OptNode *node = find(children, sections->slots[i].id);
        const int show = sections->spec->row_shown ? sections->spec->row_shown(sections, i, current)
                                                   : sections->slots[i].section == current;
        if (show) {
            node->flags |= NODE_VISIBLE;
            if (sections->spec->pinned_top && sections->slots[i].id == sections->spec->pinned_top)
                second_top = node;
            else
                middle[mid_count++] = node;
            if (node->kind != KIND_TEXT) focusable[links++] = node;
        } else {
            node->flags &= (u16)~NODE_VISIBLE;
        }
    }
    focusable[links++] = back;
    if (sections->spec->layout) {
        sections->spec->layout(sections, selector, middle, mid_count, back);
    } else if (second_top) {
        OptNode *tops[2] = {selector, second_top};
        options_layout_pinned_top_bg(sections->panel, sections->pattern, sections->stripes,
                                     tops, 2, middle, mid_count, back, sections->slot_height,
                                     (size_t)sections->max_rows, sections->fade_id);
    } else {
        options_layout_pinned_bg(sections->panel, sections->pattern, sections->stripes,
                                 selector, middle, mid_count, back, sections->slot_height,
                                 (size_t)sections->max_rows, sections->fade_id);
    }
    link_vertical(focusable, links);
}

static int turn_section(OptLive *live, int event, int press)
{
    OptSections *sections = &live->sections;
    if (!sections->spec || (event != EVENT_LEFT && event != EVENT_RIGHT) ||
        page_focused_id(live) != SECTION_ROW) return 0;
    MarkMenuEventHandled();
    if (press == 1 && !live->closing) {
        if (sections->spec->can_turn && !sections->spec->can_turn()) return 1;
        if (live->host) { /* a host page's tabs are its scene's: the page's rows take the next tab's */
            host_turn(live->hs.page, live, event == EVENT_RIGHT ? 1 : -1);
            return 1;
        }
        const int step = event == EVENT_RIGHT ? 1 : -1;
        const int count = sections->spec->count;
        int next = sections->current;
        for (int n = 1; n < count; ++n) {
            const int cand = (sections->current + step * n + count * count) % count;
            if (!sections->spec->tab_enabled || sections->spec->tab_enabled(cand)) {
                next = cand;
                break;
            }
        }
        if (next == sections->current) return 1;
        show_section(sections, next);
        if (sections->spec->turned) sections->spec->turned(live, next);
        SoundElement_PlayFlatSound(3713);
    }
    return 1;
}

/* Every Back button of one archive screen takes the port's wording. The running cart's table names them by id, so
 * no caption text or language is read. A named Back row the screen lacks, or that has no caption, is a stop. */
void NativeOptions_ApplyArchiveBackCaptions(void *root, s32 screen)
{
    archive_back_show(root, screen, options_back_caption);
}

/* Every Back button of one archive screen shows text (GO BACK, or GO BACK* while the settings differ from the saved
 * ones), both before and after SmpButton_WrapButtonWidget wraps the row in KIND_BUTTON. A caption wider than its
 * button is scaled about its centre, and the cartridge's hitbox and clip stay. */
static void archive_back_show(void *root, s32 screen, const char *text)
{
    const OptCart *cart = running_cart("archive back captions");
    const int dirty = !strcmp(text, options_back_dirty_caption);
    for (size_t row = 0; row < cart->back_count; ++row) {
        if (cart->backs[row].screen != screen) continue;
        OptNode *copies[8];
        const size_t count = find_all((OptNode *)root, cart->backs[row].row, copies, 8, 0);
        if (count == 0 || count > 8) {
            fprintf(stderr, "boot-options: screen %d refused: Back row %d of cart %s appears %zu times\n", screen,
                    cart->backs[row].row, cart->id, count);
            abort();
        }
        for (size_t copy = 0; copy < count; ++copy) {
            OptNode *node = copies[copy];
            if (node->kind == KIND_BUTTON) node = opt_child(node);
            OptText *caption = node ? caption_of(node) : NULL;
            if (!caption) {
                fprintf(stderr, "boot-options: screen %d refused: Back row %d of cart %s has no caption\n", screen,
                        cart->backs[row].row, cart->id);
                abort();
            }
            options_show_back_caption(caption, node->w, dirty);
        }
    }
}

/* Screen 6 (the cartridge's own Sound Options) opens over a pause gateway (Screen 22 or 11) as an overlay, matching
 * Video, Control, and Game Options so the parent gateway stays alive across the submenu visit and restores its exited
 * row focus. From any other parent (such as Main Menu Options), Screen 6 keeps its stock full-screen behavior. */
void NativeOptions_ConfigureAcquiredScreen(int screen, void *data)
{
    if (screen != GAME_PAGE_SOUND || !data) return;
    OptNode *root = (OptNode *)data;
    const s32 parent = Menu_GetPreviousScreenOwner(-1);
    if (parent == GAME_PAGE_TAB_OPTIONS || parent == GAME_PAGE_COMPACT_OPTIONS)
        root->flags |= NODE_OVERLAY;
    else
        root->flags &= (u16)~NODE_OVERLAY;
}

void NativeOptions_WrapGatewayRows(s32 page)
{
    const OptCart *cart = running_cart("pause gateway");
    const OptGatewayIds *ids = gateway_ids(cart, page);
    OptRoot *root = Node_GetScreenData(page);
    OptNode *video_row = cart_need("pause gateway", cart, opt_child(&root->node), ids->video);
    OptNode *player_row = cart_need("pause gateway", cart, opt_child(&root->node), ids->control);

    set_button_caption(button_caption("pause gateway", video_row), "VIDEO OPTIONS", video_row->w);
    set_button_caption(button_caption("pause gateway", player_row), "PLAYER OPTIONS", player_row->w);
    take_out(cart_need("pause gateway", cart, opt_child(video_row), ids->video_value));
    OptNode *game_row = gateway_game_row(cart, ids, root, video_row);
    SmpButton_WrapButtonWidget(ids->video);
    SmpButton_WrapButtonWidget(ids->control);
    merge_game_gateway(root, page, cart, ids, game_row);
}

/* The compact page stays on the stack for this choice. Its caller still owns the other results. */
void NativeOptions_CompactOptionsFrame(s32 choice, s32 *ready)
{
    OptRoot *root;
    if (*ready != 1 || (!NativeOptions_IsPauseOptionsChoice(choice) && choice != -1)) return;
    root = Node_GetScreenData(GAME_PAGE_COMPACT_OPTIONS);
    if (choice == -1 && (root->node.flags & NODE_VISIBLE)) return;
    *ready = 0;
    if (choice == -1) {
        root->node.flags |= NODE_VISIBLE;
    } else {
        root->node.flags &= ~NODE_VISIBLE;
        MarkMenuEventHandled();
        SmXlate_SwitchScreen(choice);
    }
}

/* Tighten a pause panel's full-target backdrop gradient to frame its visible rows with balanced padding. */
enum { PAUSE_BACKING_PAD_X = 6, PAUSE_BACKING_PAD_Y = 5 };
static void fit_pause_panel_backdrop(OptNode *panel)
{
    if (!mwui_enhanced_menus() || !panel) return;
    OptNode *dim = NULL;
    int have = 0;
    int min_x = 0, max_x = 0, min_y = 0, max_y = 0;
    for (OptNode *child = opt_child(panel); child; child = opt_next(child)) {
        if (child->kind == KIND_GRADIENT) {
            if (!dim && (child->flags & WIDGET_FLAG_FULL_TARGET)) dim = child;
            continue;
        }
        if (!(child->flags & NODE_VISIBLE) || child->w <= 0 || child->h <= 0) continue;
        const int x0 = child->x, y0 = child->y, x1 = child->x + child->w, y1 = child->y + child->h;
        if (!have) {
            min_x = x0; max_x = x1; min_y = y0; max_y = y1;
            have = 1;
        } else {
            if (x0 < min_x) min_x = x0;
            if (x1 > max_x) max_x = x1;
            if (y0 < min_y) min_y = y0;
            if (y1 > max_y) max_y = y1;
        }
    }
    if (!dim || !have) return;
    int x0 = min_x - PAUSE_BACKING_PAD_X;
    int x1 = max_x + PAUSE_BACKING_PAD_X;
    int y0 = min_y - PAUSE_BACKING_PAD_Y;
    int y1 = max_y + PAUSE_BACKING_PAD_Y;
    if (panel->w > 0) {
        if (x0 < 0) x0 = min_x < 0 ? min_x : 0;
        if (x1 > panel->w) x1 = max_x > panel->w ? max_x : panel->w;
    }
    if (panel->h > 0) {
        if (y0 < 0) y0 = min_y < 0 ? min_y : 0;
        if (y1 > panel->h) y1 = max_y > panel->h ? max_y : panel->h;
    }
    if (x1 > x0 && y1 > y0) {
        dim->x = (s16)x0;
        dim->y = (s16)y0;
        dim->w = (s16)(x1 - x0);
        dim->h = (s16)(y1 - y0);
    }
}

int options_centre_offset(int extent, int size, int position)
{
    return (extent - size) / 2 - position;
}

int NativeOptions_CentrePauseRoot(void *screen, int panel_id)
{
    OptRoot *root = (OptRoot *)screen;
    OptNode *panel = root ? find(opt_child(&root->node), panel_id) : NULL;
    if (!panel || panel->w <= 0 || panel->h <= 0) return 0;
    root->node.x = (s16)options_centre_offset(OPT_MENU_SURFACE_W, panel->w, panel->x);
    root->node.y = (s16)options_centre_offset(OPT_MENU_SURFACE_H, panel->h, panel->y);
    return 1;
}

void NativeOptions_TagFullTargetBackdrop(void *screen, int panel_id)
{
    OptNode *panel = screen ? find(opt_child(&((OptRoot *)screen)->node), panel_id) : NULL;
    for (OptNode *child = panel ? opt_child(panel) : NULL; child; child = opt_next(child)) {
        if (child->kind != KIND_GRADIENT) continue;
        child->flags |= WIDGET_FLAG_FULL_TARGET;
        fit_pause_panel_backdrop(panel);
        return;
    }
}

/* The TAB pause page hides itself while a full-screen Options submenu (Video, Sound, Control, Game) covers it. */
void NativeOptions_TabOptionsFrame(s32 choice)
{
    OptRoot *root = Node_GetScreenData(GAME_PAGE_TAB_OPTIONS);
    if (!root) return;
    if (choice == -1) root->node.flags |= NODE_VISIBLE;
    else if (NativeOptions_IsTabSubmenuTransition(choice)) root->node.flags &= ~NODE_VISIBLE;
}

/* Host-side transition state for Screen 22 (metallic console) entering and leaving full-screen Options submenus.
 * Kept in host memory (never guest RDRAM) so 32-bit and 64-bit layouts stay identical. */
enum { TAB_SUBMENU_SLIDE_FRAMES = 4 };
static struct {
    int pending_choice;
    int frames_left;
    int slid_out;
    int return_focus_row;
} s_tab_submenu_transition;

int NativeOptions_IsTabSubmenuTransition(int choice)
{
    return NativeOptions_IsPauseOptionsChoice(choice) || choice == 12 || choice == GAME_PAGE_SOUND;
}

void NativeOptions_NoteTabSubmenuFocus(int row_id)
{
    if (row_id > 0 && s_tab_submenu_transition.return_focus_row <= 0)
        s_tab_submenu_transition.return_focus_row = row_id;
}

int NativeOptions_TabSubmenuReturnFocus(int fallback_id)
{
    const int row = s_tab_submenu_transition.return_focus_row > 0
                        ? s_tab_submenu_transition.return_focus_row
                        : fallback_id;
    s_tab_submenu_transition.return_focus_row = 0;
    return row;
}

int NativeOptions_BeginTabSubmenuTransition(int choice, int has_tabs)
{
    if (!has_tabs || !NativeOptions_IsTabSubmenuTransition(choice)) return 0;
    s_tab_submenu_transition.pending_choice = choice;
    s_tab_submenu_transition.frames_left = TAB_SUBMENU_SLIDE_FRAMES;
    s_tab_submenu_transition.slid_out = 0;
    return 1;
}

int NativeOptions_StepTabSubmenuTransition(int *out_target)
{
    if (s_tab_submenu_transition.frames_left <= 0) return 0;
    if (--s_tab_submenu_transition.frames_left > 0) return 0;
    if (out_target) *out_target = s_tab_submenu_transition.pending_choice;
    s_tab_submenu_transition.pending_choice = 0;
    s_tab_submenu_transition.slid_out = 1;
    return 1;
}

int NativeOptions_TakeTabSubmenuReturn(int has_tabs)
{
    const int should_slide_in = has_tabs && s_tab_submenu_transition.slid_out;
    s_tab_submenu_transition.slid_out = 0;
    s_tab_submenu_transition.pending_choice = 0;
    s_tab_submenu_transition.frames_left = 0;
    return should_slide_in;
}

int NativeOptions_TabSubmenuTransitionActive(void)
{
    return s_tab_submenu_transition.frames_left > 0;
}

void NativeOptions_ResetTabSubmenuTransition(void)
{
    s_tab_submenu_transition.pending_choice = 0;
    s_tab_submenu_transition.frames_left = 0;
    s_tab_submenu_transition.slid_out = 0;
    s_tab_submenu_transition.return_focus_row = 0;
}

static int row_has_value(const OptRow *row)
{
    return row->kind == ROW_FS_GAME || row->kind == ROW_LIST || row->kind == ROW_RESOLUTION || row->kind == ROW_SLIDER ||
           row->kind == ROW_BINDING_VALUE || row->kind == ROW_LONG_LIST || row->kind == ROW_MSAA || row->kind == ROW_PAK ||
           row->kind == ROW_ASSIGN;
}

/* The archive scales around each text box's center. Keep its left edge at the value column. */
static int widest_label(const OptText *text, const char *const *labels)
{
    int widest = 0;
    const s8 fonts[] = {(s8)text->font, (s8)text->focus_font, (s8)text->off_font};
    for (; *labels; ++labels) {
        for (size_t i = 0; i < sizeof fonts / sizeof *fonts; ++i) {
            if (fonts[i] < 0) continue;
            const int extent = Node_MeasureTextPrefix(fonts[i], (u8 *)*labels, (s32)strlen(*labels)) + 2;
            if (extent > widest) widest = extent;
        }
    }
    return widest;
}

static void fit_text_column(OptText *text, int x, int width, const char *const *labels)
{
    text->node.offset_x = 0;
    text->node.x = (s16)x;
    text->node.w = (s16)width;
    text->node.scale_x = 1.0f;
    if (labels && *labels && width > 0) {
        const int own_w = widest_label(text, labels);
        if (own_w > width) text->node.scale_x = (float)width / (float)own_w;
    }
}

static int widest_mod_label(const OptText *text)
{
    int widest = 0;
    const int count = Mods_Count();
    if (count <= 0) {
        const char *const fallback[] = {"VANILLA", NULL};
        return widest_label(text, fallback);
    }
    for (int m = 0; m < count; ++m) {
        char upper[32];
        snprintf(upper, sizeof upper, "%s", Mods_Name(m));
        for (char *p = upper; *p; ++p) *p = (char)toupper((unsigned char)*p);
        const char *const one[] = {upper, NULL};
        const int w = widest_label(text, one);
        if (w > widest) widest = w;
    }
    return widest;
}

/* A confirmation is a declarative scene the host draws (render/native_ui_scene.h): a panel of the prompt, YES and NO, the
 * Main Menu's width unless the prompt needs more and just tall enough, centred on the screen, opening on the cartridge's
 * fade curve. The page keeps a bare root so the screen manager has a screen to hold, and nothing is copied from the
 * archive. The answer comes from the scene's input: directions move the focus, A and a press answer, B backs out. */
static size_t notice_skin(void *user, MwuiSkin skin, uint8_t *rgba, size_t capacity);
extern s32 g_creditsTextDrawingEnabled; /* the game's text language, which keys the font cache the host text reads */
static struct {
    MwuiNode rows[3];
    MwuiNode root;
    char prompt[160];
    MwuiTransition transition; /* the panel's open and close */
    OptLive *live;             /* the confirmation whose scene is up, NULL for none */
} s_confirm;

static const char *confirm_text(void *user, const char *key)
{
    (void)user;
    if (strcmp(key, "confirm.prompt") == 0) return s_confirm.prompt;
    if (strcmp(key, "confirm.yes") == 0) return "YES";
    if (strcmp(key, "confirm.no") == 0) return "NO";
    return NULL;
}

static void build_confirm(const OptPage *page, OptLive *live)
{
    OptRoot *root = Cache_AllocateMemory((s32)sizeof *root);
    memset(root, 0, sizeof *root);
    root->node.kind = KIND_ROOT;
    root->node.id = (s16)page->id;
    root->node.flags = NODE_VISIBLE;
    root->node.w = DESIGN_MENU_W;
    root->node.h = DESIGN_MENU_H;
    if (live->compact) root->node.flags |= NODE_OVERLAY;
    live->root = root;
    live->rows = NULL;
    snprintf(s_confirm.prompt, sizeof s_confirm.prompt, "%s", page->hooks->prompt);
    s_confirm.rows[0] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "confirm.prompt"};
    s_confirm.rows[1] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONFIRM_YES, .text_key = "confirm.yes"};
    s_confirm.rows[2] = (MwuiNode){.kind = MWUI_BUTTON, .id = CONFIRM_NO, .text_key = "confirm.no"};
    s_confirm.root = (MwuiNode){.kind = MWUI_PANEL, .id = page->id, .skin = MWUI_SKIN_PANEL,
                                .min_w = MAIN_PANEL_WIDTH, .children = s_confirm.rows, .child_count = 3};
}

/* The confirmation's scene goes up when the page is created: the panel starts opening and plays the open sound, and the
 * focus starts on NO. */
static void confirm_raise(OptLive *live)
{
    mwui_transition_init(&s_confirm.transition);
    const int started = mwui_transition_open(&s_confirm.transition);
    const NativeUiScene scene = {.root = &s_confirm.root,
                               .theme = mwui_theme_shared(),
                               .design_w = DESIGN_MENU_W,
                               .design_h = DESIGN_MENU_H,
                               .language = (int)g_creditsTextDrawingEnabled,
                               .focus_id = CONFIRM_NO,
                               .animated = true,
                               .open_x = s_confirm.transition.x,
                               .open_y = s_confirm.transition.y,
                               .skin_pixels = notice_skin,
                               .text = confirm_text};
    if (!native_ui_scene_set(&scene)) NativeOptions_Stop("the engine refused the confirmation scene");
    s_confirm.live = live;
    if (started & MWUI_EVENT_OPEN_SOUND) SoundElement_PlayFlatSound(MWUI_SOUND_OPEN);
}

static void confirm_lower(OptLive *live)
{
    if (s_confirm.live != live) return;
    native_ui_scene_clear();
    s_confirm.live = NULL;
}

/* The one child of the given kind under root. A page of another shape is a refusal. */
static OptNode *only_child(const OptPage *page, OptRoot *root, int kind)
{
    OptNode *found = NULL;
    for (OptNode *child = opt_child(&root->node); child; child = opt_next(child)) {
        if (child->kind != kind) continue;
        if (found) refuse(page, "the archive page holds more than one node of kind", kind);
        found = child;
    }
    if (!found) refuse(page, "the archive page holds no node of kind", kind);
    return found;
}

/* The Rumble Pak notice (Screen 25): a declarative screen of the game mod (mwui_screen_notice.h), drawn by the engine's
 * host menu (render/native_ui_scene.h) in every flow that opens Screen 25: Quickmatch, Trials and Multiplayer alike, over
 * whatever setup scene lies under it. The cartridge's lines are read once, by their string ids, into the notice's own
 * text, and the cartridge's lines group is taken out so the guest draws none of it: the host draws the panel and the
 * words, in the language of the cartridge's string table. The panel opens on the cartridge's own fade curve and timing
 * (mwui_transition.h) and plays its open sound. On confirm, Screen 25 stays visible and whooshes away directly via the
 * canonical menu image transition without closing the panel first. The screen stays Screen 25: its owner and its event
 * table are the cartridge's. NativeOptions_ReleaseRumbleNotice takes the scene down when Screen 25's buffer is
 * released. */
extern s32 g_creditsTextDrawingEnabled; /* the game's text language, which keys the font cache the host text reads */
static const OptPage k_rumble_notice = {GAME_PAGE_RUMBLE_NOTICE, "rumble notice", &k_main_look, NULL, 0, NULL};
enum { NOTICE_LINE_BYTES = 160 };
static struct {
    MwuiNode root; /* the scene's tree, in storage that lasts until the release */
    MwuiTransition transition; /* the panel's open and close */
    char line[MWUI_NOTICE_MAX_LINES][NOTICE_LINE_BYTES];
    int up;
} s_rumble_notice;

static const char *notice_text(void *user, const char *key)
{
    (void)user;
    for (int i = 0; i < s_rumble_notice.root.child_count; i++)
        if (strcmp(key, s_rumble_notice.root.children[i].text_key) == 0) return s_rumble_notice.line[i];
    return NULL;
}

static size_t notice_skin(void *user, MwuiSkin skin, uint8_t *rgba, size_t capacity)
{
    (void)user;
    return mwui_skin_pixels(mwui_theme_shared(), skin, rgba, capacity);
}

void NativeOptions_LayoutRumbleNotice(void *screen)
{
    const OptPage *page = &k_rumble_notice;
    OptRoot *root = screen;
    if (!root || root->node.id != GAME_PAGE_RUMBLE_NOTICE || s_rumble_notice.up)
        NativeOptions_Stop("the quickmatch notice lays out one open Screen 25");
    OptNode *lines = only_child(page, root, KIND_GROUP);
    int count = 0;
    for (OptNode *line = opt_child(lines); line; line = opt_next(line), count++) {
        if (line->kind != KIND_TEXT) refuse(page, "the notice holds a node that is no line, kind", line->kind);
        if (count == MWUI_NOTICE_MAX_LINES) refuse(page, "the notice holds more lines than the screen shows", count);
        const OptText *words = (const OptText *)(void *)line;
        const char *spoken = Node_GetStringByIndex(words->string_id);
        if (!spoken) refuse(page, "the notice line has no string, id", words->string_id);
        snprintf(s_rumble_notice.line[count], NOTICE_LINE_BYTES, "%s", spoken);
    }
    if (count == 0) refuse(page, "the notice holds no line", 0);
    take_out(lines); /* the guest draws no line: the host draws them */
    s_rumble_notice.root = mwui_screen_notice(count);
    mwui_transition_init(&s_rumble_notice.transition);
    const int started = mwui_transition_open(&s_rumble_notice.transition);
    const NativeUiScene scene = {.root = &s_rumble_notice.root,
                               .animated = true,
                               .open_x = s_rumble_notice.transition.x,
                               .open_y = s_rumble_notice.transition.y,
                               .theme = mwui_theme_shared(),
                               .design_w = DESIGN_MENU_W,
                               .design_h = DESIGN_MENU_H,
                               .language = (int)g_creditsTextDrawingEnabled,
                               .skin_pixels = notice_skin,
                               .text = notice_text};
    if (!native_ui_scene_set(&scene)) refuse(page, "the engine refused the notice scene", count);
    s_rumble_notice.up = 1;
    if (started & MWUI_EVENT_OPEN_SOUND) SoundElement_PlayFlatSound(MWUI_SOUND_OPEN);
}

/* One menu tick of the notice's panel, on the draw event of the screen's transition (the retrace the cartridge's fade
 * widget steps on). Nothing when no notice is up. */
void NativeOptions_StepRumbleNotice(void)
{
    if (!s_rumble_notice.up) return;
    mwui_transition_step(&s_rumble_notice.transition);
    native_ui_scene_set_open(s_rumble_notice.transition.x, s_rumble_notice.transition.y);
}

void NativeOptions_ReleaseRumbleNotice(void)
{
    if (!s_rumble_notice.up) return; /* this Screen 25 kept its cartridge layout */
    native_ui_scene_clear();
    s_rumble_notice.up = 0;
}

static OptText *make_slider_text(const OptPage *page, const OptNode *text_tpl, OptNode *parent, int id,
                                 int x, int y, int w, int h, u8 **at)
{
    OptText *label = (OptText *)(void *)copy_tree(page, text_tpl, NULL, at);
    label->node.id = (s16)id;
    label->node.offset_x = 0;
    label->node.offset_y = 0;
    label->node.x = (s16)x;
    label->node.y = (s16)y;
    label->node.w = (s16)w;
    label->node.h = (s16)h;
    label->node.scale_x = 1.0f;
    label->node.scale_y = 1.0f;
    label->font = label->focus_font = label->off_font = OPT_SLIDER_FONT;
    label->style = label->focus_style = label->off_style = 0;
    label->align = (u8)(ALIGN_CENTRE | 4);
    label->string_id = -1;
    opt_set_text(label, "");
    label->node.flags |= NODE_VISIBLE | NODE_SLIDER_TEXT;
    put_last(parent, &label->node);
    return label;
}

/* The assign page's selector row takes the two arrowheads of the Player Options selector. The copy of that screen stays
 * with the page, since the arrowheads are its nodes. A cart whose screen lacks them is a stop. */
static void attach_assign_arrows(OptLive *live, OptNode *select_row)
{
    static const int arrow_ids[2] = {OPT_ARROW_LEFT_ID, OPT_ARROW_RIGHT_ID};
    OptRoot *archive = Node_ReadArchiveEntryCopy(GAME_PAGE_PLAYER);
    if (!archive) {
        fprintf(stderr, "boot-options: assign page refused: no copy of archive screen %d\n", GAME_PAGE_PLAYER);
        abort();
    }
    OptNode *selector = selector_open("assign page", archive, NULL);
    for (int a = 0; a < 2; ++a) {
        OptNode *arrow = opt_selector_arrow_need(selector, arrow_ids[a]);
        take_out(arrow);
        arrow->flags |= NODE_VISIBLE;
        put_last(select_row, arrow);
    }
    live->sections.archive = archive;
}

static bool page_is_host(const OptPage *page);
static void build_host_page(const OptPage *page, OptLive *live);

/* Builds the page's nodes. Everything is placed and linked on the plain rows here, before the create event wraps
 * them: a wrapper copies its row's header and links, and every link to the row is rewritten to the wrapper. */
static void page_build(const OptPage *page, OptLive *live)
{
    if (page->hooks && page->hooks->prepare) page->hooks->prepare();
    const OptLook *look = live->look;
    if (!look) {
        build_confirm(page, live);
        return;
    }
    if (page_is_host(page)) {
        live->look = resolve_look(page, look);
        build_host_page(page, live);
        return;
    }
    OptRoot *root = Node_ReadArchiveEntryCopy(look->archive_page);
    look = resolve_look(page, look);
    live->look = look;
    OptNode *panel = need(page, root, look->panel, KIND_GROUP);
    OptNode *button = need(page, root, look->button, KIND_ELEMENT), *list = need(page, root, look->list, KIND_ELEMENT);
    OptNode *slider = need(page, root, look->slider, KIND_ELEMENT);
    OptNode *const templates[] = {[ROW_OPEN] = button, [ROW_LIST] = list, [ROW_RESOLUTION] = list,
                                  [ROW_SLIDER] = slider, [ROW_LONG_LIST] = list, [ROW_MSAA] = list,
                                  [ROW_BINDING_VALUE] = list, [ROW_BINDING_BUTTON] = button, [ROW_FS_GAME] = list,
                                  [ROW_PAK] = list, [ROW_ASSIGN] = list};
    OptElement *rows[OPT_ROWS];
    OptNode *layout[OPT_ROWS + 3];
    size_t slots = 0;
    size_t room = 0;
    unsigned available = 0;
    u8 *at;
    int i, count = page->row_count;

    if (count < 1 || count > OPT_ROWS || page->rows[count - 1].kind != ROW_BACK)
        refuse(page, "rows must end in Back and fit the panel:", count);
    live->disabled_rows = 0;
    static const OptPageHooks k_plain = {0};
    const OptPageHooks *hooks = page->hooks ? page->hooks : &k_plain;
    available = options_video_features(); /* what a row's `requires` asks of */
    live->video_features = available;
    OptNode *text_tpl = need(page, root, look->list_value, KIND_TEXT);
    OptNode *slider_frame_tpl = NULL;
    for (OptNode *child = opt_child(slider); child; child = opt_next(child)) {
        if (child->kind == KIND_GROUP) {
            slider_frame_tpl = child;
            break;
        }
    }
    OptNode *slider_bar_tpl = find(opt_child(slider), look->slider_bar);
    const OptTemplates tpl = {text_tpl, slider_frame_tpl, slider_bar_tpl};
    for (i = 0; i < count - 1; i++) {
        room += tree_size(page, templates[page->rows[i].kind]);
        if (page->rows[i].kind == ROW_SLIDER)
            room += node_size(page, text_tpl);
        if (hooks->row_room) room += hooks->row_room(page, i, &tpl);
    }
    if (hooks->page_room) room += hooks->page_room(page, &tpl);
    live->rows = at = room ? Cache_AllocateMemory((s32)room) : NULL;
    /* Value and label text never scale below 1. Measure each section's widest label and widest value, widen the
     * panel when a section needs more room, and center each section's two column block around panel->w / 2. */
    static const char *const k_widest_resolution[] = {"AUTO 3840X2160", "UNSUPPORTED", NULL};
    static const char *const k_unsupported[] = {"UNSUPPORTED", NULL};
    const SectionSpec *sections = page_sections(page);
    const OptText *sample_val = (const OptText *)(void *)find(opt_child(list), look->list_value);
    const OptText *sample_cap = caption_of(list);
    const OptText *sample_btn = caption_of(button);
    int sec_max_label[OPT_MAX_SECTIONS] = {0};
    int sec_max_value[OPT_MAX_SECTIONS] = {0};
    int row_label_w[OPT_ROWS] = {0};
    int row_value_need[OPT_ROWS] = {0};
    const int standard = page_menu_sized(page, live->compact);
    int needed_w = panel->w;
    if (standard) needed_w = 0; /* the archive's width is no need: only the captions are */
    memset(live->row_value_x, 0, sizeof live->row_value_x);
    memset(live->row_value_w, 0, sizeof live->row_value_w);
    for (i = 0; hooks->panel != PANEL_FROM_PAGE && i < count - 1; i++) {
        const OptRow *row = &page->rows[i];
        const int s = sections && row->section < OPT_MAX_SECTIONS ? (int)row->section : 0;
        if (!row_has_value(row)) {
            if (sample_btn) {
                const char *const one[] = {row->caption, NULL};
                const int bw = widest_label(sample_btn, one) + 2 * OPT_MARGIN;
                if (bw > needed_w) needed_w = bw;
            }
            continue;
        }
        if (row->kind == ROW_ASSIGN && !row->caption[0]) continue;
        if (sample_cap && row->caption && row->caption[0]) {
            const char *const one[] = {row->caption, NULL};
            const int lw = widest_label(sample_cap, one);
            row_label_w[i] = lw;
            if (lw > sec_max_label[s]) sec_max_label[s] = lw;
        }
        int vw = 0;
        if (row->kind == ROW_SLIDER) {
            vw = OPT_SLIDER_WIDTH;
        } else if (sample_val) {
            if (row->kind == ROW_RESOLUTION) vw = widest_label(sample_val, k_widest_resolution);
            else if (row->kind == ROW_FS_GAME) vw = widest_mod_label(sample_val);
            else if (row->values) vw = widest_label(sample_val, row->values);
            if (row->requires) {
                const int uw = widest_label(sample_val, k_unsupported);
                if (uw > vw) vw = uw;
            }
        }
        row_value_need[i] = vw;
        if (vw > sec_max_value[s]) sec_max_value[s] = vw;
    }
    const int sec_count = sections ? sections->count : 1;
    for (int s = 0; s < sec_count; ++s) {
        if (sec_max_label[s] || sec_max_value[s]) {
            const int req = sec_max_label[s] + OPT_COLUMN_GAP + sec_max_value[s] + 2 * OPT_MARGIN;
            if (req > needed_w) needed_w = req;
        }
    }
    if (hooks->measure) {
        const int page_w = hooks->measure(sample_cap, sample_val, sample_btn);
        if (page_w > needed_w) needed_w = page_w;
    }
    if (needed_w > panel->w) {
        const int max_panel = options_panel_max_width(root->node.w);
        const s16 target_w = (s16)(needed_w < max_panel ? needed_w : max_panel);
        if (target_w > panel->w) widen_node_tree(panel, panel->w, target_w);
    }
    if (standard) {
        /* The main menu's width, unless a caption needs more. The archive's own width is wider. */
        const int max_panel = options_panel_max_width(root->node.w);
        int target_w = needed_w > MAIN_PANEL_WIDTH ? needed_w : MAIN_PANEL_WIDTH;
        if (target_w > max_panel) target_w = max_panel;
        widen_node_tree(panel, panel->w, (s16)target_w);
        panel->h = 0; /* the layout below grows it to just fit the rows */
    }
    panel->x = (s16)options_panel_x(root->node.w, panel->w);
    panel->offset_x = 0;
    OptColumnLayout sec_col[OPT_MAX_SECTIONS];
    for (int s = 0; s < OPT_MAX_SECTIONS; ++s)
        sec_col[s] = options_justify_columns(panel->w, sec_max_label[s], sec_max_value[s], OPT_COLUMN_GAP, OPT_MARGIN);
    live->value_x = sec_max_label[0] || sec_max_value[0] ? sec_col[0].value_x : OPT_VALUE_X;
    for (i = 0; i < count - 1; i++) {
        const OptRow *row = &page->rows[i];
        OptNode *node = copy_tree(page, templates[row->kind], NULL, &at);
        OptText *caption = caption_of(node);
        if (!caption) refuse(page, "the copied row has no caption, row", i);
        node->id = (s16)(OPT_ROW_ID + i);
        node->offset_x = 0;
        if (standard) widen_node_tree(node, node->w, panel->w); /* as wide as the panel, like the main menu rows */
        node->x = (s16)((panel->w - node->w) / 2);
        node->offset_x = 0;
        ((OptElement *)(void *)node)->linked_id = 0;
        const int locked = hooks->row_locked && hooks->row_locked(row);
        if ((row->requires && !(available & row->requires)) || locked) {
            live->disabled_rows |= 1u << i;
            node->flags |= NODE_DISABLED;
            if (!locked) node->alpha = 128;
        }
        if (!row_has_value(row)) {
            set_button_caption(caption, row->caption, node->w);
        } else {
            const int is_slider = row->kind == ROW_SLIDER;
            OptNode *value = find(opt_child(node), is_slider ? look->slider_bar : look->list_value);
            if (!value || value->kind != (is_slider ? KIND_GRADIENT : KIND_TEXT))
                refuse(page, "the copied row has no value node, row", i);
            value->id = (s16)(OPT_VALUE_ID + i);
            value->offset_x = 0;
            opt_set_text(caption, row->caption);
            caption->node.offset_x = 0;
            caption->node.scale_x = 1.0f;
            caption->align &= (u8)~ALIGN_MASK;
            if (locked) {
                OptText *value_text = (OptText *)(void *)value;
                caption->off_font = caption->font;
                caption->off_style = caption->style;
                value_text->off_font = value_text->font;
                value_text->off_style = value_text->style;
            }
            if (row->kind == ROW_BINDING_VALUE && i < BIND_FIRST) {
                /* Category selector row: centered between its arrows by bindings_draw(). */
                OptText *cat = (OptText *)(void *)value;
                cat->node.offset_x = 0;
                cat->node.scale_x = 1.0f;
                cat->align = (u8)((cat->align & ~ALIGN_MASK) | ALIGN_CENTRE);
            } else if (row->kind == ROW_BINDING_VALUE) {
                OptNode *secondary = copy_tree(page, value, node, &at);
                secondary->id = BIND_SECOND_ID + i - BIND_FIRST;
                put_last(node, secondary);
                caption->align &= (u8)~ALIGN_MASK;
                value->offset_x = secondary->offset_x = 0;
                value->scale_x = secondary->scale_x = 1.0f;
                OptText *primary = (OptText *)value;
                OptText *extra = (OptText *)secondary;
                primary->align = (u8)((primary->align & ~ALIGN_MASK) | ALIGN_CENTRE);
                extra->align = primary->align;
            } else if (row->kind == ROW_ASSIGN && !row->caption[0]) {
                /* The input selector: the name takes the whole row and is never scaled. */
                OptText *name = (OptText *)(void *)value;
                name->node.offset_x = 0;
                name->node.x = OPT_LABEL_X;
                name->node.w = (s16)(panel->w - 2 * OPT_LABEL_X);
                name->node.scale_x = 1.0f;
                name->align = (u8)((name->align & ~ALIGN_MASK) | ALIGN_CENTRE);
            } else {
                const int s = sections && row->section < OPT_MAX_SECTIONS ? (int)row->section : 0;
                const OptColumnLayout col = sec_col[s];
                live->row_value_x[i] = col.value_x;
                live->row_value_w[i] = col.value_w;
                caption->node.x = (s16)col.label_x;
                caption->node.w = (s16)col.label_w;
                /* A caption wider than the label column the panel can give it is squeezed to the column, never drawn
                 * over its value. */
                if (row_label_w[i] > col.label_w && col.label_w > 0)
                    caption->node.scale_x = (float)col.label_w / (float)row_label_w[i];
                if (is_slider) {
                    const int frame_w = slider_frame_tpl ? slider_frame_tpl->w : OPT_SLIDER_WIDTH;
                    const int inset_x = slider_frame_tpl && slider_bar_tpl ? slider_bar_tpl->x - slider_frame_tpl->x : 2;
                    const int inset_w = slider_frame_tpl && slider_bar_tpl ? slider_frame_tpl->w - slider_bar_tpl->w : 4;
                    const int slider_x = panel->w - OPT_MARGIN - frame_w;
                    int frame_y = 0, frame_h = node->h;
                    live->row_value_x[i] = slider_x;
                    live->row_value_w[i] = frame_w;
                    value->offset_x = 0;
                    value->x = (s16)(slider_x + inset_x);
                    value->w = (s16)(frame_w - inset_w);
                    live->track_x[i] = value->x;
                    live->track_w[i] = value->w;
                    for (OptNode *frame = opt_child(node); frame; frame = opt_next(frame)) {
                        if (frame->kind != KIND_GROUP) continue;
                        frame->offset_x = 0;
                        frame->x = (s16)slider_x;
                        frame->w = (s16)frame_w;
                        frame_y = frame->y;
                        frame_h = frame->h;
                        for (OptNode *edge = opt_child(frame); edge; edge = opt_next(edge)) {
                            if (edge->w > 1) edge->w = (s16)frame_w;
                            if (edge->x > 0) edge->x = (s16)(frame_w - 1);
                        }
                    }
                    make_slider_text(page, text_tpl, node, OPT_SLIDER_TEXT_ID + i,
                                     slider_x, frame_y, frame_w, frame_h, &at);
                } else {
                    OptText *val = (OptText *)(void *)value;
                    val->node.offset_x = 0;
                    val->node.x = (s16)col.value_x;
                    val->node.w = (s16)col.value_w;
                    val->node.scale_x = 1.0f;
                    /* A value wider than its column is squeezed into it, never drawn past the panel's right margin. */
                    if (row_value_need[i] > col.value_w && col.value_w > 0)
                        val->node.scale_x = (float)col.value_w / (float)row_value_need[i];
                    val->align = (u8)((val->align & ~ALIGN_MASK) | ALIGN_RIGHT);
                }
            }
        }
        if (hooks->row_built) hooks->row_built(page, live, node, i, &tpl, panel, &at);
        put_last(panel, node);
        rows[i] = (OptElement *)(void *)node;
        layout[slots++] = node;
    }
    if (hooks->add_nodes) hooks->add_nodes(page, live, root, panel, layout, &slots, &at);
    OptNode *back = need(page, root, look->back, KIND_ELEMENT);
    OptText *back_caption = caption_of(back);
    if (!back_caption) refuse(page, "the archive Back row has no caption", look->back);
    back->offset_x = 0;
    if (standard) widen_node_tree(back, back->w, panel->w);
    back->x = (s16)((panel->w - back->w) / 2);
    back->offset_x = 0;
    options_set_back_caption(back_caption, back->w);
    take_out(back);
    put_last(panel, back);
    rows[count - 1] = (OptElement *)(void *)back;
    layout[slots++] = back;
    if (hooks->after_back) layout[slots++] = hooks->after_back(panel);

    for (i = 0; i < OPT_ROWS && look->own_rows[i]; i++) take_out(need(page, root, look->own_rows[i], KIND_ELEMENT));
    if (live->compact) root->node.flags |= NODE_OVERLAY;
    OptNode *pattern = need(page, root, look->flicker, KIND_GROUP);
    if (live->compact) pattern->alpha = (u8)look->flicker_alpha;
    int row_slot = OPT_ROW_SLOT;
    if (button->h > row_slot) row_slot = button->h;
    if (list->h > row_slot) row_slot = list->h;
    if (hooks->build)
        hooks->build(live, root, panel, pattern, rows);
    else if (standard)
        options_layout_slots_pad_bg(panel, pattern, live->stripes, layout, slots, MAIN_ROW_SLOT,
                                    OPT_ROW_GAP, OPT_PANEL_PADDING, look->fade_item);
    else if (!sections)
        options_layout_pinned_bg(panel, pattern, live->stripes, NULL, layout, slots - 1,
                                 layout[slots - 1], row_slot, 0, look->fade_item);
    for (i = 0; !hooks->build && i < count; i++) { /* up and down in the order written, around the ends as the game's pages go */
        rows[i]->node.flags |= NODE_VISIBLE | NODE_LINKED;
        rows[i]->links[0] = opt_node_set(&rows[(i + count - 1) % count]->node);
        rows[i]->links[1] = opt_node_set(&rows[(i + 1) % count]->node);
        rows[i]->links[2] = rows[i]->links[3] = opt_node_set(NULL);
    }
    root->focus = opt_node_set(&rows[0]->node);
    if (sections) prepare_sections(&live->sections, sections, page, root, panel, pattern, live->stripes, layout, slots, &at);
    root->node.id = (s16)page->id;
    live->root = root;
}

static int row_at(const OptPage *page, const OptLook *look, int node_id)
{
    if (node_id == look->back) return page->row_count - 1;
    if (node_id >= OPT_ROW_ID && node_id < OPT_ROW_ID + page->row_count - 1) return node_id - OPT_ROW_ID;
    return -1;
}

enum { RES_LEFT, RES_CURRENT, RES_RIGHT, RES_CHOICES };
enum { BRIGHTNESS_MAX = N64C_RANGE_PERCENT_MAX };

/* A slider row is either the host's brightness (a percent, asked of the host) or a bar of the game's own state: one that
 * names its own maximum and its read and write, and is changed directly and live. */
static int slider_direct(const OptRow *row) { return row->level_write != NULL; }
/* A bar of a host setting held in the options request: its level is read from and written into the request. */
static int slider_options(const OptRow *row) { return row->options_write != NULL; }
static int slider_max(const OptRow *row)
{
    return slider_direct(row) || slider_options(row) ? row->level_max : BRIGHTNESS_MAX;
}
/* The level a bar of the options request shows: its own setting, or the brightness for the host's bar. */
static int slider_level_of(const OptRow *row, const MwuiOptions *options)
{
    return slider_options(row) ? row->options_read(options) : options->brightness;
}
static int slider_clamp(const OptRow *row, int level)
{
    const int max = slider_max(row);
    return level < 0 ? 0 : level > max ? max : level;
}

/* The widgets of a list and a slider row, as a page asks them. A guest page asks the game's widgets. A host page has the
 * list record and the level in its own storage and no widget: a move of the player is an input of its scene. */
static void widget_list_select(const OptLive *live, OptList *list, int entry)
{
    if (live->host) list->index = entry;
    else SmpButton_SelectListEntry(list, entry);
}

static int widget_list_selection(const OptLive *live, OptList *list)
{
    return live->host ? list->index : SmpButton_GetListSelection(list);
}

static void widget_slider_set(const OptLive *live, void *slider, int level)
{
    if (live->host) *(int *)slider = level;
    else SmpSlider_SetSliderItem(slider, level);
}

static int widget_slider_get(const OptLive *live, void *slider)
{
    return live->host ? *(int *)slider : SmpSlider_GetSliderItem(slider);
}

/* The bar's level and the percent text over it, shown without asking anyone. */
static void slider_show(const OptPage *page, OptLive *live, int row, int level)
{
    const OptRow *spec = &page->rows[row];
    const int clamped = slider_clamp(spec, level);
    const int max = slider_max(spec);
    live->slider_level[row] = clamped;
    if (live->sliders[row]) widget_slider_set(live, live->sliders[row], clamped);
    OptText *pct = (OptText *)(void *)find(opt_child(&live->root->node), OPT_SLIDER_TEXT_ID + row);
    if (spec->level_label)
        spec->level_label(clamped, live->slider_text[row], sizeof live->slider_text[row]);
    else
        snprintf(live->slider_text[row], sizeof live->slider_text[row], "%d%%", (clamped * 100 + max / 2) / max);
    if (pct) opt_set_text(pct, live->slider_text[row]);
}

typedef struct { u32 width, height; } OptResolution;

static OptResolution resolution_neighbor(const DisplaySettings *display, int step)
{
    static const OptResolution sizes[] = {
        {640, 480}, {960, 720}, {1280, 720}, {1600, 900},
        {1920, 1080}, {2560, 1440}, {3840, 2160},
    };
    const int count = sizeof sizes / sizeof sizes[0];
    const int start = step > 0 ? 0 : count - 1;
    for (int i = start; i >= 0 && i < count; i += step) {
        const OptResolution size = sizes[i];
        if (size.width == display->width) {
            if ((step > 0 && size.height > display->height) ||
                (step < 0 && size.height < display->height)) return size;
        } else if ((step > 0 && size.width > display->width) ||
                   (step < 0 && size.width < display->width)) {
            return size;
        }
    }
    return sizes[start];
}

static void resolution_label(char *label, size_t capacity, OptResolution size, int automatic)
{
    char dimensions[32];
    snprintf(dimensions, sizeof dimensions, "%s%uX%u", automatic ? "AUTO " : "", size.width, size.height);
    snprintf(label, capacity, "%.19s", dimensions);
}

static void resolution_show(OptLive *live, int row, const DisplaySettings *display)
{
    OptList *list = live->lists[row];
    const int windowed = display->fullscreen == WIN_WINDOWED;
    const int selected = windowed ? RES_CURRENT : 0;
    live->shown_width = display->width;
    live->shown_height = display->height;
    list->count = windowed ? RES_CHOICES : 1;
    if (windowed) {
        resolution_label(list->entries[RES_LEFT], sizeof list->entries[0], resolution_neighbor(display, -1), 0);
        resolution_label(list->entries[RES_RIGHT], sizeof list->entries[0], resolution_neighbor(display, 1), 0);
    }
    resolution_label(list->entries[selected], sizeof list->entries[0],
                     (OptResolution){display->width, display->height}, !windowed);
    if (live->host) { /* the scene places its own words */
        live->shown[row] = selected;
        return;
    }
    OptNode *panel = find(opt_child(&live->root->node), live->look->panel);
    OptText *value = (OptText *)(void *)find(opt_child(panel), OPT_VALUE_ID + row);
    const int value_x = live->row_value_x[row] > 0 ? live->row_value_x[row] : live->value_x;
    const int value_w = live->row_value_w[row] > 0 ? live->row_value_w[row] : panel->w - value_x - OPT_MARGIN;
    value->node.offset_x = 0;
    value->node.x = (s16)value_x;
    value->node.w = (s16)value_w;
    value->node.scale_x = 1.0f;
    live->shown[row] = selected;
}

static int windowed_list(const OptRow *row)
{
    return row->kind == ROW_LONG_LIST || row->kind == ROW_MSAA;
}

static int long_list_choice(const OptRow *row, unsigned features, int current, int slot)
{
    const int step = slot - RES_CURRENT;
    if (!step) return current;
    int count = 0;
    if (row->cycle_count) count = row->cycle_count;
    else while (row->values[count]) count++;
    /* An archived field of view below the menu range lies between Original and the first degree value. */
    if (current >= count) return step > 0 ? 1 : 0;
    do {
        current = (current + count + step) % count;
    } while (row->kind == ROW_MSAA && step && current &&
             !(features & (VIDEO_MSAA_2X << (current - 1))));
    return current;
}

static int pak_value(MwuiPak pak)
{
    return boot_pak_enabled(pak);
}

/* A list whose setting in force is none of its values shows one more entry that names it (OptRow.other_label), and
 * only while it is in force: choosing another value takes the entry away. */
static void list_show_other(const OptRow *row, OptList *list, int shown, const MwuiOptions *options)
{
    int count = 0;
    while (row->values[count]) count++;
    list->count = count;
    if (shown != count) return;
    row->other_label(options, list->entries[count], sizeof list->entries[count]);
    list->count = count + 1;
}

static void list_show(const OptRow *row, OptLive *live, int i, const MwuiOptions *options)
{
    if (row->kind == ROW_FS_GAME) {
        const int count = Mods_Count(), current = Mods_Current();
        const int slots = count > 1 ? RES_CHOICES : 1;
        for (int slot = 0; slot < slots; ++slot) {
            int index = (current + slot - RES_CURRENT + count) % count;
            char *entry = live->lists[i]->entries[slot];
            snprintf(entry, sizeof live->lists[i]->entries[slot], "%s", Mods_Name(index));
            for (; *entry; ++entry) *entry = (char)toupper((unsigned char)*entry);
        }
        live->lists[i]->count = slots;
        live->long_value[i] = current;
        live->shown[i] = count > 1 ? RES_CURRENT : 0;
    } else if (row->requires && !(live->video_features & row->requires)) {
        snprintf(live->lists[i]->entries[0], sizeof live->lists[i]->entries[0], "%s", "UNSUPPORTED");
        live->shown[i] = 0;
    } else if (row->kind == ROW_RESOLUTION) {
        resolution_show(live, i, &options->display);
    } else if (windowed_list(row)) {
        const int value = row->read(options);
        for (int slot = 0; slot < RES_CHOICES; ++slot) {
            const int entry = long_list_choice(row, live->video_features, value, slot);
            snprintf(live->lists[i]->entries[slot], sizeof live->lists[i]->entries[slot], "%s", row->values[entry]);
        }
        live->long_value[i] = value;
        live->shown[i] = RES_CURRENT;
    } else if (row->kind == ROW_PAK) {
        live->shown[i] = pak_value(row->what);
    } else {
        live->shown[i] = row->read(options);
        if (row->other_label) list_show_other(row, live->lists[i], live->shown[i], options);
    }
    widget_list_select(live, live->lists[i], live->shown[i]);
}

/* The answer to a Pak request, and a Pak setting that changed behind the page. */
static void pak_follow(const OptRow *row, OptLive *live, int i)
{
    const MwuiPak pak = row->what;
    if (live->asked == i) {
        const int answer = boot_pak_answer();
        if (answer == N64C_ASK_PENDING) return;
        live->asked = -1;
        if (answer == N64C_ASK_REFUSED)
            fprintf(stderr, "boot-options: %s Cannot save N64 Pak setting\n", row->caption);
        list_show(row, live, i, NULL);
        return;
    }
    if (live->shown[i] != pak_value(pak)) list_show(row, live, i, NULL);
}

/* The player moved a Pak list. */
static void pak_changed(const OptRow *row, OptLive *live, int i, int chosen)
{
    boot_pak_ask(row->what, chosen);
    live->shown[i] = chosen;
    live->asked = i;
}

static const char *const k_binding_categories[] = {
    "MOVEMENT", "COMBAT", "CAMERA", "DIGITAL LOOK", "UI CONTROLS", "MENU ACTIONS",
};

static struct {
    NativeBinds binds;
    AssignView view;
    unsigned devices;
    int player, layout, has_kbm, is_pad, slot, category, count, action, capturing, asking;
    int capture_slot, capture_other_slot;
    int actions[BIND_VISIBLE];
    int cell_slot[BIND_VISIBLE][NATIVE_SLOTS_PER_DEVICE];
    ControlEdit edit;
    char pad_id[ASSIGNVIEW_ID];
    char labels[BIND_VISIBLE][NATIVE_SLOTS_PER_DEVICE][32];
    SteelCap caps[BIND_VISIBLE][NATIVE_SLOTS_PER_DEVICE]; /* the steel cap each cell draws in place of its words */
    unsigned char cap_ok[BIND_VISIBLE][NATIVE_SLOTS_PER_DEVICE];
    unsigned char bound[BIND_VISIBLE][NATIVE_SLOTS_PER_DEVICE]; /* the cell holds an input: it offers the [X] */
    /* The pointer: the row index and column it is over (-1 for none). The layout bindings_draw placed, in the row's
     * own units: the two columns' left edges, their width, the row's width and the width of the [X]. */
    int hover_row, hover_col;
    int prim_x, sec_x, cell_w, row_w, clear_w;
    char countdown[16]; /* the capturing cell's words: a widget keeps the pointer past the draw */
    char status[96];
} s_bindings;

#if __SIZEOF_POINTER__ > 4
void native_ui_bind_cap_set(const void *widget, const SteelCap *cap);
void native_ui_bind_cap_clear(void);
void native_ui_bind_focus_set(const void *widget, int focused, int extend);
#else
static void native_ui_bind_cap_set(const void *widget, const SteelCap *cap) { (void)widget; (void)cap; }
static void native_ui_bind_cap_clear(void) {}
static void native_ui_bind_focus_set(const void *widget, int focused, int extend)
{
    (void)widget;
    (void)focused;
    (void)extend;
}
#endif

/* The row of the page a focus on its scene stands on: an action row for either of its cells, which also says which
 * cell the page's slot is. A guest page asks the menu. */
static int bindings_focus_row(const OptLive *live)
{
    const int id = page_focused_id(live);
    if (live->host && id >= BIND_SECOND_ID && id < BIND_SECOND_ID + BIND_VISIBLE) {
        s_bindings.slot = 1;
        return BIND_FIRST + (id - BIND_SECOND_ID);
    }
    if (live->host && id >= OPT_ROW_ID + BIND_FIRST && id < OPT_ROW_ID + BIND_FIRST + BIND_VISIBLE) s_bindings.slot = 0;
    return id - OPT_ROW_ID;
}

static int bindings_has_device(void)
{
    return s_bindings.has_kbm || s_bindings.pad_id[0];
}

static int bindings_row_visible(int node_id)
{
    if (!bindings_has_device() && node_id >= OPT_ROW_ID + BIND_FIRST && node_id <= OPT_ROW_ID + BIND_RESET)
        return 0;
    if (node_id >= OPT_ROW_ID + BIND_FIRST && node_id < OPT_ROW_ID + BIND_FIRST + BIND_VISIBLE)
        return (node_id - (OPT_ROW_ID + BIND_FIRST)) < s_bindings.count;
    return 1;
}

static int bindings_font_text(char *out, size_t cap, const char *in)
{
    int printable = 1;
    size_t n = 0;
    for (; *in && n + 1 < cap; ++in) {
        unsigned char c = (unsigned char)*in;
        if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 'a' + 'A');
        if (c < ' ' || c > '_') {
            c = ' ';
            printable = 0;
        }
        out[n++] = (char)c;
    }
    out[n] = 0;
    return printable && !*in;
}

static void bindings_label(const NativeBind *bind, char out[32])
{
    static const struct { const char *raw, *name; } names[] = {
        {"LEFT", "LEFT ARROW"}, {"RIGHT", "RIGHT ARROW"}, {"UP", "UP ARROW"}, {"DOWN", "DOWN ARROW"},
        {"-", "MINUS"}, {"=", "EQUALS"}, {"+", "PLUS"}, {"[", "LEFT BRACKET"}, {"]", "RIGHT BRACKET"},
        {"\\", "BACKSLASH"}, {";", "SEMICOLON"}, {"'", "APOSTROPHE"}, {"`", "GRAVE"},
        {",", "COMMA"}, {".", "PERIOD"}, {"/", "SLASH"},
        {"LS X-", "LS LEFT"}, {"LS X+", "LS RIGHT"}, {"LS Y-", "LS UP"}, {"LS Y+", "LS DOWN"},
        {"RS X-", "RS LEFT"}, {"RS X+", "RS RIGHT"}, {"RS Y-", "RS UP"}, {"RS Y+", "RS DOWN"},
        {"DPAD LEFT", "PAD LEFT"}, {"DPAD RIGHT", "PAD RIGHT"},
        {"DPAD UP", "PAD UP"}, {"DPAD DOWN", "PAD DOWN"},
        {"LSTICK", "LS CLICK"}, {"RSTICK", "RS CLICK"},
    };
    char raw[96], label[96];
    const char *name = label;
    size_t i;
    if (bind->kind == NATIVE_BIND_NONE) {
        strcpy(out, "NONE");
        return;
    }
    if (bind->kind == NATIVE_BIND_MOUSE_LOOK) {
        const char *direction = bind->code == 0 ? (bind->dir > 0 ? "RIGHT" : "LEFT")
                                               : (bind->dir > 0 ? "DOWN" : "UP");
        snprintf(out, 32, "MOUSE %s", direction);
        return;
    }
    In_NativeBindingMenuLabel(bind, raw, sizeof raw);
    if (bind->kind == NATIVE_BIND_KEY) {
        if (!strcmp(raw, "`")) {
            strcpy(label, raw);
        } else if (!bindings_font_text(label, sizeof label, raw) || !label[0] || !strcmp(label, "KEY ?")) {
            snprintf(out, 32, "KEY %d", bind->code);
            return;
        }
    } else {
        bindings_font_text(label, sizeof label, raw);
    }
    for (i = 0; i < sizeof names / sizeof names[0]; ++i)
        if (!strcmp(name, names[i].raw)) {
            name = names[i].name;
            break;
        }
    if (strlen(name) >= 32 && bind->kind == NATIVE_BIND_KEY)
        snprintf(out, 32, "KEY %d", bind->code);
    else
        snprintf(out, 32, "%.31s", name);
}

static OptText *bindings_text(OptLive *live, int id)
{
    return (OptText *)(void *)find(opt_child(&live->root->node), id);
}

static void bindings_cell(OptText *cell, const char *label, int x, int width)
{
    opt_set_text(cell, label);
    fit_text_column(cell, x, width, (const char *const[]){label, NULL});
}

static void bindings_error(const char *error)
{
    if (*error) fprintf(stderr, "boot-options: bindings: %s\n", error);
    bindings_font_text(s_bindings.status, sizeof s_bindings.status, error);
}

static int bindings_player_plugged_in(const AssignView *view, int player)
{
    if (!view || player < 0 || player >= NATIVE_PLAYERS) return 0;
    for (int i = 0; i < view->count; ++i)
        if (view->row[i].player == player + 1) return 1;
    return 0;
}

static int bindings_tab_enabled(int tab)
{
    return bindings_player_plugged_in(&s_bindings.view, tab);
}

static int bindings_first_plugged_player(int preferred)
{
    assign_read(&s_bindings.view);
    if (preferred >= 0 && preferred < NATIVE_PLAYERS && bindings_player_plugged_in(&s_bindings.view, preferred))
        return preferred;
    for (int p = 0; p < NATIVE_PLAYERS; ++p)
        if (bindings_player_plugged_in(&s_bindings.view, p)) return p;
    return 0;
}

static int bindings_initial_player(void)
{
    return bindings_first_plugged_player(NativeControlOptions_SelectedPlayer());
}

static void bindings_sync_player_devices(void)
{
    assign_read(&s_bindings.view);
    s_bindings.has_kbm = 0;
    s_bindings.pad_id[0] = 0;
    for (int i = 0; i < s_bindings.view.count; ++i) {
        if (s_bindings.view.row[i].player != s_bindings.player + 1) continue;
        if (!strcmp(s_bindings.view.row[i].id, "kbm")) s_bindings.has_kbm = 1;
        else if (!s_bindings.pad_id[0])
            snprintf(s_bindings.pad_id, sizeof s_bindings.pad_id, "%s", s_bindings.view.row[i].id);
    }
    s_bindings.is_pad = s_bindings.pad_id[0] != 0;
}

static void bindings_kbm_cells(const NativePlayerBinds *effective, int action, int out_slots[NATIVE_SLOTS_PER_DEVICE])
{
    static const int k_kbm_order[4] = {
        NATIVE_DEV_KEYBOARD * NATIVE_SLOTS_PER_DEVICE + 0,
        NATIVE_DEV_MOUSE * NATIVE_SLOTS_PER_DEVICE + 0,
        NATIVE_DEV_KEYBOARD * NATIVE_SLOTS_PER_DEVICE + 1,
        NATIVE_DEV_MOUSE * NATIVE_SLOTS_PER_DEVICE + 1,
    };
    int count = 0;
    for (int i = 0; i < 4 && count < NATIVE_SLOTS_PER_DEVICE; ++i) {
        const int s = k_kbm_order[i];
        if (effective->slot[action][s].kind != NATIVE_BIND_NONE) out_slots[count++] = s;
    }
    for (int i = 0; i < 4 && count < NATIVE_SLOTS_PER_DEVICE; ++i) {
        const int s = k_kbm_order[i];
        if (count == 1 && out_slots[0] == s) continue;
        if (effective->slot[action][s].kind == NATIVE_BIND_NONE) out_slots[count++] = s;
    }
    while (count < NATIVE_SLOTS_PER_DEVICE) {
        const int fallback = count == 0 ? k_kbm_order[0] : k_kbm_order[2];
        out_slots[count++] = fallback;
    }
}

static int bindings_row_index_for_action(int action)
{
    for (int i = 0; i < s_bindings.count; ++i)
        if (s_bindings.actions[i] == action) return i;
    return -1;
}

static int bindings_focused_slot(void)
{
    const int idx = bindings_row_index_for_action(s_bindings.action);
    const int col = s_bindings.slot & 1;
    if (idx >= 0) return s_bindings.cell_slot[idx][col];
    return (s_bindings.is_pad ? NATIVE_DEV_GAMEPAD : NATIVE_DEV_KEYBOARD) * NATIVE_SLOTS_PER_DEVICE + col;
}

static int bindings_other_slot(void)
{
    const int idx = bindings_row_index_for_action(s_bindings.action);
    const int col = (s_bindings.slot & 1) ^ 1;
    if (idx >= 0) return s_bindings.cell_slot[idx][col];
    return (s_bindings.is_pad ? NATIVE_DEV_GAMEPAD : NATIVE_DEV_KEYBOARD) * NATIVE_SLOTS_PER_DEVICE + col;
}

static int bindings_category_count(int layout, int category)
{
    int count = 0;
    for (int action = 0; action < NATIVE_ALL_ACT_COUNT; ++action)
        if (native_binding_category(layout, action) == category &&
            binding_action_label(layout, action))
            ++count;
    return count;
}

static int bindings_enabled_categories(int layout)
{
    int enabled = 0;
    for (int c = 0; c < BIND_CATEGORY_COUNT; ++c)
        if (bindings_category_count(layout, c) > 0) ++enabled;
    return enabled;
}

static void bindings_category(void)
{
    s_bindings.hover_row = s_bindings.hover_col = -1;
    if (!bindings_has_device()) {
        s_bindings.count = 0;
        return;
    }
    if (bindings_category_count(s_bindings.layout, s_bindings.category) == 0)
        s_bindings.category = BIND_MOVEMENT;
    s_bindings.count = binding_page(s_bindings.layout, s_bindings.category, s_bindings.actions, BIND_VISIBLE);
    if (s_bindings.count < 0) {
        fprintf(stderr, "bindings: category %d of layout %d lists more than the %d rows of a page\n",
                s_bindings.category, s_bindings.layout, BIND_VISIBLE);
        abort();
    }
    s_bindings.action = s_bindings.count > 0 ? s_bindings.actions[0] : 0;
}

/* The capturing cell's words: WAIT 4S down to WAIT 1S as the capture's four seconds run. */
static void bindings_countdown_text(char out[16])
{
    int left = In_NativeBindingMenuCountdown();
    if (left < 1) left = 1;
    if (left > BINDING_CAPTURE_MS / 1000) left = BINDING_CAPTURE_MS / 1000;
    snprintf(out, 16, "WAIT %dS", left);
}

/* The row whose hovered cell shows the [X]: a bound cell under a visible cursor while nothing is captured or asked. */
static int bindings_clear_mark_row(void)
{
    const int i = s_bindings.hover_row, col = s_bindings.hover_col;
    if (i < 0 || i >= s_bindings.count || col < 0 || col >= NATIVE_SLOTS_PER_DEVICE) return -1;
    if (s_bindings.capturing || s_bindings.asking || !menu_pointer_cursor_visible()) return -1;
    return s_bindings.bound[i][col] ? i : -1;
}

/* Where node's parent sits inside ancestor: the sum of the offsets of node's parents below ancestor. */
static void bindings_offset_in(OptNode *node, const OptNode *ancestor, int *x, int *y)
{
    *x = *y = 0;
    for (OptNode *up = opt_parent(node); up && up != ancestor; up = opt_parent(up)) {
        *x += up->x;
        *y += up->y;
    }
}

/* The cell of an action row under the pointer: 0 Primary, 1 Secondary, -1 neither. x is in the row's own units, as
 * bindings_draw placed the columns. *on_clear is 1 when x lies on the [X] a bound cell shows at its right edge. */
static int bindings_cell_at(int index, int x, int *on_clear)
{
    *on_clear = 0;
    if (index < 0 || index >= s_bindings.count || s_bindings.cell_w <= 0) return -1;
    for (int col = 0; col < NATIVE_SLOTS_PER_DEVICE; ++col) {
        const int left = col == 0 ? s_bindings.prim_x : s_bindings.sec_x;
        if (x < left || x >= left + s_bindings.cell_w) continue;
        *on_clear = s_bindings.bound[index][col] && x >= left + s_bindings.cell_w - s_bindings.clear_w;
        return col;
    }
    return -1;
}

/* A host page: the labels, conflicts and caps of every cell are worked out as the guest page drew them, and the scene reads
 * them through bindings_host_word. The tree is built again, so the rows this page shows are the ones it has now. */
static void bindings_draw_host(OptLive *live)
{
    const int is_pad = s_bindings.is_pad;
    const int pad_primary = NATIVE_DEV_GAMEPAD * NATIVE_SLOTS_PER_DEVICE;
    NativePlayerBinds effective;
    NativePadMap pad_map;
    memset(&effective, 0, sizeof effective);
    if (is_pad) {
        native_binds_compose_pad(&s_bindings.binds, s_bindings.pad_id, s_bindings.player, s_bindings.layout, &effective);
        binding_hide_inactive(&effective, s_bindings.layout);
        for (int a = 0; a < NATIVE_ALL_ACT_COUNT; ++a)
            for (int sl = 0; sl < NATIVE_SLOTS_PER_DEVICE; ++sl)
                pad_map.slot[a][sl] = effective.slot[a][pad_primary + sl];
    } else if (s_bindings.has_kbm) {
        native_binds_player_effective(&s_bindings.binds, 0, s_bindings.layout, &effective);
        binding_hide_inactive(&effective, s_bindings.layout);
    }
    bindings_countdown_text(s_bindings.countdown);
    for (int i = 0; i < s_bindings.count; ++i) {
        const int action = s_bindings.actions[i];
        if (is_pad) {
            s_bindings.cell_slot[i][0] = pad_primary + 0;
            s_bindings.cell_slot[i][1] = pad_primary + 1;
        } else {
            bindings_kbm_cells(&effective, action, s_bindings.cell_slot[i]);
        }
        for (int col = 0; col < NATIVE_SLOTS_PER_DEVICE; ++col) {
            const int slot = s_bindings.cell_slot[i][col];
            const NativeBind *bind = &effective.slot[action][slot];
            if (s_bindings.asking && s_bindings.edit.kind == CONTROL_BIND &&
                s_bindings.edit.action == action && s_bindings.edit.slot == slot)
                bind = &s_bindings.edit.bind;
            char raw[32];
            bindings_label(bind, raw);
            const int conflict = is_pad
                ? native_binds_pad_conflict(&pad_map, action, col, NULL)
                : native_binds_kbm_conflict(&effective, action, slot, NULL);
            char *label = s_bindings.labels[i][col];
            if (conflict) snprintf(label, 32, "! %.29s", raw);
            else snprintf(label, 32, "%.31s", raw);
            s_bindings.cap_ok[i][col] = 0;
            s_bindings.bound[i][col] = effective.slot[action][slot].kind != NATIVE_BIND_NONE;
        }
    }
    host_refresh(live);
}

static void bindings_draw(OptLive *live)
{
    if (live->host) {
        bindings_draw_host(live);
        return;
    }
    OptNode *panel = find(opt_child(&live->root->node), live->look->panel);
    if (!panel) abort();
    const int panel_w = panel->w;
    const int is_pad = s_bindings.is_pad;
    const int pad_primary = NATIVE_DEV_GAMEPAD * NATIVE_SLOTS_PER_DEVICE;

    /* Centered < CATEGORY > selector row directly underneath < PLAYER N >. */
    OptNode *cat_row = find(opt_child(&live->root->node), OPT_ROW_ID + BIND_CATEGORY);
    OptText *cat_val = bindings_text(live, OPT_VALUE_ID + BIND_CATEGORY);
    const char *cat_text = bindings_has_device() ? k_binding_categories[s_bindings.category] : "NO DEVICE ASSIGNED";
    if (cat_val) opt_set_text(cat_val, cat_text);
    if (cat_row) {
        options_center_selector(panel, cat_row, cat_val);
        options_set_selector_arrows(cat_row, bindings_has_device() && bindings_enabled_categories(s_bindings.layout) > 1);
    }

    /* Effective bindings and in-scheme conflict checks for the focused player's active scheme. */
    NativePlayerBinds effective;
    NativePadMap pad_map;
    memset(&effective, 0, sizeof effective);
    if (is_pad) {
        native_binds_compose_pad(&s_bindings.binds, s_bindings.pad_id, s_bindings.player, s_bindings.layout, &effective);
        binding_hide_inactive(&effective, s_bindings.layout);
        for (int a = 0; a < NATIVE_ALL_ACT_COUNT; ++a)
            for (int s = 0; s < NATIVE_SLOTS_PER_DEVICE; ++s)
                pad_map.slot[a][s] = effective.slot[a][pad_primary + s];
    } else if (s_bindings.has_kbm) {
        native_binds_player_effective(&s_bindings.binds, 0, s_bindings.layout, &effective);
        binding_hide_inactive(&effective, s_bindings.layout);
    }

    OptText *prim_hdr = bindings_text(live, BIND_PRIMARY_HEADING);
    OptText *sec_hdr = bindings_text(live, BIND_SECONDARY_HEADING);
    int max_act_w = 0;
    int max_cell_w = widest_label(prim_hdr, (const char *const[]){"PRIMARY", NULL});
    const int sec_hdr_w = widest_label(sec_hdr, (const char *const[]){"SECONDARY", NULL});
    if (sec_hdr_w > max_cell_w) max_cell_w = sec_hdr_w;

    const int focused_col = s_bindings.slot & 1;
    const char *countdown = s_bindings.countdown;
    bindings_countdown_text(s_bindings.countdown);
    for (int i = 0; i < BIND_VISIBLE; ++i) {
        OptNode *row = find(opt_child(&live->root->node), OPT_ROW_ID + BIND_FIRST + i);
        if (i >= s_bindings.count) {
            row->flags = (u16)((row->flags | NODE_DISABLED) & ~NODE_VISIBLE);
            continue;
        }
        row->flags = (u16)((row->flags | NODE_VISIBLE) & ~NODE_DISABLED);
        const int action = s_bindings.actions[i];
        const char *act_label = binding_action_label(s_bindings.layout, action);
        OptNode *name_row = row->kind == KIND_ELEMENT ? row : opt_child(row);
        OptText *act_cap = caption_of(name_row);
        if (act_cap && act_label) {
            const int aw = widest_label(act_cap, (const char *const[]){act_label, NULL});
            if (aw > max_act_w) max_act_w = aw;
        }
        if (is_pad) {
            s_bindings.cell_slot[i][0] = pad_primary + 0;
            s_bindings.cell_slot[i][1] = pad_primary + 1;
        } else {
            bindings_kbm_cells(&effective, action, s_bindings.cell_slot[i]);
        }
        for (int col = 0; col < NATIVE_SLOTS_PER_DEVICE; ++col) {
            const int slot = s_bindings.cell_slot[i][col];
            const NativeBind *bind = &effective.slot[action][slot];
            if (s_bindings.asking && s_bindings.edit.kind == CONTROL_BIND &&
                s_bindings.edit.action == action && s_bindings.edit.slot == slot)
                bind = &s_bindings.edit.bind;
            char raw[32];
            bindings_label(bind, raw);
            const int conflict = is_pad
                ? native_binds_pad_conflict(&pad_map, action, col, NULL)
                : native_binds_kbm_conflict(&effective, action, slot, NULL);
            char *label = s_bindings.labels[i][col];
            if (conflict) snprintf(label, 32, "! %.29s", raw);
            else snprintf(label, 32, "%.31s", raw);
            s_bindings.cap_ok[i][col] = !conflict && steel_cap_for_bind(
                is_pad ? input_player_family(s_bindings.player) : INPUT_FAMILY_KBM, bind,
                &s_bindings.caps[i][col]) >= 0;
            s_bindings.bound[i][col] = effective.slot[action][slot].kind != NATIVE_BIND_NONE;
            const int is_cap_cell = s_bindings.capturing && action == s_bindings.action && col == focused_col;
            const char *text = is_cap_cell ? countdown : label;
            OptText *cell = bindings_text(live, col == 0 ? OPT_VALUE_ID + BIND_FIRST + i : BIND_SECOND_ID + i);
            if (cell) {
                const int cw = widest_label(cell, (const char *const[]){text, NULL});
                if (cw > max_cell_w) max_cell_w = cw;
            }
        }
    }

    int margin = OPT_MARGIN;
    int gap = OPT_COLUMN_GAP;
    int act_w = max_act_w;
    int cell_w = max_cell_w;
    if (act_w + 2 * cell_w + 2 * gap + 2 * margin > panel_w) {
        if (margin > OPT_MIN_MARGIN) margin = OPT_MIN_MARGIN;
        if (gap > OPT_MIN_GAP) gap = OPT_MIN_GAP;
        const int avail_tight = panel_w - 2 * margin - 2 * gap;
        if (act_w + 2 * cell_w > avail_tight && avail_tight > 2) {
            const int room_for_act = avail_tight - 2 * cell_w;
            if (room_for_act >= avail_tight / 3) {
                act_w = room_for_act;
            } else {
                act_w = avail_tight / 3;
                cell_w = (avail_tight - act_w) / 2;
                if (cell_w < 1) cell_w = 1;
            }
        }
    }
    const int avail = panel_w - 2 * margin;
    const int block = act_w + gap + cell_w + gap + cell_w;
    int left = margin;
    if (block < avail) {
        const PixelBox area = {margin, panel_w - margin - 1, 0, 0};
        left = text_left(&area, block, ALIGN_CENTER);
    }
    const int act_x = left;
    const int prim_x = act_x + act_w + gap;
    const int sec_x = prim_x + cell_w + gap;

    prim_hdr->node.alpha = focused_col == 0 ? 255 : 180;
    sec_hdr->node.alpha = focused_col == 1 ? 255 : 180;
    bindings_cell(prim_hdr, bindings_has_device() ? "PRIMARY" : "", prim_x, cell_w);
    bindings_cell(sec_hdr, bindings_has_device() ? "SECONDARY" : "", sec_x, cell_w);

    OptText *clear_mark = bindings_text(live, BIND_CLEAR_MARK_ID);
    s_bindings.prim_x = prim_x;
    s_bindings.sec_x = sec_x;
    s_bindings.cell_w = cell_w;
    s_bindings.clear_w = clear_mark ? widest_label(clear_mark, (const char *const[]){"[X]", NULL}) : 0;
    if (s_bindings.clear_w > cell_w / 2) s_bindings.clear_w = cell_w / 2;
    if (clear_mark) clear_mark->node.flags &= (u16)~NODE_VISIBLE;
    const int focus_row = Menu_GetFocusedElementId() - (OPT_ROW_ID + BIND_FIRST);
    const int marked_row = bindings_clear_mark_row();
    for (int i = 0; i < s_bindings.count; ++i) {
        OptNode *row = find(opt_child(&live->root->node), OPT_ROW_ID + BIND_FIRST + i);
        const int action = s_bindings.actions[i];
        OptNode *name_row = row->kind == KIND_ELEMENT ? row : opt_child(row);
        s_bindings.row_w = row->w;
        bindings_cell(caption_of(name_row), binding_action_label(s_bindings.layout, action), act_x, act_w);
        for (int col = 0; col < NATIVE_SLOTS_PER_DEVICE; ++col) {
            const int slot = s_bindings.cell_slot[i][col];
            const int device = native_bind_slot_device(slot);
            const int enabled = (s_bindings.devices & (1u << device)) != 0;
            OptText *cell = bindings_text(live, col == 0 ? OPT_VALUE_ID + BIND_FIRST + i : BIND_SECOND_ID + i);
            cell->node.alpha = enabled && col == focused_col ? 255 : 180;
            const int is_cap_cell = s_bindings.capturing && action == s_bindings.action && col == focused_col;
            const char *text = is_cap_cell ? countdown : s_bindings.labels[i][col];
            const int cell_x = col == 0 ? prim_x : sec_x;
            /* The hovered bound cell gives its right edge to the [X], and its words or cap keep the rest. */
            const int marked = clear_mark && i == marked_row && col == s_bindings.hover_col;
            bindings_cell(cell, text, cell_x, marked ? cell_w - s_bindings.clear_w : cell_w);
            native_ui_bind_cap_set(cell, s_bindings.cap_ok[i][col] && !is_cap_cell
                                        ? &s_bindings.caps[i][col] : NULL);
            native_ui_bind_focus_set(cell, i == focus_row && col == focused_col, marked ? s_bindings.clear_w : 0);
            if (marked) {
                int x = 0, y = 0;
                bindings_offset_in(&cell->node, opt_parent(&clear_mark->node), &x, &y);
                bindings_cell(clear_mark, "[X]", x + cell_x + cell_w - s_bindings.clear_w, s_bindings.clear_w);
                clear_mark->node.y = (s16)(y + cell->node.y);
                clear_mark->node.h = cell->node.h;
                clear_mark->node.alpha = 255;
                clear_mark->node.flags |= NODE_VISIBLE;
            }
        }
    }

    /* No words under Go Back while a cell waits for its input: the cell counts down by itself. */
    OptText *status = bindings_text(live, BIND_STATUS_ID);
    const char *message = !s_bindings.capturing && *s_bindings.status ? s_bindings.status : "";
    bindings_cell(status, message, OPT_MARGIN, panel_w - 2 * OPT_MARGIN);
}

/* The tab of the player: a guest page turns its widgets, a host page's scene is built again by bindings_draw. */
static void bindings_tab(OptLive *live)
{
    if (live->host) live->sections.current = s_bindings.player;
    else show_section(&live->sections, s_bindings.player);
}

/* The words a host page's scene asks of the page: the category, the headings, the status and each cell. */
static const char *bindings_host_word(OptLive *live, const char *key)
{
    (void)live;
    if (strncmp(key, "b.", 2) != 0) return NULL;
    if (!strcmp(key, "b.cat"))
        return bindings_has_device() ? k_binding_categories[s_bindings.category] : "NO DEVICE ASSIGNED";
    if (!strcmp(key, "b.h0")) return bindings_has_device() ? "PRIMARY" : "";
    if (!strcmp(key, "b.h1")) return bindings_has_device() ? "SECONDARY" : "";
    if (!strcmp(key, "b.status")) return !s_bindings.capturing && *s_bindings.status ? s_bindings.status : "";
    if (!strncmp(key, "b.a.", 4)) {
        const int i = atoi(key + 4);
        return i >= 0 && i < s_bindings.count ? binding_action_label(s_bindings.layout, s_bindings.actions[i]) : NULL;
    }
    if (!strncmp(key, "b.c", 3) && (key[3] == '0' || key[3] == '1') && key[4] == '.') {
        const int col = key[3] - '0', i = atoi(key + 5);
        if (i < 0 || i >= s_bindings.count) return NULL;
        const int capture_cell = s_bindings.capturing && s_bindings.actions[i] == s_bindings.action &&
                                 col == (s_bindings.slot & 1);
        return capture_cell ? s_bindings.countdown : s_bindings.labels[i][col];
    }
    return NULL;
}

enum { BIND_ACT_W = 80, BIND_CELL_W = 58 };

/* The page's own rows: the category selector, the PRIMARY and SECONDARY headings, an action and its two keycap sockets
 * a row, Reset Defaults, Go Back and the status line. */
static int bindings_host_view(const OptPage *page, OptLive *live, MwuiNode *out, int n, int buffer)
{
    out[n++] = (MwuiNode){.kind = MWUI_TABS, .id = OPT_ROW_ID + BIND_CATEGORY, .text_key = "b.cat"};
    if (bindings_has_device()) {
        MwuiNode *head = live->hs.bcell[buffer][BIND_VISIBLE];
        head[0] = (MwuiNode){.kind = MWUI_LABEL, .min_w = BIND_ACT_W};
        head[1] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "b.h0", .min_w = BIND_CELL_W};
        head[2] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "b.h1", .min_w = BIND_CELL_W};
        live->hs.brow[buffer][BIND_VISIBLE] = (MwuiNode){.kind = MWUI_HBOX, .children = head, .child_count = 3};
        out[n++] = live->hs.brow[buffer][BIND_VISIBLE];
        for (int i = 0; i < s_bindings.count && i < BIND_VISIBLE; ++i) {
            snprintf(live->hs.bkey[i][0], sizeof live->hs.bkey[i][0], "b.a.%d", i);
            snprintf(live->hs.bkey[i][1], sizeof live->hs.bkey[i][1], "b.c0.%d", i);
            snprintf(live->hs.bkey[i][2], sizeof live->hs.bkey[i][2], "b.c1.%d", i);
            MwuiNode *cells = live->hs.bcell[buffer][i];
            cells[0] = (MwuiNode){.kind = MWUI_LABEL, .text_key = live->hs.bkey[i][0], .min_w = BIND_ACT_W};
            cells[1] = (MwuiNode){.kind = MWUI_BUTTON, .id = OPT_ROW_ID + BIND_FIRST + i, .skin = MWUI_SKIN_SOCKET,
                                  .text_key = live->hs.bkey[i][1], .min_w = BIND_CELL_W};
            cells[2] = (MwuiNode){.kind = MWUI_BUTTON, .id = BIND_SECOND_ID + i, .skin = MWUI_SKIN_SOCKET,
                                  .text_key = live->hs.bkey[i][2], .min_w = BIND_CELL_W};
            live->hs.brow[buffer][i] = (MwuiNode){.kind = MWUI_HBOX, .children = cells, .child_count = 3};
            out[n++] = live->hs.brow[buffer][i];
        }
        out[n++] = live->hs.rows[BIND_RESET];
    }
    out[n++] = live->hs.rows[page->row_count - 1];
    out[n++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "b.status"};
    return n;
}

static void bindings_create(OptLive *live)
{
    memset(&s_bindings, 0, sizeof s_bindings);
    s_bindings.hover_row = s_bindings.hover_col = -1;
    s_bindings.player = bindings_first_plugged_player(NativeControlOptions_SelectedPlayer());
    NativeControlOptions_SetSelectedPlayer(s_bindings.player);
    s_bindings.layout = native_look_current_scheme(s_bindings.player);
    s_bindings.devices = In_NativeBindingMenuNow(&s_bindings.binds);
    bindings_sync_player_devices();
    In_NativeBindingMenuView(true);
    In_NativeControlPulse(s_bindings.player + 1);
    bindings_category();
    bindings_tab(live);
    bindings_draw(live);
}

static int bindings_can_turn_player(void)
{
    return !s_bindings.capturing && !s_bindings.asking;
}

static void bindings_player_changed(OptLive *live, int player)
{
    if (s_bindings.capturing || s_bindings.asking) return;
    s_bindings.player = player;
    s_bindings.slot = 0;
    s_bindings.hover_row = s_bindings.hover_col = -1;
    NativeControlOptions_SetSelectedPlayer(player);
    s_bindings.layout = native_look_current_scheme(s_bindings.player);
    bindings_sync_player_devices();
    In_NativeControlPulse(s_bindings.player + 1);
    bindings_error("");
    bindings_category();
    bindings_tab(live);
    bindings_draw(live);
}

/* The page hooks that build and lay out the pages of Control Options, Game Options and Trial Input. The shared page code
 * calls them through OptPageHooks and SectionSpec and never tests which page it builds. */
static void bindings_hook_create(const OptPage *page, OptLive *live)
{
    (void)page;
    bindings_create(live);
}

static int bindings_hook_focus_locked(void) { return s_bindings.capturing || s_bindings.asking; }

/* The panel holds an action column and two binding columns: the widest sample of each. */
static int bindings_measure(const OptText *caption, const OptText *value, const OptText *button)
{
    static const char *const k_bind_sample_action[] = {"PREVIOUS WEAPON", "LOOK RIGHT STEP", "WEAPON SELECT", NULL};
    static const char *const k_bind_sample_cell[] = {"RIGHT BRACKET", "LEFT BRACKET", "SECONDARY", "MOUSE RIGHT", NULL};
    (void)button;
    const int aw = caption ? widest_label(caption, k_bind_sample_action) : 84;
    const int cw = value ? widest_label(value, k_bind_sample_cell) : 64;
    return aw + 2 * cw + 2 * OPT_COLUMN_GAP + 2 * OPT_MARGIN;
}

/* Room for the two column headings, the status line, the [X], the cell text of every visible row, and the two Category
 * arrows. */
static size_t bindings_page_room(const OptPage *page, const OptTemplates *templates)
{
    return (BIND_VISIBLE + 4) * node_size(page, templates->text) + 2 * sizeof(OptImage);
}

static void bindings_selector_placed(const OptPage *page, OptNode *panel, OptNode *selector, u8 **room)
{
    if (!room) return;
    OptNode *cat_row = find(opt_child(panel), OPT_ROW_ID + BIND_CATEGORY);
    if (!cat_row) return;
    static const int arrow_ids[2] = {OPT_ARROW_LEFT_ID, OPT_ARROW_RIGHT_ID};
    for (int i = 0; i < 2; ++i) {
        OptNode *arrow = copy_tree(page, opt_selector_arrow_need(selector, arrow_ids[i]), NULL, room);
        arrow->flags |= NODE_VISIBLE;
        put_last(cat_row, arrow);
    }
}

/* The column headings sit above the first binding row, the status line under Back. */
static void bindings_add_nodes(const OptPage *page, OptLive *live, OptRoot *root, OptNode *panel, OptNode **layout,
                               size_t *slots, u8 **room)
{
    const OptLook *look = live->look;
    OptNode *primary = copy_tree(page, need(page, root, look->list_value, KIND_TEXT), NULL, room);
    OptNode *secondary = copy_tree(page, primary, NULL, room);
    primary->id = BIND_PRIMARY_HEADING;
    secondary->id = BIND_SECONDARY_HEADING;
    set_button_caption((OptText *)primary, "PRIMARY", panel->w);
    set_button_caption((OptText *)secondary, "SECONDARY", panel->w);
    put_last(panel, primary);
    put_last(panel, secondary);
    memmove(layout + BIND_FIRST + 1, layout + BIND_FIRST, (*slots - BIND_FIRST) * sizeof *layout);
    layout[BIND_FIRST] = primary;
    ++*slots;
    OptNode *status = copy_tree(page, need(page, root, look->list_value, KIND_TEXT), NULL, room);
    status->id = BIND_STATUS_ID;
    set_button_caption((OptText *)(void *)status, "", panel->w);
    put_last(panel, status);
    /* The [X] the hovered bound cell shows: last on the panel, so it draws over the rows. */
    OptNode *clear_mark = copy_tree(page, need(page, root, look->list_value, KIND_TEXT), NULL, room);
    clear_mark->id = BIND_CLEAR_MARK_ID;
    set_button_caption((OptText *)(void *)clear_mark, "[X]", panel->w);
    clear_mark->flags &= (u16)~NODE_VISIBLE;
    put_last(panel, clear_mark);
}

static OptNode *bindings_after_back(OptNode *panel) { return find(opt_child(panel), BIND_STATUS_ID); }

static int bindings_row_shown(const OptSections *sections, int slot, int current)
{
    (void)current;
    return bindings_row_visible(sections->slots[slot].id);
}

static int bindings_max_rows(const OptSections *sections) { return sections->count; }

/* Selector at the top, one slot per bindings row, spacers up to the busiest tab, Back and the status line. */
static void bindings_section_layout(OptSections *sections, OptNode *selector, OptNode **middle, size_t middle_count,
                                    OptNode *back)
{
    OptNode *children = opt_child(sections->panel);
    OptNode *layout[OPT_ROWS + 4];
    size_t visible = 0;
    layout[visible++] = selector;
    for (size_t i = 0; i < middle_count; ++i) layout[visible++] = middle[i];
    OptNode spacer = {0};
    while (visible < 1 + (size_t)sections->max_rows) layout[visible++] = &spacer;
    layout[visible++] = back;
    if (sections->status_id) {
        OptNode *status = find(children, sections->status_id);
        if (status) layout[visible++] = status;
    }
    options_layout_slots_pad_bg(sections->panel, sections->pattern, sections->stripes, layout, visible,
                                sections->slot_height, 2, OPT_PANEL_PADDING, sections->fade_id);
    const s16 top_y = (s16)(OPT_PANEL_PADDING + (sections->slot_height - selector->h) / 2);
    if (selector->y > top_y) selector->y = top_y;
    OptNode *primary = find(children, BIND_PRIMARY_HEADING);
    OptNode *secondary = find(children, BIND_SECONDARY_HEADING);
    if (primary && secondary) secondary->y = primary->y;
}

/* The input selector's arrowheads. */
static void assign_row_built(const OptPage *page, OptLive *live, OptNode *node, int row,
                             const OptTemplates *templates, OptNode *panel, u8 **room)
{
    (void)templates;
    (void)panel;
    (void)room;
    if (page->rows[row].kind == ROW_ASSIGN && !page->rows[row].caption[0]) attach_assign_arrows(live, node);
}

/* The widgets now own the rows: show and place them again. */
static void assign_hook_create(const OptPage *page, OptLive *live)
{
    if (live->host) { /* a host page has no rows to place: the report is read and shown */
        assign_read(&s_assign.view);
        s_assign.pending = 0;
        s_assign.asked_kind = 0;
        s_assign.press = s_assign.view.press;
        snprintf(s_assign.last_focus, sizeof s_assign.last_focus, "%s", s_assign.view.focus);
        memset(s_assign.text, 0, sizeof s_assign.text);
        live->disabled_rows = 0;
        assign_show(live, live->root);
        return;
    }
    const OptLook *look = live->look;
    OptNode *panel = need(page, live->root, look->panel, KIND_GROUP);
    assign_place(panel, need(page, live->root, look->flicker, KIND_GROUP), live->stripes, NULL, live->root,
                 look->back, look->fade_item);
    assign_show(live, live->root);
}

static void configure_hook_create(const OptPage *page, OptLive *live)
{
    (void)page;
    configure_build(live);
}

static int configure_row_shown(const OptSections *sections, int slot, int current)
{
    (void)sections;
    (void)current;
    return configure_row_visible(slot);
}

static int configure_max_rows(const OptSections *sections)
{
    (void)sections;
    return CONFIGURE_MAX_SLOTS;
}

/* The device row takes the selector's two arrowheads. */
static size_t configure_row_room(const OptPage *page, int row, const OptTemplates *templates)
{
    size_t room = 0;
    if (row == CONFIGURE_DEVICE_ROW) room += 2 * sizeof(OptImage);
    if (row >= CONFIGURE_SLOT_FIRST && templates->slider_bar) {
        if (templates->slider_frame) room += tree_size(page, templates->slider_frame);
        room += node_size(page, templates->slider_bar) + node_size(page, templates->text);
    }
    return room;
}

static void configure_selector_placed(const OptPage *page, OptNode *panel, OptNode *selector, u8 **room)
{
    if (!room) return;
    OptNode *dev_row = find(opt_child(panel), OPT_ROW_ID + CONFIGURE_DEVICE_ROW);
    if (!dev_row) return;
    static const int arrow_ids[2] = {OPT_ARROW_LEFT_ID, OPT_ARROW_RIGHT_ID};
    for (int i = 0; i < 2; ++i) {
        OptNode *arrow = copy_tree(page, opt_selector_arrow_need(selector, arrow_ids[i]), NULL, room);
        arrow->flags |= NODE_VISIBLE;
        put_last(dev_row, arrow);
    }
}

/* Each option row carries a slider bar, its frame and a percent text, hidden until the row shows a slider. */
static void configure_row_built(const OptPage *page, OptLive *live, OptNode *node, int row,
                                const OptTemplates *templates, OptNode *panel, u8 **room)
{
    (void)live;
    if (row < CONFIGURE_SLOT_FIRST || !templates->slider_bar) return;
    OptNode *frame_tpl = templates->slider_frame;
    const int frame_w = frame_tpl ? frame_tpl->w : OPT_SLIDER_WIDTH;
    const int inset_x = frame_tpl ? templates->slider_bar->x - frame_tpl->x : 2;
    const int inset_w = frame_tpl ? frame_tpl->w - templates->slider_bar->w : 4;
    const int slider_x = panel->w - OPT_MARGIN - frame_w;
    int frame_y = 0, frame_h = node->h;
    if (frame_tpl) {
        OptNode *frame = copy_tree(page, frame_tpl, NULL, room);
        frame->id = (s16)(OPT_SLIDER_FRAME_ID + row);
        frame->offset_x = 0;
        frame->x = (s16)slider_x;
        frame->w = (s16)frame_w;
        frame_y = frame->y;
        frame_h = frame->h;
        frame->flags &= (u16)~NODE_VISIBLE;
        put_last(node, frame);
    }
    OptNode *bar = copy_tree(page, templates->slider_bar, NULL, room);
    bar->id = (s16)(OPT_SLIDER_BAR_ID + row);
    bar->offset_x = 0;
    bar->x = (s16)(slider_x + inset_x);
    bar->w = (s16)(frame_w - inset_w);
    bar->flags &= (u16)~NODE_VISIBLE;
    put_last(node, bar);
    OptText *pct = make_slider_text(page, templates->text, node, OPT_SLIDER_TEXT_ID + row,
                                    slider_x, frame_y, frame_w, frame_h, room);
    pct->node.flags &= (u16)~NODE_VISIBLE;
}

/* A game option the build lacks stays listed and cannot be changed. */
static int game_hook_row_locked(const OptRow *row)
{
    if (row->what == DO_FRAG_TAG_BUG) return !mwui_frag_tag_fix_available();
    if (row->what == DO_CENSORED_MODELS) {
        const int censor = mwui_censored_models_capability();
        return censor == CENSORED_NEED_DE || censor == CENSORED_BASE;
    }
    return 0;
}

/* The Bots row shows when bots are available. */
static int game_row_shown(const OptSections *sections, int slot, int current)
{
    if (sections->slots[slot].id == OPT_ROW_ID + GAME_BOT_ROW)
        return sections->slots[slot].section == current && bots_available();
    return sections->slots[slot].section == current;
}


static void bindings_ask_slot(int kind, int slot, int has_replace, int replace_slot, NativeBind bind)
{
    s_bindings.edit = (ControlEdit){
        .kind = kind, .player = s_bindings.player, .action = s_bindings.action,
        .slot = slot, .has_replace = has_replace, .replace_slot = replace_slot, .bind = bind,
    };
    if (!s_bindings.is_pad)
        snprintf(s_bindings.edit.scheme, sizeof s_bindings.edit.scheme, "kbm");
    else if (s_bindings.pad_id[0])
        snprintf(s_bindings.edit.scheme, sizeof s_bindings.edit.scheme, "%s", s_bindings.pad_id);
    options_ask(&s_bindings.edit, DO_CONTROLS);
    s_bindings.asking = 1;
}

static void bindings_ask(int kind, NativeBind bind)
{
    bindings_ask_slot(kind, bindings_focused_slot(), 0, 0, bind);
}

static int bindings_capture_target_slot(const NativeBind *bind, int *out_has_replace, int *out_replace_slot)
{
    *out_has_replace = 0;
    *out_replace_slot = 0;
    if (s_bindings.is_pad) return s_bindings.capture_slot;
    const int new_dev = (bind->kind == NATIVE_BIND_MOUSE_BUTTON || bind->kind == NATIVE_BIND_MOUSE_LOOK)
                            ? NATIVE_DEV_MOUSE
                            : NATIVE_DEV_KEYBOARD;
    const int old_slot = s_bindings.capture_slot;
    if (native_bind_slot_device(old_slot) == new_dev) return old_slot;
    NativePlayerBinds effective;
    native_binds_player_effective(&s_bindings.binds, 0, s_bindings.layout, &effective);
    const int first = new_dev * NATIVE_SLOTS_PER_DEVICE;
    int chosen = -1;
    for (int s = first; s < first + NATIVE_SLOTS_PER_DEVICE; ++s) {
        if (s == s_bindings.capture_other_slot) continue;
        if (effective.slot[s_bindings.action][s].kind == NATIVE_BIND_NONE) {
            chosen = s;
            break;
        }
    }
    if (chosen < 0) {
        for (int s = first; s < first + NATIVE_SLOTS_PER_DEVICE; ++s)
            if (s != s_bindings.capture_other_slot) {
                chosen = s;
                break;
            }
    }
    if (chosen < 0) chosen = first;
    *out_has_replace = 1;
    *out_replace_slot = old_slot;
    return chosen;
}

static int bindings_action_at(int row)
{
    int index = row - BIND_FIRST;
    return index >= 0 && index < s_bindings.count ? s_bindings.actions[index] : -1;
}

static void bindings_select(int row)
{
    int action = bindings_action_at(row);
    if (action >= 0) s_bindings.action = action;
}

static void bindings_frame(OptLive *live)
{
    char error[sizeof s_bindings.status] = "";
    NativeBind bind;
    const int clear = In_NativeBindingMenuTakeClear();
    bindings_sync_player_devices();
    if (!bindings_has_device() || !s_bindings.count) {
        if (s_bindings.capturing) {
            In_NativeBindingMenuCancel();
            s_bindings.capturing = 0;
        }
        s_bindings.player = bindings_first_plugged_player(s_bindings.player);
        s_bindings.slot = 0;
        NativeControlOptions_SetSelectedPlayer(s_bindings.player);
        s_bindings.layout = native_look_current_scheme(s_bindings.player);
        bindings_sync_player_devices();
        bindings_category();
        bindings_tab(live);
    } else if (!live->host) {
        OptNode *selector = find(opt_child(live->sections.panel), SECTION_ROW);
        if (selector) options_set_selector_arrows(selector, section_enabled_count(live->sections.spec) > 1);
    }
    if (s_bindings.capturing) {
        int polled = In_NativeBindingMenuPoll(&bind, error, sizeof error);
        if (polled) {
            s_bindings.capturing = 0;
            if (polled == 1) {
                int has_replace = 0, replace_slot = 0;
                const int target_slot = bindings_capture_target_slot(&bind, &has_replace, &replace_slot);
                bindings_ask_slot(CONTROL_BIND, target_slot, has_replace, replace_slot, bind);
            } else if (polled == BINDING_CAPTURE_EXPIRED) {
                /* Four seconds with no input clear the cell: any player's way to empty or leave a slot. */
                bindings_ask_slot(N64C_CONTROL_CLEAR, s_bindings.capture_slot, 0, 0, (NativeBind){0});
            } else if (error[0]) {
                bindings_error(error);
            }
        }
    } else if (s_bindings.asking) {
        int answer = In_NativeBindingMenuAnswer(error, sizeof error);
        if (answer != N64C_ASK_PENDING) {
            s_bindings.asking = 0;
            if (answer == N64C_ASK_REFUSED) bindings_error(error);
        }
    } else {
        int row = bindings_focus_row(live);
        bindings_select(row);
        if (clear && bindings_has_device() && bindings_action_at(row) >= 0) {
            bindings_error("");
            bindings_ask(N64C_CONTROL_CLEAR, (NativeBind){0});
        }
    }
    s_bindings.devices = In_NativeBindingMenuNow(&s_bindings.binds);
    In_NativeControlPulse(s_bindings.player + 1);
    bindings_draw(live);
}

static void bindings_cancel(OptLive *live)
{
    In_NativeBindingMenuCancel();
    s_bindings.capturing = 0;
    bindings_draw(live);
}

static void bindings_direction(OptLive *live, s32 event, s32 press);

static int bindings_accept(OptLive *live, int row)
{
    if (s_bindings.capturing || s_bindings.asking || live->closing) return 1;
    if (!bindings_has_device()) return row >= BIND_CATEGORY && row <= BIND_RESET;
    if (row == BIND_CATEGORY) {
        bindings_direction(live, EVENT_RIGHT, 1);
        return 1;
    }
    if (row < BIND_FIRST) return row >= BIND_CATEGORY;
    if (row > BIND_RESET) return 0;
    bindings_error("");
    if (row == BIND_RESET) {
        SmXlate_SwitchScreen(OPT_PAGE_BINDINGS_RESET);
        return 1;
    } else if (bindings_action_at(row) >= 0) {
        bindings_select(row);
        s_bindings.capture_slot = bindings_focused_slot();
        s_bindings.capture_other_slot = bindings_other_slot();
        s_bindings.capturing = In_NativeBindingMenuCapture(s_bindings.player, s_bindings.action, s_bindings.capture_slot);
        if (!s_bindings.capturing) bindings_error("CAPTURE UNAVAILABLE");
    }
    bindings_draw(live);
    return 1;
}

static void bindings_direction(OptLive *live, s32 event, s32 press)
{
    if (!bindings_has_device() || s_bindings.capturing || s_bindings.asking || live->closing) {
        MarkMenuEventHandled();
        return;
    }
    if (press != 1) return;
    int row = bindings_focus_row(live);
    bindings_select(row);
    if (event == EVENT_UP || event == EVENT_DOWN) return;
    int step = event == EVENT_LEFT ? -1 : 1;
    if (row == BIND_CATEGORY) {
        do {
            s_bindings.category = (s_bindings.category + step + BIND_CATEGORY_COUNT) % BIND_CATEGORY_COUNT;
        } while (bindings_category_count(s_bindings.layout, s_bindings.category) == 0);
        bindings_category();
        bindings_tab(live);
    } else if (bindings_action_at(row) >= 0) {
        s_bindings.slot = (s_bindings.slot + step + NATIVE_SLOTS_PER_DEVICE) % NATIVE_SLOTS_PER_DEVICE;
    } else {
        return;
    }
    MarkMenuEventHandled();
    SoundElement_PlayFlatSound(3713);
    bindings_error("");
    bindings_draw(live);
}

/* The Options session as the pages see it (In_NativeSettingsStage). It keeps the game's own record (the volume, blood
 * colour and split screen bytes) as it was when the session started, which NO puts back, and which of those settings
 * the player had chosen then. */
static struct {
    int open;
    int value[GAME_SETTINGS];
    unsigned chosen;
} s_session;

static int game_record_read(int setting)
{
    switch (setting) {
    case GAME_MUSIC_VOLUME: return NativeOptions_GetVolume(0);
    case N64C_GAME_SOUND_VOLUME: return NativeOptions_GetVolume(1);
    case GAME_BLOOD_COLOR: return NativeOptions_GetBloodColor();
    default: return NativeOptions_GetTwoPlayerLayout();
    }
}

static void game_record_write(int setting, int value)
{
    switch (setting) {
    case GAME_MUSIC_VOLUME: NativeOptions_RestoreVolume(0, value); break;
    case N64C_GAME_SOUND_VOLUME: NativeOptions_RestoreVolume(1, value); break;
    case GAME_BLOOD_COLOR: NativeOptions_SetBloodColor(value); break;
    default: NativeOptions_SetTwoPlayerLayout(value); break;
    }
}

/* Every Options screen that holds settings stages them while it is open: the first one starts the session. */
static void options_session_stage(void)
{
    if (!s_session.open) {
        MwuiOptions now;
        options_now(&now);
        s_session.chosen = now.game.chosen;
        for (int i = 0; i < GAME_SETTINGS; ++i) s_session.value[i] = game_record_read(i);
        s_session.open = 1;
    }
    In_NativeSettingsStage();
}

/* The window thread served the end of the session. A discard puts the game's own record back as the session found it. */
static void options_session_ended(int end)
{
    if (s_session.open && end == SETTINGS_DISCARD)
        for (int i = 0; i < GAME_SETTINGS; ++i) game_record_write(i, s_session.value[i]);
    s_session.open = 0;
}

int options_session_unchosen(int setting, int value)
{
    return s_session.open && !(s_session.chosen & (1u << setting)) && value == s_session.value[setting];
}

/* GO BACK as it shows whether the settings differ from the saved ones: with an asterisk while they do. */
static void back_show(OptLive *live, int dirty)
{
    if (!live->root || live->back_dirty == dirty) return;
    if (live->host) { /* the scene's Go Back reads the flag for its words */
        live->back_dirty = dirty;
        return;
    }
    OptNode *back = find(opt_child(&live->root->node), live->look->back);
    if (back && back->kind == KIND_BUTTON) back = opt_child(back); /* the game's button wrapper holds the row */
    OptText *caption = back ? caption_of(back) : NULL;
    if (!caption) return;
    options_show_back_caption(caption, back->w, dirty);
    live->back_dirty = dirty;
}

/* APPLY CHANGES? is the standard confirmation page. The screen that asked reads its answer once. */
/* BACK_GONE: the page went back to the screen before it, so it stages nothing more until it is created again. */
enum { BACK_NONE, BACK_SETTLING, BACK_READING, BACK_ASKING, BACK_GONE };
enum { APPLY_WAITING = -2 };
static int s_apply_answer = APPLY_WAITING;
static s32 s_apply_screen = -1; /* the screen that asked, -1 for none: the answer is that screen's */

static void apply_changes_answered(int answer) { s_apply_answer = answer; }

/* The screen that asked APPLY CHANGES? is made again when the question closes (the game replaces a screen it switches
 * away from). Nonzero when screen has an answer of YES or NO waiting: it goes on its way out and takes it. An answer of
 * B is taken here, and the screen made again simply stays open with its changes. */
static int options_apply_waiting(s32 screen)
{
    if (s_apply_screen != screen || s_apply_answer == APPLY_WAITING) return 0;
    if (s_apply_answer == CONFIRM_ANSWER_BACK) {
        s_apply_answer = APPLY_WAITING;
        s_apply_screen = -1;
        return 0;
    }
    return 1;
}

/* Nonzero while screen asked APPLY CHANGES? and the question is open: the screen keeps its session while it waits. */
static int options_apply_open(s32 screen) { return s_apply_screen == screen && s_apply_answer == APPLY_WAITING; }

/* The step's answer: hold the screen, leave it, or stay on it (APPLY CHANGES? was put away with B). */
enum { LEAVE_WAIT, LEAVE_GO, LEAVE_STAY };

static int options_leave_step(OptLeave *leave, int settling, const char *name);

/* The end of the session is posted: a commit saves what differs, a discard puts the saved settings back. */
static int options_leave_end(OptLeave *leave, int end, const char *name)
{
    leave->state = BACK_NONE;
    leave->ending = end;
    fprintf(stderr, "boot-options: %s ends the Options session with a %s\n", name,
            end == SETTINGS_DISCARD ? "discard" : "commit");
    if (end == SETTINGS_DISCARD) In_NativeSettingsDiscard();
    else In_NativeSettingsCommit();
    return options_leave_step(leave, 0, name);
}

/* Go Back (or B) on a screen of the Options session, once a frame. The screen waits for every change it made to be
 * answered (settling) and for a take of the window thread after that, so the settings it reads are the ones in force.
 * Nothing differs from the saved settings: the session ends with a commit, which writes nothing, and the screen leaves.
 * Something differs: APPLY CHANGES? asks. YES ends it with a commit, which saves, and NO with a discard. The screen
 * leaves once the window thread served the end and the settings writer has any save on the disk. */
static int options_leave_step(OptLeave *leave, int settling, const char *name)
{
    unsigned take;
    if (leave->ending) {
        const int answer = In_NativeSettingsAnswer();
        if (answer == N64C_ASK_PENDING) return LEAVE_WAIT;
        if (answer == N64C_ASK_REFUSED) fprintf(stderr, "boot-options: %s could not save settings.json\n", name);
        options_session_ended(leave->ending);
        leave->ending = 0;
        if (!NativeJson_Flush()) fprintf(stderr, "boot-options: %s left with a settings.json save that failed\n", name);
        return LEAVE_GO;
    }
    if (leave->state == BACK_ASKING) {
        const int answer = s_apply_answer;
        if (answer == APPLY_WAITING) return LEAVE_WAIT;
        s_apply_answer = APPLY_WAITING;
        s_apply_screen = -1;
        if (answer == CONFIRM_ANSWER_BACK) {
            leave->state = BACK_NONE;
            return LEAVE_STAY;
        }
        return options_leave_end(leave, answer == CONFIRM_ANSWER_YES ? SETTINGS_COMMIT : SETTINGS_DISCARD,
                                 name);
    }
    if (settling) {
        leave->state = BACK_SETTLING;
        return LEAVE_WAIT;
    }
    if (leave->state != BACK_READING) { /* answered: the take count now, and a later take decides (it may be this one) */
        (void)In_NativeSettingsDirty(&leave->take);
        leave->state = BACK_READING;
    }
    const int dirty = In_NativeSettingsDirty(&take);
    if (take == leave->take) return LEAVE_WAIT;
    if (!dirty) return options_leave_end(leave, SETTINGS_COMMIT, name);
    leave->state = BACK_ASKING;
    s_apply_answer = APPLY_WAITING;
    s_apply_screen = leave->screen;
    fprintf(stderr, "boot-options: %s asks APPLY CHANGES?\n", name);
    /* The frame event that switches is handled, so the screen manager stops walking the screens it is changing. */
    MarkMenuEventHandled();
    SmXlate_SwitchScreen(OPT_PAGE_APPLY_CHANGES);
    return LEAVE_WAIT;
}

/* The seam of a page's view. A page is drawn and driven by guest nodes and widgets today, and a page can instead be a host
 * scene (render/native_ui_scene.h), so the shared page code asks the page, never the game's widgets, for the three things
 * a view answers: whether it has a fade (the panel's opening and closing), what the fade is doing, and which row has the
 * focus. Today every page answers from the guest. */
#include "native_options_host.c"

/* The cartridge's fade modes as a host page's lifecycle states: 1 opening, 2 closing, 3 open, 4 closed. */
static MwuiLifecycle fade_state_of(int mode)
{
    return mode == FADE_OPENING ? MWUI_OPENING : mode == FADE_CLOSING ? MWUI_CLOSING : mode == FADE_CLOSED ? MWUI_CLOSED : MWUI_OPEN;
}

static bool page_fade_present(const OptLive *live)
{
    return live->host || live->fade != NULL;
}

static bool page_fade_is(const OptLive *live, int mode)
{
    if (live->host) return live->view.state == fade_state_of(mode);
    return live->fade && SmpSlider_GetTransitionMode(live->fade) == mode;
}

static void page_fade_start(OptLive *live, int mode)
{
    if (live->host) {
        const int event = mode == FADE_OPENING ? mwui_transition_open(&live->view) : mwui_transition_close(&live->view);
        if (event & MWUI_EVENT_OPEN_SOUND) SoundElement_PlayFlatSound(MWUI_SOUND_OPEN);
        if (event & MWUI_EVENT_CLOSE_SOUND) SoundElement_PlayFlatSound(MWUI_SOUND_CLOSE);
        return;
    }
    if (live->fade) SmpSlider_SetTransitionMode(live->fade, mode);
}

static int page_focused_id(const OptLive *live)
{
    if (live->host) return native_ui_scene_focus();
    return Menu_GetFocusedElementId();
}

/* The create event (the game's Options_CreateOptionsPage): the fade, a widget per row in order, the title. */
static void player_settings_turned(OptLive *live, int player)
{
    NativeControlOptions_SetSelectedPlayer(player);
    const OptPage *page = page_of(OPT_PAGE_PLAYER_SETTINGS);
    if (!page) return;
    MwuiOptions now;
    options_now(&now);
    for (int i = 0; i < page->row_count; ++i)
        if (live->lists[i]) list_show(&page->rows[i], live, i, &now);
}

static s32 page_create(const OptPage *page, OptLive *live)
{
    const OptLook *look = live->look;
    MwuiOptions now;
    int i;
    live->closing = 0;
    live->unseen = 0;
    if (!look) {
        /* A question opens as every page does, with the panel's fade curve (its opening animation and opening sound), and
         * it closes with that curve too (confirm_frame): one opening and one closing sound each, and never a panel that
         * pops on or off with none. */
        confirm_raise(live);
        return 0;
    }
    memset(live->sliders, 0, sizeof live->sliders);
    const int apply_leaving = options_apply_waiting(page->id);
    /* The menu saves only on Go Back: from here each change takes effect in memory and waits for it. */
    if (!apply_leaving) options_session_stage();
    live->leave = (OptLeave){.screen = page->id};
    live->back_dirty = -1;
    options_now(&now);
    /* Recreated only to finish APPLY CHANGES? YES or NO: skip creating a fade widget so no extra open/close
     * sound or transition replays; hide the panel and let page_frame commit/discard and return immediately. */
    if (live->host) {
        /* A host page has no widgets to wrap: its scene goes up, opening on the cartridge's curve with its sound. */
        live->asked = -1;
        live->leaves_to = -1;
        if (apply_leaving) { /* made again under APPLY CHANGES?: YES or NO leaves cleanly without a scene or a fade */
            live->leave.state = BACK_ASKING;
            live->closing = 1;
            live->launch = NULL;
            live->unseen = 1;
        } else {
            host_widgets(page, live, &now);
            if (page->hooks && page->hooks->create) page->hooks->create(page, live);
            host_raise(live);
        }
        return 0;
    }
    live->fade = apply_leaving ? NULL : SmpFade_CreateFadeWidget(look->panel, look->fade_item);
    for (i = 0; i < page->row_count; i++) {
        const OptRow *row = &page->rows[i];
        live->lists[i] = NULL;
        if (row->kind == ROW_BACK) {
            SmpButton_WrapButtonWidget(look->back);
        } else if (row->kind == ROW_OPEN || row->kind == ROW_BINDING_VALUE || row->kind == ROW_BINDING_BUTTON) {
            SmpButton_WrapButtonWidget(OPT_ROW_ID + i);
        } else if (row->kind == ROW_SLIDER) {
            live->sliders[i] = SmpSlider_CreateSliderWidget(OPT_ROW_ID + i, OPT_VALUE_ID + i, slider_max(row));
            slider_show(page, live, i, slider_direct(row) ? row->level_read() : slider_level_of(row, &now));
        } else if (row->kind == ROW_ASSIGN) {
            SmpButton_WrapButtonWidget(OPT_ROW_ID + i); /* the page writes the value text and takes left and right */
        } else {
            live->lists[i] = SmpButton_CreateListWidget(OPT_ROW_ID + i, OPT_VALUE_ID + i);
            live->watch[i] = (OptWatch){page, live, i};
            SmpButton_ObserveList(live->lists[i], list_moved, &live->watch[i]);
            if (row->kind == ROW_FS_GAME || row->kind == ROW_RESOLUTION || windowed_list(row)) {
                u8 empty[] = "";
                for (int j = 0; j < RES_CHOICES; j++) SmpButton_AppendListText(live->lists[i], empty);
            } else {
                const char *const *value;
                for (value = row->values; *value; value++) SmpButton_AppendListText(live->lists[i], (u8 *)(size_t)*value);
            }
            list_show(row, live, i, &now);
        }
    }
    if (live->sections.spec) {
        SmpButton_WrapButtonWidget(SECTION_ROW);
        int initial = live->sections.spec->initial ? live->sections.spec->initial() : 0;
        if (initial < 0 || initial >= live->sections.spec->count) initial = 0;
        show_section(&live->sections, initial);
    }
    if (page->hooks && page->hooks->create) page->hooks->create(page, live);
    if (!apply_leaving) SmpFlicker_CreateFlickerWidget(look->flicker, look->flicker_alpha);
    live->asked = -1;
    live->leaves_to = -1;
    if (apply_leaving) { /* made again under APPLY CHANGES?: YES or NO leaves cleanly without re-fading */
        live->leave.state = BACK_ASKING;
        live->closing = 1;
        live->launch = NULL;
        OptNode *shown = live->root ? find(opt_child(&live->root->node), look->panel) : NULL;
        if (shown) shown->flags &= (u16)~NODE_VISIBLE;
        live->unseen = 1;
    }
    return 0;
}

/* The player moved list i to entry `chosen` (the list widget reports each move: SmpButton_ObserveList). It is asked of
 * the host at once (the host applies it on its next take and stages its save for Go Back), and the row then shows what the host answered
 * (list_follow). A move made while another request is unanswered waits for that answer, so no move is lost and the
 * host is asked one setting at a time. */
static void list_changed(const OptPage *page, OptLive *live, int i, int chosen)
{
    const OptRow *row = &page->rows[i];
    MwuiOptions now;

    if (chosen == live->shown[i]) return;
    /* A plain list asks again over its own unanswered request: the last move is the one request. Every other move
     * waits for the answer in front of it. */
    if (live->asked >= 0 && !(live->asked == i && row->kind == ROW_LIST)) {
        live->waiting |= 1u << i;
        return;
    }
    if (row->kind == ROW_PAK) {
        pak_changed(row, live, i, chosen);
        return;
    }
    if (row->kind == ROW_FS_GAME) {
        /* The mod is saved for the next start (Mods_Select runs once per move). The list shows the mod in force until
         * the save has landed, and list_follow then shows the one saved. */
        const int count = Mods_Count(), current = Mods_Current();
        if (count > 1 && chosen != RES_CURRENT) Mods_Select((current + chosen - RES_CURRENT + count) % count);
        list_show(row, live, i, NULL);
        return;
    }
    options_now(&now);
    if (live->disabled_rows & (1u << i)) {
        list_show(row, live, i, &now);
        return;
    }
    if (row->kind == ROW_RESOLUTION) {
        if (now.display.fullscreen != WIN_WINDOWED) return;
        const OptResolution next = resolution_neighbor(&now.display, chosen - RES_CURRENT);
        now.display.width = next.width;
        now.display.height = next.height;
        options_ask(&now, row->what);
        live->asked = i;
        return;
    }
    if (windowed_list(row)) {
        const int value = long_list_choice(row, live->video_features, live->long_value[i], chosen);
        row->write(&now, value);
    } else {
        row->write(&now, chosen);
    }
    if (!row->what) {
        live->shown[i] = chosen;
        return;
    }
    options_ask(&now, row->what);
    live->asked = i;
    if (windowed_list(row)) list_show(row, live, i, &now);
    else live->shown[i] = chosen;
}

static void list_moved(void *list, int index, void *context)
{
    const OptWatch *watch = context;
    (void)list;
    list_changed(watch->page, watch->live, watch->row, index);
}

/* The player steps list i to its next entry (delta 1) or its last (delta -1), around. The game's list widget reports its
 * own moves to list_moved. A host list has no widget to report, so the step is asked of the page here. */
static void list_step(const OptPage *page, OptLive *live, int i, int delta)
{
    OptList *list = live->lists[i];
    if (!list || list->count < 2) return;
    if (!live->host) {
        if (delta > 0) SmpButton_SelectNextListEntry(list, NULL, NULL, 1);
        return;
    }
    const int next = (list->index + delta + list->count) % list->count;
    list->index = next;
    list_changed(page, live, i, next);
}

/* A list each frame, for what the widget cannot say: the host's answer to the request this list made (the host answers
 * on another thread, at its next take), and a setting that changed behind the page. The row shows the value in force,
 * which is the old one again when the host refused. */
static void list_follow(const OptPage *page, OptLive *live, int i)
{
    const OptRow *row = &page->rows[i];
    MwuiOptions now;
    char error[96];
    int answer = ASK_NONE;

    if (row->kind == ROW_PAK) {
        pak_follow(row, live, i);
        return;
    }
    if (row->kind == ROW_FS_GAME) {
        if (Mods_Current() != live->long_value[i]) list_show(row, live, i, NULL);
        return;
    }
    if (live->asked == i) {
        answer = options_answer(error, sizeof error);
        if (answer != N64C_ASK_PENDING) live->asked = -1;
    }
    options_now(&now);
    if (answer == N64C_ASK_REFUSED) {
        fprintf(stderr, "boot-options: page %s row %s refused: %s\n", page->name, row->caption, error);
        list_show(row, live, i, &now);
        return;
    }
    if (answer == N64C_ASK_PENDING) return;
    if (row->kind == ROW_RESOLUTION) {
        const int windowed = now.display.fullscreen == WIN_WINDOWED;
        if (answer == ASK_APPLIED || windowed != (live->shown[i] == RES_CURRENT) ||
            now.display.width != live->shown_width || now.display.height != live->shown_height)
            list_show(row, live, i, &now);
        return;
    }
    const int shown_value = windowed_list(row) ? live->long_value[i] : live->shown[i];
    /* A list with an extra entry repaints once its request is applied: the entry is only there while it is in force. */
    if (shown_value != row->read(&now) || (answer == ASK_APPLIED && row->other_label))
        list_show(row, live, i, &now);
}

/* The player moved a bar: a game bar is written at once and, when the host archives it, asked for as well. The host's
 * own bar is asked for. A request asks one setting at a time, so a bar moved while another row's request is unanswered
 * waits for that answer. A bar asks again over its own unanswered request: its last level is the one request. */
static void slider_changed(const OptPage *page, OptLive *live, int row, int level)
{
    const OptRow *spec = &page->rows[row];
    const int clamped = slider_clamp(spec, level);
    MwuiOptions now;
    slider_show(page, live, row, clamped);
    if (slider_direct(spec)) {
        spec->level_write(clamped);
        if (!spec->what) return;
    }
    if (live->asked >= 0 && live->asked != row) {
        live->waiting |= 1u << row;
        return;
    }
    options_now(&now);
    if (slider_direct(spec)) options_game_choose(&now, spec->game, clamped);
    else if (slider_options(spec)) spec->options_write(&now, clamped);
    else now.brightness = clamped;
    options_ask(&now, spec->what ? spec->what : DO_BRIGHTNESS);
    live->asked = row;
}

/* The bar follows its setting: a game bar reads the game's state, the host's reads the answer to its request. */
static void slider_follow(const OptPage *page, OptLive *live, int row)
{
    MwuiOptions now;
    char error[96];
    int answer = ASK_NONE;
    if (live->asked == row) {
        answer = options_answer(error, sizeof error);
        if (answer != N64C_ASK_PENDING) live->asked = -1;
    }
    if (answer == N64C_ASK_REFUSED)
        fprintf(stderr, "boot-options: page %s row %s refused: %s\n", page->name, page->rows[row].caption, error);
    if (slider_direct(&page->rows[row])) {
        const int level = slider_clamp(&page->rows[row], page->rows[row].level_read());
        if (level != live->slider_level[row]) slider_show(page, live, row, level);
        return;
    }
    options_now(&now);
    const int level = slider_level_of(&page->rows[row], &now);
    if (answer == N64C_ASK_REFUSED) {
        slider_show(page, live, row, level);
        return;
    }
    if (answer == N64C_ASK_PENDING) return;
    if (level != live->slider_level[row]) slider_show(page, live, row, level);
}

/* The Monitor row's own alpha is read once as the page opens, so ungreying restores the look it was built with. */
static int s_monitor_alpha_known;
static u8 s_monitor_alpha;

static void video_prepare(void)
{
    options_output_prepare();
    s_monitor_alpha_known = 0;
}

/* Each frame the Monitor row follows the display mode in force: greyed and inert while windowed, live in Borderless
 * Window and Fullscreen. Switching mode on this page ungreys it without reopening the page. */
static void video_frame(OptLive *live)
{
    OptNode *node = live->host ? NULL : find(opt_child(&live->root->node), OPT_ROW_ID + OPT_VIDEO_MONITOR);
    if (!node && !live->host) return;
    MwuiOptions now;
    OutputTopology topology;
    options_now(&now);
    options_output_topology(&topology);
    if (live->host) { /* a host page greys the row in its scene: a flag the page reads each tick */
        const unsigned host_bit = 1u << OPT_VIDEO_MONITOR;
        if (options_output_monitor_greyed(&now, &topology)) live->disabled_rows |= host_bit;
        else live->disabled_rows &= ~host_bit;
        return;
    }
    if (!s_monitor_alpha_known) {
        s_monitor_alpha = node->alpha;
        s_monitor_alpha_known = 1;
    }
    const unsigned bit = 1u << OPT_VIDEO_MONITOR;
    if (options_output_monitor_greyed(&now, &topology)) {
        live->disabled_rows |= bit;
        node->flags |= NODE_DISABLED;
        node->alpha = 128;
    } else {
        live->disabled_rows &= ~bit;
        node->flags &= (u16)~NODE_DISABLED;
        node->alpha = s_monitor_alpha;
    }
}

/* Refresh the AUDIO DEVICE list live whenever playback devices are plugged in or unplugged while Sound Options is open. */
static void sound_frame(OptLive *live)
{
    OptList *list = live->lists[OPT_SOUND_DEVICE];
    if (!list || !options_sound_refresh()) return;
    const OptRow *row = &k_sound_output_rows[OPT_SOUND_DEVICE];
    const int max_entries = (int)(sizeof list->entries / sizeof list->entries[0]);
    int count = 0;
    for (; row->values[count] && count < max_entries; ++count)
        snprintf(list->entries[count], sizeof list->entries[count], "%s", row->values[count]);
    list->count = count;
    if (live->asked == OPT_SOUND_DEVICE) {
        if (live->shown[OPT_SOUND_DEVICE] >= count || widget_list_selection(live, list) >= count) {
            live->shown[OPT_SOUND_DEVICE] = 0;
            widget_list_select(live, list, 0);
        }
        return;
    }
    MwuiOptions now;
    options_now(&now);
    int selected = row->read(&now);
    if (selected < 0 || selected >= count) selected = 0;
    live->shown[OPT_SOUND_DEVICE] = selected;
    widget_list_select(live, list, selected);
}

/* Nonzero while a change the page made has no answer yet: a list or bar request, a move that waits behind one, a mod
 * choice not saved yet, or an edit of the page's own (controls, bindings, assignment). */
static int page_settling(const OptPage *page, OptLive *live)
{
    if (live->asked >= 0 || live->waiting || Mods_Saving()) return 1;
    return page->hooks && page->hooks->settling && page->hooks->settling();
}

/* A confirmation that was answered closes its fade, then gives its answer and returns to the screen before it. */
static s32 confirm_frame(const OptPage *page, OptLive *live)
{
    if (s_confirm.live != live) return 0;
    mwui_transition_step(&s_confirm.transition); /* one menu tick of the panel's open or close */
    native_ui_scene_set_open(s_confirm.transition.x, s_confirm.transition.y);
    if (!live->closing || s_confirm.transition.state != MWUI_CLOSED) return 0;
    const int answer = live->confirm_answer;
    live->closing = 0;
    MarkMenuEventHandled();
    if (answer == CONFIRM_ANSWER_YES && page->hooks && page->hooks->confirmed) page->hooks->confirmed();
    if (page->hooks && page->hooks->answered) page->hooks->answered(answer);
    Menu_ReturnToPreviousScreen();
    return 0;
}

void NativeOptions_NoteWhoosh(void)
{
    native_ui_scene_whoosh_note();
}

/* A confirmation takes its answer once: it starts closing and the frame gives the answer when the fade has closed. */
static void confirm_close(OptLive *live, int answer)
{
    if (live->closing) return;
    live->confirm_answer = answer;
    live->closing = 1;
    if (s_confirm.live == live && (mwui_transition_close(&s_confirm.transition) & MWUI_EVENT_CLOSE_SOUND))
        SoundElement_PlayFlatSound(MWUI_SOUND_CLOSE);
}

/* The confirmation's own input: a direction moves the focus between YES and NO and ticks, a press or A answers. */
static void confirm_input(OptLive *live, MwuiInput input, float x, float y)
{
    MwuiAction action;
    if (s_confirm.live != live || live->closing) return;
    if (!native_ui_scene_input(input, x, y, &action)) return;
    if (action.kind == MWUI_ACT_FOCUS) SoundElement_PlayFlatSound(3700);
    if (action.kind == MWUI_ACT_ACTIVATE) confirm_close(live, action.id == CONFIRM_YES ? CONFIRM_ANSWER_YES : CONFIRM_ANSWER_NO);
    if (action.kind == MWUI_ACT_BACK) confirm_close(live, CONFIRM_ANSWER_BACK);
}

/* The pointer over a confirmation, as the game hands it to MENU.c: the page's host scene takes it whole while one is up.
 * Returns 1 when it took the event. (x, y) are fractions of the menu page, which the game page's rectangle puts into
 * the window. */
int NativeOptions_HostPointer(float x, float y, int action)
{
    OptLive *live = s_confirm.live ? s_confirm.live : s_host.live;
    if (!live || live->uses <= 0) return 0;
    const bool question = live == s_confirm.live;
    const OptPage *owner_page = &k_pages[live - s_live];
    const MenuRect page = menu_pointer_rect(POINTER_GAME);
    const float wx = page.width > 0.0f ? page.x + x * page.width : x;
    const float wy = page.height > 0.0f ? page.y + y * page.height : y;
    MwuiInput input;
    switch (action) {
    case POINTER_HOVER: input = MWUI_IN_POINTER_MOVE; break;
    case POINTER_CONFIRM: input = MWUI_IN_POINTER_PRESS; break;
    case POINTER_BACK: input = MWUI_IN_BACK; break;
    case POINTER_WHEEL_UP:
    case POINTER_STEP_UP: input = MWUI_IN_UP; break;
    case POINTER_WHEEL_DOWN:
    case POINTER_STEP_DOWN: input = MWUI_IN_DOWN; break;
    case POINTER_STEP_LEFT: input = MWUI_IN_LEFT; break;
    case POINTER_STEP_RIGHT: input = MWUI_IN_RIGHT; break;
    case POINTER_PRESS:
    case POINTER_DRAG:
    case POINTER_RELEASE: /* a bar's press, drag and release: a confirmation has none */
        if (!question) host_slide(owner_page, live, action, wx, wy);
        return 1;
    default: return 1;
    }
    MwuiAction taken;
    if (!live->closing && native_ui_scene_input_at(input, wx, wy, &taken)) {
        if (taken.kind == MWUI_ACT_FOCUS) SoundElement_PlayFlatSound(3700);
        if (taken.kind == MWUI_ACT_ADJUST && !question) host_adjust(owner_page, live, taken.id, taken.delta);
        if (taken.kind == MWUI_ACT_ACTIVATE) {
            if (question) confirm_close(live, taken.id == CONFIRM_YES ? CONFIRM_ANSWER_YES : CONFIRM_ANSWER_NO);
            else page_accept(owner_page, live);
        }
        if (taken.kind == MWUI_ACT_BACK) {
            if (question) confirm_close(live, CONFIRM_ANSWER_BACK);
            else page_back(owner_page, live);
        }
    }
    return 1;
}

/* The frame event (Frontend_UpdateOptionsPageExit): when the closing fade has ended, go where A or B said. The
 * switch destroys this page, so nothing of it is read afterwards. */
static s32 page_frame(const OptPage *page, OptLive *live)
{
    const int asked = live->asked;
    int i;
    if (!live->look) return confirm_frame(page, live);
    if (live->host) host_tick(live); /* one menu tick of the page's panel */
    if (page->hooks && page->hooks->gate && !page->hooks->gate(live)) return 0;
    /* An open page keeps the session going: a page under one that ended it (YES or NO) starts the next one. */
    if (!live->leave.ending && live->leave.state != BACK_GONE) {
        options_session_stage();
        back_show(live, In_NativeSettingsDirty(NULL));
    }
    if (page->hooks && page->hooks->frame && !live->closing) page->hooks->frame(live);
    if (asked >= 0) {
        if (page->rows[asked].kind == ROW_SLIDER) slider_follow(page, live, asked);
        else list_follow(page, live, asked);
    }
    while (live->asked < 0 && live->waiting) { /* the moves that waited for the answer, one request at a time */
        for (i = 0; !(live->waiting & (1u << i)); i++) {}
        live->waiting &= ~(1u << i);
        if (page->rows[i].kind == ROW_SLIDER && live->sliders[i])
            slider_changed(page, live, i, widget_slider_get(live, live->sliders[i]));
        else
            list_changed(page, live, i, widget_list_selection(live, live->lists[i]));
    }
    for (i = 0; live->asked < 0 && i < page->row_count; i++)
        if (i != asked && live->lists[i]) list_follow(page, live, i);
    for (i = 0; i < page->row_count; i++) {
        if (!live->sliders[i]) continue;
        const int level = widget_slider_get(live, live->sliders[i]);
        if (level != live->slider_level[i]) {
            slider_changed(page, live, i, level);
        } else if (slider_direct(&page->rows[i]) ||
                   (live->asked < 0 && !(live->waiting & (1u << i)) && i != asked)) {
            slider_follow(page, live, i);
        }
    }
    if (live->closing && (live->unseen || !page_fade_present(live) || page_fade_is(live, FADE_CLOSED))) {
        /* Going back, the panel has faded out and the rows are not part of it: they would stay on screen, over the screen
         * the page returns to, for as long as the page waits below. They are out of sight until it leaves or opens
         * again. A page that opens another leaves its root as it is: the page it opens hides it and restores it. */
        if (live->leaves_to == -1 && !live->launch) live->root->node.flags &= (u16)~NODE_VISIBLE;
        /* Every way out leaves only once each change the page made is answered, the ones that waited behind another
         * included. Go Back and B then end the session (options_leave_step) before they leave. */
        if (page_settling(page, live)) return 0;
        if (live->leave.state || live->leave.ending) {
            const int step = options_leave_step(&live->leave, 0, page->name);
            if (step == LEAVE_WAIT) return 0;
            if (step == LEAVE_STAY) { /* the question was put away: the page opens again with its changes */
                live->closing = 0;
                live->root->node.flags |= NODE_VISIBLE;
                page_fade_start(live, FADE_OPENING);
                return 0;
            }
        }
        s32 to = live->leaves_to;
        void (*launch)(void) = live->launch;
        /* A compact parent still receives frame events beneath its child. Consume its switch once. */
        live->closing = 0;
        live->launch = NULL;
        MarkMenuEventHandled();
        if (launch) {
            launch();
        } else if (to == -1) {
            if (live->compact && opens_as_overlay(page, Menu_GetPreviousScreenOwner(0)))
                Random_SetMenuChoiceResult(-1);
            live->leave.state = BACK_GONE;
            Menu_ReturnToPreviousScreen();
        } else {
            SmXlate_SwitchScreenLiteral(to);
        }
    }
    return 0;
}

/* A (Frontend_HandleOptionsPageShortcut): a row that opens a screen or Back starts closing. */
static s32 page_accept(const OptPage *page, OptLive *live)
{
    int i;
    MarkMenuEventHandled();
    if (!live->look) {
        confirm_close(live, native_ui_scene_focus() == CONFIRM_YES ? CONFIRM_ANSWER_YES : CONFIRM_ANSWER_NO);
        return 0;
    }
    if (page_focused_id(live) == SECTION_ROW && live->sections.spec) {
        turn_section(live, EVENT_RIGHT, 1);
        return 0;
    }
    i = row_at(page, live->look, page_focused_id(live));
    if (page->hooks && page->hooks->accept && page->hooks->accept(page, live, i)) return 0;
    if (i >= 0 && !(live->disabled_rows & (1u << i)) && !live->closing) {
        if (live->lists[i]) {
            if (live->lists[i]->count > 1) list_step(page, live, i, 1);
            return 0;
        }
        if (page->rows[i].kind == ROW_SLIDER && live->sliders[i]) {
            const int level = widget_slider_get(live, live->sliders[i]);
            const int max = slider_max(&page->rows[i]);
            const int step = slider_direct(&page->rows[i]) && max >= 20 ? max / 20 : 1;
            widget_slider_set(live, live->sliders[i], level < max ? (level + step > max ? max : level + step) : 0);
            return 0;
        }
    }
    if (i < 0 || (live->disabled_rows & (1u << i)) ||
        (page->rows[i].kind != ROW_OPEN && page->rows[i].kind != ROW_BACK)) return 0;
    if (live->closing) return 0;
    if (page->rows[i].opens == GAME_PAGE_BOTS) {
        if (bots_available()) {
            live->root->node.flags &= ~NODE_VISIBLE;
            SmXlate_SwitchScreen(GAME_PAGE_BOTS);
        }
        return 0;
    }
    s32 target = page->rows[i].opens;
    if (page->rows[i].choose_opens) target = page->rows[i].choose_opens();
    if (page->rows[i].activate) {
        page->rows[i].activate();
        if (!target) return 0;
    }
    live->leaves_to = page->rows[i].kind == ROW_OPEN ? target : -1;
    live->launch = (page->rows[i].kind == ROW_OPEN && !target) ? page->rows[i].launch : NULL;
    live->closing = 1;
    if (page->rows[i].kind == ROW_BACK) live->leave.state = BACK_SETTLING; /* it ends the session on its way out */
    if (page->hooks && page->hooks->pulses_controls) {
        In_NativeControlPulse(0);
        In_NativeAssignPulse(NULL, 0);
    }
    page_fade_start(live, FADE_CLOSING);
    return 0;
}

/* B (Frontend_CloseOptionsPage). */
static s32 page_back(const OptPage *page, OptLive *live)
{
    MarkMenuEventHandled();
    if (!live->look) {
        confirm_close(live, CONFIRM_ANSWER_BACK);
        return 0;
    }
    if (page->hooks && page->hooks->back && page->hooks->back(live)) return 0;
    live->leaves_to = -1;
    live->closing = 1;
    live->leave.state = BACK_SETTLING; /* it ends the session on its way out */
    if (page->hooks && page->hooks->pulses_controls) {
        In_NativeControlPulse(0);
        In_NativeAssignPulse(NULL, 0);
    }
    page_fade_start(live, FADE_CLOSING);
    return 0;
}

/* The destroy event: the widgets free themselves; the nodes go with the last release. */
static s32 page_destroy(const OptPage *page, OptLive *live)
{
    if (page->hooks && page->hooks->destroy) page->hooks->destroy(live);
    confirm_lower(live);
    host_lower(live);
    live->fade = NULL;
    live->host = false;
    memset(&live->view, 0, sizeof live->view);
    memset(live->sliders, 0, sizeof live->sliders);
    live->closing = 0;
    live->unseen = 0;
    live->launch = NULL;
    memset(live->lists, 0, sizeof live->lists);
    live->asked = -1;
    live->waiting = 0;
    live->leave = (OptLeave){.screen = page->id};
    live->back_dirty = -1;
    return 0;
}

static int bindings_hook_accept(const OptPage *page, OptLive *live, int row)
{
    (void)page;
    if (live->host) row = bindings_focus_row(live); /* a secondary cell is not a row of the page: the focus says which */
    return bindings_accept(live, row);
}

static int bindings_hook_back(OptLive *live)
{
    if (!s_bindings.capturing) return 0;
    bindings_cancel(live);
    return 1;
}

static void bindings_hook_destroy(OptLive *live)
{
    (void)live;
    native_ui_bind_cap_clear(); /* cells are torn down here; keep caps intact through the close animation */
    if (s_bindings.capturing) In_NativeBindingMenuCancel();
    In_NativeBindingMenuView(false);
    In_NativeControlPulse(0);
}

static int bindings_hook_value_row(int row)
{
    return row == OPT_ROW_ID + BIND_CATEGORY;
}

/* A binding edit the window thread has not answered. The page's frame hook stops while it closes, so this reads it. */
static int bindings_hook_settling(void)
{
    char error[sizeof s_bindings.status];
    if (!s_bindings.asking) return 0;
    const int answer = In_NativeBindingMenuAnswer(error, sizeof error);
    if (answer == N64C_ASK_PENDING) return 1;
    s_bindings.asking = 0;
    if (answer == N64C_ASK_REFUSED) fprintf(stderr, "boot-options: page bindings refused: %s\n", error);
    return 0;
}

/* The pointer picks a cell by itself: over Primary or Secondary that cell takes the focus (the menu then focuses the
 * row, and a click captures into that cell), and a click on a bound cell's [X] clears that slot with no capture. */
static int bindings_pointer_cell(OptLive *live, int row, float across, int action)
{
    const int index = row - (OPT_ROW_ID + BIND_FIRST);
    const int was_row = s_bindings.hover_row, was_col = s_bindings.hover_col;
    s_bindings.hover_row = s_bindings.hover_col = -1;
    if (s_bindings.capturing || s_bindings.asking || live->closing || !bindings_has_device()) return 0;
    int on_clear = 0;
    const int col = (action == POINTER_HOVER || action == POINTER_CONFIRM)
        ? bindings_cell_at(index, (int)(across * (float)s_bindings.row_w), &on_clear) : -1;
    if (col >= 0) {
        s_bindings.hover_row = index;
        s_bindings.hover_col = col;
        s_bindings.slot = col;
        s_bindings.action = s_bindings.actions[index];
    }
    if (col >= 0 && action == POINTER_CONFIRM && on_clear) {
        bindings_error("");
        bindings_ask_slot(N64C_CONTROL_CLEAR, s_bindings.cell_slot[index][col], 0, 0, (NativeBind){0});
        bindings_draw(live);
        return 1;
    }
    if (s_bindings.hover_row != was_row || s_bindings.hover_col != was_col) bindings_draw(live);
    return 0;
}

/* YES on the reset confirmation: only the bindings page asks it. */
static void bindings_reset_confirmed(void)
{
    if (Menu_GetPreviousScreenOwner(0) == OPT_PAGE_BINDINGS) bindings_ask(CONTROL_RESET, (NativeBind){0});
}

static int assign_hook_accept(const OptPage *page, OptLive *live, int row)
{
    if (row < 0 || page->rows[row].kind != ROW_ASSIGN) return 0;
    assign_direction(live, EVENT_RIGHT, 1);
    return 1;
}

static void assign_hook_destroy(OptLive *live)
{
    (void)live;
    s_assign.pending = 0;
    In_NativeAssignPulse(NULL, 0);
}

static int assign_hook_value_row(int row)
{
    return row == OPT_ROW_ID + ASSIGN_SELECT_ROW || row == OPT_ROW_ID + ASSIGN_PLUG_ROW ||
           row == OPT_ROW_ID + ASSIGN_INPUT_ROW;
}

static int configure_hook_accept(const OptPage *page, OptLive *live, int row)
{
    if (row < 0 || page->rows[row].kind != ROW_ASSIGN) return 0;
    if (!live->closing && configure_edit(live, row, EVENT_RIGHT)) SoundElement_PlayFlatSound(3713); /* a choice flips */
    return 1;
}

static void configure_hook_destroy(OptLive *live)
{
    (void)live;
    s_configure.pending = 0;
    s_configure.identify_pending = 0;
    In_NativeControlPulse(0);
}

static int configure_hook_value_row(int row)
{
    return row == OPT_ROW_ID + CONFIGURE_DEVICE_ROW ||
           (row >= OPT_ROW_ID + CONFIGURE_SLOT_FIRST && row < OPT_ROW_ID + CONFIGURE_BACK_ROW);
}

static int configure_hook_edge_arrows(int row) { return row == OPT_ROW_ID + CONFIGURE_DEVICE_ROW; }

/* The Game page shows once the page before it is the Game page: it stays hidden while it is entered. */
static int game_hook_gate(OptLive *live)
{
    if ((live->root->node.flags & NODE_VISIBLE) || live->closing) return 1; /* a closing page is out of sight, not unentered */
    if (Menu_GetPreviousScreenOwner(-1) != OPT_PAGE_GAME) return 0;
    live->root->node.flags |= NODE_VISIBLE;
    return 1;
}

/* The pages' event dispatcher. As the game's own (Frontend_DispatchOptionsPageEvent, whose five rows all name actor
 * 4, the page's root), it reads the actor only for an event it has a row for and answers only the page's root. */
static s32 page_dispatch(void *actor, s32 event, s32 a, s32 b, s32 c)
{
    const OptPage *page;
    OptLive *live;
    (void)a;
    (void)c;
    if (event != EVENT_CREATE && event != EVENT_FRAME && event != EVENT_DESTROY && event != EVENT_ACCEPT && event != EVENT_BACK &&
        (event < EVENT_UP || event > EVENT_RIGHT)) return 0;
    if (!actor) return 0;
    page = page_of(((const OptNode *)actor)->id);
    if (!page) return 0;
    live = &s_live[page - k_pages];
    if (event >= EVENT_UP && event <= EVENT_RIGHT) {
        if (!live->look) {
            /* A confirmation's focus is its scene's: a press moves it. */
            if (b) confirm_input(live, event == EVENT_UP ? MWUI_IN_UP : event == EVENT_DOWN ? MWUI_IN_DOWN
                                       : event == EVENT_LEFT ? MWUI_IN_LEFT : MWUI_IN_RIGHT, 0.0f, 0.0f);
            return 0;
        }
        if (live->host) {
            /* A host page's focus is its scene's: a press moves it. */
            if (b) host_input(page, live, event == EVENT_UP ? MWUI_IN_UP : event == EVENT_DOWN ? MWUI_IN_DOWN
                                      : event == EVENT_LEFT ? MWUI_IN_LEFT : MWUI_IN_RIGHT, 0.0f, 0.0f);
            return 0;
        }
        if (turn_section(live, event, b)) return 0;
        if (page->hooks && page->hooks->direction) page->hooks->direction(live, event, b);
        return 0;
    }
    switch (event) {
    case EVENT_CREATE: return page_create(page, live);
    case EVENT_FRAME: return page_frame(page, live);
    case EVENT_DESTROY: return page_destroy(page, live);
    case EVENT_ACCEPT: return page_accept(page, live);
    case EVENT_BACK: return page_back(page, live);
    }
    return 0;
}

int NativeOptions_PointerValueRow(int owner, int row)
{
    const OptPage *page = page_of(owner);
    if (row == SECTION_ROW && page_sections(page)) return 1;
    return page && page->hooks && page->hooks->value_row && page->hooks->value_row(row);
}

/* The row of a slider bar the pointer may take now, or NULL. The live page holds its nodes only while it is acquired. */
static OptLive *slider_live(const OptPage *page, int row)
{
    const int index = row - OPT_ROW_ID;
    if (!page || index < 0 || index >= page->row_count || index >= OPT_ROWS) return NULL;
    OptLive *live = &s_live[page - k_pages];
    if (live->uses == 0 || live->closing || !live->root) return NULL;
    if (page->rows[index].kind == ROW_SLIDER) return live->sliders[index] ? live : NULL;
    return page->hooks && page->hooks->slide && page->hooks->slide(live, row, 0.0f, SLIDE_PROBE) ? live : NULL;
}

int NativeOptions_PointerSliderRow(int owner, int row) { return slider_live(page_of(owner), row) != NULL; }

int NativeOptions_PointerSlide(int owner, int row, float across, int press)
{
    const OptPage *page = page_of(owner);
    OptLive *live = slider_live(page, row);
    if (!live) return 0;
    const OptNode *node = find(opt_child(&live->root->node), row);
    if (!node || node->w <= 0) return 0;
    const float x = across * (float)node->w;
    const int index = row - OPT_ROW_ID;
    if (page->rows[index].kind != ROW_SLIDER) return page->hooks->slide(live, row, x, press ? SLIDE_PRESS : SLIDE_DRAG);
    /* A press counts anywhere along the bar's frame, its two border pixels included. The ends clamp. */
    const int frame_x = live->row_value_x[index] > 0 ? live->row_value_x[index] : live->track_x[index] - 2;
    const int frame_w = live->row_value_w[index] > 0 ? live->row_value_w[index] : live->track_w[index] + 4;
    if (press && (x < (float)frame_x || x >= (float)(frame_x + frame_w))) return 0;
    slider_changed(page, live, index,
                   menu_pointer_slide_level(x, (float)live->track_x[index], (float)live->track_w[index],
                                                 slider_max(&page->rows[index])));
    return 1;
}

int NativeOptions_PointerClick(int owner, int row, float across)
{
    /* Page 5 and the Configure device selector place their arrowheads inside the ordinary list's edge zones. */
    const OptPage *page = page_of(owner);
    if ((row == SECTION_ROW || (page && page->hooks && page->hooks->edge_arrows && page->hooks->edge_arrows(row))) &&
        NativeOptions_PointerValueRow(owner, row)) {
        if (across < 0.4f) return POINTER_STEP_LEFT;
        return POINTER_STEP_RIGHT;
    }
    return menu_pointer_value_click(across);
}

int NativeOptions_PointerCell(int owner, int row, float across, int action)
{
    const OptPage *page = page_of(owner);
    if (!page || !page->hooks || !page->hooks->pointer_cell || s_live[page - k_pages].uses == 0) return 0;
    return page->hooks->pointer_cell(&s_live[page - k_pages], row, across, action);
}

int NativeOptions_PointerFocusLocked(int owner)
{
    const OptPage *page = page_of(owner);
    if (!page) return 0;
    const OptLive *live = &s_live[page - k_pages];
    return live->closing || (page->hooks && page->hooks->focus_locked && page->hooks->focus_locked());
}

s32 NativeOptions_IsPage(s32 id) { return page_of(id) != NULL; }

/* The game's options screens (pause, TAB and frontend) run a 3D map preview in the sequence viewport behind them. A
 * full screen page of the Options tree (root, Video, Sound and its output, Player and its submenus, Game) covers that
 * screen, so it holds the viewport hidden while it is up and gives it back when it goes. Overlay pages leave the
 * preview as the game placed it, and so do the main menu pages and the confirmations, which sit on a page that
 * already holds it. */
extern void Cinema_SuspendViewport(void);
extern void Cinema_ResumeViewport(void);
static bool covers_options_preview(const OptPage *page, const OptLive *live)
{
    if (!page->look || live->compact) return false;
    switch (page->id) {
    case OPT_PAGE_ROOT: case OPT_PAGE_VIDEO: case OPT_PAGE_SOUND: case OPT_PAGE_SOUND_OUTPUT: case OPT_PAGE_BINDINGS:
    case OPT_PAGE_CONTROL: case OPT_PAGE_CONTROL_ASSIGN: case OPT_PAGE_PLAYER_SETTINGS: case OPT_PAGE_CONTROL_SETTINGS:
    case OPT_PAGE_GAME:
        return true;
    }
    return false;
}

void NativeOptions_AcquirePage(s32 id)
{
    const OptPage *page = page_of(id);
    OptLive *live;
    s32 parent;
    if (!page) return;
    live = &s_live[page - k_pages];
    if (live->uses++ != 0) return;
    parent = Menu_GetPreviousScreenOwner(-1);
    live->look = page->look;
    live->compact = opens_as_overlay(page, parent);
    live->parent_live = NULL;
    /* A page opened from one of ours that is an overlay is one too, and takes its place: the parent's own record says
     * so, whatever opened the parent. */
    const OptPage *opener = page_of(parent);
    OptLive *above = opener ? &s_live[opener - k_pages] : NULL;
    if (above && above->uses > 0 && above->compact) {
        live->compact = true;
        if (above->root->node.flags & NODE_VISIBLE) {
            live->hidden_parent = &above->root->node;
            live->hidden_owner = above;
            live->parent_live = above;
            above->root->node.flags &= (u16)~NODE_VISIBLE;
            host_suspend(above);
        }
    }
    /* A confirmation shows only its own prompt: hide the asking page's panel (keeping its root visible so the rock
     * backdrop still clears the framebuffer and keeps widescreen rock cover active) until it closes. */
    if (!page->look && !live->hidden_parent) {
        const OptPage *asker_page = page_of(parent);
        OptRoot *asker = Node_GetScreenData(parent);
        const OptLook *asker_look = asker_page
            ? (s_live[asker_page - k_pages].look ? s_live[asker_page - k_pages].look : asker_page->look)
            : NULL;
        OptNode *target = asker && asker_look
            ? find(opt_child(&asker->node), asker_look->panel)
            : NULL;
        if (!target && asker) target = &asker->node;
        if (target && (target->flags & NODE_VISIBLE)) {
            live->hidden_parent = target;
            live->hidden_owner = asker_page ? &s_live[asker_page - k_pages] : NULL;
            target->flags &= (u16)~NODE_VISIBLE;
            host_suspend(live->hidden_owner);
        }
    }
    /* A host page that asked has no guest panel to hide: its scene goes down for the question and comes back after it. */
    if (!page->look && !live->hidden_owner) {
        const OptPage *asker_page = page_of(parent);
        OptLive *asker_live = asker_page ? &s_live[asker_page - k_pages] : NULL;
        if (asker_live && asker_live->host && asker_live->uses > 0) {
            live->hidden_owner = asker_live;
            host_suspend(asker_live);
        }
    }
    live->covers_preview = covers_options_preview(page, live);
    if (live->covers_preview) Cinema_SuspendViewport();
    page_build(page, live);
}

void *NativeOptions_PageData(s32 id)
{
    const OptPage *page = page_of(id);
    return page && s_live[page - k_pages].uses > 0 ? s_live[page - k_pages].root : NULL;
}

void NativeOptions_ReleasePage(s32 id)
{
    const OptPage *page = page_of(id);
    OptLive *live;
    if (!page) return;
    live = &s_live[page - k_pages];
    if (live->uses == 0 || --live->uses > 0) return;
    confirm_lower(live);
    host_lower(live);
    if (live->covers_preview) {
        live->covers_preview = false;
        Cinema_ResumeViewport();
    }
    if (live->hidden_parent) {
        /* APPLY CHANGES? answered YES or NO: the asking page commits/discards and returns straight to its parent menu,
         * so its panel stays hidden instead of flashing back on screen. */
        const int apply_leaving = page->id == OPT_PAGE_APPLY_CHANGES &&
                                  (s_apply_answer == CONFIRM_ANSWER_YES || s_apply_answer == CONFIRM_ANSWER_NO);
        if (!apply_leaving) live->hidden_parent->flags |= NODE_VISIBLE;
        if (!apply_leaving) host_resume(live->hidden_owner); /* a host page's scene comes back with its panel */
        live->hidden_parent = NULL;
        live->hidden_owner = NULL;
    } else if (live->hidden_owner && live->hidden_owner->host) {
        /* The asker was a host page: its scene stays down when the answer sends it away, and comes back for B. */
        const int apply_leaving = page->id == OPT_PAGE_APPLY_CHANGES &&
                                  (s_apply_answer == CONFIRM_ANSWER_YES || s_apply_answer == CONFIRM_ANSWER_NO);
        if (!apply_leaving) host_resume(live->hidden_owner);
        live->hidden_owner = NULL;
    }
    if (live->parent_live) {
        OptLive *parent_live = live->parent_live;
        live->parent_live = NULL;
        /* APPLY CHANGES? leaves parent_live->fade at FADE_CLOSED so parent_live's page_frame enters options_leave_step
         * (clearing closing and opening once on B, or committing/discarding and leaving on YES/NO) with zero stuck state. */
        if (page->id != OPT_PAGE_APPLY_CHANGES && parent_live->uses > 0 && !parent_live->closing &&
            page_fade_is(parent_live, FADE_CLOSED)) {
            page_fade_start(parent_live, FADE_OPENING);
        }
    }
    /* The game releases the asking page after the question opened, so a question that hid its panel must not touch it
     * once it is freed: the page it asks again is made fresh and visible. */
    for (size_t j = 0; j < OPT_PAGES; j++) {
        if (s_live[j].hidden_owner != live) continue;
        s_live[j].hidden_parent = NULL;
        s_live[j].hidden_owner = NULL;
    }
    if (live->sections.archive) {
        Cache_FreeMemory(live->sections.archive);
        live->sections = (OptSections){0};
    }
    confirm_lower(live);
    Cache_FreeMemory(live->root);
    if (live->rows) Cache_FreeMemory(live->rows);
    live->root = NULL;
    live->rows = NULL;
}

void *NativeOptions_PageDispatcher(s32 id)
{
    return page_of(id) ? (void *)(size_t)page_dispatch : NULL;
}

/* The screen a switch to id opens. A game page with a gateway opens our page in its place, except when the switch
 * is a return to a game page already in the stack, or enhanced menus are off. A switch that means the game's own page
 * calls SmXlate_SwitchScreenLiteral and never asks. */
s32 NativeOptions_Gateway(s32 id)
{
    size_t i;
    s32 back, depth;
    if (!mwui_enhanced_menus()) return id;
    for (i = 0; i < sizeof k_gateways / sizeof k_gateways[0]; i++) {
        if (k_gateways[i].game_page != id) continue;
        depth = (s32)Menu_GetScreenStackDepth();
        for (back = -1; back < depth - 1; back++)
            if (Menu_GetPreviousScreenOwner(back) == id) return id;
        return k_gateways[i].page;
    }
    return id;
}

extern void Menu_RefreshExtraOptionLocks(void);

enum { CHEATS_ALL_CHEATS_ROW = 3600, CHEATS_ALL_CHEATS_VAL = 3601,
       CHEATS_ALL_UNLOCKS_ROW = 3602, CHEATS_ALL_UNLOCKS_VAL = 3603 };

static struct {
    void *alloc;
    void *window;
    OptList *lists[2];
    int shown[2];
    int asked;
    unsigned waiting; /* the lists the player moved while a request was unanswered */
    OptImage stripes[OPT_EXTRA_STRIPES];
    int back_dirty;   /* what GO BACK shows: 1 with its asterisk, 0 without, -1 not shown yet */
    OptLeave leave;   /* the closed screen on its way out of the session (NativeOptions_HoldCheatsLeave) */
    int ended;        /* the session's end was served: the screen leaves with nothing more to post */
} s_cheats;
static int s_cheats_list[2] = {0, 1}; /* what each list's observer is given back: which list it is */

/* The player moved cheats list k: it is asked of the host at once, or when the answer to the request before it is in. */
static void cheats_changed(int k, int chosen)
{
    if (chosen == s_cheats.shown[k]) return;
    if (s_cheats.asked >= 0) {
        s_cheats.waiting |= 1u << k;
        return;
    }
    MwuiOptions now;
    options_now(&now);
    if (k == 0) now.enable_all_cheats = chosen;
    else now.enable_all_unlocks = chosen;
    options_ask(&now, k == 0 ? DO_ENABLE_ALL_CHEATS : DO_ENABLE_ALL_UNLOCKS);
    s_cheats.asked = k;
    s_cheats.shown[k] = chosen;
    if (k == 0) Menu_RefreshExtraOptionLocks();
}

static void cheats_moved(void *list, int index, void *context)
{
    (void)list;
    cheats_changed(*(const int *)context, index);
}

static OptNode *opt_unwrap_element(OptNode *node)
{
    if (!node) return NULL;
    OptNode *child = opt_child(node);
    return child && child->kind == KIND_ELEMENT ? child : node;
}

/* A cheats row's caption and value text. The value is the text with the id the cart's table names for it, and the
 * caption is the row's one other text. A row with no named value is a button with its caption alone. */
static void opt_split_cheats_texts(OptNode *row, int value_id, OptText **out_cap, OptText **out_val)
{
    OptNode *inner = opt_unwrap_element(row);
    OptText *cap = NULL;
    OptText *val = NULL;
    for (OptNode *child = opt_child(inner); child; child = opt_next(child)) {
        if (child->kind != KIND_TEXT) continue;
        if (value_id > 0 && child->id == value_id) val = (OptText *)(void *)child;
        else if (!cap) cap = (OptText *)(void *)child;
    }
    *out_cap = cap;
    *out_val = val;
}

/* The rows of the cheats screen the layout orders: the cart's cheats, the port's two, then Credits and Back. */
enum { CHEATS_MAX_ROWS = 4 + 2 + 2 };

void NativeOptions_AttachCheatsRows(void *window)
{
    if (!mwui_enhanced_menus() || !window) return;
    const OptCart *cart = running_cart("cheats screen");
    const OptCheatsIds *ids = cart->cheats;
    OptRoot *root = (OptRoot *)window;
    OptNode *panel = cart_need("cheats screen", cart,opt_child(&root->node), ids->panel);
    OptNode *tpl_outer = cart_need("cheats screen", cart,opt_child(&root->node), ids->cheats[0].row);
    OptNode *container = opt_parent(tpl_outer);
    OptNode *tpl = opt_unwrap_element(tpl_outer);
    const OptPage dummy = {GAME_PAGE_CHEATS, "cheats", NULL, NULL, 0, NULL};
    const size_t one_size = tree_size(&dummy, tpl);
    u8 *at = Cache_AllocateMemory((s32)(2 * one_size));
    if (!at) return;
    s_cheats.alloc = at;
    s_cheats.window = window;
    s_cheats.asked = -1;
    s_cheats.back_dirty = -1;
    s_cheats.leave = (OptLeave){.screen = GAME_PAGE_CHEATS};
    if (options_apply_waiting(GAME_PAGE_CHEATS)) s_cheats.leave.state = BACK_ASKING;
    options_session_stage(); /* the screen's two settings are staged, and leaving it asks APPLY CHANGES? as a page does */

    static const char *const k_extra_caps[2] = {"ENABLE ALL CHEATS:", "ENABLE ALL UNLOCKS:"};
    const int row_ids[2] = {CHEATS_ALL_CHEATS_ROW, CHEATS_ALL_UNLOCKS_ROW};
    const int val_ids[2] = {CHEATS_ALL_CHEATS_VAL, CHEATS_ALL_UNLOCKS_VAL};

    MwuiOptions now;
    options_now(&now);
    const int initial[2] = {now.enable_all_cheats != 0, now.enable_all_unlocks != 0};

    for (int k = 0; k < 2; ++k) {
        OptNode *node = copy_tree(&dummy, tpl, NULL, &at);
        node->id = (s16)row_ids[k];
        if (node->w != panel->w) widen_node_tree(node, node->w, panel->w);
        node->offset_x = 0;
        node->x = 0;
        node->flags |= NODE_VISIBLE | NODE_LINKED;
        node->flags &= (u16)~NODE_DISABLED;
        ((OptElement *)(void *)node)->linked_id = 0;
        OptText *cap = caption_of(node);
        if (cap) opt_set_text(cap, k_extra_caps[k]);
        cart_need("cheats screen", cart,opt_child(node), ids->cheats[0].value)->id = (s16)val_ids[k];
        put_last(container, node);
        s_cheats.lists[k] = SmpButton_CreateListWidget(row_ids[k], val_ids[k]);
        SmpButton_ObserveList(s_cheats.lists[k], cheats_moved, &s_cheats_list[k]);
        SmpButton_AppendListText(s_cheats.lists[k], (u8 *)(size_t)"OFF");
        SmpButton_AppendListText(s_cheats.lists[k], (u8 *)(size_t)"ON");
        s_cheats.shown[k] = initial[k];
        SmpButton_SelectListEntry(s_cheats.lists[k], initial[k]);
    }

    /* Each ordered row with the id of its value text: 0 for a button. */
    OptNode *ordered[CHEATS_MAX_ROWS];
    int value_of[CHEATS_MAX_ROWS];
    size_t count = 0;
    for (size_t i = 0; i < OPT_COUNT(ids->cheats); ++i) {
        value_of[count] = ids->cheats[i].value;
        ordered[count++] = cart_need("cheats screen", cart,opt_child(panel), ids->cheats[i].row);
    }
    for (int k = 0; k < 2; ++k) {
        value_of[count] = val_ids[k];
        ordered[count++] = cart_need("cheats screen", cart,opt_child(panel), row_ids[k]);
    }
    OptNode *enter = cart_need("cheats screen", cart,opt_child(panel), ids->enter);
    value_of[count] = 0;
    ordered[count++] = enter;
    OptNode *back = cart_need("cheats screen", cart,opt_child(panel), ids->back);
    value_of[count] = 0;
    ordered[count++] = back;

    /* The heading is the one child of the rows' container that no row of the table names. */
    OptNode *heading = NULL;
    for (OptNode *c = opt_child(container); c; c = opt_next(c)) {
        size_t named = 0;
        while (named < count && ordered[named] != c) ++named;
        if (named < count) continue;
        if (heading) {
            fprintf(stderr, "boot-options: cheats screen refused: cart %s has two unnamed rows, %d and %d\n",
                    cart->id, heading->id, c->id);
            abort();
        }
        heading = c;
    }
    if (!heading) {
        fprintf(stderr, "boot-options: cheats screen refused: cart %s has no heading row\n", cart->id);
        abort();
    }
    OptNode *wrapper = heading->kind == KIND_TEXT ? NULL : heading;
    if (wrapper) {
        wrapper->offset_x = 0;
        wrapper->offset_y = 0;
        wrapper->x = 0;
        wrapper->w = panel->w;
    }
    OptText *ht = (OptText *)(void *)(wrapper ? opt_child(wrapper) : heading);
    ht->node.offset_x = 0;
    ht->node.x = 0;
    ht->node.w = panel->w;
    ht->node.scale_x = 1.0f;
    ht->align = (u8)((ht->align & ~ALIGN_MASK) | ALIGN_CENTRE);

    /* Normalize every row container to panel width and x=0 so ALL WEAPONS aligns flush left with the other rows.
     * The label and value columns keep the panel padding on both sides, the same space the rows keep above and below. */
    const OptColumnLayout col = options_justify_columns(panel->w, (panel->w - 2 * OPT_PANEL_PADDING) * 2 / 3,
                                                        (panel->w - 2 * OPT_PANEL_PADDING) / 4, OPT_COLUMN_GAP,
                                                        OPT_PANEL_PADDING);
    for (size_t i = 0; i < count; ++i) {
        OptNode *row = ordered[i];
        OptNode *inner = opt_unwrap_element(row);
        if (row->w != panel->w) widen_node_tree(row, row->w, panel->w);
        row->offset_x = 0;
        row->offset_y = 0;
        row->x = 0;
        inner->offset_x = 0;
        inner->offset_y = 0;
        inner->x = 0;
        inner->y = 0;
        inner->w = panel->w;
        OptText *cap = NULL;
        OptText *val = NULL;
        opt_split_cheats_texts(row, value_of[i], &cap, &val);
        if (value_of[i] > 0 && !val) {
            fprintf(stderr, "boot-options: cheats screen refused: cart %s row %d has no value text %d\n", cart->id,
                    row->id, value_of[i]);
            abort();
        }
        if (!val) {
            if (cap) {
                cap->node.offset_x = 0;
                cap->node.offset_y = 0;
                cap->node.x = 0;
                cap->node.y = 0;
                cap->node.w = inner->w;
                cap->node.scale_x = 1.0f;
                cap->align = (u8)((cap->align & ~ALIGN_MASK) | ALIGN_CENTRE);
            }
        } else {
            if (cap) {
                cap->node.offset_x = 0;
                cap->node.offset_y = 0;
                cap->node.x = (s16)col.label_x;
                cap->node.y = 0;
                cap->node.w = (s16)col.label_w;
                cap->node.scale_x = 1.0f;
                cap->align &= (u8)~ALIGN_MASK;
            }
            val->node.offset_x = 0;
            val->node.offset_y = 0;
            val->node.x = (s16)col.value_x;
            val->node.y = 0;
            val->node.w = (s16)col.value_w;
            val->node.scale_x = 1.0f;
            val->align = (u8)((val->align & ~ALIGN_MASK) | ALIGN_RIGHT);
        }
    }

    OptNode *layout[CHEATS_MAX_ROWS + 1];
    size_t layout_count = 0;
    layout[layout_count++] = heading;
    for (size_t i = 0; i < count; ++i) layout[layout_count++] = ordered[i];
    OptNode *pattern = cart_need("cheats screen", cart,opt_child(panel), ids->stripes);
    options_layout_slots_pad_bg(panel, pattern, s_cheats.stripes, layout, layout_count,
                                layout[0]->h > 12 ? layout[0]->h : 12, OPT_ROW_GAP, 12, ids->fade);
    if (container != panel) {
        container->offset_x = 0;
        container->offset_y = 0;
        container->x = 0;
        container->y = 0;
        container->w = panel->w;
        container->h = panel->h;
    }
    link_vertical(ordered, count);
}

/* The answers to the cheats requests, and the moves that waited for them. Nonzero while one is unanswered. */
static int cheats_settling(void)
{
    char error[96];
    if (s_cheats.asked >= 0) {
        const int answer = options_answer(error, sizeof error);
        if (answer != N64C_ASK_PENDING) s_cheats.asked = -1;
    }
    while (s_cheats.asked < 0 && s_cheats.waiting) {
        const int k = (s_cheats.waiting & 1u) ? 0 : 1;
        s_cheats.waiting &= ~(1u << k);
        cheats_changed(k, SmpButton_GetListSelection(s_cheats.lists[k]));
    }
    return s_cheats.asked >= 0 || s_cheats.waiting;
}

/* GO BACK of the Cheats screen shows an asterisk while the settings differ from the saved ones. */
static void cheats_back_show(void)
{
    const int dirty = In_NativeSettingsDirty(NULL);
    if (s_cheats.leave.ending || s_cheats.ended || dirty == s_cheats.back_dirty) return;
    archive_back_show(s_cheats.window, GAME_PAGE_CHEATS, dirty ? options_back_dirty_caption : options_back_caption);
    s_cheats.back_dirty = dirty;
}

/* The cartridge closed the Cheats screen (its Back fade has ended) and would leave it now. As on an Options page, the
 * screen first waits for its changes to be answered and for a take after that. Nothing changed: it leaves. Otherwise it
 * asks APPLY CHANGES?: YES saves, NO puts the saved settings back, and B opens the screen again with its changes kept.
 * Nonzero while the screen must not leave yet. */
int NativeOptions_HoldCheatsLeave(void *fade)
{
    if (!s_cheats.alloc || s_cheats.ended) return 0;
    const int step = options_leave_step(&s_cheats.leave, cheats_settling(), "Cheats");
    if (step == LEAVE_GO) {
        s_cheats.ended = 1;
        return 0;
    }
    if (step == LEAVE_STAY && fade) SmpSlider_SetTransitionMode(fade, FADE_OPENING);
    return 1;
}

void NativeOptions_UpdateCheatsRows(void *fade)
{
    if (!s_cheats.alloc) return;
    /* Made again under an APPLY CHANGES? answer of YES or NO: the screen closes and its hold takes the answer. */
    if (s_cheats.leave.state == BACK_ASKING && !s_cheats.leave.ending && fade) {
        SmpSlider_SetTransitionMode(fade, FADE_CLOSING);
        return;
    }
    MwuiOptions now;
    if (!s_cheats.leave.ending && !s_cheats.ended) options_session_stage();
    cheats_back_show();
    (void)cheats_settling(); /* the moves that waited for an answer are asked one request at a time */
    options_now(&now);
    for (int k = 0; k < 2; ++k) { /* a setting that changed behind the page */
        if (!s_cheats.lists[k]) continue;
        const int current = k == 0 ? (now.enable_all_cheats != 0) : (now.enable_all_unlocks != 0);
        if (s_cheats.asked != k && s_cheats.shown[k] != current) {
            s_cheats.shown[k] = current;
            SmpButton_SelectListEntry(s_cheats.lists[k], current);
            if (k == 0) Menu_RefreshExtraOptionLocks();
        }
    }
}

void NativeOptions_DetachCheatsRows(void)
{
    if (s_cheats.alloc) {
        /* The cartridge closes its screen without waiting for the host. A move still unanswered, or one waiting behind
         * it, is posted as one complete request of both lists as they show: it replaces the unanswered one, so no move
         * is lost. Then the staged changes are committed: the window thread applies the request and saves them all at
         * its next take. A screen that ended the session on its way out (NativeOptions_HoldCheatsLeave) posts nothing. */
        /* A screen that asked APPLY CHANGES? keeps its session while the question is open: the game made it go. */
        const int asking = options_apply_open(GAME_PAGE_CHEATS) || s_cheats.leave.state == BACK_ASKING;
        if (!s_cheats.ended && !asking && (s_cheats.asked >= 0 || s_cheats.waiting)) {
            MwuiOptions now;
            options_now(&now);
            if (s_cheats.lists[0]) now.enable_all_cheats = SmpButton_GetListSelection(s_cheats.lists[0]) != 0;
            if (s_cheats.lists[1]) now.enable_all_unlocks = SmpButton_GetListSelection(s_cheats.lists[1]) != 0;
            options_ask(&now, DO_ENABLE_ALL_CHEATS | DO_ENABLE_ALL_UNLOCKS);
        }
        if (!s_cheats.ended && !asking) {
            In_NativeSettingsCommit();
            options_session_ended(SETTINGS_COMMIT);
        }
        Cache_FreeMemory(s_cheats.alloc);
        memset(&s_cheats, 0, sizeof s_cheats);
        s_cheats.asked = -1;
    }
}

static struct {
    void *alloc;
    OptText *labels[4];
    char text[4][16];
    int count;
} s_sound;

/* The music and effects bytes as the match volume screen (13) opened: the cartridge's own screen writes the bytes, and
 * a level it changed is archived as the player's choice when it closes, as the Sound Options bars archive theirs. */
static struct {
    int open;
    int level[2];
} s_match_volume;

static void match_volume_keep(void)
{
    if (!s_match_volume.open) return;
    s_match_volume.open = 0;
    MwuiOptions now;
    options_now(&now);
    unsigned what = 0;
    for (int which = 0; which < 2; ++which) {
        const int level = NativeOptions_GetVolume(which);
        const int setting = which ? N64C_GAME_SOUND_VOLUME : GAME_MUSIC_VOLUME;
        if (level == s_match_volume.level[which]) continue;
        options_game_choose(&now, setting, level);
        what = DO_GAME_SETTINGS;
    }
    if (what) options_ask(&now, what);
    In_NativeSettingsCommit(); /* the screen is left: the window thread saves after it applies the request */
    options_session_ended(SETTINGS_COMMIT);
}

void NativeOptions_AttachSoundPercentLabels(int screen_id)
{
    options_session_stage();
    s_match_volume.open = 1;
    s_match_volume.level[0] = NativeOptions_GetVolume(0);
    s_match_volume.level[1] = NativeOptions_GetVolume(1);
    if (!mwui_enhanced_menus()) return;
    const OptCart *cart = running_cart("volume labels");
    const OptSoundIds *ids = &cart->sound;
    if (ids->screen != screen_id) {
        fprintf(stderr, "boot-options: screen %d refused: cart %s has no volume rows for it\n", screen_id, cart->id);
        abort();
    }
    const int count = (int)OPT_COUNT(ids->rows);
    OptRoot *root = Node_GetScreenData(screen_id);
    if (!root) return;
    OptText *alloc = Cache_AllocateMemory((s32)((size_t)count * sizeof(OptText)));
    if (!alloc) return;
    memset(&s_sound, 0, sizeof s_sound);
    s_sound.alloc = alloc;
    s_sound.count = count;
    for (int i = 0; i < count; ++i) {
        OptNode *row = find(opt_child(&root->node), ids->rows[i]);
        OptNode *bar = find(opt_child(&root->node), ids->bars[i]);
        OptNode *inner = row ? opt_unwrap_element(row) : NULL;
        OptText *cap = inner ? caption_of(inner) : NULL;
        if (!bar || !cap) {
            fprintf(stderr, "boot-options: screen %d refused: volume row %d or bar %d of cart %s is missing\n",
                    screen_id, ids->rows[i], ids->bars[i], cart->id);
            abort();
        }
        int frame_x = bar->x - 2, frame_y = bar->y - 2, frame_w = bar->w + 4, frame_h = bar->h + 4;
        for (OptNode *c = opt_child(inner); c; c = opt_next(c)) {
            if (c->kind == KIND_GROUP) {
                frame_x = c->x;
                frame_y = c->y;
                frame_w = c->w;
                frame_h = c->h;
                break;
            }
        }
        /* Justify the slider row: label left, slider frame right. */
        const int slider_x = inner->w - OPT_MARGIN - frame_w;
        cap->node.offset_x = 0;
        cap->node.x = OPT_MARGIN;
        cap->node.w = (s16)(slider_x - OPT_MARGIN - OPT_COLUMN_GAP);
        cap->node.scale_x = 1.0f;
        cap->align &= (u8)~ALIGN_MASK;
        for (OptNode *c = opt_child(inner); c; c = opt_next(c)) {
            if (c->kind == KIND_GROUP) {
                c->offset_x = 0;
                c->x = (s16)slider_x;
            }
        }
        bar->offset_x = 0;
        bar->x = (s16)(slider_x + 2);
        frame_x = slider_x;

        OptText *pct = &alloc[i];
        *pct = *cap;
        pct->node.id = (s16)(OPT_SLIDER_TEXT_ID + i);
        opt_set_next(&pct->node, NULL);
        opt_set_child(&pct->node, NULL);
        pct->node.offset_x = 0;
        pct->node.offset_y = 0;
        pct->node.x = (s16)frame_x;
        pct->node.y = (s16)frame_y;
        pct->node.w = (s16)frame_w;
        pct->node.h = (s16)frame_h;
        pct->node.scale_x = 1.0f;
        pct->node.scale_y = 1.0f;
        pct->font = pct->focus_font = pct->off_font = OPT_SLIDER_FONT;
        pct->style = pct->focus_style = pct->off_style = 0;
        pct->align = (u8)(ALIGN_CENTRE | 4);
        pct->string_id = -1;
        snprintf(s_sound.text[i], sizeof s_sound.text[i], "0%%");
        opt_set_text(pct, s_sound.text[i]);
        pct->node.flags |= NODE_VISIBLE | NODE_SLIDER_TEXT;
        put_last(inner, &pct->node);
        s_sound.labels[i] = pct;
    }
}

void NativeOptions_UpdateSoundPercentLabels(const int *values, int count)
{
    if (!s_sound.alloc || !values) return;
    const int n = count < s_sound.count ? count : s_sound.count;
    for (int i = 0; i < n; ++i) {
        if (!s_sound.labels[i]) continue;
        const int v = values[i] < 0 ? 0 : (values[i] > 255 ? 255 : values[i]);
        snprintf(s_sound.text[i], sizeof s_sound.text[i], "%d%%", (v * 100 + 127) / 255);
        opt_set_text(s_sound.labels[i], s_sound.text[i]);
    }
}

void NativeOptions_DetachSoundPercentLabels(void)
{
    match_volume_keep();
    if (s_sound.alloc) {
        Cache_FreeMemory(s_sound.alloc);
        memset(&s_sound, 0, sizeof s_sound);
    }
}

/* The pause menu (screen 1) without Skip Map: the rows the cart's table lists in menu order, less Skip Map, are laid
 * out again in that order. The rows are named by id, never found by their place on the screen. */
void NativeOptions_RemovePauseSkipMap(void *root_ptr)
{
    if (!mwui_enhanced_menus() || !root_ptr) return;
    const OptCart *cart = running_cart("pause menu");
    OptRoot *root = (OptRoot *)root_ptr;
    OptNode *rows[OPT_COUNT(cart->pause_rows)];
    size_t count = 0;
    OptNode *skip = NULL;
    for (size_t i = 0; i < OPT_COUNT(cart->pause_rows); ++i) {
        OptNode *row = find(opt_child(&root->node), cart->pause_rows[i]);
        if (!row) {
            fprintf(stderr, "boot-options: pause menu refused: cart %s has no row %d\n", cart->id, cart->pause_rows[i]);
            abort();
        }
        if (cart->pause_rows[i] == cart->pause_skip) skip = row;
        else rows[count++] = row;
    }
    if (!skip) {
        fprintf(stderr, "boot-options: pause menu refused: cart %s lists no Skip Map row\n", cart->id);
        abort();
    }
    OptNode *panel = opt_parent(skip);
    skip->flags = (u16)((skip->flags | NODE_DISABLED) & ~(NODE_VISIBLE | NODE_LINKED));
    int slot = 0;
    for (size_t i = 0; i < count; ++i)
        if (rows[i]->h > slot) slot = rows[i]->h;
    const int content = (int)count * (slot + OPT_ROW_GAP) - OPT_ROW_GAP;
    const int top = (panel->h - content) / 2;
    for (size_t i = 0; i < count; ++i)
        rows[i]->y = (s16)(top + (int)i * (slot + OPT_ROW_GAP) + (slot - rows[i]->h) / 2);
    link_vertical(rows, count);
    if (opt_node_get(root->focus) == skip) root->focus = opt_node_set(rows[0]);
    fit_pause_panel_backdrop(panel);
}

static OptText *first_text(OptNode *node)
{
    for (OptNode *child = opt_child(node); child; child = opt_next(child)) {
        OptText *deep = child->kind == KIND_TEXT ? (OptText *)(void *)child : first_text(child);
        if (deep) return deep;
    }
    return NULL;
}

/* Writes text into a row's caption, centered across the row and squeezed to the row's width when the glyphs make it
 * wider, so the label never leaves its row at 4:3 or widescreen. */
static void fit_row_caption(OptText *caption, const OptNode *row, const char *text)
{
    const char *const labels[] = {text, NULL};
    opt_set_text(caption, text);
    caption->string_id = -1;
    caption->align = (u8)((caption->align & ~ALIGN_MASK) | ALIGN_CENTRE);
    caption->node.offset_x = 0;
    caption->node.x = 0;
    caption->node.scale_x = 1.0f;
    if (row->w > 0) caption->node.w = row->w;
    const int extent = widest_label(caption, labels);
    if (caption->node.w > 0 && extent > caption->node.w) caption->node.scale_x = (float)caption->node.w / (float)extent;
}

/* The pause menu's Skip Map row in a Quickmatch match: the row reads NEXT MATCH, centered in its own row. The row keeps
 * its id and its place, and every other match leaves the row's string alone. */
void NativeOptions_LabelPauseSkipMap(void *root_ptr, int quickmatch)
{
    if (!quickmatch || !root_ptr) return;
    const OptCart *cart = running_cart("pause menu label");
    OptNode *row = find(opt_child(&((OptRoot *)root_ptr)->node), cart->pause_skip);
    OptText *caption = row ? first_text(row) : NULL;
    if (!caption) {
        fprintf(stderr, "boot-options: pause menu refused: cart %s has no caption in its Skip Map row\n", cart->id);
        abort();
    }
    fit_row_caption(caption, row, "NEXT MATCH");
}

/* The results screen's Next row in a Quickmatch match: its caption and row, kept for the countdown's per second label. */
static struct {
    OptText *caption;
    const OptNode *row;
    char text[NATIVE_QUICK_NEXT_GAME_LABEL_CAPACITY];
} s_results_next;

void NativeOptions_SetQuickmatchResultsLabel(const char *text)
{
    if (!s_results_next.caption || !text) return;
    snprintf(s_results_next.text, sizeof s_results_next.text, "%s", text);
    fit_row_caption(s_results_next.caption, s_results_next.row, s_results_next.text);
}

void NativeOptions_ReleaseQuickmatchResults(void)
{
    /* The caption keeps reading the label until its screen is freed, so only the row is let go. */
    s_results_next.caption = NULL;
    s_results_next.row = NULL;
}

/* Where the Quickmatch results screen's two rows go: side by side on one horizontal row, the pair centered across the
 * parent and the row centered in the band the rows held. The rows keep their widths while the pair and the gap fit the
 * parent with a margin each side, and share the room in proportion to their widths when they do not, so the pair fits a
 * parent of any width. 0 when the parent or a row has no size. */
enum { OPT_RESULTS_MARGIN = 6 };
typedef struct {
    int next_x, quit_x; /* the left edge of each row in the parent */
    int next_y, quit_y; /* the top of each row, each centered on the one row line */
    int next_w, quit_w; /* the width each row takes */
} OptResultsPair;

int options_results_row_plan(int parent_w, int band_top, int band_bottom, int next_w, int next_h, int quit_w,
                             int quit_h, OptResultsPair *out)
{
    if (!out || parent_w <= 0 || next_w <= 0 || next_h <= 0 || quit_w <= 0 || quit_h <= 0) return 0;
    int nw = next_w, qw = quit_w;
    const int room = parent_w - 2 * OPT_RESULTS_MARGIN - OPT_ROW_GAP;
    if (nw + qw > room) {
        if (room < 2) return 0;
        nw = room * next_w / (next_w + quit_w);
        if (nw < 1) nw = 1;
        qw = room - nw;
    }
    const int left = (parent_w - (nw + OPT_ROW_GAP + qw)) / 2;
    const int slot = next_h > quit_h ? next_h : quit_h;
    const int band = band_bottom - band_top;
    const int line = band > slot ? band_top + (band - slot) / 2 : band_top;
    out->next_x = left;
    out->quit_x = left + nw + OPT_ROW_GAP;
    out->next_y = line + (slot - next_h) / 2;
    out->quit_y = line + (slot - quit_h) / 2;
    out->next_w = nw;
    out->quit_w = qw;
    return 1;
}

/* The Quickmatch results screen (screen 17) keeps two rows, Next Match and Quit. Save leaves the screen, Continue reads
 * Next Match, and the two rows sit side by side on one horizontal row, centered across their parent and centered in the
 * band the three rows held (options_results_row_plan). Left and right move between them. Every other mode never calls
 * this. */
void NativeOptions_LayoutQuickmatchResults(void *root_ptr, int next_id, int save_id, int quit_id)
{
    if (!mwui_enhanced_menus() || !root_ptr) return;
    OptRoot *root = (OptRoot *)root_ptr;
    OptNode *next = find(opt_child(&root->node), next_id);
    OptNode *save = find(opt_child(&root->node), save_id);
    OptNode *quit = find(opt_child(&root->node), quit_id);
    if (!next || !save || !quit) {
        fprintf(stderr, "boot-options: results screen refused: no Next Match, Save or Quit row\n");
        abort();
    }
    OptNode *parent = opt_parent(next);
    OptNode *rows[2] = {next, quit};
    int top = next->y, bottom = next->y + next->h;
    OptNode *all[3] = {next, save, quit};
    for (size_t i = 1; i < 3; ++i) {
        if (all[i]->y < top) top = all[i]->y;
        if (all[i]->y + all[i]->h > bottom) bottom = all[i]->y + all[i]->h;
    }
    OptResultsPair pair;
    const int planned = options_results_row_plan(parent->w, top, bottom, next->w, next->h, quit->w, quit->h, &pair);
    save->flags = (u16)((save->flags | NODE_DISABLED) & ~(NODE_VISIBLE | NODE_LINKED));
    if (opt_node_get(root->focus) == save) root->focus = opt_node_set(next);
    if (planned) {
        widen_node_tree(next, next->w, (s16)pair.next_w);
        widen_node_tree(quit, quit->w, (s16)pair.quit_w);
        next->x = (s16)pair.next_x;
        quit->x = (s16)pair.quit_x;
        next->y = (s16)pair.next_y;
        quit->y = (s16)pair.quit_y;
    }
    next->offset_x = 0;
    quit->offset_x = 0;
    OptText *next_caption = button_caption("results screen", next);
    set_button_caption(next_caption, "NEXT GAME (15)", next->w);
    s_results_next.caption = next_caption;
    s_results_next.row = next;
    NativeOptions_SetQuickmatchResultsLabel("NEXT GAME (15)");
    /* Quit keeps its own text, centered across its row the way Next Match is, so the two captions share one center. */
    OptText *quit_caption = button_caption("results screen", quit);
    quit_caption->node.offset_x = 0;
    quit_caption->node.x = 0;
    quit_caption->node.w = quit->w;
    quit_caption->align = (u8)((quit_caption->align & ~ALIGN_MASK) | ALIGN_CENTRE);
    link_vertical(rows, 2);
    OptElement *next_row = (OptElement *)(void *)next, *quit_row = (OptElement *)(void *)quit;
    next_row->links[2] = next_row->links[3] = opt_node_set(quit);
    quit_row->links[2] = quit_row->links[3] = opt_node_set(next);
}
