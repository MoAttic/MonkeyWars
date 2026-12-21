/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The host pages of the Enhanced options: a page whose rows only open another screen or go back (its hooks name it host)
 * is a declarative scene the host draws (render/native_ui_scene.h) and not a copy of an archive page. The page keeps a bare
 * root so the screen manager has a screen to hold. Its rows are the scene's buttons under the same ids the guest rows had,
 * so the shared page code reads a row the same way. Its panel opens and closes on the cartridge's fade curve
 * (mwui_transition.h), which the page's seam (page_fade_*) answers in the place of the game's fade widget. Included by
 * native_options.c. */

static size_t notice_skin(void *user, MwuiSkin skin, uint8_t *rgba, size_t capacity);
extern s32 g_creditsTextDrawingEnabled; /* the game's text language, which keys the font cache the host text reads */
static s32 page_accept(const OptPage *page, OptLive *live);
static s32 page_back(const OptPage *page, OptLive *live);
static void list_step(const OptPage *page, OptLive *live, int i, int delta);
static void host_sections_begin(const OptPage *page, OptLive *live);
static void host_view_build(const OptPage *page, OptLive *live);
static void host_scene_up(OptLive *live, int focus);
static void host_disabled_sync(OptLive *live);

static struct {
    OptLive *live; /* the host page whose scene the engine holds now, NULL for none (a page or a question may lie over it) */
} s_host;

static bool page_is_host(const OptPage *page)
{
    return page->hooks && page->hooks->host;
}

/* The rows a host page can hold: a row that opens a screen, Go Back, a bar and a plain list. The rows that run their own
 * widgets (bindings, the assignment) keep the guest page until the page is rewritten for them. */
static bool host_row_ok(const OptRow *row)
{
    switch (row->kind) {
    case ROW_OPEN:
    case ROW_BACK:
    case ROW_SLIDER:
    case ROW_LIST:
    case ROW_LONG_LIST:
    case ROW_RESOLUTION:
    case ROW_MSAA:
    case ROW_FS_GAME:
    case ROW_PAK:
    case ROW_ASSIGN:
    case ROW_BINDING_VALUE:
    case ROW_BINDING_BUTTON:
        return true;
    default:
        return false;
    }
}

static bool host_row_is_list(const OptRow *row)
{
    return row->kind != ROW_OPEN && row->kind != ROW_BACK && row->kind != ROW_SLIDER && row->kind != ROW_ASSIGN &&
           row->kind != ROW_BINDING_VALUE && row->kind != ROW_BINDING_BUTTON;
}

/* The words of a host page's scene: the caption of each row, the value a list or a bar row shows, the name of the tab shown
 * and Go Back with its star while a change waits. */
static const char *host_text(void *user, const char *key)
{
    const OptLive *live = user;
    const OptPage *page = live ? live->hs.page : NULL;
    if (!page) return NULL;
    if (page->hooks && page->hooks->host_word) {
        const char *own = page->hooks->host_word((OptLive *)live, key);
        if (own) return own;
    }
    if (strcmp(key, "row.back") == 0) return live->back_dirty > 0 ? options_back_dirty_caption : options_back_caption;
    if (strncmp(key, "note.", 5) == 0) {
        const int line = atoi(key + 5);
        return page->hooks && page->hooks->notes && line >= 0 && line < 4 ? page->hooks->notes[line] : NULL;
    }
    if (strcmp(key, "tab") == 0) {
        const SectionSpec *spec = live->sections.spec;
        const int tab = live->sections.current;
        return spec && tab >= 0 && tab < spec->count ? spec->names[tab] : NULL;
    }
    const bool value = strncmp(key, "val.", 4) == 0;
    if (!value && strncmp(key, "row.", 4) != 0) return NULL;
    const int i = atoi(key + 4);
    if (i < 0 || i >= page->row_count - 1) return NULL;
    HostRow now = {0};
    if (page->hooks && page->hooks->host_row && page->hooks->host_row(page, (OptLive *)live, i, &now)) {
        const char *own = value ? now.value : now.caption;
        if (own) return own;
    }
    if (!value) return page->rows[i].caption;
    if (page->rows[i].kind == ROW_ASSIGN) return s_assign.text[i]; /* the page writes this value itself */
    if (page->rows[i].kind == ROW_SLIDER) return live->slider_text[i];
    const OptList *list = live->lists[i];
    return list && list->index >= 0 && list->index < list->count ? list->entries[list->index] : NULL;
}

/* A bar's level of its maximum, for the fill. */
static float host_level(void *user, int id)
{
    const OptLive *live = user;
    const OptPage *page = live ? live->hs.page : NULL;
    const int i = id - OPT_ROW_ID;
    HostRow now = {0};
    if (page && i >= 0 && i < page->row_count - 1 && page->hooks && page->hooks->host_row &&
        page->hooks->host_row(page, (OptLive *)live, i, &now) && now.kind == MWUI_SLIDER)
        return now.level;
    if (!page || i < 0 || i >= page->row_count - 1 || page->rows[i].kind != ROW_SLIDER) return 0.0f;
    const int max = slider_max(&page->rows[i]);
    return max > 0 ? (float)live->slider_level[i] / (float)max : 0.0f;
}

/* The scene of a page: a panel at the Main Menu's width of a button for each row and Go Back last. */
static void build_host_page(const OptPage *page, OptLive *live)
{
    OptRoot *root = Cache_AllocateMemory((s32)(sizeof *root + sizeof(OptImage)));
    memset(root, 0, sizeof *root + sizeof(OptImage));
    root->node.kind = KIND_ROOT;
    root->node.id = (s16)page->id;
    root->node.flags = NODE_VISIBLE;
    root->node.w = DESIGN_MENU_W;
    root->node.h = DESIGN_MENU_H;
    if (live->compact) {
        root->node.flags |= NODE_OVERLAY;
    } else {
        /* The page's stone: the one image of the cartridge's rock, which the front end draws as the full bleed backdrop
         * behind a scene (menu_layout covers the glass with it). A page that lies over a running game draws none. */
        OptImage *rock = (OptImage *)(void *)(root + 1);
        rock->node.kind = KIND_IMAGE;
        rock->node.id = 1;
        rock->node.flags = NODE_VISIBLE;
        rock->node.alpha = 255;
        rock->node.x = 18;
        rock->node.y = DESIGN_ROCK_Y;
        rock->node.w = 284;
        rock->node.h = DESIGN_ROCK_H;
        rock->node.scale_x = rock->node.scale_y = 1.0f;
        rock->image = MENU_ART_ROCK_IMAGE;
        opt_set_parent(&rock->node, &root->node);
        root->node.child = opt_node_set(&rock->node);
    }
    live->root = root;
    live->rows = NULL;
    live->host = true;
    live->hs.page = page;
    for (int i = 0; i < page->row_count; i++) {
        const OptRow *row = &page->rows[i];
        if (!host_row_ok(row)) refuse(page, "a host page holds a row it cannot draw, kind", row->kind);
        const bool back = row->kind == ROW_BACK;
        snprintf(live->hs.key[i], sizeof live->hs.key[i], back ? "row.back" : "row.%d", i);
        snprintf(live->hs.vkey[i], sizeof live->hs.vkey[i], "val.%d", i);
        /* A selector row of the assignment (no caption) is a tab selector that shows its value. */
        const int selector = (row->kind == ROW_ASSIGN || row->kind == ROW_BINDING_VALUE) && !row->caption[0];
        const MwuiKind kind = selector ? MWUI_TABS
                              : row->kind == ROW_SLIDER ? MWUI_SLIDER
                              : (host_row_is_list(row) || row->kind == ROW_ASSIGN) ? MWUI_CHOICE : MWUI_BUTTON;
        live->hs.rows[i] = (MwuiNode){.kind = kind, .id = back ? live->look->back : OPT_ROW_ID + i,
                                      .text_key = selector ? live->hs.vkey[i] : live->hs.key[i],
                                      .value_key = kind == MWUI_BUTTON || selector ? NULL : live->hs.vkey[i]};
    }
    live->hs.root = (MwuiNode){.kind = MWUI_PANEL, .id = page->id, .skin = MWUI_SKIN_PANEL,
                               .min_w = page->hooks && page->hooks->host_min_w ? (float)page->hooks->host_min_w : MAIN_PANEL_WIDTH,
                               .children = live->hs.rows, .child_count = page->row_count};
    /* A row greyed for a feature the machine lacks, or locked by the page, is shown in the disabled color and does nothing. */
    live->disabled_rows = 0;
    const unsigned available = options_video_features();
    live->video_features = available;
    for (int i = 0; i < page->row_count; i++) {
        const OptRow *row = &page->rows[i];
        const int locked = page->hooks && page->hooks->row_locked && page->hooks->row_locked(row);
        if ((row->requires && !(available & row->requires)) || locked) live->disabled_rows |= 1u << i;
    }
    live->sections = (OptSections){0};
    live->hs.vbuilt = false;
    live->hs.vactive = 0;
    if (page_sections(page)) host_sections_begin(page, live);
    host_view_build(page, live);
    host_disabled_sync(live);
}

/* A page of tabs: the tab shown first, and the slots the page's own row filter reads (its id and the tab it belongs to). */
static void host_sections_begin(const OptPage *page, OptLive *live)
{
    const SectionSpec *spec = page_sections(page);
    live->sections.spec = spec;
    live->sections.count = 0;
    for (int i = 0; i < page->row_count; i++) {
        if (page->rows[i].kind == ROW_BACK) continue;
        live->sections.slots[live->sections.count].id = (s16)(OPT_ROW_ID + i);
        live->sections.slots[live->sections.count].section = page->rows[i].section;
        ++live->sections.count;
    }
    int initial = spec->initial ? spec->initial() : 0;
    live->sections.current = section_first_enabled(spec, initial < 0 || initial >= spec->count ? 0 : initial);
}

/* Whether a page row shows under the tab now chosen. */
static bool host_row_shown(const OptPage *page, const OptLive *live, int i)
{
    const SectionSpec *spec = live->sections.spec;
    if (!spec || page->rows[i].kind == ROW_BACK) return true;
    if (spec->row_shown) return spec->row_shown(&live->sections, i, live->sections.current) != 0;
    return page->rows[i].section == live->sections.current;
}

/* The tree the engine draws: the tab selector at the top of a page of tabs, then the rows of the tab shown. It is built in
 * the buffer the engine is not reading. */
static void host_view_build(const OptPage *page, OptLive *live)
{
    const int at = live->hs.vbuilt ? live->hs.vactive ^ 1 : 0;
    MwuiNode *out = live->hs.vrows[at];
    int n = 0;
    if (live->sections.spec)
        out[n++] = (MwuiNode){.kind = MWUI_TABS, .id = SECTION_ROW, .text_key = "tab"};
    if (page->hooks && page->hooks->host_view) /* a page that lays out its own rows */
        n = page->hooks->host_view(page, live, out, n, at);
    for (int i = 0; !(page->hooks && page->hooks->host_view) && i < page->row_count; i++) {
        if (page->rows[i].kind == ROW_BACK && page->hooks && page->hooks->notes) { /* plain lines before Go Back */
            for (int line = 0; page->hooks->notes[line] && line < 4; line++) {
                snprintf(live->hs.nkey[line], sizeof live->hs.nkey[line], "note.%d", line);
                out[n++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = live->hs.nkey[line]};
            }
        }
        if (host_row_shown(page, live, i)) {
            out[n] = live->hs.rows[i];
            HostRow now = {0};
            if (page->hooks && page->hooks->host_row && page->hooks->host_row(page, live, i, &now) && now.kind)
                out[n].kind = (MwuiKind)now.kind;
            ++n;
        }
    }
    live->hs.vroot[at] = live->hs.root;
    live->hs.vroot[at].children = out;
    live->hs.vroot[at].child_count = n;
    live->hs.vactive = at;
    live->hs.vbuilt = true;
}

static void host_scene_up(OptLive *live, int focus)
{
    const NativeUiScene scene = {.root = &live->hs.vroot[live->hs.vactive],
                               .theme = mwui_theme_shared(),
                               .design_w = DESIGN_MENU_W,
                               .design_h = DESIGN_MENU_H,
                               .language = (int)g_creditsTextDrawingEnabled,
                               .focus_id = focus,
                               .animated = true,
                               .open_x = live->view.x,
                               .open_y = live->view.y,
                               .skin_pixels = notice_skin,
                               .text = host_text,
                               .level = host_level,
                               .user = live};
    if (!native_ui_scene_set(&scene)) NativeOptions_Stop("the engine refused a page scene");
}

/* The page's scene goes up as the page is created: the panel starts opening and plays the open sound. */
static void host_raise(OptLive *live)
{
    mwui_transition_init(&live->view);
    const int started = mwui_transition_open(&live->view);
    host_view_build(live->hs.page, live); /* the rows a tab shows can differ since the page was built */
    host_disabled_sync(live);
    host_scene_up(live, live->sections.spec ? SECTION_ROW : OPT_ROW_ID);
    s_host.live = live;
    live->host_down = false;
    if (started & MWUI_EVENT_OPEN_SOUND) SoundElement_PlayFlatSound(MWUI_SOUND_OPEN);
}

/* A page or a question that lies over a host page takes its scene down, keeping where the focus stood. Each page keeps its
 * own mark, so a host page over a host page (a compact parent under its child) comes back in its turn. */
static void host_suspend(OptLive *owner)
{
    if (!owner || !owner->host || owner->host_down) return;
    if (s_host.live == owner) {
        owner->host_focus = native_ui_scene_focus();
        native_ui_scene_clear();
        s_host.live = NULL;
    }
    owner->host_down = true;
}

/* It comes back when that goes, as it was, with no sound and no new opening. */
static void host_resume(OptLive *owner)
{
    if (!owner || !owner->host || !owner->host_down || owner->uses <= 0) return;
    host_scene_up(owner, owner->host_focus ? owner->host_focus : OPT_ROW_ID);
    s_host.live = owner;
    owner->host_down = false;
}

/* The page is gone: its scene goes with it, unless something else's scene is up in its place. */
static void host_lower(OptLive *live)
{
    if (s_host.live == live) {
        native_ui_scene_clear();
        s_host.live = NULL;
    }
    live->host_down = false;
}

/* The page changed what its rows are (a device, a player): the tree is built again in the other buffer and the scene takes
 * it, keeping the focus where it stood. */
static void host_refresh(OptLive *live)
{
    if (!live->host || !live->hs.page) return;
    const int focus = native_ui_scene_focus();
    host_view_build(live->hs.page, live);
    host_disabled_sync(live);
    if (s_host.live == live) host_scene_up(live, focus ? focus : SECTION_ROW);
}

/* The rows the page greys are shown in the disabled color, each tick, in the tree now drawn: a flag the engine reads. */
static void host_disabled_sync(OptLive *live)
{
    MwuiNode *rows = live->hs.vrows[live->hs.vactive];
    for (int n = 0; n < live->hs.vroot[live->hs.vactive].child_count; n++) {
        const int i = rows[n].id - OPT_ROW_ID;
        if (i >= 0 && i < OPT_ROWS) rows[n].disabled = (live->disabled_rows >> i) & 1u;
    }
}

/* One menu tick of the page's panel. */
static void host_tick(OptLive *live)
{
    host_disabled_sync(live);
    mwui_transition_step(&live->view);
    if (s_host.live == live) native_ui_scene_set_open(live->view.x, live->view.y);
}

/* The list and bar records a host page's rows read and write, in the page's own storage: the page fills a list's entries
 * and selects one as it does a guest list, and a bar is a level. */
static void host_widgets(const OptPage *page, OptLive *live, const MwuiOptions *now)
{
    memset(live->host_list, 0, sizeof live->host_list);
    memset(live->host_level, 0, sizeof live->host_level);
    for (int i = 0; i < page->row_count; i++) {
        const OptRow *row = &page->rows[i];
        live->lists[i] = NULL;
        live->sliders[i] = NULL;
        if (row->kind == ROW_SLIDER) {
            live->sliders[i] = &live->host_level[i];
            slider_show(page, live, i, slider_direct(row) ? row->level_read() : slider_level_of(row, now));
        } else if (host_row_is_list(row)) {
            OptList *list = &live->host_list[i];
            live->lists[i] = list;
            if (row->kind == ROW_FS_GAME || row->kind == ROW_RESOLUTION || windowed_list(row)) {
                list->count = RES_CHOICES; /* the page writes the entries it shows */
            } else {
                int n = 0;
                for (const char *const *value = row->values; *value && n < (int)(sizeof list->entries / sizeof list->entries[0]);
                     value++, n++)
                    snprintf(list->entries[n], sizeof list->entries[n], "%s", *value);
                list->count = n;
            }
            list_show(row, live, i, now);
        }
    }
}

/* The tab selector turned one tab (step 1 or -1), past the tabs that are not selectable and around. The rows of the new tab
 * take the place of the old ones in a tree built in the buffer the engine is not reading, and the focus stays on the selector. */
static void host_turn(const OptPage *page, OptLive *live, int step)
{
    const SectionSpec *spec = live->sections.spec;
    if (!spec || live->closing) return;
    const int count = spec->count;
    int next = live->sections.current;
    for (int n = 1; n < count; ++n) {
        const int cand = (live->sections.current + step * n + count * count) % count;
        if (!spec->tab_enabled || spec->tab_enabled(cand)) {
            next = cand;
            break;
        }
    }
    if (next == live->sections.current) return;
    live->sections.current = next;
    host_view_build(page, live);
    if (s_host.live == live) host_scene_up(live, SECTION_ROW);
    if (spec->turned) spec->turned(live, next);
    SoundElement_PlayFlatSound(3713);
}

/* Left or right on a list row steps its entry and on a bar row its level, as the game's widgets do on their own. */
static void host_adjust(const OptPage *page, OptLive *live, int id, int delta)
{
    if (id == SECTION_ROW && live->sections.spec) {
        if (!live->sections.spec->can_turn || live->sections.spec->can_turn()) host_turn(page, live, delta);
        return;
    }
    const int i = row_at(page, live->look, id);
    if (i < 0 || (live->disabled_rows & (1u << i)) || live->closing) return;
    if (page->rows[i].kind == ROW_ASSIGN || page->rows[i].kind == ROW_BINDING_VALUE) { /* a page's own rows turn through the page's direction */
        if (page->hooks && page->hooks->direction) page->hooks->direction(live, delta < 0 ? EVENT_LEFT : EVENT_RIGHT, 1);
        return;
    }
    if (live->lists[i]) {
        list_step(page, live, i, delta);
    } else if (page->rows[i].kind == ROW_SLIDER && live->sliders[i]) {
        const int max = slider_max(&page->rows[i]);
        int next = widget_slider_get(live, live->sliders[i]) + delta; /* one level a press, as the game's bar turned */
        next = next < 0 ? 0 : next > max ? max : next;
        widget_slider_set(live, live->sliders[i], next);
    }
}

/* The level of a bar at a point across the window: the track is x0 to x1 as window fractions, and the last 1/64 at each end
 * (one texel of the cartridge's 64 wide bar) takes the end level, so the ends are reached with a pointer. */
static int slide_level(float x, float x0, float x1, int max)
{
    const float end = (x1 - x0) / 64.0f;
    if (max < 1 || !(x1 - x0 > 2.0f * end)) return 0;
    const float fraction = (x - x0 - end) / (x1 - x0 - 2.0f * end);
    if (!(fraction > 0.0f)) return 0;
    if (fraction >= 1.0f) return max;
    return (int)(fraction * (float)max + 0.5f + 1e-3f); /* the nudge keeps an exact half on its upper level through float noise */
}

/* A held press on a bar row's track: it sets the level the pointer is at, now and while it is held. wx is the pointer across
 * the window. The press must land on the bar's row and on its track, and a drag then follows the pointer wherever it goes. */
static void host_slide(const OptPage *page, OptLive *live, int action, float wx, float wy)
{
    static int s_drag; /* the id of the bar being dragged, 0 for none */
    if (action == POINTER_RELEASE) {
        s_drag = 0;
        return;
    }
    if (live->closing) return;
    if (action == POINTER_PRESS) {
        s_drag = 0;
        const int id = native_ui_scene_hit_at(wx, wy);
        const int i = id ? row_at(page, live->look, id) : -1;
        float x0, x1;
        const int own = i >= 0 && page->hooks && page->hooks->host_slide && page->rows[i].kind == ROW_ASSIGN;
        if (i < 0 || !(page->rows[i].kind == ROW_SLIDER || own) || (page->rows[i].kind == ROW_SLIDER && !live->sliders[i]) ||
            (live->disabled_rows & (1u << i)) || !native_ui_scene_track(id, &x0, &x1) || wx < x0 || wx > x1)
            return;
        s_drag = id;
    }
    if (!s_drag) return;
    const int i = row_at(page, live->look, s_drag);
    float x0, x1;
    if (i < 0 || !native_ui_scene_track(s_drag, &x0, &x1)) return;
    if (page->rows[i].kind == ROW_ASSIGN) { /* a bar of the page's own: it is told the level, 0 to 100 */
        if (page->hooks && page->hooks->host_slide) page->hooks->host_slide(live, i, slide_level(wx, x0, x1, 100));
        return;
    }
    if (!live->sliders[i]) return;
    widget_slider_set(live, live->sliders[i], slide_level(wx, x0, x1, slider_max(&page->rows[i])));
    (void)wy;
}

/* An input of the page's scene: a direction moves the focus with the focus tick, A on a row is the page's A, and B its B. */
static void host_input(const OptPage *page, OptLive *live, MwuiInput input, float x, float y)
{
    MwuiAction action;
    if (s_host.live != live || live->closing) return;
    if (!native_ui_scene_input(input, x, y, &action)) return;
    if (action.kind == MWUI_ACT_ADJUST) host_adjust(page, live, action.id, action.delta);
    if (action.kind == MWUI_ACT_FOCUS) SoundElement_PlayFlatSound(3700);
    if (action.kind == MWUI_ACT_ACTIVATE) page_accept(page, live);
    if (action.kind == MWUI_ACT_BACK) page_back(page, live);
}
