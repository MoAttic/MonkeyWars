/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The options pages against mocked game menu code and the real settings seam (menu.c with a bound test host):
 * the nodes a page is built of (rows copied from the look's archive page, placed, captioned and linked), the widgets
 * its create event asks the game for, where A and B lead, a list row's request and the host's answer, and the
 * gateway. The mocked archive page has the main options page's ids and row order. */
#define N64C_NATIVE_BINDING_TAKE 1
#define N64C_OPT_HOST_PTRS 1
#include "ui/native_options.c"
#include "render/native_bind_caps.h"
#include "input/native_look_host.h"
#include "gfx/n64c_world_scale.h"
/* Use the engine's archive writer behind the mock accessory host. */
#include "qcommon/com_cvar.c"

static int mod_selection, mod_selects;
int Mods_Count(void) { return 2; }
int Mods_Current(void) { return mod_selection; }
const char *Mods_Name(int i) { return i ? "Arcade" : "Vanilla"; }
void Mods_Select(int i) { mod_selection = i; mod_selects++; }
static bool mod_saving; /* a mod choice the main thread has not saved yet */
bool Mods_Saving(void) { return mod_saving; }

static int fails;
static void check(int ok, const char *name)
{
    if (!ok) fails++;
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
}

/* The page tests step each switch from off to on and back, so each press is a visible change. They start from the
 * options with framerate unlock, vsync and dynamic lighting off. The launch defaults, which have them on, are asserted
 * in shim/tests/test_menu.c launch_defaults_tests. */
static void options_all_off(MwuiOptions *o)
{
    options_default(o);
    o->presentation.unlock = 0;
    o->presentation.vsync = 0;
    o->advanced_video.value[DYNAMIC_LIGHTING] = 0;
}

/* The cinema viewport of the options screens' map preview: holds are counted instead of drawn. */
static int preview_holds, preview_peak, preview_suspends, preview_resumes;
void Cinema_SuspendViewport(void)
{
    preview_suspends++;
    if (++preview_holds > preview_peak) preview_peak = preview_holds;
}
void Cinema_ResumeViewport(void)
{
    preview_resumes++;
    preview_holds--;
}

/* The game's memory: every block is counted, so a page that leaks one shows. */
static int blocks;
void *Cache_AllocateMemory(s32 size)
{
    blocks++;
    return calloc(1, (size_t)size);
}
void Cache_FreeMemory(void *allocation)
{
    blocks--;
    free(allocation);
}

/* The archive: one block per read, the root first, as the game's loader lays a page out. */
static u8 *page_at;
static int reads;
static s32 read_index;
static OptNode *add(OptNode *parent, int kind, int id, size_t size, int x, int y, int w, int h)
{
    OptNode *node = (OptNode *)(void *)page_at, **at;
    page_at += size;
    node->kind = (u16)kind;
    node->id = (s16)id;
    node->flags = NODE_VISIBLE;
    node->x = (s16)x;
    node->y = (s16)y;
    node->w = (s16)w;
    node->h = (s16)h;
    if (parent) {
        node->parent = parent;
        for (at = &parent->child; *at; at = &(*at)->next) {}
        *at = node;
    }
    return node;
}
static OptElement *add_row(OptNode *panel, int id, int y, int caption_x, int value_id, int linked_id)
{
    OptElement *row = (OptElement *)(void *)add(panel, KIND_ELEMENT, id, sizeof(OptElement), 0, y, 195, 11);
    OptText *caption = (OptText *)(void *)add(&row->node, KIND_TEXT, -1, sizeof(OptText), caption_x, 1, 60, 8);
    caption->string_id = 40 + id;
    row->node.flags |= NODE_LINKED;
    row->linked_id = linked_id;
    if (value_id) add(&row->node, KIND_TEXT, value_id, sizeof(OptText), 115, 1, 60, 8);
    add(&row->node, KIND_CHOICE, -1, sizeof(OptChoice), 0, 1, 195, 8);
    return row;
}
static void add_compact_rows(OptRoot *root)
{
    OptNode *panel = &root->node;
    OptElement *rows[] = {
        add_row(panel, 445, 78, 45, 0, 6),
        add_row(panel, 450, 93, 44, 0, 5),
        add_row(panel, 443, 109, 10, 444, 0),
        add_row(panel, k_gateway_compact_us.video, 123, 19, 447, 0),
        add_row(panel, 448, 138, 21, 0, 0),
        add_row(panel, 451, 160, 43, 0, 0),
        add_row(panel, 452, 171, 68, 0, 0)
    };
    int i;

    for (i = 0; i < 7; i++) {
        OptText *cap = caption_of(&rows[i]->node);
        const int is_footer = rows[i]->node.id == 451 || rows[i]->node.id == 452;
        rows[i]->node.x = 93;
        rows[i]->node.w = 180;
        rows[i]->node.h = is_footer ? 8 : 11;
        if (cap) {
            cap->font = is_footer ? 2 : 0;
            cap->focus_font = is_footer ? 2 : 1;
            cap->off_font = is_footer ? 2 : 0;
            cap->node.scale_x = is_footer ? 0.75f : 1.0f;
            cap->node.scale_y = is_footer ? 0.75f : 1.0f;
        }
        rows[i]->links[0] = &rows[(i + 6) % 7]->node;
        rows[i]->links[1] = &rows[(i + 1) % 7]->node;
    }
    add(&rows[4]->node, KIND_GRADIENT, 449, sizeof(OptGradient), 103, 3, 64, 5);
    root->focus = &rows[0]->node;
    root->node.flags |= NODE_OVERLAY;
}

/* 0 = US/EU, 1 = DE (slider on 85/86, no 89/90), 2 = EU-X (panel 79..81, back 92, slider 90/91). */
static int archive_page4_variant = 0;

/* The one cart the game runs, as the boot names it. The pages take their look from it. */
static void run_cart(const char *id)
{
    base_versions_set(&id, &id, 1, 0);
}

/* The Player Options selector as the cartridge lists it: the caption, the right arrowhead, the left, then the choice.
 * The arrowheads carry no id (the archive's 65535), and the caption and row ids are the cart's own. */
static OptNode *add_player_selector(OptNode *panel, const OptSelectorIds *ids)
{
    OptNode *row = add(panel, KIND_ELEMENT, ids->row, sizeof(OptElement), 0, 9, 195, 10);
    row->flags |= NODE_LINKED;
    add(row, KIND_TEXT, ids->label, sizeof(OptText), 69, 0, 79, 10);
    add(row, KIND_IMAGE, -1, sizeof(OptImage), 159, 0, 4, 10);
    add(row, KIND_IMAGE, -1, sizeof(OptImage), 55, 0, 4, 10);
    add(row, KIND_CHOICE, -1, sizeof(OptChoice), 0, 1, 195, 8);
    return row;
}

s32 g_creditsTextDrawingEnabled; /* the game's text language, read when the notice is laid out */

void *Node_ReadArchiveEntryCopy(s32 index)
{
    enum { ROWS = 7 };
    static const int top_down[ROWS] = {4, 5, 6, 3, 1, 2, 0}; /* 87, 88, 89, 85, 81, 83, 80 by their place on the page */
    OptRoot *root = Cache_AllocateMemory(16384);
    OptNode *panel;
    OptElement *rows[ROWS];
    int i;
    reads++;
    read_index = index;
    page_at = (u8 *)root;
    add(NULL, KIND_ROOT, index, sizeof(OptRoot), 0, 0, 284, 222);
    if (index == GAME_PAGE_PLAYER) {
        panel = add(&root->node, KIND_GROUP, 91, sizeof(OptNode), 0, 0, 195, 136);
        add_player_selector(panel, running_cart("test")->selector);
        return root;
    }
    if (index == GAME_PAGE_COMPACT_OPTIONS) {
        add_compact_rows(root);
        return root;
    }
    if (index == GAME_PAGE_TAB_OPTIONS) {
        panel = add(&root->node, KIND_GROUP, 884, sizeof(OptNode), 93, 55, 180, 131);
        OptElement *tab_rows[] = {
            add_row(panel, 887, 0, 45, 0, 6),
            add_row(panel, 892, 15, 44, 0, 5),
            add_row(panel, k_gateway_tab_us.blood, 31, 50, 886, 0),
            add_row(panel, k_gateway_tab_us.video, 45, 19, 889, 0),
            add_row(panel, 890, 60, 21, 0, 0),
            add_row(panel, 896, 74, 35, 0, 0),
            add_row(panel, 893, 93, 63, 0, 0),
            add_row(panel, 894, 106, 72, 0, 0),
            add_row(panel, 895, 119, 68, 0, 0),
        };
        enum { TAB_ROWS = sizeof tab_rows / sizeof tab_rows[0] };
        for (i = 0; i < TAB_ROWS; ++i) {
            OptText *cap = caption_of(&tab_rows[i]->node);
            const int is_footer = tab_rows[i]->node.id == 893 || tab_rows[i]->node.id == 894 || tab_rows[i]->node.id == 895;
            tab_rows[i]->node.w = 180;
            tab_rows[i]->node.h = is_footer ? 8 : 11;
            if (cap) {
                cap->font = is_footer ? 2 : 0;
                cap->focus_font = is_footer ? 2 : 1;
                cap->off_font = is_footer ? 2 : 0;
                cap->node.scale_x = is_footer ? 0.75f : 1.0f;
                cap->node.scale_y = is_footer ? 0.75f : 1.0f;
            }
            tab_rows[i]->links[0] = &tab_rows[(i + TAB_ROWS - 1) % TAB_ROWS]->node;
            tab_rows[i]->links[1] = &tab_rows[(i + 1) % TAB_ROWS]->node;
        }
        root->focus = &tab_rows[6]->node;
        return root;
    }
    if (index == GAME_PAGE_RUMBLE_NOTICE) {
        /* Archive page 25 as the US cart lays it out: the confirm element off the frame and the notice's seven lines,
         * left aligned at the places the cartridge gives them over the setup frame. */
        static const struct { int string, x, y; } lines[] = {
            {827, 14, 0}, {833, 17, 26}, {831, 28, 13}, {832, 20, 39}, {830, 0, 53}, {817, 13, 91}, {811, 38, 105},
        };
        add(&root->node, KIND_ELEMENT, 318, sizeof(OptElement), 300, 0, 32, 32);
        OptNode *group = add(&root->node, KIND_GROUP, -1, sizeof(OptNode), 108, 65, 107, 117);
        for (i = 0; i < (int)(sizeof lines / sizeof *lines); i++) {
            OptText *line = (OptText *)(void *)add(group, KIND_TEXT, -1, sizeof(OptText), lines[i].x, lines[i].y, 69, 12);
            line->string_id = lines[i].string;
        }
        root->node.flags |= NODE_OVERLAY; /* the cartridge lays it over setup, with no focus of its own */
        return root;
    }
    if (index == CONFIRM_ARCHIVE) {
        OptElement *yes = add_row(&root->node, CONFIRM_YES, 105, 5, 0, 0);
        OptElement *no = add_row(&root->node, CONFIRM_NO, 119, 7, 0, 0);
        add(&root->node, KIND_TEXT, -1, sizeof(OptText), 113, 89, 69, 12);
        yes->links[0] = yes->links[1] = &no->node;
        no->links[0] = no->links[1] = &yes->node;
        root->node.flags |= NODE_OVERLAY;
        root->focus = &no->node;
        return root;
    }
    if (archive_page4_variant == 2) {
        add(&root->node, KIND_GRADIENT, -1, sizeof(OptGradient), 0, 0, 284, 222);
        panel = add(&root->node, KIND_GROUP, 79, sizeof(OptNode), 21, 41, 243, 136);
        add(panel, KIND_GRADIENT, -1, sizeof(OptGradient), 0, 0, 243, 136);
        add(panel, KIND_GRADIENT, 80, sizeof(OptGradient), 0, 0, 243, 136);
        OptNode *pattern = add(panel, KIND_GROUP, 81, sizeof(OptNode), 0, 0, 243, 136);
        for (i = 0; i < 136; i += 8)
            add(pattern, KIND_IMAGE, -1, sizeof(OptImage), 0, i, 243, 8);
        OptElement *e82 = add_row(panel, 82, 6, 52, 0, 6);
        OptElement *e83 = add_row(panel, 83, 34, 29, 84, 0);
        OptElement *e85 = add_row(panel, 85, 20, 51, 0, 5);
        OptElement *e86 = add_row(panel, 86, 49, 7, 87, 0);
        OptElement *e88 = add_row(panel, 88, 64, 38, 89, 0);
        OptElement *e90 = add_row(panel, 90, 79, 40, 0, 0);
        e90->node.h = 13;
        add(&e90->node, KIND_GROUP, -1, sizeof(OptNode), 115, 1, 68, 9);
        add(&e90->node, KIND_GRADIENT, 91, sizeof(OptGradient), 117, 3, 64, 5);
        OptElement *e92 = add_row(panel, 92, 116, 74, 0, 0);
        OptElement *e93 = add_row(panel, 93, 95, 38, 94, 0);
        OptElement *eux_rows[8] = {e82, e85, e83, e86, e88, e90, e93, e92};
        for (i = 0; i < 8; i++) {
            eux_rows[i]->links[0] = &eux_rows[(i + 7) % 8]->node;
            eux_rows[i]->links[1] = &eux_rows[(i + 1) % 8]->node;
        }
        root->focus = &e82->node;
        return root;
    }
    add(&root->node, KIND_GRADIENT, -1, sizeof(OptGradient), 0, 0, 284, 222);
    panel = add(&root->node, KIND_GROUP, 77, sizeof(OptNode), 46, 41, 195, 136);
    add(panel, KIND_GRADIENT, -1, sizeof(OptGradient), 0, 0, 195, 136);
    add(panel, KIND_GRADIENT, 78, sizeof(OptGradient), 0, 0, 195, 136);
    OptNode *pattern = add(panel, KIND_GROUP, 79, sizeof(OptNode), 0, 0, 195, 136);
    for (i = 0; i < 136; i += 8)
        add(pattern, KIND_IMAGE, -1, sizeof(OptImage), 0, i, 195, 8);
    rows[0] = add_row(panel, 80, 118, 74, 0, 0);
    rows[1] = add_row(panel, 81, 73, 38, 82, 0);
    if (archive_page4_variant == 1) {
        rows[2] = add_row(panel, 83, 60, 41, 84, 0);
        rows[3] = add_row(panel, 85, 75, 49, 0, 0);
        rows[3]->node.h = 13;
        add(&rows[3]->node, KIND_GROUP, -1, sizeof(OptNode), 115, 3, 68, 9);
        add(&rows[3]->node, KIND_GRADIENT, 86, sizeof(OptGradient), 117, 5, 64, 5);
        rows[4] = add_row(panel, 87, 16, 49, 0, 6);
        rows[5] = add_row(panel, 88, 30, 48, 0, 5);
        static const int de_top_down[ROWS - 1] = {4, 5, 1, 2, 3, 0};
        for (i = 0; i < ROWS - 1; i++) {
            rows[de_top_down[i]]->links[0] = &rows[de_top_down[(i + ROWS - 2) % (ROWS - 1)]]->node;
            rows[de_top_down[i]]->links[1] = &rows[de_top_down[(i + 1) % (ROWS - 1)]]->node;
        }
        root->focus = &rows[4]->node;
        return root;
    }
    rows[2] = add_row(panel, 83, 88, 40, 0, 0);
    rows[2]->node.h = 13; /* The brightness slider is taller than an archive list. */
    add(&rows[2]->node, KIND_GROUP, -1, sizeof(OptNode), 115, 1, 68, 9);
    add(&rows[2]->node, KIND_GRADIENT, 84, sizeof(OptGradient), 117, 3, 64, 5);
    rows[3] = add_row(panel, 85, 58, 7, 86, 0);
    rows[4] = add_row(panel, 87, 15, 52, 0, 6);
    rows[5] = add_row(panel, 88, 29, 51, 0, 5);
    rows[6] = add_row(panel, 89, 43, 29, 90, 0);
    for (i = 0; i < ROWS; i++) {
        rows[top_down[i]]->links[0] = &rows[top_down[(i + ROWS - 1) % ROWS]]->node;
        rows[top_down[i]]->links[1] = &rows[top_down[(i + 1) % ROWS]]->node;
    }
    root->focus = &rows[4]->node;
    return root;
}

/* The game's widgets: each records what the page asked for; a node it is given must be on the open page. */
typedef struct { int mode; } MockFade;
/* The sounds the game would play, in order: the fade widget plays 3703 as it opens and 3702 as it closes
 * (SmpSlider_SetTransitionMode), and the rest is SoundElement_PlayFlatSound. The tick of a focus that moved (3700) is the
 * button and list widgets' own and is covered where the screen manager runs (menu_screen_leave). */
static int sfx_trace[256], sfx_count;
static void sfx_play(s32 sound)
{
    if (sfx_count < (int)(sizeof sfx_trace / sizeof *sfx_trace)) sfx_trace[sfx_count++] = sound;
}
typedef struct {
    OptList widget;
    int row, value, selected, selects;
    SmpButtonListMoved moved; /* the page's observer: told when the player moves the list */
    void *context;
    OptLive *host_live; /* a shadow of a host page's list: the player's move goes to the page as the widget would */
    int host_row;
} MockList;
typedef struct { int row, bar, max, value; } MockSlider;
static MockSlider slider, slider_extra; /* the first and the second slider a page creates */
static int sliders_made;
static int blood_color, two_player_layout, controller_mode;
static int bot_seats[8];
static int quickmatchs, quickmatch_humans;
void Frontend_StartQuickmatchPlayers(int humans) { ++quickmatchs; quickmatch_humans = humans; }
void Frontend_StartQuickmatch(void) { Frontend_StartQuickmatchPlayers(1); }
void Frontend_PrepareCustomGame(void) { controller_mode = 0; }
void Frontend_PrepareOnePlayerTrials(void) { controller_mode = 1; }
void Frontend_PrepareTwoPlayerTrials(void) { controller_mode = 2; }
static unsigned connected_ports;
s32 Control_IsControllerConnected(s32 port) { return (connected_ports >> port) & 1; }
int NativeOptions_GetBloodColor(void) { return blood_color; }
void NativeOptions_SetBloodColor(int value) { blood_color = value; }
int NativeOptions_GetTwoPlayerLayout(void) { return two_player_layout; }
void NativeOptions_SetTwoPlayerLayout(int value) { two_player_layout = value; }
int NativeOptions_GameMode(void) { return controller_mode; }
int NativeOptions_IsBotSeated(int slot) { return bot_seats[slot]; }
static int pause_loadout_portrait = -1;
static int pause_loadout_weapons[5];
static int pause_loadout_count;
int NativeOptions_GetPauseLoadout(int *portrait_out, int *weapons_out, int max_weapons)
{
    if (portrait_out) *portrait_out = pause_loadout_portrait;
    int n = pause_loadout_count < max_weapons ? pause_loadout_count : max_weapons;
    if (n < 0) n = 0;
    for (int i = 0; i < n; ++i)
        if (weapons_out) weapons_out[i] = pause_loadout_weapons[i];
    return n;
}
static s32 owner; /* the open screen */
static OptRoot *gateway_root;
void *Node_GetScreenData(s32 id)
{
    if (gateway_root && gateway_root->node.id == id) return gateway_root;
    return NativeOptions_PageData(id);
}
static MockFade fade;
static MockList lists[OPT_ROWS];
static int fade_frame, fade_item, flicker_group, flicker_alpha, list_count, wrapped[2 * OPT_ROWS], wrap_count;

/* The mock pages need far fewer nodes. A malformed tree must fail during lookup. */
static OptNode *find_fixture_node(OptNode *node, int id, unsigned *remaining)
{
    for (; node; node = node->next) {
        if (*remaining == 0) {
            fprintf(stderr, "FAIL widget lookup for %d exceeded the mock page's node limit\n", id);
            exit(EXIT_FAILURE);
        }
        --*remaining;
        if (node->id == id) return node;
        OptNode *child = find_fixture_node(node->child, id, remaining);
        if (child) return child;
    }
    return NULL;
}

static OptNode *on_page(int id)
{
    OptRoot *root = Node_GetScreenData(owner);
    unsigned remaining = 1024;
    return root ? find_fixture_node(root->node.child, id, &remaining) : NULL;
}
static int placed(int id) { return on_page(id) ? id : -1; }
void *SmpFade_CreateFadeWidget(s32 frame, s32 item)
{
    fade_frame = placed(frame);
    fade_item = placed(item);
    fade.mode = 3;
    sfx_play(3703); /* the real widget starts in mode 1, which is the opening sound */
    return &fade;
}
void *SmpFlicker_CreateFlickerWidget(s32 group, s32 alpha)
{
    flicker_group = placed(group);
    flicker_alpha = alpha;
    return &flicker_group;
}
/* Node_ReplaceNodeRefs: every linked node of the tree that names one node in a link names another, and so does a
 * screen root's focus. */
static void replace_node_refs(OptNode *node, const OptNode *from, const OptNode *to)
{
    for (; node; node = opt_next(node)) {
        replace_node_refs(opt_child(node), from, to);
        if (node->kind == KIND_ROOT && opt_node_get(((OptRoot *)(void *)node)->focus) == from)
            ((OptRoot *)(void *)node)->focus = opt_node_set(to);
        if (!(node->flags & NODE_LINKED)) continue;
        OptElement *element = (OptElement *)(void *)node;
        for (size_t i = 0; i < sizeof element->links / sizeof *element->links; ++i)
            if (opt_node_get(element->links[i]) == from) element->links[i] = opt_node_set(to);
    }
}

void SmpButton_WrapButtonWidget(s32 row) { wrapped[wrap_count++] = placed(row); }

/* The game's own SmpButton_WrapButtonWidget on a row of the open screen, for the wraps the game makes before it calls
 * the port: a KIND_BUTTON record copies the row's header and links, takes its place among its siblings, holds the row
 * as its one child, and every link to the row names it. The row's id becomes -1, so a lookup by the id finds the
 * wrapper. */
static OptElement button_wrappers[32];
static size_t button_wrapper_count;
static void game_wraps_button(int row)
{
    OptNode *source = on_page(row);
    if (!source) {
        fprintf(stderr, "FAIL the game wraps row %d, which the screen lacks (page %d)\n", row, (int)owner);
        exit(EXIT_FAILURE);
    }
    if (button_wrapper_count == sizeof button_wrappers / sizeof *button_wrappers) {
        fprintf(stderr, "FAIL the mock button wrappers are all used\n");
        exit(EXIT_FAILURE);
    }
    OptElement *wrapper = &button_wrappers[button_wrapper_count++];
    *wrapper = *(OptElement *)(void *)source;
    wrapper->node.kind = KIND_BUTTON;
    opt_set_child(&wrapper->node, source);
    OptNode *parent = opt_parent(source);
    OptNodePtr *at = &parent->child;
    while (opt_node_get(*at) != source) at = &opt_node_get(*at)->next;
    *at = opt_node_set(&wrapper->node);
    opt_set_next(source, NULL);
    opt_set_parent(source, &wrapper->node);
    source->id = -1;
    replace_node_refs(&((OptRoot *)Node_GetScreenData(owner))->node, source, &wrapper->node);
}
void *SmpButton_CreateListWidget(s32 row, s32 value)
{
    MockList *list = &lists[list_count++];
    memset(list, 0, sizeof *list);
    list->row = placed(row);
    list->value = placed(value);
    return &list->widget;
}
void SmpButton_AppendListText(void *list, u8 *text)
{
    MockList *l = list;
    snprintf(l->widget.entries[l->widget.count++], sizeof l->widget.entries[0], "%s", (const char *)text);
}
void SmpButton_SelectListEntry(void *list, s32 index)
{
    MockList *l = list;
    l->selected = index;
    l->selects++;
}
static int selection_reads; /* how often the page read a list widget's selection */
s32 SmpButton_GetListSelection(void *list)
{
    selection_reads++;
    return ((MockList *)list)->selected;
}
void SmpButton_ObserveList(void *list, SmpButtonListMoved moved, void *context)
{
    MockList *l = list;
    l->moved = moved;
    l->context = context;
}
/* The player moves the list widget: it shows the entry and tells its observer, as the game's left, right and click do. */
static void host_shadow_sync_for(OptLive *live);
static void player_moves(MockList *l, int index)
{
    l->selected = index;
    if (l->host_live) { /* a host list has no widget to report its move: the page is told as the widget would tell it */
        OptList *list = l->host_live->lists[l->host_row];
        list->index = index;
        list_changed(&k_pages[l->host_live - s_live], l->host_live, l->host_row, index);
        host_shadow_sync_for(l->host_live);
        return;
    }
    if (l->moved) l->moved(&l->widget, index, l->context);
}
s32 SmpButton_SelectNextListEntry(void *list, void *second, void *third, s32 active)
{
    MockList *l = list;
    (void)second, (void)third;
    if (active == 1) player_moves(l, (l->selected + 1) % l->widget.count);    return 0;
}
void *SmpSlider_CreateSliderWidget(s32 row, s32 bar, s32 maximum)
{
    MockSlider *made = sliders_made++ == 0 ? &slider : &slider_extra;
    *made = (MockSlider){placed(row), placed(bar), maximum, 0};
    return made;
}
/* The game's saved music (0) and sound effects (1) volume bytes, and how often the page wrote each. */
static int volume[2], volume_writes[2];
int NativeOptions_GetVolume(int which) { return volume[which]; }
void NativeOptions_SetVolume(int which, int value)
{
    volume[which] = value;
    volume_writes[which]++;
}
/* A start or a Controller Pak load puts a saved byte back without the page's live write. */
void NativeOptions_RestoreVolume(int which, int value) { volume[which] = value; }
void SmpSlider_SetSliderItem(void *widget, s32 value) { ((MockSlider *)widget)->value = value; }
s32 SmpSlider_GetSliderItem(void *widget) { return ((MockSlider *)widget)->value; }
void SmpSlider_SetTransitionMode(void *widget, s32 mode)
{
    ((MockFade *)widget)->mode = mode;
    if (mode == FADE_OPENING) sfx_play(3703);
    else if (mode == FADE_CLOSING) sfx_play(3702);
}
s32 SmpSlider_GetTransitionMode(void *widget) { return ((MockFade *)widget)->mode; }

static int glyph_width = 5; /* the width of one glyph, widened by the test of the assign names */
s32 Node_MeasureTextPrefix(s32 font, u8 *text, s32 length) { return glyph_width * length - 1; }
/* The menu strings page 25's lines name, as the US cart holds them. */
char *Node_GetStringByIndex(s32 id)
{
    switch (id) {
    case 827: return "THIS GAME IS RUMBLE";
    case 831: return "pAK COMpaTIBLE.";
    case 833: return "PLEASE INSERT YOUR";
    case 832: return "RUMBLE pAK NOW IF";
    case 830: return "YOU WISH TO PLAY WITH IT.";
    case 817: return "PRESS THE 'A' BUTTON";
    case 811: return "TO CONTINUE";
    }
    return "";
}
s16 Node_GetFontLetterSpacing(s32 font) { return 1; }
bool CL_ResolutionValidate(const char *name, const char *value)
{
    return (!strcmp(name, "r_windowWidth") || !strcmp(name, "r_windowHeight")) &&
           value[0] >= '1' && value[0] <= '9' && value[strspn(value, "0123456789")] == '\0';
}

/* The screen manager: the stack of owners, and a switch that asks the gateway first, as SmXlate_SwitchScreen does. */
static int handled, returns, switches, literal_switches, depth;
static s32 switch_asked, switch_opened, return_to, choice, ready, stack[8];
static s16 focused;
static int selected_player;
int NativeControlOptions_SelectedPlayer(void) { return selected_player; }
void NativeControlOptions_SetSelectedPlayer(int player)
{
    if (player >= 0 && player < 4) selected_player = player;
}
static int pulse_player;
void In_NativeControlPulse(int player) { pulse_player = player; }
static struct {
    N64cControlSettings current;
    N64cControlSettings pending;
    int asks, answer;
    const char *error;
} cfg_host;
static void cfg_host_defaults(void)
{
    memset(&cfg_host, 0, sizeof cfg_host);
    cfg_host.current.auto_assign = 1;
    cfg_host.current.kbm_player = N64C_CTL_UNSET;
    cfg_host.current.mouse = (N64cMouseSettings){80, 100, 0, 1, 0, 30, 0};
    cfg_host.current.keyboard = (NativeKeyboardSettings){0, 50, 0, 0, 8, 0, 1};
    cfg_host.current.gamepad_default = (N64cGamepadSettings){16, 100, 0, 0, 0, 24, 16, 0, 0, 24, 0, 0, 50, 0, 1, 100};
    cfg_host.answer = ASK_NONE;
}
void In_NativeControlSettingsNow(N64cControlSettings *out) { *out = cfg_host.current; }
void In_NativeControlSettingsAsk(const N64cControlSettings *requested)
{
    cfg_host.asks++;
    cfg_host.pending = *requested;
    cfg_host.answer = N64C_ASK_PENDING;
}
int In_NativeControlSettingsAnswer(char *error, size_t capacity)
{
    if (error && capacity)
        snprintf(error, capacity, "%s", cfg_host.answer == N64C_ASK_REFUSED && cfg_host.error ? cfg_host.error : "");
    return cfg_host.answer;
}
/* The assign mailbox of the window thread: the report it makes, and an edit it answers on the next read. */
static struct {
    AssignView view;
    int asks, kind, player, answer;
    char id[ASSIGNVIEW_ID];
    char pulse_id[ASSIGNVIEW_ID];
    int pulse_calls, pulse_player, saves;
} assign_host;
void In_NativeAssignNow(AssignView *view) { *view = assign_host.view; }
void In_NativeAssignAsk(int kind, const char *id, int player)
{
    assign_host.asks++;
    assign_host.kind = kind;
    assign_host.player = player;
    snprintf(assign_host.id, sizeof assign_host.id, "%s", id);
    assign_host.answer = N64C_ASK_PENDING;
}
int In_NativeAssignAnswer(char *error, size_t capacity)
{
    if (error && capacity) snprintf(error, capacity, "%s", assign_host.answer == N64C_ASK_REFUSED ? "refused" : "");
    return assign_host.answer;
}
/* The Options session: pages stage while open, GO BACK reads whether the settings differ from the saved ones, and Go
 * Back ends the session with a commit or a discard, which the window thread answers. Each read of dirty is a take. */
static struct {
    int stages, commits, discards, answer, dirty;
    unsigned takes;
    bool hold; /* the window thread has not served the end yet */
} commit_host;
void In_NativeSettingsStage(void) { commit_host.stages++; }
int In_NativeSettingsDirty(unsigned *serial)
{
    if (serial) *serial = ++commit_host.takes;
    return commit_host.dirty;
}
void In_NativeSettingsCommit(void)
{
    commit_host.commits++;
    commit_host.answer = commit_host.hold ? N64C_ASK_PENDING : ASK_APPLIED;
}
void In_NativeSettingsDiscard(void)
{
    commit_host.discards++;
    commit_host.dirty = 0;
    commit_host.answer = commit_host.hold ? N64C_ASK_PENDING : ASK_APPLIED;
}
int In_NativeSettingsAnswer(void) { return commit_host.answer; }
void In_NativeAssignPulse(const char *id, int player)
{
    assign_host.pulse_calls++;
    snprintf(assign_host.pulse_id, sizeof assign_host.pulse_id, "%s", id ? id : "");
    assign_host.pulse_player = player;
}
void Widget_SetWidgetFlag08(void *node, int visible)
{
    OptNode *n = node;
    if (visible) n->flags |= NODE_VISIBLE;
    else n->flags &= (u16)~NODE_VISIBLE;
}
void Menu_SetFocusedElement(s32 id)
{
    focused = (s16)id;
}
/* The mock pages do not replace a row with its widget, so the row is the widget. */
void *Node_FindWidgetByResourceId(void *root, s32 id) { return on_page(id); }
s32 SoundElement_PlayFlatSound(s32 sound)
{
    sfx_play(sound);
    return 0;
}
void MarkMenuEventHandled(void) { handled++; }
s16 Menu_GetFocusedElementId(void) { return focused; }
void Menu_ReturnToPreviousScreen(void)
{
    returns++;
    return_to = Menu_GetPreviousScreenOwner(0);
}
void Random_SetMenuChoiceResult(s32 result)
{
    choice = result;
    ready = 1;
}
unsigned int Menu_GetScreenStackDepth(void) { return (unsigned)depth; }
s32 Menu_GetPreviousScreenOwner(s32 back)
{
    int at = depth - 2 - back;
    return at >= 0 && at < depth ? stack[at] : -1;
}
void SmXlate_SwitchScreen(s32 id)
{
    switches++;
    switch_asked = id;
    switch_opened = NativeOptions_Gateway(id);
}
/* The entry point for a switch that means the game's own screen: it never asks the gateway. */
void SmXlate_SwitchScreenLiteral(s32 id)
{
    switches++;
    literal_switches++;
    switch_asked = id;
    switch_opened = id;
}
static void stack_is(int count, s32 a, s32 b, s32 c, s32 d)
{
    stack[0] = a, stack[1] = b, stack[2] = c, stack[3] = d;
    depth = count;
}

/* The host behind the seam: applies and records a request unless told to refuse. */
typedef struct {
    MwuiOptions stored;
    int applies;
    bool refuse;
    u32 fullscreen_width, fullscreen_height;
} Host;
static Host host;
static bool host_load(void *context, MwuiOptions *options)
{
    Host *h = context;
    *options = h->stored;
    return true;
}
static void host_observe(void *context, const MwuiOptions *realized) {}
static bool host_request(void *context, const MwuiOptions *requested, MwuiOptions *effective, char *error, size_t capacity)
{
    Host *h = context;
    h->applies++;
    if (h->refuse) {
        snprintf(error, capacity, "the display refused mode %d", requested->display.fullscreen);
        return false;
    }
    if (requested->display.fullscreen == WIN_FULLSCREEN && h->fullscreen_width) {
        effective->display.width = h->fullscreen_width;
        effective->display.height = h->fullscreen_height;
    }
    h->stored = *effective;
    return true;
}

/* The binding adapter mailbox normally advances on the window thread. */
static struct {
    NativeBinds current, defaults;
    unsigned devices;
    int starts, polls, cancels, requests;
    int player, action, slot, polling, answer;
    int countdown; /* the whole seconds a running capture has left */
    bool view, clear;
    NativeBind result;
    ControlEdit edit;
    const char *error;
} controls;

static struct {
    Com_Cvars vars;
    MwuiPak pending;
    int enabled, answer;
} pak_host;

static const char *const pak_cvars[] = {
    [PAK_CONTROLLER] = COM_CONTROLLER_PAK,
    [N64C_PAK_RUMBLE] = "in_rumble",
    [PAK_EXPANSION] = "com_expansionPak",
};

int boot_pak_enabled(MwuiPak pak)
{
    const Com_Cvar *var = Com_CvarFind(&pak_host.vars, pak_cvars[pak]);
    return strcmp(var->value, pak == PAK_CONTROLLER ? "off" : "0") != 0;
}

void boot_pak_ask(MwuiPak pak, int enabled)
{
    pak_host.pending = pak;
    pak_host.enabled = enabled;
    pak_host.answer = N64C_ASK_PENDING;
}

int boot_pak_answer(void) { return pak_host.answer; }

unsigned In_NativeBindingMenuNow(NativeBinds *binds)
{
    *binds = controls.current;
    return controls.devices;
}
bool In_NativeBindingMenuCapture(int player, int action, int slot)
{
    controls.starts++;
    controls.player = player;
    controls.action = action;
    controls.slot = slot;
    return true;
}
int In_NativeBindingMenuPoll(NativeBind *bind, char *error, size_t capacity)
{
    int result = controls.polling;
    controls.polls++;
    *bind = controls.result;
    controls.polling = 0;
    return result;
}
int In_NativeBindingMenuCountdown(void) { return controls.countdown; }
void In_NativeBindingMenuCancel(void)
{
    controls.cancels++;
    controls.polling = 0;
}
void In_NativeBindingMenuView(bool open) { controls.view = open; }
bool In_NativeBindingMenuTakeClear(void)
{
    bool clear = controls.clear;
    controls.clear = false;
    return clear;
}
void native_controls_ask(const ControlEdit *edit, unsigned what)
{
    check(what == DO_CONTROLS, "the page sends a controls request through the settings seam");
    controls.edit = *edit;
    controls.requests++;
    controls.answer = N64C_ASK_PENDING;
}
int In_NativeBindingMenuAnswer(char *error, size_t capacity)
{
    snprintf(error, capacity, "%s", controls.error ? controls.error : "");
    return controls.answer;
}
void In_NativeBindingMenuLabel(const NativeBind *bind, char *label, size_t capacity)
{
    const char *name = bind->kind == NATIVE_BIND_PAD_BUTTON ? "RB" : bind->kind == NATIVE_BIND_PAD_AXIS ? "RS Y-" : "I";
    if (bind->kind == NATIVE_BIND_KEY && bind->code == 2) name = "Up";
    if (bind->kind == NATIVE_BIND_KEY && bind->code == 3) name = "`";
    if (bind->kind == NATIVE_BIND_KEY && bind->code == 4) name = "KEY ?";
    if (bind->kind == NATIVE_BIND_MOUSE_BUTTON)
        snprintf(label, capacity, "MOUSE %d", bind->code);
    else
        snprintf(label, capacity, "%s", name);
}
unsigned native_menu_take(MwuiOptions *now)
{
    if (controls.answer == N64C_ASK_PENDING) {
        const ControlEdit *edit = &controls.edit;
        NativeBind (*slots)[NATIVE_SLOT_COUNT] = controls.current.player[edit->player].slot;
        if (controls.error) {
            controls.answer = N64C_ASK_REFUSED;
        } else {
            if (edit->kind == N64C_CONTROL_TUNE) {
                check(native_binds_tuning_set(&controls.current, edit->action, edit->slot), "mock accepts valid tuning");
            } else if (edit->scheme[0]) {
                if (!strcmp(edit->scheme, "kbm")) {
                    if (edit->kind == CONTROL_RESET) {
                        native_binds_kbm_reset(&controls.current);
                    } else {
                        controls.current.device_override[0] |= 1u << native_bind_slot_device(edit->slot);
                        if (edit->kind == CONTROL_BIND && edit->has_replace && edit->replace_slot >= 0 &&
                            edit->replace_slot < NATIVE_SLOT_COUNT && edit->replace_slot != edit->slot) {
                            controls.current.device_override[0] |= 1u << native_bind_slot_device(edit->replace_slot);
                            controls.current.player[0].slot[edit->action][edit->replace_slot] = (NativeBind){0};
                        }
                        controls.current.player[0].slot[edit->action][edit->slot] = edit->bind;
                    }
                } else if (edit->kind == CONTROL_RESET) {
                    (void)native_binds_pad_reset(&controls.current, edit->scheme);
                } else {
                    const int first = NATIVE_DEV_GAMEPAD * NATIVE_SLOTS_PER_DEVICE;
                    (void)native_binds_pad_set(&controls.current, edit->scheme, edit->player, edit->action,
                                             edit->slot - first, edit->bind);
                }
            } else if (edit->kind == CONTROL_RESET) {
                controls.current.player[edit->player] = controls.defaults.player[edit->player];
            } else {
                slots[edit->action][edit->slot] = edit->bind;
            }
            controls.answer = ASK_APPLIED;
        }
    }
    return (menu_take)(now);
}

static void host_focus(int row);
/* The live record of a page that is up as a host page, or NULL. */
static OptLive *host_live_of(s32 page)
{
    const OptPage *p = page_of(page);
    OptLive *l = p ? &s_live[p - k_pages] : NULL;
    return l && l->host && l->uses > 0 ? l : NULL;
}
static s32 send(s32 page, void *actor, s32 event)
{
    s32 (*dispatch)(void *, s32, s32, s32, s32) = (s32 (*)(void *, s32, s32, s32, s32))(size_t)NativeOptions_PageDispatcher(page);
    OptLive *host = host_live_of(page);
    if (host && actor && event == EVENT_ACCEPT && s_host.live == host) {
        /* The older checks name a row by setting the guest focus: a host page's A takes the row its scene has focused. */
        for (int i = 0; i < host->hs.root.child_count; ++i)
            if (host->hs.rows[i].id == focused) host_focus(focused);
        if (focused == SECTION_ROW && host->sections.spec) host_focus(SECTION_ROW);
    }
    return dispatch(actor, event, 0, 1, 0);
}
static void host_shadow_sync(void);
/* The bars of a host page, as the game's bar widgets would show them: the first two stand in the two slider mocks, the test
 * writes a mock's value and the page's next frame takes it, and what the page writes shows in the mock after the frame. */
static int host_slider_row[2] = {-1, -1}, host_slider_last[2];
static void host_sliders_bind(s32 page)
{
    OptLive *live = host_live_of(page);
    host_slider_row[0] = host_slider_row[1] = -1;
    for (int i = 0; live && i < OPT_ROWS && sliders_made < 2; ++i) {
        if (!live->sliders[i]) continue;
        MockSlider *made = sliders_made == 0 ? &slider : &slider_extra;
        *made = (MockSlider){OPT_ROW_ID + i, OPT_VALUE_ID + i, slider_max(&live->hs.page->rows[i]), live->host_level[i]};
        host_slider_row[sliders_made] = i;
        host_slider_last[sliders_made] = made->value;
        ++sliders_made;
    }
}
static void host_sliders_in(OptLive *live)
{
    for (int k = 0; k < 2; ++k) {
        MockSlider *mock = k == 0 ? &slider : &slider_extra;
        if (host_slider_row[k] >= 0 && mock->value != host_slider_last[k]) live->host_level[host_slider_row[k]] = mock->value;
    }
}
static void host_sliders_out(OptLive *live)
{
    for (int k = 0; k < 2; ++k) {
        MockSlider *mock = k == 0 ? &slider : &slider_extra;
        if (host_slider_row[k] < 0) continue;
        mock->value = live->host_level[host_slider_row[k]];
        host_slider_last[k] = mock->value;
    }
}

static void open_page(s32 page)
{
    slider = slider_extra = (MockSlider){0};
    sliders_made = 0;
    owner = page;
    reads = wrap_count = list_count = handled = returns = switches = literal_switches = 0;
    fade_frame = fade_item = flicker_group = flicker_alpha = 0;
    NativeOptions_AcquirePage(page);
    send(page, NativeOptions_PageData(page), EVENT_CREATE);
    host_sliders_bind(page);
}
static void close_page(s32 page)
{
    send(page, NativeOptions_PageData(page), EVENT_DESTROY);
    NativeOptions_ReleasePage(page);
}
/* The older checks say a closing panel has finished by setting the guest fade closed before a frame: for a host page that
 * is the seven ticks of its curve. */
static void frame(void)
{
    OptLive *host = host_live_of(owner);
    const int ticks = host && host->closing && fade.mode == FADE_CLOSED ? MWUI_CLOSE_TICKS : 1;
    for (int tick = 0; tick < ticks; ++tick) {
        if (host) host_sliders_in(host);
        send(owner, NativeOptions_PageData(owner), EVENT_FRAME);
        if (host) host_sliders_out(host);
    }
    if (host) host_shadow_sync(); /* the lists a test holds show what the page wrote this frame */
}
/* Whether a page has started closing: its guest fade is closing, or its host panel is. */
static int closing_started(s32 page)
{
    OptLive *host = host_live_of(page);
    return host ? host->view.state == MWUI_CLOSING : fade.mode == FADE_CLOSING;
}
/* A confirmation takes its answer by closing its panel first: the answer and the return come once the panel has closed,
 * after the seven ticks of the cartridge's closing curve and with its close sound. */
static void confirm_closes(void)
{
    check(s_confirm.transition.state == MWUI_CLOSING, "a confirmation closes its panel before it answers");
    for (int tick = 0; tick < MWUI_CLOSE_TICKS; tick++) frame();
}
static void binding_input(int row, int event);
/* A host page's focus is its scene's: move it to a row the way the pad does, down the column and around. */
static void host_focus(int row)
{
    MwuiAction moved;
    for (int guard = 0; native_ui_scene_focus() != row && guard < 16; ++guard)
        native_ui_scene_input(MWUI_IN_DOWN, 0.0f, 0.0f, &moved);
    for (int guard = 0; native_ui_scene_focus() != row && guard < 16; ++guard)
        native_ui_scene_input(MWUI_IN_UP, 0.0f, 0.0f, &moved);
}
/* Whether a host page's row with this id says these words. */
static int host_caption_is(s32 page, int id, const char *text)
{
    const OptLive *l = host_live_of(page);
    for (int i = 0; l && i < l->hs.root.child_count; ++i) {
        if (l->hs.rows[i].id != id) continue;
        const char *words = host_text((void *)l, l->hs.rows[i].text_key);
        return words && !strcmp(words, text);
    }
    return 0;
}
/* A host page's panel opens and closes on the cartridge's curve: seven frames each way. */
static void host_opens(void)
{
    for (int tick = 0; tick < MWUI_OPEN_TICKS; tick++) frame();
}
static void host_closes(void)
{
    for (int tick = 0; tick < MWUI_CLOSE_TICKS; tick++) frame();
}
/* A row by id: the element, or the game's button wrapper that holds it, which carries the row's links. */
static OptElement *row_node(int id)
{
    OptNode *node = on_page(id);
    return node && (node->kind == KIND_ELEMENT || node->kind == KIND_BUTTON) ? (OptElement *)(void *)node : NULL;
}
/* The caption a row draws, read through the game's button wrapper. */
static OptText *row_caption(OptNode *row)
{
    return row ? caption_of(row->kind == KIND_BUTTON ? opt_child(row) : row) : NULL;
}
static int caption_is(int id, const char *text, int w, int align)
{
    if (host_live_of(owner)) return host_caption_is(owner, id, text); /* a scene's words, not a node's box */
    OptText *caption = row_caption(on_page(id));
    return caption && caption->text && !strcmp((const char *)caption->text, text) && caption->node.x == 0 && caption->node.w == w &&
           caption->align == align;
}

static int cheats_lock_refreshes;
void Menu_RefreshExtraOptionLocks(void) { ++cheats_lock_refreshes; }

static int label_is(int id, const char *text)
{
    if (host_live_of(owner)) return host_caption_is(owner, id, text); /* a scene's words, laid out by the engine */
    OptNode *panel = on_page(k_main_look.panel);
    OptText *caption = row_caption(on_page(id));
    if (!panel || !caption || !caption->text || strcmp((const char *)caption->text, text) != 0 ||
        (caption->align & ALIGN_MASK) != 0 || caption->node.offset_x != 0 || caption->node.x != OPT_MARGIN)
        return 0;
    OptNode *value = on_page(OPT_VALUE_ID + (id - OPT_ROW_ID));
    if (!value) return 1;
    if (value->kind == KIND_TEXT && (((const OptText *)(const void *)value)->align & ALIGN_MASK) != ALIGN_RIGHT)
        return 0;
    const float lw = caption->node.w * caption->node.scale_x;
    const float left = (float)caption->node.x;
    const float label_right = left + lw;
    const float vw = value->kind == KIND_GRADIENT ? (float)(value->w + 4) : value->w * value->scale_x;
    const float vleft = value->kind == KIND_GRADIENT ? (float)(value->x - 2) : (float)value->x;
    const float right = vleft + vw;
    return left >= 0.0f && right <= (float)panel->w + 0.5f && label_right <= vleft + 0.5f &&
           caption->node.scale_x >= 1.0f && (value->kind == KIND_GRADIENT || value->scale_x >= 1.0f);
}

static int centered_rows(OptNode *panel, OptNode *const *rows, size_t count)
{
    int first = rows[0]->y, end = first;
    int centre = 2 * first + rows[0]->h;
    int pitch = count > 1 ? 2 * rows[1]->y + rows[1]->h - centre : 0;
    if (abs(panel->parent->h - 2 * panel->y - panel->h) > 1 || panel->y < 0) return 0;
    for (size_t i = 0; i < count; ++i) {
        if (rows[i]->parent != panel || rows[i]->y < end ||
            abs(2 * rows[i]->y + rows[i]->h - centre - pitch * (int)i) > 1) return 0;
        end = rows[i]->y + rows[i]->h;
    }
    return first > 0 && end < panel->h && abs(first - (panel->h - end)) <= 2;
}

static int panel_has_only_controls(void)
{
    for (OptNode *node = on_page(k_main_look.panel)->child; node; node = node->next)
        if (node->kind == KIND_TEXT) return 0;
    return 1;
}

static int panel_fits(const OptPage *page)
{
    OptNode *rows[OPT_ROWS + 2];
    OptNode *panel = on_page(page->look->panel);
    size_t count = 0;
    for (OptNode *node = panel->child; node; node = node->next)
        if ((node->flags & NODE_VISIBLE) && (node->kind == KIND_ELEMENT || node->kind == KIND_TEXT)) rows[count++] = node;
    if (!count) return 0;
    if (page->id == OPT_PAGE_BINDINGS) return centered_rows(panel, rows, count);
    if (page_menu_sized(page, s_live[page - k_pages].compact))
        return rows[count - 1]->id == page->look->back &&
               caption_is(page->look->back, "GO BACK", rows[count - 1]->w, ALIGN_CENTRE) &&
               centered_rows(panel, rows, count);
    if (rows[count - 1]->id != page->look->back ||
        !caption_is(page->look->back, "GO BACK", rows[count - 1]->w, ALIGN_CENTRE)) return 0;
    if (abs(panel->parent->h - 2 * panel->y - panel->h) > 1 || panel->y < 0) return 0;
    const int has_top = page_sections(page) != NULL || page->id == OPT_PAGE_CONTROL_ASSIGN;
    const size_t top_count = page->id == OPT_PAGE_CONTROL_SETTINGS ? 2u : (has_top ? 1u : 0u);
    if (page_sections(page) && rows[0]->id != SECTION_ROW) return 0;
    if (page->id == OPT_PAGE_CONTROL_SETTINGS && (count < 3 || rows[1]->id != OPT_ROW_ID + CONFIGURE_DEVICE_ROW))
        return 0;
    int slot = 12;
    if (page_sections(page)) {
        const OptSections *sec = &s_live[page - k_pages].sections;
        if (sec->slot_height > slot) slot = sec->slot_height;
    }
    for (size_t i = 0; i < count; ++i) {
        if (rows[i]->parent != panel || rows[i]->y < 0 || rows[i]->y + rows[i]->h > panel->h ||
            (i && rows[i - 1]->y + rows[i - 1]->h > rows[i]->y)) return 0;
        if (rows[i]->h > slot) slot = rows[i]->h;
    }
    int pad = OPT_PANEL_PADDING;
    int step = slot + OPT_ROW_GAP;
    const size_t mid_first = top_count;
    const size_t mid_count = count - 1u - mid_first;
    size_t min_mid = 0;
    if (page_sections(page)) min_mid = (size_t)s_live[page - k_pages].sections.max_rows;
    const size_t effective_mid = mid_count > min_mid ? mid_count : min_mid;
    const size_t total_slots = top_count + effective_mid + 1u;
    options_vertical_budget(panel->parent ? panel->parent->h : 0, total_slots, slot, &pad, &step);
    const int back_slot_top = panel->h - pad - slot;
    OptNode *back = rows[count - 1];
    if (back->y != back_slot_top + (slot - back->h) / 2) return 0;
    int band_top = pad;
    for (size_t t = 0; t < top_count; ++t) {
        if (rows[t]->y != band_top + (slot - rows[t]->h) / 2) return 0;
        band_top += step;
    }
    const int band_bottom = back_slot_top - (step - slot);
    if (mid_count > 0) {
        const int first_slot_top = rows[mid_first]->y - (slot - rows[mid_first]->h) / 2;
        const int last_slot_bot = rows[mid_first + mid_count - 1]->y - (slot - rows[mid_first + mid_count - 1]->h) / 2 + slot;
        if (abs((first_slot_top - band_top) - (band_bottom - last_slot_bot)) > 1) return 0;
        for (size_t i = 0; i < mid_count; ++i) {
            const int expect_y = first_slot_top + (int)i * step + (slot - rows[mid_first + i]->h) / 2;
            if (rows[mid_first + i]->y != expect_y) return 0;
        }
    }
    return 1;
}

static void archive_back_captions_test(void)
{
    /* A Back row is named by its id on its screen in the running cart's table, whatever its caption or language says. */
    static const struct { const char *cart; int screen, row; } named[] = {
        {"us", 4, 80}, {"us-rev1", 28, 940}, {"eu", 12, 456}, {"eu-x", 4, 92}, {"de", 5, 94},
    };
    static const char *const captions[] = {"BACK", "gO BaCK", "ZURbCK", "RETOUR", "INDIETRO", "anything at all"};
    OptNode panel = {.kind = KIND_GROUP, .w = 90};
    OptElement row = {.node = {.parent = &panel, .kind = KIND_ELEMENT, .flags = NODE_LINKED,
                               .x = 17, .y = 30, .w = 32, .h = 10}, .links = {&panel}};
    OptText caption = {.node = {.parent = &row.node, .id = -1, .kind = KIND_TEXT, .x = 6, .w = 15}, .align = 4};
    panel.child = &row.node;
    row.node.child = &caption.node;
    for (size_t i = 0; i < sizeof named / sizeof *named; ++i) {
        for (size_t c = 0; c < sizeof captions / sizeof *captions; ++c) {
            run_cart(named[i].cart);
            row.node.id = (s16)named[i].row;
            caption.text = (const u8 *)captions[c];
            caption.node.x = 6;
            caption.node.w = 15;
            caption.node.scale_x = 1;
            caption.align = 4;
            NativeOptions_ApplyArchiveBackCaptions(&panel, named[i].screen);
            check(!strcmp((const char *)caption.text, "GO BACK") &&
                      caption.align == (4 | ALIGN_CENTRE) &&
                      abs(2 * caption.node.x + caption.node.w - row.node.w) <= 1 &&
                      caption.node.w >= Node_MeasureTextPrefix(0, (u8 *)"GO BACK", 7) &&
                      caption.node.scale_x < 1 &&
                      caption.node.w * caption.node.scale_x <= row.node.w - 1,
                  "the named Back row is centered and fits the panel around a narrow row, whatever its caption");
            check(row.node.x == 17 && row.node.y == 30 && row.node.w == 32 && row.node.h == 10 &&
                      row.node.flags == NODE_LINKED && row.links[0] == &panel,
                  "the archive keeps the button hitbox and navigation");
        }
    }
    /* A row that says BACK but is not the cart's Back row on that screen keeps its caption, as does the id that is
     * another cart's Back row. */
    static const struct { const char *cart; int screen, back, decoy; } others[] = {
        {"us", 4, 80, 81}, {"eu-x", 4, 92, 80}, {"de", 4, 80, 92},
    };
    OptElement decoy = {.node = {.parent = &panel, .kind = KIND_ELEMENT, .flags = NODE_LINKED,
                                 .x = 17, .y = 50, .w = 32, .h = 10}, .links = {&panel}};
    OptText decoy_caption = {.node = {.parent = &decoy.node, .id = -1, .kind = KIND_TEXT, .x = 6, .w = 15},
                             .text = (const u8 *)"BACK", .align = 4};
    decoy.node.child = &decoy_caption.node;
    panel.child = &decoy.node;
    decoy.node.next = &row.node;
    for (size_t i = 0; i < sizeof others / sizeof *others; ++i) {
        run_cart(others[i].cart);
        row.node.id = (s16)others[i].back;
        decoy.node.id = (s16)others[i].decoy;
        caption.text = (const u8 *)"BACK";
        decoy_caption.text = (const u8 *)"BACK";
        decoy_caption.node.x = 6;
        decoy_caption.node.w = 15;
        decoy_caption.node.scale_x = 1;
        NativeOptions_ApplyArchiveBackCaptions(&panel, others[i].screen);
        check(!strcmp((const char *)caption.text, "GO BACK") && !strcmp((const char *)decoy_caption.text, "BACK") &&
                  decoy_caption.node.x == 6 && decoy_caption.node.w == 15 && decoy_caption.node.scale_x == 1,
              "the archive keeps a row the cart's table does not name as Back on that screen");
    }
    /* Screen 19 carries four Back rows on every cart, and each takes the port's wording. The cartridge repeats two of
     * them (four copies each on the real carts): every copy takes it too. */
    run_cart("de");
    enum { BACKS_19 = 5 };
    OptElement four[BACKS_19];
    OptText four_captions[BACKS_19];
    memset(four, 0, sizeof four);
    memset(four_captions, 0, sizeof four_captions);
    static const int de_back_19[BACKS_19] = {651, 661, 701, 701, 704};
    OptNode screen19 = {.kind = KIND_GROUP, .w = 90};
    for (int i = 0; i < BACKS_19; ++i) {
        four[i].node = (OptNode){.parent = &screen19, .id = (s16)de_back_19[i], .kind = KIND_ELEMENT,
                                 .flags = NODE_LINKED, .x = 17, .y = (s16)(10 * i), .w = 32, .h = 10};
        four[i].node.next = i + 1 < BACKS_19 ? &four[i + 1].node : NULL;
        four_captions[i].node = (OptNode){.parent = &four[i].node, .id = -1, .kind = KIND_TEXT, .x = 6, .w = 15};
        four_captions[i].text = (const u8 *)"ZURbCK";
        four[i].node.child = &four_captions[i].node;
    }
    screen19.child = &four[0].node;
    NativeOptions_ApplyArchiveBackCaptions(&screen19, 19);
    int all_19 = 1;
    for (int i = 0; i < BACKS_19; ++i)
        all_19 &= !strcmp((const char *)four_captions[i].text, "GO BACK");
    check(all_19, "every Back row of screen 19, each repeated copy too, takes the port's wording");
    run_cart("us");
}

static void root_tests(void)
{
    static const int expect[] = {-1, 78, 79, 3000, 3001, 3002, 3003, 3004, 80};
    MwuiOptions defaults;
    OptRoot *root;
    int i, ok;

    options_default(&defaults);
    menu_configure(&defaults, 0, &(PresentationCaps){1, 1, 60, 0});
    check(NativeOptions_IsPage(OPT_PAGE_ROOT) && NativeOptions_IsPage(OPT_PAGE_VIDEO) &&
              NativeOptions_IsPage(OPT_PAGE_SOUND) && NativeOptions_IsPage(OPT_PAGE_SOUND_OUTPUT) &&
              NativeOptions_IsPage(OPT_PAGE_BINDINGS) && (int)OPT_PAGE_SOUND != (int)OPT_PAGE_SOUND_OUTPUT &&
              (int)OPT_PAGE_SOUND != (int)OPT_PAGE_BINDINGS && !NativeOptions_IsPage(4) && !NativeOptions_IsPage(0),
          "root, video, sound, audio output, and bindings have distinct native page ids");
    check(!NativeOptions_IsPage(20006) && !NativeOptions_IsPage(20015) && !NativeOptions_IsPage(20019) &&
              !NativeOptions_IsPage(20024) && !NativeOptions_IsPage(20025) && !NativeOptions_IsPage(20026),
          "retired nested wrapper and split pages no longer exist");
    check(NativeOptions_PageDispatcher(OPT_PAGE_ROOT) && !NativeOptions_PageDispatcher(4), "a page has a dispatcher; a game screen gets none");
    check(!NativeOptions_PageData(OPT_PAGE_ROOT), "a page not acquired has no nodes");
    stack_is(2, 3, OPT_PAGE_ROOT, 0, 0);
    reads = 0;
    open_page(OPT_PAGE_ROOT);
    root = NativeOptions_PageData(OPT_PAGE_ROOT);
    OptLive *root_live = &s_live[page_of(OPT_PAGE_ROOT) - k_pages];
    check(root && reads == 0 && root->node.id == OPT_PAGE_ROOT && root_live->host,
          "the root page is a host page: a bare root under its own id and no archive page read");
    check(!on_page(77) && !on_page(3000) && !on_page(80) && wrap_count == 0 && fade_frame == 0 && flicker_group == 0,
          "it has no guest nodes, no wrapped row and no guest fade or flicker");
    check(native_ui_scene_active() && s_host.live == root_live && root_live->hs.root.child_count == 6 &&
              root_live->hs.rows[0].id == 3000 && root_live->hs.rows[4].id == 3004 && root_live->hs.rows[5].id == 80,
          "its scene holds five leaf options followed by Go Back under the guest's row ids");
    check(!strcmp(host_text(root_live, "row.0"), "VIDEO OPTIONS") && !strcmp(host_text(root_live, "row.1"), "SOUND OPTIONS") &&
              !strcmp(host_text(root_live, "row.2"), "PLAYER OPTIONS") && !strcmp(host_text(root_live, "row.3"), "GAME OPTIONS") &&
              !strcmp(host_text(root_live, "row.4"), "CHEATS") && !strcmp(host_text(root_live, "row.back"), "GO BACK") &&
              host_text(root_live, "row.5") == NULL && host_text(root_live, "other") == NULL,
          "its words are the rows' captions and GO BACK");
    check(native_ui_scene_focus() == 3000 && root_live->view.state == MWUI_OPENING &&
              root_live->hs.root.min_w == MAIN_PANEL_WIDTH && root_live->hs.rows[0].kind == MWUI_BUTTON,
          "the focus starts on the first row and the panel starts opening at the Main Menu's width");
    {
        MwuiAction moved;
        native_ui_scene_input(MWUI_IN_UP, 0, 0, &moved);
        check(moved.kind == MWUI_ACT_NONE && native_ui_scene_focus() == 3000, "up from the first row stays on it");
        for (i = 1, ok = 1; i < 6; i++) {
            native_ui_scene_input(MWUI_IN_DOWN, 0, 0, &moved);
            ok &= moved.kind == MWUI_ACT_FOCUS && moved.id == expect[3 + i];
        }
        check(ok && native_ui_scene_focus() == 80, "down goes through the rows in order to Go Back");
        native_ui_scene_input(MWUI_IN_UP, 0, 0, &moved);
        native_ui_scene_input(MWUI_IN_UP, 0, 0, &moved);
        native_ui_scene_input(MWUI_IN_UP, 0, 0, &moved);
        native_ui_scene_input(MWUI_IN_UP, 0, 0, &moved);
        native_ui_scene_input(MWUI_IN_UP, 0, 0, &moved);
        check(native_ui_scene_focus() == 3000, "and up goes back through them");
    }
    sfx_count = 0;
    send(OPT_PAGE_ROOT, root, EVENT_DOWN);
    check(native_ui_scene_focus() == 3001 && sfx_count == 1 && sfx_trace[0] == 3700,
          "a down press moves the scene's focus with the focus tick");
    send(OPT_PAGE_ROOT, root, EVENT_UP);
    check(native_ui_scene_focus() == 3000, "and an up press moves it back");

    check(send(OPT_PAGE_ROOT, NULL, 0xE0A) == 0 && handled == 0, "an event the page has no row for is not the page's");
    host_opens();
    check(root_live->view.state == MWUI_OPEN && root_live->view.x == 1.0f && root_live->view.y == 1.0f,
          "seven frames open the page's panel on the cartridge's curve");
    host_focus(3001);
    send(OPT_PAGE_ROOT, root, EVENT_ACCEPT);
    check(handled == 1 && root_live->view.state == MWUI_CLOSING, "A on a row starts the closing panel");
    frame();
    check(switches == 0 && returns == 0, "nothing opens while the panel closes");
    host_closes();
    check(switches == 1 && switch_opened == OPT_PAGE_SOUND && returns == 0 && handled == 2,
          "SOUND OPTIONS opens the native sound options page");
    check(literal_switches == 1, "and through the literal entry point, which never asks the gateway");
    close_page(OPT_PAGE_ROOT);
    check(blocks == 0 && !NativeOptions_PageData(OPT_PAGE_ROOT), "the release frees the page");

    open_page(OPT_PAGE_ROOT);
    host_opens();
    host_focus(3003);
    send(OPT_PAGE_ROOT, NativeOptions_PageData(OPT_PAGE_ROOT), EVENT_ACCEPT);
    host_closes();
    check(switch_asked == OPT_PAGE_GAME && switch_opened == OPT_PAGE_GAME, "GAME OPTIONS opens page 20005");
    stack_is(1, 3, 0, 0, 0);
    check(NativeOptions_Gateway(4) == OPT_PAGE_ROOT, "and no state is left: the next switch to page 4 is the gateway's again");
    stack_is(2, 3, OPT_PAGE_ROOT, 0, 0);
    close_page(OPT_PAGE_ROOT);

    open_page(OPT_PAGE_ROOT);
    host_opens();
    host_focus(3000);
    send(OPT_PAGE_ROOT, NativeOptions_PageData(OPT_PAGE_ROOT), EVENT_ACCEPT);
    host_closes();
    check(switch_asked == OPT_PAGE_VIDEO && switch_opened == OPT_PAGE_VIDEO, "VIDEO OPTIONS opens the video page");
    close_page(OPT_PAGE_ROOT);

    open_page(OPT_PAGE_ROOT);
    host_opens();
    host_focus(3004);
    send(OPT_PAGE_ROOT, NativeOptions_PageData(OPT_PAGE_ROOT), EVENT_ACCEPT);
    host_closes();
    check(switch_asked == GAME_PAGE_CHEATS && switch_opened == GAME_PAGE_CHEATS, "CHEATS opens screen 28");
    close_page(OPT_PAGE_ROOT);

    open_page(OPT_PAGE_ROOT);
    host_opens();
    host_focus(80);
    send(OPT_PAGE_ROOT, NativeOptions_PageData(OPT_PAGE_ROOT), EVENT_ACCEPT);
    check(root_live->view.state == MWUI_CLOSING, "A on GO BACK closes");
    host_closes();
    check(returns == 1 && switches == 0, "to the screen before");
    close_page(OPT_PAGE_ROOT);

    open_page(OPT_PAGE_ROOT);
    host_opens();
    host_focus(3001);
    send(OPT_PAGE_ROOT, NativeOptions_PageData(OPT_PAGE_ROOT), EVENT_BACK);
    host_closes();
    check(returns == 1 && switches == 0 && handled == 2, "B closes to the screen before, whatever row has the focus");
    NativeOptions_AcquirePage(OPT_PAGE_ROOT);
    NativeOptions_ReleasePage(OPT_PAGE_ROOT);
    check(NativeOptions_PageData(OPT_PAGE_ROOT) != NULL, "a second use shares the nodes and its release keeps them");
    close_page(OPT_PAGE_ROOT);
    NativeOptions_ReleasePage(OPT_PAGE_ROOT);
    check(blocks == 0, "a release too many frees nothing twice");

    /* The pointer takes the page's scene whole: over a row it focuses it, a press on it is the page's A. */
    stack_is(2, 3, OPT_PAGE_ROOT, 0, 0);
    open_page(OPT_PAGE_ROOT);
    host_opens();
    check(NativeOptions_HostPointer(0.5f, 0.5f, POINTER_HOVER) == 1, "the page's scene takes the pointer");
    host_focus(3001);
    for (int step = 1, hit = 0; step < 100 && !hit; ++step) {
        const float y = (float)step / 100.0f;
        NativeOptions_HostPointer(0.5f, y, POINTER_HOVER);
        if (native_ui_scene_focus() == 3002) {
            switches = switch_asked = 0;
            NativeOptions_HostPointer(0.5f, y, POINTER_CONFIRM);
            hit = 1;
            check(root_live->view.state == MWUI_CLOSING || root_live->view.state == MWUI_CLOSED,
                  "a pointer press on a row is the page's A and starts closing the panel");
        }
    }
    host_closes();
    check(switch_opened == OPT_PAGE_CONTROL, "PLAYER OPTIONS opens from the pointer press");
    close_page(OPT_PAGE_ROOT);
    check(NativeOptions_HostPointer(0.5f, 0.5f, POINTER_HOVER) == 0, "with no page up the pointer is not the scene's");

    /* A question over the page takes its scene down and the page's comes back as it was, when the question goes. */
    stack_is(2, 3, OPT_PAGE_ROOT, 0, 0);
    open_page(OPT_PAGE_ROOT);
    host_opens();
    host_focus(3003);
    open_page(OPT_PAGE_APPLY_CHANGES); /* the asking page is still the open screen, as the game's switch has it */
    stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_APPLY_CHANGES, 0);
    check(root_live->host_down && s_host.live == NULL && s_confirm.live != NULL && native_ui_scene_focus() == CONFIRM_NO,
          "a question over a host page puts the page's scene down and its own up");
    check(NativeOptions_HostPointer(0.5f, 0.5f, POINTER_HOVER) == 1 && root_live->host_down,
          "the question takes the pointer and the page still holds its place");
    owner = OPT_PAGE_APPLY_CHANGES;
    for (int tick = 0; tick < MWUI_OPEN_TICKS; tick++) frame();
    binding_input(CONFIRM_NO, EVENT_BACK); /* B keeps the asking page: YES and NO send it on its way out */
    confirm_closes();
    close_page(OPT_PAGE_APPLY_CHANGES);
    check(!root_live->host_down && s_host.live == root_live && native_ui_scene_active() && native_ui_scene_focus() == 3003 &&
              s_confirm.live == NULL,
          "when the question goes the page's scene comes back with the focus where it stood");
    owner = OPT_PAGE_ROOT;
    close_page(OPT_PAGE_ROOT);
    check(!native_ui_scene_active() && s_host.live == NULL, "closing the page takes its scene down");

    /* Go Back shows its star while a change waits, with no node to write it on. */
    open_page(OPT_PAGE_ROOT);
    check(!strcmp(host_text(root_live, "row.back"), "GO BACK"), "Go Back is plain while nothing waits");
    back_show(root_live, 1);
    check(!strcmp(host_text(root_live, "row.back"), "GO BACK*") && root_live->back_dirty == 1, "Go Back shows its star while a change waits");
    back_show(root_live, 0);
    check(!strcmp(host_text(root_live, "row.back"), "GO BACK"), "and drops it when nothing waits");
    close_page(OPT_PAGE_ROOT);
}

static MockList *list_at(int row);
static int disabled(int row);
static void video_tests(void)
{
    MwuiOptions now, want;

    host.applies = 0;
    options_all_off(&now);
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_VIDEO, 0);
    open_page(OPT_PAGE_VIDEO);
    OptLive *vl = host_live_of(OPT_PAGE_VIDEO);
    const MwuiNode *view = vl ? vl->hs.vrows[vl->hs.vactive] : NULL;
    check(vl != NULL && native_ui_scene_active() && label_is(3000, "DISPLAY MODE:") && vl->hs.rows[0].kind == MWUI_CHOICE &&
              vl->hs.rows[0].value_key != NULL,
          "the list row is a choice row of the host scene with its caption and value");
    /* The Display tab shows the tab selector, the display rows in order and Go Back last. */
    const int ids[] = {SECTION_ROW, 3000, 3001, 3002, 3003, 3004, 3005, 80};
    int linked = vl && vl->hs.vroot[vl->hs.vactive].child_count == 8;
    for (int i = 0; linked && i < 8; i++) linked &= view[i].id == ids[i];
    check(linked && view[0].kind == MWUI_TABS && native_ui_scene_focus() == SECTION_ROW,
          "the Display tab shows the selector, its rows in order and Go Back last, focused on the selector");
    MockList *list = list_at(0);
    check(list->widget.count == 3 && !strcmp(list->widget.entries[0], "WINDOWED") &&
              !strcmp(list->widget.entries[1], "BORDERLESS") && !strcmp(list->widget.entries[2], "FULLSCREEN") &&
              list->selected == WIN_WINDOWED,
          "create makes the list with the three modes and selects the one in force");
    check(!disabled(0), "DISPLAY MODE is available");
    host_opens();
    player_moves(list_at(0), WIN_FULLSCREEN); /* the list moved on right, right */
    check(options_answer(NULL, 0) == N64C_ASK_PENDING, "a moved list asks the host at the move, not at the next frame");
    frame();
    check(options_answer(NULL, 0) == N64C_ASK_PENDING && host.applies == 0, "a moved list asks the host for its value");
    frame();
    check(list_at(0)->selected == WIN_FULLSCREEN && host.applies == 0, "and shows it while the host has not answered");
    check(menu_take(&now) == DO_WINDOW && host.applies == 1 && host.stored.display.fullscreen == WIN_FULLSCREEN,
          "the host's next take applies and saves it");
    frame();
    options_now(&now);
    check(list_at(0)->selected == WIN_FULLSCREEN && now.display.fullscreen == WIN_FULLSCREEN,
          "the row then shows the value in force");

    host.refuse = true;
    player_moves(list_at(0), N64C_WIN_BORDERLESS);
    frame();
    check(menu_take(&now) == 0 && host.applies == 2, "a request the host refuses");
    frame();
    check(list_at(0)->selected == WIN_FULLSCREEN && host.stored.display.fullscreen == WIN_FULLSCREEN,
          "puts the row back on the value in force");
    host.refuse = false;

    player_moves(list_at(0), N64C_WIN_BORDERLESS);
    frame();
    player_moves(list_at(0), WIN_WINDOWED);
    frame();
    check(menu_take(&now) == DO_WINDOW && host.applies == 3 && now.display.fullscreen == WIN_WINDOWED,
          "two moves before a take are one request: the last");
    frame();
    check(list_at(0)->selected == WIN_WINDOWED, "and the row shows it");

    options_now(&want);
    want.display.fullscreen = N64C_WIN_BORDERLESS;
    options_ask(&want, DO_WINDOW); /* a change made elsewhere */
    (void)menu_take(&now);
    frame();
    check(list_at(0)->selected == N64C_WIN_BORDERLESS, "a change made elsewhere reaches the row");

    send(OPT_PAGE_VIDEO, NativeOptions_PageData(OPT_PAGE_VIDEO), EVENT_BACK);
    host_closes();
    check(returns == 1 && switches == 0, "B returns to the options page");
    close_page(OPT_PAGE_VIDEO);
    check(blocks == 0, "the release frees the page and its rows");
}

enum {
    VIDEO_MODE = 0, VIDEO_RESOLUTION, VIDEO_ASPECT, VIDEO_RATE, VIDEO_VSYNC,
    VIDEO_BRIGHTNESS = OPT_VIDEO_GRAPHICS_FIRST, ADV_TEXTURE, ADV_MSAA, ADV_DYN_LIGHT, ADV_LIGHT_MODE, ADV_SHADOW_QUALITY, ADV_WEAPON,
    VIDEO_FPS = OPT_VIDEO_INTERFACE_FIRST, VIDEO_CURSOR
};

/* The lists of the host page now open, as the game's list widgets would show them: a shadow of each, made when asked. */
static MockList host_shadow[OPT_ROWS];
static void host_shadow_sync(void)
{
    host_shadow_sync_for(host_live_of(owner));
}
static void host_shadow_sync_for(OptLive *live)
{
    memset(host_shadow, 0, sizeof host_shadow);
    for (int r = 0; live && r < OPT_ROWS; ++r) {
        if (!live->lists[r]) continue;
        host_shadow[r].widget = *live->lists[r];
        host_shadow[r].row = OPT_ROW_ID + r;
        host_shadow[r].selected = live->lists[r]->index;
        host_shadow[r].host_live = live;
        host_shadow[r].host_row = r;
    }
}

static MockList *list_at(int row)
{
    if (host_live_of(owner)) {
        host_shadow_sync();
        if (host_shadow[row].host_live) return &host_shadow[row];
    }
    for (int i = 0; i < list_count; ++i)
        if (lists[i].row == OPT_ROW_ID + row) return &lists[i];
    abort();
}

static int disabled(int row)
{
    if (host_live_of(owner)) return (host_live_of(owner)->disabled_rows >> row) & 1u;
    return (on_page(OPT_ROW_ID + row)->flags & NODE_DISABLED) != 0;
}

static void step(MockList *list, int direction)
{
    const int count = list->widget.count;
    player_moves(list, (list->selected + direction + count) % count);
    frame();
}

static void pak_archive_is(const char *expected)
{
    char config[512];
    check(Com_CvarWriteArchive(&pak_host.vars, config, sizeof config) == strlen(expected) &&
              !strcmp(config, expected), "the mock host stores the selected values in the monkeywars.cfg format");
}

static void binding_input(int row, int event);

static void pak_tests(void)
{
    static const char enabled[] = "seta com_controllerPak \"\"\nseta com_expansionPak \"1\"\n";
    static const char disabled_config[] = "seta com_controllerPak \"off\"\nseta com_expansionPak \"0\"\n";
    static const char *const values[2][2] = {{"off", "0"}, {"", "1"}};
    static const char *const cvars[2] = {COM_CONTROLLER_PAK, "com_expansionPak"};
    static const MwuiPak paks[2] = {PAK_CONTROLLER, PAK_EXPANSION};
    MwuiOptions now;
    options_all_off(&now);
    now.display.aspect_ratio = ASPECT_AUTO;
    now.presentation.unlock = 1;
    now.presentation.cap_policy = CAP_FIXED;
    now.presentation.cap_hz = 60;
    now.advanced_video.value[TEXTURE_FILTER] = N64C_FILTER_BILINEAR;
    now.advanced_video.value[N64C_MSAA] = 4;
    now.advanced_video.value[MWUI_FOV] = 90;
    now.hud_corners = 1;
    now.show_fps = 1;
    now.enhanced_menus = 1;
    now.remastered_look = 1;
    now.skip_intro = 1;
    now.frag_tag_bug = 0;
    now.enable_all_cheats = 0;
    now.enable_all_unlocks = 0;
    now.brightness = 80;
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    settings_video_caps(VIDEO_ASPECT_RATIO);
    frag_tag_fix_set(1);
    for (int i = 0; i < 2; ++i)
        check(Com_CvarRegister(&pak_host.vars, cvars[i], values[1][i], COM_CVAR_ARCHIVE) != NULL,
              "fresh profile archives the Pak setting");

    /* Game Options < MATCH > tab (section 0): BLOOD COLOR, 2 PLAYER LAYOUT, 3 PLAYER LAYOUT, BOT CONFIGURATION.
     * Game Options < GENERAL > tab (section 1): SKIP INTRO, MOD PACK (+ LANGUAGE/BASE VERSION when present).
     * Game Options < N64 > tab (section 2): FRAG TAG BUG, CENSORED MODELS (when present), CONTROLLER PAK, EXPANSION PAK.
     * ENABLE ALL CHEATS and ENABLE ALL UNLOCKS live in the Cheats menu (screen 28). */
    enum { GAME_MATCH_THREE = 2, GAME_N64_FRAG = 6, GAME_N64_CPAK = 8, GAME_N64_EPAK = 9 };
    stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_GAME, 0);
    open_page(OPT_PAGE_GAME);
    check(label_is(OPT_ROW_ID + 1, "2 PLAYER LAYOUT:") &&
              label_is(OPT_ROW_ID + GAME_MATCH_THREE, "3 PLAYER LAYOUT:") &&
              label_is(OPT_ROW_ID + GAME_N64_FRAG, "FRAG TAG BUG:") &&
              on_page(OPT_ROW_ID + 1)->y < on_page(OPT_ROW_ID + GAME_MATCH_THREE)->y &&
              row_node(OPT_ROW_ID + 1)->links[1] == on_page(OPT_ROW_ID + GAME_MATCH_THREE) &&
              row_node(OPT_ROW_ID + GAME_MATCH_THREE)->links[1] == on_page(80) &&
              !(on_page(OPT_ROW_ID + GAME_N64_FRAG)->flags & NODE_VISIBLE),
          "Game Options Match tab ends at 3 PLAYER LAYOUT and holds no FRAG TAG BUG");
    check(!NativeOptions_IsPage(20016), "RESET TO N64 FIDELITY confirmation page is completely removed");
    {
        MockList *three = list_at(GAME_MATCH_THREE);
        check(three->widget.count == 2 && !strcmp(three->widget.entries[0], "CENTRE") &&
                  !strcmp(three->widget.entries[1], "CLASSIC") && three->selected == THREE_PLAYER_CENTRE &&
                  mwui_three_player_centred(),
              "3 PLAYER LAYOUT defaults to CENTRE with CENTRE and CLASSIC choices");
        step(three, 1);
        check((menu_take(&now) & DO_THREE_PLAYER_LAYOUT) != 0 &&
                  now.three_player_layout == THREE_PLAYER_CLASSIC &&
                  mwui_three_player_layout() == THREE_PLAYER_CLASSIC && !mwui_three_player_centred(),
              "stepping 3 PLAYER LAYOUT once selects CLASSIC (player 3 bottom left)");
        frame();
        step(three, 1);
        check((menu_take(&now) & DO_THREE_PLAYER_LAYOUT) != 0 &&
                  now.three_player_layout == THREE_PLAYER_CENTRE && mwui_three_player_centred(),
              "stepping 3 PLAYER LAYOUT again wraps back to CENTRE");
        frame();
    }
    focused = SECTION_ROW;
    send(owner, NativeOptions_PageData(owner), EVENT_LEFT); /* wraps from MATCH (0) straight to N64 (2) with ENHANCED removed */
    check(!strcmp((const char *)((OptText *)on_page(SECTION_LABEL))->text, "N64") &&
              panel_fits(page_of(OPT_PAGE_GAME)) &&
              (on_page(OPT_ROW_ID + GAME_N64_CPAK)->flags & NODE_VISIBLE) &&
              (on_page(OPT_ROW_ID + GAME_N64_EPAK)->flags & NODE_VISIBLE) &&
              (on_page(OPT_ROW_ID + GAME_N64_FRAG)->flags & NODE_VISIBLE) &&
              !(on_page(OPT_ROW_ID + GAME_MATCH_THREE)->flags & NODE_VISIBLE) &&
              label_is(OPT_ROW_ID + GAME_N64_FRAG, "FRAG TAG BUG:") &&
              label_is(OPT_ROW_ID + GAME_N64_CPAK, "CONTROLLER PAK:") &&
              label_is(OPT_ROW_ID + GAME_N64_EPAK, "EXPANSION PAK:") &&
              caption_is(80, "GO BACK", 195, ALIGN_CENTRE),
          "Game Options < N64 > tab holds Frag Tag Bug, Controller Pak and Expansion Pak with ENHANCED tab removed");
    check(list_at(GAME_N64_CPAK)->selected == 1 && list_at(GAME_N64_EPAK)->selected == 1,
          "Controller Pak and Expansion Pak default to ON");
    pak_archive_is(enabled);
    for (int next = 0; next <= 1; ++next) {
        const int rows[2] = {GAME_N64_CPAK, GAME_N64_EPAK};
        for (int i = 0; i < 2; ++i) {
            step(list_at(rows[i]), next ? 1 : -1);
            check(pak_host.answer == N64C_ASK_PENDING && pak_host.pending == paks[i] && pak_host.enabled == next,
                  "a boot Pak queues the chosen value");
            pak_host.answer = ASK_APPLIED;
            check(Com_CvarSet(&pak_host.vars, cvars[i], values[next][i]), "the host accepts the Pak value");
            frame();
            check(list_at(rows[i])->selected == next, "the list shows the value committed by the host");
        }
        pak_archive_is(next ? enabled : disabled_config);
    }

    step(list_at(GAME_N64_CPAK), -1);
    pak_host.answer = N64C_ASK_REFUSED;
    frame();
    check(list_at(GAME_N64_CPAK)->selected == 1, "a refused Pak write restores the archived selection");
    pak_archive_is(enabled);
    close_page(OPT_PAGE_GAME);
    settings_video_caps(0);
}

static void resolution_tests(void)
{
    MwuiOptions now;
    options_all_off(&now);
    now.display.fullscreen = N64C_WIN_BORDERLESS;
    now.display.width = 1920;
    now.display.height = 1080;
    now.display.render_scale = 75;
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_VIDEO, 0);
    open_page(OPT_PAGE_VIDEO);
    MockList *list = list_at(VIDEO_RESOLUTION);
    static const char *const captions[] = {
        "DISPLAY MODE:", "RESOLUTION:", "ASPECT RATIO:", "FRAME RATE:", "VSYNC:",
        "MONITOR:", "BRIGHTNESS:", "TEXTURE FILTER:", "ANTI-ALIASING:", "DYNAMIC LIGHTING:", "LIGHTING MODE:", "SHADOW QUALITY:", "WEAPON DETAIL:",
        "RENDERER:", "GPU ADAPTER:", "FIELD OF VIEW:",
        "FPS COUNTER:", "MENU CURSOR:"
    };
    int order = 1;
    for (size_t i = 0; i < sizeof captions / sizeof *captions; ++i)
        order &= label_is(OPT_ROW_ID + (int)i, captions[i]);
    check(order, "the video rows have the requested captions and order");
    check(!disabled(VIDEO_RESOLUTION) && list->widget.count == 1 &&
          !strcmp(list->widget.entries[list->selected], "AUTO 1920X1080"),
          "borderless shows the automatic output size");
    check(n64c_world_scale_choice(0) == 50 && n64c_world_scale_choice(N64C_WORLD_SCALE_CHOICES - 1) == 200 &&
          n64c_world_scale_migrate(25) == 50 && n64c_world_scale_migrate(0) == 100 &&
          n64c_world_scale_migrate(150) == 150 && n64c_world_scale_legacy(25) && n64c_world_scale_legacy(0) &&
          !n64c_world_scale_legacy(60),
          "render scale runs 50 to 200 percent and saved 25 and Original load as the nearest choice");
    focused = OPT_ROW_ID + VIDEO_RESOLUTION;
    send(OPT_PAGE_VIDEO, NativeOptions_PageData(OPT_PAGE_VIDEO), EVENT_ACCEPT);
    step(list, 1);
    check(menu_take(&now) == 0, "the automatic output size cannot be stepped");
    step(list_at(VIDEO_MODE), 1);
    check(menu_take(&now) == DO_WINDOW, "Display Mode enters fullscreen");
    frame();
    check(list->widget.count == 1 && !strcmp(list->widget.entries[list->selected], "AUTO 1920X1080"),
          "fullscreen also shows the automatic output size");
    step(list_at(VIDEO_MODE), 1);
    check(menu_take(&now) == DO_WINDOW, "Display Mode enters windowed");
    frame();
    check(list->widget.count == 3 && !strcmp(list->widget.entries[list->selected], "1920X1080"),
          "switching to Windowed enables stepping without reopening Video Options");
    menu_drawable_size(1440, 850);
    frame();
    check(!strcmp(list->widget.entries[list->selected], "1440X850"),
          "a manual window resize updates the output size");
    step(list, 1);
    check(options_answer(NULL, 0) == N64C_ASK_PENDING && menu_take(&now) == DO_WINDOW &&
          now.display.width == 1600 && now.display.height == 900 && now.display.render_scale == 75,
          "a right step applies the next output size and preserves the saved renderer setting");
    frame();
    step(list, -1);
    check(menu_take(&now) == DO_WINDOW && now.display.width == 1280 && now.display.height == 720,
          "a left step applies the previous output size");
    frame();
    host.refuse = true;
    step(list, -1);
    check(menu_take(&now) == 0, "a rejected window size stays out of the settings");
    frame();
    check(!strcmp(list->widget.entries[list->selected], "1280X720"), "the resolution row shows the applied size after refusal");
    host.refuse = false;
    close_page(OPT_PAGE_VIDEO);

    options_all_off(&now);
    check(settings_load(&now) && now.display.width == 1280 && now.display.height == 720,
          "reloading through the settings host returns the accepted resolution");
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    stack_is(3, 1, GAME_PAGE_TAB_OPTIONS, OPT_PAGE_VIDEO, 0);
    open_page(OPT_PAGE_VIDEO);
    list = list_at(VIDEO_RESOLUTION);
    check(!strcmp(list->widget.entries[list->selected], "1280X720"), "Pause shows the resolution saved by the frontend");
    step(list, -1);
    check(menu_take(&now) == DO_WINDOW && now.display.width == 960 && now.display.height == 720,
          "the same Resolution row applies a step from Pause");
    frame();
    close_page(OPT_PAGE_VIDEO);
}

static int video_value_is(int row, int index, const MwuiOptions *now)
{
    switch (row) {
    case VIDEO_ASPECT:
        return now->display.aspect_ratio == index;
    case VIDEO_RATE:
        if (index == 0) return !now->presentation.unlock && now->presentation.cap_policy == CAP_AUTO;
        if (index == 3) return now->presentation.unlock && now->presentation.cap_policy == N64C_CAP_MAX &&
                              now->presentation.cap_hz == 0;
        return now->presentation.unlock && now->presentation.cap_policy == CAP_FIXED &&
               now->presentation.cap_hz == (index == 1 ? 60u : 120u);
    case VIDEO_VSYNC:
        return now->presentation.vsync == (index != 0) && now->presentation.vrr == (index == 2);
    }
    return 0;
}

static void video_value_tests(void)
{
    static const struct {
        const char *name;
        unsigned what;
        int row, initial, count;
        const char *labels[7];
    } rows[] = {
        {"FRAME RATE", DO_PRESENTATION, VIDEO_RATE, 0, 4, {"30 FPS (ORIGINAL)", "60 FPS", "120 FPS", "UNLIMITED"}},
        {"VSYNC", DO_PRESENTATION, VIDEO_VSYNC, 0, 3, {"OFF", "ON", "ADAPTIVE (VRR)"}},
    };
    const unsigned features = VIDEO_FRAME_RATE | MWUI_VIDEO_VSYNC;
    MwuiOptions now;
    int i, hardware_caps = 1;

    options_all_off(&now);
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_VIDEO, 0);
    open_page(OPT_PAGE_VIDEO);
    check(!disabled(VIDEO_RESOLUTION), "RESOLUTION is readable without display modes");
    {
        const OptLive *shown = host_live_of(OPT_PAGE_VIDEO);
        const MwuiNode *tree = shown->hs.vrows[shown->hs.vactive];
        int at = 0;
        while (at < shown->hs.vroot[shown->hs.vactive].child_count && tree[at].id != OPT_ROW_ID + VIDEO_RESOLUTION) ++at;
        check(!disabled(VIDEO_ASPECT) && label_is(OPT_ROW_ID + VIDEO_ASPECT, "ASPECT RATIO:") &&
                  at + 1 < shown->hs.vroot[shown->hs.vactive].child_count && tree[at + 1].id == OPT_ROW_ID + VIDEO_ASPECT,
              "ASPECT RATIO sits directly under RESOLUTION in Display tab");
    }
    check(disabled(VIDEO_RATE), "FRAME RATE is dim until the host advertises cap support");
    check(disabled(VIDEO_VSYNC), "VSYNC is dim until the host advertises it");
    for (i = 0; i < (int)(sizeof rows / sizeof rows[0]); i++) {
        MockList *list = list_at(rows[i].row);
        check(!strcmp(list->widget.entries[list->selected], "UNSUPPORTED"),
              "a disabled video control has a named Unsupported value");
        step(list, 1);
    }
    check(options_answer(NULL, 0) == ASK_NONE && menu_take(&now) == 0,
          "dim rows never send a request");
    {
        MockList *ar = list_at(VIDEO_ASPECT);
        static const char *const ar_labels[] = {"AUTO", "4:3", "16:9", "16:10", "21:9"};
        int ok = ar->widget.count == 5 && ar->selected == ASPECT_AUTO;
        for (int a = 0; a < 5; ++a)
            ok &= !strcmp(ar->widget.entries[a], ar_labels[a]);
        check(ok, "ASPECT RATIO lists AUTO, 4:3, 16:9, 16:10, 21:9 with AUTO default");
        step(ar, 1);
        check(menu_take(&now) == DO_ASPECT_RATIO && now.display.aspect_ratio == ASPECT_4_3,
              "stepping ASPECT RATIO selects 4:3");
        frame();
        step(ar, -1);
        check(menu_take(&now) == DO_ASPECT_RATIO && now.display.aspect_ratio == ASPECT_AUTO,
              "stepping ASPECT RATIO back returns to AUTO");
        frame();
    }
    close_page(OPT_PAGE_VIDEO);

    settings_video_caps(features);
    for (i = 0; i <= 1; i++) {
        menu_configure(&now, 0, &(PresentationCaps){i, !i, 60, 0});
        open_page(OPT_PAGE_VIDEO);
        hardware_caps &= disabled(VIDEO_RATE) == !i && disabled(VIDEO_VSYNC) == i;
        close_page(OPT_PAGE_VIDEO);
    }
    check(hardware_caps, "window caps can independently veto FRAME RATE and VSYNC");

    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    open_page(OPT_PAGE_VIDEO);
    for (i = 0; i < (int)(sizeof rows / sizeof rows[0]); i++) {
        const int row = rows[i].row;
        MockList *list = list_at(row);
        char name[80], error[96];
        int j, refused;
        int cycled = list->selected == rows[i].initial && list->widget.count == rows[i].count;
        int asked = 1;

        snprintf(name, sizeof name, "%s is enabled with its caps", rows[i].name);
        check(!disabled(row), name);
        for (j = 1; j <= rows[i].count; j++) {
            const int next = (rows[i].initial + j) % rows[i].count;
            step(list, 1);
            asked &= menu_take(&now) == rows[i].what;
            frame();
            cycled &= list->selected == next && !strcmp(list->widget.entries[next], rows[i].labels[next]) &&
                      video_value_is(row, next, &now);
        }
        snprintf(name, sizeof name, "%s cycles its labeled values and writes the selected setting", rows[i].name);
        check(cycled, name);
        snprintf(name, sizeof name, "%s sends only its expected ask bit", rows[i].name);
        check(asked, name);

        host.refuse = true;
        step(list, -1);
        refused = menu_take(&now) == 0 && options_answer(error, sizeof error) == N64C_ASK_REFUSED &&
                  !strcmp(error, "the display refused mode 0");
        frame();
        snprintf(name, sizeof name, "%s restores the selection and keeps the host's refusal reason", rows[i].name);
        check(refused && list->selected == rows[i].initial && video_value_is(row, rows[i].initial, &now), name);
        host.refuse = false;
    }
    step(list_at(VIDEO_RATE), 1);
    step(list_at(VIDEO_VSYNC), 1);
    check(menu_take(&now) == DO_PRESENTATION && video_value_is(VIDEO_RATE, 1, &now) &&
              video_value_is(VIDEO_VSYNC, 0, &now),
          "a pending FRAME RATE request reaches the host first");
    frame();
    check(menu_take(&now) == DO_PRESENTATION && video_value_is(VIDEO_RATE, 1, &now) &&
              video_value_is(VIDEO_VSYNC, 1, &now),
          "the waiting VSYNC request preserves the applied FRAME RATE");
    frame();
    close_page(OPT_PAGE_VIDEO);
    /* Android hides DISPLAY MODE: via VIDEO_NO_DISPLAY_MODE so Display starts at RESOLUTION:. */
    settings_video_caps(features | VIDEO_NO_DISPLAY_MODE);
    open_page(OPT_PAGE_VIDEO);
    {
        const OptLive *android = host_live_of(OPT_PAGE_VIDEO);
        const MwuiNode *tree = android->hs.vrows[android->hs.vactive];
        check(tree[0].kind == MWUI_TABS && tree[1].id == OPT_ROW_ID + VIDEO_RESOLUTION,
              "VIDEO_NO_DISPLAY_MODE hides DISPLAY MODE so Android Display starts at RESOLUTION");
    }
    close_page(OPT_PAGE_VIDEO);
    settings_video_caps(0);
}

/* The Monitor row follows the display mode: greyed and inert windowed, with one monitor and where the host cannot move
 * windows, live in Borderless Window and Fullscreen. A monitor that is gone shows the primary. The Renderer and GPU
 * Adapter rows list what the machine offers and write the choice. */
enum { VIDEO_MONITOR = OPT_VIDEO_MONITOR, VIDEO_RENDERER = OPT_VIDEO_GRAPHICS_FIRST + 7, VIDEO_ADAPTER = OPT_VIDEO_GRAPHICS_FIRST + 8 };

static void set_window_mode(int mode)
{
    MwuiOptions now;
    options_now(&now);
    now.display.fullscreen = mode;
    options_ask(&now, DO_WINDOW);
    menu_take(&now);
    frame();
}

static void monitor_row_tests(void)
{
    MwuiOptions now;
    OutputTopology topology = {0};
    topology.monitors = 2;
    topology.primary_monitor = 1;
    topology.monitor_select = 1;
    snprintf(topology.monitor[0], sizeof topology.monitor[0], "Left Panel");
    snprintf(topology.monitor[1], sizeof topology.monitor[1], "Main Panel");
    topology.renderers = (1u << N64C_RENDERER_OPENGL) | (1u << RENDERER_VULKAN) | (1u << N64C_RENDERER_SOFTWARE);
    topology.adapters = 2;
    snprintf(topology.adapter[0], sizeof topology.adapter[0], "Discrete GPU 9000");
    snprintf(topology.adapter[1], sizeof topology.adapter[1], "Software Rasterizer");

    options_all_off(&now);
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    settings_output_topology(&topology);
    open_page(OPT_PAGE_VIDEO);
    frame();
    check(disabled(VIDEO_MONITOR), "MONITOR is greyed while the window mode is windowed");
    step(list_at(VIDEO_MONITOR), 1);
    check(menu_take(&now) == 0 && options_answer(NULL, 0) == ASK_NONE,
          "a greyed MONITOR row sends no request");

    set_window_mode(N64C_WIN_BORDERLESS);
    check(!disabled(VIDEO_MONITOR), "MONITOR ungreys in Borderless Window");
    set_window_mode(WIN_FULLSCREEN);
    check(!disabled(VIDEO_MONITOR), "MONITOR stays live in Fullscreen");
    set_window_mode(WIN_WINDOWED);
    check(disabled(VIDEO_MONITOR), "MONITOR greys again when the window mode returns to windowed");

    set_window_mode(WIN_FULLSCREEN);
    topology.monitors = 1;
    settings_output_topology(&topology);
    frame();
    check(disabled(VIDEO_MONITOR), "MONITOR is greyed in Fullscreen on a single display");
    topology.monitors = 2;
    topology.monitor_select = 0;
    settings_output_topology(&topology);
    frame();
    check(disabled(VIDEO_MONITOR), "MONITOR is greyed where the host cannot move windows (Android)");
    topology.monitor_select = 1;
    settings_output_topology(&topology);
    frame();
    check(!disabled(VIDEO_MONITOR), "MONITOR is live again with two displays and a host that selects");

    /* The live row lists the monitors by number and name and steps through them. */
    MockList *monitor = list_at(VIDEO_MONITOR);
    check(monitor->widget.count == 2 && !strcmp(monitor->widget.entries[0], "1: LEFT PANEL") &&
              !strcmp(monitor->widget.entries[1], "2: MAIN PANEL"),
          "MONITOR lists the connected monitors by number and name");
    check(monitor->selected == 0, "MONITOR shows the saved display");
    step(monitor, 1);
    check(menu_take(&now) == DO_OUTPUT && now.output.monitor == 1, "stepping MONITOR asks the host for the next monitor");
    frame();
    step(monitor, 1);
    check(menu_take(&now) == DO_OUTPUT && now.output.monitor == 0, "stepping past the last monitor wraps to the first");
    frame();
    close_page(OPT_PAGE_VIDEO);

    /* A saved display that is no longer connected shows the primary. */
    options_now(&now);
    now.output.monitor = 5;
    options_ask(&now, DO_OUTPUT);
    menu_take(&now);
    open_page(OPT_PAGE_VIDEO);
    frame();
    check(list_at(VIDEO_MONITOR)->selected == 1, "a disconnected saved monitor shows the primary monitor");
    close_page(OPT_PAGE_VIDEO);

    open_page(OPT_PAGE_VIDEO);
    frame();
    MockList *renderer = list_at(VIDEO_RENDERER);
    check(renderer->widget.count == 4 && !strcmp(renderer->widget.entries[0], "AUTO") &&
              !strcmp(renderer->widget.entries[1], "OPENGL") && !strcmp(renderer->widget.entries[2], "VULKAN") &&
              !strcmp(renderer->widget.entries[3], "SOFTWARE"),
          "RENDERER lists Auto and the backends the machine offers");
    step(renderer, 3);
    check(menu_take(&now) == DO_OUTPUT && now.output.renderer == N64C_RENDERER_SOFTWARE,
          "choosing SOFTWARE writes the renderer");
    frame();
    MockList *adapter = list_at(VIDEO_ADAPTER);
    check(adapter->widget.count == 3 && !strcmp(adapter->widget.entries[0], "AUTO") &&
              !strcmp(adapter->widget.entries[1], "DISCRETE GPU 9000") &&
              !strcmp(adapter->widget.entries[2], "SOFTWARE RASTERIZER"),
          "GPU ADAPTER lists Auto and the enumerated adapters");
    step(adapter, 1);
    check(menu_take(&now) == DO_OUTPUT && !strcmp(now.output.adapter, "Discrete GPU 9000"),
          "choosing an adapter writes its own name");
    frame();
    step(adapter, -1);
    check(menu_take(&now) == DO_OUTPUT && now.output.adapter[0] == 0, "choosing AUTO clears the adapter");
    frame();
    close_page(OPT_PAGE_VIDEO);

    topology.renderers = 0;
    settings_output_topology(&topology);
    open_page(OPT_PAGE_VIDEO);
    check(list_at(VIDEO_RENDERER)->widget.count == 1, "a machine that offers no backend lists Auto alone");
    close_page(OPT_PAGE_VIDEO);
    memset(&topology, 0, sizeof topology);
    settings_output_topology(&topology);
}

/* Sound Options: the Music and Sound bars on the first level and the way into Audio Output, which holds Audio Device
 * (with unplugged fallback to Auto), Speaker Layout, and Spatial Audio. */
enum { SOUND_MUSIC = 0, SOUND_EFFECTS = 1, SOUND_OUTPUT = 2 };
enum { SOUND_DEVICE = 0, SOUND_LAYOUT = 1, SOUND_SPATIAL = 2 };

static const char *percent_text(int id)
{
    if (host_live_of(owner) && id >= OPT_SLIDER_TEXT_ID && id < OPT_SLIDER_TEXT_ID + OPT_ROWS) /* a bar's words in the scene */
        return host_live_of(owner)->slider_text[id - OPT_SLIDER_TEXT_ID];
    const OptText *text = (const OptText *)(const void *)on_page(id);
    return text && text->text ? (const char *)text->text : "";
}

/* The window fraction down the middle of a bar's track at which the bar's row is hit, found by looking down the scene. */
static int sound_row_y(int id, float *y)
{
    float x0, x1;
    if (!native_ui_scene_track(id, &x0, &x1)) return 0;
    for (int step = 1; step < 200; ++step) {
        const float at = (float)step / 200.0f;
        if (native_ui_scene_hit_at((x0 + x1) * 0.5f, at) == id) {
            *y = at;
            return 1;
        }
    }
    return 0;
}

static void sound_volume_tests(void)
{
    MwuiOptions now;
    options_all_off(&now);
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    volume[0] = 200;
    volume[1] = 100;
    stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_SOUND, 0);
    open_page(OPT_PAGE_SOUND);
    OptLive *sound = host_live_of(OPT_PAGE_SOUND);
    check(NativeOptions_IsPage(OPT_PAGE_SOUND) && sound != NULL && native_ui_scene_active(),
          "Sound Options is a host page with its scene up");
    {
        const OptImage *rock = sound ? (const OptImage *)(const void *)opt_child(&sound->root->node) : NULL;
        check(rock && rock->node.kind == KIND_IMAGE && rock->image == MENU_ART_ROCK_IMAGE && rock->node.w >= 280 &&
                  rock->node.h >= 180 && (rock->node.flags & NODE_VISIBLE),
              "a host page keeps the cartridge's rock as its full bleed backdrop under the scene");
    }
    check(host_caption_is(OPT_PAGE_SOUND, OPT_ROW_ID + SOUND_MUSIC, "MUSIC:") &&
              host_caption_is(OPT_PAGE_SOUND, OPT_ROW_ID + SOUND_EFFECTS, "SOUND:") &&
              host_caption_is(OPT_PAGE_SOUND, OPT_ROW_ID + SOUND_OUTPUT, "AUDIO OUTPUT >") &&
              host_caption_is(OPT_PAGE_SOUND, 80, "GO BACK") &&
              sound->hs.rows[SOUND_MUSIC].kind == MWUI_SLIDER && sound->hs.rows[SOUND_EFFECTS].kind == MWUI_SLIDER &&
              sound->hs.rows[SOUND_OUTPUT].kind == MWUI_BUTTON,
          "Sound Options shows the Music and Sound bars, the Audio Output opener and Go Back");
    check(OPT_SOUND_ROWS == 4 && k_sound_rows[OPT_SOUND_MUSIC].kind == ROW_SLIDER &&
              k_sound_rows[OPT_SOUND_EFFECTS].kind == ROW_SLIDER &&
              k_sound_rows[OPT_SOUND_OUTPUT_OPEN].kind == ROW_OPEN &&
              k_sound_rows[OPT_SOUND_OUTPUT_OPEN].opens == OPT_PAGE_SOUND_OUTPUT &&
              k_sound_rows[OPT_SOUND_OUTPUT_OPEN + 1].kind == ROW_BACK,
          "the music and sound bars sit on top and the Audio Output opener is the last row before Back");
    for (int i = 0; i < OPT_SOUND_ROWS; ++i)
        check(k_sound_rows[i].kind != ROW_OPEN || k_sound_rows[i].opens != GAME_PAGE_SOUND,
              "Sound Options keeps no route to the cartridge volume screen");
    check(sound->host_level[SOUND_MUSIC] == 200 && sound->host_level[SOUND_EFFECTS] == 100 &&
              !strcmp(host_text(sound, "val.0"), "78%") && !strcmp(host_text(sound, "val.1"), "39%") &&
              host_level(sound, OPT_ROW_ID + SOUND_MUSIC) > 0.78f && host_level(sound, OPT_ROW_ID + SOUND_MUSIC) < 0.79f,
          "the Music and Sound bars open at the game's saved volumes with their percent labels and fills");

    sound->host_level[SOUND_MUSIC] = 51;
    frame();
    check(volume[0] == 51 && volume[1] == 100 && volume_writes[0] == 1 && volume_writes[1] == 0 &&
              !strcmp(host_text(sound, "val.0"), "20%"),
          "moving the Music bar writes the game's music volume live");
    check(menu_take(&now) == DO_GAME_SETTINGS && now.game.value[GAME_MUSIC_VOLUME] == 51 &&
              now.game.chosen == 1u << GAME_MUSIC_VOLUME,
          "the host archives the Music level as the player's choice");
    frame();
    sound->host_level[SOUND_EFFECTS] = 255;
    frame();
    check(volume[0] == 51 && volume[1] == 255 && volume_writes[1] == 1 && !strcmp(host_text(sound, "val.1"), "100%"),
          "moving the Sound bar writes the game's effects volume live");
    check(menu_take(&now) == DO_GAME_SETTINGS && now.game.value[N64C_GAME_SOUND_VOLUME] == 255 &&
              now.game.value[GAME_MUSIC_VOLUME] == 51 &&
              now.game.chosen == ((1u << GAME_MUSIC_VOLUME) | (1u << N64C_GAME_SOUND_VOLUME)),
          "the host archives the Sound level beside the Music level");
    frame();
    check(volume_writes[0] == 1 && volume_writes[1] == 1 && menu_take(&now) == 0,
          "a bar at rest writes nothing and asks nothing");
    volume[0] = 128;
    frame();
    check(sound->host_level[SOUND_MUSIC] == 128 && !strcmp(host_text(sound, "val.0"), "50%") && volume_writes[0] == 1,
          "a volume changed elsewhere reaches the Music bar without a write");

    /* A on a full bar wraps it to zero, as the game's bar did. */
    host_focus(OPT_ROW_ID + SOUND_EFFECTS);
    send(OPT_PAGE_SOUND, NativeOptions_PageData(OPT_PAGE_SOUND), EVENT_ACCEPT);
    check(sound->host_level[SOUND_EFFECTS] == 0, "A on a full bar wraps it to zero");
    frame();
    check(volume[1] == 0 && menu_take(&now) == DO_GAME_SETTINGS && now.game.value[N64C_GAME_SOUND_VOLUME] == 0,
          "the wrapped Sound bar writes the game and the host archives it");
    frame();

    /* Left and right turn the focused bar a step, and clamp at both ends. */
    host_focus(OPT_ROW_ID + SOUND_MUSIC);
    sound->host_level[SOUND_MUSIC] = 250;
    send(OPT_PAGE_SOUND, NativeOptions_PageData(OPT_PAGE_SOUND), EVENT_RIGHT);
    check(sound->host_level[SOUND_MUSIC] == 251, "right turns a focused bar up one level");
    sound->host_level[SOUND_MUSIC] = 255;
    send(OPT_PAGE_SOUND, NativeOptions_PageData(OPT_PAGE_SOUND), EVENT_RIGHT);
    check(sound->host_level[SOUND_MUSIC] == 255, "right at the top of the bar stays there");
    sound->host_level[SOUND_MUSIC] = 0;
    send(OPT_PAGE_SOUND, NativeOptions_PageData(OPT_PAGE_SOUND), EVENT_LEFT);
    check(sound->host_level[SOUND_MUSIC] == 0, "left at the bottom of the bar stays there");
    sound->host_level[SOUND_MUSIC] = 10;
    send(OPT_PAGE_SOUND, NativeOptions_PageData(OPT_PAGE_SOUND), EVENT_LEFT);
    check(sound->host_level[SOUND_MUSIC] == 9, "left turns a focused bar down one level");
    frame();
    menu_take(&now);

    /* The pointer jumps a bar to the click and scrubs it while held. The track is where the scene put it. */
    {
        float x0 = 0, x1 = 0, y = 0;
        const int music = OPT_ROW_ID + SOUND_MUSIC;
        check(native_ui_scene_track(music, &x0, &x1) && x1 > x0 && sound_row_y(music, &y),
              "the Music bar has a track and a row to hit");
        check(menu_pointer_slide_level(10.0f, 10.0f, 64.0f, 100) == 0 && menu_pointer_slide_level(74.0f, 10.0f, 64.0f, 100) == 100 &&
                  menu_pointer_slide_level(42.0f, 10.0f, 64.0f, 100) == 50 && menu_pointer_slide_level(42.0f, 10.0f, 64.0f, 255) == 128,
              "a pointer maps to the nearest level, both ends clamp");
        check(NativeOptions_HostPointer(x1 - 0.0005f, y, POINTER_PRESS) == 1 && sound->host_level[SOUND_MUSIC] == 255,
              "a press at the 100 percent end of the Music bar jumps it to 100 percent at once");
        NativeOptions_HostPointer(x1, y, POINTER_RELEASE);
        frame();
        check(menu_take(&now) == DO_GAME_SETTINGS && now.game.value[GAME_MUSIC_VOLUME] == 255,
              "the jump is archived by the host like any other move");
        NativeOptions_HostPointer(x0 + 0.0005f, y, POINTER_PRESS);
        check(sound->host_level[SOUND_MUSIC] == 0, "a press at the empty end jumps the Music bar to 0");
        NativeOptions_HostPointer(x0, y, POINTER_RELEASE);
        NativeOptions_HostPointer(x1 + 0.05f, y, POINTER_PRESS);
        check(sound->host_level[SOUND_MUSIC] == 0, "a press on the row but off the bar takes nothing");
        NativeOptions_HostPointer(x1 + 0.05f, y, POINTER_RELEASE);
        float output_y = 0;
        const int output = OPT_ROW_ID + SOUND_OUTPUT;
        check(!native_ui_scene_track(output, &x0, &x1) && !native_ui_scene_track(-1, &x0, &x1),
              "a row that is no bar has no track");
        float bx0, bx1;
        native_ui_scene_track(music, &bx0, &bx1);
        (void)output_y;

        /* A drag follows the pointer along and past the track, left to right and back. */
        int rising = 1, falling = 1, last = -1, saw_zero = 0, saw_full = 0;
        NativeOptions_HostPointer(bx0 + 0.0005f, y, POINTER_PRESS);
        for (int step = -4; step <= 36; ++step) {
            NativeOptions_HostPointer(bx0 + (bx1 - bx0) * (float)step / 32.0f, y, POINTER_DRAG);
            const int level = sound->host_level[SOUND_MUSIC];
            if (level < last) rising = 0;
            last = level;
            saw_zero |= level == 0;
            saw_full |= level == 255;
        }
        for (int step = 36; step >= -4; --step) {
            NativeOptions_HostPointer(bx0 + (bx1 - bx0) * (float)step / 32.0f, y, POINTER_DRAG);
            const int level = sound->host_level[SOUND_MUSIC];
            if (level > last) falling = 0;
            last = level;
        }
        check(rising && falling && saw_zero && saw_full && sound->host_level[SOUND_MUSIC] == 0,
              "a scrub follows the pointer both ways, reaches both ends and clamps past them");
        NativeOptions_HostPointer(bx0 + (bx1 - bx0) * 0.5f, y, POINTER_DRAG);
        NativeOptions_HostPointer(bx0, y, POINTER_RELEASE);
        NativeOptions_HostPointer(bx0 + (bx1 - bx0) * 0.9f, y, POINTER_DRAG); /* released: no drag follows */
        frame();
        menu_take(&now);
        check(volume[0] == 128 && !strcmp(host_text(sound, "val.0"), "50%"), "the middle of the track is 50 percent");
    }

    /* The saved bytes are the state: a page opened again shows them. */
    close_page(OPT_PAGE_SOUND);
    open_page(OPT_PAGE_SOUND);
    sound = host_live_of(OPT_PAGE_SOUND);
    check(sound->host_level[SOUND_MUSIC] == volume[0] && sound->host_level[SOUND_EFFECTS] == volume[1] &&
              volume[0] == 128 && volume[1] == 0,
          "the Music and Sound bars reopen at the saved game volumes");

    /* AUDIO OUTPUT > opens the output page. */
    switches = 0;
    switch_opened = 0;
    host_opens();
    host_focus(OPT_ROW_ID + SOUND_OUTPUT);
    focused = OPT_ROW_ID + SOUND_OUTPUT; /* send takes the row the older checks name by this */
    send(OPT_PAGE_SOUND, NativeOptions_PageData(OPT_PAGE_SOUND), EVENT_ACCEPT);
    check(closing_started(OPT_PAGE_SOUND), "A on AUDIO OUTPUT > starts closing the page");
    host_closes();
    check(switches == 1 && switch_opened == OPT_PAGE_SOUND_OUTPUT, "AUDIO OUTPUT > opens the Audio Output page");
    close_page(OPT_PAGE_SOUND);
    check(blocks == 0, "the Sound Options page frees its rows");
}

/* The list record of a host page's row, as the page keeps it: a host page has no list widget to move. */
static OptList *host_list(s32 page, int row)
{
    OptLive *live = host_live_of(page);
    return live && row >= 0 && row < OPT_ROWS ? live->lists[row] : NULL;
}

/* The player turns a host list `direction` entries on, around: the page is told as the widget would tell it. */
static void host_step(s32 page, int row, int direction)
{
    OptList *list = host_list(page, row);
    OptLive *live = host_live_of(page);
    const int next = (list->index + direction + list->count) % list->count;
    list->index = next;
    list_changed(page_of(page), live, row, next);
    frame();
}

static void sound_options_tests(void)
{
    MwuiOptions now;
    OutputTopology topology = {0};
    topology.audio_devices = 2;
    snprintf(topology.audio_device[0], sizeof topology.audio_device[0], "Studio Speakers");
    snprintf(topology.audio_device[1], sizeof topology.audio_device[1], "USB Headset");
    settings_output_topology(&topology);
    sound_volume_tests();

    options_all_off(&now);
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    stack_is(3, 3, OPT_PAGE_SOUND, OPT_PAGE_SOUND_OUTPUT, 0);
    open_page(OPT_PAGE_SOUND_OUTPUT);
    OptLive *out = host_live_of(OPT_PAGE_SOUND_OUTPUT);
    check(NativeOptions_IsPage(OPT_PAGE_SOUND_OUTPUT) && out != NULL && native_ui_scene_active() &&
              out->hs.root.min_w >= MAIN_PANEL_WIDTH,
          "Audio Output is a host page on the standard panel with its scene up");
    check(host_caption_is(OPT_PAGE_SOUND_OUTPUT, OPT_ROW_ID + SOUND_DEVICE, "AUDIO DEVICE:") &&
              host_caption_is(OPT_PAGE_SOUND_OUTPUT, OPT_ROW_ID + SOUND_LAYOUT, "SPEAKER LAYOUT:") &&
              host_caption_is(OPT_PAGE_SOUND_OUTPUT, OPT_ROW_ID + SOUND_SPATIAL, "SPATIAL AUDIO:") &&
              host_caption_is(OPT_PAGE_SOUND_OUTPUT, 80, "GO BACK") && out->hs.rows[SOUND_DEVICE].kind == MWUI_CHOICE &&
              out->hs.rows[SOUND_LAYOUT].kind == MWUI_CHOICE && out->hs.rows[SOUND_SPATIAL].kind == MWUI_CHOICE,
          "Audio Output shows Audio Device, Speaker Layout, Spatial Audio and Go Back, with no volume bar");

    OptList *device = host_list(OPT_PAGE_SOUND_OUTPUT, SOUND_DEVICE);
    check(device && device->count == 3 && !strcmp(device->entries[0], "AUTO") && !strcmp(device->entries[1], "STUDIO SPEAKERS") &&
              !strcmp(device->entries[2], "USB HEADSET") && device->index == 0,
          "AUDIO DEVICE lists Auto and the live playback devices");
    host_step(OPT_PAGE_SOUND_OUTPUT, SOUND_DEVICE, 2);
    check(menu_take(&now) == DO_OUTPUT && !strcmp(now.output.audio_device, "USB Headset"),
          "choosing an audio device writes its exact name");
    frame();

    OptList *layout = host_list(OPT_PAGE_SOUND_OUTPUT, SOUND_LAYOUT);
    check(layout && layout->count == 5 && !strcmp(layout->entries[0], "AUTO") && !strcmp(layout->entries[1], "MONO") &&
              !strcmp(layout->entries[2], "STEREO") && !strcmp(layout->entries[3], "5.1") && !strcmp(layout->entries[4], "7.1"),
          "SPEAKER LAYOUT lists Auto, Mono, Stereo, 5.1 and 7.1");
    host_step(OPT_PAGE_SOUND_OUTPUT, SOUND_LAYOUT, 3);
    check(menu_take(&now) == DO_OUTPUT && now.output.speaker_layout == N64C_LAYOUT_5_1, "choosing 5.1 writes speaker_layout");
    frame();

    OptList *spatial = host_list(OPT_PAGE_SOUND_OUTPUT, SOUND_SPATIAL);
    check(spatial && spatial->count == 3 && !strcmp(spatial->entries[0], "OFF") && !strcmp(spatial->entries[1], "BINAURAL HRTF") &&
              !strcmp(spatial->entries[2], "SURROUND"),
          "SPATIAL AUDIO lists Off, Binaural HRTF and Surround");
    host_step(OPT_PAGE_SOUND_OUTPUT, SOUND_SPATIAL, 1);
    check(menu_take(&now) == DO_OUTPUT && now.output.spatial == N64C_SPATIAL_HRTF, "choosing Binaural HRTF writes spatial");
    frame();

    /* Go Back leaves Audio Output for Sound Options. */
    host_opens();
    focused = 80;
    send(OPT_PAGE_SOUND_OUTPUT, NativeOptions_PageData(OPT_PAGE_SOUND_OUTPUT), EVENT_ACCEPT);
    host_closes();
    check(returns == 1 && switches == 0, "Go Back on Audio Output returns to Sound Options");
    close_page(OPT_PAGE_SOUND_OUTPUT);

    /* Unplugging the saved audio device falls back to AUTO on next open. */
    topology.audio_devices = 1;
    settings_output_topology(&topology);
    open_page(OPT_PAGE_SOUND_OUTPUT);
    check(host_list(OPT_PAGE_SOUND_OUTPUT, SOUND_DEVICE)->count == 2 && host_list(OPT_PAGE_SOUND_OUTPUT, SOUND_DEVICE)->index == 0,
          "an unplugged saved audio device falls back to AUTO");

    /* Hotplugging while Sound Options stays open updates AUDIO DEVICE entries and selection live on the next frame. */
    topology.audio_devices = 2;
    snprintf(topology.audio_device[0], sizeof topology.audio_device[0], "Studio Speakers");
    snprintf(topology.audio_device[1], sizeof topology.audio_device[1], "USB Headset");
    settings_output_topology(&topology);
    frame();
    OptList *list = host_list(OPT_PAGE_SOUND_OUTPUT, SOUND_DEVICE);
    check(list->count == 3 && !strcmp(list->entries[2], "USB HEADSET") && list->index == 2,
          "reconnecting the saved audio device while Sound Options is open refreshes the list and restores selection");

    /* Unplugging the selected device while Sound Options stays open removes it and falls back to AUTO live. */
    topology.audio_devices = 1;
    settings_output_topology(&topology);
    frame();
    check(list->count == 2 && !strcmp(list->entries[0], "AUTO") && !strcmp(list->entries[1], "STUDIO SPEAKERS") && list->index == 0,
          "unplugging the active device while Sound Options is open shrinks the list and falls back to AUTO");

    /* Unplugging all devices leaves AUTO alone; plugging a new device in while open populates it immediately. */
    topology.audio_devices = 0;
    settings_output_topology(&topology);
    frame();
    check(list->count == 1 && !strcmp(list->entries[0], "AUTO") && list->index == 0,
          "unplugging all audio devices while Sound Options is open leaves AUTO alone");

    topology.audio_devices = 1;
    snprintf(topology.audio_device[0], sizeof topology.audio_device[0], "Bluetooth Earbuds");
    settings_output_topology(&topology);
    frame();
    check(list->count == 2 && !strcmp(list->entries[1], "BLUETOOTH EARBUDS") && list->index == 0,
          "plugging in a new audio device while Sound Options is open makes it selectable without reopening");
    host_step(OPT_PAGE_SOUND_OUTPUT, SOUND_DEVICE, 1);
    check(menu_take(&now) == DO_OUTPUT && !strcmp(now.output.audio_device, "Bluetooth Earbuds"),
          "selecting a freshly hotplugged audio device sends its exact name");
    frame();

    /* More than 9 playback devices clamp cleanly to the list's 10-entry capacity (AUTO + 9 devices). */
    topology.audio_devices = 12;
    for (int i = 0; i < 12; ++i)
        snprintf(topology.audio_device[i], sizeof topology.audio_device[i], "Audio Endpoint %d Long Name", i + 1);
    settings_output_topology(&topology);
    frame();
    check(list->count == 10 && !strcmp(list->entries[0], "AUTO"),
          "Sound Options clamps large audio device lists safely to the list's capacity");
    close_page(OPT_PAGE_SOUND_OUTPUT);

    memset(&topology, 0, sizeof topology);
    settings_output_topology(&topology);
}

/* The list widget says when the player moves it, and the page acts on that: no list is read on a frame, and two moves in
 * one frame are both heard. */
static void list_event_tests(void)
{
    MwuiOptions now;
    options_all_off(&now);
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    settings_video_caps(VIDEO_FRAME_RATE | MWUI_VIDEO_VSYNC);
    stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_VIDEO, 0);
    open_page(OPT_PAGE_VIDEO);
    selection_reads = 0;
    frame();
    frame();
    frame();
    check(selection_reads == 0, "an idle page reads no list widget on a frame");
    MockList *rate = list_at(VIDEO_RATE), *vsync = list_at(VIDEO_VSYNC);
    player_moves(rate, 1);
    player_moves(vsync, 1); /* inside the same frame */
    check(menu_take(&now) == DO_PRESENTATION && video_value_is(VIDEO_RATE, 1, &now) &&
              video_value_is(VIDEO_VSYNC, 0, &now),
          "two moves in one frame: the first reaches the host at its move");
    frame();
    check(menu_take(&now) == DO_PRESENTATION && video_value_is(VIDEO_RATE, 1, &now) &&
              video_value_is(VIDEO_VSYNC, 1, &now),
          "and the second is asked once the first is answered, with the first kept");
    frame();
    close_page(OPT_PAGE_VIDEO);
    settings_video_caps(0);
}

/* A saved frame cap the menu has no entry for is shown as it is, never rounded to an entry, and stays in force. */
static void frame_rate_other_tests(void)
{
    MwuiOptions now;
    const PresentationCaps caps = {1, 1, 60, 0};
    settings_video_caps(VIDEO_FRAME_RATE | MWUI_VIDEO_VSYNC);
    for (int automatic = 0; automatic <= 1; ++automatic) {
        options_all_off(&now);
        now.presentation.unlock = 1;
        now.presentation.cap_policy = automatic ? CAP_AUTO : CAP_FIXED;
        now.presentation.cap_hz = automatic ? 0 : 75;
        menu_configure(&now, 0, &caps);
        stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_VIDEO, 0);
        open_page(OPT_PAGE_VIDEO);
        MockList *rate = list_at(VIDEO_RATE);
        check(rate->widget.count == 5 && !strcmp(rate->widget.entries[rate->selected], automatic ? "AUTO" : "75 FPS"),
              "a cap the menu has no entry for is shown as it is");
        frame();
        check(menu_take(&now) == 0 && now.presentation.cap_policy == (automatic ? CAP_AUTO : CAP_FIXED) &&
                  now.presentation.cap_hz == (automatic ? 0u : 75u),
              "and nothing is asked or changed by showing it");
        step(rate, 1); /* from the extra entry to the first */
        check(menu_take(&now) == DO_PRESENTATION && video_value_is(VIDEO_RATE, 0, &now),
              "stepping off it chooses a listed rate");
        frame();
        check(rate->widget.count == 4 && rate->selected == 0, "and the extra entry is gone once it is not in force");
        close_page(OPT_PAGE_VIDEO);
    }
    settings_video_caps(0);
}

/* The VSYNC row is one mode list over two settings: off, on, adaptive (vsync plus vrr). Every mode reads back to
 * itself, and a mode never leaves vrr set without vsync. */
static void vsync_mode_tests(void)
{
    const OptRow *row = NULL;
    MwuiOptions now;
    for (size_t i = 0; i < OPT_VIDEO_ROWS; ++i)
        if (k_video_rows[i].caption && !strcmp(k_video_rows[i].caption, "VSYNC:")) row = &k_video_rows[i];
    check(row != NULL, "the video page has a vsync row");
    int names = 0;
    while (row->values[names]) ++names;
    check(names == 3 && !strcmp(row->values[0], "OFF") && !strcmp(row->values[1], "ON") &&
              strstr(row->values[2], "ADAPTIVE") != NULL,
          "the vsync row lists off, on and adaptive");
    options_default(&now);
    int round_trip = 1, coupled = 1;
    for (int mode = 0; mode < names; ++mode) {
        row->write(&now, mode);
        round_trip &= row->read(&now) == mode;
        coupled &= now.presentation.vsync == (mode != 0) && now.presentation.vrr == (mode == 2);
    }
    check(round_trip, "each vsync mode reads back to its own entry");
    check(coupled, "adaptive is vsync plus vrr and no other mode sets vrr");
    now.presentation.vsync = 0;
    now.presentation.vrr = 1;
    check(row->read(&now) == 0, "a stale vrr without vsync shows as off");
}

/* The field of view entries come from one list: each entry's name is the angle it writes, and each angle reads back to
 * its own entry. */
static void fov_entry_tests(void)
{
    const OptRow *row = NULL;
    MwuiOptions now;
    for (size_t i = 0; i < OPT_VIDEO_ROWS; ++i)
        if (k_video_rows[i].caption && !strcmp(k_video_rows[i].caption, "FIELD OF VIEW:")) row = &k_video_rows[i];
    check(row != NULL, "the video page has a field of view row");
    for (size_t i = 0; i < OPT_PLAYER_SETTINGS_ROWS; ++i)
        check(!k_player_settings_rows[i].caption || strcmp(k_player_settings_rows[i].caption, "FIELD OF VIEW:"),
              "the player settings page keeps no field of view of its own");
    char text[16];
    const int levels = (FOV_MAX - FOV_MIN) / FOV_STEP + 1;
    check(row->kind == ROW_SLIDER && row->what == DO_PLAYER_FOV && row->level_max == levels && row->options_read &&
              row->options_write && row->level_label && FOV_STEP == 1,
          "the field of view row is a one degree slider of the host setting, ORIGINAL and every angle of the seam's range");
    int labelled = 1, round_trip = 1, grid = 1, alike = 1;
    NativeControlOptions_SetSelectedPlayer(0);
    options_all_off(&now);
    for (int level = 0; level <= levels; ++level) {
        row->options_write(&now, level);
        const int angle = now.player_fov[0];
        row->level_label(level, text, sizeof text);
        char want[16];
        if (level) snprintf(want, sizeof want, "%d DEG", angle);
        else snprintf(want, sizeof want, "ORIGINAL");
        labelled &= !strcmp(text, want) && (level ? angle == FOV_MIN + level - 1 : angle == FOV_ORIGINAL);
        round_trip &= row->options_read(&now) == level;
        grid &= !angle || (angle >= FOV_MIN && angle <= FOV_MAX && (angle - FOV_MIN) % FOV_STEP == 0);
        for (int slot = 0; slot < MWUI_PLAYER_SLOTS; ++slot) alike &= now.player_fov[slot] == angle;
        alike &= now.advanced_video.value[MWUI_FOV] == angle;
    }
    check(labelled, "each level's label names the angle it writes, one degree a level");
    check(round_trip, "each angle reads back to its own level");
    check(grid, "every angle a level writes is one the settings seam accepts");
    check(alike, "a level sets every player's angle and the advanced video value alike");
    /* The edges: a level outside the bar is held to its ends, and an angle outside the range reads as its nearest end. */
    row->options_write(&now, -4);
    check(now.player_fov[0] == FOV_ORIGINAL && row->options_read(&now) == 0, "a level below the bar writes ORIGINAL");
    row->options_write(&now, levels + 9);
    check(now.player_fov[0] == FOV_MAX && row->options_read(&now) == levels, "a level past the bar writes the largest angle");
    row->level_label(-1, text, sizeof text);
    check(!strcmp(text, "ORIGINAL"), "a label below the bar is ORIGINAL");
    row->level_label(levels + 5, text, sizeof text);
    check(!strcmp(text, "110 DEG"), "a label past the bar is the largest angle");
    now.player_fov[0] = FOV_MIN - 7;
    check(row->options_read(&now) == 1, "an angle below the range reads as the first angle");
    now.player_fov[0] = FOV_MAX + 7;
    check(row->options_read(&now) == levels, "an angle above the range reads as the last angle");
    now.player_fov[0] = 65;
    check(row->options_read(&now) == 6, "a saved angle of 65 reads as its own level");
}

static void brightness_tests(void)
{
    MwuiOptions now;
    options_all_off(&now);
    check(now.brightness == N64C_BRIGHTNESS_DEFAULT && N64C_BRIGHTNESS_DEFAULT == 50,
          "fresh default brightness is 50 percent neutral picture");
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    stack_is(2, 3, GAME_PAGE_TAB_OPTIONS, 0, 0);
    open_page(OPT_PAGE_VIDEO);
    stack_is(3, 3, GAME_PAGE_TAB_OPTIONS, OPT_PAGE_VIDEO, 0);
    const int pct_id = OPT_SLIDER_TEXT_ID + VIDEO_BRIGHTNESS;
    check(slider.row == OPT_ROW_ID + VIDEO_BRIGHTNESS && slider.bar == OPT_VALUE_ID + VIDEO_BRIGHTNESS &&
              slider.max == N64C_RANGE_PERCENT_MAX && slider.value == 50 &&
              !strcmp(percent_text(pct_id), "50%") &&
              label_is(OPT_ROW_ID + VIDEO_BRIGHTNESS, "BRIGHTNESS:"),
          "Video Options creates the brightness slider at 50 percent default with half filled range");
    frame();
    check(options_answer(NULL, 0) == ASK_NONE && menu_take(&now) == 0,
          "opening Video Options at default brightness makes no spurious host request");

    slider.value = 25;
    frame();
    check(!strcmp(percent_text(pct_id), "25%") && options_answer(NULL, 0) == N64C_ASK_PENDING,
          "moving brightness below 50 percent updates the label and asks the host");
    check((menu_take(&now) & DO_BRIGHTNESS) != 0 && now.brightness == 25 && mwui_brightness() == 25,
          "the host commits darker brightness 25 percent");
    frame();

    slider.value = 85;
    frame();
    check(!strcmp(percent_text(pct_id), "85%") &&
              (menu_take(&now) & DO_BRIGHTNESS) != 0 && now.brightness == 85 && mwui_brightness() == 85,
          "moving brightness above 50 percent commits brighter 85 percent");
    frame();

    host.refuse = true;
    slider.value = 100;
    frame();
    check(menu_take(&now) == 0 && mwui_brightness() == 85, "a refused brightness save leaves 85 percent in force");
    frame();
    check(slider.value == 85 && !strcmp(percent_text(pct_id), "85%"),
          "a refused brightness request restores the slider and percent label");
    host.refuse = false;

    MwuiOptions external;
    options_now(&external);
    external.brightness = 40;
    options_ask(&external, DO_BRIGHTNESS);
    (void)menu_take(&now);
    frame();
    check(slider.value == 40 && !strcmp(percent_text(pct_id), "40%"),
          "an external brightness change syncs the slider and percent label");

    focused = SECTION_ROW;
    send(owner, NativeOptions_PageData(owner), EVENT_RIGHT);
    {
        const OptLive *shown = host_live_of(OPT_PAGE_VIDEO);
        const MwuiNode *tree = shown->hs.vrows[shown->hs.vactive];
        check(!switches && tree[1].id == OPT_ROW_ID + VIDEO_BRIGHTNESS,
              "Graphics replaces Display in the compact panel");
    }
    close_page(OPT_PAGE_VIDEO);
    check(blocks == 0, "the compact video sections release their nodes");
}

static void overlay_gateway_tests(s32 gateway)
{
    const int compact = gateway == GAME_PAGE_COMPACT_OPTIONS;
    const OptGatewayIds *us = compact ? &k_gateway_compact_us : &k_gateway_tab_us;
    const int video = us->video;
    const int player = us->control;
    const int value = us->video_value;
    const int footer = us->back;
    const int gamma = us->gamma;
    const int sound = us->sound;
    const int compact_rows[] = {k_gateway_compact_us.video, 445, 450, k_gateway_compact_us.blood, 451};
    const int tab_rows[] = {k_gateway_tab_us.video, 887, 892, k_gateway_tab_us.blood, 893};
    const size_t count = compact ? sizeof compact_rows / sizeof *compact_rows : sizeof tab_rows / sizeof *tab_rows;
    const int *ids = compact ? compact_rows : tab_rows;
    OptNode *footer_node;
    OptElement *row, *return_row;
    MwuiOptions now;
    int i;

    owner = gateway;
    options_now(&now);
    now.brightness = 68;
    options_ask(&now, DO_BRIGHTNESS);
    (void)menu_take(&now);
    gateway_root = Node_ReadArchiveEntryCopy(gateway);
    stack_is(2, compact ? 10 : 1, gateway, 0, 0);
    check(NativeOptions_Gateway(gateway) == gateway, "the gateway keeps its game screen");
    footer_node = on_page(footer);
    row = row_node(video);
    /* The game wraps the Sound button before it asks the port for the gateway rows (OPTIONS.c, screen 21, and
     * Frontend_CreateGameOptionsScreen, screen 11). The port finds that row as its KIND_BUTTON wrapper. */
    game_wraps_button(sound);
    check(on_page(sound)->kind == KIND_BUTTON, "the game's own wrap leaves the Sound row as its button wrapper");
    wrap_count = 0;
    NativeOptions_WrapGatewayRows(gateway);
    row = row_node(video);
    check(caption_is(video, "VIDEO OPTIONS", row->node.w, ALIGN_CENTRE) &&
              caption_is(sound, "SOUND OPTIONS", row_node(sound)->node.w, ALIGN_CENTRE) &&
              caption_is(player, "PLAYER OPTIONS", row_node(player)->node.w, ALIGN_CENTRE),
          "the gateway rows have their canonical main-menu captions");
    const int game = us->blood;
    check(wrap_count == 3 && wrapped[0] == video && wrapped[1] == player && wrapped[2] == game &&
              !on_page(value) && !on_page(3209) &&
              row->links[0] == on_page(footer) && row->links[1] == on_page(sound) &&
              row_node(player)->linked_id == 5 && opt_node_get(gateway_root->focus) == &row->node,
          "the gateway buttons drop the redundant Options row and start focused on Video Options");
    check(caption_is(game, "GAME OPTIONS", 180, ALIGN_CENTRE) && !on_page(compact ? 444 : 886) &&
              !on_page(896) && caption_is(footer, "GO BACK", 180, ALIGN_CENTRE) &&
              row_node(footer)->links[0] == on_page(game) &&
              row_node(footer)->links[1] == on_page(video),
          "the gateway keeps GO BACK last and links VIDEO/SOUND/CONTROL/GAME/GO BACK");
    OptElement *hidden_slider = row_node(gamma);
    OptElement *hidden_quit = row_node(compact ? 452 : 895);
    OptElement *hidden_skip = compact ? NULL : row_node(894);
    const OptText *primary_cap = row_caption(on_page(game));
    int linked = 1, uniform_font = primary_cap != NULL;
    for (size_t j = 0; j < count; ++j) {
        OptElement *button = row_node(ids[j]);
        OptNode *next = on_page(ids[(j + 1) % count]);
        const OptText *cap = button ? row_caption(&button->node) : NULL;
        linked &= button && button->links[1] == next &&
                  button->links[0] == on_page(ids[(j + count - 1) % count]) &&
                  (j + 1 == count || button->node.y + button->node.h <= next->y);
        uniform_font &= button && cap && primary_cap &&
                        cap->font == primary_cap->font && cap->focus_font == primary_cap->focus_font &&
                        cap->off_font == primary_cap->off_font && cap->style == primary_cap->style &&
                        cap->node.scale_x == 1.0f && cap->node.scale_y == 1.0f &&
                        button->node.h >= on_page(game)->h;
    }
    check(hidden_slider && !(hidden_slider->node.flags & (NODE_VISIBLE | NODE_LINKED)) &&
              !hidden_slider->links[0] && !hidden_slider->links[1] && linked,
          "all pause rows fit in order and leave the gamma widget out of navigation and drawing");
    check(hidden_quit && !(hidden_quit->node.flags & (NODE_VISIBLE | NODE_LINKED)) &&
              (hidden_quit->node.flags & NODE_DISABLED) && !hidden_quit->links[0] && !hidden_quit->links[1] &&
              (compact || (hidden_skip && !(hidden_skip->node.flags & (NODE_VISIBLE | NODE_LINKED)) &&
                           (hidden_skip->node.flags & NODE_DISABLED) && !hidden_skip->links[0] &&
                           !hidden_skip->links[1])),
          "Skip Map and Quit Game stay in tree for cartridge handlers but are hidden, disabled, and unlinked");
    check(uniform_font, "all pause options rows share the primary font and full scale without tiny footer text");
    const OptNode *gateway_panel = opt_parent(on_page(video));
    int inside = gateway_panel->x >= 0 && gateway_panel->y >= 0 &&
                 gateway_panel->x + gateway_panel->w <= gateway_root->node.w &&
                 gateway_panel->y + gateway_panel->h <= gateway_root->node.h;
    for (size_t j = 0; j < count; ++j) {
        const OptNode *at = on_page(ids[j]);
        const OptText *cap = row_caption(on_page(ids[j]));
        inside &= at && opt_parent(at) == gateway_panel && at->x >= 0 && at->y >= 0 &&
                  at->x + at->w <= gateway_panel->w && at->y + at->h <= gateway_panel->h && cap &&
                  cap->node.x >= 0 && cap->node.x + cap->node.w <= at->w;
    }
    check(inside, "every Pause Options row and its caption sit inside the panel, and the panel inside the screen");
    const int results[] = {OPT_PAGE_VIDEO, compact ? 13 : OPT_PAGE_SOUND, 12, OPT_PAGE_GAME};
    int mapped = 1;
    for (size_t j = 0; j < sizeof results / sizeof *results; ++j) {
        int result = 0;
        mapped &= NativeOptions_GatewayChoice(gateway, ids[j], &result) && result == results[j];
    }
    int result = 0;
    check(mapped && !NativeOptions_GatewayChoice(gateway, gamma, &result) &&
              !NativeOptions_GatewayChoice(gateway, 3209, &result) &&
              !NativeOptions_GatewayChoice(gateway, compact ? 452 : 895, &result) &&
              (compact || !NativeOptions_GatewayChoice(gateway, 894, &result)) &&
              (compact ? NativeOptions_GatewayChoice(gateway, footer, &result) && result == -1 :
                         !NativeOptions_GatewayChoice(gateway, footer, &result)),
          "pause options map VIDEO/SOUND/CONTROL/GAME and reject hidden pause actions");

    /* Mock the A handler publishing the choice and, on page 22, the frame handler consuming it. */
    Random_SetMenuChoiceResult(OPT_PAGE_VIDEO);
    switches = 0;
    if (compact) {
        NativeOptions_CompactOptionsFrame(choice, &ready);
        check(!(gateway_root->node.flags & NODE_VISIBLE), "the compact options rows are hidden under the overlay");
    } else {
        ready = 0;
        NativeOptions_TabOptionsFrame(GAME_PAGE_SOUND);
        check(!(gateway_root->node.flags & NODE_VISIBLE),
              "the TAB pause frame hides for Sound Options (Screen 6)");
        NativeOptions_TabOptionsFrame(-1);
        check((gateway_root->node.flags & NODE_VISIBLE) != 0,
              "the TAB pause frame restores on -1 after Sound Options");
        NativeOptions_TabOptionsFrame(12);
        check(!(gateway_root->node.flags & NODE_VISIBLE),
              "the TAB pause frame hides for Control Options (choice 12)");
        NativeOptions_TabOptionsFrame(-1);
        check((gateway_root->node.flags & NODE_VISIBLE) != 0,
              "the TAB pause frame restores on -1");
        NativeOptions_TabOptionsFrame(choice);
        check(!(gateway_root->node.flags & NODE_VISIBLE), "the TAB pause rows are hidden under the Options overlay");
        SmXlate_SwitchScreen(choice);
    }
    check(switches == 1 && switch_opened == OPT_PAGE_VIDEO && ready == 0, "the choice opens VIDEO OPTIONS");
    open_page(switch_opened); /* acquire happens before the screen manager pushes the owner */
    stack_is(3, compact ? 10 : 1, gateway, OPT_PAGE_VIDEO, 0);
    OptLive *over = host_live_of(OPT_PAGE_VIDEO);
    check(over != NULL && (over->root->node.flags & NODE_OVERLAY) && native_ui_scene_active() &&
              over->hs.vroot[over->hs.vactive].child_count == 8 &&
              over->hs.vrows[over->hs.vactive][0].kind == MWUI_TABS &&
              over->hs.vrows[over->hs.vactive][7].id == 80 && slider.max == N64C_RANGE_PERCENT_MAX &&
              caption_is(80, "GO BACK", 195, ALIGN_CENTRE),
          "both gateways use the shared panel and keep Back last in compact mode");
    check(over && list_at(0)->widget.count == 3 && !over->root->node.child,
          "the compact overlay is a host scene with the shared list rows and no backdrop of its own");
    i = host.applies;
    player_moves(list_at(0), (list_at(0)->selected + 1) % 3);
    frame();
    check((menu_take(&now) & DO_WINDOW) && host.applies == i + 1 &&
              now.display.fullscreen == list_at(0)->selected,
          "the compact window mode reaches the real settings seam");
    slider.value = 23;
    frame();
    check((menu_take(&now) & DO_BRIGHTNESS) != 0 && now.brightness == 23 && mwui_brightness() == 23,
          "Video Options commits brightness through the host settings seam in either pause gateway");
    host_opens();
    focused = 80;
    send(OPT_PAGE_VIDEO, NativeOptions_PageData(owner), EVENT_ACCEPT);
    check(returns == 0 && !ready && closing_started(OPT_PAGE_VIDEO), "GO BACK starts the closing fade");
    fade.mode = FADE_CLOSING; /* the older checks' mock fade, so one frame is one tick of the panel's curve */
    frame();
    check(returns == 0 && !ready, "GO BACK waits for the closing fade to finish");
    fade.mode = FADE_CLOSED;
    frame();
    check(returns == 1 && return_to == gateway && !switches && ready == 1 && choice == -1,
          "GO BACK publishes -1 and returns to the gateway once the fade closes");
    close_page(OPT_PAGE_VIDEO);

    /* Wide N64 glyph stress on compact pause Video Options: panel widens so values never clip past panel->w. */
    {
        const int saved_glyph = glyph_width;
        glyph_width = 7;
        owner = gateway;
        stack_is(2, compact ? 10 : 1, gateway, 0, 0);
        open_page(OPT_PAGE_VIDEO);
        stack_is(3, compact ? 10 : 1, gateway, OPT_PAGE_VIDEO, 0);
        OptLive *wide = host_live_of(OPT_PAGE_VIDEO);
        check(wide && wide->hs.root.min_w >= MAIN_PANEL_WIDTH && wide->hs.vroot[wide->hs.vactive].min_w >= MAIN_PANEL_WIDTH,
              "compact pause Video Options keeps the Main Menu's panel width, and the engine lays long values out inside it");
        close_page(OPT_PAGE_VIDEO);
        glyph_width = saved_glyph;
    }

    owner = gateway;
    stack_is(2, compact ? 10 : 1, gateway, 0, 0);
    if (compact) {
        NativeOptions_CompactOptionsFrame(choice, &ready);
        check((gateway_root->node.flags & NODE_VISIBLE) && !ready, "the compact page consumes -1 and shows its rows again");
    } else {
        ready = 0; /* Menu_AnimateTabOptionsMenu consumes -1. */
        NativeOptions_TabOptionsFrame(-1);
        check(gateway_root->node.flags & NODE_VISIBLE, "the TAB pause rows show again on return");
    }
    Random_SetMenuChoiceResult(OPT_PAGE_GAME);
    switches = 0;
    if (compact) NativeOptions_CompactOptionsFrame(choice, &ready);
    else { ready = 0; SmXlate_SwitchScreen(choice); }
    check(switches == 1 && switch_opened == OPT_PAGE_GAME && !ready, "the same gateway opens GAME OPTIONS");
    open_page(switch_opened);
    stack_is(3, compact ? 10 : 1, gateway, OPT_PAGE_GAME, 0);
    return_row = row_node(80);
    check(read_index == GAME_PAGE_PLAYER && return_row && !return_row->node.next &&
              return_row->links[0] == on_page(OPT_ROW_ID + 2) &&
              wrap_count == 3 && list_count == 9, "GAME OPTIONS opens on Match tab in compact overlay");
    send(owner, NativeOptions_PageData(owner), EVENT_BACK);
    check(fade.mode == FADE_CLOSING, "B on compact GAME OPTIONS starts the closing fade");
    fade.mode = FADE_CLOSED;
    frame();
    check(returns == 1 && return_to == gateway && ready == 1 && choice == -1,
          "B on compact GAME OPTIONS reports -1 and returns to the gateway");
    close_page(OPT_PAGE_GAME);
    owner = gateway;
    if (compact) NativeOptions_CompactOptionsFrame(choice, &ready);
    else ready = 0;

    check(on_page(footer) == footer_node && caption_is(footer, "GO BACK", 180, ALIGN_CENTRE) &&
              on_page(footer + 1) && on_page(compact ? 452 : 895),
          "return keeps the gateway's original footer rows");
    Cache_FreeMemory(gateway_root);
    gateway_root = NULL;
    check(blocks == 0, "the overlay and gateway copies are released");
}

/* No row's label or value text is drawn scaled below 1, and each value fits inside the panel. */
static void unsquished_text_tests(void)
{
    static const s32 pages[] = {OPT_PAGE_GAME}; /* a host page's text is laid out by the engine: never squeezed */
    int squeezed = 0, outside = 0, values = 0;
    MwuiOptions now;
    options_all_off(&now);
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    settings_video_caps(VIDEO_ADVANCED | VIDEO_FRAME_RATE | MWUI_VIDEO_VSYNC);
    for (size_t p = 0; p < sizeof pages / sizeof *pages; ++p) {
        const OptPage *page = page_of(pages[p]);
        open_page(pages[p]);
        OptNode *panel = on_page(page->look->panel);
        for (int i = 0; i < page->row_count - 1; ++i) {
            OptNode *value = on_page(OPT_VALUE_ID + i);
            OptElement *row = row_node(OPT_ROW_ID + i);
            if (!value || value->kind != KIND_TEXT || !row) continue;
            ++values;
            const OptText *caption = caption_of(&row->node);
            const int caption_squeezed = caption && caption->node.scale_x > 0.0f && caption->node.scale_x < 1.0f;
            const int value_squeezed = value->scale_x > 0.0f && value->scale_x < 1.0f; /* 0 is the archive's unset scale */
            const int value_outside = value->x < 0 || value->x + value->w > panel->w;
            if (caption_squeezed || value_squeezed || value_outside)
                printf("page %d row %d: caption scale %g value scale %g x %d w %d panel %d\n", (int)pages[p], i,
                       caption ? caption->node.scale_x : 0.0, value->scale_x, value->x, value->w, panel->w);
            squeezed += caption_squeezed + value_squeezed;
            outside += value_outside;
        }
        close_page(pages[p]);
    }
    check(values > 3 && !squeezed && !outside, "no label or value on any list row is scaled below 1 or leaves the panel");
}

static void advanced_video_tests(void)
{
    MwuiOptions now;
    options_all_off(&now);
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    settings_video_caps(VIDEO_ADVANCED);
    settings_video_msaa_caps(VIDEO_MSAA_4X);

    stack_is(2, 3, OPT_PAGE_ROOT, 0, 0);
    open_page(OPT_PAGE_VIDEO);
    stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_VIDEO, 0);
    focused = SECTION_ROW;
    send(owner, NativeOptions_PageData(owner), EVENT_RIGHT);
    {
        const OptLive *graphics = host_live_of(OPT_PAGE_VIDEO);
        check(!strcmp(host_text((void *)graphics, "tab"), "GRAPHICS") &&
                  graphics->hs.vroot[graphics->hs.vactive].child_count == 1 + 10 + 1,
              "Graphics tab fits the selector, brightness, the settings and Go Back");
    }
    check(label_is(OPT_ROW_ID + ADV_TEXTURE, "TEXTURE FILTER:") &&
          label_is(OPT_ROW_ID + ADV_MSAA, "ANTI-ALIASING:") &&
          label_is(OPT_ROW_ID + ADV_DYN_LIGHT, "DYNAMIC LIGHTING:") &&
          label_is(OPT_ROW_ID + ADV_WEAPON, "WEAPON DETAIL:"),
          "Graphics tab names Texture Filter, Anti-Aliasing, Dynamic Lighting, and Weapon Detail");
    MockList *texture = list_at(ADV_TEXTURE), *msaa = list_at(ADV_MSAA), *wm = list_at(ADV_WEAPON);
    check(!strcmp(texture->widget.entries[texture->selected], "N64 3-POINT") &&
          !strcmp(texture->widget.entries[1], "SMOOTH (BILINEAR)") &&
          !strcmp(texture->widget.entries[2], "SHARP (NEAREST)") &&
          !strcmp(msaa->widget.entries[msaa->selected], "OFF") &&
          wm->widget.count == 3 && !strcmp(wm->widget.entries[0], "HIGH") &&
          !strcmp(wm->widget.entries[1], "ORIGINAL") && !strcmp(wm->widget.entries[2], "LOW") &&
          wm->selected == WEAPON_MODELS_HIGH, "advanced video shows original defaults and Weapon Detail");
    step(texture, 1);
    check(menu_take(&now) == DO_ADVANCED_VIDEO && now.advanced_video.value[TEXTURE_FILTER] == N64C_FILTER_BILINEAR,
          "the filter sends an advanced video request");
    frame();
    step(msaa, 1);
    check(menu_take(&now) == DO_ADVANCED_VIDEO && now.advanced_video.value[N64C_MSAA] == 4 &&
          !strcmp(msaa->widget.entries[msaa->selected], "4X"), "the MSAA row cycles past unsupported sample counts");
    frame();
    MockList *dyn = list_at(ADV_DYN_LIGHT);
    step(dyn, 1);
    check(menu_take(&now) == DO_ADVANCED_VIDEO && now.advanced_video.value[DYNAMIC_LIGHTING] == 1 &&
          !strcmp(dyn->widget.entries[dyn->selected], "ON"), "Dynamic Lighting toggles ON");
    frame();
    step(dyn, 1);
    check(menu_take(&now) == DO_ADVANCED_VIDEO && now.advanced_video.value[DYNAMIC_LIGHTING] == 0 &&
          !strcmp(dyn->widget.entries[dyn->selected], "OFF"), "Dynamic Lighting toggles OFF");
    frame();
    /* Lighting Mode (Classic, Hybrid, Enhanced) and Shadow Quality (Off, Low, Medium, High) default to Hybrid and Off and
     * cycle through every entry in order. */
    MockList *mode = list_at(ADV_LIGHT_MODE), *shadow = list_at(ADV_SHADOW_QUALITY);
    check(mode->widget.count == 3 && !strcmp(mode->widget.entries[0], "CLASSIC") &&
          !strcmp(mode->widget.entries[1], "HYBRID") && !strcmp(mode->widget.entries[2], "ENHANCED") &&
          mode->selected == N64C_LIGHTING_HYBRID, "Lighting Mode lists Classic, Hybrid, Enhanced and starts on Hybrid");
    check(shadow->widget.count == 4 && !strcmp(shadow->widget.entries[0], "OFF") &&
          !strcmp(shadow->widget.entries[1], "LOW") && !strcmp(shadow->widget.entries[2], "MEDIUM") &&
          !strcmp(shadow->widget.entries[3], "HIGH") && shadow->selected == SHADOW_QUALITY_OFF,
          "Shadow Quality lists Off, Low, Medium, High and starts on Off");
    step(mode, 1);
    check(menu_take(&now) == DO_ADVANCED_VIDEO &&
          now.advanced_video.value[N64C_LIGHTING_MODE] == LIGHTING_ENHANCED, "Lighting Mode steps to Enhanced");
    frame();
    step(shadow, 1);
    check(menu_take(&now) == DO_ADVANCED_VIDEO &&
          now.advanced_video.value[SHADOW_QUALITY] == N64C_SHADOW_QUALITY_LOW, "Shadow Quality steps to Low");
    check(advanced_video_clamp(N64C_LIGHTING_MODE, 99) == LIGHTING_ENHANCED &&
          advanced_video_clamp(N64C_LIGHTING_MODE, -3) == LIGHTING_CLASSIC &&
          advanced_video_clamp(SHADOW_QUALITY, 99) == N64C_SHADOW_QUALITY_HIGH &&
          advanced_video_parse(SHADOW_QUALITY, "2") == SHADOW_QUALITY_MEDIUM,
          "Lighting Mode and Shadow Quality clamp and parse to their spans");
    frame();
    step(wm, 1);
    check((menu_take(&now) & DO_WEAPON_MODELS) != 0 &&
              now.weapon_models == WEAPON_MODELS_ORIGINAL &&
              mwui_weapon_models() == WEAPON_MODELS_ORIGINAL,
          "stepping WEAPON DETAIL in Video Graphics selects ORIGINAL");
    frame();
    step(wm, 1);
    check((menu_take(&now) & DO_WEAPON_MODELS) != 0 &&
              now.weapon_models == WEAPON_MODELS_LOW &&
              mwui_weapon_models() == WEAPON_MODELS_LOW,
          "stepping WEAPON DETAIL again selects LOW");
    frame();
    step(wm, 1);
    check((menu_take(&now) & DO_WEAPON_MODELS) != 0 &&
              now.weapon_models == WEAPON_MODELS_HIGH &&
              mwui_weapon_models() == WEAPON_MODELS_HIGH,
          "stepping WEAPON DETAIL wraps back to HIGH");
    frame();

    /* One shared FIELD OF VIEW slider on the Video page, one degree a level: moving it sets every player's angle. */
    check(label_is(OPT_ROW_ID + OPT_VIDEO_FOV, "FIELD OF VIEW:"), "Video Options shows Field of View");
    check(slider_extra.row == OPT_ROW_ID + OPT_VIDEO_FOV && slider_extra.max == 51 && slider_extra.value == 0 &&
              !strcmp(percent_text(OPT_SLIDER_TEXT_ID + OPT_VIDEO_FOV), "ORIGINAL"),
          "Field of View is a slider that starts at ORIGINAL");
    slider_extra.value = 11;
    frame();
    int all_fovs = menu_take(&now) == DO_PLAYER_FOV && now.advanced_video.value[MWUI_FOV] == 70;
    for (int p = 0; p < MWUI_PLAYER_SLOTS; ++p) all_fovs &= now.player_fov[p] == 70;
    check(all_fovs && !strcmp(percent_text(OPT_SLIDER_TEXT_ID + OPT_VIDEO_FOV), "70 DEG"),
          "moving Field of View to level 11 sets every player to 70 degrees and labels it");
    frame();
    slider_extra.value = 12;
    frame();
    check(menu_take(&now) == DO_PLAYER_FOV && now.player_fov[0] == 71 &&
              !strcmp(percent_text(OPT_SLIDER_TEXT_ID + OPT_VIDEO_FOV), "71 DEG"),
          "one level is one degree");
    frame();
    slider_extra.value = 0;
    frame();
    check(menu_take(&now) == DO_PLAYER_FOV && now.player_fov[0] == 0 && now.player_fov[3] == 0 &&
              !strcmp(percent_text(OPT_SLIDER_TEXT_ID + OPT_VIDEO_FOV), "ORIGINAL"),
          "the bottom of the bar is ORIGINAL for every player");
    frame();
    host.refuse = true;
    slider_extra.value = 30;
    frame();
    check(menu_take(&now) == 0 && now.player_fov[0] == 0, "a refused FOV request leaves the original in force");
    frame();
    check(slider_extra.value == 0 && !strcmp(percent_text(OPT_SLIDER_TEXT_ID + OPT_VIDEO_FOV), "ORIGINAL"),
          "a refused FOV request restores the bar and its label");
    host.refuse = false;
    close_page(OPT_PAGE_VIDEO);

    /* A saved angle of 65 shows on its own level. */
    now.player_fov[0] = 65;
    now.advanced_video.value[MWUI_FOV] = 65;
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    stack_is(2, 3, OPT_PAGE_ROOT, 0, 0);
    open_page(OPT_PAGE_VIDEO);
    stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_VIDEO, 0);
    check(slider_extra.value == 6 && !strcmp(percent_text(OPT_SLIDER_TEXT_ID + OPT_VIDEO_FOV), "65 DEG"),
          "Video Options shows a previously saved angle of 65 on its own level");
    close_page(OPT_PAGE_VIDEO);
    options_all_off(&now);
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});

    /* Player Settings page: HUD LAYOUT across PLAYER 1..4, and no Field of View of its own. It is a host page with the tab
     * selector at the top of its scene. */
    NativeControlOptions_SetSelectedPlayer(0);
    options_all_off(&now);
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    stack_is(2, OPT_PAGE_CONTROL, 0, 0, 0);
    open_page(OPT_PAGE_PLAYER_SETTINGS);
    stack_is(3, OPT_PAGE_CONTROL, OPT_PAGE_PLAYER_SETTINGS, 0, 0);
    OptLive *settings = host_live_of(OPT_PAGE_PLAYER_SETTINGS);
    check(settings != NULL && host_caption_is(OPT_PAGE_PLAYER_SETTINGS, OPT_ROW_ID + OPT_PLAYER_HUD, "HUD LAYOUT:") &&
              OPT_PLAYER_SETTINGS_ROWS == 2 && k_player_settings_rows[OPT_PLAYER_SETTINGS_ROWS - 1].kind == ROW_BACK &&
              settings->hs.vroot[settings->hs.vactive].child_count == 3 &&
              settings->hs.vrows[settings->hs.vactive][0].kind == MWUI_TABS &&
              !strcmp(host_text(settings, "tab"), "PLAYER 1"),
          "Player Settings shows only HUD Layout under the PLAYER 1..4 selector");
    /* Turn selector to PLAYER 2 and verify an independent HUD Layout per player. */
    host_opens();
    host_focus(SECTION_ROW);
    send(OPT_PAGE_PLAYER_SETTINGS, NativeOptions_PageData(OPT_PAGE_PLAYER_SETTINGS), EVENT_RIGHT);
    check(NativeControlOptions_SelectedPlayer() == 1 && !strcmp(host_text(settings, "tab"), "PLAYER 2"),
          "Player Settings selector advances to PLAYER 2 and shares SelectedPlayer");
    host_step(OPT_PAGE_PLAYER_SETTINGS, OPT_PLAYER_HUD, 1); /* P2 HUD -> CENTRE (was 1 CORNERS from options_default) */
    check(menu_take(&now) == DO_HUD && hud_corners_for(1) == 0 && hud_corners_for(0) == 1,
          "Player 2 HUD Layout updates independently of Player 1");
    frame();
    close_page(OPT_PAGE_PLAYER_SETTINGS);
    NativeControlOptions_SetSelectedPlayer(0);
    options_all_off(&now);
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});

    stack_is(2, 10, GAME_PAGE_COMPACT_OPTIONS, 0, 0);
    open_page(OPT_PAGE_VIDEO);
    stack_is(3, 10, GAME_PAGE_COMPACT_OPTIONS, OPT_PAGE_VIDEO, 0);
    host_opens();
    focused = SECTION_ROW;
    send(owner, NativeOptions_PageData(owner), EVENT_RIGHT);
    check(!strcmp(host_text(host_live_of(OPT_PAGE_VIDEO), "tab"), "GRAPHICS") &&
              host_live_of(OPT_PAGE_VIDEO)->hs.vroot[host_live_of(OPT_PAGE_VIDEO)->hs.vactive].child_count == 12,
          "Pause has the same Graphics tab controls");
    choice = OPT_PAGE_VIDEO;
    focused = 80;
    send(owner, NativeOptions_PageData(owner), EVENT_ACCEPT);
    fade.mode = FADE_CLOSED;
    frame();
    check(returns == 1 && return_to == GAME_PAGE_COMPACT_OPTIONS && choice == -1, "GO BACK returns directly to Pause");
    close_page(OPT_PAGE_VIDEO);
    check(!blocks, "both pages release their nodes");
    settings_video_caps(0);
}

static void interface_video_tests(void)
{
    const PresentationCaps caps = {1, 1, 60, 0};
    MwuiOptions now;
    options_all_off(&now);
    check(now.show_fps == 0, "FPS counter defaults to OFF");
    menu_configure(&now, 0, &caps);
    check(!mwui_show_fps(), "committed FPS counter starts OFF");
    for (int pause = 0; pause <= 1; ++pause) {
        if (pause) stack_is(2, 1, GAME_PAGE_TAB_OPTIONS, 0, 0);
        else stack_is(1, 3, 0, 0, 0);
        open_page(OPT_PAGE_ROOT);
        OptRoot *root = NativeOptions_PageData(OPT_PAGE_ROOT);
        if (pause) stack_is(3, 1, GAME_PAGE_TAB_OPTIONS, OPT_PAGE_ROOT, 0);
        else stack_is(2, 3, OPT_PAGE_ROOT, 0, 0);
        focused = OPT_ROW_ID; /* VIDEO OPTIONS */
        send(owner, root, EVENT_ACCEPT);
        fade.mode = FADE_CLOSED;
        frame();
        check(switches == 1 && switch_opened == OPT_PAGE_VIDEO, "Video Options opens from either root");
        open_page(OPT_PAGE_VIDEO);
        if (pause) {
            send(OPT_PAGE_ROOT, NativeOptions_PageData(OPT_PAGE_ROOT), EVENT_FRAME);
            check(switches == 0 && !NativeOptions_PointerFocusLocked(OPT_PAGE_ROOT),
                  "the compact underlay consumes its transition once and leaves Video Options interactive");
        }
        focused = SECTION_ROW;
        send(owner, NativeOptions_PageData(owner), EVENT_LEFT); /* wraps from DISPLAY (0) to INTERFACE (2) */
        check(!strcmp(host_text(host_live_of(OPT_PAGE_VIDEO), "tab"), "INTERFACE") &&
                  label_is(OPT_ROW_ID + VIDEO_FPS, "FPS COUNTER:") &&
                  label_is(OPT_ROW_ID + VIDEO_CURSOR, "MENU CURSOR:") &&
                  list_at(VIDEO_FPS)->selected == pause &&
                  list_at(VIDEO_CURSOR)->selected == !pause,
              "Video Options < INTERFACE > holds FPS counter and Menu cursor in both contexts");
        step(list_at(VIDEO_FPS), 1);
        check(menu_take(&now) == DO_SHOW_FPS && mwui_show_fps() == !pause &&
                  host.stored.show_fps == !pause, "FPS counter commits through the host");
        frame();
        step(list_at(VIDEO_CURSOR), 1);
        check(menu_take(&now) == DO_MENU_CURSOR && menu_cursor_stylized() == pause,
              "Menu cursor commits through the host");
        frame();
        send(owner, NativeOptions_PageData(owner), EVENT_BACK);
        fade.mode = FADE_CLOSED;
        if (pause) stack_is(4, 1, GAME_PAGE_TAB_OPTIONS, OPT_PAGE_ROOT, OPT_PAGE_VIDEO);
        else stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_VIDEO, 0);
        frame();
        check(returns == 1 && return_to == OPT_PAGE_ROOT, "Video Options returns to the shared Options page");
        close_page(OPT_PAGE_VIDEO);
        check(root->node.flags & NODE_VISIBLE, "return restores the Options page");
        close_page(OPT_PAGE_ROOT);
    }
}

static int binding_value_is(int row, const char *text)
{
    OptText *value = (OptText *)(void *)on_page(OPT_VALUE_ID + row);
    return value && value->text && !strcmp((const char *)value->text, text);
}

static void binding_input(int row, int event)
{
    s32 (*dispatch)(void *, s32, s32, s32, s32) = (s32 (*)(void *, s32, s32, s32, s32))(size_t)NativeOptions_PageDispatcher(owner);
    focused = (s16)row;
    OptLive *host = host_live_of(owner);
    if (host && s_host.live == host) {
        for (int i = 0; i < host->hs.root.child_count; ++i)
            if (host->hs.rows[i].id == row) host_focus(row);
    }
    if ((row == CONFIRM_YES || row == CONFIRM_NO) && native_ui_scene_active()) {
        /* A confirmation's focus is its scene's: move it to the row the way the pad would. */
        MwuiAction moved;
        for (int guard = 0; native_ui_scene_focus() != row && guard < 3; ++guard)
            native_ui_scene_input(row == CONFIRM_YES ? MWUI_IN_UP : MWUI_IN_DOWN, 0.0f, 0.0f, &moved);
    }
    dispatch(NativeOptions_PageData(owner), event, 0, 1, 0);
}

/* The pointer on a confirmation's button: moved over it along the middle of the window until the scene focuses it, then
 * pressed, as MENU.c hands the pointer to the page. */
static void confirm_pointer(int row)
{
    MwuiAction moved;
    if (native_ui_scene_focus() == row) /* start from the other button so a hover has a move to make */
        native_ui_scene_input(row == CONFIRM_YES ? MWUI_IN_DOWN : MWUI_IN_UP, 0.0f, 0.0f, &moved);
    for (int step = 1; step < 100; ++step) {
        const float y = (float)step / 100.0f;
        NativeOptions_HostPointer(0.5f, y, POINTER_HOVER);
        if (native_ui_scene_focus() == row) {
            check(NativeOptions_HostPointer(0.5f, y, POINTER_CONFIRM) == 1, "the confirmation takes the press");
            return;
        }
    }
    check(0, "the pointer finds the confirmation's button");
}

#include "binding_menu/test_binding_action_names.h"
#include "ui/menu_pointer.h"

static void binding_pointer_focus(int row)
{
    focused = (s16)row;
}

static void binding_navigation(void *context, int event, int pressed)
{
    (void)context;
    if (!pressed) return;
    int saved = handled;
    binding_input(focused, event);
    if (handled == saved && (event == EVENT_UP || event == EVENT_DOWN)) {
        const OptElement *row = row_node(focused);
        OptNode *next = row->links[event - EVENT_UP];
        while (next->flags & NODE_DISABLED)
            next = ((OptElement *)next)->links[event - EVENT_UP];
        focused = next->id;
    }
}

static void binding_pointer(enum PointerAction action, int hit)
{
    menu_pointer_dispatch(action, hit, focused, NativeOptions_PointerValueRow(owner, hit),
                               binding_pointer_focus, binding_navigation, NULL);
}

static void section_tests(void)
{
    static const struct {
        int page, count, first[4], back;
        const char *names[4];
    } cases[] = {
        {OPT_PAGE_VIDEO, 3, {OPT_ROW_ID, OPT_ROW_ID + OPT_VIDEO_GRAPHICS_FIRST, OPT_ROW_ID + OPT_VIDEO_INTERFACE_FIRST}, 80,
         {"DISPLAY", "GRAPHICS", "INTERFACE"}},
        {OPT_PAGE_GAME, 3, {OPT_ROW_ID, OPT_ROW_ID + 4, OPT_ROW_ID + 6, 0}, 80,
         {"MATCH", "GENERAL", "N64", ""}},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        stack_is(2, 3, OPT_PAGE_ROOT, 0, 0);
        open_page(cases[i].page);
        OptLive *hosted = host_live_of(cases[i].page);
        if (hosted) { /* a host page's tabs: the selector is the first row of its scene and turns its rows */
            const MwuiNode *view = hosted->hs.vrows[hosted->hs.vactive];
            check(view[0].kind == MWUI_TABS && native_ui_scene_focus() == SECTION_ROW &&
                      NativeOptions_PointerValueRow(owner, SECTION_ROW),
                  "the tab selector starts focused and accepts horizontal input");
            const int steps[] = {EVENT_RIGHT, EVENT_RIGHT, EVENT_RIGHT, EVENT_LEFT, EVENT_LEFT, EVENT_LEFT};
            int expected = 0;
            for (size_t t = 0; t < sizeof steps / sizeof *steps; ++t) {
                expected = (expected + (steps[t] == EVENT_RIGHT ? 1 : -1) + cases[i].count) % cases[i].count;
                send(owner, NativeOptions_PageData(owner), steps[t]);
                view = hosted->hs.vrows[hosted->hs.vactive];
                const int shows_first = view[1].id == cases[i].first[expected];
                check(!strcmp(host_text(hosted, "tab"), cases[i].names[expected]) && shows_first &&
                          view[0].kind == MWUI_TABS && view[hosted->hs.vroot[hosted->hs.vactive].child_count - 1].id == cases[i].back &&
                          native_ui_scene_focus() == SECTION_ROW && !switches && !returns,
                      "turning loops cleanly across all tabs in both directions and the selector keeps the focus");
            }
            close_page(owner);
            check(!blocks, "closing frees the page");
            continue;
        }
        OptRoot *root = NativeOptions_PageData(owner);
        OptNode *selector = on_page(SECTION_ROW);
        OptText *caption = (OptText *)on_page(SECTION_LABEL);
        int y = selector->y;
        check(panel_has_only_controls(), "section pages contain no standalone text rows");
        check(root->focus == selector && NativeOptions_PointerValueRow(owner, SECTION_ROW),
              "the cartridge selector starts focused and accepts horizontal pointer input");
        /* Verify both arrows are always visible and symmetrically centered on every tab. */
        OptNode *arrows[2] = {NULL, NULL};
        int found_arrows = 0;
        for (OptNode *c = selector->child; c; c = c->next)
            if (c->kind == KIND_IMAGE && found_arrows < 2) arrows[found_arrows++] = c;
        check(found_arrows == 2 && (arrows[0]->flags & NODE_VISIBLE) && (arrows[1]->flags & NODE_VISIBLE) &&
                  abs((arrows[0]->x + arrows[1]->x + arrows[1]->w) - selector->w) <= 1 &&
                  (caption->align & ALIGN_MASK) == ALIGN_CENTRE,
              "both pagination arrows are visible and symmetrically centered around the tab label");

        /* Loop forward (0 -> 1 -> 2 -> 0) and backward (0 -> 2 -> 1 -> 0), plus pointer clicks on arrows. */
        const int steps[] = {EVENT_RIGHT, EVENT_RIGHT, EVENT_RIGHT, EVENT_LEFT, EVENT_LEFT, EVENT_LEFT};
        int expected = 0;
        for (size_t t = 0; t < sizeof steps / sizeof *steps; ++t) {
            const int step = steps[t] == EVENT_RIGHT ? 1 : -1;
            expected = (expected + step + cases[i].count) % cases[i].count;
            if (t == 2 || t == 3) {
                focused = (s16)cases[i].back;
                binding_pointer(NativeOptions_PointerClick(owner, SECTION_ROW, step > 0 ? 0.82f : 0.29f), SECTION_ROW);
            } else {
                binding_input(SECTION_ROW, steps[t]);
            }
            OptNode *shown = on_page(cases[i].first[expected]);
            OptNode *other = on_page(cases[i].first[(expected + 1) % cases[i].count]);
            check(!strcmp((const char *)caption->text, cases[i].names[expected]) && selector->y == y &&
                      (arrows[0]->flags & NODE_VISIBLE) && (arrows[1]->flags & NODE_VISIBLE) &&
                      (shown->flags & NODE_VISIBLE) && !(other->flags & NODE_VISIBLE) &&
                      row_node(SECTION_ROW)->links[1] == shown && row_node(cases[i].back)->links[1] == selector &&
                      !switches && !returns && focused == SECTION_ROW,
                  "turning loops cleanly across all tabs in both directions with both arrows visible");
        }
        close_page(owner);
        check(!blocks, "closing frees the section archive and page");
    }
    check(NativeOptions_PointerValueRow(OPT_PAGE_CONTROL_SETTINGS, SECTION_ROW) &&
              NativeOptions_PointerClick(OPT_PAGE_CONTROL_SETTINGS, SECTION_ROW, 0.29f) == POINTER_STEP_LEFT &&
              NativeOptions_PointerClick(OPT_PAGE_CONTROL_SETTINGS, SECTION_ROW, 0.82f) == POINTER_STEP_RIGHT,
          "the same arrow click regions select control tabs");
}

/* The pointer as MENU.c drives it: the page's cell hit test first, then the menu's own focus and confirm, then the
 * game's next frame. */
static void binding_pointer_cell(enum PointerAction action, int row, float across)
{
    if (NativeOptions_PointerCell(owner, row, across, action)) {
        if (row >= 0) focused = (s16)row;
    } else if (row >= 0) {
        binding_pointer(action, row);
    }
    if (!s_bindings.asking) frame();
}

static const char *binding_text(int id)
{
    OptText *text = bindings_text(&s_live[page_of(owner) - k_pages], id);
    return text && text->text ? (const char *)text->text : "";
}

static int binding_bracket_reach; /* how far past the cell's right edge its brackets reach: the [X] */

static int binding_cell_bracketed(int index, int col)
{
    return n64c_native_ui_bind_focus_get(
        bindings_text(&s_live[page_of(owner) - k_pages], col == 0 ? OPT_VALUE_ID + BIND_FIRST + index : BIND_SECOND_ID + index),
        &binding_bracket_reach);
}

static int binding_mark_shown(void) { return (on_page(BIND_CLEAR_MARK_ID)->flags & NODE_VISIBLE) != 0; }

/* Where the pointer lies across action row 0: a few units into a column, or on that column's [X]. */
static float binding_across(int col, int on_clear)
{
    const int left = col == 0 ? s_bindings.prim_x : s_bindings.sec_x;
    const int x = on_clear ? left + s_bindings.cell_w - 1 : left + 2;
    return ((float)x + 0.5f) / (float)s_bindings.row_w;
}

/* Rev 2 cells on the PLAYER 1 keyboard and mouse scheme: the pointer hit tests Primary and Secondary on its own, the
 * focused cell wears the Player Stats brackets, a hovered bound cell offers an [X] that clears it without a capture,
 * a capture counts WAIT 4S down to WAIT 1S inside its cell with nothing under Go Back and clears the cell at zero, and a
 * plain right click binds the right mouse button. */
static void binding_cell_tests(int page)
{
    const int first = OPT_ROW_ID + BIND_FIRST;
    MwuiOptions now;
    owner = page;
    frame();
    const int action = s_bindings.actions[0];
    NativeBind (*kbm)[NATIVE_SLOT_COUNT] = controls.current.player[0].slot;
    check(s_bindings.row_w > 0 && s_bindings.cell_w > 0 && s_bindings.clear_w > 0 &&
              s_bindings.sec_x >= s_bindings.prim_x + s_bindings.cell_w,
          "the page records both columns and the [X] width in row units");
    int on_clear = 0;
    check(bindings_cell_at(0, s_bindings.prim_x - 1, &on_clear) == -1 &&
              bindings_cell_at(0, s_bindings.prim_x, &on_clear) == 0 && !on_clear &&
              bindings_cell_at(0, s_bindings.prim_x + s_bindings.cell_w - 1, &on_clear) == 0 && on_clear &&
              bindings_cell_at(0, s_bindings.sec_x, &on_clear) == 1 && !on_clear &&
              bindings_cell_at(0, s_bindings.sec_x + s_bindings.cell_w - 1, &on_clear) == 1 && on_clear &&
              bindings_cell_at(0, s_bindings.sec_x + s_bindings.cell_w, &on_clear) == -1,
          "Primary, Secondary and each bound cell's [X] hit test on their own bounds");

    menu_pointer_motion(); /* the mouse moves: the cursor shows */
    focused = OPT_ROW_ID + BIND_CATEGORY;
    frame();
    check(!binding_cell_bracketed(0, 0) && !binding_cell_bracketed(0, 1), "no cell wears brackets off the action rows");

    binding_pointer_cell(POINTER_HOVER, first, binding_across(0, 0));
    check(focused == first && s_bindings.slot == 0 && binding_cell_bracketed(0, 0) && !binding_cell_bracketed(0, 1),
          "hovering Primary focuses Primary with the gold corner brackets");
    OptNode *mark = on_page(BIND_CLEAR_MARK_ID);
    check(binding_mark_shown() && !strcmp(binding_text(BIND_CLEAR_MARK_ID), "[X]") &&
              mark->x + mark->w > s_bindings.prim_x && mark->x < s_bindings.sec_x,
          "a hovered bound Primary shows a gold [X] at its right edge");
    check(binding_cell_bracketed(0, 0) && binding_bracket_reach == s_bindings.clear_w,
          "the brackets reach past the narrowed words to hold the [X] inside the cell");
    binding_pointer_cell(POINTER_HOVER, first, binding_across(1, 0));
    check(focused == first && s_bindings.slot == 1 && binding_cell_bracketed(0, 1) && !binding_cell_bracketed(0, 0) &&
              binding_mark_shown() && mark->x >= s_bindings.sec_x,
          "hovering Secondary moves the brackets and the [X] to Secondary");
    binding_pointer_cell(POINTER_HOVER, first, 0.5f / (float)s_bindings.row_w);
    check(s_bindings.slot == 1 && !binding_mark_shown(), "the action name keeps the cell and shows no [X]");
    binding_pointer_cell(POINTER_HOVER, first, binding_across(1, 0));
    menu_pointer_pad_input(); /* a pad or key press hides the cursor and with it the [X] */
    frame();
    check(!binding_mark_shown() && binding_cell_bracketed(0, 1), "a hidden cursor hides the [X] and keeps the brackets");
    menu_pointer_motion();

    /* A click on Primary captures into Primary, and the countdown runs in the cell with no footer. */
    const int prim_slot = s_bindings.cell_slot[0][0];
    binding_pointer_cell(POINTER_CONFIRM, first, binding_across(0, 0));
    check(s_bindings.capturing && controls.slot == prim_slot && s_bindings.slot == 0 && binding_cell_bracketed(0, 0),
          "clicking Primary starts capture for Primary");
    for (int left = BINDING_CAPTURE_MS / 1000; left >= 1; --left) {
        char want[16];
        snprintf(want, sizeof want, "WAIT %dS", left);
        controls.countdown = left;
        frame();
        check(!strcmp(binding_text(OPT_VALUE_ID + BIND_FIRST), want) && !strcmp(binding_text(BIND_STATUS_ID), "") &&
                  strncmp(binding_text(BIND_SECOND_ID), "WAIT", 4) && !binding_mark_shown(),
              "the capturing cell counts WAIT 4S down to WAIT 1S with zero footer text");
    }
    {
        controls.countdown = 9; /* a reading past the limit still shows the first step */
        frame();
        check(BINDING_CAPTURE_MS == 4000 && !strcmp(binding_text(OPT_VALUE_ID + BIND_FIRST), "WAIT 4S"),
              "the capture lasts four seconds and opens on WAIT 4S");
        check(binding_text(OPT_VALUE_ID + BIND_FIRST) == s_bindings.countdown,
              "the countdown words live in the page's own storage, which outlasts the draw the widget keeps them from");
    }
    controls.countdown = 0;
    controls.polling = BINDING_CAPTURE_EXPIRED;
    frame();
    check(!s_bindings.capturing && controls.edit.kind == N64C_CONTROL_CLEAR && controls.edit.slot == prim_slot &&
              controls.edit.action == action && !strcmp(controls.edit.scheme, "kbm"),
          "an expired countdown asks to clear exactly the capturing slot");
    (void)menu_take(&now);
    frame();
    check(kbm[action][prim_slot].kind == NATIVE_BIND_NONE && !s_bindings.asking,
          "the expired cell is cleared to NONE instead of keeping the old binding");

    /* A click on Secondary captures into Secondary, where a plain right click binds the right mouse button. */
    frame();
    binding_pointer_cell(POINTER_CONFIRM, first, binding_across(1, 0));
    check(s_bindings.capturing && controls.slot == s_bindings.cell_slot[0][1] && s_bindings.slot == 1,
          "clicking Secondary starts capture for Secondary");
    controls.countdown = 4;
    frame();
    check(!strcmp(binding_text(BIND_SECOND_ID), "WAIT 4S") && !strcmp(binding_text(BIND_STATUS_ID), ""),
          "Secondary shows WAIT 4S and nothing sits under Go Back");
    controls.result = (NativeBind){NATIVE_BIND_MOUSE_BUTTON, 0, 3 /* SDL_BUTTON_RIGHT */};
    controls.polling = 1;
    frame();
    (void)menu_take(&now);
    frame();
    const int right_slot = controls.edit.slot;
    check(controls.edit.kind == CONTROL_BIND && kbm[action][right_slot].kind == NATIVE_BIND_MOUSE_BUTTON &&
              kbm[action][right_slot].code == 3,
          "a direct right click binds Mouse Right with no Shift");

    /* The [X] on a hovered bound cell clears that slot at once, with no capture. */
    int col = s_bindings.cell_slot[0][0] == right_slot ? 0 : 1;
    check(s_bindings.cell_slot[0][col] == right_slot, "the right button shows in a cell of the row");
    binding_pointer_cell(POINTER_HOVER, first, binding_across(col, 1));
    const int starts = controls.starts;
    check(binding_mark_shown() && NativeOptions_PointerCell(page, first, binding_across(col, 1), POINTER_CONFIRM),
          "the page takes a click on the [X]");
    check(controls.starts == starts && !s_bindings.capturing && controls.edit.kind == N64C_CONTROL_CLEAR &&
              controls.edit.slot == right_slot,
          "clicking the [X] clears that slot without entering capture");
    (void)menu_take(&now);
    frame();
    check(kbm[action][right_slot].kind == NATIVE_BIND_NONE, "the [X] leaves the slot at NONE");
    binding_pointer_cell(POINTER_HOVER, -1, 0.0f);
    check(!binding_mark_shown(), "leaving the rows hides the [X]");
    menu_pointer_pad_input();
    focused = first;
    frame();
}

/* Rev 2 cells on a gamepad scheme: Left and Right toggle the bracketed cell, Up and Down keep the column across rows,
 * Pad X (the adapter's clear, as Delete) clears the focused slot, and the countdown clears a pad cell at zero. */
static void binding_pad_cell_tests(int page)
{
    const int first = OPT_ROW_ID + BIND_FIRST;
    const int pad_primary = NATIVE_DEV_GAMEPAD * NATIVE_SLOTS_PER_DEVICE;
    MwuiOptions now;
    owner = page;
    menu_pointer_pad_input();
    focused = first;
    frame();
    const int action = s_bindings.actions[0];
    check(s_bindings.is_pad && s_bindings.slot == 0 && binding_cell_bracketed(0, 0) && !binding_cell_bracketed(0, 1) &&
              !binding_mark_shown(),
          "a gamepad starts on the bracketed Primary cell with no [X]");
    binding_input(first, EVENT_RIGHT);
    check(s_bindings.slot == 1 && binding_cell_bracketed(0, 1) && !binding_cell_bracketed(0, 0),
          "gamepad Right moves the brackets to Secondary");
    binding_input(first, EVENT_LEFT);
    check(s_bindings.slot == 0 && binding_cell_bracketed(0, 0) && !binding_cell_bracketed(0, 1),
          "gamepad Left moves the brackets back to Primary");
    binding_input(first, EVENT_RIGHT);
    binding_navigation(NULL, EVENT_DOWN, 1);
    frame();
    check(focused == first + 1 && s_bindings.slot == 1 && binding_cell_bracketed(1, 1) && !binding_cell_bracketed(0, 1),
          "gamepad Down moves to the next row and keeps the Secondary column");
    binding_navigation(NULL, EVENT_UP, 1);
    frame();
    check(focused == first && binding_cell_bracketed(0, 1), "gamepad Up comes back to the first row");

    controls.clear = true; /* Pad X, through the adapter's clear (test_binding_menu proves the button) */
    frame();
    check(controls.edit.kind == N64C_CONTROL_CLEAR && !strcmp(controls.edit.scheme, "pad:p2:1") &&
              controls.edit.action == action && controls.edit.slot == pad_primary + 1,
          "Pad X clears the focused Secondary pad slot");
    (void)menu_take(&now);
    frame();
    const NativePadScheme *scheme = native_binds_pad_find(&controls.current, "pad:p2:1");
    check(scheme && scheme->map.slot[action][1].kind == NATIVE_BIND_NONE, "the cleared pad slot reads NONE");

    binding_input(first, EVENT_LEFT);
    binding_input(first, EVENT_ACCEPT);
    check(s_bindings.capturing && controls.slot == pad_primary, "A starts capture for the focused Primary pad cell");
    controls.countdown = 3;
    frame();
    check(!strcmp(binding_text(OPT_VALUE_ID + BIND_FIRST), "WAIT 3S") && !strcmp(binding_text(BIND_STATUS_ID), ""),
          "the pad capture counts down in its cell with no footer");
    controls.countdown = 0;
    controls.polling = BINDING_CAPTURE_EXPIRED;
    frame();
    check(controls.edit.kind == N64C_CONTROL_CLEAR && controls.edit.slot == pad_primary &&
              !strcmp(controls.edit.scheme, "pad:p2:1"),
          "the pad countdown clears its slot at zero");
    (void)menu_take(&now);
    frame();
    scheme = native_binds_pad_find(&controls.current, "pad:p2:1");
    check(scheme && scheme->map.slot[action][0].kind == NATIVE_BIND_NONE && !s_bindings.asking,
          "the expired pad cell reads NONE");
}

/* Rulings 2097: each device alone reaches everything on Game Bindings. Keys and a pad arrive as the same menu
 * events (arrows or the D-pad, Enter or A, Esc or B), their clear as Delete or Pad X; the mouse drives it all by
 * pointer: the player and category arrows, either cell, the [X], RESET DEFAULTS and its YES, and Go Back. */
static void binding_single_device_tests(void)
{
    const int page = OPT_PAGE_BINDINGS;
    const int category = OPT_ROW_ID + BIND_CATEGORY;
    const int first = OPT_ROW_ID + BIND_FIRST;
    const int reset = OPT_ROW_ID + BIND_RESET;
    MwuiOptions now;
    for (int device = 0; device < 3; ++device) {
        const int mouse = device == 1, pad = device == 2;
        const char *name = device == 0 ? "keyboard" : mouse ? "mouse" : "gamepad";
        char message[128];
        controls.current = controls.defaults;
        selected_player = pad ? 1 : 0;
        native_look_scheme(selected_player, BIND_PC);
        stack_is(2, OPT_PAGE_CONTROL_SETTINGS, page, 0, 0);
        open_page(page);
        if (mouse) menu_pointer_motion();
        else menu_pointer_pad_input();
        focused = SECTION_ROW;
        frame();
        const char *player = pad ? "PLAYER 2" : "PLAYER 1";
        check(!strcmp((const char *)((OptText *)on_page(SECTION_LABEL))->text, player), "the device's player opens");

        /* The player selector turns and turns back. */
        if (mouse) binding_pointer(NativeOptions_PointerClick(page, SECTION_ROW, 0.82f), SECTION_ROW);
        else binding_input(SECTION_ROW, EVENT_RIGHT);
        const int turned = strcmp((const char *)((OptText *)on_page(SECTION_LABEL))->text, player) != 0;
        if (mouse) binding_pointer(NativeOptions_PointerClick(page, SECTION_ROW, 0.29f), SECTION_ROW);
        else binding_input(SECTION_ROW, EVENT_LEFT);
        snprintf(message, sizeof message, "%s alone turns the player selector and back", name);
        check(turned && !strcmp((const char *)((OptText *)on_page(SECTION_LABEL))->text, player), message);

        /* The category selector steps to COMBAT. */
        if (mouse) {
            binding_pointer(NativeOptions_PointerClick(page, category, 0.82f), category);
        } else {
            binding_navigation(NULL, EVENT_DOWN, 1);
            binding_input(focused, EVENT_RIGHT);
        }
        snprintf(message, sizeof message, "%s alone switches the category", name);
        check(binding_value_is(BIND_CATEGORY, "COMBAT"), message);
        frame();
        const int action = s_bindings.actions[0];

        /* Secondary of the first row: focus, capture, bind. */
        if (mouse) {
            binding_pointer_cell(POINTER_HOVER, first, binding_across(1, 0));
            binding_pointer_cell(POINTER_CONFIRM, first, binding_across(1, 0));
        } else {
            binding_navigation(NULL, EVENT_DOWN, 1);
            binding_input(focused, EVENT_RIGHT);
            binding_input(focused, EVENT_ACCEPT);
        }
        snprintf(message, sizeof message, "%s alone selects Secondary and starts its capture", name);
        check(focused == first && s_bindings.slot == 1 && s_bindings.capturing && binding_cell_bracketed(0, 1), message);
        controls.result = pad ? (NativeBind){NATIVE_BIND_PAD_BUTTON, 0, 9}
                              : mouse ? (NativeBind){NATIVE_BIND_MOUSE_BUTTON, 0, 3} : (NativeBind){NATIVE_BIND_KEY, 0, 2};
        controls.polling = 1;
        frame();
        (void)menu_take(&now);
        frame();
        const int bound_slot = controls.edit.slot;
        snprintf(message, sizeof message, "%s alone rebinds the Secondary cell", name);
        check(controls.edit.kind == CONTROL_BIND && controls.edit.action == action && !s_bindings.asking, message);

        /* Primary of the same row: focus and clear. */
        if (mouse) {
            binding_pointer_cell(POINTER_HOVER, first, binding_across(0, 1));
            binding_pointer_cell(POINTER_CONFIRM, first, binding_across(0, 1));
        } else {
            binding_input(focused, EVENT_LEFT);
            controls.clear = true; /* Delete on a keyboard, Pad X on a gamepad */
            frame();
        }
        snprintf(message, sizeof message, "%s alone selects Primary and clears it", name);
        check(s_bindings.slot == 0 && controls.edit.kind == N64C_CONTROL_CLEAR && controls.edit.action == action &&
                  controls.edit.slot != bound_slot && !s_bindings.capturing, message);
        (void)menu_take(&now);
        frame();

        /* RESET DEFAULTS and its YES. */
        if (mouse) {
            binding_pointer(POINTER_CONFIRM, reset);
        } else {
            for (int step = 0; step < BIND_VISIBLE + 2 && focused != reset; ++step) binding_navigation(NULL, EVENT_DOWN, 1);
            binding_input(focused, EVENT_ACCEPT);
        }
        snprintf(message, sizeof message, "%s alone opens RESET DEFAULTS", name);
        check(switch_opened == OPT_PAGE_BINDINGS_RESET, message);
        stack_is(3, OPT_PAGE_CONTROL_SETTINGS, page, OPT_PAGE_BINDINGS_RESET, 0);
        open_page(OPT_PAGE_BINDINGS_RESET);
        if (mouse) {
            confirm_pointer(CONFIRM_YES);
        } else {
            binding_input(CONFIRM_YES, EVENT_ACCEPT); /* Left from the NO it opens on, then Enter or A */
        }
        confirm_closes();
        snprintf(message, sizeof message, "%s alone answers YES and resets the scheme", name);
        check(controls.edit.kind == CONTROL_RESET && !strcmp(controls.edit.scheme, pad ? "pad:p2:1" : "kbm"),
              message);
        close_page(OPT_PAGE_BINDINGS_RESET);
        owner = page;
        stack_is(2, OPT_PAGE_CONTROL_SETTINGS, page, 0, 0);
        (void)menu_take(&now);
        frame();

        /* Go Back: Esc or B anywhere, a right click for the mouse. */
        focused = first;
        if (mouse) binding_pointer(POINTER_BACK, -1);
        else binding_input(first, EVENT_BACK);
        snprintf(message, sizeof message, "%s alone goes back", name);
        check(fade.mode == FADE_CLOSING, message);
        fade.mode = FADE_CLOSED;
        frame();
        close_page(page);
    }
    menu_pointer_pad_input();
    selected_player = 0;
    controls.current = controls.defaults;
    native_look_scheme(0, BIND_NORMAL);
    native_look_scheme(1, BIND_NORMAL);
}

static void binding_tests(void)
{
    const int page = OPT_PAGE_BINDINGS;
    const int category = OPT_ROW_ID + BIND_CATEGORY;
    const int first = OPT_ROW_ID + BIND_FIRST;
    const int reset = OPT_ROW_ID + BIND_RESET;
    MwuiOptions now;
    controls.devices = (1u << NATIVE_DEV_COUNT) - 1;
    memset(&controls.defaults, 0, sizeof controls.defaults);
    native_binds_defaults(&controls.defaults);
    controls.defaults.device_override[0] = (1u << NATIVE_DEV_KEYBOARD) | (1u << NATIVE_DEV_MOUSE);
    controls.defaults.player[0].slot[NATIVE_ACT_STICK_UP][0] = (NativeBind){NATIVE_BIND_KEY, 0, 1};
    controls.defaults.player[0].slot[NATIVE_ACT_STICK_UP][1] = (NativeBind){0};
    controls.defaults.player[0].slot[NATIVE_ACT_MENU_DOWN][4] = (NativeBind){NATIVE_BIND_MOUSE_BUTTON, 0, 5};
    (void)native_binds_pad_set(&controls.defaults, "pad:p2:1", 1, NATIVE_ACT_CUP, 0, (NativeBind){0});
    (void)native_binds_pad_set(&controls.defaults, "pad:p2:1", 1, NATIVE_ACT_LOOK_UP, 0, (NativeBind){0});
    (void)native_binds_pad_set(&controls.defaults, "pad:p2:1", 1, NATIVE_ACT_STICK_UP, 0,
                             (NativeBind){NATIVE_BIND_PAD_AXIS, -1, 3});
    (void)native_binds_pad_set(&controls.defaults, "pad:p2:1", 1, NATIVE_ACT_STICK_UP, 1, (NativeBind){0});
    controls.current = controls.defaults;

    /* Unplugged player skipping: only PLAYER 1 plugged in hides top arrows and ignores Left/Right on PLAYER 1. */
    assign_host.view = (AssignView){0};
    assign_host.view.count = 1;
    snprintf(assign_host.view.row[0].id, sizeof assign_host.view.row[0].id, "kbm");
    snprintf(assign_host.view.row[0].name, sizeof assign_host.view.row[0].name, "Keyboard and mouse");
    assign_host.view.row[0].player = 1;
    selected_player = 2; /* unplugged PLAYER 3 must snap to plugged PLAYER 1 */
    stack_is(2, OPT_PAGE_CONTROL_SETTINGS, page, 0, 0);
    open_page(page);
    {
        OptNode *sel = on_page(SECTION_ROW);
        OptNode *sl = opt_selector_arrow(sel, OPT_ARROW_LEFT_ID);
        OptNode *sr = opt_selector_arrow(sel, OPT_ARROW_RIGHT_ID);
        OptNode *cat = on_page(category);
        OptNode *cl = opt_selector_arrow(cat, OPT_ARROW_LEFT_ID);
        OptNode *cr = opt_selector_arrow(cat, OPT_ARROW_RIGHT_ID);
        check(!strcmp((const char *)((OptText *)on_page(SECTION_LABEL))->text, "PLAYER 1") &&
                  sl && sr && !(sl->flags & NODE_VISIBLE) && !(sr->flags & NODE_VISIBLE),
              "unplugged initial selection snaps to plugged PLAYER 1 with top arrows hidden");
        check(cl && cr && (cl->flags & NODE_VISIBLE) && (cr->flags & NODE_VISIBLE) &&
                  cat->y > sel->y && cat->y < on_page(BIND_PRIMARY_HEADING)->y &&
                  row_node(SECTION_ROW)->links[1] == cat,
              "CATEGORY sits directly under PLAYER as a proper < > selector with visible arrows");
        binding_input(SECTION_ROW, EVENT_RIGHT);
        check(!strcmp((const char *)((OptText *)on_page(SECTION_LABEL))->text, "PLAYER 1"),
              "unplugged players cannot be selected by stepping right");
        binding_input(SECTION_ROW, EVENT_LEFT);
        check(!strcmp((const char *)((OptText *)on_page(SECTION_LABEL))->text, "PLAYER 1"),
              "unplugged players cannot be selected by stepping left");
    }
    close_page(page);

    /* Plug in PLAYER 1 (kbm) and PLAYER 3 (pad:p2:1) leaving PLAYER 2 and PLAYER 4 unplugged. */
    assign_host.view.count = 2;
    snprintf(assign_host.view.row[1].id, sizeof assign_host.view.row[1].id, "pad:p2:1");
    snprintf(assign_host.view.row[1].name, sizeof assign_host.view.row[1].name, "Pad Three");
    assign_host.view.row[1].player = 3;
    selected_player = 0;
    stack_is(2, OPT_PAGE_CONTROL_SETTINGS, page, 0, 0);
    open_page(page);
    {
        OptNode *sel = on_page(SECTION_ROW);
        OptNode *sl = opt_selector_arrow(sel, OPT_ARROW_LEFT_ID);
        OptNode *sr = opt_selector_arrow(sel, OPT_ARROW_RIGHT_ID);
        check(sl && sr && (sl->flags & NODE_VISIBLE) && (sr->flags & NODE_VISIBLE),
              "two plugged players show top < > selector arrows");
        binding_input(SECTION_ROW, EVENT_RIGHT);
        check(!strcmp((const char *)((OptText *)on_page(SECTION_LABEL))->text, "PLAYER 3") && pulse_player == 3,
              "stepping right skips unplugged PLAYER 2 and lands on plugged PLAYER 3");
        binding_input(SECTION_ROW, EVENT_RIGHT);
        check(!strcmp((const char *)((OptText *)on_page(SECTION_LABEL))->text, "PLAYER 1") && pulse_player == 1,
              "stepping right skips unplugged PLAYER 4 and wraps to PLAYER 1");
        binding_input(SECTION_ROW, EVENT_LEFT);
        check(!strcmp((const char *)((OptText *)on_page(SECTION_LABEL))->text, "PLAYER 3") && pulse_player == 3,
              "stepping left skips unplugged PLAYER 4 and lands on PLAYER 3");
        /* Unplugging PLAYER 3 while focused snaps cleanly back to PLAYER 1. */
        assign_host.view.row[1].player = 0;
        frame();
        check(!strcmp((const char *)((OptText *)on_page(SECTION_LABEL))->text, "PLAYER 1") && pulse_player == 1,
              "unplugging active player snaps back to plugged PLAYER 1");
    }
    close_page(page);

    /* Restore PLAYER 1 (kbm) and PLAYER 2 (pad:p2:1) for layout, category, capture, conflict, and reset checks. */
    assign_host.view.row[1].player = 2;
    selected_player = 1;
    for (int layout = BIND_NORMAL; layout <= BIND_PC; ++layout) {
        native_look_scheme(1, layout);
        stack_is(2, OPT_PAGE_CONTROL_SETTINGS, page, 0, 0);
        open_page(page);
        const OptNode *panel = on_page(77);
        const OptNode *heading = on_page(BIND_PRIMARY_HEADING);
        const OptNode *status = on_page(BIND_STATUS_ID);
        check(controls.view && panel->y >= 0 && panel->y + panel->h <= panel->parent->h &&
                  heading->y < on_page(first)->y && heading->y == on_page(BIND_SECONDARY_HEADING)->y &&
                  on_page(80)->y < status->y && status->y + status->h < panel->h,
              "both headings and the status fit the binding panel");
        check(!strcmp((const char *)((OptText *)on_page(SECTION_LABEL))->text, "PLAYER 2") && pulse_player == 2,
              "bindings top selector shows PLAYER 2 and pulses player 2 gamepad");
        check(!strcmp((const char *)((OptText *)status)->text, ""),
              "idle bindings status line has no row count clutter");
        check(s_bindings.is_pad == 1, "player 2 with pad uses gamepad bindings directly without an input selector");
        unsigned visited = 0;
        for (int group = 0; group < BIND_CATEGORY_COUNT; ++group) {
            if (bindings_category_count(layout, group) == 0) continue;
            check(s_bindings.count >= 1 && s_bindings.count <= BIND_VISIBLE,
                  "each category is capped to at most 6 controls");
            check(binding_value_is(BIND_CATEGORY, k_binding_categories[group]), "category selector steps right");
            binding_input(first, EVENT_FRAME);
            for (int i = 0; i < s_bindings.count; ++i) {
                const int action = s_bindings.action;
                check(!(visited & (1u << action)) && native_binding_category(layout, action) == group,
                      "moving down reaches each action in its category exactly once");
                visited |= 1u << action;
                if (i + 1 < s_bindings.count) {
                    binding_navigation(NULL, EVENT_DOWN, 1);
                    frame();
                }
            }
            for (int i = s_bindings.count - 1; i > 0; --i) {
                binding_navigation(NULL, EVENT_UP, 1);
                frame();
                check(s_bindings.action == s_bindings.actions[i - 1], "moving up reaches each preceding action");
            }
            binding_input(category, EVENT_RIGHT);
        }
        for (int action = 0; action < NATIVE_ALL_ACT_COUNT; ++action)
            check(!!(visited & (1u << action)) == !!binding_action_label(layout, action),
                  "every editable action is reachable in this layout");
        binding_input(category, EVENT_LEFT);
        check(binding_value_is(BIND_CATEGORY, "MENU ACTIONS"), "moving left wraps from movement to menu actions");
        binding_input(category, EVENT_RIGHT);
        close_page(page);
    }

    /* Switch to PLAYER 1 (kbm) and verify unified KBM columns, scale_x == 1.0f, conflicts, capture, clear, and reset. */
    selected_player = 0;
    native_look_scheme(0, BIND_PC);
    stack_is(2, OPT_PAGE_CONTROL_SETTINGS, page, 0, 0);
    open_page(page);
    check(!strcmp((const char *)((OptText *)on_page(SECTION_LABEL))->text, "PLAYER 1") && pulse_player == 1,
          "PLAYER 1 selector shows PLAYER 1 and pulses player 1");
    check(!s_bindings.is_pad && binding_value_is(BIND_FIRST, "I") &&
              !strcmp((const char *)bindings_text(&s_live[page_of(page) - k_pages], BIND_SECOND_ID)->text, "NONE"),
          "player 1 starts with unified KBM primary and secondary columns");
    check(on_page(OPT_VALUE_ID + BIND_CATEGORY)->scale_x == 1.0f &&
              on_page(BIND_PRIMARY_HEADING)->scale_x == 1.0f &&
              on_page(BIND_SECONDARY_HEADING)->scale_x == 1.0f &&
              on_page(OPT_VALUE_ID + BIND_FIRST)->scale_x == 1.0f &&
              on_page(BIND_SECOND_ID)->scale_x == 1.0f,
          "bindings text keeps horizontal scale 1.0");
    check(NativeOptions_PointerValueRow(page, category) &&
              NativeOptions_PointerClick(page, category, 0.29f) == POINTER_STEP_LEFT &&
              NativeOptions_PointerClick(page, category, 0.82f) == POINTER_STEP_RIGHT,
          "category < > selector supports pointer left and right arrow clicks");

    /* Turning the top PLAYER selector right moves to PLAYER 2 (pad:p2:1) and pulses player 2. */
    binding_input(SECTION_ROW, EVENT_RIGHT);
    check(!strcmp((const char *)((OptText *)on_page(SECTION_LABEL))->text, "PLAYER 2") &&
              pulse_player == 2 && s_bindings.is_pad && binding_value_is(BIND_FIRST, "RS UP"),
          "turning top selector to PLAYER 2 switches to its gamepad bindings and pulses player 2");
    binding_input(SECTION_ROW, EVENT_LEFT);
    check(!strcmp((const char *)((OptText *)on_page(SECTION_LABEL))->text, "PLAYER 1") &&
              pulse_player == 1 && !s_bindings.is_pad,
          "turning top selector back to PLAYER 1 restores unified KBM bindings");

    /* Left/Right on an action row toggles Primary/Secondary without a SLOT row. */
    binding_input(first, EVENT_RIGHT);
    check(s_bindings.slot == 1 && on_page(BIND_SECONDARY_HEADING)->alpha == 255 &&
              on_page(BIND_PRIMARY_HEADING)->alpha == 180,
          "action left and right choose primary or secondary column");
    binding_pointer(POINTER_CONFIRM, first);
    check(controls.player == 0 && controls.action == NATIVE_ACT_STICK_UP &&
              NativeOptions_PointerFocusLocked(page), "click captures the selected player and secondary slot");
    binding_input(first, EVENT_BACK);
    check(controls.cancels == 1 && !NativeOptions_PointerFocusLocked(page), "back cancels capture in place");

    binding_input(first, EVENT_ACCEPT);
    controls.result = (NativeBind){NATIVE_BIND_KEY, 0, 2};
    controls.polling = 1;
    frame();
    (void)menu_take(&now);
    frame();
    check(!strcmp(controls.edit.scheme, "kbm") &&
              controls.current.player[0].slot[NATIVE_ACT_STICK_UP][1].code == 2,
          "captured keyboard input applies to kbm scheme");

    /* Duplicate bind inside kbm scheme shows '! ' conflict mark. */
    controls.current.player[0].slot[NATIVE_ACT_STICK_DOWN][1] = (NativeBind){NATIVE_BIND_KEY, 0, 2};
    frame();
    check(strncmp((const char *)bindings_text(&s_live[page_of(page) - k_pages], BIND_SECOND_ID)->text, "! ", 2) == 0,
          "in scheme conflict marks both cells");
    controls.current.player[0].slot[NATIVE_ACT_STICK_DOWN][1] = (NativeBind){0};
    frame();

    binding_input(first, EVENT_ACCEPT);
    controls.result.code = 3;
    controls.polling = 1;
    frame();
    controls.error = "bindings: conflict with MOVE BACK";
    (void)menu_take(&now);
    frame();
    check(!strcmp((const char *)((OptText *)on_page(BIND_STATUS_ID))->text, "BINDINGS: CONFLICT WITH MOVE BACK") &&
              controls.current.player[0].slot[NATIVE_ACT_STICK_UP][1].code == 2, "conflict identifies the incumbent");
    controls.error = NULL;
    controls.clear = true;
    frame();
    (void)menu_take(&now);
    frame();
    check(controls.edit.kind == N64C_CONTROL_CLEAR && !strcmp(controls.edit.scheme, "kbm") &&
              !controls.current.player[0].slot[NATIVE_ACT_STICK_UP][1].kind,
          "clear shortcut erases the focused kbm slot");

    /* Without any INPUT selector, capturing a mouse button on a KBM cell binds mouse directly and replaces cleanly. */
    binding_pointer(POINTER_CONFIRM, first);
    controls.result = (NativeBind){NATIVE_BIND_MOUSE_BUTTON, 0, 5};
    controls.polling = 1;
    frame();
    (void)menu_take(&now);
    frame();
    check(!strcmp(controls.edit.scheme, "kbm") && controls.edit.slot == 4 &&
              !strcmp((const char *)bindings_text(&s_live[page_of(page) - k_pages], BIND_SECOND_ID)->text, "MOUSE 5"),
          "mouse capture applies directly inside unified KBM without an input selector");

    /* Focused scheme reset on kbm touches kbm only and leaves pad:p2:1 untouched. */
    binding_cell_tests(page);
    check(caption_is(reset, "RESET DEFAULTS", on_page(reset)->w, ALIGN_CENTRE),
          "GAME BINDINGS exposes RESET DEFAULTS");
    {
        int clear_rows = 0;
        for (size_t r = 0; r < sizeof k_bindings_rows / sizeof *k_bindings_rows; ++r)
            clear_rows += k_bindings_rows[r].caption && !strcmp(k_bindings_rows[r].caption, "CLEAR");
        check(!clear_rows && reset == OPT_ROW_ID + BIND_FIRST + BIND_VISIBLE && !on_page(reset + 1) &&
                  k_bindings_rows[BIND_RESET + 1].kind == ROW_BACK,
              "the CLEAR row is gone: RESET DEFAULTS follows the last action row and Go Back follows it");
    }
    binding_input(reset, EVENT_ACCEPT);
    check(switch_opened == OPT_PAGE_BINDINGS_RESET, "reset has a confirmation");
    stack_is(3, OPT_PAGE_CONTROL_SETTINGS, page, OPT_PAGE_BINDINGS_RESET, 0);
    open_page(OPT_PAGE_BINDINGS_RESET);
    check(native_ui_scene_focus() == CONFIRM_NO, "confirmation defaults to No");
    binding_input(CONFIRM_YES, EVENT_ACCEPT);
    confirm_closes();
    check(controls.edit.kind == CONTROL_RESET && !strcmp(controls.edit.scheme, "kbm"),
          "reset targets the focused kbm scheme");
    close_page(OPT_PAGE_BINDINGS_RESET);
    owner = page;
    stack_is(2, OPT_PAGE_CONTROL_SETTINGS, page, 0, 0);
    (void)menu_take(&now);
    frame();
    const NativePadScheme *p2_after = native_binds_pad_find(&controls.current, "pad:p2:1");
    check(p2_after && p2_after->map.slot[NATIVE_ACT_STICK_UP][0].code == 3,
          "resetting kbm leaves pad:p2:1 untouched");

    /* Focused scheme reset on PLAYER 2 gamepad touches pad:p2:1 only and leaves kbm untouched. */
    controls.current.player[0].slot[NATIVE_ACT_STICK_UP][1] = (NativeBind){NATIVE_BIND_KEY, 0, 4};
    binding_input(SECTION_ROW, EVENT_RIGHT);
    check(!strcmp((const char *)((OptText *)on_page(SECTION_LABEL))->text, "PLAYER 2") && s_bindings.is_pad,
          "switching to PLAYER 2 focuses its gamepad scheme");
    binding_pad_cell_tests(page);
    binding_input(reset, EVENT_ACCEPT);
    check(switch_opened == OPT_PAGE_BINDINGS_RESET, "gamepad RESET DEFAULTS opens confirmation");
    stack_is(3, OPT_PAGE_CONTROL_SETTINGS, page, OPT_PAGE_BINDINGS_RESET, 0);
    open_page(OPT_PAGE_BINDINGS_RESET);
    check(native_ui_scene_focus() == CONFIRM_NO, "gamepad reset confirmation defaults to No");
    binding_input(CONFIRM_YES, EVENT_ACCEPT);
    confirm_closes();
    check(controls.edit.kind == CONTROL_RESET && !strcmp(controls.edit.scheme, "pad:p2:1"),
          "reset targets the focused gamepad scheme");
    close_page(OPT_PAGE_BINDINGS_RESET);
    owner = page;
    stack_is(2, OPT_PAGE_CONTROL_SETTINGS, page, 0, 0);
    (void)menu_take(&now);
    frame();
    NativePadMap pad_defaults;
    native_binds_pad_defaults(&pad_defaults);
    p2_after = native_binds_pad_find(&controls.current, "pad:p2:1");
    check(p2_after && p2_after->map.slot[NATIVE_ACT_STICK_UP][0].code == pad_defaults.slot[NATIVE_ACT_STICK_UP][0].code &&
              p2_after->map.slot[NATIVE_ACT_DLEFT][0].kind == NATIVE_BIND_PAD_BUTTON &&
              p2_after->map.slot[NATIVE_ACT_DLEFT][0].code == 2 /* SDL_GAMEPAD_BUTTON_WEST */ &&
              p2_after->map.slot[NATIVE_ACT_DRIGHT][0].kind == NATIVE_BIND_PAD_BUTTON &&
              p2_after->map.slot[NATIVE_ACT_DRIGHT][0].code == 1 /* SDL_GAMEPAD_BUTTON_EAST */ &&
              p2_after->map.slot[NATIVE_ACT_A][0].kind == NATIVE_BIND_PAD_AXIS &&
              p2_after->map.slot[NATIVE_ACT_A][0].code == 4 /* SDL_GAMEPAD_AXIS_LEFT_TRIGGER */ &&
              controls.current.player[0].slot[NATIVE_ACT_STICK_UP][1].code == 4,
          "resetting pad:p2:1 restores gamepad defaults with WEST prev, EAST next, L2 wheel and leaves kbm untouched");

    /* Switch PLAYER 2 to PC Combat category and verify updated default caps display across pad families with zero conflicts. */
    native_look_scheme(1, BIND_PC);
    s_bindings.layout = BIND_PC;
    s_bindings.category = BIND_COMBAT;
    bindings_category();
    {
        static const struct {
            InputFamily family;
            const char *wheel, *prev, *next;
        } families[] = {
            {INPUT_FAMILY_XBOX, "xbox_lt", "xbox_x", "xbox_b"},
            {INPUT_FAMILY_PS4, "ps_l2", "ps_square", "ps_circle"},
            {INPUT_FAMILY_SWITCH, "switch_zl", "switch_y", "switch_a"},
        };
        const InputFamily saved_family = input_player_family(1);
        for (size_t fi = 0; fi < sizeof families / sizeof *families; ++fi) {
            input_set_player_family(1, families[fi].family);
            frame();
            int found_wheel = 0, found_prev = 0, found_next = 0, any_conflict = 0;
            for (int i = 0; i < s_bindings.count; ++i) {
                if (!strncmp(s_bindings.labels[i][0], "! ", 2) || !strncmp(s_bindings.labels[i][1], "! ", 2))
                    any_conflict = 1;
                if (s_bindings.actions[i] == NATIVE_ACT_A && s_bindings.cap_ok[i][0] &&
                    !strcmp(s_bindings.caps[i][0].icon, families[fi].wheel))
                    found_wheel = 1;
                if (s_bindings.actions[i] == NATIVE_ACT_DLEFT && s_bindings.cap_ok[i][0] &&
                    !strcmp(s_bindings.caps[i][0].icon, families[fi].prev))
                    found_prev = 1;
                if (s_bindings.actions[i] == NATIVE_ACT_DRIGHT && s_bindings.cap_ok[i][0] &&
                    !strcmp(s_bindings.caps[i][0].icon, families[fi].next))
                    found_next = 1;
            }
            check(found_wheel && found_prev && found_next && !any_conflict,
                  "PC Combat gamepad bindings display L2 wheel, WEST prev weapon, and EAST next weapon with zero conflicts");
        }
        input_set_player_family(1, saved_family);
    }

    binding_input(80, EVENT_ACCEPT);
    check(fade.mode == FADE_CLOSING && pulse_player == 0, "Go Back stops pulse and starts return transition");
    fade.mode = FADE_CLOSED;
    frame();
    check(return_to == OPT_PAGE_CONTROL_SETTINGS, "Go Back returns to the page it came from");
    close_page(page);
    check(!controls.view && blocks == 0, "closing releases the page and shortcuts");
    selected_player = 0;
    native_look_scheme(0, BIND_NORMAL);
    native_look_scheme(1, BIND_NORMAL);
}

static void game_tests(void)
{
    static const struct { int mode, bot, enabled; } cases[] = {
        {0, 0, 0}, {0, 1, 1}, {1, 1, 0}, {2, 1, 0}, {3, 1, 0}, {4, 1, 0},
    };
    enum { GAME_SKIP_INTRO_ROW = 4, GAME_MOD_ROW = 5, GAME_N64_FRAG_ROW = 6, GAME_N64_FLYOVER_ROW = 7 };
    MwuiOptions options;
    size_t i;
    int resume_choice;

    options_default(&options);
    const PresentationCaps caps = {0};
    menu_configure(&options, 0, &caps);
    for (i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        controller_mode = cases[i].mode;
        bot_seats[7] = cases[i].bot;
        stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_GAME, 0);
        open_page(OPT_PAGE_GAME);
        check(!!(on_page(OPT_ROW_ID + GAME_BOT_ROW)->flags & NODE_VISIBLE) == cases[i].enabled &&
                  !(on_page(OPT_ROW_ID + GAME_BOT_ROW)->flags & NODE_DISABLED),
              "BOT CONFIGURATION is hidden when inapplicable instead of faded, and visible when bots are seated");
        binding_input(OPT_ROW_ID + GAME_BOT_ROW, EVENT_ACCEPT);
        check(switches == cases[i].enabled && (!switches || switch_opened == GAME_PAGE_BOTS),
              "only an applicable BOT CONFIGURATION opens the game's bot overlay");
        close_page(OPT_PAGE_GAME);
    }

    controller_mode = bot_seats[7] = 0;
    blood_color = 1;
    two_player_layout = 0;
    mod_selection = 0;
    open_page(OPT_PAGE_GAME);
    check(read_index == GAME_PAGE_PLAYER && list_count == 9 && wrap_count == 3 && wrapped[1] == 80 &&
              label_is(OPT_ROW_ID, "BLOOD COLOR:") &&
              label_is(OPT_ROW_ID + 1, "2 PLAYER LAYOUT:") &&
              label_is(OPT_ROW_ID + 2, "3 PLAYER LAYOUT:") &&
              !(on_page(OPT_ROW_ID + GAME_BOT_ROW)->flags & NODE_VISIBLE) &&
              label_is(OPT_ROW_ID + GAME_N64_FRAG_ROW, "FRAG TAG BUG:") &&
              label_is(OPT_ROW_ID + GAME_N64_FLYOVER_ROW, "FLYOVER RUNNING:") &&
              label_is(OPT_ROW_ID + GAME_SKIP_INTRO_ROW, "SKIP INTRO MOVIE:") &&
              label_is(OPT_ROW_ID + GAME_MOD_ROW, "MOD PACK:") &&
              row_node(OPT_ROW_ID + 1)->links[1] == on_page(OPT_ROW_ID + 2) &&
              row_node(OPT_ROW_ID + 2)->links[1] == on_page(80) &&
              !(on_page(OPT_ROW_ID + GAME_N64_FRAG_ROW)->flags & NODE_VISIBLE),
          "page 20005 builds Match, General, and N64 rows with inapplicable BOT CONFIGURATION hidden");
    check(list_at(0)->widget.count == 3 && list_at(0)->selected == 1 && !strcmp(list_at(0)->widget.entries[0], "OFF") &&
              !strcmp(list_at(0)->widget.entries[1], "RED") && !strcmp(list_at(0)->widget.entries[2], "GREEN") &&
              list_at(1)->widget.count == 2 && !strcmp(list_at(1)->widget.entries[0], "HORIZONTAL") &&
              !strcmp(list_at(1)->widget.entries[1], "VERTICAL"),
          "the lists show the saved blood colour and two player layout");
    check(list_at(GAME_N64_FRAG_ROW)->widget.count == 2 && !strcmp(list_at(GAME_N64_FRAG_ROW)->widget.entries[0], "OFF") &&
              !strcmp(list_at(GAME_N64_FRAG_ROW)->widget.entries[1], "ON") && list_at(GAME_N64_FRAG_ROW)->selected == 0 &&
              !(on_page(OPT_ROW_ID + GAME_N64_FRAG_ROW)->flags & NODE_DISABLED), "Frag Tag starts off and is editable");
    player_moves(list_at(0), 2);
    player_moves(list_at(1), 1);
    frame();
    check(blood_color == 2 && two_player_layout == 0 &&
              native_menu_take(&options) == DO_GAME_SETTINGS &&
              host.stored.game.value[GAME_BLOOD_COLOR] == 2 &&
              host.stored.game.chosen == 1u << GAME_BLOOD_COLOR,
          "Blood Color writes the game byte at once and the host archives it, the layout move waits its turn");
    frame();
    check(two_player_layout == 1 && native_menu_take(&options) == DO_GAME_SETTINGS &&
              host.stored.game.value[N64C_GAME_TWO_PLAYER_LAYOUT] == 1 &&
              host.stored.game.value[GAME_BLOOD_COLOR] == 2 &&
              host.stored.game.chosen == ((1u << GAME_BLOOD_COLOR) | (1u << N64C_GAME_TWO_PLAYER_LAYOUT)),
          "the waiting 2 Player Layout move writes the game byte once Blood Color is answered and the host keeps both");
    frame();
    player_moves(list_at(GAME_N64_FRAG_ROW), 1);
    frame();
    check(NativeOptions_FragTagBug() == 0 &&
              native_menu_take(&options) == DO_FRAG_TAG_BUG &&
              NativeOptions_FragTagBug() == 1, "an accepted Frag Tag request changes the score rule");
    frame();
    check(list_at(GAME_N64_FLYOVER_ROW)->widget.count == 2 && !strcmp(list_at(GAME_N64_FLYOVER_ROW)->widget.entries[0], "OFF") &&
              !strcmp(list_at(GAME_N64_FLYOVER_ROW)->widget.entries[1], "ON") &&
              list_at(GAME_N64_FLYOVER_ROW)->selected == 0 && NativeOptions_FlyoverRun() == 0 &&
              !(on_page(OPT_ROW_ID + GAME_N64_FLYOVER_ROW)->flags & NODE_DISABLED),
          "Flyover Running starts off so the players stand idle, and is editable");
    step(list_at(GAME_N64_FLYOVER_ROW), 1);
    check(native_menu_take(&options) == DO_FLYOVER_RUN && options.flyover_run && host.stored.flyover_run &&
              NativeOptions_FlyoverRun() == 1, "turning Flyover Running on commits through the host and restores the N64 run");
    step(list_at(GAME_N64_FLYOVER_ROW), 1);
    check(native_menu_take(&options) == DO_FLYOVER_RUN && !options.flyover_run && !host.stored.flyover_run &&
              NativeOptions_FlyoverRun() == 0, "turning Flyover Running off commits through the host and stands idle again");
    frame();
    check(list_at(GAME_SKIP_INTRO_ROW)->selected == 0 && !strcmp(list_at(GAME_SKIP_INTRO_ROW)->widget.entries[0], "OFF") &&
              !strcmp(list_at(GAME_SKIP_INTRO_ROW)->widget.entries[1], "ON"), "Skip Intro starts off");
    step(list_at(GAME_SKIP_INTRO_ROW), 1);
    check(native_menu_take(&options) == DO_SKIP_INTRO && options.skip_intro &&
              host.stored.skip_intro, "Skip Intro commits through the host");
    frame();
    check(!strcmp(list_at(GAME_MOD_ROW)->widget.entries[RES_CURRENT], "VANILLA"), "Mod Pack in General starts at Vanilla");
    mod_selects = 0;
    player_moves(list_at(GAME_MOD_ROW), RES_RIGHT);
    check(mod_selects == 1, "Mod Pack in General saves the mod at the move");
    frame();
    frame();
    check(mod_selection == 1 && mod_selects == 1 && !strcmp(list_at(GAME_MOD_ROW)->widget.entries[RES_CURRENT], "ARCADE"),
          "Mod Pack in General selects a mod once and then shows it");
    close_page(OPT_PAGE_GAME);
    check(!blocks, "the game page releases its archive and rows");

    options_default(&options);
    menu_configure(&options, 0, &caps);
    frag_tag_fix_set(0);
    open_page(OPT_PAGE_GAME);
    check(NativeOptions_FragTagBug() == 1 && list_at(GAME_N64_FRAG_ROW)->selected == 1 &&
              (on_page(OPT_ROW_ID + GAME_N64_FRAG_ROW)->flags & NODE_DISABLED) &&
              panel_has_only_controls(), "without a fix cart Frag Tag is forced on");
    OptNode *locked = on_page(OPT_ROW_ID + GAME_N64_FRAG_ROW);
    const OptText *locked_caption = caption_of(locked);
    const OptText *locked_value = (const OptText *)(const void *)on_page(OPT_VALUE_ID + GAME_N64_FRAG_ROW);
    check(locked->alpha == on_page(OPT_ROW_ID + 1)->alpha &&
              locked_caption->off_font == locked_caption->font && locked_caption->off_style == locked_caption->style &&
              locked_value->off_font == locked_value->font && locked_value->off_style == locked_value->style,
          "the locked caption and value use the ordinary unselected row appearance");
    player_moves(list_at(GAME_N64_FRAG_ROW), 0);
    frame();
    check(NativeOptions_FragTagBug() == 1 && list_at(GAME_N64_FRAG_ROW)->selected == 1 &&
              native_menu_take(&options) == 0 && options.frag_tag_bug == 0,
          "a locked Frag Tag row keeps both the effective rule and the saved choice");
    close_page(OPT_PAGE_GAME);
    frag_tag_fix_set(1);
    open_page(OPT_PAGE_GAME);
    check(!NativeOptions_FragTagBug() && list_at(GAME_N64_FRAG_ROW)->selected == 0,
          "a fix cart restores the editable setting and its saved default");
    close_page(OPT_PAGE_GAME);

    check(NativeOptions_GatewayChoice(11, k_gateway_compact_us.video, &resume_choice) && resume_choice == OPT_PAGE_VIDEO &&
          NativeOptions_GatewayChoice(11, 445, &resume_choice) && resume_choice == 13 &&
          NativeOptions_GatewayChoice(11, 450, &resume_choice) && resume_choice == 12 &&
          NativeOptions_GatewayChoice(11, k_gateway_compact_us.blood, &resume_choice) && resume_choice == OPT_PAGE_GAME &&
          !NativeOptions_GatewayChoice(11, 452, &resume_choice) &&
          NativeOptions_GatewayChoice(11, 451, &resume_choice) && resume_choice == -1 &&
          NativeOptions_GatewayChoice(22, k_gateway_tab_us.video, &resume_choice) && resume_choice == OPT_PAGE_VIDEO &&
          NativeOptions_GatewayChoice(22, 887, &resume_choice) && resume_choice == OPT_PAGE_SOUND &&
          NativeOptions_GatewayChoice(22, 892, &resume_choice) && resume_choice == 12 &&
          NativeOptions_GatewayChoice(22, k_gateway_tab_us.blood, &resume_choice) && resume_choice == OPT_PAGE_GAME &&
          !NativeOptions_GatewayChoice(22, 894, &resume_choice) &&
          !NativeOptions_GatewayChoice(22, 895, &resume_choice) &&
          !NativeOptions_GatewayChoice(22, 896, &resume_choice),
          "the gateway maps VIDEO/SOUND/CONTROL/GAME and drops Skip Map, Quit Game and direct bot shortcut");
}

static const char *const k_test_codes[] = {"en", "fr", "it"};
static const char *const k_test_names[] = {"ENGLISH", "FRANCAIS", "ITALIANO"};
static void test_languages(size_t count) { languages_set(k_test_codes, k_test_names, count); }

static bool back_translation(const void *context, const char *language, int string_id, const char *key,
                             TranslatedString *out)
{
    (void)context;
    (void)key;
    const char *text = !strcmp(language, "fr") && string_id == 120 ? "REVENIR" :
                       !strcmp(language, "it") && string_id == 120 ? "INDIETRO" : NULL;
    if (!text) return false;
    out->text = text;
    return true;
}

static void game_layout_tests(void)
{
    const PresentationCaps caps = {0};
    frontend_translation_set(back_translation, NULL);
    test_languages(3);
    for (int language = 0; language < 3; ++language) {
        MwuiOptions options;
        options_default(&options);
        options.language = language;
        menu_configure(&options, 0, &caps);
        /* bit 0: no Frag Tag fix cart. bit 1: no de cart. bit 2: the de cart is the base. bit 3: several carts to
         * choose a base among. */
        for (unsigned missing_carts = 0; missing_carts < 16; ++missing_carts) {
            static const char *const ids[] = {"us-rev1", "eu-x", "de"};
            static const char *const labels[] = {"USA V1.1", "EUROPE MULTI", "GERMANY"};
            frag_tag_fix_set(!(missing_carts & 1));
            censored_models_set(missing_carts & 2 ? CENSORED_NEED_DE :
                                     missing_carts & 4 ? CENSORED_BASE : N64C_CENSORED_AVAILABLE);
            base_versions_set(ids, labels, missing_carts & 8 ? 3 : 1, 0);
            stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_GAME, 0);
            open_page(OPT_PAGE_GAME);
            OptNode *panel = on_page(77), *pattern = on_page(79);
            focused = SECTION_ROW;
            send(owner, NativeOptions_PageData(owner), EVENT_RIGHT);
            check(panel_fits(page_of(owner)) && panel_has_only_controls(),
                  "Game Options fits every cartridge combination with Go Back");
            OptNode *stripe = pattern->child;
            for (int y = 0; y < panel->h; y += OPT_STRIPE_HEIGHT) {
                if (!stripe || stripe->y != y) break;
                stripe = stripe->next;
            }
            check(!stripe && pattern->h == panel->h && panel->child->h == panel->h &&
                      on_page(78)->h == panel->h,
                  "the gradient and repeating stripes fill the centered Game Options panel");
            if (!missing_carts && !language) {
                step(list_at(5), 1); /* LANGUAGE: in k_game_locale_rows */
                menu_take(&options);
                frame();
                check(caption_is(80, "GO BACK", 195, ALIGN_CENTRE),
                      "changing the language keeps the shared Go Back wording");
                options_default(&options);
                menu_configure(&options, 0, &caps);
            }
            close_page(OPT_PAGE_GAME);
        }
    }
    frontend_translation_set(NULL, NULL);
    languages_set(NULL, NULL, 0);
    censored_models_set(CENSORED_HIDDEN);
    run_cart("us");
    frag_tag_fix_set(1);
}

/* The US cart's string 28 is served in French from the language file with the mark that came with that text, and the
 * Expansion Pak prompt by its English words. */
static bool prompt_translation(const void *context, const char *language, int string_id, const char *key,
                               TranslatedString *out)
{
    (void)context;
    if (strcmp(language, "fr")) return false;
    if (key) {
        if (strcmp(key, "PRESS ANY BUTTON")) return false;
        out->text = "APPUYEZ SUR UN BOUTON";
        return true;
    }
    if (string_id != 28) return false;
    out->text = "BOUTON A POUR";
    out->has_mark = true;
    out->mark = (PromptMark){.glyph = PROMPT_CONFIRM, .from = 7, .to = 8, .word_from = 0, .word_to = 6};
    return true;
}

/* A string's mark is the one of the table that serves it: the running cart's for its own text, the locale cart's for
 * a translation, so a French prompt is marked where French words stand. */
static void frontend_mark_tests(void)
{
    const PresentationCaps caps = {0};
    PromptMark mark;

    frontend_cart_set("us");
    frontend_translation_set(prompt_translation, NULL);
    test_languages(3);
    for (int language = 0; language < 2; ++language) {
        MwuiOptions options;
        options_default(&options);
        options.language = language;
        menu_configure(&options, 0, &caps);
        check(frontend_mark(28, &mark), "the string a prompt lives in has a mark");
        check(mark.glyph == PROMPT_CONFIRM, "the mark is the confirm prompt");
        check(language == 0 ? mark.from == 10 && mark.to == 13 && mark.word_to == mark.word_from
                            : mark.from == 7 && mark.to == 8 && mark.word_from == 0 && mark.word_to == 6,
              "the cap takes the quoted letter in English and the bare letter after BOUTON in French");
        check(!frontend_mark(29, &mark), "a string with no mark has none");
        check(!strcmp(frontend_any_button_prompt(), language == 0 ? "PRESS ANY BUTTON" : "APPUYEZ SUR UN BOUTON"),
              "the any button prompt reads in the menu's language");
    }
    frontend_translation_set(NULL, NULL);
    check(!strcmp(frontend_any_button_prompt(), "PRESS ANY BUTTON"),
          "with no locale cart the any button prompt is the running cart's English");
    frontend_cart_set("");
    check(!frontend_mark(28, &mark), "no cart named, no mark");
    languages_set(NULL, NULL, 0);
}

/* The language row lists every language found: the tags given, none at all hides it. */
static void language_row_tests(void)
{
    const PresentationCaps caps = {0};
    MwuiOptions options;

    censored_models_set(CENSORED_NEED_DE);
    for (size_t count = 0; count <= 3; ++count) {
        test_languages(count);
        options_default(&options);
        menu_configure(&options, 0, &caps);
        open_page(OPT_PAGE_GAME);
        const int listed = label_is(OPT_ROW_ID + 5, "LANGUAGE:");
        check(listed == (count > 0), "the language row shows with a language found and only then");
        if (count) {
            check(list_at(5)->widget.count == (int)count && !strcmp(list_at(5)->widget.entries[0], "ENGLISH") &&
                      (count < 2 || !strcmp(list_at(5)->widget.entries[1], "FRANCAIS")) &&
                      (count < 3 || !strcmp(list_at(5)->widget.entries[2], "ITALIANO")),
                  "the language row lists each language found, English first");
        }
        close_page(OPT_PAGE_GAME);
    }
    test_languages(3);
    check(language_count() == 3 && !language_labels[3], "the language count and its labels agree");
    check(!strcmp(language_current(), "en"), "the language is English by default");
    check(!strcmp(language_code(1), "fr") && !language_code(3) && !language_code(-1),
          "a language index names its tag, and none out of range");
    check(language_index("it") == 2 && language_index("en") == 0 && language_index("xx") == 0 &&
              language_index(NULL) == 0,
          "a saved tag finds its index and an unknown or empty one is English's");

    /* A mod's own language is one more row entry, found with no list of languages held anywhere. */
    static const char *const custom_codes[] = {"en", "fr", "pt-BR", "tlh"};
    static const char *const custom_names[] = {"ENGLISH", "FRANCAIS", "PORTUGUES", "KLINGON"};
    languages_set(custom_codes, custom_names, 4);
    options_default(&options);
    menu_configure(&options, 0, &caps);
    open_page(OPT_PAGE_GAME);
    check(label_is(OPT_ROW_ID + 5, "LANGUAGE:") && list_at(5)->widget.count == 4 &&
              !strcmp(list_at(5)->widget.entries[2], "PORTUGUES") && !strcmp(list_at(5)->widget.entries[3], "KLINGON"),
          "a mod's languages join the language row under their own names");
    close_page(OPT_PAGE_GAME);
    check(language_index("pt-BR") == 2 && !strcmp(language_code(3), "tlh"),
          "a mod's tag is a saved choice like any other");
    options.language = 2;
    menu_configure(&options, 0, &caps);
    check(!strcmp(language_current(), "pt-BR"), "the menu follows the committed language live");
    languages_set(NULL, NULL, 0);
    check(language_count() == 0 && !strcmp(language_current(), "en"),
          "without languages the menu is English");
    censored_models_set(CENSORED_HIDDEN);
}

/* The languages a Europe (Multi) install extracts: English, French and Italian from the archive, Spanish from the
 * overlay (packaging/native/inst_i18n.c), in the order the Language row lists them. */
static const char *const k_extracted_codes[] = {"en", "fr", "it", "es"};
static const char *const k_extracted_names[] = {"ENGLISH", "FRANCAIS", "ITALIANO", "ESPANOL"};

static bool extracted_translation(const void *context, const char *language, int string_id, const char *key,
                                  TranslatedString *out)
{
    (void)context;
    (void)string_id;
    const char *text = !key || strcmp(key, "PRESS ANY BUTTON") ? NULL :
                       !strcmp(language, "fr") ? "APPUYEZ SUR UN BOUTON" :
                       !strcmp(language, "it") ? "PREMI UN BOTTONE" :
                       !strcmp(language, "es") ? "PULSE CUALQUIER BOTON" : NULL;
    if (!text) return false;
    out->text = text;
    return true;
}

/* Options -> Game Options -> General -> Language lists ESPANOL after ITALIANO, selecting it commits through the host,
 * and the menu's text follows each choice live, English again included. */
static void spanish_language_tests(void)
{
    enum { LANGUAGE_ROW = 5 };
    const PresentationCaps caps = {0};
    MwuiOptions options;

    frontend_cart_set("us");
    frontend_translation_set(extracted_translation, NULL);
    languages_set(k_extracted_codes, k_extracted_names, 4);
    options_default(&options);
    menu_configure(&options, 0, &caps);
    open_page(OPT_PAGE_GAME);
    check(language_count() == 4 && !language_labels[4] && !strcmp(language_code(3), "es") &&
              language_index("es") == 3 && language_index("fr") == 1,
          "the four extracted languages are the menu's languages and Spanish is the fourth");
    check(label_is(OPT_ROW_ID + LANGUAGE_ROW, "LANGUAGE:") && list_at(LANGUAGE_ROW)->widget.count == 4 &&
              !strcmp(list_at(LANGUAGE_ROW)->widget.entries[0], "ENGLISH") &&
              !strcmp(list_at(LANGUAGE_ROW)->widget.entries[1], "FRANCAIS") &&
              !strcmp(list_at(LANGUAGE_ROW)->widget.entries[2], "ITALIANO") &&
              !strcmp(list_at(LANGUAGE_ROW)->widget.entries[3], "ESPANOL") &&
              list_at(LANGUAGE_ROW)->selected == 0 && !disabled(LANGUAGE_ROW),
          "Game Options General lists ENGLISH, FRANCAIS, ITALIANO and ESPANOL in the Language row");
    check(!strcmp(language_current(), "en") && !strcmp(frontend_any_button_prompt(), "PRESS ANY BUTTON"),
          "the menu starts in English");

    static const struct { int choice; const char *code, *prompt; } picks[] = {
        {3, "es", "PULSE CUALQUIER BOTON"}, {1, "fr", "APPUYEZ SUR UN BOUTON"}, {2, "it", "PREMI UN BOTTONE"},
        {0, "en", "PRESS ANY BUTTON"}, {3, "es", "PULSE CUALQUIER BOTON"},
    };
    for (size_t i = 0; i < sizeof picks / sizeof picks[0]; ++i) {
        player_moves(list_at(LANGUAGE_ROW), picks[i].choice);
        frame();
        check(native_menu_take(&options) == DO_LANGUAGE && options.language == picks[i].choice &&
                  host.stored.language == picks[i].choice,
              "choosing a language commits through the host");
        menu_configure(&options, 0, &caps);
        check(!strcmp(language_current(), picks[i].code) &&
                  !strcmp(frontend_any_button_prompt(), picks[i].prompt) &&
                  list_at(LANGUAGE_ROW)->selected == picks[i].choice,
              "the menu text follows the chosen language live and the row keeps the choice");
    }
    close_page(OPT_PAGE_GAME);

    /* A saved Spanish choice opens the page on ESPANOL, and a Spanish tag a pack lacks is English's. */
    options.language = language_index("es");
    menu_configure(&options, 0, &caps);
    open_page(OPT_PAGE_GAME);
    check(list_at(LANGUAGE_ROW)->selected == 3 && !strcmp(language_current(), "es"),
          "a saved Spanish choice opens the Language row on ESPANOL");
    close_page(OPT_PAGE_GAME);
    languages_set(k_extracted_codes, k_extracted_names, 3);
    check(language_index("es") == 0 && language_count() == 3,
          "an install without Spanish reads a saved Spanish tag as English");

    languages_set(NULL, NULL, 0);
    frontend_translation_set(NULL, NULL);
    frontend_cart_set("");
}

/* With every optional row present, each row lives in exactly one tab: the four N64 rows in section 2, MATCH and
 * GENERAL keeping their own. */
static void game_section_membership_tests(void)
{
    enum { ROWS = 13 };
    static const char *const captions[ROWS] = {
        "BLOOD COLOR:", "2 PLAYER LAYOUT:", "3 PLAYER LAYOUT:", "BOT CONFIGURATION", "SKIP INTRO MOVIE:", "LANGUAGE:",
        "BASE VERSION:", "MOD PACK:", "FRAG TAG BUG:", "FLYOVER RUNNING:", "CENSORED MODELS:", "CONTROLLER PAK:",
        "EXPANSION PAK:",
    };
    static const int section_of[ROWS] = {0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 2};
    static const char *const ids[] = {"us-rev1", "us", "de"};
    static const char *const labels[] = {"USA V1.1", "USA", "GERMANY"};
    const PresentationCaps caps = {0};
    MwuiOptions options;

    test_languages(3);
    censored_models_set(N64C_CENSORED_AVAILABLE);
    base_versions_set(ids, labels, 3, 1);
    frag_tag_fix_set(1);
    options_default(&options);
    menu_configure(&options, 0, &caps);
    bot_seats[7] = 1;
    controller_mode = 0;
    open_page(OPT_PAGE_GAME);
    for (int section = 0; section < 3; ++section) {
        for (int row = 0; row < ROWS; ++row) {
            const int expect = section_of[row] == section;
            check(label_is(OPT_ROW_ID + row, captions[row]) ||
                      (row == 3 && !strcmp(captions[row], "BOT CONFIGURATION")),
                  "every Game Options row keeps its place in the page");
            check(!!(on_page(OPT_ROW_ID + row)->flags & NODE_VISIBLE) == expect,
                  "a Game Options row shows in its own tab and in no other");
        }
        focused = SECTION_ROW;
        send(owner, NativeOptions_PageData(owner), EVENT_RIGHT);
    }
    close_page(OPT_PAGE_GAME);
    bot_seats[7] = 0;
    languages_set(NULL, NULL, 0);
    censored_models_set(CENSORED_HIDDEN);
    run_cart("us");
}

/* The base version row lists the carts present, saves a choice through the host and is gone with one cart. */
static void base_version_tests(void)
{
    enum { GAME_BASE_VERSION_ROW = 5 };
    static const char *const ids[] = {"us-rev1", "us", "de"};
    static const char *const labels[] = {"USA V1.1", "USA", "GERMANY"};
    const PresentationCaps caps = {0};
    MwuiOptions options;

    censored_models_set(N64C_CENSORED_AVAILABLE);
    base_versions_set(ids, labels, 3, 1); /* the running cart is us: the mock archive page is the US one */
    check(base_version_count() == 3 && base_version_running() == 1 &&
              !strcmp(base_version_id(2), "de") && !base_version_id(3) &&
              base_version_index("de") == 2 && base_version_index("") == 1 &&
              base_version_index("eu") == 1 && !base_version_labels[3],
          "the base versions keep their ids, labels, the running one and a fallback to it");
    options_default(&options);
    options.base_version = 1;
    menu_configure(&options, 0, &caps);
    open_page(OPT_PAGE_GAME);
    check(label_is(OPT_ROW_ID + GAME_BASE_VERSION_ROW, "BASE VERSION:") && list_at(GAME_BASE_VERSION_ROW)->widget.count == 3 &&
              list_at(GAME_BASE_VERSION_ROW)->selected == 1 &&
              !strcmp(list_at(GAME_BASE_VERSION_ROW)->widget.entries[0], "USA V1.1") &&
              !strcmp(list_at(GAME_BASE_VERSION_ROW)->widget.entries[2], "GERMANY") &&
              !disabled(GAME_BASE_VERSION_ROW),
          "Base Version lists every cart present, starts on the saved one and is editable");
    step(list_at(GAME_BASE_VERSION_ROW), 1);
    check(native_menu_take(&options) == DO_BASE_VERSION && options.base_version == 2 &&
              host.stored.base_version == 2,
          "a Base Version choice commits through the host");
    close_page(OPT_PAGE_GAME);

    censored_models_set(CENSORED_BASE);
    options_default(&options);
    menu_configure(&options, 0, &caps);
    open_page(OPT_PAGE_GAME);
    check(label_is(OPT_ROW_ID + GAME_BASE_VERSION_ROW + 4, "CENSORED MODELS:") &&
              disabled(GAME_BASE_VERSION_ROW + 4) && list_at(GAME_BASE_VERSION_ROW + 4)->selected == 1,
          "with the de cart as the base the censored models row shows on and locked");
    close_page(OPT_PAGE_GAME);

    censored_models_set(N64C_CENSORED_AVAILABLE);
    base_versions_set(ids, labels, 1, 0);
    open_page(OPT_PAGE_GAME);
    check(label_is(OPT_ROW_ID + GAME_BASE_VERSION_ROW + 3, "CENSORED MODELS:") &&
              !disabled(GAME_BASE_VERSION_ROW + 3),
          "one cart offers no Base Version row and the censored models row is editable beside a de cart");
    close_page(OPT_PAGE_GAME);
    censored_models_set(CENSORED_HIDDEN);
    run_cart("us");
}

/* The archive's main menu page 3 as the game ships it, with the port's rows then configured onto it. */
static OptRoot *build_main_menu(int row_count, int y, int height, OptNode **panel_out, OptNode **pattern_out,
                                OptElement **first_out)
{
    static const int stock_ids[] = {69, 70, 73, 71, 75, 76, 72, 74};
    OptRoot *root = Cache_AllocateMemory(16384);
    OptElement *stock[OPT_ROWS] = {0};
    page_at = (u8 *)root;
    add(NULL, KIND_ROOT, 3, sizeof *root, 0, 0, 284, 222);
    OptNode *panel = add(&root->node, KIND_GROUP, 66, sizeof(OptNode), 89, y, 105, height);
    panel->offset_x = 7; /* archive offset must be cleared */
    OptNode *pattern = add(panel, KIND_GROUP, 68, sizeof(OptNode), 0, 0, 105, 136);
    pattern->offset_x = 5;
    for (int py = 0; py < 136; py += 8) add(pattern, KIND_IMAGE, -1, sizeof(OptImage), 0, py, 105, 8);
    for (int j = row_count - 1; j >= 0; --j) {
        stock[j] = add_row(panel, stock_ids[j], 9 + 15 * j, 14, 0, 0);
        stock[j]->node.h = 13;
        stock[j]->node.w = 100;
        stock[j]->node.x = 3;
        stock[j]->node.offset_x = -4;
        caption_of(&stock[j]->node)->node.offset_x = 6;
        caption_of(&stock[j]->node)->node.scale_x = 0.75f;
    }
    gateway_root = root;
    owner = 3;
    wrap_count = 0;
    NativeOptions_ConfigureMainRows(root, 66, 68, 70, 69, 76, 71);
    *panel_out = panel;
    *pattern_out = pattern;
    *first_out = stock[1];
    return root;
}

/* The main menu rows, in the archive's widget ids: Multiplayer 69, Trials 70, Two Player 73, Options 71,
 * Controller Pak 75, Player Stats 76, and the two unlockable rows 72 and 74. */
static void main_menu_tests(void)
{
    static const struct { int rows, y, height; } cases[] = {{6, 60, 104}, {7, 51, 120}, {8, 42, 136}};
    static const int shown_ids[] = {70, 69, 76, 71, MAIN_EXIT_ROW};
    static const char *const shown_captions[] = {"ENTER TRIALS", "ARCADE MODE", "PLAYER STATS", "OPTIONS", "QUIT GAME"};
    MwuiOptions now;
    size_t i;

    for (i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        OptNode *panel, *pattern, *rows[OPT_ROWS];
        OptElement *first, *exit_row;
        OptRoot *root = build_main_menu(cases[i].rows, cases[i].y, cases[i].height, &panel, &pattern, &first);
        exit_row = row_node(MAIN_EXIT_ROW);
        int count = 0;
        for (size_t j = 0; j < sizeof shown_ids / sizeof *shown_ids; ++j) rows[count++] = on_page(shown_ids[j]);
        int linked = 1, order = 1, captions = 1, centered_x = 1, panel_rows = 0;
        for (int j = 0; j < count; ++j) {
            OptElement *row = (OptElement *)(void *)rows[j];
            OptText *cap = caption_of(rows[j]);
            linked &= row->links[0] == rows[(j + count - 1) % count] && row->links[1] == rows[(j + 1) % count];
            captions &= caption_is(shown_ids[j], shown_captions[j], MAIN_PANEL_WIDTH, ALIGN_CENTRE);
            centered_x &= rows[j]->x == 0 && rows[j]->offset_x == 0 && rows[j]->w == MAIN_PANEL_WIDTH &&
                          cap && cap->node.offset_x == 0 && cap->node.scale_x == 1.0f;
            order &= j == 0 || rows[j - 1]->y < rows[j]->y;
        }
        for (OptNode *node = panel->child; node; node = node->next) panel_rows += (node->flags & NODE_LINKED) != 0;
        check(centered_rows(panel, rows, (size_t)count) && linked && order && captions && centered_x &&
                  panel->w == MAIN_PANEL_WIDTH && panel->x == (root->node.w - MAIN_PANEL_WIDTH) / 2 &&
                  panel->offset_x == 0 && pattern->w == MAIN_PANEL_WIDTH && pattern->offset_x == 0 &&
                  panel_rows == 5 && !exit_row->node.next && root->focus == &first->node &&
                  root->focus->id == 70 && !on_page(MAIN_QUICK_ROW),
              "the main menu shows Enter Trials, Arcade Mode, Player Stats, Options and Quit Game centered with clean width");
        check(!on_page(73) && !on_page(75) && !on_page(72) && !on_page(74),
              "Two Player, Controller Pak and the unlockable rows leave the main menu");
        check(on_page(76) && !(on_page(76)->flags & NODE_DISABLED) && (on_page(76)->flags & NODE_VISIBLE) &&
                  !(on_page(70)->flags & NODE_DISABLED) && wrap_count == 1 && wrapped[0] == MAIN_EXIT_ROW,
              "Player Stats is on the main menu without an active profile and Quit Game gets its button wrapper");
        OptNode *stripe = pattern->child;
        int y;
        for (y = 0; stripe && stripe->flags & NODE_VISIBLE; stripe = stripe->next, y += 8)
            check(stripe->y == y, "each visible stripe sits below the last");
        check(pattern->h == panel->h && y == panel->h, "the backdrop fills the enlarged main menu panel");
        Cache_FreeMemory(root);
        gateway_root = NULL;
    }

    /* The floating box casts the Enhanced Menus drop shadow: layout tags the panel group and nothing else, whatever the
     * menus read as while the page is laid out (the Main Menu is laid out under the Title, where they read as off).
     * The draw keeps classic menus shadowless (tests/frontend_text). */
    {
        static const int enhanced[] = {1, 0, 1};
        options_all_off(&now);
        for (i = 0; i < sizeof enhanced / sizeof *enhanced; ++i) {
            OptNode *panel, *pattern;
            OptElement *first;
            int tagged_elsewhere = 0;
            now.enhanced_menus = enhanced[i];
            menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
            OptRoot *root = build_main_menu(6, 60, 104, &panel, &pattern, &first);
            for (OptNode *node = panel->child; node; node = node->next)
                tagged_elsewhere |= (node->flags & WIDGET_FLAG_PANEL_SHADOW) != 0;
            tagged_elsewhere |= (pattern->flags & WIDGET_FLAG_PANEL_SHADOW) != 0;
            tagged_elsewhere |= (root->node.flags & WIDGET_FLAG_PANEL_SHADOW) != 0;
            check((panel->flags & WIDGET_FLAG_PANEL_SHADOW) && !tagged_elsewhere,
                  enhanced[i] ? "layout tags the main menu panel, and only it, as the floating box"
                              : "layout tags the floating box while the menus read as classic too");
            Cache_FreeMemory(root);
            gateway_root = NULL;
        }
    }

    /* Quit Game has no confirmation page. It asks the host to quit at once, one time, and opens no screen. */
    stack_is(1, 3, 0, 0, 0);
    switches = switch_asked = returns = 0;
    check(native_menu_take(&now) == 0, "no quit is pending before Quit Game is chosen");
    NativeOptions_QuitGame();
    check(native_menu_take(&now) == DO_QUIT && native_menu_take(&now) == 0 &&
              !switches && !returns && !blocks,
          "Quit Game requests one host quit with no confirmation screen");
    check(!NativeOptions_IsPage(20014), "the old exit confirmation page no longer exists");
    for (size_t p = 0; p < OPT_PAGES; ++p)
        check(k_pages[p].id != 20014 && strcmp(k_pages[p].name, "exit game") != 0, "no page entry is named exit game");
}

/* Every custom page ends in one Go Back row that takes its caption from the shared wording. */
static void canonical_back_tests(void)
{
    static const char *const drift[] = {"BACK", "RETURN", "CANCEL", "CLOSE", "EXIT", "QUIT"};
    int pages_with_rows = 0;
    check(!strcmp(options_back_caption, "GO BACK"), "the shared back caption is Go Back");
    for (size_t p = 0; p < OPT_PAGES; ++p) {
        const OptPage *page = &k_pages[p];
        int ok = 1;
        if (!page->rows) continue;
        ++pages_with_rows;
        ok &= page->rows[page->row_count - 1].kind == ROW_BACK && !page->rows[page->row_count - 1].caption;
        for (int r = 0; r < page->row_count; ++r) {
            const char *caption = page->rows[r].caption;
            for (size_t d = 0; caption && d < sizeof drift / sizeof *drift; ++d) ok &= strstr(caption, drift[d]) == NULL;
            ok &= r == page->row_count - 1 || page->rows[r].kind != ROW_BACK;
        }
        check(ok, page->name);
    }
    check(pages_with_rows >= 8, "the custom pages were all checked");
}

static void multiplayer_tests(void)
{
    stack_is(1, 3, 0, 0, 0);
    switches = quickmatchs = quickmatch_humans = 0;
    connected_ports = 1;
    controller_mode = 1;
    NativeOptions_OpenMultiplayer();
    check(switches == 1 && switch_opened == OPT_PAGE_MULTIPLAYER && !quickmatchs && controller_mode == 1,
          "opening Multiplayer from the main menu does not start or configure a match");
    open_page(OPT_PAGE_MULTIPLAYER);
    stack_is(2, 3, OPT_PAGE_MULTIPLAYER, 0, 0);
    OptRoot *root = NativeOptions_PageData(owner);
    check(native_ui_scene_focus() == OPT_ROW_ID && host_caption_is(owner, OPT_ROW_ID, "QUICKMATCH") &&
              host_caption_is(owner, OPT_ROW_ID + 1, "CREATE MATCH") && host_caption_is(owner, 80, "GO BACK"),
          "Multiplayer shows Quickmatch, Create Match and Back in order");
    focused = 80;
    send(owner, root, EVENT_ACCEPT);
    fade.mode = FADE_CLOSED;
    frame();
    check(returns == 1 && return_to == 3 && switches == 0 && !quickmatchs && controller_mode == 1,
          "Back returns to the main menu without configuring a match");
    close_page(owner);

    /* 1 assigned player: Quickmatch launches directly as 1 human plus 3 bots. */
    open_page(OPT_PAGE_MULTIPLAYER);
    focused = OPT_ROW_ID;
    send(owner, NativeOptions_PageData(owner), EVENT_ACCEPT);
    check(quickmatchs == 0 && switches == 0 && closing_started(owner),
          "Quickmatch starts the page's closing panel and does not start the match yet");
    fade.mode = FADE_CLOSED;
    frame();
    check(quickmatchs == 1 && quickmatch_humans == 1 && switches == 0 && controller_mode == 1,
          "Quickmatch with 1 assigned input calls only the 1 human match starter once the fade has closed");
    frame();
    check(quickmatchs == 1, "the match starter runs once");
    close_page(owner);

    /* 2 assigned players: Quickmatch opens the player count menu listing 1 PLAYER, 2 PLAYERS, GO BACK. */
    connected_ports = 0x3;
    switches = quickmatchs = quickmatch_humans = 0;
    open_page(OPT_PAGE_MULTIPLAYER);
    focused = OPT_ROW_ID;
    send(owner, NativeOptions_PageData(owner), EVENT_ACCEPT);
    fade.mode = FADE_CLOSED;
    frame();
    check(quickmatchs == 0 && switches == 1 && switch_opened == OPT_PAGE_QUICKMATCH_PLAYERS,
          "Quickmatch with 2 assigned inputs opens the Quickmatch player count menu");
    close_page(owner);

    stack_is(3, 3, OPT_PAGE_MULTIPLAYER, OPT_PAGE_QUICKMATCH_PLAYERS, 0);
    open_page(OPT_PAGE_QUICKMATCH_PLAYERS);
    root = NativeOptions_PageData(owner);
    check(native_ui_scene_focus() == OPT_ROW_ID && host_caption_is(owner, OPT_ROW_ID, "1 PLAYER") &&
              host_caption_is(owner, OPT_ROW_ID + 1, "2 PLAYERS") && host_caption_is(owner, 80, "GO BACK"),
          "Quickmatch player count menu with 2 inputs shows 1 PLAYER, 2 PLAYERS and GO BACK");
    focused = OPT_ROW_ID + 1;
    send(owner, root, EVENT_ACCEPT);
    fade.mode = FADE_CLOSED;
    frame();
    check(quickmatchs == 1 && quickmatch_humans == 2 && switches == 0,
          "selecting 2 PLAYERS launches a 2 human Quickmatch");
    close_page(owner);

    /* GO BACK from Quickmatch player count returns to Multiplayer without starting a match. */
    open_page(OPT_PAGE_QUICKMATCH_PLAYERS);
    focused = 80;
    send(owner, NativeOptions_PageData(owner), EVENT_ACCEPT);
    fade.mode = FADE_CLOSED;
    frame();
    check(returns == 1 && return_to == OPT_PAGE_MULTIPLAYER && quickmatchs == 1,
          "GO BACK on Quickmatch player count returns to Multiplayer");
    close_page(owner);

    /* 3 and 4 assigned players: menu lists up to 3 PLAYERS / 4 PLAYERS and launches with H humans. */
    connected_ports = 0x7;
    open_page(OPT_PAGE_QUICKMATCH_PLAYERS);
    check(host_caption_is(owner, OPT_ROW_ID, "1 PLAYER") && host_caption_is(owner, OPT_ROW_ID + 1, "2 PLAYERS") &&
              host_caption_is(owner, OPT_ROW_ID + 2, "3 PLAYERS") && host_caption_is(owner, 80, "GO BACK"),
          "Quickmatch player count menu with 3 inputs lists 1 to 3 players and GO BACK");
    focused = OPT_ROW_ID + 2;
    send(owner, NativeOptions_PageData(owner), EVENT_ACCEPT);
    fade.mode = FADE_CLOSED;
    frame();
    check(quickmatchs == 2 && quickmatch_humans == 3, "selecting 3 PLAYERS launches a 3 human Quickmatch");
    close_page(owner);

    connected_ports = 0xf;
    open_page(OPT_PAGE_QUICKMATCH_PLAYERS);
    check(host_caption_is(owner, OPT_ROW_ID, "1 PLAYER") && host_caption_is(owner, OPT_ROW_ID + 1, "2 PLAYERS") &&
              host_caption_is(owner, OPT_ROW_ID + 2, "3 PLAYERS") && host_caption_is(owner, OPT_ROW_ID + 3, "4 PLAYERS") &&
              host_caption_is(owner, 80, "GO BACK"),
          "Quickmatch player count menu with 4 inputs lists 1 to 4 players and GO BACK");
    focused = OPT_ROW_ID + 3;
    send(owner, NativeOptions_PageData(owner), EVENT_ACCEPT);
    fade.mode = FADE_CLOSED;
    frame();
    check(quickmatchs == 3 && quickmatch_humans == 4, "selecting 4 PLAYERS launches a 4 human Quickmatch");
    close_page(owner);

    connected_ports = 1;
    stack_is(2, 3, OPT_PAGE_MULTIPLAYER, 0, 0);
    open_page(OPT_PAGE_MULTIPLAYER);
    focused = OPT_ROW_ID + 1;
    send(owner, NativeOptions_PageData(owner), EVENT_ACCEPT);
    fade.mode = FADE_CLOSED;
    frame();
    check(quickmatchs == 3 && controller_mode == 0 && switches == 1 && switch_opened == GAME_PAGE_PLAYER_COUNT,
          "Create Match configures multiplayer and opens the existing player count screen");
    close_page(owner);
    check(!blocks, "the Multiplayer page releases its nodes");
}

static void trials_tests(void)
{
    stack_is(1, 3, 0, 0, 0);
    switches = 0;
    controller_mode = 0;
    NativeOptions_OpenTrials();
    check(switches == 1 && switch_opened == OPT_PAGE_TRIALS && controller_mode == 0,
          "Enter Trials opens the submenu without preparing a match");

    stack_is(2, 3, OPT_PAGE_TRIALS, 0, 0);
    open_page(OPT_PAGE_TRIALS);
    check(native_ui_scene_focus() == OPT_ROW_ID && wrap_count == 0 &&
              host_caption_is(owner, OPT_ROW_ID, "1 PLAYER TRIALS") && host_caption_is(owner, OPT_ROW_ID + 1, "2 PLAYER TRIALS") &&
              host_caption_is(owner, 80, "GO BACK"),
          "Trials has three usable rows in order");
    binding_input(OPT_ROW_ID, EVENT_ACCEPT);
    fade.mode = FADE_CLOSED;
    frame();
    check(switches == 1 && switch_opened == GAME_PAGE_TRIAL_PROFILE && controller_mode == 1,
          "One player Trials prepares the player and opens the cartridge profile screen");
    close_page(owner);

    for (unsigned ports = 0; ports < 4; ++ports) {
        open_page(OPT_PAGE_TRIALS);
        connected_ports = ports;
        controller_mode = 0;
        binding_input(OPT_ROW_ID + 1, EVENT_ACCEPT);
        check(switches == 0 && closing_started(owner),
              "Two player Trials starts the closing panel before switching screens");
        fade.mode = FADE_CLOSED;
        frame();
        check(switches == 1 && switch_opened == (ports == 3 ? GAME_PAGE_TRIAL_ARENAS : OPT_PAGE_TRIAL_INPUT) &&
                  controller_mode == (ports == 3 ? 2 : 0),
              "Two player Trials checks both ports at selection and opens arenas or input guidance after fade");
        close_page(owner);
    }

    for (int event = EVENT_ACCEPT; event <= EVENT_BACK; ++event) {
        open_page(OPT_PAGE_TRIALS);
        binding_input(80, event);
        fade.mode = FADE_CLOSED;
        frame();
        check(returns == 1 && return_to == 3 && !switches, "Both back actions return to the main menu");
        close_page(owner);
    }

    stack_is(3, 3, OPT_PAGE_TRIALS, OPT_PAGE_TRIAL_INPUT, 0);
    open_page(OPT_PAGE_TRIAL_INPUT);
    check(panel_fits(page_of(owner)) && wrap_count == 1 && caption_is(80, "GO BACK", 195, ALIGN_CENTRE) &&
              !strcmp((const char *)((OptText *)(void *)on_page(TRIAL_CONNECT_PAD_ID))->text, "CONNECT A SECOND GAMEPAD") &&
              !strcmp((const char *)((OptText *)(void *)on_page(TRIAL_BIND_INPUT_ID))->text, "OR BIND PLAYER 2 INPUT"),
          "The input guidance gives concrete choices with one Go Back button");
    binding_input(80, EVENT_ACCEPT);
    fade.mode = FADE_CLOSED;
    frame();
    check(returns == 1 && return_to == OPT_PAGE_TRIALS && !switches, "Input guidance returns to Trials");
    close_page(owner);
    check(!blocks, "Trials and its input guidance release their nodes");
}

static void gateway_tests(void)
{
    MwuiOptions now;
    options_all_off(&now);
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    stack_is(1, 3, 0, 0, 0);
    check(NativeOptions_Gateway(4) == OPT_PAGE_ROOT, "the main menu's switch to page 4 opens the options page");
    check(NativeOptions_Gateway(6) == 6 && NativeOptions_Gateway(OPT_PAGE_VIDEO) == OPT_PAGE_VIDEO && NativeOptions_Gateway(-1) == -1,
          "other screens open as asked");
    stack_is(4, 3, OPT_PAGE_ROOT, 4, 6);
    check(NativeOptions_Gateway(4) == 4, "a return to the game's page 4 under the open screen is a return");
    stack_is(3, 3, OPT_PAGE_ROOT, 4, 0);
    check(NativeOptions_Gateway(4) == 4, "page 4 itself open: a switch to it stays on it");
    stack_is(2, 3, OPT_PAGE_ROOT, 0, 0);
    check(NativeOptions_Gateway(4) == OPT_PAGE_ROOT, "a switch to page 4 from the options page that is not its own goes to the options page");
    now.enhanced_menus = 0;
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    stack_is(1, 3, 0, 0, 0);
    check(NativeOptions_Gateway(4) == OPT_PAGE_ROOT, "Enhanced Menus stays permanently on for GAME_PAGE_OPTIONS");
    check(NativeOptions_Gateway(GAME_PAGE_CHEATS) == GAME_PAGE_CHEATS, "screen 28 stays intact");
    now.enhanced_menus = 1;
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
}

/* GitHub #11: the options screens keep a 3D map preview in the cinema viewport, and a full screen Options page on top
 * of one must hold it hidden and give it back. The game's Cinema_SuspendViewport and Cinema_ResumeViewport are counted. */
static void preview_hold_tests(void)
{
    static const s32 full_pages[] = {OPT_PAGE_ROOT, OPT_PAGE_VIDEO, OPT_PAGE_SOUND, OPT_PAGE_CONTROL, OPT_PAGE_GAME};
    size_t i;
    preview_holds = preview_peak = preview_suspends = preview_resumes = 0;
    for (i = 0; i < sizeof full_pages / sizeof full_pages[0]; i++) {
        open_page(full_pages[i]);
        check(preview_holds == 1 && preview_suspends == 1, "a full screen Options page hides the options preview");
        close_page(full_pages[i]);
        check(preview_holds == 0 && preview_resumes == 1, "closing that page gives the options preview back");
        preview_suspends = preview_resumes = 0;
    }
    /* Options, then Video on top of it, then back: each holds it, and it returns only when the last one is gone. */
    open_page(OPT_PAGE_ROOT);
    open_page(OPT_PAGE_VIDEO);
    check(preview_holds == 2 && preview_peak == 2, "a submenu over the Options page keeps the options preview hidden");
    close_page(OPT_PAGE_VIDEO);
    check(preview_holds == 1, "back to the Options page still keeps it hidden");
    close_page(OPT_PAGE_ROOT);
    check(preview_holds == 0, "leaving Options gives the options preview back");
    /* A page shared by a second use holds it once. */
    open_page(OPT_PAGE_SOUND);
    NativeOptions_AcquirePage(OPT_PAGE_SOUND);
    check(preview_holds == 1, "a second use of a page holds the preview once");
    NativeOptions_ReleasePage(OPT_PAGE_SOUND);
    check(preview_holds == 1, "a second use going away keeps the page's hold");
    close_page(OPT_PAGE_SOUND);
    check(preview_holds == 0, "the last use going away drops the hold");
    /* Main menu pages have no options preview to hide. */
    open_page(OPT_PAGE_TRIALS);
    check(preview_holds == 0, "a main menu page leaves the cinema viewport alone");
    close_page(OPT_PAGE_TRIALS);
    check(blocks == 0 && preview_holds == 0, "no hold outlives its page");
}

static const char *row_text(int id)
{
    OptText *caption = row_caption(on_page(id));
    return caption && caption->text ? (const char *)caption->text : "";
}

static void assign_device(int at, const char *id, const char *name, int player)
{    snprintf(assign_host.view.row[at].id, sizeof assign_host.view.row[at].id, "%s", id);
    snprintf(assign_host.view.row[at].name, sizeof assign_host.view.row[at].name, "%s", name);
    assign_host.view.row[at].player = player;
    assign_host.view.row[at].choices = 0xF; /* every player offered unless a test narrows it */
}

static void control_root_tests(void)
{
    static const struct { const char *caption; s32 opens; } entries[] = {
        {"SELECT PLAYERS", OPT_PAGE_CONTROL_ASSIGN},
        {"PLAYER SETTINGS", OPT_PAGE_PLAYER_SETTINGS},
        {"GAME BINDINGS", OPT_PAGE_BINDINGS},
        {"INPUT DEVICES", OPT_PAGE_CONTROL_SETTINGS},
    };
    stack_is(1, OPT_PAGE_ROOT, 0, 0, 0);
    open_page(OPT_PAGE_CONTROL);
    OptRoot *root = NativeOptions_PageData(owner);
    OptLive *control_live = &s_live[page_of(owner) - k_pages];
    check(root && root->node.id == OPT_PAGE_CONTROL && control_live->host && wrap_count == 0 &&
              native_ui_scene_focus() == OPT_ROW_ID && control_live->hs.root.child_count == 5 &&
              control_live->hs.rows[4].id == 80,
          "Player Options is a host page of its own with four entries and Go Back, focused on the first");
    for (int i = 0; i < 4; ++i) {
        check(!strcmp(host_text(control_live, i == 0 ? "row.0" : i == 1 ? "row.1" : i == 2 ? "row.2" : "row.3"), entries[i].caption) &&
                  control_live->hs.rows[i].id == OPT_ROW_ID + i,
              "an entry has its caption and the next row below it");
        host_opens();
        binding_input(OPT_ROW_ID + i, EVENT_ACCEPT);
        host_closes();
        check(switches == 1 && switch_opened == entries[i].opens, "an entry opens its own page after the fade");
        switches = 0;
        close_page(owner);
        open_page(OPT_PAGE_CONTROL);
    }
    close_page(owner);

    /* The pages that open as overlays are the ones the pause code names (its choices and Control Options), no more. */
    {
        int agree = 1;
        for (int p = 0; p < OPT_PAGES; ++p) {
            const int declared = k_pages[p].hooks && k_pages[p].hooks->overlay_child;
            const int named = NativeOptions_IsPauseOptionsChoice(k_pages[p].id) || k_pages[p].id == OPT_PAGE_CONTROL;
            if (declared != named) agree = 0;
        }
        check(agree, "the pages declaring an overlay child are the pause code's options choices and Control Options");
    }
    /* Every page of tabs declares its first tab's player or nothing, and a page that lists several row lists names the
     * one it uses now. */
    {
        int whole = 1;
        for (int p = 0; p < OPT_PAGES; ++p) {
            const OptPageHooks *hooks = k_pages[p].hooks;
            if (hooks && hooks->sections && hooks->sections->count > OPT_MAX_SECTIONS) whole = 0;
            if (hooks && hooks->rows_now && page_of(k_pages[p].id)->rows != hooks->rows_now()) whole = 0;
        }
        check(whole, "a page with several row lists resolves to the list it names now");
    }
    /* The pause tabs open Control Options through the compact player page. A parent that hosts overlays makes it one. */
    stack_is(2, 10, GAME_PAGE_COMPACT_OPTIONS, 0, 0); /* the page is not on the stack while it is acquired */
    open_page(OPT_PAGE_CONTROL);
    stack_is(2, GAME_PAGE_COMPACT_OPTIONS, OPT_PAGE_CONTROL, 0, 0);
    root = NativeOptions_PageData(owner);
    check((root->node.flags & NODE_OVERLAY) && native_ui_scene_active() && s_live[page_of(owner) - k_pages].host,
          "a parent that hosts overlays opens Control Options as an overlay with its panel opening");
    close_page(owner);
    stack_is(2, 10, 3, 0, 0);
    open_page(OPT_PAGE_CONTROL);
    root = NativeOptions_PageData(owner);
    check(!(root->node.flags & NODE_OVERLAY), "the main menu opens Control Options as a full page");
    close_page(owner);
    stack_is(2, 10, GAME_PAGE_COMPACT_OPTIONS, 0, 0); /* the page is not on the stack while it is acquired */
    open_page(OPT_PAGE_CONTROL);
    stack_is(2, GAME_PAGE_COMPACT_OPTIONS, OPT_PAGE_CONTROL, 0, 0);
    root = NativeOptions_PageData(owner);
    host_opens();
    binding_input(80, EVENT_ACCEPT);
    host_closes();
    check(returns == 1 && ready && choice == -1, "Go Back from the pause menu answers the pause menu with its Back choice");
    ready = 0;
    close_page(owner);
}

static const char *value_text(int row)
{
    OptText *text = (OptText *)(void *)on_page(OPT_VALUE_ID + row);
    return text && text->text ? (const char *)text->text : "";
}

static void assign_input(int at, const char *id, const char *name, int player, int choices)
{
    assign_device(at, id, name, player);
    assign_host.view.row[at].choices = choices;
}

/* Five inputs: the keyboard and mouse on player 1, a pad on player 2 and three pads that play nobody. */
static void assign_five(void)
{
    memset(&assign_host, 0, sizeof assign_host);
    assign_host.view.count = 5;
    assign_input(0, "kbm", "KEYBOARD AND MOUSE", 1, 0x3);
    assign_input(1, "pad:aa:1", "Pad A", 2, 0x3);
    assign_input(2, "pad:bb:1", "Pad B", 0, 0x4);
    assign_input(3, "pad:bb:2", "Pad B 2", 0, 0x4);
    assign_input(4, "pad:cc:1", "XBOX WIRELESS CONTROLLER", 0, 0x4);
}

static int selector_visible_arrows(int node_id);

/* Select Players is player first: PLAYER N at the top, then PLUGGED IN, INPUT, REFRESH INPUTS and Go Back. */
static void assign_tests(void)
{
    const int page = OPT_PAGE_CONTROL_ASSIGN;
    const int select = OPT_ROW_ID + ASSIGN_SELECT_ROW;
    const int plug = OPT_ROW_ID + ASSIGN_PLUG_ROW, input = OPT_ROW_ID + ASSIGN_INPUT_ROW;
    const int refresh = OPT_ROW_ID + ASSIGN_REFRESH_ROW;
    s_assign.player = 1;
    assign_five();
    stack_is(2, OPT_PAGE_CONTROL, page, 0, 0);
    open_page(page);
    OptElement *back = row_node(80);
    check(wrap_count == ASSIGN_ROW_COUNT && ASSIGN_ROW_COUNT == 5 && list_count == 0,
          "Select Players wraps its five rows as buttons and has no list");
    check(panel_fits(page_of(owner)), "the rows fit the panel");
    check(!strcmp(row_text(select), ""), "the player selector has no caption");
    check(row_node(select)->links[1] == &row_node(input)->node && row_node(input)->links[1] == &row_node(refresh)->node &&
              row_node(refresh)->links[1] == &back->node && back->links[1] == &row_node(select)->node &&
              row_node(select)->links[0] == &back->node && row_node(input)->links[0] == &row_node(select)->node,
          "PLAYER 1 skips disabled PLUGGED IN in vertical links");
    check(!strcmp(row_text(plug), "PLUGGED IN") && !strcmp(row_text(input), "INPUT") &&
              !strcmp(row_text(refresh), "REFRESH INPUTS"),
          "the rows carry the player first captions");

    /* PLAYER 1 at the top: always plugged in, its PLUGGED IN dimmed and never asked. */
    check(!strcmp(value_text(ASSIGN_SELECT_ROW), "PLAYER 1"), "the page opens on PLAYER 1");
    check(!strcmp(value_text(ASSIGN_PLUG_ROW), "ON") && !strcmp(value_text(ASSIGN_INPUT_ROW), "KEYBOARD AND MOUSE"),
          "PLAYER 1 shows PLUGGED IN ON and its input");
    check((row_node(plug)->node.flags & NODE_DISABLED) && !(row_node(input)->node.flags & NODE_DISABLED),
          "PLAYER 1's PLUGGED IN is dimmed and its INPUT works");
    check(!strcmp(assign_host.pulse_id, ""), "the keyboard and mouse of PLAYER 1 beats no cadence");
    binding_input(plug, EVENT_RIGHT);
    binding_input(plug, EVENT_LEFT);
    binding_input(plug, EVENT_ACCEPT);
    check(assign_host.asks == 0, "PLAYER 1 can never be unplugged from the page");
    check(selector_visible_arrows(select) == 2, "the selector shows both arrows with more than one player to choose");

    /* The selector turns through the players that can be chosen: PLAYER 3 follows plugged in PLAYER 2, PLAYER 4 waits
     * for PLAYER 3. */
    binding_input(select, EVENT_RIGHT);
    check(!strcmp(value_text(ASSIGN_SELECT_ROW), "PLAYER 2") && !strcmp(value_text(ASSIGN_PLUG_ROW), "ON") &&
              !strcmp(value_text(ASSIGN_INPUT_ROW), "PAD A") && !(row_node(plug)->node.flags & NODE_DISABLED) &&
              row_node(select)->links[1] == &row_node(plug)->node && row_node(plug)->links[1] == &row_node(input)->node,
          "PLAYER 2 shows its pad and relinks PLUGGED IN into the vertical ring");
    check(!strcmp(assign_host.pulse_id, "pad:aa:1") && assign_host.pulse_player == 2,
          "PLAYER 2's pad beats the cadence of player 2");
    binding_input(select, EVENT_RIGHT);
    check(!strcmp(value_text(ASSIGN_SELECT_ROW), "PLAYER 3") && !strcmp(value_text(ASSIGN_PLUG_ROW), "OFF") &&
              !strcmp(value_text(ASSIGN_INPUT_ROW), "NONE") && (row_node(input)->node.flags & NODE_DISABLED) &&
              row_node(plug)->links[1] == &row_node(refresh)->node &&
              row_node(refresh)->links[0] == &row_node(plug)->node && !strcmp(assign_host.pulse_id, ""),
          "PLAYER 3 is not plugged in: INPUT is skipped in vertical links, reads NONE and is dimmed, and no pad beats");
    binding_input(select, EVENT_RIGHT);
    check(!strcmp(value_text(ASSIGN_SELECT_ROW), "PLAYER 1"), "PLAYER 4 is skipped while PLAYER 3 is not plugged in");
    binding_input(select, EVENT_LEFT);
    check(!strcmp(value_text(ASSIGN_SELECT_ROW), "PLAYER 3"), "left from PLAYER 1 wraps to PLAYER 3");
    check(assign_host.asks == 0, "the selector asks nothing");

    /* PLUGGED IN of PLAYER 3 asks once and keeps the row while the answer is pending. */
    binding_input(plug, EVENT_RIGHT);
    check(assign_host.asks == 1 && assign_host.kind == N64C_ASSIGN_ASK_PLAYER_ON && assign_host.player == 3,
          "PLUGGED IN turned on asks the shim to plug in PLAYER 3");
    binding_input(plug, EVENT_LEFT);
    frame();
    check(assign_host.asks == 1, "nothing more is asked while the answer is pending");
    assign_host.answer = ASK_APPLIED;
    assign_input(2, "pad:bb:1", "Pad B", 3, 0x7);
    frame();
    check(!strcmp(value_text(ASSIGN_PLUG_ROW), "ON") && !strcmp(value_text(ASSIGN_INPUT_ROW), "PAD B") &&
              !(row_node(input)->node.flags & NODE_DISABLED) && !strcmp(assign_host.pulse_id, "pad:bb:1") &&
              assign_host.pulse_player == 3,
          "the applied state shows ON, the spare pad as INPUT, and that pad beats the cadence of player 3");

    /* INPUT turns through the connected inputs. A refusal leaves the input in force on show. */
    binding_input(input, EVENT_RIGHT);
    check(assign_host.asks == 2 && assign_host.kind == N64C_ASSIGN_ASK_GIVE && assign_host.player == 3 &&
              !strcmp(assign_host.id, "pad:bb:2"),
          "right on INPUT gives PLAYER 3 the next input");
    assign_host.answer = N64C_ASK_REFUSED;
    frame();
    check(!strcmp(value_text(ASSIGN_INPUT_ROW), "PAD B") && assign_host.asks == 2,
          "a refused edit leaves the input in force on show");
    binding_input(input, EVENT_LEFT);
    check(assign_host.asks == 3 && assign_host.kind == N64C_ASSIGN_ASK_GIVE && !strcmp(assign_host.id, "pad:aa:1"),
          "left on INPUT gives PLAYER 3 the input before (a swap the shim makes)");
    assign_host.answer = ASK_APPLIED;
    frame();

    /* PLAYER 4 can be chosen once PLAYER 3 is plugged in. */
    binding_input(select, EVENT_RIGHT);
    check(!strcmp(value_text(ASSIGN_SELECT_ROW), "PLAYER 4") && !strcmp(value_text(ASSIGN_PLUG_ROW), "OFF"),
          "PLAYER 4 can be chosen once PLAYER 3 is plugged in");
    binding_input(select, EVENT_LEFT);

    /* PLUGGED IN of PLAYER 3 turned off. */
    binding_input(plug, EVENT_LEFT);
    check(assign_host.asks == 4 && assign_host.kind == ASSIGN_ASK_PLAYER_OFF && assign_host.player == 3,
          "PLUGGED IN turned off asks the shim to unplug PLAYER 3");
    assign_host.answer = ASK_APPLIED;
    assign_input(2, "pad:bb:1", "Pad B", 0, 0x4);
    frame();
    check(!strcmp(value_text(ASSIGN_PLUG_ROW), "OFF") && !strcmp(value_text(ASSIGN_INPUT_ROW), "NONE"),
          "PLAYER 3 shows OFF and NONE");

    /* A button on a pad shows the player that pad plays and asks for nothing. */
    assign_host.view.press = 5;
    snprintf(assign_host.view.focus, sizeof assign_host.view.focus, "pad:aa:1");
    frame();
    check(!strcmp(value_text(ASSIGN_SELECT_ROW), "PLAYER 2") && assign_host.asks == 4, "a pad button shows its player");
    frame();
    binding_input(select, EVENT_LEFT);
    frame();
    /* Same pad pressing again while navigating never bounces player back. */
    assign_host.view.press = 6;
    snprintf(assign_host.view.focus, sizeof assign_host.view.focus, "pad:aa:1");
    frame();
    check(!strcmp(value_text(ASSIGN_SELECT_ROW), "PLAYER 1"), "continued presses on the same pad do not bounce player");
    /* Single-pad setup: pressing on the lone pad never overrides manual PLAYER 2 selection. */
    {
        AssignView saved_view = assign_host.view;
        assign_host.view.count = 1;
        assign_device(0, "pad:solo:1", "Solo Pad", 1);
        assign_host.view.press = 10;
        snprintf(assign_host.view.focus, sizeof assign_host.view.focus, "pad:solo:1");
        frame();
        binding_input(select, EVENT_RIGHT);
        check(!strcmp(value_text(ASSIGN_SELECT_ROW), "PLAYER 2"), "single-pad user steps to PLAYER 2");
        assign_host.view.press = 11;
        frame();
        check(!strcmp(value_text(ASSIGN_SELECT_ROW), "PLAYER 2"), "single-pad button press never bounces back to PLAYER 1");
        assign_host.view = saved_view;
        frame();
        s_assign.player = 1;
        frame();
    }

    /* PLAYER 2's pad goes away while PLAYER 3 is shown: PLAYER 3 can no longer be chosen and the page shows PLAYER 2. */
    binding_input(select, EVENT_RIGHT);
    binding_input(select, EVENT_RIGHT);
    check(!strcmp(value_text(ASSIGN_SELECT_ROW), "PLAYER 3"), "PLAYER 3 is shown");
    assign_host.view.count = 1;
    frame();
    check(!strcmp(value_text(ASSIGN_SELECT_ROW), "PLAYER 2") && !strcmp(value_text(ASSIGN_PLUG_ROW), "OFF") &&
              panel_fits(page_of(owner)),
          "a player that can no longer be chosen gives way to the player below it");

    /* REFRESH INPUTS asks the host to rescan connected SDL3 gamepads without closing the page. */
    binding_input(refresh, EVENT_ACCEPT);
    check(assign_host.asks == 5 && assign_host.kind == ASSIGN_ASK_REFRESH && fade.mode != FADE_CLOSING,
          "REFRESH INPUTS asks the host to rescan gamepads and keeps the page open");
    binding_input(refresh, EVENT_ACCEPT);
    check(assign_host.asks == 5, "REFRESH INPUTS does not double-ask while pending");
    assign_host.answer = ASK_APPLIED;
    frame();

    /* Go Back ends the Options session as every page does and stops the cadence at once, during the close fade too. */
    const int assign_commits = commit_host.commits;
    binding_input(80, EVENT_ACCEPT);
    check(fade.mode == FADE_CLOSING && !strcmp(assign_host.pulse_id, ""),
          "Go Back starts the close fade and stops the cadence immediately");
    frame();
    check(!strcmp(assign_host.pulse_id, ""), "the closing fade keeps the cadence off");
    fade.mode = FADE_CLOSED;
    frame();
    check(commit_host.commits == assign_commits + 1, "Select Players ends the Options session on Go Back");
    close_page(owner);

    /* B is Go Back too. */
    assign_five();
    open_page(page);
    send(owner, NativeOptions_PageData(owner), EVENT_BACK);
    fade.mode = FADE_CLOSED;
    frame();
    check(commit_host.commits == assign_commits + 2, "B on Select Players ends the Options session");
    close_page(owner);

    /* The page remembers the player and a reopened page shows it. */
    assign_five();
    s_assign.player = 2;
    stack_is(2, OPT_PAGE_CONTROL, page, 0, 0);
    open_page(page);
    check(!strcmp(value_text(ASSIGN_SELECT_ROW), "PLAYER 2"), "the page opens on the player chosen before");
    close_page(owner);

    /* A name wider than the row is cut at a word end and keeps its number. No text is scaled. */
    assign_five();
    assign_input(1, "pad:dd:1", "The Extraordinarily Long Product Name Of A Pad Nobody Can Say 2", 2, 0x3);
    s_assign.player = 2;
    open_page(page);
    const char *long_name = value_text(ASSIGN_INPUT_ROW);
    check(strlen(long_name) > 10 && long_name[strlen(long_name) - 2] == ' ' && long_name[strlen(long_name) - 1] == '2',
          "a long name keeps its number");
    check(5 * (int)strlen(long_name) - 1 + 2 <= on_page(OPT_VALUE_ID + ASSIGN_INPUT_ROW)->w, "and fits the row");
    check(strncmp(long_name, "THE EXTRAORDINARILY", 19) == 0, "and is cut at a word end");
    check(((OptText *)(void *)on_page(OPT_VALUE_ID + ASSIGN_INPUT_ROW))->node.scale_x == 1.0f, "and is not scaled");
    close_page(owner);

    /* KEYBOARD AND MOUSE shows whole, unscaled and inside the panel's right margin at the game font's width. The VM 5000
     * capture read KEYBOARD AND at about 8 surface pixels a glyph, so the page is measured from 5 to 9. */
    {
        const int saved_glyph = glyph_width;
        int whole = 1;
        for (glyph_width = 5; glyph_width <= 9; ++glyph_width) {
            assign_five();
            s_assign.player = 1;
            stack_is(2, OPT_PAGE_CONTROL, page, 0, 0);
            open_page(page);
            const OptNode *panel = on_page(page_of(owner)->look->panel);
            const OptText *name = (const OptText *)(void *)on_page(OPT_VALUE_ID + ASSIGN_INPUT_ROW);
            const int need = Node_MeasureTextPrefix(name->font, (u8 *)"KEYBOARD AND MOUSE", 18) + 2;
            if (strcmp(value_text(ASSIGN_INPUT_ROW), "KEYBOARD AND MOUSE") || name->node.scale_x != 1.0f ||
                name->node.w < need || name->node.x + name->node.w > panel->w - OPT_MARGIN ||
                panel->x < OPT_PANEL_SCREEN_MARGIN || !panel_fits(page_of(owner))) {
                printf("FAIL Select Players glyph %d: INPUT reads \"%s\" in x=%d w=%d need=%d panel w=%d\n",
                       glyph_width, value_text(ASSIGN_INPUT_ROW), name->node.x, name->node.w, need, panel->w);
                whole = 0;
            }
            close_page(owner);
        }
        glyph_width = saved_glyph;
        check(whole, "KEYBOARD AND MOUSE fits whole inside the Select Players panel at every glyph width");
    }

    /* Inside a match the roster is fixed: PLUGGED IN and INPUT are dimmed. */
    assign_five();
    assign_host.view.in_match = 1;
    s_assign.player = 2;
    open_page(page);
    check((row_node(plug)->node.flags & NODE_DISABLED) && (row_node(input)->node.flags & NODE_DISABLED) &&
              !(row_node(select)->node.flags & NODE_DISABLED) &&
              row_node(select)->links[1] == &row_node(refresh)->node &&
              row_node(refresh)->links[0] == &row_node(select)->node,
          "inside a match PLUGGED IN and INPUT are dimmed and skipped directly to REFRESH INPUTS");
    binding_input(plug, EVENT_RIGHT);
    binding_input(input, EVENT_RIGHT);
    check(assign_host.asks == 0, "inside a match no edit is asked");
    close_page(owner);
    s_assign.player = 1;
}

/* The contiguous player rule for all 16 plugged in and unplugged combinations of PLAYER 1 to PLAYER 4:
 * PLAYER N can be chosen only while PLAYER N - 1 is plugged in, and PLAYER 1 always. PLUGGED IN of PLAYER 1 never turns.
 * Then the page itself, for the 8 combinations of PLAYER 2 to PLAYER 4 with PLAYER 1 always plugged in:
 * the selector visits exactly the players the rule allows, PLAYER 1's PLUGGED IN is dimmed and never asked, and a
 * player's PLUGGED IN works exactly when it can be chosen. */
static void assign_contiguous_tests(void)
{
    for (unsigned plugged = 0; plugged < 16; ++plugged) {
        char what[160];
        for (int player = 1; player <= 4; ++player) {
            const int want = player == 1 || (plugged & (1u << (player - 2))) != 0;
            snprintf(what, sizeof what, "P1..P4 plugged mask %u%u%u%u: PLAYER %d %s", plugged & 1, (plugged >> 1) & 1,
                     (plugged >> 2) & 1, (plugged >> 3) & 1, player, want ? "can be chosen" : "cannot be chosen");
            check(native_assign_player_selectable(plugged, player) == want, what);
            snprintf(what, sizeof what, "P1..P4 plugged mask %u%u%u%u: PLUGGED IN of PLAYER %d %s", plugged & 1,
                     (plugged >> 1) & 1, (plugged >> 2) & 1, (plugged >> 3) & 1, player,
                     player != 1 && want ? "turns" : "is fixed");
            check(native_assign_player_toggleable(plugged, player) == (player != 1 && want), what);
        }
        check(!native_assign_player_selectable(plugged, 0) && !native_assign_player_selectable(plugged, 5),
              "no player outside 1 to 4 can be chosen");
    }

    const int select = OPT_ROW_ID + ASSIGN_SELECT_ROW, plug = OPT_ROW_ID + ASSIGN_PLUG_ROW;
    static const char *const pad_ids[] = {"pad:p2:1", "pad:p3:1", "pad:p4:1"};
    for (unsigned higher = 0; higher < 8; ++higher) {
        char what[160];
        memset(&assign_host, 0, sizeof assign_host);
        assign_input(0, "pad:p1:1", "PAD ONE", 1, 0xF);
        assign_host.view.count = 1;
        for (int k = 0; k < 3; ++k)
            if (higher & (1u << k)) {
                assign_input(assign_host.view.count, pad_ids[k], "PAD", k + 2, 0xF);
                ++assign_host.view.count;
            }
        const unsigned plugged = 1u | (higher << 1);
        s_assign.player = 1;
        stack_is(2, OPT_PAGE_CONTROL, OPT_PAGE_CONTROL_ASSIGN, 0, 0);
        open_page(OPT_PAGE_CONTROL_ASSIGN);
        snprintf(what, sizeof what, "P2..P4 plugged %u%u%u: PLAYER 1 is plugged in and cannot be unplugged",
                 higher & 1, (higher >> 1) & 1, (higher >> 2) & 1);
        binding_input(plug, EVENT_LEFT);
        binding_input(plug, EVENT_RIGHT);
        check(!strcmp(value_text(ASSIGN_PLUG_ROW), "ON") && (row_node(plug)->node.flags & NODE_DISABLED) &&
                  assign_host.asks == 0,
              what);
        unsigned visited = 1u;
        for (int turn = 0; turn < 4; ++turn) {
            binding_input(select, EVENT_RIGHT);
            int shown = 0;
            sscanf(value_text(ASSIGN_SELECT_ROW), "PLAYER %d", &shown);
            if (shown >= 1 && shown <= 4) {
                visited |= 1u << (shown - 1);
                const int toggle_works = !(row_node(plug)->node.flags & NODE_DISABLED);
                snprintf(what, sizeof what, "P2..P4 plugged %u%u%u: PLUGGED IN of PLAYER %d works as the rule says",
                         higher & 1, (higher >> 1) & 1, (higher >> 2) & 1, shown);
                check(toggle_works == native_assign_player_toggleable(plugged, shown), what);
            }
        }
        unsigned allowed = 0;
        for (int player = 1; player <= 4; ++player)
            if (native_assign_player_selectable(plugged, player)) allowed |= 1u << (player - 1);
        snprintf(what, sizeof what, "P2..P4 plugged %u%u%u: the selector visits exactly the players allowed",
                 higher & 1, (higher >> 1) & 1, (higher >> 2) & 1);
        check(visited == allowed, what);
        close_page(owner);
    }
    s_assign.player = 1;
}

/* Zero inputs detected never fabricates KBM; gamepad-only omits KBM; KBM detected always appears first and follows peer
 * plug/player assignment rules across Select Players, Configure Input Devices, and Game Bindings. */
static void assign_peer_and_empty_tests(void)
{
    const int assign_page = OPT_PAGE_CONTROL_ASSIGN;
    const int cfg_page = OPT_PAGE_CONTROL_SETTINGS;
    const int bind_page = OPT_PAGE_BINDINGS;
    const int select = OPT_ROW_ID + ASSIGN_SELECT_ROW;
    const int plug = OPT_ROW_ID + ASSIGN_PLUG_ROW;
    const int input = OPT_ROW_ID + ASSIGN_INPUT_ROW;
    const int dev_row = OPT_ROW_ID + CONFIGURE_DEVICE_ROW;
    const int test_row = OPT_ROW_ID + CONFIGURE_TEST_ROW;

    /* Zero detected inputs (Android with no physical keyboard and mouse and no gamepad): PLAYER 1 stays plugged in with
     * INPUT NONE, only PLAYER 1 can be chosen, and KEYBOARD AND MOUSE is never made up. */
    memset(&assign_host, 0, sizeof assign_host);
    s_assign.player = 1;
    stack_is(2, OPT_PAGE_CONTROL, assign_page, 0, 0);
    open_page(assign_page);
    check(!strcmp(value_text(ASSIGN_SELECT_ROW), "PLAYER 1") && !strcmp(value_text(ASSIGN_PLUG_ROW), "ON") &&
              !strcmp(value_text(ASSIGN_INPUT_ROW), "NONE"),
          "Select Players with 0 inputs shows PLAYER 1 plugged in with INPUT NONE, never a made up keyboard");
    check(selector_visible_arrows(select) == 2,
          "Select Players with 0 inputs still offers PLAYER 2, since PLAYER 1 is always plugged in");
    check((row_node(plug)->node.flags & NODE_DISABLED) && (row_node(input)->node.flags & NODE_DISABLED),
          "Select Players with 0 inputs dims PLUGGED IN and INPUT");
    check(!strcmp(assign_host.pulse_id, ""), "Select Players with 0 inputs beats no cadence");
    binding_input(select, EVENT_RIGHT);
    binding_input(select, EVENT_LEFT);
    binding_input(plug, EVENT_RIGHT);
    binding_input(input, EVENT_RIGHT);
    check(assign_host.asks == 0, "Select Players with 0 inputs ignores direction edits safely");
    close_page(owner);

    /* Configure Input Devices with 0 inputs shows NO DEVICE ASSIGNED on Player 1 (never fabricates KBM). */
    cfg_host_defaults();
    selected_player = 0;
    stack_is(2, OPT_PAGE_CONTROL, cfg_page, 0, 0);
    open_page(cfg_page);
    check(!strcmp(value_text(CONFIGURE_DEVICE_ROW), "NO DEVICE ASSIGNED") &&
              !(row_node(test_row)->node.flags & NODE_VISIBLE),
          "Configure Input Devices with 0 inputs shows NO DEVICE ASSIGNED on Player 1");
    close_page(cfg_page);

    /* The binding editor cannot fall back to keyboard slots while empty. */
    stack_is(2, OPT_PAGE_CONTROL, bind_page, 0, 0);
    open_page(bind_page);
    check(!strcmp(value_text(BIND_CATEGORY), "NO DEVICE ASSIGNED") && !s_bindings.count &&
              !(on_page(OPT_ROW_ID + BIND_FIRST)->flags & NODE_VISIBLE),
          "Game Bindings with no inputs hides the keyboard scheme");
    binding_input(OPT_ROW_ID + BIND_FIRST, EVENT_ACCEPT);
    controls.clear = true;
    frame();
    binding_input(OPT_ROW_ID + BIND_RESET, EVENT_ACCEPT);
    check(!s_bindings.capturing && !s_bindings.asking && !controls.clear, "empty bindings cannot capture or clear");
    assign_host.view.count = 1;
    assign_input(0, "pad:aa:1", "Pad A", 1, 0x1);
    frame();
    check(s_bindings.is_pad && s_bindings.count && (on_page(OPT_ROW_ID + BIND_FIRST)->flags & NODE_VISIBLE),
          "Game Bindings opens the pad scheme on hotplug");
    assign_host.view.count = 0;
    frame();
    check(!s_bindings.count && !s_bindings.has_kbm, "unplugging the last pad leaves Game Bindings empty");
    close_page(owner);

    /* Gamepad-only (KBM undetected, a GameSir on Android): PLAYER 1 plays Pad A, which beats the cadence of player 1,
     * and KBM is absent everywhere. PLAYER 2 can be chosen since PLAYER 1 is plugged in. */
    memset(&assign_host, 0, sizeof assign_host);
    assign_host.view.count = 1;
    assign_input(0, "pad:aa:1", "Pad A", 1, 0x1);
    s_assign.player = 1;
    stack_is(2, OPT_PAGE_CONTROL, assign_page, 0, 0);
    open_page(assign_page);
    check(!strcmp(value_text(ASSIGN_SELECT_ROW), "PLAYER 1") && !strcmp(value_text(ASSIGN_PLUG_ROW), "ON") &&
              !strcmp(value_text(ASSIGN_INPUT_ROW), "PAD A") && !strcmp(assign_host.pulse_id, "pad:aa:1") &&
              assign_host.pulse_player == 1 && selector_visible_arrows(select) == 2,
          "gamepad-only Select Players shows Pad A on PLAYER 1 without KBM and beats the player 1 cadence");
    binding_input(input, EVENT_RIGHT);
    check(assign_host.asks == 0, "INPUT with its only input in place asks nothing");
    close_page(owner);

    cfg_host_defaults();
    selected_player = 0;
    stack_is(2, OPT_PAGE_CONTROL, cfg_page, 0, 0);
    open_page(cfg_page);
    check(!strcmp(value_text(CONFIGURE_DEVICE_ROW), "PAD A") &&
              (row_node(test_row)->node.flags & NODE_VISIBLE) &&
              !(row_node(dev_row)->node.flags & NODE_DISABLED),
          "gamepad-only Configure Input Devices shows Pad A and TEST VIBRATION on Player 1");
    close_page(cfg_page);

    /* Gamepad-only Game Bindings opens on Pad A's gamepad scheme without KBM. */
    selected_player = 0;
    stack_is(2, OPT_PAGE_CONTROL, bind_page, 0, 0);
    open_page(bind_page);
    check(s_bindings.player == 0 && s_bindings.is_pad && !s_bindings.has_kbm &&
              !strcmp(s_bindings.pad_id, "pad:aa:1"),
          "gamepad-only Game Bindings shows Player 1 gamepad scheme with no KBM");
    close_page(bind_page);

    /* KBM detected after 2 gamepads still appears first in list (index 0) on Player 3 and follows peer edits. */
    memset(&assign_host, 0, sizeof assign_host);
    assign_host.view.count = 3;
    assign_input(0, "kbm", "KEYBOARD AND MOUSE", 3, 0x7);
    assign_input(1, "pad:aa:1", "Pad A", 1, 0x7);
    assign_input(2, "pad:bb:1", "Pad B", 2, 0x7);
    s_assign.player = 3;
    stack_is(2, OPT_PAGE_CONTROL, assign_page, 0, 0);
    open_page(assign_page);
    check(!strcmp(value_text(ASSIGN_SELECT_ROW), "PLAYER 3") && !strcmp(value_text(ASSIGN_PLUG_ROW), "ON") &&
              !strcmp(value_text(ASSIGN_INPUT_ROW), "KEYBOARD AND MOUSE") && !strcmp(assign_host.pulse_id, "") &&
              selector_visible_arrows(select) == 2,
          "KBM detected after 2 pads plays PLAYER 3 and beats no cadence");
    /* Configure Input Devices on Player 3 shows KBM tuning without TEST VIBRATION. */
    close_page(owner);
    cfg_host_defaults();
    selected_player = 2;
    stack_is(2, OPT_PAGE_CONTROL, cfg_page, 0, 0);
    open_page(cfg_page);
    check(!strcmp(value_text(CONFIGURE_DEVICE_ROW), "KEYBOARD AND MOUSE") &&
              !(row_node(test_row)->node.flags & NODE_VISIBLE),
          "Configure Input Devices shows KBM on Player 3 without TEST VIBRATION");
    close_page(cfg_page);
    /* Game Bindings on Player 3 focuses KBM scheme cleanly. */
    selected_player = 2;
    stack_is(2, OPT_PAGE_CONTROL, bind_page, 0, 0);
    open_page(bind_page);
    check(s_bindings.player == 2 && !s_bindings.is_pad && s_bindings.has_kbm,
          "Game Bindings on Player 3 uses KBM scheme when KBM is assigned to Player 3");
    close_page(bind_page);

    /* PLAYER 2 takes the keyboard and mouse by INPUT, a peer swap like any pad, and PLAYER 3 is unplugged after. */
    s_assign.player = 2;
    stack_is(2, OPT_PAGE_CONTROL, assign_page, 0, 0);
    open_page(assign_page);
    binding_input(input, EVENT_LEFT);
    check(assign_host.asks == 1 && assign_host.kind == N64C_ASSIGN_ASK_GIVE && !strcmp(assign_host.id, "pad:aa:1") &&
              assign_host.player == 2,
          "left on INPUT of PLAYER 2 asks for the input before Pad B");
    assign_host.answer = N64C_ASK_REFUSED;
    frame();
    binding_input(input, EVENT_RIGHT);
    check(assign_host.asks == 2 && assign_host.kind == N64C_ASSIGN_ASK_GIVE && !strcmp(assign_host.id, "kbm") &&
              assign_host.player == 2,
          "right on INPUT of PLAYER 2 wraps to the keyboard and mouse");
    assign_host.answer = ASK_APPLIED;
    assign_input(0, "kbm", "KEYBOARD AND MOUSE", 2, 0x7);
    assign_input(2, "pad:bb:1", "Pad B", 3, 0x7);
    frame();
    check(!strcmp(value_text(ASSIGN_INPUT_ROW), "KEYBOARD AND MOUSE"), "PLAYER 2 shows the keyboard and mouse");
    binding_input(select, EVENT_RIGHT);
    binding_input(plug, EVENT_LEFT);
    check(assign_host.asks == 3 && assign_host.kind == ASSIGN_ASK_PLAYER_OFF && assign_host.player == 3,
          "turning PLAYER 3 off asks to unplug that player");
    assign_host.answer = ASK_APPLIED;
    assign_input(2, "pad:bb:1", "Pad B", 0, 0x4);
    frame();
    check(!strcmp(value_text(ASSIGN_PLUG_ROW), "OFF") && !strcmp(value_text(ASSIGN_INPUT_ROW), "NONE") &&
              (row_node(input)->node.flags & NODE_DISABLED),
          "an unplugged player shows OFF and NONE and dims INPUT");
    close_page(owner);
    s_assign.player = 1;
}

/* CONFIGURE INPUT DEVICES: PLAYER 1..4 top selector, category selector, full per-stick/mouse/keyboard tuning. */
static void cfg_host_settle(void)
{
    if (cfg_host.answer == N64C_ASK_PENDING) {
        if (cfg_host.error) {
            cfg_host.answer = N64C_ASK_REFUSED;
        } else {
            cfg_host.current = cfg_host.pending;
            cfg_host.answer = ASK_APPLIED;
        }
    }
    frame();
}

static int selector_visible_arrows(int node_id)
{
    OptNode *sel = on_page(node_id);
    if (!sel) return 0;
    OptNode *inner = sel->child && sel->child->kind == KIND_ELEMENT ? sel->child : sel;
    int count = 0;
    for (OptNode *c = inner->child; c; c = c->next)
        if (c->kind == KIND_IMAGE && (c->flags & NODE_VISIBLE)) ++count;
    return count;
}

static int configure_text_unscaled(void)
{
    const int panel_w = on_page(k_main_look.panel)->w;
    for (int row = 0; row < CONFIGURE_BACK_ROW; ++row) {
        OptNode *node = on_page(OPT_ROW_ID + row);
        if (!(node->flags & NODE_VISIBLE)) continue;
        OptText *caption = caption_of(node);
        if (row == CONFIGURE_DEVICE_ROW) {
            OptText *val = (OptText *)(void *)on_page(OPT_VALUE_ID + row);
            if (!val || val->node.scale_x < 1.0f || val->node.x + val->node.w > panel_w) return 0;
            continue;
        }
        if (row == CONFIGURE_TEST_ROW) {
            if (!caption || caption->node.scale_x < 1.0f || caption->node.w > panel_w) return 0;
            continue;
        }
        OptText *value = (OptText *)(void *)on_page(OPT_VALUE_ID + row);
        OptText *slider_text = (OptText *)(void *)on_page(OPT_SLIDER_TEXT_ID + row);
        OptText *shown_val = value && (value->node.flags & NODE_VISIBLE) ? value : slider_text;
        if (!caption || !shown_val || caption->node.scale_x < 1.0f || shown_val->node.scale_x < 1.0f) return 0;
        if (shown_val->node.x + shown_val->node.w > panel_w) return 0;
        if (caption->node.x + caption->node.w > shown_val->node.x) return 0;
        if (caption->text &&
            Node_MeasureTextPrefix(caption->font, (u8 *)(uintptr_t)caption->text, (s32)strlen((const char *)caption->text)) >
                caption->node.w)
            return 0;
    }
    return 1;
}

static void configure_tests(void)
{
    static const char *const k_players[4] = {"PLAYER 1", "PLAYER 2", "PLAYER 3", "PLAYER 4"};
    const int page = OPT_PAGE_CONTROL_SETTINGS;
    const int dev_row = OPT_ROW_ID + CONFIGURE_DEVICE_ROW;
    const int test_row = OPT_ROW_ID + CONFIGURE_TEST_ROW;
    const int saved_glyph = glyph_width;
    const int saved_player = selected_player;

    /* Player 1 has 2 devices (KBM + DualSense), Player 2 has 1 device (Xbox Series X), Player 3/4 have 0. */
    memset(&assign_host, 0, sizeof assign_host);
    assign_host.view.count = 3;
    snprintf(assign_host.view.row[0].id, sizeof assign_host.view.row[0].id, "kbm");
    snprintf(assign_host.view.row[0].name, sizeof assign_host.view.row[0].name, "KEYBOARD AND MOUSE");
    assign_host.view.row[0].player = 1;
    snprintf(assign_host.view.row[1].id, sizeof assign_host.view.row[1].id, "pad:p1:1");
    snprintf(assign_host.view.row[1].name, sizeof assign_host.view.row[1].name, "DUALSENSE WIRELESS");
    assign_host.view.row[1].player = 1;
    snprintf(assign_host.view.row[2].id, sizeof assign_host.view.row[2].id, "pad:p2:1");
    snprintf(assign_host.view.row[2].name, sizeof assign_host.view.row[2].name, "XBOX SERIES X");
    assign_host.view.row[2].player = 2;

    /* Every player and device fits its panel and draws every caption and value at scale 1 on its width. */
    for (int glyph = 5; glyph <= 7; glyph += 2) {
        glyph_width = glyph;
        cfg_host_defaults();
        selected_player = 0;
        stack_is(2, OPT_PAGE_CONTROL, page, 0, 0);
        open_page(page);
        /* P1 KBM, P1 DualSense, P2 Xbox, P3 None */
        check(panel_fits(page_of(owner)) && configure_text_unscaled(),
              "configure P1 KBM fits its panel and never scales text below 1");
        binding_input(dev_row, EVENT_RIGHT);
        check(panel_fits(page_of(owner)) && configure_text_unscaled(),
              "configure P1 gamepad fits its panel and never scales text below 1");
        binding_input(SECTION_ROW, EVENT_RIGHT);
        check(panel_fits(page_of(owner)) && configure_text_unscaled(),
              "configure P2 single gamepad fits its panel and never scales text below 1");
        binding_input(SECTION_ROW, EVENT_RIGHT);
        check(panel_fits(page_of(owner)) && configure_text_unscaled(),
              "configure P3 empty player fits its panel and never scales text below 1");
        close_page(page);
    }
    glyph_width = 5;

    /* Top selector displays PLAYER 1..PLAYER 4 with arrows always visible and pulses the selected player. */
    cfg_host_defaults();
    selected_player = 0;
    pulse_player = 0;
    stack_is(2, OPT_PAGE_CONTROL, page, 0, 0);
    open_page(page);
    OptRoot *root = NativeOptions_PageData(owner);
    OptText *label = (OptText *)on_page(SECTION_LABEL);
    check(root && root->focus == on_page(SECTION_ROW) && !strcmp((const char *)label->text, "PLAYER 1") &&
              pulse_player == 1 && selector_visible_arrows(SECTION_ROW) == 2 &&
              NativeOptions_PointerValueRow(page, SECTION_ROW) &&
              NativeOptions_PointerValueRow(page, dev_row) &&
              !NativeOptions_PointerValueRow(page, test_row),
          "configure opens on PLAYER 1 with top selector arrows visible and Test Vibration not a value row");
    for (int p = 1; p < 4; ++p) {
        binding_input(SECTION_ROW, EVENT_RIGHT);
        check(!strcmp((const char *)label->text, k_players[p]) && selected_player == p && pulse_player == p + 1 &&
                  selector_visible_arrows(SECTION_ROW) == 2,
              "top selector cycles PLAYER 1 through PLAYER 4 with arrows always visible");
    }
    binding_input(SECTION_ROW, EVENT_RIGHT);
    check(!strcmp((const char *)label->text, "PLAYER 1") && selected_player == 0 && pulse_player == 1,
          "top selector wraps back to PLAYER 1");

    /* Player 1 has 2 assigned devices: second selector shows both arrows and starts on KEYBOARD AND MOUSE. */
    check(!strcmp(value_text(CONFIGURE_DEVICE_ROW), "KEYBOARD AND MOUSE") &&
              selector_visible_arrows(dev_row) == 2 &&
              !(row_node(test_row)->node.flags & NODE_VISIBLE) &&
              row_node(dev_row)->links[1] == &row_node(OPT_ROW_ID + CONFIGURE_SLOT_FIRST)->node,
          "P1 with 2 devices shows second selector arrows, selects KEYBOARD AND MOUSE and hides TEST VIBRATION");
    check(!strcmp(row_text(OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 0), "MOUSE SENSITIVITY") &&
              !strcmp(value_text(CONFIGURE_SLOT_FIRST + 0), "8.0") &&
              !strcmp(row_text(OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 6), "WALK MODE") &&
              !strcmp(value_text(CONFIGURE_SLOT_FIRST + 6), "HOLD") &&
              !strcmp(row_text(OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 7), "WEAPON WHEEL") &&
              !strcmp(value_text(CONFIGURE_SLOT_FIRST + 7), "HOLD"),
          "KEYBOARD AND MOUSE exposes distinct mouse and keyboard options");
    binding_input(OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 0, EVENT_RIGHT); /* mouse sensitivity 8.0 -> 8.1 */
    cfg_host_settle();
    binding_input(OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 1, EVENT_RIGHT); /* mouse invert Y OFF -> ON */
    cfg_host_settle();
    binding_input(OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 6, EVENT_RIGHT); /* walk mode HOLD -> TOGGLE */
    cfg_host_settle();
    check(cfg_host.current.mouse.sensitivity == 81 && cfg_host.current.mouse.invert_y == 1 &&
              cfg_host.current.keyboard.walk_mode == 1,
          "keyboard and mouse edits persist to mouse and keyboard settings");

    /* Refused edit leaves the stored value on show. */
    cfg_host.error = "disk full";
    binding_input(OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 0, EVENT_RIGHT);
    cfg_host_settle();
    cfg_host.error = NULL;
    check(cfg_host.current.mouse.sensitivity == 81 && !strcmp(value_text(CONFIGURE_SLOT_FIRST + 0), "8.1"),
          "refused edit restores stored value");

    /* Second selector switches P1 to DUALSENSE WIRELESS: TEST VIBRATION appears first under selectors. */
    binding_input(dev_row, EVENT_RIGHT);
    check(!strcmp(value_text(CONFIGURE_DEVICE_ROW), "DUALSENSE WIRELESS") &&
              selector_visible_arrows(dev_row) == 2 &&
              (row_node(test_row)->node.flags & NODE_VISIBLE) &&
              !strcmp(row_text(test_row), "TEST VIBRATION") &&
              row_node(dev_row)->links[1] == &row_node(test_row)->node &&
              row_node(test_row)->links[1] == &row_node(OPT_ROW_ID + CONFIGURE_SLOT_FIRST)->node,
          "selecting a gamepad places TEST VIBRATION first under the two selectors");
    check(!strcmp(row_text(OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 0), "LOOK SENSITIVITY") &&
              !strcmp(value_text(CONFIGURE_SLOT_FIRST + 0), "16") &&
              !strcmp(row_text(OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 3), "MOVE DEAD ZONE") &&
              !strcmp(value_text(CONFIGURE_SLOT_FIRST + 3), "24%") &&
              !strcmp(row_text(OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 6), "RUMBLE") &&
              !strcmp(value_text(CONFIGURE_SLOT_FIRST + 6), "ON"),
          "gamepad exposes distinct gamepad options");

    /* TEST VIBRATION asks the host to identify the selected pad without closing the page. */
    binding_input(test_row, EVENT_ACCEPT);
    check(assign_host.asks == 1 && assign_host.kind == N64C_ASSIGN_ASK_IDENTIFY &&
              !strcmp(assign_host.id, "pad:p1:1") && switches == 0 && fade.mode != FADE_CLOSING,
          "TEST VIBRATION rumbles and lights P1 selected pad without closing the page");
    assign_host.answer = ASK_APPLIED;
    frame();

    /* Gamepad edits target pad:p1:1 without touching gamepad_default. */
    binding_input(OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 0, EVENT_RIGHT); /* look sensitivity 16 -> 17 */
    cfg_host_settle();
    binding_input(OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 1, EVENT_ACCEPT); /* invert look OFF -> ON */
    cfg_host_settle();
    binding_input(OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 6, EVENT_RIGHT); /* rumble ON -> OFF */
    cfg_host_settle();
    check(cfg_host.current.pad_count == 1 && !strcmp(cfg_host.current.pads[0].id, "pad:p1:1") &&
              cfg_host.current.pads[0].settings.look_sensitivity == 17 &&
              cfg_host.current.pads[0].settings.invert_y == 1 &&
              cfg_host.current.pads[0].settings.vibration == 0 &&
              cfg_host.current.gamepad_default.look_sensitivity == 16,
          "gamepad edits persist on PLAYER 1 assigned pad");

    /* Switch to PLAYER 2 (1 assigned device: XBOX SERIES X): second selector hides its arrows. */
    binding_input(SECTION_ROW, EVENT_RIGHT);
    check(!strcmp((const char *)label->text, "PLAYER 2") &&
              !strcmp(value_text(CONFIGURE_DEVICE_ROW), "XBOX SERIES X") &&
              selector_visible_arrows(SECTION_ROW) == 2 &&
              selector_visible_arrows(dev_row) == 0 &&
              (row_node(test_row)->node.flags & NODE_VISIBLE),
          "P2 with single assigned pad hides second selector arrows while keeping top selector arrows visible");
    binding_input(dev_row, EVENT_RIGHT);
    check(!strcmp(value_text(CONFIGURE_DEVICE_ROW), "XBOX SERIES X"),
          "turning single-device second selector keeps that device");
    binding_input(test_row, EVENT_ACCEPT);
    check(assign_host.asks == 2 && assign_host.kind == N64C_ASSIGN_ASK_IDENTIFY &&
              !strcmp(assign_host.id, "pad:p2:1"),
          "TEST VIBRATION on P2 targets pad:p2:1");
    assign_host.answer = ASK_APPLIED;
    frame();

    /* Switch to PLAYER 3 (0 assigned devices): hides arrows, TEST VIBRATION, and option slots. */
    binding_input(SECTION_ROW, EVENT_RIGHT);
    check(!strcmp((const char *)label->text, "PLAYER 3") &&
              !strcmp(value_text(CONFIGURE_DEVICE_ROW), "NO DEVICE ASSIGNED") &&
              selector_visible_arrows(SECTION_ROW) == 2 &&
              selector_visible_arrows(dev_row) == 0 &&
              !(row_node(test_row)->node.flags & NODE_VISIBLE) &&
              !(row_node(OPT_ROW_ID + CONFIGURE_SLOT_FIRST)->node.flags & NODE_VISIBLE) &&
              row_node(dev_row)->links[1] == &row_node(80)->node,
          "P3 with no assigned device hides second selector arrows, TEST VIBRATION, and option rows");

    /* Closing stops the gamepad pulse. */
    binding_input(80, EVENT_ACCEPT);
    check(fade.mode == FADE_CLOSING && pulse_player == 0, "Go Back stops gamepad pulse and starts closing");
    fade.mode = FADE_CLOSED;
    frame();
    check(returns == 1 && return_to == OPT_PAGE_CONTROL, "Go Back returns to Control Options");
    close_page(page);
    selected_player = saved_player;
    glyph_width = saved_glyph;
}

typedef struct {
    int rows, panel_w, panel_h, row_w, row_h, pitch, top, bottom, caption_w, caption_x, font;
    float scale;
} MenuMetrics;

/* The measurements the Trials and Arcade Mode submenus must share with the Main Menu: panel size, the row box and
 * the pitch between rows, the margins above the first and below the last row, and how the caption sits in its row. */
static MenuMetrics menu_metrics(OptNode *panel)
{
    MenuMetrics m = {0};
    OptNode *rows[OPT_ROWS];
    for (OptNode *node = panel->child; node; node = node->next)
        if (node->kind == KIND_ELEMENT && (node->flags & NODE_LINKED) && (node->flags & NODE_VISIBLE) &&
            m.rows < OPT_ROWS)
            rows[m.rows++] = node;
    check(m.rows >= 2, "a menu panel shows at least two rows");
    if (m.rows < 2) return m;
    OptText *caption = caption_of(rows[0]);
    m.panel_w = panel->w;
    m.panel_h = panel->h;
    m.row_w = rows[0]->w;
    m.row_h = rows[0]->h;
    m.pitch = rows[1]->y - rows[0]->y;
    m.top = rows[0]->y;
    m.bottom = panel->h - (rows[m.rows - 1]->y + rows[m.rows - 1]->h);
    m.caption_w = caption->node.w;
    m.caption_x = caption->node.x;
    m.font = caption->font;
    m.scale = caption->node.scale_x;
    return m;
}

static void print_metrics(const char *name, const MenuMetrics *m)
{
    printf("LAYOUT %-12s rows=%d panel=%dx%d row=%dx%d pitch=%d top=%d bottom=%d caption_w=%d caption_x=%d font=%d scale=%.2f\n",
           name, m->rows, m->panel_w, m->panel_h, m->row_w, m->row_h, m->pitch, m->top, m->bottom, m->caption_w,
           m->caption_x, m->font, m->scale);
}

/* Trials and Arcade Mode take the Main Menu's sizing: its panel width, row box, pitch and caption fit.
 * Only the panel height follows the row count, since those submenus show fewer rows. */
static void standard_menu_tests(void)
{
    connected_ports = 0x3;
    static const struct { s32 page; const char *name; int rows; } submenus[] = {
        {OPT_PAGE_TRIALS, "trials", 3}, {OPT_PAGE_MULTIPLAYER, "arcade", 3},
        {OPT_PAGE_QUICKMATCH_PLAYERS, "quickmatch players", 3},
    };
    OptNode *main_panel, *main_pattern;
    OptElement *main_first;
    OptRoot *main_root = build_main_menu(6, 60, 104, &main_panel, &main_pattern, &main_first);
    const MenuMetrics main_metrics = menu_metrics(main_panel);
    print_metrics("main menu", &main_metrics);
    check(main_metrics.panel_w == MAIN_PANEL_WIDTH && main_metrics.pitch == MAIN_ROW_SLOT + 3 &&
              main_metrics.row_w == main_metrics.panel_w,
          "the main menu metrics are the reference: panel width, row slot plus gap, row as wide as the panel");
    Cache_FreeMemory(main_root);
    gateway_root = NULL;

    const int saved_glyph = glyph_width;
    for (size_t g = 0; g < 2; ++g) {
        glyph_width = g ? 7 : saved_glyph; /* the standard mock glyph, then wide N64 glyph stress */
        for (size_t s = 0; s < sizeof submenus / sizeof *submenus; ++s) {
            open_page(submenus[s].page);
            /* A submenu is a host page: its panel is the scene's, at the Main Menu's width, its rows one theme row apart. */
            const OptLive *live = host_live_of(submenus[s].page);
            check(live != NULL && live->hs.root.child_count == submenus[s].rows, "the submenu shows its rows and Go Back");
            check(live && live->hs.root.min_w == main_metrics.panel_w, "the submenu panel is as wide as the main menu panel");
            check(live && live->hs.root.kind == MWUI_PANEL && live->hs.root.skin == MWUI_SKIN_PANEL,
                  "the submenu panel wears the one metallic frame");
            int rows_alike = live != NULL;
            for (int r = 0; live && r < live->hs.root.child_count; ++r)
                rows_alike &= live->hs.rows[r].kind == MWUI_BUTTON && live->hs.rows[r].min_w == 0.0f && live->hs.rows[r].min_h == 0.0f;
            check(rows_alike, "the submenu rows are all buttons of the theme's one row height");
            close_page(submenus[s].page);
        }
    }
    glyph_width = saved_glyph;
}

/* Horizontal centering proof for Main Menu and every Options page: panel centered in root,
 * headers and Go Back centered in panel, label/value blocks symmetrically centered per section,
 * zero residual offset_x, and no text scaled below 1.0 even under wider N64 glyph metrics. */
static void horizontal_centering_tests(void)
{
    static const s32 pages[] = {
        OPT_PAGE_GAME,
        OPT_PAGE_CONTROL_ASSIGN, OPT_PAGE_CONTROL_SETTINGS,
    };
    const int saved_glyph = glyph_width;
    const int test_glyphs[] = {saved_glyph, 7}; /* standard mock width and wide N64 glyph stress */
    MwuiOptions now;
    options_all_off(&now);
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    settings_video_caps(VIDEO_ADVANCED | VIDEO_FRAME_RATE | MWUI_VIDEO_VSYNC | VIDEO_ASPECT_RATIO);

    for (size_t g = 0; g < sizeof test_glyphs / sizeof *test_glyphs; ++g) {
        glyph_width = test_glyphs[g];
        int all_ok = 1;
        for (size_t p = 0; p < sizeof pages / sizeof *pages; ++p) {
            const OptPage *page = page_of(pages[p]);
            open_page(pages[p]);
            OptRoot *root = NativeOptions_PageData(pages[p]);
            OptNode *panel = on_page(page->look->panel);
            if (!panel || panel->offset_x != 0 || panel->x != (root->node.w - panel->w) / 2) {
                printf("FAIL page %s (glyph %d): panel x=%d w=%d root_w=%d offset_x=%d\n",
                       page->name, glyph_width, panel ? panel->x : -1, panel ? panel->w : -1,
                       root->node.w, panel ? panel->offset_x : -1);
                all_ok = 0;
            }
            /* Check Go Back centering. */
            OptNode *back = on_page(page->look->back);
            OptText *back_cap = back ? caption_of(back) : NULL;
            if (!back || back->offset_x != 0 || back->x != (panel->w - back->w) / 2 ||
                !back_cap || back_cap->node.offset_x != 0 || back_cap->node.x != 0 ||
                back_cap->node.w != back->w || back_cap->node.scale_x < 1.0f ||
                (back_cap->align & ALIGN_MASK) != ALIGN_CENTRE) {
                printf("FAIL page %s (glyph %d): Go Back not centered\n", page->name, glyph_width);
                all_ok = 0;
            }
            /* Check section header centering if sectioned. */
            const SectionSpec *spec = page_sections(page);
            if (spec) {
                OptNode *sel = on_page(SECTION_ROW);
                OptText *sel_cap = (OptText *)(void *)on_page(SECTION_LABEL);
                if (!sel || sel->offset_x != 0 || sel->x != (panel->w - sel->w) / 2 ||
                    !sel_cap || sel_cap->node.offset_x != 0 || sel_cap->node.scale_x < 1.0f ||
                    (sel_cap->align & ALIGN_MASK) != ALIGN_CENTRE) {
                    printf("FAIL page %s (glyph %d): section header not centered\n", page->name, glyph_width);
                    all_ok = 0;
                }
            }
            /* Check every section's rows for aligned colon axis, cleared offset_x, and scale_x >= 1.0f. */
            const int sec_count = spec ? spec->count : 1;
            for (int s = 0; s < sec_count; ++s) {
                int axis = -1, vx = -1;
                for (int i = 0; i < page->row_count - 1; ++i) {
                    const OptRow *row = &page->rows[i];
                    if (spec && row->section != s) continue;
                    OptNode *node = on_page(OPT_ROW_ID + i);
                    OptText *cap = node ? caption_of(node) : NULL;
                    if (!node || !cap || node->offset_x != 0 || cap->node.offset_x != 0 ||
                        cap->node.scale_x < 1.0f) {
                        printf("FAIL page %s sec %d row %d (glyph %d): offset or scale\n",
                               page->name, s, i, glyph_width);
                        all_ok = 0;
                        continue;
                    }
                    if (!row_has_value(row) || (row->kind == ROW_ASSIGN && !row->caption[0])) continue;
                    if ((cap->align & ALIGN_MASK) != 0 || cap->node.x != OPT_MARGIN) {
                        printf("FAIL page %s sec %d row %d (glyph %d): label not left-justified (x=%d align=%d)\n",
                               page->name, s, i, glyph_width, cap->node.x, cap->align);
                        all_ok = 0;
                    }
                    OptNode *val = on_page(OPT_VALUE_ID + i);
                    if (!val || val->offset_x != 0) {
                        all_ok = 0;
                        continue;
                    }
                    if (val->kind == KIND_TEXT &&
                        (val->scale_x < 1.0f || (((const OptText *)(const void *)val)->align & ALIGN_MASK) != ALIGN_RIGHT ||
                         val->x + val->w != panel->w - OPT_MARGIN)) {
                        printf("FAIL page %s sec %d row %d (glyph %d): value not right-justified (x=%d w=%d panel_w=%d)\n",
                               page->name, s, i, glyph_width, val->x, val->w, panel->w);
                        all_ok = 0;
                    }
                    if (row->kind == ROW_SLIDER && val->x - 2 != panel->w - OPT_MARGIN - OPT_SLIDER_WIDTH) {
                        printf("FAIL page %s sec %d row %d (glyph %d): slider not flush right\n",
                               page->name, s, i, glyph_width);
                        all_ok = 0;
                    }
                    (void)axis;
                    (void)vx;
                }
            }
            close_page(pages[p]);
        }
        check(all_ok, g == 0 ? "all Options pages align headers, label value rows, and Go Back around panel center"
                             : "wide N64 glyphs keep every Options page centered with text scale at least 1");
    }
    glyph_width = saved_glyph;
}

static void click_accept_wrap_tests(void)
{
    /* Clicking any value row increments like A or Right and wraps at the upper limit. */
    check(NativeOptions_PointerClick(OPT_PAGE_VIDEO, OPT_ROW_ID + 0, 0.10f) == POINTER_STEP_RIGHT &&
              NativeOptions_PointerClick(OPT_PAGE_VIDEO, OPT_ROW_ID + 0, 0.50f) == POINTER_STEP_RIGHT &&
              NativeOptions_PointerClick(OPT_PAGE_VIDEO, OPT_ROW_ID + 0, 0.90f) == POINTER_STEP_RIGHT,
          "clicking left, middle, or right of a value row increments");
    check(NativeOptions_PointerClick(OPT_PAGE_VIDEO, SECTION_ROW, 0.25f) == POINTER_STEP_LEFT &&
              NativeOptions_PointerClick(OPT_PAGE_VIDEO, SECTION_ROW, 0.50f) == POINTER_STEP_RIGHT &&
              NativeOptions_PointerClick(OPT_PAGE_VIDEO, SECTION_ROW, 0.85f) == POINTER_STEP_RIGHT,
          "section header left arrow steps left while middle and right step right");

    /* Video Options: SECTION_ROW accept wrap, ROW_LIST accept wrap, ROW_SLIDER brightness wrap 100 -> 0. */
    {
        MwuiOptions now;
        options_all_off(&now);
        now.display.fullscreen = WIN_FULLSCREEN;
        now.brightness = BRIGHTNESS_MAX;
        menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
        settings_video_caps(VIDEO_ADVANCED | VIDEO_FRAME_RATE | MWUI_VIDEO_VSYNC | VIDEO_ASPECT_RATIO);
        open_page(OPT_PAGE_VIDEO);

        /* SECTION_ROW accept cycles DISPLAY -> GRAPHICS -> INTERFACE -> DISPLAY. */
        focused = SECTION_ROW;
        send(OPT_PAGE_VIDEO, NativeOptions_PageData(OPT_PAGE_VIDEO), EVENT_ACCEPT);
        check(s_live[page_of(OPT_PAGE_VIDEO) - k_pages].sections.current == 1, "A on section header advances to GRAPHICS");
        send(OPT_PAGE_VIDEO, NativeOptions_PageData(OPT_PAGE_VIDEO), EVENT_ACCEPT);
        check(s_live[page_of(OPT_PAGE_VIDEO) - k_pages].sections.current == 2, "A on section header advances to INTERFACE");
        send(OPT_PAGE_VIDEO, NativeOptions_PageData(OPT_PAGE_VIDEO), EVENT_ACCEPT);
        check(s_live[page_of(OPT_PAGE_VIDEO) - k_pages].sections.current == 0, "A on section header wraps to DISPLAY");

        /* DISPLAY MODE at FULLSCREEN (2) wraps to WINDOWED (0) on A. */
        focused = OPT_ROW_ID + 0;
        send(OPT_PAGE_VIDEO, NativeOptions_PageData(OPT_PAGE_VIDEO), EVENT_ACCEPT);
        check(list_at(0)->selected == 0, "A on ROW_LIST at upper limit wraps to first value");
        (void)menu_take(&now);
        frame();

        /* BRIGHTNESS slider at BRIGHTNESS_MAX (100) wraps to 0 on A, then increments to 1. It is on the Graphics tab. */
        focused = SECTION_ROW;
        send(OPT_PAGE_VIDEO, NativeOptions_PageData(OPT_PAGE_VIDEO), EVENT_ACCEPT);
        focused = OPT_ROW_ID + OPT_VIDEO_GRAPHICS_FIRST;
        host_focus(focused);
        send(OPT_PAGE_VIDEO, NativeOptions_PageData(OPT_PAGE_VIDEO), EVENT_ACCEPT);
        frame();
        check((menu_take(&now) & DO_BRIGHTNESS) != 0 && now.brightness == 0,
              "A on ROW_SLIDER at max wraps to 0");
        frame();
        send(OPT_PAGE_VIDEO, NativeOptions_PageData(OPT_PAGE_VIDEO), EVENT_ACCEPT);
        frame();
        check((menu_take(&now) & DO_BRIGHTNESS) != 0 && now.brightness == 1,
              "A on ROW_SLIDER at 0 increments to 1");
        close_page(OPT_PAGE_VIDEO);
    }

    /* Select Players: A on the player selector, INPUT and PLUGGED IN steps right and wraps. */
    {
        memset(&assign_host, 0, sizeof assign_host);
        assign_host.view.count = 2;
        snprintf(assign_host.view.row[0].id, sizeof assign_host.view.row[0].id, "kbm");
        snprintf(assign_host.view.row[0].name, sizeof assign_host.view.row[0].name, "Keyboard and Mouse");
        assign_host.view.row[0].player = 1;
        assign_host.view.row[0].choices = (1 << 0) | (1 << 1);
        snprintf(assign_host.view.row[1].id, sizeof assign_host.view.row[1].id, "pad:0");
        snprintf(assign_host.view.row[1].name, sizeof assign_host.view.row[1].name, "Controller 1");
        assign_host.view.row[1].player = 2;
        assign_host.view.row[1].choices = (1 << 0) | (1 << 1);
        s_assign.player = 1;
        open_page(OPT_PAGE_CONTROL_ASSIGN);

        binding_input(OPT_ROW_ID + ASSIGN_SELECT_ROW, EVENT_ACCEPT);
        check(s_assign.player == 2, "A on the player selector advances to PLAYER 2");
        binding_input(OPT_ROW_ID + ASSIGN_SELECT_ROW, EVENT_ACCEPT);
        check(s_assign.player == 3, "A on the player selector advances to PLAYER 3 after plugged in PLAYER 2");
        binding_input(OPT_ROW_ID + ASSIGN_SELECT_ROW, EVENT_ACCEPT);
        check(s_assign.player == 1, "A on the player selector wraps past PLAYER 4 to PLAYER 1");

        binding_input(OPT_ROW_ID + ASSIGN_INPUT_ROW, EVENT_ACCEPT);
        check(assign_host.asks == 1 && assign_host.kind == N64C_ASSIGN_ASK_GIVE && assign_host.player == 1 &&
                  !strcmp(assign_host.id, "pad:0"),
              "A on INPUT gives PLAYER 1 the next input");
        assign_host.answer = ASK_APPLIED;
        frame();

        binding_input(OPT_ROW_ID + ASSIGN_PLUG_ROW, EVENT_ACCEPT);
        check(assign_host.asks == 1, "A on PLAYER 1's PLUGGED IN asks nothing");
        binding_input(OPT_ROW_ID + ASSIGN_SELECT_ROW, EVENT_ACCEPT);
        binding_input(OPT_ROW_ID + ASSIGN_PLUG_ROW, EVENT_ACCEPT);
        check(assign_host.asks == 2 && assign_host.kind == ASSIGN_ASK_PLAYER_OFF && assign_host.player == 2,
              "A on PLAYER 2's PLUGGED IN toggles it off");
        assign_host.answer = ASK_APPLIED;
        close_page(OPT_PAGE_CONTROL_ASSIGN);
        s_assign.player = 1;
    }

    /* Configure Input Devices: bounded numeric/percent rows wrap from max back to min on Right and A. */
    {
        const int saved_player = selected_player;
        selected_player = 0;
        cfg_host_defaults();
        cfg_host.current.mouse.sensitivity = 320;
        cfg_host.current.mouse.accel_strength = 100;
        cfg_host.current.gamepad_default.look_sensitivity = 32;
        cfg_host.current.gamepad_default.move_dead_zone = 50;
        memset(&assign_host, 0, sizeof assign_host);
        assign_host.view.count = 2;
        snprintf(assign_host.view.row[0].id, sizeof assign_host.view.row[0].id, "kbm");
        snprintf(assign_host.view.row[0].name, sizeof assign_host.view.row[0].name, "Keyboard and Mouse");
        assign_host.view.row[0].player = 1;
        assign_host.view.row[0].choices = 1;
        snprintf(assign_host.view.row[1].id, sizeof assign_host.view.row[1].id, "pad:p1:1");
        snprintf(assign_host.view.row[1].name, sizeof assign_host.view.row[1].name, "DualSense");
        assign_host.view.row[1].player = 1;
        assign_host.view.row[1].choices = 1;
        open_page(OPT_PAGE_CONTROL_SETTINGS);

        /* MOUSE SENSITIVITY 32.0 -> 0.1 on A. */
        binding_input(OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 0, EVENT_ACCEPT);
        cfg_host_settle();
        check(cfg_host.current.mouse.sensitivity == 1 && !strcmp(value_text(CONFIGURE_SLOT_FIRST + 0), "0.1"),
              "configure mouse tenths row wraps from max 32.0 to min 0.1 on A");

        /* Left at min still clamps to min. */
        binding_input(OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 0, EVENT_LEFT);
        cfg_host_settle();
        check(cfg_host.current.mouse.sensitivity == 1,
              "configure integer row stays at min on Left");

        /* ACCEL STRENGTH 100% -> 0% on middle click. */
        binding_pointer(NativeOptions_PointerClick(OPT_PAGE_CONTROL_SETTINGS, OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 4, 0.50f),
                        OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 4);
        cfg_host_settle();
        check(cfg_host.current.mouse.accel_strength == 0,
              "configure 0 to 100 percent bar row wraps from max 100 to min 0 on middle click");

        /* Device selector cycles on A and pointer left/right. */
        check(NativeOptions_PointerClick(OPT_PAGE_CONTROL_SETTINGS, OPT_ROW_ID + CONFIGURE_DEVICE_ROW, 0.20f) ==
                  POINTER_STEP_LEFT &&
              NativeOptions_PointerClick(OPT_PAGE_CONTROL_SETTINGS, OPT_ROW_ID + CONFIGURE_DEVICE_ROW, 0.80f) ==
                  POINTER_STEP_RIGHT,
              "configure device selector left arrow steps left and right arrow steps right");
        binding_input(OPT_ROW_ID + CONFIGURE_DEVICE_ROW, EVENT_ACCEPT);
        check(!strcmp(value_text(CONFIGURE_DEVICE_ROW), "DUALSENSE"), "A on configure device selector advances to pad");

        /* MOVE DEAD ZONE 50% -> 0% on Right. */
        binding_input(OPT_ROW_ID + CONFIGURE_SLOT_FIRST + 3, EVENT_RIGHT);
        cfg_host_settle();
        check(cfg_host.current.pads[0].settings.move_dead_zone == 0,
              "configure gamepad percent row wraps from max 50 to min 0 on Right");

        close_page(OPT_PAGE_CONTROL_SETTINGS);
        selected_player = saved_player;
    }

    /* Game Bindings: A on INPUT and CATEGORY cycles and wraps. */
    {
        const int saved_player = selected_player;
        selected_player = 0;
        memset(&assign_host, 0, sizeof assign_host);
        assign_host.view.count = 1;
        snprintf(assign_host.view.row[0].id, sizeof assign_host.view.row[0].id, "kbm");
        snprintf(assign_host.view.row[0].name, sizeof assign_host.view.row[0].name, "Keyboard and Mouse");
        assign_host.view.row[0].player = 1;
        assign_host.view.row[0].choices = 1;
        open_page(OPT_PAGE_BINDINGS);

        const int cat_row = OPT_ROW_ID + BIND_CATEGORY;
        const int start_cat = s_bindings.category;
        binding_input(cat_row, EVENT_ACCEPT);
        check(s_bindings.category != start_cat, "A on bindings CATEGORY advances");
        close_page(OPT_PAGE_BINDINGS);
        selected_player = saved_player;
    }
}

static void dec8_options_polish_tests(void)
{
    /* 1. Assign Input Devices top selector sits at top with two visible arrow images when multiple inputs exist. */
    memset(&assign_host, 0, sizeof assign_host);
    assign_host.view.count = 2;
    assign_input(0, "kbm", "KEYBOARD AND MOUSE", 1, 0x3);
    assign_input(1, "pad:p1:1", "DUALSENSE WIRELESS", 2, 0x3);
    s_assign.player = 1;
    open_page(OPT_PAGE_CONTROL_ASSIGN);
    OptNode *assign_sel = on_page(OPT_ROW_ID + ASSIGN_SELECT_ROW);
    OptNode *assign_inner = assign_sel && assign_sel->child && assign_sel->child->kind == KIND_ELEMENT ? assign_sel->child : assign_sel;
    int assign_arrows = 0;
    for (OptNode *c = assign_inner ? assign_inner->child : NULL; c; c = c->next)
        if (c->kind == KIND_IMAGE && (c->flags & NODE_VISIBLE)) ++assign_arrows;
    check(assign_sel && assign_sel->y == OPT_PANEL_PADDING && assign_arrows == 2,
          "Assign Input Devices top selector sits at top with both arrows visible");
    close_page(OPT_PAGE_CONTROL_ASSIGN);

    /* 2. Configure Input Devices renders 0 to 100 percent options as bar fill sliders with smaller menu font,
     *    while keeping non-0-100 options as right-justified text. */
    memset(&assign_host, 0, sizeof assign_host);
    assign_host.view.count = 2;
    snprintf(assign_host.view.row[0].id, sizeof assign_host.view.row[0].id, "kbm");
    snprintf(assign_host.view.row[0].name, sizeof assign_host.view.row[0].name, "KEYBOARD AND MOUSE");
    assign_host.view.row[0].player = 1;
    snprintf(assign_host.view.row[1].id, sizeof assign_host.view.row[1].id, "pad:p1:1");
    snprintf(assign_host.view.row[1].name, sizeof assign_host.view.row[1].name, "DUALSENSE WIRELESS");
    assign_host.view.row[1].player = 1;
    selected_player = 0;
    cfg_host_defaults();
    open_page(OPT_PAGE_CONTROL_SETTINGS);
    /* Tall 12-row KBM page tightens vertical spacing so PLAYER 1 and GO BACK keep clear rock margin. */
    OptNode *cfg_panel = on_page(k_main_look.panel);
    OptNode *cfg_player = on_page(SECTION_ROW);
    OptNode *cfg_back = on_page(k_main_look.back);
    check(cfg_panel && cfg_player && cfg_back &&
              cfg_panel->y >= OPT_PANEL_VERTICAL_MARGIN &&
              cfg_panel->y + cfg_panel->h <= 222 - OPT_PANEL_VERTICAL_MARGIN &&
              cfg_player->y >= 6 &&
              cfg_back->y + cfg_back->h <= cfg_panel->h - 6,
          "Configure Input Devices 12-row KBM panel keeps clear top and bottom rock margin inside 222px screen");
    /* Start on KEYBOARD AND MOUSE: slots 4 (ACCEL STRENGTH) and 5 (SMOOTHING) are 0..100% bar sliders. */
    OptNode *accel_bar = on_page(OPT_SLIDER_BAR_ID + CONFIGURE_SLOT_FIRST + 4);
    OptNode *smooth_bar = on_page(OPT_SLIDER_BAR_ID + CONFIGURE_SLOT_FIRST + 5);
    OptNode *sens_bar = on_page(OPT_SLIDER_BAR_ID + CONFIGURE_SLOT_FIRST + 0);
    check(accel_bar && (accel_bar->flags & NODE_VISIBLE) &&
              smooth_bar && (smooth_bar->flags & NODE_VISIBLE) &&
              sens_bar && !(sens_bar->flags & NODE_VISIBLE),
          "KBM Accel Strength and Smoothing (0 to 100%) render as bar sliders while Mouse Sensitivity stays text");
    /* Advance second selector to DUALSENSE WIRELESS: slot 3 (MOVE DEAD ZONE) is 0..50% text, slot 7 (RUMBLE POWER) is 0..100% bar. */
    binding_input(OPT_ROW_ID + CONFIGURE_DEVICE_ROW, EVENT_RIGHT);
    OptNode *deadzone_bar = on_page(OPT_SLIDER_BAR_ID + CONFIGURE_SLOT_FIRST + 3);
    OptNode *deadzone_val = on_page(OPT_VALUE_ID + CONFIGURE_SLOT_FIRST + 3);
    check(deadzone_bar && !(deadzone_bar->flags & NODE_VISIBLE) && deadzone_val && (deadzone_val->flags & NODE_VISIBLE),
          "0 to 50 percent Move Dead Zone stays plain right-justified text");
    const int rumble_row = CONFIGURE_SLOT_FIRST + 7;
    OptNode *rumble_frame = on_page(OPT_SLIDER_FRAME_ID + rumble_row);
    OptNode *rumble_bar = on_page(OPT_SLIDER_BAR_ID + rumble_row);
    OptText *rumble_pct = (OptText *)(void *)on_page(OPT_SLIDER_TEXT_ID + rumble_row);
    OptNode *rumble_val = on_page(OPT_VALUE_ID + rumble_row);
    check(OPT_SLIDER_FONT == 1 && rumble_frame && (rumble_frame->flags & NODE_VISIBLE) &&
              rumble_bar && (rumble_bar->flags & NODE_VISIBLE) &&
              rumble_pct && (rumble_pct->node.flags & NODE_VISIBLE) &&
              (rumble_pct->node.flags & NODE_SLIDER_TEXT) &&
              rumble_pct->font == 1 && rumble_pct->focus_font == 1 && rumble_pct->off_font == 1 &&
              rumble_pct->node.scale_x == 1.0f && rumble_pct->node.scale_y == 1.0f &&
              rumble_pct->align == (ALIGN_CENTRE | 4) &&
              rumble_pct->node.x == rumble_frame->x && rumble_pct->node.y == rumble_frame->y &&
              rumble_pct->node.w == rumble_frame->w && rumble_pct->node.h == rumble_frame->h &&
              rumble_val && !(rumble_val->flags & NODE_VISIBLE),
          "Gamepad Rumble Power (0 to 100%) renders as bar fill slider with centered smaller menu font");
    close_page(OPT_PAGE_CONTROL_SETTINGS);

    /* 3. Brightness slider on Video Options defaults to 50% and carries centered smaller menu font percent text. */
    {
        MwuiOptions bright_now;
        options_default(&bright_now);
        menu_configure(&bright_now, 0, &(PresentationCaps){1, 1, 60, 0});
    }
    open_page(OPT_PAGE_VIDEO);
    check(!strcmp(percent_text(OPT_SLIDER_TEXT_ID + OPT_VIDEO_GRAPHICS_FIRST), "50%"),
          "Video Brightness slider shows 50% on its track in the scene");
    close_page(OPT_PAGE_VIDEO);

    /* 4. Cheats menu (screen 28) hosts ENABLE ALL CHEATS and ENABLE ALL UNLOCKS with live lock refresh. */
    {
        MwuiOptions now;
        options_all_off(&now);
        now.enhanced_menus = 1;
        menu_configure(&now, 0, &(PresentationCaps){0});
        OptRoot *cheats_root = Cache_AllocateMemory(16384);
        page_at = (u8 *)cheats_root;
        add(NULL, KIND_ROOT, GAME_PAGE_CHEATS, sizeof(OptRoot), 0, 0, 284, 222);
        OptNode *cpanel = add(&cheats_root->node, KIND_GROUP, 936, sizeof(OptNode), 44, 51, 195, 120);
        OptNode *cgrad = add(cpanel, KIND_GRADIENT, 937, sizeof(OptGradient), 0, 0, 195, 120);
        OptNode *cpat = add(cpanel, KIND_GROUP, 938, sizeof(OptNode), 0, 0, 195, 120);
        for (int py = 0; py < 120; py += 8) add(cpat, KIND_IMAGE, -1, sizeof(OptImage), 0, py, 195, 8);
        OptNode *cgroup = add(cpanel, KIND_GROUP, 939, sizeof(OptNode), 0, 12, 195, 108);
        OptText *chead = (OptText *)(void *)add(cgroup, KIND_TEXT, -1, sizeof(OptText), 0, 0, 195, 12);
        chead->text = (const u8 *)"CHEATS";
        OptElement *c_weap = add_row(cgroup, 945, 0, 28, 946, 0);
        /* Reproduce archive non-negative caption id (947) and right-alignment on ALL WEAPONS (945). */
        OptText *c_weap_cap = caption_of(&c_weap->node);
        c_weap_cap->node.id = 947;
        c_weap_cap->node.x = 40;
        c_weap_cap->align = ALIGN_RIGHT;
        add_row(cgroup, 948, 0, 14, 949, 0);
        add_row(cgroup, 941, 0, 42, 942, 0);
        add_row(cgroup, 943, 0, 56, 944, 0);
        add_row(cgroup, 950, 0, 70, 0, 0);
        add_row(cgroup, 940, 0, 84, 0, 0);
        gateway_root = cheats_root;
        owner = GAME_PAGE_CHEATS;
        list_count = 0;
        cheats_lock_refreshes = 0;
        NativeOptions_AttachCheatsRows(cheats_root);
        OptNode *all_cheats = find(cpanel->child, CHEATS_ALL_CHEATS_ROW);
        OptNode *all_unlocks = find(cpanel->child, CHEATS_ALL_UNLOCKS_ROW);
        OptNode *c_back = find(cpanel->child, 940);
        int stripe_bottom = 0;
        for (OptNode *st = cpat->child; st; st = st->next)
            if (st->kind == KIND_IMAGE && (st->flags & NODE_VISIBLE) && st->y + st->h > stripe_bottom)
                stripe_bottom = st->y + st->h;
        check(cpanel->h > 120 && cpanel->y == (222 - cpanel->h) / 2 &&
                  cgrad->h == cpanel->h && cpat->h == cpanel->h && stripe_bottom >= cpanel->h &&
                  cgroup->y == 0 && cgroup->h == cpanel->h &&
                  chead->node.y >= 10 && c_back && c_back->y + c_back->h <= cpanel->h - 10,
              "Cheats menu expands panel height, gradient, and background tiles cleanly around CHEATS heading and GO BACK");
        const int all_six[6] = {948, 945, 941, 943, CHEATS_ALL_CHEATS_ROW, CHEATS_ALL_UNLOCKS_ROW};
        const int all_six_vals[6] = {949, 946, 942, 944, CHEATS_ALL_CHEATS_VAL, CHEATS_ALL_UNLOCKS_VAL};
        int aligned_left = 1;
        int ref_x = -1;
        for (int k = 0; k < 6; ++k) {
            OptNode *r = find(cpanel->child, all_six[k]);
            OptNode *in = opt_unwrap_element(r);
            OptText *cap = NULL;
            OptText *val = NULL;
            opt_split_cheats_texts(r, all_six_vals[k], &cap, &val);
            if (!r || !cap || !val || r->x != 0 || r->offset_x != 0 || in->x != 0 || in->offset_x != 0 ||
                cap->node.offset_x != 0 || (cap->align & ALIGN_MASK) != 0) {
                aligned_left = 0;
                break;
            }
            if (ref_x < 0) ref_x = cap->node.x;
            else if (cap->node.x != ref_x) aligned_left = 0;
        }
        check(aligned_left && ref_x == OPT_PANEL_PADDING,
              "ALL WEAPONS aligns flush left with all five other Cheats toggle labels");
        check(all_cheats && all_unlocks && all_cheats->parent == cgroup && all_unlocks->parent == cgroup &&
                  list_count == 2 && lists[0].selected == 0 && lists[1].selected == 0,
              "Cheats menu attaches ENABLE ALL CHEATS and ENABLE ALL UNLOCKS rows inside container");
        player_moves(&lists[0], 1);
        NativeOptions_UpdateCheatsRows(&fade);
        check((menu_take(&now) & DO_ENABLE_ALL_CHEATS) != 0 && now.enable_all_cheats == 1 &&
                  cheats_lock_refreshes == 1,
              "toggling ENABLE ALL CHEATS in Cheats menu commits and refreshes cheat locks live");
        NativeOptions_UpdateCheatsRows(&fade);
        player_moves(&lists[1], 1);
        NativeOptions_UpdateCheatsRows(&fade);
        check((menu_take(&now) & DO_ENABLE_ALL_UNLOCKS) != 0 && now.enable_all_unlocks == 1,
              "toggling ENABLE ALL UNLOCKS in Cheats menu commits cleanly");
        NativeOptions_DetachCheatsRows();
        gateway_root = NULL;
        Cache_FreeMemory(cheats_root);
    }

    /* 5. Pause Menu hides, unlinks, and compacts away Skip Map when inapplicable. */
    {
        OptRoot *pause_root = Cache_AllocateMemory(8192);
        page_at = (u8 *)pause_root;
        add(NULL, KIND_ROOT, 1, sizeof(OptRoot), 0, 0, 284, 222);
        OptNode *ppanel = add(&pause_root->node, KIND_GROUP, 50, sizeof(OptNode), 60, 50, 160, 100);
        OptElement *r_resume = add_row(ppanel, 64, 0, 10, 0, 0);
        OptElement *r_opts = add_row(ppanel, 60, 0, 26, 0, 0);
        OptElement *r_skip = add_row(ppanel, 62, 0, 42, 0, 0);
        OptElement *r_quit = add_row(ppanel, 65, 0, 58, 0, 0);
        r_resume->node.flags |= NODE_VISIBLE | NODE_LINKED;
        r_opts->node.flags |= NODE_VISIBLE | NODE_LINKED;
        r_skip->node.flags |= NODE_VISIBLE | NODE_LINKED;
        r_quit->node.flags |= NODE_VISIBLE | NODE_LINKED;
        pause_root->focus = &r_skip->node;
        NativeOptions_RemovePauseSkipMap(pause_root);
        check(!(r_skip->node.flags & NODE_VISIBLE) && !(r_skip->node.flags & NODE_LINKED) &&
                  r_opts->links[1] == &r_quit->node && r_quit->links[0] == &r_opts->node &&
                  pause_root->focus == &r_resume->node,
              "inapplicable Pause Menu Skip Map is hidden, unlinked, and compacted cleanly");
        Cache_FreeMemory(pause_root);
    }

    /* 6. The Quickmatch results screen keeps Next Match and Quit, centered with even spacing. */
    {
        OptRoot *results_root = Cache_AllocateMemory(8192);
        page_at = (u8 *)results_root;
        add(NULL, KIND_ROOT, 17, sizeof(OptRoot), 0, 0, 284, 222);
        OptElement *r_continue = add_row(&results_root->node, 563, 0, 100, 0, 0);
        OptElement *r_save = add_row(&results_root->node, 564, 0, 70, 0, 0);
        OptElement *r_quit = add_row(&results_root->node, 568, 0, 130, 0, 0);
        OptElement *rows3[3] = {r_continue, r_save, r_quit};
        for (int i = 0; i < 3; ++i) {
            rows3[i]->node.flags |= NODE_VISIBLE | NODE_LINKED;
            rows3[i]->node.w = 100;
            rows3[i]->node.h = 14;
            rows3[i]->node.x = 5;
        }
        r_save->node.y = 70;
        r_continue->node.y = 100;
        r_quit->node.y = 130;
        results_root->focus = &r_save->node;
        NativeOptions_LayoutQuickmatchResults(results_root, 563, 564, 568);
        const int pair_left = (284 - (100 + OPT_ROW_GAP + 100)) / 2;
        check(!(r_save->node.flags & (NODE_VISIBLE | NODE_LINKED)) && (r_save->node.flags & NODE_DISABLED) &&
                  results_root->focus == &r_continue->node,
              "the Quickmatch results screen drops the Save row and focuses Next Match");
        {
            OptText *next_caption = row_caption(&r_continue->node);
            check(r_continue->node.x == pair_left && next_caption &&
                      next_caption->text && !strcmp((const char *)next_caption->text, "NEXT GAME (15)") &&
                      next_caption->align == ALIGN_CENTRE,
                  "Next Match is the left of the centered pair and reads NEXT GAME (15)");
            NativeOptions_SetQuickmatchResultsLabel("NEXT GAME (7)");
            check(!strcmp((const char *)next_caption->text, "NEXT GAME (7)") && next_caption->string_id == -1 &&
                      next_caption->node.w == r_continue->node.w,
                  "the countdown rewrites the Next row's label inside its row");
            NativeOptions_ReleaseQuickmatchResults();
            NativeOptions_SetQuickmatchResultsLabel("NEXT GAME (6)");
            check(!strcmp((const char *)next_caption->text, "NEXT GAME (7)"),
                  "a released results screen takes no more countdown labels");
        }
        {
            OptText *quit_caption = row_caption(&r_quit->node);
            check(quit_caption && quit_caption->align == ALIGN_CENTRE && quit_caption->node.x == 0 &&
                      quit_caption->node.w == r_quit->node.w,
                  "the Quit caption is centered across its row like Next Match");
        }
        check(r_quit->node.x == pair_left + 100 + OPT_ROW_GAP && r_quit->node.y == r_continue->node.y &&
                  r_continue->node.y == 70 + (144 - 70 - 14) / 2,
              "Quit sits right of Next Match on one row centered in the band the three rows held");
        check(r_continue->links[1] == &r_quit->node && r_quit->links[0] == &r_continue->node &&
                  r_continue->links[2] == &r_quit->node && r_continue->links[3] == &r_quit->node &&
                  r_quit->links[2] == &r_continue->node && r_quit->links[3] == &r_continue->node,
              "the two rows link to each other up, down, left and right");
        check(abs(r_continue->node.x + 100 + OPT_ROW_GAP + 100 + r_continue->node.x - 284) <= 1,
              "the pair is centered across the parent");
        Cache_FreeMemory(results_root);
    }

    /* 6b. The pair plan covers every branch: refusals, fits, a pair too wide, a band too short. */
    {
        OptResultsPair p;
        check(!options_results_row_plan(284, 0, 100, 50, 10, 50, 10, NULL) &&
                  !options_results_row_plan(0, 0, 100, 50, 10, 50, 10, &p) &&
                  !options_results_row_plan(284, 0, 100, 0, 10, 50, 10, &p) &&
                  !options_results_row_plan(284, 0, 100, 50, 0, 50, 10, &p) &&
                  !options_results_row_plan(284, 0, 100, 50, 10, 0, 10, &p) &&
                  !options_results_row_plan(284, 0, 100, 50, 10, 50, 0, &p),
              "the results pair plan refuses a missing output, parent or row size");
        check(!options_results_row_plan(OPT_RESULTS_MARGIN * 2 + OPT_ROW_GAP + 1, 0, 100, 50, 10, 50, 10, &p),
              "the results pair plan refuses a parent with no room for two rows");
        check(options_results_row_plan(284, 0, 100, 60, 10, 80, 20, &p) && p.next_w == 60 && p.quit_w == 80 &&
                  p.next_x == (284 - (60 + OPT_ROW_GAP + 80)) / 2 && p.quit_x == p.next_x + 60 + OPT_ROW_GAP &&
                  p.next_y == 40 + 5 && p.quit_y == 40,
              "rows that fit keep their widths and center on one line by their own heights");
        check(options_results_row_plan(100, 0, 100, 90, 10, 30, 10, &p) &&
                  p.next_w + OPT_ROW_GAP + p.quit_w == 100 - 2 * OPT_RESULTS_MARGIN && p.next_w == 63 &&
                  p.quit_x + p.quit_w + p.next_x == 100,
              "a pair too wide shares the room in proportion and stays centered");
        check(options_results_row_plan(OPT_RESULTS_MARGIN * 2 + OPT_ROW_GAP + 2, 0, 100, 1, 10, 1000, 10, &p) &&
                  p.next_w == 1 && p.quit_w == 1,
              "a tiny share of the room still takes one pixel");
        check(options_results_row_plan(284, 30, 36, 50, 10, 50, 10, &p) && p.next_y == 30 && p.quit_y == 30,
              "a band shorter than the rows puts the line at the band's top");
    }
}

static void main_menu_hover_and_click_tests(void)
{
    static const int stock_ids[] = {69, 70, 73, 71, 75, 76};
    static const int shown_ids[] = {70, 69, 76, 71, MAIN_EXIT_ROW};
    OptRoot *root = Cache_AllocateMemory(24576);
    OptElement *stock[6] = {0};
    page_at = (u8 *)root;
    add(NULL, KIND_ROOT, 3, sizeof *root, 0, 0, 284, 222);
    OptNode *panel = add(&root->node, KIND_GROUP, 66, sizeof(OptNode), 89, 60, 105, 104);
    panel->offset_x = 7;
    OptNode *pattern = add(panel, KIND_GROUP, 68, sizeof(OptNode), 0, 0, 105, 136);
    for (int py = 0; py < 136; py += 8) add(pattern, KIND_IMAGE, -1, sizeof(OptImage), 0, py, 105, 8);

    /* Shared focus look with two half-width gradient segments (like the archive's highlight bar)
     * plus a narrower normal look so widening must scale both without double-scaling shared looks. */
    OptNode *normal_look = add(NULL, KIND_GRADIENT, -1, sizeof(OptGradient), 0, 0, 80, 10);
    normal_look->offset_x = 4;
    normal_look->scale_x = 0.75f;
    OptNode *focus_look = add(NULL, KIND_GROUP, -1, sizeof(OptNode), 0, 0, 100, 10);
    focus_look->offset_x = 3;
    focus_look->scale_x = 0.8f;
    OptNode *left_half = add(focus_look, KIND_GRADIENT, -1, sizeof(OptGradient), 0, 0, 50, 10);
    OptNode *right_half = add(focus_look, KIND_GRADIENT, -1, sizeof(OptGradient), 50, 0, 50, 10);
    left_half->offset_x = 2;
    right_half->offset_x = -2;

    for (int j = 5; j >= 0; --j) {
        stock[j] = add_row(panel, stock_ids[j], 9 + 15 * j, 14, 0, 0);
        stock[j]->node.h = 13;
        stock[j]->node.w = 100;
        stock[j]->node.x = 3;
        stock[j]->node.offset_x = -4;
        for (OptNode *c = opt_child(&stock[j]->node); c; c = opt_next(c)) {
            if (c->kind == KIND_CHOICE) {
                OptChoice *choice = (OptChoice *)(void *)c;
                choice->node.x = 2;
                choice->node.offset_x = -4;
                choice->node.w = 96;
                choice->node.scale_x = 0.75f;
                choice->looks[0] = normal_look;
                choice->looks[1] = focus_look;
                choice->looks[2] = NULL;
            }
        }
    }

    gateway_root = root;
    owner = 3;
    wrap_count = 0;
    NativeOptions_ConfigureMainRows(root, 66, 68, 70, 69, 76, 71);

    int all_full = 1;
    for (size_t j = 0; j < sizeof shown_ids / sizeof *shown_ids; ++j) {
        OptNode *row = on_page(shown_ids[j]);
        OptChoice *choice = NULL;
        for (OptNode *c = opt_child(row); c; c = opt_next(c))
            if (c->kind == KIND_CHOICE) choice = (OptChoice *)(void *)c;
        all_full &= choice != NULL && choice->node.x == 0 && choice->node.offset_x == 0 &&
                    choice->node.w == MAIN_PANEL_WIDTH && choice->node.scale_x == 1.0f;
        if (choice) {
            OptNode *sel = opt_choice_look(choice, 1);
            OptNode *norm = opt_choice_look(choice, 0);
            all_full &= sel == focus_look && sel->w == MAIN_PANEL_WIDTH && sel->offset_x == 0 &&
                        sel->scale_x == 1.0f && norm == normal_look && norm->w == MAIN_PANEL_WIDTH &&
                        norm->offset_x == 0 && norm->scale_x == 1.0f;
        }
    }
    check(all_full, "every main menu row focus bar and look covers the full menu item width");
    check(left_half->x == 0 && left_half->w == MAIN_PANEL_WIDTH / 2 && left_half->offset_x == 0 &&
              right_half->x == left_half->w && right_half->x + right_half->w == MAIN_PANEL_WIDTH &&
              right_half->offset_x == 0,
          "split focus highlight halves scale cleanly across the full main menu item width without double scaling");

    /* Left click activates whichever option is visually highlighted just like pressing A,
     * even when the pointer is not directly over a row hit box. */
    Cache_FreeMemory(root);
    gateway_root = NULL;

    /* Verify left click activation of the visually highlighted row across options menus via pointer dispatch. */
    stack_is(1, 3, 0, 0, 0);
    open_page(OPT_PAGE_ROOT);
    focused = OPT_ROW_ID; /* VIDEO OPTIONS is visually highlighted */
    switches = switch_asked = returns = 0;
    menu_pointer_dispatch(POINTER_CONFIRM, -1, focused, POINTER_LIST,
                               binding_pointer_focus, binding_navigation, NULL);
    fade.mode = FADE_CLOSED;
    frame();
    check(focused == OPT_ROW_ID && switch_asked == OPT_PAGE_VIDEO,
          "left click with no row hit activates the visually highlighted options row like A");
    close_page(OPT_PAGE_ROOT);

    /* Verify left click with no row hit on a video list row steps it like A without changing focus. */
    stack_is(2, 3, OPT_PAGE_ROOT, 0, 0);
    open_page(OPT_PAGE_VIDEO);
    focused = OPT_ROW_ID; /* first video list row */
    OptList *mode_list = s_live[page_of(OPT_PAGE_VIDEO) - k_pages].lists[0];
    const int before = mode_list ? mode_list->index : -1;
    send(OPT_PAGE_VIDEO, NativeOptions_PageData(OPT_PAGE_VIDEO), EVENT_ACCEPT); /* a host page takes the press as A */
    const int after = mode_list ? mode_list->index : -1;
    check(focused == OPT_ROW_ID && mode_list && after == (before + 1) % mode_list->count,
          "left click with no row hit on a highlighted video option advances it like pressing A");
    close_page(OPT_PAGE_VIDEO);
}

/* DE (slider 85/86, no 89/90) and EU-X (panel 79..81, back 92, slider 90/91) archive page 4 layouts must build cleanly. */
static void german_archive_without_blood_row_test(void)
{
    const PresentationCaps caps = {0};
    MwuiOptions options;

    for (int v = 1; v <= 2; ++v) {
        archive_page4_variant = v;
        run_cart(v == 1 ? "de" : "eu-x");
        options_default(&options);
        menu_configure(&options, 0, &caps);
        open_page(OPT_PAGE_TRIALS);
        check(host_live_of(OPT_PAGE_TRIALS) != NULL, "Trials menu builds on DE and EU-X");
        close_page(OPT_PAGE_TRIALS);
        open_page(OPT_PAGE_VIDEO);
        check(host_live_of(OPT_PAGE_VIDEO) != NULL, "Video menu (with slider) builds on DE and EU-X archive page 4");
        close_page(OPT_PAGE_VIDEO);
        open_page(OPT_PAGE_BINDINGS_RESET);
        check(native_ui_scene_active() && s_confirm.live != NULL, "Confirm page raises its scene on every cart");
        close_page(OPT_PAGE_BINDINGS_RESET);
    }
    archive_page4_variant = 0;
    run_cart("us");
}

/* The look is the running cart's by its id, whatever the archive page looks like: the three looks of the five
 * carts, and no look for a cart this file has no table for. */
static void page4_look_by_cart_test(void)
{
    static const struct { const char *cart; const OptLook *look; } expected[] = {
        {"us-rev1", &k_main_look}, {"us", &k_main_look}, {"eu", &k_main_look},
        {"eu-x", &k_main_look_eux}, {"de", &k_main_look_de},
    };
    for (size_t i = 0; i < sizeof expected / sizeof *expected; ++i) {
        run_cart(expected[i].cart);
        check(resolve_look(&k_pages[0], &k_main_look) == expected[i].look, "the running cart id selects its look");
    }
    check(!cart_of("de-beta") && !cart_of("") && !cart_of(NULL), "a cart with no node id table is not found");
    run_cart("us");
}

/* The screens the port reads by node id, built from each cart's own table and run through the port's code: a mock of
 * the cartridge's screen with exactly the rows its table names, and the cart that runs selects them. */
static OptRoot *cart_screen(int screen, int bytes)
{
    OptRoot *root = Cache_AllocateMemory(bytes);
    page_at = (u8 *)root;
    add(NULL, KIND_ROOT, screen, sizeof(OptRoot), 0, 0, 284, 222);
    gateway_root = root;
    owner = screen;
    return root;
}

static void cart_screen_free(OptRoot *root)
{
    gateway_root = NULL;
    button_wrapper_count = 0;
    Cache_FreeMemory(root);
}

static void cart_gateway_tests(const OptCart *cart)
{
    for (int compact = 0; compact < 2; ++compact) {
        const OptGatewayIds *g = compact ? cart->compact : cart->tab;
        const int page = compact ? GAME_PAGE_COMPACT_OPTIONS : GAME_PAGE_TAB_OPTIONS;
        OptRoot *root = cart_screen(page, 16384);
        OptNode *panel = add(&root->node, KIND_GROUP, 9000, sizeof(OptNode), 93, 55, 180, 131);
        OptElement *rows[12];
        int made = 0;
        rows[made++] = add_row(panel, g->sound, 0, 45, 0, 0);
        rows[made++] = add_row(panel, g->control, 15, 44, 0, 0);
        if (g->blood) rows[made++] = add_row(panel, g->blood, 31, 50, g->blood_value, 0);
        rows[made++] = add_row(panel, g->video, 45, 19, g->video_value, 0);
        rows[made++] = add_row(panel, g->gamma, 60, 21, 0, 0);
        if (g->bot) rows[made++] = add_row(panel, g->bot, 74, 35, 0, 0);
        rows[made++] = add_row(panel, g->back, 93, 63, 0, 0);
        if (g->skip) rows[made++] = add_row(panel, g->skip, 106, 72, 0, 0);
        rows[made++] = add_row(panel, g->quit, 119, 68, 0, 0);
        for (int i = 0; i < made; ++i) {
            rows[i]->node.w = 180;
            rows[i]->node.h = 12;
        }
        OptNode *inset_header = NULL;
        OptText *inset_label = NULL;
        OptNode *bay_backing = NULL, *other_gradient = NULL, *tall_gradient = NULL;
        NativeOptions_ResetPauseBay();
        root->node.w = 284;
        root->node.h = 222;
        if (!compact && g->header) {
            /* The console's solid backing of the upper bay (the header's final rectangle) and two gradients that are not it. */
            bay_backing = add(&root->node, KIND_GRADIENT, -1, sizeof(OptGradient), 16, 13, 66, 79);
            other_gradient = add(&root->node, KIND_GRADIENT, -1, sizeof(OptGradient), 16, 126, 66, 80);
            tall_gradient = add(&root->node, KIND_GRADIENT, -1, sizeof(OptGradient), 16, 13, 66, 40);
            inset_header = add(&root->node, KIND_GROUP, g->header, sizeof(OptNode), 18, 28, 67, 42);
            inset_header->alpha = 140;
            inset_label = (OptText *)(void *)add(inset_header, KIND_TEXT, -1, sizeof(OptText), 0, 12, 67, 16);
            inset_label->string_id = 42;
            opt_set_text(inset_label, "....");
        }
        pause_loadout_portrait = 22;
        pause_loadout_weapons[0] = 153;
        pause_loadout_weapons[1] = 162;
        pause_loadout_weapons[2] = 179;
        pause_loadout_count = 3;
        game_wraps_button(g->sound); /* the game's own wrap, before it asks the port for the gateway rows */
        wrap_count = 0;
        NativeOptions_WrapGatewayRows(page);
        const int game = g->blood ? g->blood : OPT_GATEWAY_GAME_ROW;
        check(wrap_count == 3 && wrapped[0] == g->video && wrapped[1] == g->control && wrapped[2] == game &&
                  caption_is(g->video, "VIDEO OPTIONS", 180, ALIGN_CENTRE) &&
                  caption_is(g->sound, "SOUND OPTIONS", 180, ALIGN_CENTRE) &&
                  caption_is(g->control, "PLAYER OPTIONS", 180, ALIGN_CENTRE) &&
                  caption_is(game, "GAME OPTIONS", 180, ALIGN_CENTRE) &&
                  caption_is(g->back, "GO BACK", 180, ALIGN_CENTRE),
              "each cart's gateway rows are found by its table and get the canonical captions");
        if (!compact) {
            OptNode *portrait_node = find(inset_header, 3230); /* the flat portrait's old id: the live model replaced it */
            OptNode *w0 = find(inset_header, TAB_LOADOUT_WEAPON_BASE_ID);
            OptNode *w1 = find(inset_header, TAB_LOADOUT_WEAPON_BASE_ID + 1);
            OptNode *w2 = find(inset_header, TAB_LOADOUT_WEAPON_BASE_ID + 2);
            int bay[4] = {0, 0, 0, 0};
            /* The page here is 284 by 222 units, the bay 16, 13, 66, 80 in them, the model taking its first 34 units. */
            check(NativeOptions_PauseBayRect(284, 222, bay) && bay[0] == 16 && bay[1] == 13 && bay[2] == 50 && bay[3] == 93,
                  "the model's part of the bay on a frame of the page's own size is left of the weapon column");
            check(NativeOptions_PauseBayRect(568, 444, bay) && bay[0] == 32 && bay[1] == 26 && bay[2] == 100 &&
                      bay[3] == 186,
                  "the model's part of the bay scales with the frame by fractions of the page");
            check(NativeOptions_PauseBayRect(1920, 1080, bay) && bay[0] == 108 && bay[1] == 63 && bay[2] == 339 &&
                      bay[3] == 453,
                  "the model's part of the bay rounds its low edge down and its high edge up on any frame");
            check(NativeOptions_PauseBayRect(480, 360, bay) && bay[0] == 27 && bay[1] == 21 && bay[2] == 85 && bay[3] == 151,
                  "the model's part of the bay on the match's frame is the same fractions of it");
            check(NativeOptions_PauseBayRect(1, 1, bay) && bay[0] == 0 && bay[1] == 0 && bay[2] == 1 && bay[3] == 1,
                  "the bay on a one pixel frame is that pixel");
            check(!NativeOptions_PauseBayRect(0, 360, bay) && !NativeOptions_PauseBayRect(480, 0, bay) &&
                      !NativeOptions_PauseBayRect(480, 360, NULL),
                  "the bay refuses a frame that is not positive and a missing result");
            check(!(bay_backing->flags & NODE_VISIBLE) && (other_gradient->flags & NODE_VISIBLE) &&
                      (tall_gradient->flags & NODE_VISIBLE),
                  "Screen 22 opens its upper bay: the backing gradient of the bay's rectangle is hidden, others are kept");
            NativeOptions_ResetPauseBay();
            check(!NativeOptions_PauseBayRect(480, 360, bay), "a closed page has no bay");
            check(inset_header && inset_header->alpha == 255 && (inset_header->flags & NODE_VISIBLE) &&
                      inset_header->x == 16 && inset_header->y == 13 && inset_header->w == 66 && inset_header->h == 80 &&
                      inset_label && !(inset_label->node.flags & NODE_VISIBLE) &&
                      !portrait_node &&
                      w0 && w1 && w2 &&
                      ((const OptImage *)(const void *)w0)->image == 153 &&
                      ((const OptImage *)(const void *)w1)->image == 162 &&
                      ((const OptImage *)(const void *)w2)->image == 179 &&
                      w0->x >= 34 && w0->y + w0->h < w1->y && w1->y + w1->h < w2->y,
                  "Screen 22 upper-left console shows the weapon loadout, no flat portrait over the live model bay, placeholder text hidden");
        }
        pause_loadout_portrait = -1;
        pause_loadout_count = 0;
        check(!on_page(g->video_value) && (!g->blood || !on_page(g->blood_value)) && (!g->bot || !on_page(g->bot)) &&
                  !(row_node(g->gamma)->node.flags & (NODE_VISIBLE | NODE_LINKED)) &&
                  (row_node(g->quit)->node.flags & NODE_DISABLED) &&
                  (!g->skip || (row_node(g->skip)->node.flags & NODE_DISABLED)),
              "each cart's gateway drops its value texts, Bot Configuration, and hides Brightness, Skip Map and Quit");
        const int ids[] = {g->video, g->sound, g->control, game};
        const int results[] = {OPT_PAGE_VIDEO, compact ? 13 : OPT_PAGE_SOUND, 12, OPT_PAGE_GAME};
        int mapped = 1, result = 0;
        for (size_t i = 0; i < sizeof ids / sizeof *ids; ++i)
            mapped &= NativeOptions_GatewayChoice(page, ids[i], &result) && result == results[i];
        check(mapped && !NativeOptions_GatewayChoice(page, g->gamma, &result) &&
                  !NativeOptions_GatewayChoice(page, g->quit, &result) &&
                  (compact ? NativeOptions_GatewayChoice(page, g->back, &result) && result == -1
                           : !NativeOptions_GatewayChoice(page, g->back, &result)),
              "each cart's gateway rows map to their choices and its hidden rows to none");
        cart_screen_free(root);
    }
}

static void cart_cheats_tests(const OptCart *cart)
{
    const OptCheatsIds *c = cart->cheats;
    OptRoot *root = cart_screen(GAME_PAGE_CHEATS, 32768);
    OptNode *panel = add(&root->node, KIND_GROUP, c->panel, sizeof(OptNode), 46, 41, 195, 147);
    add(panel, KIND_GRADIENT, c->fade, sizeof(OptGradient), 0, 0, 195, 136);
    OptNode *pattern = add(panel, KIND_GROUP, c->stripes, sizeof(OptNode), 0, 0, 195, 136);
    for (int y = 0; y < 136; y += 8) add(pattern, KIND_IMAGE, -1, sizeof(OptImage), 0, y, 195, 8);
    OptNode *group = add(panel, KIND_GROUP, c->panel + 3, sizeof(OptNode), 0, 5, 195, 125);
    OptNode *heading = add(group, KIND_ELEMENT, -1, sizeof(OptElement), 75, 0, 61, 12);
    add(heading, KIND_TEXT, -1, sizeof(OptText), 0, 0, 61, 12);
    /* The cartridge lists its rows in no order the port may rely on: the back row first, the credits row last. */
    add_row(group, c->back, 113, 74, 0, 0);
    for (int i = 3; i >= 0; --i) add_row(group, c->cheats[i].row, 71 - 14 * i, 32, c->cheats[i].value, 0);
    add_row(group, c->enter, 27, 74, 0, 0);
    /* Node_AcquireArchiveEntry applies Back captions before Menu_OpenRuleToggleScreen wraps enter and back in
     * KIND_BUTTON widgets, and NativeOptions_UpdateCheatsRows refreshes GO BACK / GO BACK* on every frame after. */
    NativeOptions_ApplyArchiveBackCaptions(root, GAME_PAGE_CHEATS);
    game_wraps_button(c->enter);
    game_wraps_button(c->back);
    list_count = 0;
    commit_host.dirty = 0;
    NativeOptions_AttachCheatsRows(root);
    NativeOptions_UpdateCheatsRows(NULL);
    OptText *back_cap = row_caption(on_page(c->back));
    int back_updates_ok = back_cap && back_cap->text && !strcmp((const char *)back_cap->text, "GO BACK");
    commit_host.dirty = 1;
    NativeOptions_UpdateCheatsRows(NULL);
    back_updates_ok &= back_cap && back_cap->text && !strcmp((const char *)back_cap->text, "GO BACK*");
    commit_host.dirty = 0;
    NativeOptions_UpdateCheatsRows(NULL);
    back_updates_ok &= back_cap && back_cap->text && !strcmp((const char *)back_cap->text, "GO BACK");
    check(back_updates_ok, "each cart's wrapped Cheats Back row updates cleanly between GO BACK and GO BACK*");
    OptNode *all = on_page(CHEATS_ALL_CHEATS_ROW), *unlocks = on_page(CHEATS_ALL_UNLOCKS_ROW);
    int ordered = 1;
    const int expected[] = {c->cheats[0].row, c->cheats[1].row, c->cheats[2].row, c->cheats[3].row,
                            CHEATS_ALL_CHEATS_ROW, CHEATS_ALL_UNLOCKS_ROW, c->enter, c->back};
    for (size_t i = 0; i < sizeof expected / sizeof *expected; ++i) {
        OptElement *row = row_node(expected[i]);
        OptElement *next = row_node(expected[(i + 1) % (sizeof expected / sizeof *expected)]);
        ordered &= row && next && opt_node_get(row->links[1]) == &next->node;
        if (i + 1 < sizeof expected / sizeof *expected) ordered &= row->node.y < next->node.y;
    }
    /* The Credits row is how the player opens the credits roll: it must stay a visible, panel wide row the cursor can
     * select from the port's last cheat row, and Back must follow it so leaving the screen never lands on a blank row. */
    OptElement *credits = row_node(c->enter);
    OptElement *last_cheat = row_node(CHEATS_ALL_UNLOCKS_ROW);
    OptElement *after = row_node(c->back);
    OptNode *credits_inner = credits ? opt_unwrap_element(&credits->node) : NULL;
    check(credits && last_cheat && after && credits_inner &&
              opt_node_get(last_cheat->links[1]) == &credits->node &&
              opt_node_get(credits->links[1]) == &after->node &&
              credits->node.x == 0 && credits->node.w == panel->w && credits_inner->w == panel->w &&
              credits->node.y > last_cheat->node.y && credits->node.y < after->node.y,
          "each cart's Cheats screen keeps the Credits row panel wide and selectable between the port rows and Back");
    OptNode *text = opt_child(heading);
    check(all && unlocks && all->parent == group && ordered &&
              text && text->w == panel->w && (((OptText *)(void *)text)->align & ALIGN_MASK) == ALIGN_CENTRE &&
              heading->y < row_node(c->cheats[0].row)->node.y,
          "each cart's Cheats screen finds its rows and heading by its table, orders them, and adds the two port rows");
    NativeOptions_DetachCheatsRows();
    cart_screen_free(root);
}

/* The pause menu's Skip Map row: a Quickmatch match reads SHUFFLE MATCH inside its row at every glyph width, and any
 * other match keeps the cartridge's own string. */
static void cart_pause_label_tests(const OptCart *cart)
{
    static const int glyphs[] = {5, 12};
    for (size_t g = 0; g < sizeof glyphs / sizeof *glyphs; ++g) {
        const int saved_glyph = glyph_width;
        glyph_width = glyphs[g];
        OptRoot *root = cart_screen(1, 8192);
        OptNode *panel = add(&root->node, KIND_GROUP, 9001, sizeof(OptNode), 60, 50, 160, 100);
        OptElement *rows[4];
        OptText *captions[4];
        for (int i = 0; i < 4; ++i) {
            rows[i] = add_row(panel, cart->pause_rows[i], 0, 10 + 16 * i, 0, 0);
            rows[i]->node.flags |= NODE_VISIBLE | NODE_LINKED;
            rows[i]->node.x = 10;
            rows[i]->node.w = 140;
            rows[i]->node.h = 12;
            captions[i] = (OptText *)(void *)opt_child(&rows[i]->node);
        }
        NativeOptions_LabelPauseSkipMap(root, 0);
        int arcade_kept = 1;
        for (int i = 0; i < 4; ++i)
            arcade_kept &= captions[i]->text == 0 && captions[i]->string_id == 40 + cart->pause_rows[i];
        check(arcade_kept, "a standard Arcade match keeps SKIP MAP, the cartridge's own string");
        NativeOptions_LabelPauseSkipMap(root, 1);
        int shuffled = 0, others_kept = 1;
        for (int i = 0; i < 4; ++i) {
            if (cart->pause_rows[i] == cart->pause_skip) {
                const char *text = (const char *)(uintptr_t)captions[i]->text;
                const int extent = Node_MeasureTextPrefix(captions[i]->font, (u8 *)"NEXT MATCH", 10) + 2;
                shuffled = text && !strcmp(text, "NEXT MATCH") && captions[i]->string_id == -1 &&
                           captions[i]->node.x >= 0 && captions[i]->node.x + captions[i]->node.w <= rows[i]->node.w &&
                           (int)(extent * captions[i]->node.scale_x) <= captions[i]->node.w &&
                           rows[i]->node.x + rows[i]->node.w <= panel->w;
            } else {
                others_kept &= captions[i]->text == 0 && captions[i]->string_id == 40 + cart->pause_rows[i];
            }
        }
        check(shuffled && others_kept, "a Quickmatch pause menu reads NEXT MATCH inside its row and leaves the other rows alone");
        cart_screen_free(root);
        glyph_width = saved_glyph;
    }
}

static void cart_pause_tests(const OptCart *cart)
{
    OptRoot *root = cart_screen(1, 8192);
    OptNode *panel = add(&root->node, KIND_GROUP, 9001, sizeof(OptNode), 60, 50, 160, 100);
    OptNode *dim = add(panel, KIND_GRADIENT, -1, sizeof(OptGradient), 0, 0, 160, 100);
    OptElement *rows[4];
    for (int i = 3; i >= 0; --i) {
        rows[i] = add_row(panel, cart->pause_rows[i], 0, 10 + 16 * i, 0, 0);
        rows[i]->node.flags |= NODE_VISIBLE | NODE_LINKED;
        rows[i]->node.x = 10;
        rows[i]->node.w = 140;
        rows[i]->node.h = 12;
        rows[i]->node.y = (s16)(i * 14); /* the rows' own place on the screen says nothing about their order */
    }
    /* A visible, linked helper node the table does not name must neither be laid out nor linked. */
    OptElement *helper = add_row(panel, 4000, 0, 10, 0, 0);
    helper->node.flags |= NODE_VISIBLE | NODE_LINKED;
    helper->node.w = 0;
    helper->node.h = 0;
    helper->node.y = 3;
    root->focus = opt_node_set(&rows[2]->node);
    OptElement *skip = NULL;
    OptElement *kept[3];
    int count = 0;
    for (int i = 0; i < 4; ++i) {
        if (cart->pause_rows[i] == cart->pause_skip) skip = rows[i];
        else kept[count++] = rows[i];
    }
    NativeOptions_TagFullTargetBackdrop(root, 9001);
    NativeOptions_RemovePauseSkipMap(root);
    int linked = 1;
    for (int i = 0; i < count; ++i)
        linked &= opt_node_get(kept[i]->links[1]) == &kept[(i + 1) % count]->node &&
                  opt_node_get(kept[i]->links[0]) == &kept[(i + count - 1) % count]->node &&
                  (i + 1 == count || kept[i]->node.y < kept[i + 1]->node.y);
    const int top_pad = kept[0]->node.y - dim->y;
    const int bot_pad = (dim->y + dim->h) - (kept[count - 1]->node.y + kept[count - 1]->node.h);
    check(skip && !(skip->node.flags & (NODE_VISIBLE | NODE_LINKED)) && linked && helper->node.y == 3 &&
              !helper->links[0] && !helper->links[1] && opt_node_get(root->focus) == &kept[0]->node,
          "each cart's pause menu takes Skip Map out and keeps the rows its table lists in menu order");
    check(top_pad == PAUSE_BACKING_PAD_Y && bot_pad == PAUSE_BACKING_PAD_Y &&
              dim->x == 10 - PAUSE_BACKING_PAD_X && dim->w == 140 + 2 * PAUSE_BACKING_PAD_X && dim->h < panel->h,
          "removing Skip Map tightens the pause backing box symmetrically around the remaining rows");
    cart_screen_free(root);
}

static void cart_sound_tests(const OptCart *cart)
{
    {
        const OptSoundIds *s = &cart->sound;
        check(s->screen == 13 && s->screen != GAME_PAGE_SOUND,
              "each cart's volume table names the match volume screen and no longer the front-end Screen 6");
        OptRoot *root = cart_screen(s->screen, 8192);
        OptNode *panel = add(&root->node, KIND_GROUP, 9002, sizeof(OptNode), 46, 41, 195, 100);
        for (int i = 0; i < 2; ++i) {
            OptElement *row = add_row(panel, s->rows[i], 20 * i, 10, 0, 0);
            OptNode *frame = add(&row->node, KIND_GROUP, -1, sizeof(OptNode), 100, 1, 68, 9);
            add(frame, KIND_GRADIENT, -1, sizeof(OptGradient), 0, 0, 68, 9);
            add(&row->node, KIND_GRADIENT, s->bars[i], sizeof(OptGradient), 102, 3, 64, 5);
        }
        NativeOptions_AttachSoundPercentLabels(s->screen);
        OptText *pct0 = (OptText *)(void *)on_page(OPT_SLIDER_TEXT_ID);
        OptText *pct1 = (OptText *)(void *)on_page(OPT_SLIDER_TEXT_ID + 1);
        check(pct0 && pct1 &&
                  pct0->node.parent == &row_node(s->rows[0])->node &&
                  pct1->node.parent == &row_node(s->rows[1])->node &&
                  pct0->font == 1 && pct0->focus_font == 1 && pct0->off_font == 1 &&
                  pct1->font == 1 && pct1->focus_font == 1 && pct1->off_font == 1 &&
                  pct0->node.scale_x == 1.0f && pct0->node.scale_y == 1.0f &&
                  pct1->node.scale_x == 1.0f && pct1->node.scale_y == 1.0f &&
                  pct0->align == (ALIGN_CENTRE | 4) && pct1->align == (ALIGN_CENTRE | 4) &&
                  pct0->node.w == 68 && pct0->node.h == 9 &&
                  pct1->node.w == 68 && pct1->node.h == 9,
              "each cart's volume screen gets centered smaller menu font percent labels on the rows its table names");
        NativeOptions_DetachSoundPercentLabels();
        cart_screen_free(root);
    }
}

/* The Player Options selector is taken by the cart's row and caption ids and its arrowheads by their places in the
 * row. The port names the four with its own ids, and a row without an image at either place is refused. */
static void cart_selector_tests(const OptCart *cart)
{
    const OptSelectorIds *ids = cart->selector;
    OptRoot *root = cart_screen(GAME_PAGE_PLAYER, 8192);
    OptNode *panel = add(&root->node, KIND_GROUP, 9003, sizeof(OptNode), 0, 0, 195, 136);
    add_player_selector(panel, ids);
    OptNode *only_one = add(panel, KIND_ELEMENT, 9100, sizeof(OptElement), 0, 30, 195, 10);
    add(only_one, KIND_TEXT, -1, sizeof(OptText), 69, 0, 79, 10);
    add(only_one, KIND_IMAGE, -1, sizeof(OptImage), 159, 0, 4, 10);
    OptNode *text_at_place = add(panel, KIND_ELEMENT, 9101, sizeof(OptElement), 0, 40, 195, 10);
    add(text_at_place, KIND_TEXT, -1, sizeof(OptText), 69, 0, 79, 10);
    add(text_at_place, KIND_TEXT, -1, sizeof(OptText), 69, 0, 79, 10);
    add(text_at_place, KIND_IMAGE, -1, sizeof(OptImage), 55, 0, 4, 10);
    OptText *caption = NULL;
    OptNode *row = selector_open("test", root, &caption);
    OptNode *left = opt_selector_arrow(row, OPT_ARROW_LEFT_ID), *right = opt_selector_arrow(row, OPT_ARROW_RIGHT_ID);
    const int named = row->id == SECTION_ROW && caption && caption->node.id == SECTION_LABEL &&
                      left && right && left->x == 55 && right->x == 159;
    options_center_selector(panel, row, caption);
    check(named && left->x < right->x && (left->flags & NODE_VISIBLE) && (right->flags & NODE_VISIBLE) &&
              caption->node.x == left->x + left->w + 2,
          "each cart's player selector is taken by its ids and its arrowheads by their places, left and right apart");
    check(!selector_tag_arrows(ids, only_one) && !selector_tag_arrows(ids, text_at_place) &&
              !opt_selector_arrow(only_one, OPT_ARROW_LEFT_ID) && !opt_selector_arrow(text_at_place, OPT_ARROW_RIGHT_ID),
          "a selector row with no image at an arrowhead's place is refused and none of its nodes is named");
    cart_screen_free(root);
}

/* Every cart's table drives the port's code on a mock of that cart's screens. */
static void cart_table_tests(void)
{
    MwuiOptions now;
    options_all_off(&now);
    now.enhanced_menus = 1;
    menu_configure(&now, 0, &(PresentationCaps){0});
    for (size_t i = 0; i < OPT_COUNT(k_carts); ++i) {
        run_cart(k_carts[i].id);
        cart_gateway_tests(&k_carts[i]);
        cart_cheats_tests(&k_carts[i]);
        cart_pause_tests(&k_carts[i]);
        cart_pause_label_tests(&k_carts[i]);
        cart_sound_tests(&k_carts[i]);
        cart_selector_tests(&k_carts[i]);
    }
    run_cart("us");
}

/* Screen 28 of the Original US ROM archive (ROM 0x200000), decoded with code/assets/ui_archive.c. Ids are the archive's
 * and -1 is its unnamed 65535. The panel is 195 x 147 and the heading is an element that wraps its text. */
static OptNode *real_text(OptNode *parent, int id, int x, int w, int h)
{
    return add(parent, KIND_TEXT, id, sizeof(OptText), x, 0, w, h);
}

static OptNode *real_row(OptNode *group, int id, int y, int h, int caption_x, int caption_w, int value_id, int value_x,
                         int value_w, int value_first, int choice_y)
{
    OptNode *row = add(group, KIND_ELEMENT, id, sizeof(OptElement), 0, y, 195, h);
    row->flags |= NODE_LINKED;
    if (value_id && value_first) real_text(row, value_id, value_x, value_w, h);
    if (caption_w) real_text(row, id == 945 ? 947 : -1, caption_x, caption_w, h);
    if (value_id && !value_first) real_text(row, value_id, value_x, value_w, h);
    add(row, KIND_CHOICE, -1, sizeof(OptChoice), 0, choice_y, 195, 8);
    return row;
}

static OptRoot *build_real_screen_28(OptNode **panel_out, OptNode **group_out)
{
    OptRoot *root = Cache_AllocateMemory(32768);
    page_at = (u8 *)root;
    add(NULL, KIND_ROOT, GAME_PAGE_CHEATS, sizeof(OptRoot), 0, 0, 284, 222);
    OptNode *panel = add(&root->node, KIND_GROUP, 936, sizeof(OptNode), 46, 41, 195, 147);
    add(panel, KIND_GRADIENT, -1, sizeof(OptGradient), 0, 0, 195, 136);
    add(panel, KIND_GRADIENT, 937, sizeof(OptGradient), 0, 0, 195, 136);
    OptNode *pattern = add(panel, KIND_GROUP, 938, sizeof(OptNode), 0, 0, 195, 136);
    for (int y = 0; y < 136; y += 8) add(pattern, KIND_IMAGE, -1, sizeof(OptImage), 0, y, 195, 8);
    OptNode *group = add(panel, KIND_GROUP, 939, sizeof(OptNode), 0, 5, 195, 125);
    OptNode *heading = add(group, KIND_ELEMENT, -1, sizeof(OptElement), 75, 0, 61, 12);
    real_text(heading, -1, 0, 61, 12);
    real_row(group, 940, 113, 12, 74, 48, 0, 0, 0, 0, 1);
    real_row(group, 941, 71, 12, 32, 53, 942, 140, 23, 0, 2);
    real_row(group, 943, 87, 12, 49, 53, 944, 140, 23, 0, 2);
    real_row(group, 945, 57, 11, 49, 78, 946, 140, 25, 1, 2);
    real_row(group, 948, 41, 12, 35, 75, 949, 140, 36, 1, 1);
    real_row(group, 950, 27, 12, 74, 61, 0, 0, 0, 0, 1);
    *panel_out = panel;
    *group_out = group;
    return root;
}

/* The owner's screenshot of Cheats: CHEATS flush against the top of the box, a wide empty band under GO BACK, rows
 * tight to the left edge and the values far from the right one. Every margin is measured on the real archive tree. */
static void cheats_real_screen_28_padding_tests(void)
{
    MwuiOptions now;
    options_all_off(&now);
    now.enhanced_menus = 1;
    menu_configure(&now, 0, &(PresentationCaps){0});
    OptNode *panel, *group;
    OptRoot *root = build_real_screen_28(&panel, &group);
    gateway_root = root;
    owner = GAME_PAGE_CHEATS;
    list_count = 0;
    NativeOptions_AttachCheatsRows(root);

    const int ids[9] = {-1, 948, 945, 941, 943, CHEATS_ALL_CHEATS_ROW, CHEATS_ALL_UNLOCKS_ROW, 950, 940};
    int top = 1 << 20, bottom = 0, left = 1 << 20, right = 0, found = 0, heading_ok = 0, gap_ok = 1, prev_end = -1;
    for (int k = 0; k < 9; ++k) {
        OptNode *row = NULL;
        for (OptNode *c = group->child; c && !row; c = c->next)
            if (c->id == ids[k] && (ids[k] != -1 || c->kind == KIND_ELEMENT)) row = c;
        if (!row) continue;
        ++found;
        const int y = group->y + row->y, end = y + row->h;
        if (y < top) top = y;
        if (end > bottom) bottom = end;
        if (k > 0 && y < prev_end) gap_ok = 0;
        prev_end = end;
        if (k == 0) {
            OptNode *text = row->child;
            heading_ok = text && text->kind == KIND_TEXT && row->x == 0 && row->w == panel->w &&
                         text->x + text->w / 2 == panel->w / 2 && (((OptText *)(void *)text)->align & ALIGN_MASK) == ALIGN_CENTRE;
            continue;
        }
        OptText *cap = NULL, *val = NULL;
        opt_split_cheats_texts(row, row->id == 945 ? 946 : row->id + 1, &cap, &val);
        if (row->id == 940 || row->id == 950) continue;
        if (cap && cap->node.x < left) left = cap->node.x;
        if (val && val->node.x + val->node.w > right) right = val->node.x + val->node.w;
    }
    const int top_margin = top, bottom_margin = panel->h - bottom;
    const int left_margin = left, right_margin = panel->w - right;
    check(found == 9 && heading_ok, "real screen 28: the CHEATS heading is found inside its element wrapper and centered");
    check(gap_ok && top_margin >= OPT_PANEL_PADDING && abs(top_margin - bottom_margin) <= 1,
          "real screen 28: space above CHEATS equals space below GO BACK and is at least the panel padding");
    check(left_margin >= OPT_PANEL_PADDING && left_margin == right_margin,
          "real screen 28: rows keep the same padding on the left and the right");
    OptNode *gradient = NULL;
    OptNode *pattern = NULL;
    for (OptNode *c = panel->child; c; c = c->next) {
        if (c->id == 937) gradient = c;
        if (c->id == 938) pattern = c;
    }
    int stripe_end = 0;
    for (OptNode *s = pattern ? pattern->child : NULL; s; s = s->next)
        if ((s->flags & NODE_VISIBLE) && s->y + s->h > stripe_end) stripe_end = s->y + s->h;
    check(panel->y == (222 - panel->h) / 2 && gradient && gradient->h == panel->h && pattern && pattern->h == panel->h &&
              stripe_end >= panel->h,
          "real screen 28: the panel, gradient and scanlines grow together and stay centered");
    NativeOptions_DetachCheatsRows();
    gateway_root = NULL;
    Cache_FreeMemory(root);
}


/* A page's panel is centred in the 4:3 root, compact (pause) pages included: root coordinates are the same at every aspect
 * and the renderer maps the root's rock onto the target. */
static void widescreen_frame_tests(void)
{
    check(options_panel_x(284, 156) == (284 - 156) / 2 &&
              options_panel_max_width(284) == 284 - 2 * OPT_PANEL_SCREEN_MARGIN,
          "a panel is centred in the root and may be as wide as the root less a margin each side");
    stack_is(2, 10, GAME_PAGE_COMPACT_OPTIONS, 0, 0); /* the page is not on the stack while it is acquired */
    open_page(OPT_PAGE_CONTROL);
    stack_is(2, GAME_PAGE_COMPACT_OPTIONS, OPT_PAGE_CONTROL, 0, 0);
    {
        OptRoot *root = NativeOptions_PageData(owner);
        const OptLive *live = host_live_of(owner);
        /* The compact page is a host scene: the engine centres it in the target at one scale, so it is centred at every
         * aspect and inside the frame as long as its width fits the root with the margin each side. */
        check(live && (root->node.flags & NODE_OVERLAY) && live->hs.root.min_w <= root->node.w - 2 * OPT_PANEL_SCREEN_MARGIN,
              "the compact panel is a scene that fits the root inside the frame");
    }
    close_page(owner);

    /* The pause screen's backdrop is tagged by identity: the gradient of the panel with the asked id, and nothing else. */
    {
        OptRoot *screen = Cache_AllocateMemory(4096);
        page_at = (u8 *)screen;
        add(NULL, KIND_ROOT, 1, sizeof(OptRoot), 0, 0, 284, 222);
        OptNode *other = add(&screen->node, KIND_GROUP, 60, sizeof(OptNode), 0, 0, 101, 76);
        OptNode *other_dim = add(other, KIND_GRADIENT, -1, sizeof(OptGradient), 0, 0, 101, 76);
        OptNode *pause_panel = add(&screen->node, KIND_GROUP, 59, sizeof(OptNode), 91, 73, 101, 76);
        OptNode *row = add(pause_panel, KIND_ELEMENT, 64, sizeof(OptElement), 1, 17, 100, 12);
        OptNode *row2 = add(pause_panel, KIND_ELEMENT, 60, sizeof(OptElement), 1, 32, 100, 12);
        OptNode *row3 = add(pause_panel, KIND_ELEMENT, 65, sizeof(OptElement), 1, 47, 100, 12);
        OptNode *hidden = add(pause_panel, KIND_ELEMENT, 62, sizeof(OptElement), 1, 62, 100, 12);
        hidden->flags &= (u16)~NODE_VISIBLE;
        OptNode *dim = add(pause_panel, KIND_GRADIENT, -1, sizeof(OptGradient), 0, 0, 101, 76);
        NativeOptions_TagFullTargetBackdrop(screen, 59);
        check((dim->flags & WIDGET_FLAG_FULL_TARGET) && !(other_dim->flags & WIDGET_FLAG_FULL_TARGET) &&
                  !(pause_panel->flags & WIDGET_FLAG_FULL_TARGET) && !(row->flags & WIDGET_FLAG_FULL_TARGET) &&
                  !(screen->node.flags & WIDGET_FLAG_FULL_TARGET),
              "only the gradient of the named pause panel is tagged to draw across the whole target");
        check(dim->x == 0 && dim->w == 101 && dim->y == 17 - PAUSE_BACKING_PAD_Y &&
                  dim->h == (47 + 12 - 17) + 2 * PAUSE_BACKING_PAD_Y && row2 && row3,
              "the pause backing box frames only the visible rows tightly with balanced top and bottom padding");
        NativeOptions_TagFullTargetBackdrop(screen, 999);
        NativeOptions_TagFullTargetBackdrop(NULL, 59);
        /* The pause root is moved so the panel is centred on the 284 by 222 menu surface at every player count. */
        screen->node.x = 98;
        screen->node.y = 69;
        check(NativeOptions_CentrePauseRoot(screen, 59) == 1 && screen->node.x == 0 && screen->node.y == 0,
              "a panel the archive centred keeps the root at the origin, whatever offset the root had");
        pause_panel->x = 100;
        pause_panel->y = 10;
        pause_panel->w = 50;
        pause_panel->h = 40;
        check(NativeOptions_CentrePauseRoot(screen, 59) == 1 && screen->node.x == 17 && screen->node.y == 81 &&
                  screen->node.x + pause_panel->x + pause_panel->w / 2 == 142 &&
                  screen->node.y + pause_panel->y + pause_panel->h / 2 == 111,
              "an off centre panel is brought to the centre of the menu surface");
        screen->node.x = 5;
        check(NativeOptions_CentrePauseRoot(screen, 999) == 0 && screen->node.x == 5 && NativeOptions_CentrePauseRoot(NULL, 59) == 0,
              "a missing panel or screen moves nothing");
        pause_panel->w = 0;
        check(NativeOptions_CentrePauseRoot(screen, 59) == 0 && screen->node.x == 5, "a panel with no width moves nothing");
        pause_panel->w = 50;
        pause_panel->h = -1;
        check(NativeOptions_CentrePauseRoot(screen, 59) == 0, "a panel with no height moves nothing");
        check(options_centre_offset(284, 88, 0) == 98 && options_centre_offset(222, 84, 0) == 69 &&
                  options_centre_offset(10, 4, 1) == 2,
              "the centre offset is the extent less the size, halved, less the position");
        Cache_FreeMemory(screen);
    }

    /* A block wider than the panel tightens its margin and gap, then squeezes the label column; the value stays put. */
    const OptColumnLayout tight = options_justify_columns(100, 80, 60, 5, 4);
    check(tight.label_x == 2 && tight.label_w == 34 && tight.value_x == 38 && tight.value_x + tight.value_w == 98,
          "a label and value block wider than the panel is tightened and the label column squeezed");
    const OptColumnLayout roomy = options_justify_columns(195, 60, 40, 5, 4);
    check(roomy.label_x == 4 && roomy.label_w == 60 && roomy.value_x == 69 && roomy.value_x + roomy.value_w == 191,
          "a block that fits keeps the margin and gap");

    /* Extreme glyph stress: no list row leaves its panel or draws its label over its value. */
    static const s32 pages[] = {OPT_PAGE_GAME};
    const int saved_glyph = glyph_width;
    MwuiOptions now;
    options_all_off(&now);
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    settings_video_caps(VIDEO_ADVANCED | VIDEO_FRAME_RATE | MWUI_VIDEO_VSYNC | VIDEO_ASPECT_RATIO);
    for (int glyph = 5; glyph <= 12; glyph += 7) {
        glyph_width = glyph;
        int bad = 0, rows = 0;
        for (size_t p = 0; p < sizeof pages / sizeof *pages; ++p) {
            const OptPage *page = page_of(pages[p]);
            open_page(pages[p]);
            OptRoot *root = NativeOptions_PageData(pages[p]);
            OptNode *panel = on_page(page->look->panel);
            if (panel->x < OPT_PANEL_SCREEN_MARGIN || panel->x + panel->w > root->node.w - OPT_PANEL_SCREEN_MARGIN) ++bad;
            for (int i = 0; i < page->row_count - 1; ++i) {
                OptNode *value = on_page(OPT_VALUE_ID + i);
                OptElement *row = row_node(OPT_ROW_ID + i);
                if (!value || value->kind != KIND_TEXT || !row) continue;
                const OptText *caption = caption_of(&row->node);
                if (!caption) continue;
                ++rows;
                const float label_right = caption->node.x + caption->node.w * caption->node.scale_x;
                if (value->x < 0 || value->x + value->w > panel->w || label_right > value->x + 0.5f) {
                    printf("glyph %d page %d row %d: label %d+%d*%g value %d+%d panel %d\n", glyph, (int)pages[p], i,
                           caption->node.x, caption->node.w, caption->node.scale_x, value->x, value->w, panel->w);
                    ++bad;
                }
            }
            close_page(pages[p]);
        }
        check(rows > 3 && !bad, "every list row of every submenu stays inside its panel at any glyph width");
    }
    /* Extreme glyph stress on Bindings: action, primary and secondary columns stay inside panel->w. */
    {
        glyph_width = 11;
        open_page(OPT_PAGE_BINDINGS);
        OptNode *bpanel = on_page(k_main_look.panel);
        int bbad = 0;
        for (int i = 0; i < s_bindings.count; ++i) {
            OptNode *row = on_page(OPT_ROW_ID + BIND_FIRST + i);
            OptText *cap = caption_of(row->kind == KIND_ELEMENT ? row : opt_child(row));
            OptText *p = (OptText *)(void *)on_page(OPT_VALUE_ID + BIND_FIRST + i);
            OptText *s = (OptText *)(void *)on_page(BIND_SECOND_ID + i);
            if (!cap || !p || !s || cap->node.x < 0 || cap->node.x + cap->node.w > p->node.x ||
                p->node.x + p->node.w > s->node.x || s->node.x + s->node.w > bpanel->w) ++bbad;
        }
        check(s_bindings.count > 0 && !bbad, "bindings columns tighten and stay inside the panel under wide glyph stress");
        close_page(OPT_PAGE_BINDINGS);
    }
    glyph_width = saved_glyph;

    /* Panel background gradients are resized by identity (id -1 and fade_id), never by size; decorative gradients stay put. */
    {
        OptRoot *screen = Cache_AllocateMemory(4096);
        page_at = (u8 *)screen;
        add(NULL, KIND_ROOT, 28, sizeof(OptRoot), 0, 0, 284, 222);
        OptNode *panel = add(&screen->node, KIND_GROUP, 940, sizeof(OptNode), 44, 41, 197, 136);
        OptNode *bg = add(panel, KIND_GRADIENT, -1, sizeof(OptGradient), 2, 0, 195, 136);
        OptNode *fade = add(panel, KIND_GRADIENT, 941, sizeof(OptGradient), 2, 0, 195, 136);
        OptNode *accent = add(panel, KIND_GRADIENT, 67, sizeof(OptGradient), 0, 0, 197, 136);
        OptNode *pat = add(panel, KIND_GROUP, 942, sizeof(OptNode), 0, 0, 197, 136);
        for (int sy = 0; sy < 136; sy += OPT_STRIPE_HEIGHT)
            add(pat, KIND_IMAGE, -1, sizeof(OptImage), 0, sy, 197, OPT_STRIPE_HEIGHT);
        OptImage extra[OPT_EXTRA_STRIPES];
        memset(extra, 0, sizeof extra);
        options_fit_panel_pad_bg(panel, pat, extra, 144, OPT_PANEL_PADDING, 941);
        check(panel->h == 160 && bg->h == 160 && fade->h == 160 && accent->h == 136,
              "only anonymous and fade_id gradients grow with the panel, even when width differs from panel->w");
        Cache_FreeMemory(screen);
    }

    /* Vertical budget never shrinks step below slot height. */
    {
        int pad = 0, step = 0;
        options_vertical_budget(222, 12, 13, &pad, &step);
        check(step >= 13 && pad >= OPT_MIN_PANEL_PADDING,
              "vertical budget preserves full row height with zero overlap");
    }
}

/* Rumble Pak notice (Screen 25): every flow that opens it raises the one host drawn notice, and none of them forces a
 * solid backdrop over underlying setup scenes. */
static void rumble_notice_tests(void)
{
    const int saved_glyph = glyph_width;
    const MwuiScreen *rumble_screen = screen_find(GAME_PAGE_RUMBLE_NOTICE);
    const MwuiScreen *pak_menu_screen = screen_find(19);
    const MwuiScreen *pak_dialog_screen = screen_find(29);
    check(rumble_screen && !(rumble_screen->needs & NEEDS_SOLID_BACKDROP),
          "Screen 25 leaves underlying Multiplayer and Trials 3D setup previews uncovered");
    check(pak_menu_screen && !(pak_menu_screen->needs & NEEDS_SOLID_BACKDROP) &&
              pak_dialog_screen && !(pak_dialog_screen->needs & NEEDS_SOLID_BACKDROP),
          "Controller Pak screens 19 and 29 keep standard UI backdrop flags");
    check(!NativeOptions_IsPage(GAME_PAGE_RUMBLE_NOTICE) && NativeOptions_Gateway(GAME_PAGE_RUMBLE_NOTICE) == GAME_PAGE_RUMBLE_NOTICE &&
              !NativeOptions_IsPage(19) && NativeOptions_Gateway(19) == 19 &&
              !NativeOptions_IsPage(29) && NativeOptions_Gateway(29) == 29,
          "Rumble Pak notice and Controller Pak screens stay native game screens without gateway rerouting");
    /* With no notice up, a tick and a release are no-ops and touch no scene. */
    native_ui_scene_clear();
    NativeOptions_StepRumbleNotice();
    NativeOptions_ReleaseRumbleNotice();
    check(!native_ui_scene_active(), "a tick and a release with no notice up do nothing");
    /* Screen 25 in any flow (Quickmatch, Trials, Multiplayer) is a declarative scene the host draws: it reads no archive
     * page, builds no panel, fade or flicker widget, takes the cartridge's lines out of the guest's draw and hands their
     * words to the engine. */
    {
        OptRoot *root = Node_ReadArchiveEntryCopy(GAME_PAGE_RUMBLE_NOTICE);
        const int before = blocks;
        reads = 0;
        owner = GAME_PAGE_RUMBLE_NOTICE;
        gateway_root = root;
        fade_frame = fade_item = flicker_group = flicker_alpha = 0;
        fade.mode = 0;
        native_ui_scene_clear();
        const int sounds_before = sfx_count;
        NativeOptions_LayoutRumbleNotice(root);
        check(sfx_count == sounds_before + 1 && sfx_trace[sfx_count - 1] == 3703, "the notice opens with the cartridge's open sound 3703");
        check(s_rumble_notice.transition.state == MWUI_OPENING && s_rumble_notice.transition.x == 0.0f,
              "the notice panel starts opening from no width");
        for (int tick = 0; tick < MWUI_OPEN_TICKS; tick++) NativeOptions_StepRumbleNotice();
        check(s_rumble_notice.transition.state == MWUI_OPEN && s_rumble_notice.transition.x == 1.0f &&
                  s_rumble_notice.transition.y == 1.0f,
              "seven menu ticks open the notice panel on the cartridge's curve");
        check(reads == 0 && blocks == before, "the notice reads no archive page and keeps no block");
        check(root->node.id == GAME_PAGE_RUMBLE_NOTICE, "the screen stays Screen 25");
        check(fade_frame == 0 && flicker_group == 0 && fade.mode == 0, "the notice creates no fade or flicker widget");
        int groups = 0, gradients = 0;
        for (OptNode *child = root->node.child; child; child = child->next) {
            groups += child->kind == KIND_GROUP;
            gradients += child->kind == KIND_GRADIENT;
        }
        check(groups == 0 && gradients == 0, "the cartridge's lines left the guest's draw and no backdrop node came");
        check(native_ui_scene_active(), "the engine holds the notice scene");
        check(s_rumble_notice.root.child_count == 7 && s_rumble_notice.root.id == MWUI_NOTICE_SCREEN,
              "the notice is Screen 25 with the cartridge's seven lines");
        check(notice_text(NULL, "notice.line0") != NULL && notice_text(NULL, "notice.line6") != NULL &&
                  notice_text(NULL, "notice.line7") == NULL && notice_text(NULL, "other") == NULL,
              "the notice answers the words of its seven lines and no other key");
        OptNode *confirm = find(root->node.child, 318);
        check(confirm && confirm->parent == &root->node, "the confirm element stays Screen 25's");
        NativeOptions_ReleaseRumbleNotice();
        check(!native_ui_scene_active() && blocks == before, "the release takes the scene down and frees nothing");
        NativeOptions_ReleaseRumbleNotice();
        check(!native_ui_scene_active(), "a second release is a no-op");
        gateway_root = NULL;
        Cache_FreeMemory(root);
    }
    /* All five carts lay the notice out the same way: it never needs a cart's page 4 ids. */
    {
        static const char *const carts[] = {"us-rev1", "us", "eu", "de", "eu-x"};
        for (size_t c = 0; c < sizeof carts / sizeof carts[0]; ++c) {
            run_cart(carts[c]);
            OptRoot *root = Node_ReadArchiveEntryCopy(GAME_PAGE_RUMBLE_NOTICE);
            owner = GAME_PAGE_RUMBLE_NOTICE;
            gateway_root = root;
            reads = 0;
            NativeOptions_LayoutRumbleNotice(root);
            check(reads == 0 && native_ui_scene_active() && s_rumble_notice.root.child_count == 7,
                  "Screen 25 lays out the same on each cart and reads no archive page");
            NativeOptions_ReleaseRumbleNotice();
            check(!native_ui_scene_active(), "each cart's Screen 25 release takes the scene down");
            gateway_root = NULL;
            Cache_FreeMemory(root);
        }
        run_cart("us");
    }
    glyph_width = saved_glyph;
}

/* Compact submenu transition state: compact parent re-opens its closed fade when its child releases,
 * and Screen 22 submenu slide state tracks 4 frames out and single-shot slide-in return. */
static void options_submenu_transition_tests(void)
{
    int target = 0;

    /* 1. Compact parent (Control Options) -> child (Edit Bindings) -> Back re-opens parent fade. */
    stack_is(2, 1, GAME_PAGE_TAB_OPTIONS, 0, 0);
    open_page(OPT_PAGE_CONTROL);
    OptRoot *ctrl_root = NativeOptions_PageData(OPT_PAGE_CONTROL);
    OptLive *ctrl_live = &s_live[page_of(OPT_PAGE_CONTROL) - k_pages];
    check((ctrl_root->node.flags & NODE_OVERLAY) && ctrl_live->host && native_ui_scene_active() &&
              ctrl_live->view.state == MWUI_OPENING,
          "pause Control Options is a host scene that starts opening");
    host_opens();
    stack_is(3, 1, GAME_PAGE_TAB_OPTIONS, OPT_PAGE_CONTROL, 0);
    focused = OPT_ROW_ID; /* open first child */
    send(OPT_PAGE_CONTROL, ctrl_root, EVENT_ACCEPT);
    check(ctrl_live->view.state == MWUI_CLOSING, "entering a child from pause Control Options closes its panel");
    host_closes();
    check(switches == 1, "Control Options switches after its panel closes");
    open_page(OPT_PAGE_BINDINGS);
    check(!(ctrl_root->node.flags & NODE_VISIBLE) && ctrl_live->host_down && s_host.live == NULL,
          "compact child hides its parent and takes its scene down while open");
    close_page(OPT_PAGE_BINDINGS);
    check((ctrl_root->node.flags & NODE_VISIBLE) && !ctrl_live->host_down && s_host.live == ctrl_live,
          "closing a compact child restores its parent and brings its scene back");

    /* 2. A confirm modal over the open parent takes the parent's scene down and gives it back. */
    ctrl_live->view.state = MWUI_OPEN;
    ctrl_live->view.x = ctrl_live->view.y = 1.0f;
    stack_is(3, 1, GAME_PAGE_TAB_OPTIONS, OPT_PAGE_CONTROL, 0); /* the asking page is the open screen as the question opens */
    open_page(OPT_PAGE_BINDINGS_RESET);
    check(native_ui_scene_active() && s_confirm.live != NULL && ctrl_live->host_down,
          "compact confirm dialog is a host scene over the parent's scene");
    close_page(OPT_PAGE_BINDINGS_RESET);
    check(s_confirm.live == NULL && !ctrl_live->host_down && s_host.live == ctrl_live &&
              (ctrl_root->node.flags & NODE_VISIBLE) && ctrl_live->view.state == MWUI_OPEN,
          "closing a confirm modal over an open parent brings the parent's scene back, still open");
    close_page(OPT_PAGE_CONTROL);

    /* 3. TAB metallic console submenu slide state machine and focus preservation. */
    NativeOptions_ResetTabSubmenuTransition();
    check(!NativeOptions_TabSubmenuTransitionActive(), "TAB submenu transition starts idle");
    check(NativeOptions_IsTabSubmenuTransition(OPT_PAGE_VIDEO) &&
              NativeOptions_IsTabSubmenuTransition(OPT_PAGE_SOUND) &&
              NativeOptions_IsTabSubmenuTransition(GAME_PAGE_SOUND) &&
              NativeOptions_IsTabSubmenuTransition(OPT_PAGE_GAME) &&
              NativeOptions_IsTabSubmenuTransition(12) &&
              !NativeOptions_IsTabSubmenuTransition(13),
          "all four Pause Options submenus (Video, Sound, Control, Game) use the unified TAB slide transition");
    check(!NativeOptions_BeginTabSubmenuTransition(13, 1), "Screen 13 does not start a tab slide");
    check(!NativeOptions_BeginTabSubmenuTransition(OPT_PAGE_VIDEO, 0), "missing tab widgets skip tab slide");
    check(NativeOptions_TabSubmenuReturnFocus(893) == 893, "unset submenu focus falls back cleanly to GO BACK");
    NativeOptions_NoteTabSubmenuFocus(888);
    NativeOptions_NoteTabSubmenuFocus(893); /* drift must not overwrite the activated row */
    check(NativeOptions_BeginTabSubmenuTransition(OPT_PAGE_VIDEO, 1) && NativeOptions_TabSubmenuTransitionActive(),
          "Video Options starts a 4-frame tab slide-out");
    for (int step_i = 0; step_i < 3; ++step_i) {
        check(!NativeOptions_StepTabSubmenuTransition(&target) && NativeOptions_TabSubmenuTransitionActive(),
              "slide-out runs for 3 intermediate frames before switching");
    }
    check(NativeOptions_StepTabSubmenuTransition(&target) && target == OPT_PAGE_VIDEO &&
              !NativeOptions_TabSubmenuTransitionActive(),
          "4th slide-out frame completes and emits OPT_PAGE_VIDEO");
    check(NativeOptions_TakeTabSubmenuReturn(1) == 1 && NativeOptions_TakeTabSubmenuReturn(1) == 0,
          "return consumes the slide-in trigger once");
    check(NativeOptions_TabSubmenuReturnFocus(893) == 888 && NativeOptions_TabSubmenuReturnFocus(893) == 893,
          "return focus restores the exited VIDEO OPTIONS row once, then falls back cleanly");
    NativeOptions_NoteTabSubmenuFocus(887);
    check(NativeOptions_BeginTabSubmenuTransition(GAME_PAGE_SOUND, 1), "Sound Options (Screen 6) starts a slide-out");
    for (int step_i = 0; step_i < 4; ++step_i) (void)NativeOptions_StepTabSubmenuTransition(&target);
    check(target == GAME_PAGE_SOUND && NativeOptions_TakeTabSubmenuReturn(1) == 1 &&
              NativeOptions_TabSubmenuReturnFocus(893) == 887,
          "Sound Options completes the 4-frame slide-out, slides back in, and restores row 887 focus");
    NativeOptions_NoteTabSubmenuFocus(885);
    check(NativeOptions_BeginTabSubmenuTransition(OPT_PAGE_GAME, 1), "Game Options starts a slide-out");
    NativeOptions_ResetTabSubmenuTransition();
    check(!NativeOptions_TabSubmenuTransitionActive() && NativeOptions_TakeTabSubmenuReturn(1) == 0 &&
              NativeOptions_TabSubmenuReturnFocus(893) == 893,
          "reset clears active slide state and saved return focus");
    /* Screen 6 (Sound Options) takes NODE_OVERLAY when opened over a pause gateway so SM_XLATE keeps Screen 22 alive
     * and preserves its exited row focus, and clears NODE_OVERLAY when opened from Main Menu Options. */
    {
        OptRoot sound_root;
        memset(&sound_root, 0, sizeof sound_root);
        sound_root.node.flags = NODE_VISIBLE | 4;
        stack_is(2, 1, GAME_PAGE_TAB_OPTIONS, 0, 0);
        NativeOptions_ConfigureAcquiredScreen(GAME_PAGE_SOUND, &sound_root);
        check((sound_root.node.flags & NODE_OVERLAY) != 0,
              "Screen 6 sets NODE_OVERLAY when opened from Screen 22");
        stack_is(2, 3, OPT_PAGE_ROOT, 0, 0);
        NativeOptions_ConfigureAcquiredScreen(GAME_PAGE_SOUND, &sound_root);
        check((sound_root.node.flags & NODE_OVERLAY) == 0,
              "Screen 6 clears NODE_OVERLAY when reused from Main Menu Options");
        stack_is(2, 10, GAME_PAGE_COMPACT_OPTIONS, 0, 0);
        NativeOptions_ConfigureAcquiredScreen(GAME_PAGE_SOUND, &sound_root);
        check((sound_root.node.flags & NODE_OVERLAY) != 0,
              "Screen 6 sets NODE_OVERLAY when opened from Compact Options (Screen 11)");
        sound_root.node.flags = NODE_VISIBLE | 4;
        stack_is(2, 1, GAME_PAGE_TAB_OPTIONS, 0, 0);
        NativeOptions_ConfigureAcquiredScreen(GAME_PAGE_TAB_OPTIONS, &sound_root);
        check((sound_root.node.flags & NODE_OVERLAY) == 0,
              "non-Sound archive screens keep their archive flags unchanged");
        stack_is(1, 1, 0, 0, 0);
    }
    /* Non-text Screen 22 upper-left inset placeholder is hidden cleanly so zero stray dots render. */
    {
        OptRoot *screen = cart_screen(GAME_PAGE_TAB_OPTIONS, 16384);
        const OptGatewayIds *g = k_carts[0].tab;
        OptNode *panel = add(&screen->node, KIND_GROUP, 9000, sizeof(OptNode), 93, 55, 180, 131);
        OptElement *r0 = add_row(panel, g->sound, 0, 45, 0, 0);
        OptElement *r1 = add_row(panel, g->control, 15, 44, 0, 0);
        OptElement *r2 = add_row(panel, g->blood, 31, 50, g->blood_value, 0);
        OptElement *r3 = add_row(panel, g->video, 45, 19, g->video_value, 0);
        add_row(panel, g->gamma, 60, 21, 0, 0);
        add_row(panel, g->bot, 74, 35, 0, 0);
        add_row(panel, g->back, 93, 63, 0, 0);
        add_row(panel, g->skip, 106, 72, 0, 0);
        add_row(panel, g->quit, 119, 68, 0, 0);
        r0->node.w = r1->node.w = r2->node.w = r3->node.w = 180;
        r0->node.h = r1->node.h = r2->node.h = r3->node.h = 12;
        OptNode *non_text_hdr = add(&screen->node, KIND_GROUP, g->header, sizeof(OptNode), 18, 28, 67, 42);
        OptNode *grad = add(non_text_hdr, KIND_GRADIENT, -1, sizeof(OptGradient), 0, 0, 67, 42);
        game_wraps_button(g->sound);
        NativeOptions_WrapGatewayRows(GAME_PAGE_TAB_OPTIONS);
        check(!(non_text_hdr->flags & NODE_VISIBLE) && !(grad->flags & NODE_VISIBLE),
              "a non-text Screen 22 header placeholder is hidden cleanly");
        cart_screen_free(screen);
    }
    check(blocks == 0, "transition tests release all blocks");
}

static void long_name_layout_tests(void)
{
    static const char *const forty_eight = "LLVMpipe (LLVM 17.0.6, 256 bits) Mesa Software 0";
    MwuiOptions now;
    OutputTopology topology = {0};
    topology.monitors = 2;
    topology.primary_monitor = 0;
    topology.monitor_select = 1;
    topology.renderers = (1u << N64C_RENDERER_OPENGL) | (1u << RENDERER_VULKAN);
    topology.adapters = 2;
    topology.audio_devices = 2;
    for (int i = 0; i < 2; ++i) {
        snprintf(topology.monitor[i], sizeof topology.monitor[i], "%s", forty_eight);
        snprintf(topology.adapter[i], sizeof topology.adapter[i], "%s", forty_eight);
        snprintf(topology.audio_device[i], sizeof topology.audio_device[i], "%s", forty_eight);
    }
    check(strlen(forty_eight) == 48, "the stress name is 48 characters");
    options_all_off(&now);
    menu_configure(&now, 0, &(PresentationCaps){1, 1, 60, 0});
    settings_video_caps(VIDEO_ADVANCED | VIDEO_FRAME_RATE | MWUI_VIDEO_VSYNC | VIDEO_ASPECT_RATIO);
    settings_output_topology(&topology);

    char label[OPT_OUTPUT_LABEL];
    options_output_label(label, sizeof label, "1: ", forty_eight);
    check(strlen(label) == OPT_OUTPUT_SHOWN && !strcmp(label + OPT_OUTPUT_SHOWN - 3, "..."),
          "a long output name is cut to the shown width and ends in an ellipsis");
    options_output_label(label, sizeof label, "", "Short Name");
    check(!strcmp(label, "SHORT NAME"), "a short output name is only capitalised");
    options_output_label(label, 6, "", forty_eight);
    check(strlen(label) <= 5, "a small buffer still ends the label");

    const OptColumnLayout huge = options_justify_columns(200, 80, 600, 5, 4);
    check(huge.label_x >= 2 && huge.label_w >= 200 / 4 && huge.value_x + huge.value_w <= 200 - 2 &&
              huge.label_x + huge.label_w <= huge.value_x,
          "a value wider than the panel never crushes the label nor leaves the right margin");

    /* Leave the topology as Sound Options left it, so the page layout tests after this one see their usual names. */
    OutputTopology calm = {0};
    calm.audio_devices = 2;
    snprintf(calm.audio_device[0], sizeof calm.audio_device[0], "Studio Speakers");
    snprintf(calm.audio_device[1], sizeof calm.audio_device[1], "USB Headset");
    settings_output_topology(&calm);
}

/* Go Back and B leave a page only once every change it asked is answered, the moves that waited behind one included,
 * and a mod choice is saved. The game's own settings the host archived go back into the game. */
static void go_back_commit_tests(void)
{
    MwuiOptions options;
    options_default(&options);
    menu_configure(&options, 0, &(PresentationCaps){0});
    controller_mode = bot_seats[7] = 0;
    blood_color = two_player_layout = 0;
    stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_GAME, 0);
    open_page(OPT_PAGE_GAME);
    player_moves(list_at(0), 1);
    player_moves(list_at(1), 1);
    send(OPT_PAGE_GAME, NativeOptions_PageData(OPT_PAGE_GAME), EVENT_BACK);
    fade.mode = FADE_CLOSED;
    frame();
    check(returns == 0 && blood_color == 1 && two_player_layout == 0,
          "B waits for the Blood Color request the host has not answered");
    check(native_menu_take(&options) == DO_GAME_SETTINGS, "the host answers Blood Color");
    frame();
    check(returns == 0 && two_player_layout == 1,
          "the 2 Player Layout move that waited is asked before the page leaves, never dropped");
    check(native_menu_take(&options) == DO_GAME_SETTINGS &&
              host.stored.game.value[GAME_BLOOD_COLOR] == 1 &&
              host.stored.game.value[N64C_GAME_TWO_PLAYER_LAYOUT] == 1,
          "the host keeps both changes the player made before B");
    commit_host.hold = true;
    const int commits = commit_host.commits;
    frame();
    check(returns == 0 && commit_host.commits == commits + 1,
          "once every change is answered B asks the window thread to save the staged changes");
    frame();
    check(returns == 0 && commit_host.commits == commits + 1, "B waits for the save and asks it once");
    commit_host.hold = false;
    commit_host.answer = ASK_APPLIED;
    frame();
    check(returns == 1, "B leaves once the staged changes are saved");
    close_page(OPT_PAGE_GAME);

    /* A page opened over another stages; leaving it for another page saves nothing. */
    const int stages = commit_host.stages;
    stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_SOUND, 0);
    open_page(OPT_PAGE_SOUND);
    check(commit_host.stages == stages + 1, "a page that opens stages its changes");
    focused = OPT_ROW_ID + SOUND_OUTPUT;
    send(OPT_PAGE_SOUND, NativeOptions_PageData(OPT_PAGE_SOUND), EVENT_ACCEPT);
    fade.mode = FADE_CLOSED;
    frame();
    check(switches == 1 && commit_host.commits == commits + 1, "AUDIO OUTPUT > opens its page without a save");
    close_page(OPT_PAGE_SOUND);

    open_page(OPT_PAGE_GAME);
    mod_saving = true;
    focused = 80;
    send(OPT_PAGE_GAME, NativeOptions_PageData(OPT_PAGE_GAME), EVENT_ACCEPT);
    fade.mode = FADE_CLOSED;
    frame();
    check(returns == 0, "GO BACK waits while a mod choice is not saved yet");
    check(!(((OptRoot *)NativeOptions_PageData(OPT_PAGE_GAME))->node.flags & NODE_VISIBLE),
          "the faded out page shows none of its rows over the screen it returns to while it waits");
    mod_saving = false;
    frame();
    check(returns == 1, "GO BACK leaves once the mod choice is saved");
    close_page(OPT_PAGE_GAME);
    check(blocks == 0, "the Game Options page frees its rows after Go Back");

    options.game = (GameSettings){{40, 50, 2, 1}, (1u << GAME_SETTINGS) - 1};
    menu_configure(&options, 0, &(PresentationCaps){0});
    volume[0] = volume[1] = blood_color = two_player_layout = 0;
    NativeOptions_RestoreGameSettings();
    check(volume[0] == 40 && volume[1] == 50 && blood_color == 2 && two_player_layout == 1,
          "the host's archived Music, Sound, Blood Color and 2 Player Layout go back into the game");
    options.game.chosen = 1u << GAME_BLOOD_COLOR;
    menu_configure(&options, 0, &(PresentationCaps){0});
    volume[0] = 7;
    blood_color = 0;
    NativeOptions_RestoreGameSettings();
    check(volume[0] == 7 && blood_color == 2, "a setting the player never chose keeps the game's own value");
}

/* The text GO BACK shows on the open page. */
/* Whether a page's panel is hidden: a guest page's panel node is not visible, a host page's scene is not the one up. */
static int panel_hidden(s32 page)
{
    const OptPage *p = page_of(page);
    OptLive *live = p ? &s_live[p - k_pages] : NULL;
    if (live && live->host) return s_host.live != live;
    OptNode *panel = on_page(k_main_look.panel);
    return panel && !(panel->flags & NODE_VISIBLE);
}

/* Whether a page is opening again: a guest page's fade is, or a host page's view is. */
static int page_opening(s32 page)
{
    const OptPage *p = page_of(page);
    const OptLive *live = p ? &s_live[p - k_pages] : NULL;
    /* A host page's view has run on with the frames of the question that lay over it, so opening or open with its scene up. */
    if (live && live->host)
        return s_host.live == live && (live->view.state == MWUI_OPENING || live->view.state == MWUI_OPEN);
    return fade.mode == FADE_OPENING;
}

static const char *back_text(void)
{
    const OptPage *open = page_of(owner);
    if (open && s_live[open - k_pages].host && s_live[open - k_pages].uses > 0) /* a host page's words are its scene's */
        return host_text(&s_live[open - k_pages], "row.back");
    OptText *caption = row_caption(on_page(k_main_look.back));
    return caption && caption->text ? (const char *)caption->text : "";
}

/* Takes of the window thread (the host answers what the page asked), each followed by a frame of the page. */
static void take_frame(MwuiOptions *now)
{
    for (int i = 0; i < 4; ++i) {
        (void)menu_take(now);
        frame();
    }
}

/* The asking page stays under APPLY CHANGES?: the confirmation opens over it, answers, and the asking page goes on. */
static void apply_changes_answer(s32 page, int row, int event)
{
    const int asked_returns = returns;
    /* The switch acquires the confirmation while the asking page is still the open screen, as the game's does. */
    stack_is(3, 3, OPT_PAGE_ROOT, page, 0);
    open_page(OPT_PAGE_APPLY_CHANGES);
    stack_is(4, 3, OPT_PAGE_ROOT, page, OPT_PAGE_APPLY_CHANGES);
    binding_input(row, event);
    confirm_closes();
    check(returns == 1, "the APPLY CHANGES? confirmation returns to the page that asked it");
    close_page(OPT_PAGE_APPLY_CHANGES);
    stack_is(3, 3, OPT_PAGE_ROOT, page, 0);
    owner = page;
    returns = asked_returns;
}

/* APPLY CHANGES? opens and closes as every page does: the panel's fade with its one opening sound, then the closing
 * fade with its one closing sound before the answer is given. A second press while it closes is ignored. The panel it hid
 * is let go when the game frees the page that asked, so nothing is written to freed nodes. The page that asked is made
 * again silent under YES and NO (it leaves at once) and opens with its one sound under B. */
static void apply_changes_sfx_tests(void)
{
    MwuiOptions options;
    options_default(&options);
    menu_configure(&options, 0, &(PresentationCaps){0});
    s_session.open = 0;
    commit_host.hold = false;
    commit_host.dirty = 0;
    static const int answers[] = {CONFIRM_ANSWER_YES, CONFIRM_ANSWER_NO, CONFIRM_ANSWER_BACK};
    for (size_t a = 0; a < sizeof answers / sizeof *answers; ++a) {
        const int answer = answers[a];
        const int row = answer == CONFIRM_ANSWER_YES ? CONFIRM_YES : CONFIRM_NO;
        const int event = answer == CONFIRM_ANSWER_BACK ? EVENT_BACK : EVENT_ACCEPT;
        stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_GAME, 0);
        open_page(OPT_PAGE_GAME);
        commit_host.dirty = 1;
        take_frame(&options);
        send(OPT_PAGE_GAME, NativeOptions_PageData(OPT_PAGE_GAME), EVENT_BACK);
        fade.mode = FADE_CLOSED;
        take_frame(&options);
        check(switches == 1 && switch_asked == OPT_PAGE_APPLY_CHANGES, "a dirty B asks APPLY CHANGES?");

        /* The game opens the question while the asking page is still open, then frees the asking page. */
        const OptLive *asker = &s_live[page_of(OPT_PAGE_GAME) - k_pages];
        const OptLive *ask = &s_live[page_of(OPT_PAGE_APPLY_CHANGES) - k_pages];
        sfx_count = 0;
        open_page(OPT_PAGE_APPLY_CHANGES);
        check(sfx_count == 1 && sfx_trace[0] == 3703 && s_confirm.live == ask,
              "APPLY CHANGES? opens with its panel and the one opening sound of every page");
        check(native_ui_scene_active() && s_confirm.transition.state == MWUI_OPENING,
              "its panel opens on the cartridge's curve");
        check(ask->hidden_parent != NULL && ask->hidden_owner == asker && !(ask->hidden_parent->flags & NODE_VISIBLE),
              "it hides the panel of the page that asked");
        close_page(OPT_PAGE_GAME);
        check(ask->hidden_parent == NULL && ask->hidden_owner == NULL,
              "it lets go of the hidden panel when the game frees the page that asked");

        owner = OPT_PAGE_APPLY_CHANGES;
        stack_is(4, 3, OPT_PAGE_ROOT, OPT_PAGE_GAME, OPT_PAGE_APPLY_CHANGES);
        for (int tick = 0; tick < MWUI_OPEN_TICKS; tick++) frame(); /* the panel opens fully on the seven ticks of the curve */
        check(s_confirm.transition.state == MWUI_OPEN, "seven frames open the confirmation panel");
        sfx_count = 0;
        returns = 0;
        binding_input(row, event);
        check(s_confirm.transition.state == MWUI_CLOSING && sfx_count == 1 && sfx_trace[0] == 3702 && returns == 0,
              "the answer starts the closing curve with its one closing sound and returns nothing yet");
        binding_input(row, event);
        binding_input(CONFIRM_YES, EVENT_ACCEPT);
        binding_input(CONFIRM_NO, EVENT_BACK);
        frame();
        check(sfx_count == 1 && returns == 0, "a press while it closes is ignored and it waits for the curve");
        for (int tick = 1; tick < MWUI_CLOSE_TICKS; tick++) frame();
        check(returns == 1 && sfx_count == 1, "it returns once the curve has closed, with no other sound");
        close_page(OPT_PAGE_APPLY_CHANGES);

        stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_GAME, 0);
        sfx_count = 0;
        open_page(OPT_PAGE_GAME);
        if (answer == CONFIRM_ANSWER_BACK) {
            check(sfx_count == 1 && sfx_trace[0] == 3703, "the page asked again after B opens with its one opening sound");
            commit_host.dirty = 0;
            take_frame(&options);
            send(OPT_PAGE_GAME, NativeOptions_PageData(OPT_PAGE_GAME), EVENT_BACK);
            fade.mode = FADE_CLOSED;
            take_frame(&options);
        } else {
            check(sfx_count == 0, "the page asked again under YES or NO makes no sound of its own");
            take_frame(&options);
            check(returns == 1 && sfx_count == 0, "and it leaves for the parent menu with none");
        }
        close_page(OPT_PAGE_GAME);
        commit_host.dirty = 0;
    }
}

/* Every Options page shares one dirty and APPLY CHANGES? flow (the Options session of menu.h): GO BACK shows an
 * asterisk while the settings differ from the saved ones, Go Back with none leaves with a commit that writes nothing,
 * and Go Back with some asks APPLY CHANGES? on the standard confirmation page: B keeps the page, NO discards and puts the
 * game's own record back, and YES commits. */
static void apply_changes_tests(void)
{
    MwuiOptions options;
    options_default(&options);
    menu_configure(&options, 0, &(PresentationCaps){0});
    s_session.open = 0;
    commit_host.hold = false;
    commit_host.dirty = 0;
    static const s32 pages[] = {OPT_PAGE_VIDEO, OPT_PAGE_SOUND, OPT_PAGE_SOUND_OUTPUT, OPT_PAGE_GAME};
    for (size_t p = 0; p < sizeof pages / sizeof *pages; ++p) {
        const s32 page = pages[p];
        stack_is(3, 3, OPT_PAGE_ROOT, page, 0);
        open_page(page);
        take_frame(&options);
        check(!strcmp(back_text(), "GO BACK"), "GO BACK shows no asterisk while nothing differs from the saved settings");
        commit_host.dirty = 1;
        take_frame(&options);
        check(!strcmp(back_text(), "GO BACK*"), "GO BACK shows an asterisk once a setting differs from the saved one");
        commit_host.dirty = 0;
        take_frame(&options);
        check(!strcmp(back_text(), "GO BACK"), "the asterisk goes once the settings are the saved ones again");

        int commits = commit_host.commits, discards = commit_host.discards;
        send(page, NativeOptions_PageData(page), EVENT_BACK);
        fade.mode = FADE_CLOSED;
        take_frame(&options);
        check(returns == 1 && switches == 0 && commit_host.commits == commits + 1 && commit_host.discards == discards,
              "B with nothing changed leaves at once with a commit that writes nothing and no question");
        close_page(page);

        stack_is(3, 3, OPT_PAGE_ROOT, page, 0);
        volume[0] = 90; /* the game's own record as the session starts */
        open_page(page);
        commit_host.dirty = 1;
        take_frame(&options);
        if (page == OPT_PAGE_GAME) volume[0] = 30; /* the game's own record changed behind the page */
        focused = k_main_look.back;
        send(page, NativeOptions_PageData(page), EVENT_ACCEPT);
        fade.mode = FADE_CLOSED;
        take_frame(&options);
        check(returns == 0 && switches == 1 && switch_asked == OPT_PAGE_APPLY_CHANGES && commit_host.commits == commits + 1,
              "GO BACK with a change asks APPLY CHANGES? and stays, with nothing saved");
        stack_is(4, 3, OPT_PAGE_ROOT, page, OPT_PAGE_APPLY_CHANGES);
        open_page(OPT_PAGE_APPLY_CHANGES);
        {
            /* The question is a host scene: a panel of the prompt, YES and NO at the Main Menu's width, focused on NO,
             * opening on the cartridge's curve with its sound, and no guest node of its own to draw. */
            check(s_confirm.live != NULL && !strcmp(confirm_text(NULL, "confirm.prompt"), "APPLY CHANGES?") &&
                      !strcmp(confirm_text(NULL, "confirm.yes"), "YES") && !strcmp(confirm_text(NULL, "confirm.no"), "NO") &&
                      confirm_text(NULL, "other") == NULL && native_ui_scene_focus() == CONFIRM_NO,
                  "APPLY CHANGES? is the host confirmation panel with YES and NO, focused on NO");
            check(s_confirm.root.kind == MWUI_PANEL && s_confirm.root.min_w == MAIN_PANEL_WIDTH &&
                      s_confirm.root.child_count == 3 && s_confirm.rows[1].id == CONFIRM_YES &&
                      s_confirm.rows[2].id == CONFIRM_NO && s_confirm.transition.state == MWUI_OPENING,
                  "APPLY CHANGES? is a Main Menu wide panel of the prompt, YES and NO that is opening");
            check(!on_page(k_main_look.panel) && !on_page(CONFIRM_YES), "the question has no guest nodes of its own");
        }
        close_page(OPT_PAGE_APPLY_CHANGES);
        apply_changes_answer(page, CONFIRM_YES, EVENT_BACK);
        take_frame(&options);
        check(returns == 0 && page_opening(page) && commit_host.commits == commits + 1 &&
                  commit_host.discards == discards && !strcmp(back_text(), "GO BACK*"),
              "B on APPLY CHANGES? opens the page again with its change and GO BACK*");

        switches = 0;
        send(page, NativeOptions_PageData(page), EVENT_BACK);
        fade.mode = FADE_CLOSED;
        take_frame(&options);
        check(switches == 1 && switch_asked == OPT_PAGE_APPLY_CHANGES, "B with the change asks APPLY CHANGES? again");
        apply_changes_answer(page, CONFIRM_NO, EVENT_ACCEPT);
        check(panel_hidden(page), "NO keeps the dirty page's panel hidden once APPLY CHANGES? closes");
        take_frame(&options);
        check(returns == 1 && commit_host.discards == discards + 1 && commit_host.commits == commits + 1 && volume[0] == 90 &&
                  panel_hidden(page),
              "NO discards the changes, puts the game's own record back and goes straight to the parent menu");
        close_page(page);

        stack_is(3, 3, OPT_PAGE_ROOT, page, 0);
        open_page(page);
        commit_host.dirty = 1;
        take_frame(&options);
        send(page, NativeOptions_PageData(page), EVENT_BACK);
        fade.mode = FADE_CLOSED;
        take_frame(&options);
        commit_host.hold = true;
        apply_changes_answer(page, CONFIRM_YES, EVENT_ACCEPT);
        take_frame(&options);
        check(returns == 0 && commit_host.commits == commits + 2, "YES commits the changes and waits for the save");
        commit_host.hold = false;
        commit_host.answer = ASK_APPLIED;
        commit_host.dirty = 0;
        take_frame(&options);
        check(returns == 1, "YES leaves once the save is on the disk");
        close_page(page);
    }

    /* The game replaces the asking page while APPLY CHANGES? is open and makes it again when the question closes. NO
     * and YES then take the page made again on its way out. B leaves it open with its change. */
    static const int answers[] = {CONFIRM_ANSWER_NO, CONFIRM_ANSWER_YES, CONFIRM_ANSWER_BACK};
    for (size_t a = 0; a < sizeof answers / sizeof *answers; ++a) {
        const int commits = commit_host.commits, discards = commit_host.discards;
        stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_SOUND, 0);
        open_page(OPT_PAGE_SOUND);
        commit_host.dirty = 1;
        take_frame(&options);
        send(OPT_PAGE_SOUND, NativeOptions_PageData(OPT_PAGE_SOUND), EVENT_BACK);
        fade.mode = FADE_CLOSED;
        take_frame(&options);
        check(switches == 1 && switch_asked == OPT_PAGE_APPLY_CHANGES, "B with a change asks APPLY CHANGES?");
        close_page(OPT_PAGE_SOUND);
        apply_changes_answer(OPT_PAGE_SOUND,
                             answers[a] == CONFIRM_ANSWER_YES ? CONFIRM_YES : CONFIRM_NO,
                             answers[a] == CONFIRM_ANSWER_BACK ? EVENT_BACK : EVENT_ACCEPT);
        stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_SOUND, 0);
        open_page(OPT_PAGE_SOUND);
        if (answers[a] == CONFIRM_ANSWER_BACK) {
            take_frame(&options);
            check(returns == 0 && fade.mode != FADE_CLOSING && commit_host.commits == commits &&
                      commit_host.discards == discards && !strcmp(back_text(), "GO BACK*"),
                  "the page made again after B on APPLY CHANGES? stays open with its change");
            commit_host.dirty = 0;
            take_frame(&options);
            send(OPT_PAGE_SOUND, NativeOptions_PageData(OPT_PAGE_SOUND), EVENT_BACK);
            fade.mode = FADE_CLOSED;
            take_frame(&options);
        } else if (answers[a] == CONFIRM_ANSWER_NO) {
            /* NO never shows the dirty page again: it stays hidden, discards and goes straight to the parent menu
             * with no fade of its own to wait for. */
            check(panel_hidden(OPT_PAGE_SOUND), "the page made again under NO keeps its panel hidden");
            take_frame(&options);
            check(returns == 1 && commit_host.discards == discards + 1 && commit_host.commits == commits &&
                      panel_hidden(OPT_PAGE_SOUND),
                  "the page made again under NO discards and goes straight to the parent menu");
        } else {
            /* Recreated under YES stays hidden with no fade widget (no double sound or close animation). */
            check(panel_hidden(OPT_PAGE_SOUND) && s_live[page_of(OPT_PAGE_SOUND) - k_pages].fade == NULL,
                  "the page made again under YES stays hidden with no extra fade or sound");
            take_frame(&options);
            check(returns == 1 && commit_host.commits == commits + 1,
                  "the page made again under YES commits and returns straight to the parent menu");
        }
        close_page(OPT_PAGE_SOUND);
        commit_host.dirty = 0;
    }

    /* Overlay (Pause) APPLY CHANGES? on YES, NO, and B: never sticks closing=1 / PointerFocusLocked=1 and never replays
     * extra opening fades on YES or NO. */
    for (size_t a = 0; a < sizeof answers / sizeof *answers; ++a) {
        const int commits = commit_host.commits, discards = commit_host.discards;
        stack_is(2, 1, GAME_PAGE_TAB_OPTIONS, 0, 0);
        open_page(OPT_PAGE_GAME);
        stack_is(3, 1, GAME_PAGE_TAB_OPTIONS, OPT_PAGE_GAME, 0);
        OptLive *v_live = &s_live[page_of(OPT_PAGE_GAME) - k_pages];
        check(v_live->compact, "Video Options under Pause tab gateway opens as an overlay");
        commit_host.dirty = 1;
        take_frame(&options);
        send(OPT_PAGE_GAME, NativeOptions_PageData(OPT_PAGE_GAME), EVENT_BACK);
        fade.mode = FADE_CLOSED;
        take_frame(&options);
        check(switches == 1 && switch_asked == OPT_PAGE_APPLY_CHANGES, "overlay dirty Back asks APPLY CHANGES?");
        open_page(OPT_PAGE_APPLY_CHANGES);
        stack_is(4, 1, GAME_PAGE_TAB_OPTIONS, OPT_PAGE_GAME, OPT_PAGE_APPLY_CHANGES);
        binding_input(answers[a] == CONFIRM_ANSWER_YES ? CONFIRM_YES : CONFIRM_NO,
                      answers[a] == CONFIRM_ANSWER_BACK ? EVENT_BACK : EVENT_ACCEPT);
        confirm_closes();
        close_page(OPT_PAGE_APPLY_CHANGES);
        stack_is(3, 1, GAME_PAGE_TAB_OPTIONS, OPT_PAGE_GAME, 0);
        owner = OPT_PAGE_GAME;
        returns = 0;
        if (answers[a] == CONFIRM_ANSWER_BACK) {
            check(fade.mode == FADE_CLOSED, "ReleasePage leaves overlay parent fade closed for page_frame to handle B");
            take_frame(&options);
            check(returns == 0 && !v_live->closing && !NativeOptions_PointerFocusLocked(OPT_PAGE_GAME) &&
                      fade.mode == FADE_OPENING && commit_host.commits == commits && commit_host.discards == discards,
                  "B on overlay APPLY CHANGES? unlocks focus, clears closing, and reopens once");
        } else {
            check(fade.mode == FADE_CLOSED && !(v_live->root->node.flags & NODE_VISIBLE),
                  "YES/NO on overlay APPLY CHANGES? keeps parent hidden with no extra FADE_OPENING");
            take_frame(&options);
            check(returns == 1 && !v_live->closing && !NativeOptions_PointerFocusLocked(OPT_PAGE_GAME) &&
                      (answers[a] == CONFIRM_ANSWER_YES ? commit_host.commits == commits + 1
                                                        : commit_host.discards == discards + 1),
                  "YES/NO on overlay APPLY CHANGES? commits/discards and returns cleanly without sticking");
        }
        close_page(OPT_PAGE_GAME);
        commit_host.dirty = 0;
    }

    /* GO BACK* keeps "GO BACK" at its exact unstarred horizontal pixel without shifting left. */
    {
        stack_is(3, 3, OPT_PAGE_ROOT, OPT_PAGE_GAME, 0);
        open_page(OPT_PAGE_GAME);
        commit_host.dirty = 0;
        take_frame(&options);
        OptText *cap = row_caption(on_page(k_main_look.back));
        const int clean_text_w = Node_MeasureTextPrefix(cap->font, (u8 *)"GO BACK", 7);
        const PixelBox clean_area = {cap->node.x, cap->node.x + cap->node.w - 1, 0, 10};
        const int clean_left = text_left(&clean_area, clean_text_w, ALIGN_CENTER);
        commit_host.dirty = 1;
        take_frame(&options);
        const int dirty_text_w = Node_MeasureTextPrefix(cap->font, (u8 *)"GO BACK*", 8);
        const PixelBox dirty_area = {cap->node.x, cap->node.x + cap->node.w - 1, 0, 10};
        const int dirty_left = text_left(&dirty_area, dirty_text_w, ALIGN_CENTER);
        check(dirty_left == clean_left, "GO BACK* keeps GO BACK at its exact unstarred x coordinate");
        close_page(OPT_PAGE_GAME);
        commit_host.dirty = 0;
    }
}

static void options_submenus_back_audit_tests(void)
{
    static const s32 submenus[] = {
        OPT_PAGE_VIDEO,          OPT_PAGE_SOUND,
        OPT_PAGE_SOUND_OUTPUT,   OPT_PAGE_CONTROL_ASSIGN,
        OPT_PAGE_PLAYER_SETTINGS, OPT_PAGE_CONTROL_SETTINGS, OPT_PAGE_BINDINGS,  OPT_PAGE_GAME,
    };
    MwuiOptions options;
    options_default(&options);
    options.enhanced_menus = 1;
    menu_configure(&options, 0, &(PresentationCaps){1, 1, 60, 0});

    /* 1. Every archive screen's Back rows in k_carts resolve both unwrapped (acquire) and wrapped in KIND_BUTTON. */
    for (size_t c = 0; c < OPT_COUNT(k_carts); ++c) {
        const OptCart *cart = &k_carts[c];
        run_cart(cart->id);
        for (size_t b = 0; b < cart->back_count; ++b) {
            const s32 screen = cart->backs[b].screen;
            int seen = 0;
            for (size_t prev = 0; prev < b; ++prev)
                if (cart->backs[prev].screen == screen) seen = 1;
            if (seen) continue;
            OptRoot *root = cart_screen(screen, 8192);
            OptNode *panel = add(&root->node, KIND_GROUP, 9000, sizeof(OptNode), 0, 0, 195, 140);
            int row_ids[8], row_count = 0;
            for (size_t j = b; j < cart->back_count; ++j) {
                if (cart->backs[j].screen != screen) continue;
                add_row(panel, cart->backs[j].row, 14 * row_count, 40, 0, 0);
                row_ids[row_count++] = cart->backs[j].row;
            }
            NativeOptions_ApplyArchiveBackCaptions(root, screen);
            int ok = 1;
            for (int r = 0; r < row_count; ++r) {
                OptText *cap = row_caption(on_page(row_ids[r]));
                ok &= cap && cap->text && !strcmp((const char *)cap->text, "GO BACK") &&
                      (cap->align & ALIGN_MASK) == ALIGN_CENTRE;
            }
            for (int r = 0; r < row_count; ++r) game_wraps_button(row_ids[r]);
            archive_back_show(root, screen, options_back_dirty_caption);
            for (int r = 0; r < row_count; ++r) {
                OptText *cap = row_caption(on_page(row_ids[r]));
                ok &= on_page(row_ids[r])->kind == KIND_BUTTON && cap && cap->text &&
                      !strcmp((const char *)cap->text, "GO BACK*") && (cap->align & ALIGN_MASK) == ALIGN_CENTRE;
            }
            archive_back_show(root, screen, options_back_caption);
            for (int r = 0; r < row_count; ++r) {
                OptText *cap = row_caption(on_page(row_ids[r]));
                ok &= cap && cap->text && !strcmp((const char *)cap->text, "GO BACK") &&
                      (cap->align & ALIGN_MASK) == ALIGN_CENTRE;
            }
            check(ok, "every cart archive Back row resolves cleanly before and after KIND_BUTTON wrapping");
            cart_screen_free(root);
        }
    }

    /* 2. Every Options submenu page across all five carts wraps its Back row, updates GO BACK / GO BACK*, and returns. */
    for (size_t c = 0; c < OPT_COUNT(k_carts); ++c) {
        const OptCart *cart = &k_carts[c];
        run_cart(cart->id);
        archive_page4_variant = !strcmp(cart->id, "eu-x") ? 2 : !strcmp(cart->id, "de") ? 1 : 0;
        for (size_t p = 0; p < sizeof submenus / sizeof *submenus; ++p) {
            const s32 page = submenus[p];
            s_session.open = 0;
            commit_host.hold = false;
            commit_host.dirty = 0;
            button_wrapper_count = 0;
            stack_is(3, 3, OPT_PAGE_ROOT, page, 0);
            open_page(page);
            const int hosted = host_live_of(page) != NULL; /* a host page has no row to wrap: its scene says Go Back */
            if (!hosted) game_wraps_button(cart->page4->back);
            take_frame(&options);
            OptText *cap = hosted ? NULL : row_caption(on_page(cart->page4->back));
            int ok = hosted ? !strcmp(back_text(), "GO BACK")
                            : on_page(cart->page4->back)->kind == KIND_BUTTON && cap && cap->text &&
                                  !strcmp((const char *)cap->text, "GO BACK");
            commit_host.dirty = 1;
            take_frame(&options);
            ok &= hosted ? !strcmp(back_text(), "GO BACK*") : cap && cap->text && !strcmp((const char *)cap->text, "GO BACK*");
            commit_host.dirty = 0;
            take_frame(&options);
            ok &= hosted ? !strcmp(back_text(), "GO BACK") : cap && cap->text && !strcmp((const char *)cap->text, "GO BACK");
            send(page, NativeOptions_PageData(page), EVENT_BACK);
            fade.mode = FADE_CLOSED;
            take_frame(&options);
            ok &= returns == 1;
            check(ok, "every Options submenu Back row wraps, updates GO BACK*, and navigates Back cleanly on every cart");
            close_page(page);
            button_wrapper_count = 0;
        }
        /* Options -> CHEATS opens screen 28 cleanly on every cart. */
        s_session.open = 0;
        commit_host.dirty = 0;
        stack_is(2, 3, OPT_PAGE_ROOT, 0, 0);
        open_page(OPT_PAGE_ROOT);
        host_opens();
        host_focus(OPT_ROW_ID + 4);
        send(OPT_PAGE_ROOT, NativeOptions_PageData(OPT_PAGE_ROOT), EVENT_ACCEPT);
        host_closes();
        take_frame(&options);
        check(switch_opened == GAME_PAGE_CHEATS, "Options CHEATS row opens screen 28 on every cart");
        close_page(OPT_PAGE_ROOT);
    }
    archive_page4_variant = 0;
    run_cart("us");
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0); /* a test that stops on a fault keeps every line it printed before it */
    host = (Host){0};
    settings_unbind();
    check(settings_bind(&host, host_load, host_request, host_observe), "the host binds");
    run_cart("us");
    page4_look_by_cart_test();
    rumble_notice_tests();
    archive_back_captions_test();
    root_tests();
    pak_tests();
    video_tests();
    section_tests();
    binding_action_names_test();
    binding_tests();
    binding_single_device_tests();
    control_root_tests();
    assign_tests();
    assign_contiguous_tests();
    assign_peer_and_empty_tests();
    configure_tests();
    gateway_tests();
    preview_hold_tests();
    overlay_gateway_tests(GAME_PAGE_TAB_OPTIONS);
    overlay_gateway_tests(GAME_PAGE_COMPACT_OPTIONS);
    cart_table_tests();
    resolution_tests();
    video_value_tests();
    monitor_row_tests();
    sound_options_tests();
    long_name_layout_tests();    list_event_tests();
    frame_rate_other_tests();
    vsync_mode_tests();
    fov_entry_tests();
    brightness_tests();
    advanced_video_tests();
    unsquished_text_tests();
    game_tests();
    game_layout_tests();
    frontend_mark_tests();
    language_row_tests();
    spanish_language_tests();
    game_section_membership_tests();
    base_version_tests();
    main_menu_tests();
    canonical_back_tests();
    multiplayer_tests();
    trials_tests();
    standard_menu_tests();
    interface_video_tests();
    horizontal_centering_tests();
    widescreen_frame_tests();
    click_accept_wrap_tests();
    dec8_options_polish_tests();
    main_menu_hover_and_click_tests();
    cheats_real_screen_28_padding_tests();
    german_archive_without_blood_row_test();
    options_submenu_transition_tests();
    go_back_commit_tests();
    apply_changes_tests();
    apply_changes_sfx_tests();
    options_submenus_back_audit_tests();
    settings_unbind();
    return fails ? 1 : 0;
}
