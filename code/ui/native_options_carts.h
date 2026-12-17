/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The node ids the Enhanced options code reads from each cartridge's menu archive, one table per cart. The running
 * cart's id (n64c_base_version_id of n64c_base_version_running) selects the table, and no page ever guesses an id from
 * the shape, order, caption or language of what it finds. Every id below was read from the five cartridge archives
 * (archive header at ROM 0x200000, its screen table, each screen's node tree). US rev A, US and EU share their
 * screens, so they share one table. An id of 0 means the cart has no such node. Included by native_options.c. */

/* The pause gateway screens: the compact one (screen 11, the pause Options) and the TAB one (screen 22). */
typedef struct OptGatewayIds {
    s16 blood, blood_value;       /* the Blood Color row the port turns into GAME OPTIONS, and its value text */
    s16 sound, video, video_value; /* the Sound row, the Resolution row the port turns into VIDEO OPTIONS, its value */
    s16 gamma, control, back, quit; /* Brightness, Player Options, the row that leaves, Quit */
    s16 skip, bot;                /* the TAB screen's Skip Map and Bot Configuration rows */
    s16 header;                   /* the TAB screen's upper-left metallic inset header group (0 on compact) */
} OptGatewayIds;

/* The Cheats screen (28). Each cheat row names its value text, and the port copies the first for its own two rows. */
typedef struct OptCheatRow { s16 row, value; } OptCheatRow;
typedef struct OptCheatsIds {
    s16 panel, fade, stripes, back, enter;
    OptCheatRow cheats[4];
} OptCheatsIds;

/* A volume screen: the two slider rows and their bars. */
typedef struct OptSoundIds { s16 screen, rows[2], bars[2]; } OptSoundIds;

/* The Player Options screen (5): the selector row that chooses the player, its caption text, and the row's two
 * arrowheads. The archive gives the arrowheads no node id (65535, as it does the player's own art), so the table names
 * each by its place among the row's children, counted from 0. Every cart lists the caption first, then the right
 * arrowhead, then the left, then the row's choice. */
typedef struct OptSelectorIds { s16 row, label; u8 arrow_left, arrow_right; } OptSelectorIds;

/* A Back row the archive names: the screen it is on and its id. */
typedef struct OptBackRow { s16 screen, row; } OptBackRow;

typedef struct OptCart {
    const char *id;
    const OptLook *page4;
    const OptGatewayIds *compact, *tab;
    const OptCheatsIds *cheats;
    const OptSelectorIds *selector;
    OptSoundIds sound;              /* the volume screen of a match (13) */
    s16 pause_rows[4], pause_skip;  /* the pause menu (screen 1) in menu order, and the Skip Map row among them */
    const OptBackRow *backs;
    size_t back_count;
} OptCart;

static const OptGatewayIds k_gateway_compact_us = {.blood = 443, .blood_value = 444, .sound = 445, .video = 446,
    .video_value = 447, .gamma = 448, .control = 450, .back = 451, .quit = 452};
static const OptGatewayIds k_gateway_tab_us = {.blood = 885, .blood_value = 886, .sound = 887, .video = 888,
    .video_value = 889, .gamma = 890, .control = 892, .back = 893, .quit = 895, .skip = 894, .bot = 896, .header = 903};
static const OptGatewayIds k_gateway_compact_eux = {.blood = 447, .blood_value = 448, .sound = 449, .video = 450,
    .video_value = 451, .gamma = 452, .control = 454, .back = 455, .quit = 456};
static const OptGatewayIds k_gateway_tab_eux = {.blood = 889, .blood_value = 890, .sound = 891, .video = 892,
    .video_value = 893, .gamma = 894, .control = 896, .back = 897, .quit = 899, .skip = 898, .bot = 900, .header = 907};
/* DE has no Blood Color row (it carries no blood setting). */
static const OptGatewayIds k_gateway_compact_de = {.sound = 441, .video = 442, .video_value = 443, .gamma = 444,
    .control = 446, .back = 447, .quit = 448};
static const OptGatewayIds k_gateway_tab_de = {.sound = 889, .video = 887, .video_value = 888, .gamma = 881,
    .control = 890, .back = 883, .quit = 885, .skip = 884, .bot = 886, .header = 897};

static const OptCheatsIds k_cheats_us = {.panel = 936, .fade = 937, .stripes = 938, .back = 940, .enter = 950,
    .cheats = {{948, 949}, {945, 946}, {941, 942}, {943, 944}}};
static const OptCheatsIds k_cheats_eux = {.panel = 940, .fade = 941, .stripes = 942, .back = 954, .enter = 946,
    .cheats = {{944, 945}, {947, 948}, {950, 951}, {952, 953}}};
static const OptCheatsIds k_cheats_de = {.panel = 930, .fade = 931, .stripes = 932, .back = 934, .enter = 944,
    .cheats = {{942, 943}, {939, 940}, {935, 936}, {937, 938}}};

static const OptSelectorIds k_selector_us = {.row = 94, .label = 95, .arrow_left = 2, .arrow_right = 1};
static const OptSelectorIds k_selector_eux = {.row = 98, .label = 99, .arrow_left = 2, .arrow_right = 1};
static const OptSelectorIds k_selector_de = {.row = 92, .label = 93, .arrow_left = 2, .arrow_right = 1};

/* The archive's Back rows, on every screen that has one. Each is a button whose caption the port replaces. */
static const OptBackRow k_backs_us[] = {
    {4, 80}, {5, 96}, {6, 115}, {9, 316}, {12, 456}, {13, 467}, {19, 650}, {19, 664}, {19, 679}, {19, 682},
    {21, 875}, {27, 934}, {28, 940}, {30, 977}};
static const OptBackRow k_backs_eux[] = {
    {4, 92}, {5, 100}, {6, 119}, {9, 320}, {12, 460}, {13, 476}, {19, 659}, {19, 670}, {19, 687}, {19, 698},
    {21, 879}, {27, 934}, {28, 954}, {30, 981}};
static const OptBackRow k_backs_de[] = {
    {4, 80}, {5, 94}, {6, 113}, {9, 314}, {12, 452}, {13, 463}, {19, 651}, {19, 661}, {19, 701}, {19, 704},
    {21, 871}, {27, 928}, {28, 934}, {30, 971}};

#define OPT_COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define OPT_CART_US(cart_id) {.id = cart_id, .page4 = &k_main_look, .compact = &k_gateway_compact_us, \
    .tab = &k_gateway_tab_us, .cheats = &k_cheats_us, .selector = &k_selector_us, \
    .sound = {13, {469, 471}, {470, 472}}, \
    .pause_rows = {64, 60, 62, 65}, .pause_skip = 62, .backs = k_backs_us, .back_count = OPT_COUNT(k_backs_us)}
static const OptCart k_carts[] = {
    OPT_CART_US("us-rev1"), OPT_CART_US("us"), OPT_CART_US("eu"),
    {.id = "eu-x", .page4 = &k_main_look_eux, .compact = &k_gateway_compact_eux, .tab = &k_gateway_tab_eux,
     .cheats = &k_cheats_eux, .selector = &k_selector_eux, .sound = {13, {472, 474}, {473, 475}},
     .pause_rows = {67, 62, 64, 66}, .pause_skip = 64, .backs = k_backs_eux, .back_count = OPT_COUNT(k_backs_eux)},
    {.id = "de", .page4 = &k_main_look_de, .compact = &k_gateway_compact_de, .tab = &k_gateway_tab_de,
     .cheats = &k_cheats_de, .selector = &k_selector_de, .sound = {13, {465, 467}, {466, 468}},
     .pause_rows = {64, 60, 62, 65}, .pause_skip = 62, .backs = k_backs_de, .back_count = OPT_COUNT(k_backs_de)},
};

static const OptCart *cart_of(const char *id)
{
    for (size_t i = 0; id && i < OPT_COUNT(k_carts); ++i)
        if (!strcmp(k_carts[i].id, id)) return &k_carts[i];
    return NULL;
}

/* The table of the cart the game runs. A cart with no table is a stop that names it. */
static const OptCart *running_cart(const char *what)
{
    const char *id = n64c_base_version_id(n64c_base_version_running());
    const OptCart *cart = cart_of(id);
    if (!cart) {
        fprintf(stderr, "boot-options: %s refused: no node id table for cart %s\n", what, id ? id : "(none)");
        abort();
    }
    return cart;
}
