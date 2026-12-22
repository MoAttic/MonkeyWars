/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The screen registry: one table in which each game screen (the cartridge's archive owners and the native options
 * pages appended after them) declares what it is and what it needs. Menu, input and renderer ask the registry. No
 * other code compares an owner id with a number.
 *
 *   backdrop   what the frontend draws behind the page (BACKDROP_NONE: not a frontend page).
 *   pause      the part the screen plays inside a pause session (PAUSE_NONE: it is never shown there).
 *   pause_zoom how much larger the pause panel is drawn so its rows read at the frontend's size (0: not zoomed).
 *   needs      NEEDS_* bits.
 *
 * A page that is not in the table is a defect: the lookup returns NULL and the caller reports it by name. */
#ifndef SCREENS_H
#define SCREENS_H

#ifdef __cplusplus
extern "C" {
#endif

enum { BACKDROP_NONE, BACKDROP_ORIGINAL, BACKDROP_ROCK };

/* Layout kind for the Enhanced Menus console screens. A rock page with no console (the
 * Main Menu and every options page) is NONE: its stone covers the whole window behind its panel,
 * which the solved tree of its screen places. */
enum {
    SCREEN_CONTAINER_NONE = 0,
    SCREEN_CONTAINER_SPLIT_RAIL = 1,
    SCREEN_CONTAINER_THREE_COLUMN = 2,
    /* A whole 4:3 page (the Controller Pak) stretched to the window as a nine rect: the corner columns keep the
     * cartridge's proportion, the middle takes the extra width, and the stone fills the window. */
    SCREEN_CONTAINER_NINE_PAGE = 3
};

/* ROOT is the pause menu itself, CONFIRM its Quit and Restart confirmations (both laid out in the pause panel),
 * UNATTACHED the pause root before the archive page attaches, PAGE every other screen a pause session opens. */
enum { PAUSE_NONE, PAUSE_PAGE, PAUSE_ROOT, PAUSE_CONFIRM, PAUSE_UNATTACHED };

#define NEEDS_TITLE_PRESS 1u    /* waits for the press that leaves the title (the Press Any Button page) */
#define NEEDS_RAW_BUTTONS 2u    /* the screen's own code reads the cartridge pad's L, R, C-left and C-right (the cheat code) */
#define NEEDS_BORDER_CROP 4u    /* cartridge art whose VI overscan border is cropped in every mode */
#define NEEDS_WIDE_RIGHT_BAR 8u /* a symmetric Machine Console Frame: the right console mirrors the left one */
#define NEEDS_OVERLAY_CHILDREN 16u /* the options pages it opens are drawn as overlays over it (the pause tabs) */
#define NEEDS_SOLID_BACKDROP 32u /* its rock covers everything drawn before it: no 3D view shows through (the
                                    port's options pages, over the live match when opened from the pause tabs) */
#define NEEDS_DPAD_STICK 64u     /* its pickers move on the stick alone: the d-pad steers them through the stick */
#define NEEDS_PAK_QUARTERS 128u  /* a Controller Pak page: on a wide window its wood and four quarters spread out */

typedef struct {
    int owner;
    const char *name;
    unsigned char backdrop, pause;
    unsigned char needs;
    unsigned char container;
    float pause_zoom;
} MwuiScreen;

/* The container kind a rock screen draws in once the Pause Bay (owner 22) is open under it. The bay is a split rail page, so
 * what a pause session opens over it takes the bay's rails and glass, the Trial Catalog family, instead of floating in a
 * bare rock page next to them: its Quit and Restart confirmations and every cartridge page it opens. The port's own
 * options pages (NEEDS_SOLID_BACKDROP) are native panels over a solid rock and keep their own page. A screen that
 * already has a container keeps it. */
static inline int screen_pause_bay_container(const MwuiScreen *screen, int kind, int pause_active, int bay_open)
{
    if (kind != SCREEN_CONTAINER_NONE || !pause_active || !bay_open || !screen ||
        screen->backdrop != BACKDROP_ROCK)
        return kind;
    if (screen->pause == PAUSE_CONFIRM ||
        (screen->pause == PAUSE_PAGE && !(screen->needs & NEEDS_SOLID_BACKDROP)))
        return SCREEN_CONTAINER_SPLIT_RAIL;
    return kind;
}

#define PAUSE_PANEL_ZOOM 1.0f /* the pause panel's text stays at its own compact 1x scale inside the pause box */

/* The screen with this owner id, or NULL when the registry does not know it. */
static inline const MwuiScreen *screen_find(int owner)
{
#define ZOOM PAUSE_PANEL_ZOOM
#define MWUI_CN SCREEN_CONTAINER_NONE
#define CS SCREEN_CONTAINER_SPLIT_RAIL
#define CT SCREEN_CONTAINER_THREE_COLUMN
#define CP SCREEN_CONTAINER_NINE_PAGE
    static const MwuiScreen screens[] = {
        {-1, "Pause root before its page attaches", BACKDROP_NONE, PAUSE_UNATTACHED, 0, MWUI_CN, ZOOM},
        {0, "Intro and legal", BACKDROP_ORIGINAL, PAUSE_NONE, 0, MWUI_CN, 0},
        {1, "Title and pause root", BACKDROP_ORIGINAL, PAUSE_ROOT, NEEDS_BORDER_CROP, MWUI_CN, ZOOM},
        {2, "Title backdrop and logos", BACKDROP_ORIGINAL, PAUSE_NONE, 0, MWUI_CN, 0},
        {3, "Main menu", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {4, "Archive options", BACKDROP_ROCK, PAUSE_PAGE, 0, MWUI_CN, 0},
        {5, "Player settings", BACKDROP_ROCK, PAUSE_PAGE, 0, MWUI_CN, 0},
        {6, "Volume options", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {7, "Character select", BACKDROP_ROCK, PAUSE_NONE, NEEDS_WIDE_RIGHT_BAR, CT, 0},
        {8, "Equipment and weapon select", BACKDROP_ROCK, PAUSE_NONE, NEEDS_WIDE_RIGHT_BAR, CT, 0},
        {9, "Scrolling choice", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {10, "Trial catalog", BACKDROP_ROCK, PAUSE_NONE, 0, CS, 0},
        {11, "Compact options", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_OVERLAY_CHILDREN, MWUI_CN, 0},
        {12, "Alternate player setup", BACKDROP_ROCK, PAUSE_PAGE, 0, MWUI_CN, 0},
        {13, "Volume sliders", BACKDROP_ROCK, PAUSE_PAGE, 0, MWUI_CN, 0},
        {14, "Match menu", BACKDROP_ROCK, PAUSE_PAGE, 0, MWUI_CN, 0},
        {15, "Trial map and options", BACKDROP_ROCK, PAUSE_NONE, 0, CS, 0},
        {16, "Player stats and selection", BACKDROP_ROCK, PAUSE_NONE, 0, CS, 0},
        {17, "Post match results", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {18, "Results model preview", BACKDROP_ROCK, PAUSE_NONE, 0, CS, 0},
        {19, "Controller Pak and profiles", BACKDROP_ROCK, PAUSE_NONE,
         NEEDS_DPAD_STICK | NEEDS_PAK_QUARTERS, CP, 0},
        {20, "Scenario and arena setup", BACKDROP_ROCK, PAUSE_NONE, 0, CS, 0},
        {21, "Match options", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {22, "Tabbed options", BACKDROP_ROCK, PAUSE_PAGE,
         NEEDS_OVERLAY_CHILDREN | NEEDS_SOLID_BACKDROP, CS, 0},
        {23, "Team setup and bot config", BACKDROP_ROCK, PAUSE_PAGE, 0, MWUI_CN, 0},
        {24, "Press any button", BACKDROP_ORIGINAL, PAUSE_NONE,
         NEEDS_TITLE_PRESS | NEEDS_BORDER_CROP, MWUI_CN, 0},
        {25, "Options transition", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {26, "Multiplayer player count", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {27, "Six choice menu", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {28, "Cheats archive", BACKDROP_ROCK, PAUSE_PAGE, 0, MWUI_CN, 0},
        {29, "Controller Pak dialog", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_PAK_QUARTERS, CP, 0},
        {30, "Trial reset confirmation", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {31, "Confirmation", BACKDROP_ROCK, PAUSE_CONFIRM, 0, MWUI_CN, ZOOM},
        {32, "Resident actor preview", BACKDROP_ROCK, PAUSE_CONFIRM, 0, MWUI_CN, ZOOM},
        {33, "Paired choices", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {20001, "Options", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20002, "Video options", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20003, "Bindings", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20004, "Player options", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20005, "Game options", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20007, "Advanced video", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20013, "Reset bindings confirmation", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20017, "Menu bindings", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20018, "Multiplayer", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {20020, "Trials", BACKDROP_ROCK, PAUSE_PAGE, 0, MWUI_CN, 0},
        {20021, "Trials input notice", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {20022, "Assign input devices", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20023, "Input devices", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20027, "Quickmatch player count", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {20028, "Sound options", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20029, "Options detail", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20030, "Apply changes confirmation", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20031, "Player settings", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20032, "Cheats", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP | NEEDS_RAW_BUTTONS, MWUI_CN, 0},
        {20033, "Credits", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20034, "Audio output", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20035, "Expansions", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
    };
    unsigned i; /* declared apart: the decomp's C89 units read the registry too */
#undef CP
#undef CT
#undef CS
#undef MWUI_CN
#undef ZOOM
    for (i = 0; i < sizeof screens / sizeof screens[0]; ++i)
        if (screens[i].owner == owner) return &screens[i];
    return 0;
}

#ifdef __cplusplus
}
#endif
#endif
