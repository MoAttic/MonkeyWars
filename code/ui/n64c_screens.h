/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The screen registry: one table in which each game screen (the cartridge's archive owners and the native options
 * pages appended after them) declares what it is and what it needs. Menu, input and renderer ask the registry. No
 * other code compares an owner id with a number.
 *
 *   backdrop   what the frontend draws behind the page (N64C_BACKDROP_NONE: not a frontend page).
 *   pause      the part the screen plays inside a pause session (N64C_PAUSE_NONE: it is never shown there).
 *   pause_zoom how much larger the pause panel is drawn so its rows read at the frontend's size (0: not zoomed).
 *   needs      N64C_NEEDS_* bits.
 *
 * A page that is not in the table is a defect: the lookup returns NULL and the caller reports it by name. */
#ifndef N64C_SCREENS_H
#define N64C_SCREENS_H

#ifdef __cplusplus
extern "C" {
#endif

enum { N64C_BACKDROP_NONE, N64C_BACKDROP_ORIGINAL, N64C_BACKDROP_ROCK };

/* Container layout kind (n64c_container.h) for the Enhanced Menus console screens. A rock page with no console (the
 * Main Menu and every options page) is NONE: its stone covers the whole window behind the cartridge's own amber panel,
 * placed by the widescreen item rules (native_ui_place.h), as the cartridge draws it. */
enum {
    N64C_SCREEN_CONTAINER_NONE = 0,
    N64C_SCREEN_CONTAINER_SPLIT_RAIL = 1,
    N64C_SCREEN_CONTAINER_THREE_COLUMN = 2,
    /* A whole 4:3 page (the Controller Pak) stretched to the window as a nine rect: the corner columns keep the
     * cartridge's proportion, the middle takes the extra width, and the stone fills the window. */
    N64C_SCREEN_CONTAINER_NINE_PAGE = 3
};

/* ROOT is the pause menu itself, CONFIRM its Quit and Restart confirmations (both laid out in the pause panel),
 * UNATTACHED the pause root before the archive page attaches, PAGE every other screen a pause session opens. */
enum { N64C_PAUSE_NONE, N64C_PAUSE_PAGE, N64C_PAUSE_ROOT, N64C_PAUSE_CONFIRM, N64C_PAUSE_UNATTACHED };

enum {
    N64C_NEEDS_TITLE_PRESS = 1,    /* waits for the press that leaves the title (the Press Any Button page) */
    N64C_NEEDS_RAW_BUTTONS = 2,    /* the screen's own code reads N64 L, R, C-left and C-right (the cheat code) */
    N64C_NEEDS_BORDER_CROP = 4,    /* cartridge art whose VI overscan border is cropped in every mode */
    N64C_NEEDS_WIDE_RIGHT_BAR = 8, /* a symmetric Machine Console Frame: the right console mirrors the left one */
    N64C_NEEDS_OVERLAY_CHILDREN = 16, /* the options pages it opens are drawn as overlays over it (the pause tabs) */
    N64C_NEEDS_SOLID_BACKDROP = 32, /* its rock covers everything drawn before it: no 3D view shows through (the
                                       port's options pages, over the live match when opened from the pause tabs) */
    N64C_NEEDS_DPAD_STICK = 64,     /* its pickers move on the stick alone: the d-pad steers them through the stick */
    N64C_NEEDS_PAK_QUARTERS = 128,  /* a Controller Pak page: on a wide window its wood and four quarters spread out */
};

typedef struct {
    int owner;
    const char *name;
    unsigned char backdrop, pause;
    unsigned char needs;
    unsigned char container;
    float pause_zoom;
} N64cScreen;

/* The container kind a rock screen draws in once the Pause Bay (owner 22) is open under it. The bay is a split rail page, so
 * what a pause session opens over it takes the bay's rails and glass, the Trial Catalog family, instead of floating in a
 * bare rock page next to them: its Quit and Restart confirmations and every cartridge page it opens. The port's own
 * options pages (N64C_NEEDS_SOLID_BACKDROP) are native panels over a solid rock and keep their own page. A screen that
 * already has a container keeps it. */
static inline int n64c_screen_pause_bay_container(const N64cScreen *screen, int kind, int pause_active, int bay_open)
{
    if (kind != N64C_SCREEN_CONTAINER_NONE || !pause_active || !bay_open || !screen ||
        screen->backdrop != N64C_BACKDROP_ROCK)
        return kind;
    if (screen->pause == N64C_PAUSE_CONFIRM ||
        (screen->pause == N64C_PAUSE_PAGE && !(screen->needs & N64C_NEEDS_SOLID_BACKDROP)))
        return N64C_SCREEN_CONTAINER_SPLIT_RAIL;
    return kind;
}

#define N64C_PAUSE_PANEL_ZOOM 1.0f /* the pause panel's text stays at its own compact 1x scale inside the pause box */

/* The screen with this owner id, or NULL when the registry does not know it. */
static inline const N64cScreen *n64c_screen_find(int owner)
{
#define N64C_ZOOM N64C_PAUSE_PANEL_ZOOM
#define N64C_CN N64C_SCREEN_CONTAINER_NONE
#define N64C_CS N64C_SCREEN_CONTAINER_SPLIT_RAIL
#define N64C_CT N64C_SCREEN_CONTAINER_THREE_COLUMN
#define N64C_CP N64C_SCREEN_CONTAINER_NINE_PAGE
    static const N64cScreen screens[] = {
        {-1, "Pause root before its page attaches", N64C_BACKDROP_NONE, N64C_PAUSE_UNATTACHED, 0, N64C_CN, N64C_ZOOM},
        {0, "Intro and legal", N64C_BACKDROP_ORIGINAL, N64C_PAUSE_NONE, 0, N64C_CN, 0},
        {1, "Title and pause root", N64C_BACKDROP_ORIGINAL, N64C_PAUSE_ROOT, N64C_NEEDS_BORDER_CROP, N64C_CN, N64C_ZOOM},
        {2, "Title backdrop and logos", N64C_BACKDROP_ORIGINAL, N64C_PAUSE_NONE, 0, N64C_CN, 0},
        {3, "Main menu", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, 0, N64C_CN, 0},
        {4, "Archive options", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, 0, N64C_CN, 0},
        {5, "Player settings", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, 0, N64C_CN, 0},
        {6, "Volume options", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, N64C_NEEDS_SOLID_BACKDROP, N64C_CN, 0},
        {7, "Character select", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, N64C_NEEDS_WIDE_RIGHT_BAR, N64C_CT, 0},
        {8, "Equipment and weapon select", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, N64C_NEEDS_WIDE_RIGHT_BAR, N64C_CT, 0},
        {9, "Scrolling choice", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, 0, N64C_CN, 0},
        {10, "Trial catalog", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, 0, N64C_CS, 0},
        {11, "Compact options", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, N64C_NEEDS_OVERLAY_CHILDREN, N64C_CN, 0},
        {12, "Alternate player setup", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, 0, N64C_CN, 0},
        {13, "Volume sliders", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, 0, N64C_CN, 0},
        {14, "Match menu", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, 0, N64C_CN, 0},
        {15, "Trial map and options", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, 0, N64C_CS, 0},
        {16, "Player stats and selection", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, 0, N64C_CS, 0},
        {17, "Post match results", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, 0, N64C_CN, 0},
        {18, "Results model preview", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, 0, N64C_CS, 0},
        {19, "Controller Pak and profiles", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE,
         N64C_NEEDS_DPAD_STICK | N64C_NEEDS_PAK_QUARTERS, N64C_CP, 0},
        {20, "Scenario and arena setup", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, 0, N64C_CS, 0},
        {21, "Match options", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, 0, N64C_CN, 0},
        {22, "Tabbed options", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE,
         N64C_NEEDS_OVERLAY_CHILDREN | N64C_NEEDS_SOLID_BACKDROP, N64C_CS, 0},
        {23, "Team setup and bot config", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, 0, N64C_CN, 0},
        {24, "Press any button", N64C_BACKDROP_ORIGINAL, N64C_PAUSE_NONE,
         N64C_NEEDS_TITLE_PRESS | N64C_NEEDS_BORDER_CROP, N64C_CN, 0},
        {25, "Options transition", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, 0, N64C_CN, 0},
        {26, "Multiplayer player count", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, 0, N64C_CN, 0},
        {27, "Six choice menu", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, 0, N64C_CN, 0},
        {28, "Extra options and cheats", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, N64C_NEEDS_RAW_BUTTONS, N64C_CN, 0},
        {29, "Controller Pak dialog", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, N64C_NEEDS_PAK_QUARTERS, N64C_CP, 0},
        {30, "Trial reset confirmation", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, 0, N64C_CN, 0},
        {31, "Confirmation", N64C_BACKDROP_ROCK, N64C_PAUSE_CONFIRM, 0, N64C_CN, N64C_ZOOM},
        {32, "Resident actor preview", N64C_BACKDROP_ROCK, N64C_PAUSE_CONFIRM, 0, N64C_CN, N64C_ZOOM},
        {33, "Paired choices", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, 0, N64C_CN, 0},
        {20001, "Options", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, N64C_NEEDS_SOLID_BACKDROP, N64C_CN, 0},
        {20002, "Video options", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, N64C_NEEDS_SOLID_BACKDROP, N64C_CN, 0},
        {20003, "Bindings", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, N64C_NEEDS_SOLID_BACKDROP, N64C_CN, 0},
        {20004, "Player options", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, N64C_NEEDS_SOLID_BACKDROP, N64C_CN, 0},
        {20005, "Game options", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, N64C_NEEDS_SOLID_BACKDROP, N64C_CN, 0},
        {20007, "Advanced video", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, N64C_NEEDS_SOLID_BACKDROP, N64C_CN, 0},
        {20013, "Reset bindings confirmation", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, N64C_NEEDS_SOLID_BACKDROP, N64C_CN, 0},
        {20017, "Menu bindings", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, N64C_NEEDS_SOLID_BACKDROP, N64C_CN, 0},
        {20018, "Multiplayer", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, 0, N64C_CN, 0},
        {20020, "Trials", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, 0, N64C_CN, 0},
        {20021, "Trials input notice", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, 0, N64C_CN, 0},
        {20022, "Assign input devices", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, N64C_NEEDS_SOLID_BACKDROP, N64C_CN, 0},
        {20023, "Input devices", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, N64C_NEEDS_SOLID_BACKDROP, N64C_CN, 0},
        {20027, "Quickmatch player count", N64C_BACKDROP_ROCK, N64C_PAUSE_NONE, 0, N64C_CN, 0},
        {20028, "Sound options", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, N64C_NEEDS_SOLID_BACKDROP, N64C_CN, 0},
        {20030, "Apply changes confirmation", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, N64C_NEEDS_SOLID_BACKDROP, N64C_CN, 0},
        {20031, "Player settings", N64C_BACKDROP_ROCK, N64C_PAUSE_PAGE, N64C_NEEDS_SOLID_BACKDROP, N64C_CN, 0},
    };
    unsigned i; /* declared apart: the decomp's C89 units read the registry too */
#undef N64C_CP
#undef N64C_CT
#undef N64C_CS
#undef N64C_CN
#undef N64C_ZOOM
    for (i = 0; i < sizeof screens / sizeof screens[0]; ++i)
        if (screens[i].owner == owner) return &screens[i];
    return 0;
}

#ifdef __cplusplus
}
#endif
#endif
