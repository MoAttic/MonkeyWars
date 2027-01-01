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

/* Layout kind for the console screens. A rock page with no console (the
 * Main Menu and every options page) is NONE: its stone covers the whole window behind its panel,
 * which the solved tree of its screen places. */
enum {
    SCREEN_CONTAINER_NONE = 0,
    SCREEN_CONTAINER_SPLIT_RAIL = 1,
    SCREEN_CONTAINER_THREE_COLUMN = 2,
    /* The Controller Pak page: a menu page whose stone and steel band reach both sides of the window. */
    SCREEN_CONTAINER_NINE_PAGE = 3
};

/* ROOT is the pause menu itself, CONFIRM its Quit and Restart confirmations (both laid out in the pause panel),
 * UNATTACHED the pause root before the archive page attaches, PAGE every other screen a pause session opens. */
enum { PAUSE_NONE, PAUSE_PAGE, PAUSE_ROOT, PAUSE_CONFIRM, PAUSE_UNATTACHED };

#define NEEDS_TITLE_PRESS 1u    /* waits for the press that leaves the title (the Press Any Button page) */
#define NEEDS_RAW_BUTTONS 2u    /* the screen's own code reads the cartridge pad's L, R, C-left and C-right (the cheat code) */
#define NEEDS_BORDER_CROP 4u    /* cartridge art whose VI overscan border is cropped in every mode */
#define NEEDS_WIDE_RIGHT_BAR 8u /* a symmetric Machine Console Frame: the right console mirrors the left one */
#define NEEDS_ANY_BUTTON 16u    /* any button of a keyboard, mouse or pad is its accept */
#define NEEDS_SOLID_BACKDROP 32u /* its rock covers everything drawn before it: no 3D view shows through (the
                                    port's options pages, over the live match when opened from the pause bay) */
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
        {5, "Control options", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {7, "Character select", BACKDROP_ROCK, PAUSE_NONE, NEEDS_WIDE_RIGHT_BAR, CT, 0},
        {8, "Equipment and weapon select", BACKDROP_ROCK, PAUSE_NONE, NEEDS_WIDE_RIGHT_BAR, CT, 0},
        {9, "New game or continue", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {10, "Trial catalog", BACKDROP_ROCK, PAUSE_NONE, 0, CS, 0},
        {12, "Alternate player setup", BACKDROP_ROCK, PAUSE_PAGE, 0, MWUI_CN, 0},
        {14, "Match menu", BACKDROP_ROCK, PAUSE_PAGE, 0, MWUI_CN, 0},
        {15, "Trial map and options", BACKDROP_ROCK, PAUSE_NONE, 0, CS, 0},
        {17, "Post match results", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {18, "Trial results", BACKDROP_ROCK, PAUSE_NONE, 0, CS, 0},
        {19, "Player select", BACKDROP_ROCK, PAUSE_NONE,
         NEEDS_DPAD_STICK | NEEDS_PAK_QUARTERS, CP, 0},
        {20, "Mode select", BACKDROP_ROCK, PAUSE_NONE, 0, CS, 0},
        {21, "Match options", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {23, "Team setup and bot config", BACKDROP_ROCK, PAUSE_PAGE, 0, MWUI_CN, 0},
        {24, "Press any button", BACKDROP_ORIGINAL, PAUSE_NONE,
         NEEDS_TITLE_PRESS | NEEDS_BORDER_CROP | NEEDS_ANY_BUTTON, MWUI_CN, 0},
        {25, "Match entry", BACKDROP_ROCK, PAUSE_NONE, NEEDS_ANY_BUTTON, MWUI_CN, 0},
        {26, "Warriors", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {30, "Trial reset confirmation", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {31, "Confirmation", BACKDROP_ROCK, PAUSE_CONFIRM, 0, MWUI_CN, ZOOM},
        {32, "Resident actor preview", BACKDROP_ROCK, PAUSE_CONFIRM, 0, MWUI_CN, ZOOM},
        {33, "Paired choices", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {20001, "Options", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20002, "Video options", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20003, "Key bindings", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20005, "Game options", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20013, "Reset bindings confirmation", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20018, "Multiplayer", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {20020, "Trials", BACKDROP_ROCK, PAUSE_PAGE, 0, MWUI_CN, 0},
        {20021, "Trials input notice", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {20022, "Controllers", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20023, "Mouse and keyboard", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20024, "Gamepad", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20028, "Audio options", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20032, "Cheats", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP | NEEDS_RAW_BUTTONS, MWUI_CN, 0},
        {20033, "Credits", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20035, "Content options", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20037, "Match start wipe", BACKDROP_NONE, PAUSE_NONE, 0, MWUI_CN, 0},
        {20038, "Match results wipe", BACKDROP_NONE, PAUSE_NONE, 0, MWUI_CN, 0},
        {20046, "N64 reset confirmation", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20047, "Trial map quit", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {20048, "Map select", BACKDROP_ROCK, PAUSE_NONE, 0, CS, 0},
        {20049, "Items of a run", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {20052, "Content pack", BACKDROP_ROCK, PAUSE_PAGE, NEEDS_SOLID_BACKDROP, MWUI_CN, 0},
        {20053, "Honors", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {20054, "Player awards", BACKDROP_ROCK, PAUSE_NONE, 0, CS, 0},
        {20055, "Career stats", BACKDROP_ROCK, PAUSE_NONE, 0, CS, 0},
        {20056, "Support", BACKDROP_ROCK, PAUSE_NONE, 0, MWUI_CN, 0},
        {20057, "Netherscape intro", BACKDROP_ROCK, PAUSE_NONE, NEEDS_ANY_BUTTON, CS, 0},
        {20058, "Trial matchup", BACKDROP_ROCK, PAUSE_NONE, NEEDS_WIDE_RIGHT_BAR, CT, 0},
    };
#undef CP
#undef CT
#undef CS
#undef MWUI_CN
#undef ZOOM
    for (unsigned i = 0; i < sizeof screens / sizeof screens[0]; ++i)
        if (screens[i].owner == owner) return &screens[i];
    return 0;
}

/* Tells whether a press that no accept answered still has to reach the screen as one. That is so for a screen that takes any
 * button and was on top both before and after the inputs of the tick: a press that opened or left it is spent. */
static inline bool screen_accepts_any_button(int before, int after, bool any_button, bool accept_sent)
{
    const MwuiScreen *screen = screen_find(after);
    const bool unanswered = any_button && !accept_sent;
    const bool takes_any = screen != 0 && (screen->needs & NEEDS_ANY_BUTTON) != 0u;
    return unanswered && before == after && takes_any;
}

#ifdef __cplusplus
}
#endif
#endif
