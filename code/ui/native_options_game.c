/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Included by native_options.c to share its private archive node and row types. */


enum { GAME_PAGE_BOTS = 23, GAME_BOT_ROW = 2 };
enum { GAME_PAGE_PLAYER_COUNT = 26 };
enum { GAME_PAGE_TRIAL_PROFILE = 19, GAME_PAGE_TRIAL_ARENAS = 7 };

extern void Frontend_StartQuickplay(void);
extern void Frontend_StartQuickplayPlayers(int humans);
extern void Frontend_PrepareCustomGame(void);
extern void Frontend_PrepareOnePlayerTrials(void);
extern void Frontend_PrepareTwoPlayerTrials(void);
extern s32 Control_IsControllerConnected(s32 port);

static int quickplay_assigned_players(void)
{
    int count = 0;
    for (int port = 0; port < 4; ++port)
        if (Control_IsControllerConnected(port)) ++count;
    return count > 0 ? count : 1;
}

static s32 choose_quickplay(void)
{
    return quickplay_assigned_players() >= 2 ? OPT_PAGE_QUICKPLAY_PLAYERS : 0;
}

static void quickplay_launch_1(void) { Frontend_StartQuickplayPlayers(1); }
static void quickplay_launch_2(void) { Frontend_StartQuickplayPlayers(2); }
static void quickplay_launch_3(void) { Frontend_StartQuickplayPlayers(3); }
static void quickplay_launch_4(void) { Frontend_StartQuickplayPlayers(4); }

static const OptRow k_multiplayer_rows[] = {
    {.kind = ROW_OPEN, .caption = "QUICKPLAY", .choose_opens = choose_quickplay, .launch = Frontend_StartQuickplay},
    {.kind = ROW_OPEN, .caption = "CREATE MATCH", .opens = GAME_PAGE_PLAYER_COUNT, .activate = Frontend_PrepareCustomGame},
    {.kind = ROW_BACK},
};

static const OptRow k_quickplay_2p_rows[] = {
    {.kind = ROW_OPEN, .caption = "1 PLAYER", .launch = quickplay_launch_1},
    {.kind = ROW_OPEN, .caption = "2 PLAYERS", .launch = quickplay_launch_2},
    {.kind = ROW_BACK},
};

static const OptRow k_quickplay_3p_rows[] = {
    {.kind = ROW_OPEN, .caption = "1 PLAYER", .launch = quickplay_launch_1},
    {.kind = ROW_OPEN, .caption = "2 PLAYERS", .launch = quickplay_launch_2},
    {.kind = ROW_OPEN, .caption = "3 PLAYERS", .launch = quickplay_launch_3},
    {.kind = ROW_BACK},
};

static const OptRow k_quickplay_4p_rows[] = {
    {.kind = ROW_OPEN, .caption = "1 PLAYER", .launch = quickplay_launch_1},
    {.kind = ROW_OPEN, .caption = "2 PLAYERS", .launch = quickplay_launch_2},
    {.kind = ROW_OPEN, .caption = "3 PLAYERS", .launch = quickplay_launch_3},
    {.kind = ROW_OPEN, .caption = "4 PLAYERS", .launch = quickplay_launch_4},
    {.kind = ROW_BACK},
};

void NativeOptions_OpenMultiplayer(void)
{
    SmXlate_SwitchScreen(OPT_PAGE_MULTIPLAYER);
}

static s32 choose_two_player_trials(void)
{
    if (!Control_IsControllerConnected(0) || !Control_IsControllerConnected(1))
        return OPT_PAGE_TRIAL_INPUT;
    Frontend_PrepareTwoPlayerTrials();
    return GAME_PAGE_TRIAL_ARENAS;
}

static const OptRow k_trials_rows[] = {
    {.kind = ROW_OPEN, .caption = "1 PLAYER TRIALS", .opens = GAME_PAGE_TRIAL_PROFILE, .activate = Frontend_PrepareOnePlayerTrials},
    {.kind = ROW_OPEN, .caption = "2 PLAYER TRIALS", .choose_opens = choose_two_player_trials},
    {.kind = ROW_BACK},
};
static const OptRow k_trial_input_rows[] = {{.kind = ROW_BACK}};

void NativeOptions_OpenTrials(void)
{
    SmXlate_SwitchScreen(OPT_PAGE_TRIALS);
}

static const char *const k_blood_colors[] = {"OFF", "RED", "GREEN", NULL};
static const char *const k_two_player_layouts[] = {"HORIZONTAL", "VERTICAL", NULL};
static const char *const k_weapon_models[] = {"HIGH", "ORIGINAL", "LOW", NULL};
static const char *const k_three_player_layouts[] = {"CENTRE", "CLASSIC", NULL}; /* N64C_THREE_PLAYER_* order */

static int blood_read(const N64cOptions *options)
{
    (void)options;
    const int value = NativeOptions_GetBloodColor();
    return value >= 0 && value < 3 ? value : 0;
}

/* Blood Color and 2 Player Layout are the game's own bytes, written live, and archived by the host as g_bloodColor and
 * g_twoPlayerLayout (N64C_DO_GAME_SETTINGS) so a start puts them back. */
static void blood_write(N64cOptions *options, int value)
{
    NativeOptions_SetBloodColor(value);
    options_game_choose(options, N64C_GAME_BLOOD_COLOR, value);
}

static int layout_read(const N64cOptions *options)
{
    (void)options;
    return NativeOptions_GetTwoPlayerLayout() == 1;
}

static void layout_write(N64cOptions *options, int value)
{
    NativeOptions_SetTwoPlayerLayout(value);
    options_game_choose(options, N64C_GAME_TWO_PLAYER_LAYOUT, value);
}

void NativeOptions_RestoreGameSettings(void)
{
    N64cOptions now;
    n64c_options_now(&now);
    const N64cGameSettings *game = &now.game;
    for (int i = 0; i < N64C_GAME_SETTINGS; ++i) {
        if (!(game->chosen & (1u << i)) || game->value[i] < 0 || game->value[i] > n64c_game_setting_max(i)) continue;
        switch (i) {
        case N64C_GAME_MUSIC_VOLUME: NativeOptions_RestoreVolume(0, game->value[i]); break;
        case N64C_GAME_SOUND_VOLUME: NativeOptions_RestoreVolume(1, game->value[i]); break;
        case N64C_GAME_BLOOD_COLOR: NativeOptions_SetBloodColor(game->value[i]); break;
        case N64C_GAME_TWO_PLAYER_LAYOUT: NativeOptions_SetTwoPlayerLayout(game->value[i]); break;
        }
    }
}

void NativeOptions_BootGameSettings(void)
{
    static int restored;
    if (restored) return;
    restored = 1;
    NativeOptions_RestoreGameSettings();
}

static int frag_tag_bug_read(const N64cOptions *options) {
    return !n64c_frag_tag_fix_available() || options->frag_tag_bug;
}
static void frag_tag_bug_write(N64cOptions *options, int value) { options->frag_tag_bug = value; }
static int skip_intro_read(const N64cOptions *options) { return options->skip_intro; }
static void skip_intro_write(N64cOptions *options, int value) { options->skip_intro = value; }
static int language_read(const N64cOptions *options) { return options->frontend_language; }
static void language_write(N64cOptions *options, int value) { options->frontend_language = value; }
static int censored_models_read(const N64cOptions *options) {
    return n64c_censored_models_capability() == N64C_CENSORED_AVAILABLE ?
        options->censored_models : n64c_censored_models_active();
}
static void censored_models_write(N64cOptions *options, int value) { options->censored_models = value; }
static int base_version_read(const N64cOptions *options) { return options->base_version; }
static void base_version_write(N64cOptions *options, int value) { options->base_version = value; }
static int enhanced_read(const N64cOptions *options) { return options->enhanced_menus; }
static void enhanced_write(N64cOptions *options, int value) { options->enhanced_menus = value; }
static int wide_read(const N64cOptions *options) { return options->display.widescreen != 0; }
static void wide_write(N64cOptions *options, int value) { options->display.widescreen = value; }
static int weapon_models_read(const N64cOptions *options)
{
    return options->weapon_models >= 0 && options->weapon_models <= N64C_WEAPON_MODELS_MAX ?
        options->weapon_models : N64C_WEAPON_MODELS_HIGH;
}
static void weapon_models_write(N64cOptions *options, int value)
{
    options->weapon_models = value >= 0 && value <= N64C_WEAPON_MODELS_MAX ? value : N64C_WEAPON_MODELS_HIGH;
}
static int three_player_read(const N64cOptions *options)
{
    return options->three_player_layout == N64C_THREE_PLAYER_CLASSIC ? N64C_THREE_PLAYER_CLASSIC
                                                                     : N64C_THREE_PLAYER_CENTRE;
}
static void three_player_write(N64cOptions *options, int value)
{
    options->three_player_layout = value == N64C_THREE_PLAYER_CLASSIC ? N64C_THREE_PLAYER_CLASSIC
                                                                      : N64C_THREE_PLAYER_CENTRE;
}

static void reset_to_n64_fidelity(void)
{
    N64cOptions wanted;
    n64c_options_now(&wanted);
    wanted.display.widescreen = 0;
    wanted.presentation.unlock = 0;
    wanted.presentation.cap_policy = N64C_CAP_AUTO;
    wanted.presentation.cap_hz = 0;
    wanted.advanced_video.value[N64C_TEXTURE_FILTER] = N64C_FILTER_THREE_POINT;
    wanted.advanced_video.value[N64C_MSAA] = 0;
    wanted.advanced_video.value[N64C_FOV] = N64C_FOV_ORIGINAL;
    wanted.advanced_video.value[N64C_DYNAMIC_LIGHTING] = 0;
    wanted.hud_corners = 0;
    wanted.show_fps = 0;
    wanted.enhanced_menus = 0;
    wanted.remastered_look = 0;
    wanted.skip_intro = 0;
    wanted.enable_all_cheats = 0;
    wanted.enable_all_unlocks = 0;
    wanted.brightness = N64C_BRIGHTNESS_DEFAULT;
    wanted.weapon_models = N64C_WEAPON_MODELS_ORIGINAL;
    wanted.three_player_layout = N64C_THREE_PLAYER_CLASSIC;
    unsigned what = N64C_DO_WIDESCREEN | N64C_DO_PRESENTATION | N64C_DO_ADVANCED_VIDEO |
                    N64C_DO_HUD | N64C_DO_SHOW_FPS | N64C_DO_ENHANCED_MENUS |
                    N64C_DO_REMASTERED_LOOK | N64C_DO_SKIP_INTRO |
                    N64C_DO_ENABLE_ALL_CHEATS | N64C_DO_ENABLE_ALL_UNLOCKS | N64C_DO_BRIGHTNESS |
                    N64C_DO_WEAPON_MODELS | N64C_DO_THREE_PLAYER_LAYOUT;
    if (n64c_frag_tag_fix_available()) {
        wanted.frag_tag_bug = 1;
        what |= N64C_DO_FRAG_TAG_BUG;
    }
    n64c_options_ask(&wanted, what);
    SoundElement_PlayFlatSound(3713);
}

/* RESET TO N64 FIDELITY asks first. YES on the confirm page runs reset_to_n64_fidelity. */
static void ask_fidelity_reset(void) { SmXlate_SwitchScreen(OPT_PAGE_FIDELITY_RESET); }

#define GAME_MATCH_ROWS \
    {.kind = ROW_LIST, .section = 0, .caption = "BLOOD COLOR:", .values = k_blood_colors, .what = N64C_DO_GAME_SETTINGS, \
     .read = blood_read, .write = blood_write, .game = N64C_GAME_BLOOD_COLOR}, \
    {.kind = ROW_LIST, .section = 0, .caption = "2 PLAYER LAYOUT:", .values = k_two_player_layouts, \
     .what = N64C_DO_GAME_SETTINGS, .read = layout_read, .write = layout_write, .game = N64C_GAME_TWO_PLAYER_LAYOUT}, \
    {.kind = ROW_OPEN, .section = 0, .caption = "BOT CONFIGURATION", .opens = GAME_PAGE_BOTS}

#define GAME_SKIP_INTRO_OPTION \
    {.kind = ROW_LIST, .section = 1, .caption = "SKIP INTRO:", .values = k_toggles, .what = N64C_DO_SKIP_INTRO, \
     .read = skip_intro_read, .write = skip_intro_write}

#define GAME_CENSORED_OPTION \
    {.kind = ROW_LIST, .section = 1, .caption = "CENSORED MODELS:", .values = k_toggles, .what = N64C_DO_CENSORED_MODELS, \
     .read = censored_models_read, .write = censored_models_write}

/* The base version the next start runs, among the carts present (n64c_base_versions_set). */
#define GAME_BASE_VERSION_OPTION \
    {.kind = ROW_LIST, .section = 1, .caption = "BASE VERSION:", .values = n64c_base_version_labels, \
     .what = N64C_DO_BASE_VERSION, .read = base_version_read, .write = base_version_write}

#define GAME_LANGUAGE_OPTION \
    {.kind = ROW_LIST, .section = 1, .caption = "LANGUAGE:", .values = n64c_menu_language_labels, \
     .what = N64C_DO_FRONTEND_LANGUAGE, .read = language_read, .write = language_write}

#define GAME_MOD_OPTION \
    {.kind = ROW_FS_GAME, .section = 1, .caption = "MOD PACK:"}

#define GAME_N64_ROWS \
    {.kind = ROW_PAK, .section = 2, .caption = "CONTROLLER PAK:", .values = k_toggles, .what = N64C_PAK_CONTROLLER}, \
    {.kind = ROW_PAK, .section = 2, .caption = "EXPANSION PAK:", .values = k_toggles, .what = N64C_PAK_EXPANSION}, \
    {.kind = ROW_LIST, .section = 3, .caption = "ENHANCED MENUS:", .values = k_toggles, .what = N64C_DO_ENHANCED_MENUS, \
     .read = enhanced_read, .write = enhanced_write}, \
    {.kind = ROW_LIST, .section = 3, .caption = "FRAG TAG BUG:", .values = k_toggles, .what = N64C_DO_FRAG_TAG_BUG, \
     .read = frag_tag_bug_read, .write = frag_tag_bug_write}, \
    {.kind = ROW_LIST, .section = 3, .caption = "WIDESCREEN:", .values = k_toggles, .what = N64C_DO_WIDESCREEN, \
     .read = wide_read, .write = wide_write, .requires = N64C_VIDEO_WIDESCREEN}, \
    {.kind = ROW_LIST, .section = 3, .caption = "WEAPON DETAIL:", .values = k_weapon_models, .what = N64C_DO_WEAPON_MODELS, \
     .read = weapon_models_read, .write = weapon_models_write}, \
    {.kind = ROW_LIST, .section = 3, .caption = "3 PLAYER LAYOUT:", .values = k_three_player_layouts, \
     .what = N64C_DO_THREE_PLAYER_LAYOUT, .read = three_player_read, .write = three_player_write}, \
    {.kind = ROW_OPEN, .section = 3, .caption = "RESET TO N64 FIDELITY", .activate = ask_fidelity_reset}

static const OptRow k_game_rows[] = {
    GAME_MATCH_ROWS, GAME_SKIP_INTRO_OPTION, GAME_MOD_OPTION, GAME_N64_ROWS, {.kind = ROW_BACK}
};
static const OptRow k_game_cart_rows[] = {
    GAME_MATCH_ROWS, GAME_SKIP_INTRO_OPTION, GAME_CENSORED_OPTION, GAME_MOD_OPTION, GAME_N64_ROWS, {.kind = ROW_BACK}
};
static const OptRow k_game_cart_base_rows[] = {
    GAME_MATCH_ROWS, GAME_SKIP_INTRO_OPTION, GAME_BASE_VERSION_OPTION, GAME_CENSORED_OPTION,
    GAME_MOD_OPTION, GAME_N64_ROWS, {.kind = ROW_BACK}
};
static const OptRow k_game_locale_rows[] = {
    GAME_MATCH_ROWS, GAME_SKIP_INTRO_OPTION, GAME_LANGUAGE_OPTION,
    GAME_CENSORED_OPTION, GAME_MOD_OPTION, GAME_N64_ROWS, {.kind = ROW_BACK}
};
static const OptRow k_game_locale_base_rows[] = {
    GAME_MATCH_ROWS, GAME_SKIP_INTRO_OPTION, GAME_LANGUAGE_OPTION, GAME_BASE_VERSION_OPTION,
    GAME_CENSORED_OPTION, GAME_MOD_OPTION, GAME_N64_ROWS, {.kind = ROW_BACK}
};
#undef GAME_BASE_VERSION_OPTION
#undef GAME_LANGUAGE_OPTION
#undef GAME_MATCH_ROWS
#undef GAME_SKIP_INTRO_OPTION
#undef GAME_CENSORED_OPTION
#undef GAME_MOD_OPTION
#undef GAME_N64_ROWS

static int bots_available(void)
{
    int i;
    if (NativeOptions_GameMode() != 0) return 0;
    for (i = 0; i < 8; ++i)
        if (NativeOptions_IsBotSeated(i)) return 1;
    return 0;
}

static OptNode *find(OptNode *node, int id);
static void take_out(OptNode *node);
static void put_last(OptNode *parent, OptNode *node);
static OptText *caption_of(OptNode *row);
static OptText *button_caption(const char *what, OptNode *row);
static void set_button_caption(OptText *caption, const char *text, s16 width);
static void widen_node_tree(OptNode *node, s16 old_w, s16 new_w);
static void fit_row_choice_bars(OptNode *row, s16 new_w);

static void link_vertical(OptNode *const *rows, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        OptElement *row = (OptElement *)(void *)rows[i];
        row->links[0] = opt_node_set(rows[(i + count - 1) % count]);
        row->links[1] = opt_node_set(rows[(i + 1) % count]);
    }
}

/* An added archive button owns its label and highlight bar. */
typedef struct {
    OptElement row;
    OptText caption;
    OptChoice bar;
} ArchiveButton;

static void add_archive_button(ArchiveButton *added, OptNode *panel, OptElement *first, int id, const char *text)
{
    const OptText *label = caption_of(&first->node);
    const OptNode *bar = opt_child(&first->node);

    while (bar && bar->kind != KIND_CHOICE) bar = opt_next(bar);
    if (!label || !bar) abort();

    added->row = *first;
    added->row.node.id = id;
    opt_set_next(&added->row.node, NULL);
    opt_set_child(&added->row.node, NULL);
    added->row.links[2] = added->row.links[3] = opt_node_set(NULL);
    added->row.linked_id = 0;

    added->caption = *label;
    opt_set_next(&added->caption.node, NULL);
    set_button_caption(&added->caption, text, added->row.node.w);
    added->bar = *(const OptChoice *)(const void *)bar;
    opt_set_next(&added->bar.node, NULL);
    put_last(&added->row.node, &added->caption.node);
    put_last(&added->row.node, &added->bar.node);
    put_last(panel, &added->row.node);
}

enum { MAIN_STOCK_ROWS = 4 };
/* The node id of the GAME OPTIONS row on a cart with no Blood Color row to turn into one: the port's own copy. */
enum { OPT_GATEWAY_GAME_ROW = 3203 };
/* What the game's own handlers choose for the rows that stay the game's: Sound Options and Player Options. */
enum { GATEWAY_RESULT_SOUND = 13, GATEWAY_RESULT_PLAYER = 12 };

static const OptGatewayIds *gateway_ids(const OptCart *cart, s32 page)
{
    if (page != GAME_PAGE_COMPACT_OPTIONS && page != GAME_PAGE_TAB_OPTIONS) {
        fprintf(stderr, "boot-options: pause gateway refused: screen %d is not a gateway screen\n", page);
        abort();
    }
    return page == GAME_PAGE_COMPACT_OPTIONS ? cart->compact : cart->tab;
}

static int gateway_game_id(const OptGatewayIds *ids) { return ids->blood ? ids->blood : OPT_GATEWAY_GAME_ROW; }

/* A row the port hides but keeps in the tree, for the cartridge's builders and commit handlers. */
static void hide_gateway_row(OptNode *row, int disable)
{
    row->flags &= (u16)~(NODE_VISIBLE | NODE_LINKED);
    if (disable) row->flags |= NODE_DISABLED;
    OptElement *element = (OptElement *)(void *)row;
    for (size_t i = 0; i < sizeof element->links / sizeof *element->links; ++i) element->links[i] = opt_node_set(NULL);
}

/* The GAME OPTIONS row of a gateway screen: the cart's Blood Color row, which the screen keeps, or on a cart with
 * none a copy of the Video row, taken before the game wraps it. */
static OptNode *gateway_game_row(const OptCart *cart, const OptGatewayIds *ids, OptRoot *root, OptNode *video)
{
    static ArchiveButton copies[2];
    if (ids->blood) return cart_need("pause gateway", cart, opt_child(&root->node), ids->blood);
    ArchiveButton *copy = &copies[ids == cart->compact ? 0 : 1];
    add_archive_button(copy, opt_parent(video), (OptElement *)(void *)video, OPT_GATEWAY_GAME_ROW, "GAME OPTIONS");
    return &copy->row.node;
}

enum { TAB_LOADOUT_MAX_WEAPONS = 5, TAB_LOADOUT_PORTRAIT_ID = 3230, TAB_LOADOUT_WEAPON_BASE_ID = 3231 };

typedef struct {
    OptGradient portrait_bg;
    OptImage portrait;
    OptGradient weapon_bg[TAB_LOADOUT_MAX_WEAPONS];
    OptImage weapon[TAB_LOADOUT_MAX_WEAPONS];
} TabLoadoutWidgets;

static void init_loadout_gradient(OptGradient *g, s16 x, s16 y, s16 w, s16 h, u32 top, u32 bottom)
{
    memset(g, 0, sizeof *g);
    g->node.id = -1;
    g->node.kind = KIND_GRADIENT;
    g->node.alpha = 255;
    g->node.flags = NODE_VISIBLE | 4;
    g->node.x = x;
    g->node.y = y;
    g->node.w = w;
    g->node.h = h;
    g->node.scale_x = 1.0f;
    g->node.scale_y = 1.0f;
    g->colors[0] = top;
    g->colors[1] = top;
    g->colors[2] = bottom;
    g->colors[3] = bottom;
}

static void init_loadout_image(OptImage *img, s16 id, s16 x, s16 y, s16 w, s16 h, u8 alpha, s32 image_id)
{
    memset(img, 0, sizeof *img);
    img->node.id = id;
    img->node.kind = KIND_IMAGE;
    img->node.alpha = alpha;
    img->node.flags = NODE_VISIBLE | 4 | 2;
    img->node.x = x;
    img->node.y = y;
    img->node.w = w;
    img->node.h = h;
    img->node.scale_x = 1.0f;
    img->node.scale_y = 1.0f;
    img->image = image_id;
}

/* Populate the Screen 22 upper-left console opening (matching sibling 902 at x=16, y=13, w=66, h=80) with the
 * active player's character portrait on the left and stacked weapon loadout icons on the right. Hides the
 * placeholder header cleanly when no loadout is available. */
static void populate_tab_loadout_header(OptNode *top, const OptGatewayIds *ids)
{
    static TabLoadoutWidgets loadout;
    OptNode *header = ids->header ? find(top, ids->header) : NULL;
    if (!header) return;

    /* Detach any previously linked static loadout widgets and hide the archive's placeholder children. */
    OptNode *prev = NULL;
    for (OptNode *child = opt_child(header); child;) {
        OptNode *next = opt_next(child);
        const int is_static = (uintptr_t)child >= (uintptr_t)&loadout &&
                              (uintptr_t)child < (uintptr_t)(&loadout + 1);
        if (is_static) {
            if (prev) opt_set_next(prev, next);
            else opt_set_child(header, next);
            opt_set_parent(child, NULL);
            opt_set_next(child, NULL);
        } else {
            child->flags &= (u16)~NODE_VISIBLE;
            prev = child;
        }
        child = next;
    }

    int portrait = -1;
    int weapons[TAB_LOADOUT_MAX_WEAPONS];
    const int weapon_count = NativeOptions_GetPauseLoadout(&portrait, weapons, TAB_LOADOUT_MAX_WEAPONS);
    if (portrait < 0 && weapon_count <= 0) {
        header->flags &= (u16)~NODE_VISIBLE;
        return;
    }

    header->x = 16;
    header->y = 13;
    header->w = 66;
    header->h = 80;
    header->offset_x = 0;
    header->offset_y = 0;
    header->scale_x = 1.0f;
    header->scale_y = 1.0f;
    header->alpha = 255;
    header->flags |= NODE_VISIBLE;

    if (portrait >= 0) {
        init_loadout_gradient(&loadout.portrait_bg, 2, 4, 30, 72, 0x980A120Au, 0xB8040806u);
        put_last(header, &loadout.portrait_bg.node);
        init_loadout_image(&loadout.portrait, TAB_LOADOUT_PORTRAIT_ID, 3, 24, 28, 32, 245, portrait);
        put_last(header, &loadout.portrait.node);
    }
    const int shown = weapon_count > TAB_LOADOUT_MAX_WEAPONS ? TAB_LOADOUT_MAX_WEAPONS : weapon_count;
    for (int i = 0; i < shown; ++i) {
        const s16 slot_y = (s16)(4 + i * 14);
        init_loadout_gradient(&loadout.weapon_bg[i], 34, slot_y, 30, 12, 0xA80C180Cu, 0xC0060E06u);
        put_last(header, &loadout.weapon_bg[i].node);
        init_loadout_image(&loadout.weapon[i], (s16)(TAB_LOADOUT_WEAPON_BASE_ID + i), 36, (s16)(slot_y + 1), 26, 10,
                           235, weapons[i]);
        put_last(header, &loadout.weapon[i].node);
    }
}

static void merge_game_gateway(OptRoot *root, s32 page, const OptCart *cart, const OptGatewayIds *ids, OptNode *game)
{
    const char *what = "pause gateway";
    const int compact = page == GAME_PAGE_COMPACT_OPTIONS;
    OptNode *top = opt_child(&root->node);
    OptNode *panel = opt_parent(game);
    OptNode *rows[] = {cart_need(what, cart, top, ids->video), cart_need(what, cart, top, ids->sound),
                       cart_need(what, cart, top, ids->control), game, cart_need(what, cart, top, ids->back)};
    const size_t count = sizeof rows / sizeof *rows;

    set_button_caption(button_caption(what, rows[1]), "SOUND OPTIONS", rows[1]->w);
    set_button_caption(button_caption(what, game), "GAME OPTIONS", game->w);
    if (ids->blood) take_out(cart_need(what, cart, opt_child(game), ids->blood_value));
    /* Keep gamma and pause-root action widgets in the tree for cartridge builders and commit handlers, but hide them. */
    hide_gateway_row(cart_need(what, cart, top, ids->gamma), 0);
    hide_gateway_row(cart_need(what, cart, top, ids->quit), 1);
    if (!compact) {
        take_out(cart_need(what, cart, top, ids->bot));
        hide_gateway_row(cart_need(what, cart, top, ids->skip), 1);
        panel->y = (s16)((root->node.h - panel->h) / 2);
    }
    const OptText *ref = button_caption(what, game);
    for (size_t i = 0; i < count; ++i) {
        OptText *cap = button_caption(what, rows[i]);
        cap->font = ref->font;
        cap->style = ref->style;
        cap->focus_font = ref->focus_font;
        cap->focus_style = ref->focus_style;
        cap->off_font = ref->off_font;
        cap->off_style = ref->off_style;
        cap->node.scale_x = 1.0f;
        cap->node.scale_y = 1.0f;
        cap->node.x = 0;
        cap->node.offset_x = 0;
        cap->node.w = rows[i]->w;
        cap->node.y = ref->node.y;
        cap->node.h = ref->node.h;
        cap->align = (u8)((cap->align & ~ALIGN_MASK) | ALIGN_CENTRE);
        if (rows[i]->h < game->h) rows[i]->h = game->h;
    }
    OptNode *back = rows[count - 1];
    options_set_back_caption(button_caption(what, back), back->w);
    int slot = 0;
    for (size_t i = 0; i < count; ++i)
        if (rows[i]->h > slot) slot = rows[i]->h;
    options_layout_slots(panel, NULL, NULL, rows, count, slot);
    link_vertical(rows, count);
    root->focus = opt_node_set(rows[0]);
    if (!compact) populate_tab_loadout_header(top, ids);
    SmpButton_WrapButtonWidget(game->id);
}

int NativeOptions_GatewayChoice(int page, int row, int *choice)
{
    if (row < 0 || (page != GAME_PAGE_COMPACT_OPTIONS && page != GAME_PAGE_TAB_OPTIONS)) return 0;
    const OptCart *cart = running_cart("pause gateway");
    const OptGatewayIds *ids = gateway_ids(cart, page);
    if (row == ids->video) *choice = OPT_PAGE_VIDEO;
    else if (row == ids->sound) *choice = page == GAME_PAGE_TAB_OPTIONS ? OPT_PAGE_SOUND : GATEWAY_RESULT_SOUND;
    else if (row == ids->control) *choice = GATEWAY_RESULT_PLAYER;
    else if (row == gateway_game_id(ids)) *choice = OPT_PAGE_GAME;
    else if (page == GAME_PAGE_COMPACT_OPTIONS && row == ids->back) *choice = -1;
    else return 0;
    return 1;
}

/* QUIT GAME asks the host to close the game once the Main Menu whoosh completes. There is no confirmation page. */
void NativeOptions_QuitGame(void)
{
    n64c_options_ask(NULL, N64C_DO_QUIT);
}

/* Archive page 3 (Main Menu): panel fade gradient id is 36 across all five ROM editions;
 * 5 rows * 14px slot + 4 * 3px gap + 2 * 8px padding = 98px, rounded to 8px scanline stripes = 104px. */
enum { MAIN_PANEL_WIDTH = 156, MAIN_PANEL_HEIGHT = 104, MAIN_ROW_SLOT = 14, MAIN_FADE_GRADIENT_ID = 36 };

/* The main menu (page 3) shows five rows in this order: ENTER TRIALS, ARCADE MODE, PLAYER STATS, OPTIONS, QUIT GAME.
 * Every other row of the archive page leaves the panel. Controller Pak lives under OPTIONS.
 * The panel uses a clean, balanced width centered on the screen with consistent x alignment and zero extra chrome. */
void NativeOptions_ConfigureMainRows(void *screen, int panel_id, int pattern_id, int trials_id, int arcade_id,
                                     int stats_id, int options_id)
{
    /* Page 3 has one live instance. The game's button wrapper owns its own allocation. */
    static ArchiveButton exit_row;
    static OptImage stripes[OPT_EXTRA_STRIPES];
    static const char *const captions[MAIN_STOCK_ROWS] = {"ENTER TRIALS", "ARCADE MODE", "PLAYER STATS", "OPTIONS"};
    const int ids[MAIN_STOCK_ROWS] = {trials_id, arcade_id, stats_id, options_id};
    OptRoot *root = screen;
    OptNode *panel = find(opt_child(&root->node), panel_id);
    OptNode *pattern = find(opt_child(panel), pattern_id);
    OptNode *rows[MAIN_STOCK_ROWS + 1];
    OptNode *next;

    for (size_t i = 0; i < MAIN_STOCK_ROWS; ++i) {
        rows[i] = find(opt_child(panel), ids[i]);
        if (!rows[i]) abort();
    }
    for (OptNode *node = opt_child(panel); node; node = next) {
        next = opt_next(node);
        if (!(node->flags & NODE_LINKED) || node->id == pattern_id) continue;
        size_t i = 0;
        while (i < MAIN_STOCK_ROWS && rows[i] != node) ++i;
        if (i == MAIN_STOCK_ROWS) take_out(node);
    }
    if (panel->w < MAIN_PANEL_WIDTH && MAIN_PANEL_WIDTH <= options_panel_max_width(root->node.w))
        widen_node_tree(panel, panel->w, MAIN_PANEL_WIDTH);
    panel->x = (s16)options_panel_x(root->node.w, panel->w);
    panel->offset_x = 0;
    panel->h = MAIN_PANEL_HEIGHT;
    if (pattern) {
        pattern->x = 0;
        pattern->offset_x = 0;
    }
    for (size_t i = 0; i < MAIN_STOCK_ROWS; ++i) {
        if (rows[i]->w != panel->w) widen_node_tree(rows[i], rows[i]->w, panel->w);
        fit_row_choice_bars(rows[i], panel->w);
        rows[i]->x = 0;
        rows[i]->offset_x = 0;
        set_button_caption(caption_of(rows[i]), captions[i], rows[i]->w);
    }
    add_archive_button(&exit_row, panel, (OptElement *)(void *)rows[0], MAIN_EXIT_ROW, "QUIT GAME");
    exit_row.row.node.x = 0;
    exit_row.row.node.offset_x = 0;
    rows[MAIN_STOCK_ROWS] = &exit_row.row.node;
    options_layout_slots_pad_bg(panel, pattern, stripes, rows, MAIN_STOCK_ROWS + 1, MAIN_ROW_SLOT,
                                OPT_ROW_GAP, OPT_PANEL_PADDING, MAIN_FADE_GRADIENT_ID);
    link_vertical(rows, MAIN_STOCK_ROWS + 1);
    root->focus = opt_node_set(rows[0]);
    SmpButton_WrapButtonWidget(MAIN_EXIT_ROW);
}
