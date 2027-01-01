/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The matchup of a Trial as a UI_Scene tree. See trial_matchup.h.
 */
#include "ui/screens/trial_matchup.h"

#include <stdio.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/portrait_key.h"
#include "ui/screens/console_page.h"
#include "ui/screens/console_steel.h"
#include "ui/screens/console_strap.h"
#include "ui/screens/seat_badge.h"
#include "ui/screens/seat_colours.h"
#include "ui/screens/side_window.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

/** The bytes of a name as a literal key and of the key of a portrait. */
enum { NAME_BYTES = sizeof((MatchupFighter *)nullptr)->name + 1, KEY_BYTES = 16 };
/** The side columns of glass between the consoles reach under, and the glass at 4:3 between them. */
enum { GLASS_LEFT = 90, GLASS_WIDE = MWUI_PAGE_COLUMNS - 2 * GLASS_LEFT };
/** How much larger than the words of a page the names and ENTER MATCH are at most. Both end as large as their boxes. */
static constexpr float NAME_LETTERS = 1.6f, ENTER_LETTERS = 6.0f;
/** The cells the rim around the arena is wide, and its colour. */
static constexpr float RIM = 0.8f;
enum { RIM_RGB = 0x8A919C };
/** The cells between two faces of a window and between them and its steel. */
static constexpr float FACE_GAP = 2.5f;
/** The height of the box of the dots that stand while the arena loads. */
static constexpr float DOTS_H = 12.0f;

/** The pages from back to front. Words lie over every picture. */
enum {
    PAGE_GLASS,
    PAGE_LEFT_STEEL,
    PAGE_RIGHT_STEEL,
    PAGE_LEFT_PLATE,
    PAGE_RIGHT_PLATE,
    PAGE_WINDOWS,
    PAGE_MIDDLE = PAGE_WINDOWS + MATCHUP_CORNERS,
    PAGE_COUNT
};

static const MwuiNode k_glass[] = {
    {.kind = MWUI_FILL, .rock = 1, .hold = MWUI_HOLD_SPAN, .cells = {GLASS_LEFT, 18, GLASS_WIDE, 184}, PAGE_SOFT(18, 202)},
    PAGE_SCREEN_GLASS(GLASS_LEFT, GLASS_WIDE)};

/** The arena in its rim, the glass with the four dots that stands there until the arena has a picture, ENTER MATCH and GO BACK. Each row has the
 * yellow background of every row under the focus, and the words of ENTER MATCH are 431 pixels wide at 1440 by 1080 and 581 at 1920
 * by 1080, as words keep a pixel of their box free. */
#define WAITING_GLASS .waits = 1, MATCHUP_ARENA
#define WORDS_WIDE(pixels) ((pixels) * (float)MWUI_PAGE_ROWS / 1080.0f)
static const MwuiNode k_middle[] = {
    {.kind = MWUI_FILL, .rgb = RIM_RGB,
     MATCHUP_MIDDLE(MATCHUP_ARENA_W0 + 2.0f * RIM, MATCHUP_ARENA_H0 + 2.0f * RIM, MATCHUP_ARENA_MIDDLE - 0.5f * MATCHUP_ARENA_H0 - RIM,
                    MATCHUP_ARENA_W1 + 2.0f * RIM, MATCHUP_ARENA_H1 + 2.0f * RIM, MATCHUP_ARENA_MIDDLE - 0.5f * MATCHUP_ARENA_H1 - RIM)},
    {.kind = MWUI_VIEWPORT, .id = TRIALS_ID_VIEW_MATCHUP, .window = MWUI_WINDOW_ARENA, .floats = 1, MATCHUP_ARENA},
    {.kind = MWUI_FILL, WAITING_GLASS},
    {.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, WAITING_GLASS},
    {.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .alpha = PAGE_SCAN_ALPHA, WAITING_GLASS},
    {.kind = MWUI_LABEL, .text_key = "=. . . .", .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_CENTRE, .waits = 1,
     .cells = {114, MATCHUP_ARENA_MIDDLE - 0.5f * DOTS_H, 56, DOTS_H}},
    {.kind = MWUI_BUTTON, .id = MATCHUP_ID_ENTER, .bare = 1, .bar = MWUI_BAR_CURSOR, MATCHUP_MIDDLE(99.0f, 18.0f, 137.0f, 132.0f, 21.0f, 159.0f)},
    {.kind = MWUI_LABEL, .text_key = "=ENTER MATCH", .bare = 1, .thin = 1, .fits = 1, .bank = UI_FONT_STYLE_THIN_WHITE, .align = MWUI_ALIGN_CENTRE,
     .letters = ENTER_LETTERS, MATCHUP_MIDDLE(WORDS_WIDE(432.0f), 18.0f, 137.0f, WORDS_WIDE(582.0f), 21.0f, 159.0f)},
    {.kind = MWUI_BUTTON, .id = MATCHUP_ID_GO_BACK, .bare = 1, .bar = MWUI_BAR_CURSOR, MATCHUP_MIDDLE(60.0f, 15.0f, 159.0f, 76.0f, 17.0f, 183.0f)},
    {.kind = MWUI_LABEL, .text_key = "=GO BACK", .bare = 1, .thin = 1, .fits = 1, .bank = UI_FONT_STYLE_THIN_WHITE, .align = MWUI_ALIGN_CENTRE,
     .letters = ENTER_LETTERS, MATCHUP_MIDDLE(44.0f, 15.0f, 159.0f, 56.0f, 17.0f, 183.0f)},
};

/** A window of the page being built and the words it keeps. */
typedef struct Window {
    SideWindowPage page;
    char name[NAME_BYTES];
    char face[MATCHUP_SIDE_MOST][KEY_BYTES];
} Window;

static Window s_windows[MATCHUP_CORNERS];

/** Finds the key of the portrait of a fighter. */
static const char *face_of(Window *window, int place, const MatchupFighter *fighter) {
    UI_PortraitKey(fighter->portrait, window->face[place]);
    return window->face[place];
}

/**
 * Fills a window with one fighter: the window on the body, or the portrait of one who has none, the number of a player in the upper inner
 * corner, and the name on the plate under it.
 */
static void add_fighter(Window *window, int corner, const MatchupFighter *fighter) {
    SideWindowPage *page = &window->page;
    const MwuiCells body = k_matchup_fighters[corner];
    const MwuiCells room = SideWindow_Room(page->window);
    const float foot = room.y + room.h + SIDE_WINDOW_PAD;
    const MwuiCells plate = {body.x, body.y + body.h, body.w, foot - body.y - body.h};
    if (fighter->bust) {
        SideWindow_Add(page, (MwuiNode){.kind = MWUI_VIEWPORT, .id = MATCHUP_ID_FIGHTER + corner, .window = 1, .cells = body});
        SideWindow_Add(page, (MwuiNode){.kind = MWUI_FILL, .cells = plate});
    } else {
        SideWindow_AddBlack(page);
        SideWindow_Add(page, (MwuiNode){.kind = MWUI_IMAGE, .text_key = face_of(window, 0, fighter), .fit = MWUI_FIT_CONTAIN, .cells = body});
    }
    if (fighter->number > 0) {
        MwuiNode badge[SEAT_BADGE_NODES];
        SeatBadge_Build(body, corner % 2 != 0, Seat_Colour((uint32_t)fighter->number - 1U), fighter->number, badge);
        for (int i = 0; i < SEAT_BADGE_NODES; i++) {
            SideWindow_Add(page, badge[i]);
        }
    }
    Com_Text(window->name, sizeof window->name, "%c%s", MWUI_LITERAL_PREFIX, fighter->name);
    MwuiNode name = SideWindow_Line(page->window, window->name, UI_FONT_STYLE_THIN_WHITE, plate.y, plate.h);
    name.letters = NAME_LETTERS;
    SideWindow_Add(page, name);
}

/** Fills a window with the faces of some fighters, in rows of two, or of three for more than four of them. */
static void add_faces(Window *window, const MatchupFighter *fighters, int count) {
    SideWindowPage *page = &window->page;
    const MwuiCells room = SideWindow_Room(page->window);
    const MwuiCells glass = {room.x - SIDE_WINDOW_PAD, room.y - SIDE_WINDOW_PAD, room.w + 2.0f * SIDE_WINDOW_PAD, room.h + 2.0f * SIDE_WINDOW_PAD};
    const int across = count > 4 ? 3 : 2, down = (count + across - 1) / across;
    const float side = (glass.w - (float)(across + 1) * FACE_GAP) / (float)across, pitch = side + FACE_GAP;
    const float top = glass.y + 0.5f * (glass.h - (float)down * pitch + FACE_GAP);
    SideWindow_AddBlack(page);
    for (int i = 0; i < count; i++) {
        const int row = i / across, last = count - row * across, here = last < across ? last : across;
        const float left = glass.x + 0.5f * (glass.w - (float)here * pitch + FACE_GAP); /* a last row with room to spare stands in the middle */
        SideWindow_Add(page, (MwuiNode){.kind = MWUI_IMAGE, .text_key = face_of(window, i, &fighters[i]), .fit = MWUI_FIT_COVER,
                                        .cells = {left + pitch * (float)(i % across), top + pitch * (float)row, side, side}});
    }
}

/** Builds the window of a corner. One with nobody in it is the glass of an empty window. */
static MwuiNode build_window(const TrialMatchup *matchup, int corner) {
    static const SideWindow windows[MATCHUP_CORNERS] = {SIDE_WINDOW_UPPER, SIDE_WINDOW_RIGHT_UPPER, SIDE_WINDOW_LOWER, SIDE_WINDOW_RIGHT_LOWER};
    const MatchupSide *side = &matchup->side[corner % 2 != 0 ? MATCHUP_RIVALS : MATCHUP_OWN];
    const bool lower = corner >= 2;
    const int alone = Matchup_Alone(side->count, lower);
    Window *window = &s_windows[corner];
    SideWindow_Begin(&window->page, windows[corner]);
    if (alone >= 0) {
        add_fighter(window, corner, &side->fighter[alone]);
    } else if (lower && side->count > 2) {
        add_faces(window, &side->fighter[1], side->count - 1);
    } else {
        SideWindow_AddShutter(&window->page);
    }
    return SideWindow_Page(&window->page);
}

/** Builds the steel of a console around windows that never widen. */
static MwuiNode build_steel(ConsoleSide side) {
    static MwuiNode pieces[CONSOLE_SIDES][CONSOLE_STEEL_NODES];
    const bool right = side == CONSOLE_SIDE_RIGHT;
    const float inner = right ? (float)(MWUI_PAGE_COLUMNS - CONSOLE_OPEN_RIGHT) : (float)CONSOLE_OPEN_RIGHT;
    const int count = ConsoleSteel_Build(side, inner, 0.0f, pieces[side]);
    return (MwuiNode){.kind = MWUI_PAGE, .hold = right ? MWUI_HOLD_RIGHT : MWUI_HOLD_LEFT, .children = pieces[side], .child_count = count};
}

/**
 * Builds the screen, with the focus on ENTER MATCH.
 * @param state Unused.
 * @param focus_id Receives the row.
 * @return The root, which stays until the next build, or nullptr while no matchup stands or for a side with too many fighters or with none.
 */
static const MwuiNode *build(void *state, int *focus_id) {
    static ConsoleStrapPage plates[CONSOLE_SIDES];
    static MwuiNode pages[PAGE_COUNT], root;
    TrialMatchup matchup;
    (void)state;
    if (G_TrialMatchup(&matchup) != MOTECH_OK) {
        return nullptr;
    }
    for (int side = 0; side < MATCHUP_SIDES; side++) {
        const int count = matchup.side[side].count;
        if (count < 1 || count > MATCHUP_SIDE_MOST) {
            (void)fprintf(stderr, "matchup: side %d has %d fighters\n", side, count);
            return nullptr;
        }
    }
    pages[PAGE_GLASS] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_glass)};
    pages[PAGE_LEFT_STEEL] = build_steel(CONSOLE_SIDE_LEFT);
    pages[PAGE_RIGHT_STEEL] = build_steel(CONSOLE_SIDE_RIGHT);
    pages[PAGE_LEFT_PLATE] = ConsoleStrap_Build(nullptr, CONSOLE_SIDE_LEFT, &plates[CONSOLE_SIDE_LEFT]);
    pages[PAGE_RIGHT_PLATE] = ConsoleStrap_Build(nullptr, CONSOLE_SIDE_RIGHT, &plates[CONSOLE_SIDE_RIGHT]);
    for (int corner = 0; corner < MATCHUP_CORNERS; corner++) {
        pages[PAGE_WINDOWS + corner] = build_window(&matchup, corner);
    }
    pages[PAGE_MIDDLE] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_middle)};
    root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_matchup_widen, .chrome = PAGE_CHROME_MATCHUP, .black_surround = 1, MWUI_CHILDREN(pages)};
    *focus_id = MATCHUP_ID_ENTER;
    return &root;
}

/** Answers no key, as every word of the screen is its own. */
static const char *words(void *state, const char *key) {
    (void)state;
    (void)key;
    return nullptr;
}

void UI_ScreensMatchup(void) {
    static const UI_ScreenDef def = {.owner = TRIALS_OWNER_MATCHUP, .backdrop = UI_BACKDROP_BLACK, .layer = UI_LAYER_MENU, .name = "Trial matchup",
                                     .type = &UI_SCREEN_NOTICE_STEEL, .build = build, .text = words};
    const int status = UI_ScreenRegister(&def);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "matchup: the screen is refused, status %d\n", status);
    }
}
