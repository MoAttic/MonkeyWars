/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Options pages of the persistence test: code/ui/ui_options.c itself, run by a mocked game menu (the archive
 * pages it copies, the widgets it asks the game for and the screen stack). The settings seam, the host behind it and
 * the controls mailboxes are the real ones (persist_host.c). The guest's own options record (volume, blood colour and
 * split screen bytes) is a byte array here, as the game keeps it in g_gameSettings. */
#define N64C_OPT_HOST_PTRS 1
#include "ui/ui_options.c"
#include "persist.h"

/* The cinema viewport behind the options screens: these tests draw nothing, so a full screen page's hold is a no op. */
void Cinema_SuspendViewport(void) {}
void Cinema_ResumeViewport(void) {}
s32 g_creditsTextDrawingEnabled;

/* ---- the game's memory and its archive ---- */
static int blocks;
void *Cache_AllocateMemory(s32 size)
{
    blocks++;
    return calloc(1, (size_t)size);
}
void Cache_FreeMemory(void *allocation)
{
    if (allocation) blocks--;
    free(allocation);
}

static u8 *page_at;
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

s32 g_creditsTextDrawingEnabled; /* the game's text language, read when a confirmation's scene goes up */

/* Archive page 4 as the US cart lays it out (the look of every Options page), page 5's player selector (the tabs) and
 * the confirmation page 33. */
void *Node_ReadArchiveEntryCopy(s32 index)
{
    enum { ROWS = 7 };
    static const int top_down[ROWS] = {4, 5, 6, 3, 1, 2, 0};
    OptRoot *root = Cache_AllocateMemory(16384);
    OptElement *rows[ROWS];
    page_at = (u8 *)root;
    add(NULL, KIND_ROOT, index, sizeof(OptRoot), 0, 0, 284, 222);
    if (index == GAME_PAGE_PLAYER) {
        const OptSelectorIds *ids = running_cart("persistence")->selector;
        OptNode *panel = add(&root->node, KIND_GROUP, 91, sizeof(OptNode), 0, 0, 195, 136);
        OptNode *row = add(panel, KIND_ELEMENT, ids->row, sizeof(OptElement), 0, 9, 195, 10);
        row->flags |= NODE_LINKED;
        add(row, KIND_TEXT, ids->label, sizeof(OptText), 69, 0, 79, 10);
        add(row, KIND_IMAGE, -1, sizeof(OptImage), 159, 0, 4, 10);
        add(row, KIND_IMAGE, -1, sizeof(OptImage), 55, 0, 4, 10);
        add(row, KIND_CHOICE, -1, sizeof(OptChoice), 0, 1, 195, 8);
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
    add(&root->node, KIND_GRADIENT, -1, sizeof(OptGradient), 0, 0, 284, 222);
    OptNode *panel = add(&root->node, KIND_GROUP, 77, sizeof(OptNode), 46, 41, 195, 136);
    add(panel, KIND_GRADIENT, -1, sizeof(OptGradient), 0, 0, 195, 136);
    add(panel, KIND_GRADIENT, 78, sizeof(OptGradient), 0, 0, 195, 136);
    OptNode *pattern = add(panel, KIND_GROUP, 79, sizeof(OptNode), 0, 0, 195, 136);
    for (int i = 0; i < 136; i += 8) add(pattern, KIND_IMAGE, -1, sizeof(OptImage), 0, i, 195, 8);
    rows[0] = add_row(panel, 80, 118, 74, 0, 0);
    rows[1] = add_row(panel, 81, 73, 38, 82, 0);
    rows[2] = add_row(panel, 83, 88, 40, 0, 0);
    rows[2]->node.h = 13;
    add(&rows[2]->node, KIND_GROUP, -1, sizeof(OptNode), 115, 1, 68, 9);
    add(&rows[2]->node, KIND_GRADIENT, 84, sizeof(OptGradient), 117, 3, 64, 5);
    rows[3] = add_row(panel, 85, 58, 7, 86, 0);
    rows[4] = add_row(panel, 87, 15, 52, 0, 6);
    rows[5] = add_row(panel, 88, 29, 51, 0, 5);
    rows[6] = add_row(panel, 89, 43, 29, 90, 0);
    for (int i = 0; i < ROWS; i++) {
        rows[top_down[i]]->links[0] = &rows[top_down[(i + ROWS - 1) % ROWS]]->node;
        rows[top_down[i]]->links[1] = &rows[top_down[(i + 1) % ROWS]]->node;
    }
    root->focus = &rows[4]->node;
    return root;
}

/* Screen 28 (Cheats) of the US cart, the screen the cartridge builds and the port adds its two rows to. */
static OptNode *cheats_row(OptNode *group, int id, int y, int value_id, int value_first)
{
    OptNode *row = add(group, KIND_ELEMENT, id, sizeof(OptElement), 0, y, 195, 12);
    row->flags |= NODE_LINKED;
    if (value_id && value_first) add(row, KIND_TEXT, value_id, sizeof(OptText), 140, 0, 30, 12);
    opt_set_text((OptText *)(void *)add(row, KIND_TEXT, id == 945 ? 947 : -1, sizeof(OptText), 40, 0, 60, 12),
                 id == 950 ? "credits" : "cheat");
    if (value_id && !value_first) add(row, KIND_TEXT, value_id, sizeof(OptText), 140, 0, 30, 12);
    add(row, KIND_CHOICE, -1, sizeof(OptChoice), 0, 1, 195, 8);
    return row;
}
static OptRoot *cheats_screen;
static OptRoot *build_cheats_screen(void)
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
    add(heading, KIND_TEXT, -1, sizeof(OptText), 0, 0, 61, 12);
    cheats_row(group, 940, 113, 0, 0);
    cheats_row(group, 941, 71, 942, 0);
    cheats_row(group, 943, 87, 944, 0);
    cheats_row(group, 945, 57, 946, 1);
    cheats_row(group, 948, 41, 949, 1);
    cheats_row(group, 950, 27, 0, 0);
    return root;
}

/* ---- the game's widgets and screen manager ---- */
typedef struct { int mode; } MockFade;
typedef struct {
    OptList widget;
    int selected;
    SmpButtonListMoved moved;
    void *context;
    int row;
} MockList;
typedef struct { int row, max, value; } MockSlider;
static MockFade fade;
static MockList lists[OPT_ROWS + 4];
static int list_count;
static MockSlider sliders[4];
static int slider_count;
static s32 owner;
static s16 focused;
static int leaves, depth;
static s32 stack[8];

static OptNode *find_node(OptNode *node, int id)
{
    for (; node; node = node->next) {
        if (node->id == id) return node;
        OptNode *child = find_node(node->child, id);
        if (child) return child;
    }
    return NULL;
}
void *Node_GetScreenData(s32 id)
{
    if (cheats_screen && id == GAME_PAGE_CHEATS) return cheats_screen;
    return UI_Options_PageData(id);
}
/* The Cheats page reads its captions from the cartridge's screen 28 as it opens, then lets the screen go. */
void Node_AcquireArchiveEntry(s32 id)
{
    if (id == GAME_PAGE_CHEATS && !cheats_screen) cheats_screen = build_cheats_screen();
}
void Node_ReleaseReferencedBuffer(s32 id)
{
    if (id != GAME_PAGE_CHEATS || !cheats_screen) return;
    Cache_FreeMemory(cheats_screen);
    cheats_screen = NULL;
}
/* The game's cheats: four of them, none locked, none on. */
static int s_cheat_on[4];
int Cheat_IsOn(int i) { return i >= 0 && i < 4 && s_cheat_on[i]; }
void Cheat_Set(int i, int on)
{
    if (i >= 0 && i < 4) s_cheat_on[i] = on != 0;
}
int Cheat_Locked(int i) { return i < 0 || i >= 4; }
int Cheat_Need(int i) { (void)i; return 0; }
int Cheat_Total(void) { return 0; }
void Cheat_UnlockAll(void) {}
/* The award console's calls into the game: no profile in use. */
int Award_Present(int profile) { (void)profile; return 0; }
int Award_Get(int profile, int bank, int index) { (void)profile; (void)bank; (void)index; return 0; }
void Award_Set(int profile, int bank, int index, int on) { (void)profile; (void)bank; (void)index; (void)on; }
int Cheat_Poll(void) { return 0; }
void Cheat_Reset(void) {}
const char *Credits_Line(int i) { (void)i; return NULL; }
void *SmpFade_CreateFadeWidget(s32 frame, s32 item)
{
    (void)frame;
    (void)item;
    fade.mode = 3;
    return &fade;
}
void *SmpFlicker_CreateFlickerWidget(s32 group, s32 alpha)
{
    (void)group;
    (void)alpha;
    return &fade;
}
static OptElement button_wrappers[64];
static size_t button_wrapper_count;
static void replace_node_refs(OptNode *node, OptNode *from, OptNode *to)
{
    for (; node; node = opt_next(node)) {
        if (opt_child(node)) replace_node_refs(opt_child(node), from, to);
        if (node->kind == KIND_ROOT && opt_node_get(((OptRoot *)(void *)node)->focus) == from)
            ((OptRoot *)(void *)node)->focus = opt_node_set(to);
        if (!(node->flags & NODE_LINKED)) continue;
        OptElement *element = (OptElement *)(void *)node;
        for (size_t i = 0; i < sizeof element->links / sizeof *element->links; ++i)
            if (opt_node_get(element->links[i]) == from) element->links[i] = opt_node_set(to);
    }
}
void SmpButton_WrapButtonWidget(s32 row)
{
    OptRoot *screen = Node_GetScreenData(owner);
    OptNode *source = screen ? find_node(screen->node.child, row) : NULL;
    if (!source || source->kind == KIND_BUTTON) return;
    if (button_wrapper_count == sizeof button_wrappers / sizeof *button_wrappers) abort();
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
    replace_node_refs(&screen->node, source, &wrapper->node);
}
void *SmpButton_CreateListWidget(s32 row, s32 value)
{
    (void)value;
    if (list_count == (int)(sizeof lists / sizeof *lists)) abort();
    MockList *list = &lists[list_count++];
    memset(list, 0, sizeof *list);
    list->row = row;
    return &list->widget;
}
void SmpButton_AppendListText(void *list, u8 *text)
{
    MockList *l = list;
    snprintf(l->widget.entries[l->widget.count++], sizeof l->widget.entries[0], "%s", (const char *)text);
}
void SmpButton_SelectListEntry(void *list, s32 index) { ((MockList *)list)->selected = index; }
s32 SmpButton_GetListSelection(void *list) { return ((MockList *)list)->selected; }
void SmpButton_ObserveList(void *list, SmpButtonListMoved moved, void *context)
{
    ((MockList *)list)->moved = moved;
    ((MockList *)list)->context = context;
}
static void player_moves(MockList *l, int index)
{
    l->selected = index;
    if (l->moved) l->moved(&l->widget, index, l->context);
}
s32 SmpButton_SelectNextListEntry(void *list, void *second, void *third, s32 active)
{
    MockList *l = list;
    (void)second;
    (void)third;
    if (active == 1) player_moves(l, (l->selected + 1) % l->widget.count);
    return 0;
}
void *SmpSlider_CreateSliderWidget(s32 row, s32 bar, s32 maximum)
{
    (void)bar;
    MockSlider *made = &sliders[slider_count++ % 4];
    *made = (MockSlider){row, maximum, 0};
    return made;
}
void SmpSlider_SetSliderItem(void *widget, s32 value) { ((MockSlider *)widget)->value = value; }
s32 SmpSlider_GetSliderItem(void *widget) { return ((MockSlider *)widget)->value; }
void SmpSlider_SetTransitionMode(void *widget, s32 mode) { ((MockFade *)widget)->mode = mode; }
s32 SmpSlider_GetTransitionMode(void *widget) { return ((MockFade *)widget)->mode; }
s32 Node_MeasureTextPrefix(s32 font, u8 *text, s32 length)
{
    (void)font;
    (void)text;
    return 5 * length - 1;
}
char *Node_GetStringByIndex(s32 id)
{
    (void)id;
    return "";
}
s16 Node_GetFontLetterSpacing(s32 font)
{
    (void)font;
    return 1;
}
void *Node_FindWidgetByResourceId(void *root, s32 id)
{
    (void)root;
    OptRoot *screen = Node_GetScreenData(owner);
    return screen ? find_node(screen->node.child, id) : NULL;
}
void Widget_SetWidgetFlag08(void *node, int visible)
{
    OptNode *n = node;
    if (visible) n->flags |= NODE_VISIBLE;
    else n->flags &= (u16)~NODE_VISIBLE;
}
void Menu_SetFocusedElement(s32 id) { focused = (s16)id; }
s16 Menu_GetFocusedElementId(void) { return focused; }
s32 SoundElement_PlayFlatSound(s32 sound)
{
    (void)sound;
    return 0;
}
void MarkMenuEventHandled(void) {}
void Menu_ReturnToPreviousScreen(void) { leaves++; }
void Random_SetMenuChoiceResult(s32 result) { (void)result; }
unsigned int Menu_GetScreenStackDepth(void) { return (unsigned)depth; }
s32 Menu_GetPreviousScreenOwner(s32 back)
{
    const int at = depth - 2 - back;
    return at >= 0 && at < depth ? stack[at] : -1;
}
static int applies_asked;
void SmXlate_SwitchScreen(s32 id)
{
    /* APPLY CHANGES? opens over the screen that asks it, which stays. */
    if (id == OPT_PAGE_APPLY_CHANGES) applies_asked++;
    else leaves++;
}
void SmXlate_SwitchScreenLiteral(s32 id)
{
    (void)id;
    leaves++;
}
void Menu_RefreshExtraOptionLocks(void) {}

/* ---- the game behind the pages ---- */
static int game_bytes[GAME_SETTINGS] = {200, 160, 1, 0}; /* the cartridge's own record as a start leaves it */
int UI_Options_GetVolume(int which) { return game_bytes[which ? N64C_GAME_SOUND_VOLUME : GAME_MUSIC_VOLUME]; }
void UI_Options_SetVolume(int which, int value) { UI_Options_RestoreVolume(which, value); }
void UI_Options_RestoreVolume(int which, int value)
{
    game_bytes[which ? N64C_GAME_SOUND_VOLUME : GAME_MUSIC_VOLUME] = value < 0 ? 0 : value > 255 ? 255 : value;
}
int UI_Options_GetBloodColor(void) { return game_bytes[GAME_BLOOD_COLOR]; }
void UI_Options_SetBloodColor(int value) { game_bytes[GAME_BLOOD_COLOR] = value; }
int UI_Options_GetTwoPlayerLayout(void) { return game_bytes[N64C_GAME_TWO_PLAYER_LAYOUT]; }
void UI_Options_SetTwoPlayerLayout(int value) { game_bytes[N64C_GAME_TWO_PLAYER_LAYOUT] = value; }
int UI_Options_GameMode(void) { return 0; }
int UI_Options_IsBotSeated(int slot)
{
    (void)slot;
    return 0;
}
int UI_Options_GetPauseLoadout(int *portrait_out, int *weapons_out, int max_weapons)
{
    (void)weapons_out;
    (void)max_weapons;
    if (portrait_out) *portrait_out = -1;
    return 0;
}
s32 Control_IsControllerConnected(s32 port) { return port == 0; }
void Frontend_StartQuickmatch(void) {}
void Frontend_StartQuickmatchPlayers(int humans) { (void)humans; }
void Frontend_PrepareCustomGame(void) {}
void Frontend_PrepareOnePlayerTrials(void) {}
void Frontend_PrepareTwoPlayerTrials(void) {}
static int selected_player;
int UI_ControlOptions_SelectedPlayer(void) { return selected_player; }
void UI_ControlOptions_SetSelectedPlayer(int player)
{
    if (player >= 0 && player < 4) selected_player = player;
}

int Persist_GameByte(int setting) { return game_bytes[setting]; }
void Persist_SetGameByte(int setting, int value) { game_bytes[setting] = value; }

/* ---- the driver ---- */
static s32 send(s32 page, void *actor, s32 event, s32 press)
{
    s32 (*dispatch)(void *, s32, s32, s32, s32) =
        (s32 (*)(void *, s32, s32, s32, s32))(size_t)UI_Options_PageDispatcher(page);
    return dispatch(actor, event, 0, press, 0);
}

void Persist_Open(int page)
{
    owner = page;
    list_count = slider_count = 0;
    stack[0] = 3;
    stack[1] = OPT_PAGE_ROOT;
    stack[2] = page;
    depth = 3;
    UI_Options_AcquirePage(page);
    send(page, UI_Options_PageData(page), EVENT_CREATE, 1);
}

void Persist_Close(void)
{
    send(owner, UI_Options_PageData(owner), EVENT_DESTROY, 1);
    UI_Options_ReleasePage(owner);
    button_wrapper_count = 0;
}

/* A frame of the open page. Before the first page opens there is none. */
void Persist_Frame(void)
{
    if (UI_Options_IsPage(owner)) send(owner, UI_Options_PageData(owner), EVENT_FRAME, 1);
}

static const OptPage *open_page(void)
{
    const OptPage *page = page_of(owner);
    if (!page) {
        fprintf(stderr, "FAIL no Options page %d is open\n", owner);
        exit(EXIT_FAILURE);
    }
    return page;
}

int Persist_RowOf(const char *caption)
{
    const OptPage *page = open_page();
    for (int i = 0; i < page->row_count; ++i)
        if (page->rows[i].caption && !strcmp(page->rows[i].caption, caption)) return i;
    return -1;
}

static MockList *list_of(int row)
{
    for (int i = 0; i < list_count; ++i)
        if (lists[i].row == OPT_ROW_ID + row) return &lists[i];
    fprintf(stderr, "FAIL page %d row %d has no list widget\n", owner, row);
    exit(EXIT_FAILURE);
}

/* The list record of a host page's row, NULL on a guest page. */
static OptList *host_list_of(int row)
{
    const OptPage *page = open_page();
    OptLive *live = &s_live[page - k_pages];
    return live->host && row >= 0 && row < OPT_ROWS ? live->lists[row] : NULL;
}

void Persist_MoveList(int row, int index)
{
    OptList *host = host_list_of(row);
    if (host) { /* a host list has no widget to report its move: the page is told as the widget would */
        host->index = index;
        list_changed(open_page(), &s_live[open_page() - k_pages], row, index);
        return;
    }
    player_moves(list_of(row), index);
}
int Persist_ListEntries(int row) { OptList *host = host_list_of(row); return host ? host->count : list_of(row)->widget.count; }
int Persist_ListShown(int row) { OptList *host = host_list_of(row); return host ? host->index : list_of(row)->selected; }
const char *Persist_ListEntry(int row, int index)
{
    OptList *host = host_list_of(row);
    return host ? host->entries[index] : list_of(row)->widget.entries[index];
}

void Persist_SetSlider(int row, int level)
{
    OptLive *host = &s_live[open_page() - k_pages];
    if (host->host && host->sliders[row]) { /* a host page's bar is a level in the page's own storage */
        *(int *)host->sliders[row] = level;
        return;
    }
    for (int i = 0; i < slider_count && i < 4; ++i)
        if (sliders[i].row == OPT_ROW_ID + row) {
            sliders[i].value = level;
            return;
        }
    fprintf(stderr, "FAIL page %d row %d has no slider\n", owner, row);
    exit(EXIT_FAILURE);
}

/* A host page's focus is its scene's: a press of the pad moves it row by row to the id. */
static void scene_focus(const OptPage *page, int id)
{
    if (!s_live[page - k_pages].host) return;
    MwuiAction moved;
    for (int guard = 0; UI_SceneFocus() != id && guard < 16; ++guard)
        UI_SceneInput(MWUI_IN_DOWN, 0.0f, 0.0f, &moved);
    for (int guard = 0; UI_SceneFocus() != id && guard < 16; ++guard)
        UI_SceneInput(MWUI_IN_UP, 0.0f, 0.0f, &moved);
}

void Persist_Accept(int row)
{
    const OptPage *page = open_page();
    focused = (s16)(row == PERSIST_GO_BACK_ROW ? resolve_look(page, page->look)->back : OPT_ROW_ID + row);
    scene_focus(page, focused);
    send(owner, UI_Options_PageData(owner), EVENT_ACCEPT, 1);
}

void Persist_Direction(int row, int right)
{
    focused = (s16)(OPT_ROW_ID + row);
    scene_focus(open_page(), focused);
    send(owner, UI_Options_PageData(owner), right ? EVENT_RIGHT : EVENT_LEFT, 1);
}

void Persist_Back(void) { send(owner, UI_Options_PageData(owner), EVENT_BACK, 1); }
void Persist_FadeClosed(void) { fade.mode = FADE_CLOSED; }
int Persist_Leaves(void) { return leaves; }

/* A confirmation page opened over the page that asked it answers: YES or NO (A on it), or B. */
void Persist_Confirm(int page, int answer)
{
    const s32 under = owner;
    const int left = leaves; /* the confirmation's own return is not a leave of the screen under it */
    const size_t saved_wrappers = button_wrapper_count;
    owner = page;
    stack[depth++] = page;
    UI_Options_AcquirePage(page);
    send(page, UI_Options_PageData(page), EVENT_CREATE, 1);
    focused = answer == PERSIST_YES ? CONFIRM_YES : CONFIRM_NO;
    if (answer == PERSIST_YES) { /* the question's focus is its scene's: it opens on NO, and up reaches YES */
        MwuiAction moved;
        UI_SceneInput(MWUI_IN_UP, 0.0f, 0.0f, &moved);
    }
    send(page, UI_Options_PageData(page), answer == PERSIST_B ? EVENT_BACK : EVENT_ACCEPT, 1);
    /* the confirmation answers once its panel has closed, on the seven ticks of the cartridge's curve */
    for (int tick = 0; tick < MWUI_CLOSE_TICKS; tick++) send(page, UI_Options_PageData(page), EVENT_FRAME, 1);
    send(page, UI_Options_PageData(page), EVENT_DESTROY, 1);
    UI_Options_ReleasePage(page);
    depth--;
    button_wrapper_count = saved_wrappers;
    owner = under;
    leaves = left;
}
void Persist_ConfirmYes(int page) { Persist_Confirm(page, PERSIST_YES); }
int Persist_AppliesAsked(void) { return applies_asked; }

static const char *caption_text(OptNode *row)
{
    if (row && row->kind == KIND_BUTTON) row = opt_child(row);
    OptText *caption = row ? caption_of(row) : NULL;
    return caption ? (const char *)opt_text_get(caption->text) : "(no caption)";
}
const char *Persist_BackCaption(void)
{
    const OptPage *page = page_of(owner);
    OptRoot *root = UI_Options_PageData(owner);
    if (!page || !root) return "(no page)";
    if (s_live[page - k_pages].host) return host_text(&s_live[page - k_pages], "row.back"); /* a host page's words are its scene's */
    return caption_text(find(opt_child(&root->node), resolve_look(page, page->look)->back));
}
int Persist_FadeMode(void)
{
    const OptPage *page = page_of(owner);
    const OptLive *live = page ? &s_live[page - k_pages] : NULL;
    /* A host page has no fade widget: its view is closed (the guest's FADE_CLOSED, 4) or shows. */
    if (live && live->host && live->uses > 0) return live->view.state == MWUI_CLOSED || s_host.live != live ? 4 : 1;
    return fade.mode;
}

/* The Configure page's rows are slots filled with the items of the chosen input. */
int Persist_ConfigureRow(const char *caption)
{
    int count = 0;
    const ConfigureItem *items = configure_active_items(&count);
    for (int i = 0; i < count; ++i)
        if (!strcmp(items[i].caption, caption)) return CONFIGURE_SLOT_FIRST + i;
    return -1;
}
const char *Persist_ConfigureText(int row) { return s_configure.text[row]; }

size_t Persist_ConfigureCaptions(const char **captions, size_t capacity)
{
    size_t count = 0;
    for (int i = 0; i < K_CFG_PAD_COUNT && count < capacity; ++i) captions[count++] = k_cfg_pad[i].caption;
    for (int i = 0; i < K_CFG_KBM_COUNT && count < capacity; ++i) captions[count++] = k_cfg_kbm[i].caption;
    return count;
}

_Static_assert((int)PERSIST_PAGE_BINDINGS == (int)OPT_PAGE_BINDINGS &&
                   (int)PERSIST_PAGE_BINDINGS_RESET == (int)OPT_PAGE_BINDINGS_RESET &&
                   (int)PERSIST_PAGE_APPLY_CHANGES == (int)OPT_PAGE_APPLY_CHANGES &&
                   (int)PERSIST_YES == (int)CONFIRM_ANSWER_YES && (int)PERSIST_NO == (int)CONFIRM_ANSWER_NO &&
                   (int)PERSIST_B == (int)CONFIRM_ANSWER_BACK,
               "the test names the pages as ui_options.c does");

static PersistKind row_kind(const OptRow *row)
{
    switch (row->kind) {
    case ROW_BACK: return PERSIST_BACK;
    case ROW_OPEN: return PERSIST_ACTION;
    case ROW_BINDING_VALUE:
    case ROW_BINDING_BUTTON: return PERSIST_BINDING;
    case ROW_ASSIGN:
        return !row->caption || !row->caption[0] || !strcmp(row->caption, "OPTION") ? PERSIST_SELECTOR : PERSIST_SETTING;
    default: return PERSIST_SETTING;
    }
}

size_t Persist_PageRows(PersistRow *rows, size_t capacity)
{
    size_t count = 0;
    for (size_t p = 0; p < OPT_PAGES; ++p) {
        const OptPage *page = &k_pages[p];
        for (int i = 0; i < page->row_count && count < capacity; ++i) {
            const OptRow *row = &page->rows[i];
            const bool host = row->what || row->kind == ROW_FS_GAME || row->kind == ROW_PAK || row->kind == ROW_ASSIGN;
            /* The cartridge's four cheats are the game's own profile state, saved by the game and not by settings.json. */
            const PersistKind kind = page->id == OPT_PAGE_CHEATS && i < 4 ? PERSIST_ACTION : row_kind(row);
            rows[count++] = (PersistRow){page->id, i, kind, row->caption ? row->caption : "", host};
        }
    }
    return count;
}

/* ---- the match volume screen (13) of the cart ---- */
void Persist_OpenMatchVolume(void) { UI_Options_AttachSoundPercentLabels(13); }
void Persist_CloseMatchVolume(void) { UI_Options_DetachSoundPercentLabels(); }
int Persist_Blocks(void) { return blocks; }
void Persist_SetSelectedPlayer(int player) { UI_ControlOptions_SetSelectedPlayer(player); }
int Persist_BindingFirstRow(void) { return BIND_FIRST; }
void Persist_ClearFirstBinding(void)
{
    /* The page's clear of one cell, as the Backspace key asks it of the focused cell. */
    s_bindings.action = s_bindings.actions[0];
    s_bindings.slot = 0;
    bindings_error("");
    bindings_ask_slot(CONTROL_CLEAR, s_bindings.cell_slot[0][0], 0, 0, (NativeBind){0});
}
int Persist_BindingResetRow(void) { return BIND_RESET; }
NativeBind Persist_FirstBinding(void)
{
    const int action = bindings_action_at(BIND_FIRST);
    if (action < 0) return (NativeBind){0};
    const int slot = s_bindings.cell_slot[0][s_bindings.slot & 1];
    return s_bindings.binds.player[s_bindings.player].slot[action][slot];
}
