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

static struct {
    OptLive *live; /* the host page whose scene the engine holds now, NULL for none (a page or a question may lie over it) */
} s_host;

static bool page_is_host(const OptPage *page)
{
    return page->hooks && page->hooks->host;
}

/* The words of a host page's scene: the caption of each row, and Go Back with its star while a change waits. */
static const char *host_text(void *user, const char *key)
{
    const OptLive *live = user;
    const OptPage *page = live ? live->hs.page : NULL;
    if (!page) return NULL;
    if (strcmp(key, "row.back") == 0) return live->back_dirty > 0 ? options_back_dirty_caption : options_back_caption;
    if (strncmp(key, "row.", 4) != 0) return NULL;
    const int i = atoi(key + 4);
    return i >= 0 && i < page->row_count - 1 ? page->rows[i].caption : NULL;
}

/* The scene of a page: a panel at the Main Menu's width of a button for each row and Go Back last. */
static void build_host_page(const OptPage *page, OptLive *live)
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
    live->host = true;
    live->hs.page = page;
    for (int i = 0; i < page->row_count; i++) {
        const bool back = page->rows[i].kind == ROW_BACK;
        snprintf(live->hs.key[i], sizeof live->hs.key[i], back ? "row.back" : "row.%d", i);
        live->hs.rows[i] = (MwuiNode){.kind = MWUI_BUTTON, .id = back ? live->look->back : OPT_ROW_ID + i,
                                      .text_key = live->hs.key[i]};
    }
    live->hs.root = (MwuiNode){.kind = MWUI_PANEL, .id = page->id, .skin = MWUI_SKIN_PANEL, .min_w = MAIN_PANEL_WIDTH,
                               .children = live->hs.rows, .child_count = page->row_count};
}

static void host_scene_up(OptLive *live, int focus)
{
    const N64cUiScene scene = {.root = &live->hs.root,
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
                               .user = live};
    if (!n64c_native_ui_scene_set(&scene)) NativeOptions_Stop("the engine refused a page scene");
}

/* The page's scene goes up as the page is created: the panel starts opening and plays the open sound. */
static void host_raise(OptLive *live)
{
    mwui_transition_init(&live->view);
    const int started = mwui_transition_open(&live->view);
    host_scene_up(live, OPT_ROW_ID);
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
        owner->host_focus = n64c_native_ui_scene_focus();
        n64c_native_ui_scene_clear();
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
        n64c_native_ui_scene_clear();
        s_host.live = NULL;
    }
    live->host_down = false;
}

/* One menu tick of the page's panel. */
static void host_tick(OptLive *live)
{
    mwui_transition_step(&live->view);
    if (s_host.live == live) n64c_native_ui_scene_set_open(live->view.x, live->view.y);
}

/* An input of the page's scene: a direction moves the focus with the focus tick, A on a row is the page's A, and B its B. */
static void host_input(const OptPage *page, OptLive *live, MwuiInput input, float x, float y)
{
    MwuiAction action;
    if (s_host.live != live || live->closing) return;
    if (!n64c_native_ui_scene_input(input, x, y, &action)) return;
    if (action.kind == MWUI_ACT_FOCUS) SoundElement_PlayFlatSound(3700);
    if (action.kind == MWUI_ACT_ACTIVATE) page_accept(page, live);
    if (action.kind == MWUI_ACT_BACK) page_back(page, live);
}
