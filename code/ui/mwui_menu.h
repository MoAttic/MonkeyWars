/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The declarative menu framework. A screen is a constant tree of nodes in the style of Godot's Control scenes: a panel
 * wears a 9 rect skin, a vertical or horizontal box stacks its children, and a label, button or slider is a leaf. The
 * tree names ids, skins and text keys and holds no pixel position, no inset and, but for a fill with a colour of its own,
 * no color: the theme table (mwui_theme.h) holds those, and mwui_layout solves every rect from the window. A cartridge page is
 * the one container that places its children itself, in cells of the archive's menu grid.
 *
 * Pure C, no SDL, no GL, no file reads, no allocation. The caller passes the output array and the layout answers how many
 * boxes it wrote, or -1 when the array was too small, never a cut tree. A box wearing a skin is drawn with draw_9slice
 * by UI_SceneEmit. */
#ifndef MWUI_MENU_H
#define MWUI_MENU_H

#include "motech/pointer.h"
#include "mwui_theme.h"
#include <math.h>
#include <stdbool.h>

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MWUI_PANEL = 0, /* a skinned box that stacks its children top to bottom inside its border */
    MWUI_VBOX,      /* stacks its children top to bottom */
    MWUI_HBOX,      /* stacks its children left to right */
    MWUI_LABEL,     /* text, never focused */
    MWUI_BUTTON,    /* a focusable row */
    MWUI_SLIDER,    /* a focusable row: its caption left, its value text right and a track with a fill between */
    MWUI_SPACER,    /* empty room that takes a share of the free space */
    MWUI_CHOICE,    /* a focusable row: its caption left and the value of the choice it holds right, turned by left and right */
    MWUI_TABS,      /* a focusable tab selector: the name of the tab centred between two chevrons, turned by left and right */
    MWUI_IMAGE,     /* draws images/ui/<text_key>.png, or a steel cap for a "cap/" key, fitted inside its solved box */
    MWUI_GRID,      /* a container that fills equal cells row by row, columns cells to a row */
    MWUI_TEXT_ENTRY,/* a focusable row: its caption left and the text typed so far right, accepted to start typing */
    MWUI_VIEWPORT,  /* reserves a box the game renders into: it draws only its skin, if any */
    MWUI_BAR,       /* a meter row: its caption left, a track filled to the scene level of its id and its value right */
    MWUI_CAP,       /* a keycap: value_key names the binding, drawn as the steel cap that binding shows, never focused */
    MWUI_FILL,      /* a solid rectangle of the fade color, the gold or its own rgb, never focused */
    MWUI_PAGE,      /* a cartridge page: places each child at its cells of the archive's menu grid, never focused */
    MWUI_MARK       /* the light of a stage on a map, on a page: what it shows depends on the row of its id, never focused */
} MwuiKind;

/* The shape of a mark: RING is a stage, drawn as a ring. LINK is no stage: it is the ground of a row that leaves the game for the web,
 * with the sign for that at its right end. */
typedef enum { MWUI_MARK_RING = 0, MWUI_MARK_LINK } MwuiMark;

/* How a button takes the pointer and a press. FOCUSES is every plain row. PICKS is a row of a page whose chosen row shows
 * something beside it: the pointer over it only marks it, a press on it moves the focus to it and a press on the focused one
 * activates it. KEEPS activates at the first press and leaves the focus on the row it is on. */
typedef enum { MWUI_PRESS_FOCUSES = 0, MWUI_PRESS_PICKS, MWUI_PRESS_KEEPS } MwuiPress;

/* When an image or a fill that is the light of a row shows. While the pointer is on the button of its id, while the cursor is, while the row of its id
 * holds the one highlight of the scene, which the pointer takes from the cursor on a row with a bar, or always: these pulse as the lit
 * pictures of a focused row do. BACK, MIDDLE and ON are the lights of a selector and stand still: they show while the
 * pointer is on the left arrow of the selector of its id, between its arrows or on its right arrow. */
typedef enum {
    MWUI_LIGHTS_NONE = 0,
    MWUI_LIGHTS_POINTED,
    MWUI_LIGHTS_CHOSEN,
    MWUI_LIGHTS_HIGHLIT,
    MWUI_LIGHTS_ALWAYS,
    MWUI_LIGHTS_BACK,
    MWUI_LIGHTS_MIDDLE,
    MWUI_LIGHTS_ON
} MwuiLights;

/* The way the grid of a page scrolls. SIDEWAYS is left and right without end and never up or down: the inputs of the previous and the
 * next page answer PAGE, and so does a wheel between the rows. UPRIGHT is up and down behind a pane: a wheel anywhere on the page
 * answers PAGE, but for one over a row that takes the wheel for itself. */
typedef enum { MWUI_SCROLLS_NONE = 0, MWUI_SCROLLS_SIDEWAYS, MWUI_SCROLLS_UPRIGHT } MwuiScrolls;

/* How an MWUI_IMAGE fills its box. CONTAIN keeps the whole picture inside the box. COVER fills the box and crops the
 * picture's overflow, with one uniform scale. STRETCH fills the box with the whole picture. TILE_DOWN stretches the picture
 * across the box and repeats it down, one picture pixel to a row of cells, for a child of a page. */
typedef enum { MWUI_FIT_CONTAIN = 0, MWUI_FIT_COVER, MWUI_FIT_STRETCH, MWUI_FIT_TILE_DOWN } MwuiFit;

/* Where the words of a label or button stand in its box. AUTO is the place of its kind. */
typedef enum { MWUI_ALIGN_AUTO = 0, MWUI_ALIGN_LEFT, MWUI_ALIGN_CENTRE, MWUI_ALIGN_RIGHT } MwuiAlign;

/* The menu grid of the cartridge's archive. An MWUI_PAGE stretches it over the whole of its own box. */
enum { MWUI_PAGE_COLUMNS = 284, MWUI_PAGE_ROWS = 222 };

/* A box of a page in cells of the menu grid. */
typedef struct {
    float x, y, w, h;
} MwuiCells;

/* Where the sides of a box of a square page stay when the page is wider than its grid. A pane may hold one side to an edge
 * of the page and the other to its middle. PAGE takes the hold of the page around it, and the middle at the root. */
typedef enum {
    MWUI_HOLD_PAGE = 0,
    MWUI_HOLD_CENTRE,
    MWUI_HOLD_LEFT,
    MWUI_HOLD_RIGHT,
    MWUI_HOLD_SPAN,         /* the left side with the left edge, the right side with the right one: the box widens */
    MWUI_HOLD_LEFT_CENTRE,  /* the left side with the left edge, the right side with the middle */
    MWUI_HOLD_CENTRE_RIGHT  /* the left side with the middle, the right side with the right edge */
} MwuiHold;

/* The door of a page of consoles a part of its steel slides with, for steel that stands in the middle of the page and so is held to
 * no side. */
typedef enum { MWUI_DOOR_NONE = 0, MWUI_DOOR_LEFT, MWUI_DOOR_RIGHT } MwuiDoor;

/* How a square page takes a wide window. Its cells stay square, so a picture of the archive keeps its shape, and all the room
 * the window has beside the grid widens the page, so its two edges stand at the edges of the window. */
typedef struct {
    float most; /* the page is never wider than so many cells and the rest stays free on both sides. 0 for every width */
    float left, right;    /* the cells at the two edges a spare box keeps clear of and a cut picture ends at */
    float behind; /* the cells of those that a cut picture still takes, since steel stands over them */
    float least; /* the page is never narrower than so many cells. A window with less room gets smaller cells. 0 for none */
    int consoles; /* the consoles whose bays widen with the page, 0 for none, and */
    int extra;    /* the most cells each of those bays gains (bay_extra.h) */
} MwuiWiden;

/* What a box of a square page does with the cells a bay gains: how far it moves to the right and how much wider it gets for
 * each of them, and how far down it moves and how much taller it gets. A page moves its children to the right and does nothing else. */
typedef struct {
    float x, w;
    float y, h;
} MwuiGrow;

/* The rows the four directions lead to from a row, 0 for a direction that leads nowhere. */
typedef struct {
    int right, left, up, down;
} MwuiStep;

/* How a page that lies over the rest of its screen stands now. Everything before it in the tree is drawn first, the words too, and then
 * its pictures, its keycaps and its words in one go, so a panel opens, folds and gives way while the screen under it stands. It scales about
 * the middle of its first child. Its rows are bare, and the pointer takes them where they stand at rest. */
typedef struct {
    float x, y;  /* its scale across and down, 1 at rest. Not above 0 for a page that is not drawn */
    float down;  /* how far under its place it stands, as a share of the height of its first child */
    float share; /* the share of its alpha, 0 to 1 */
} MwuiLift;

/* A pane of glass that clears at its two ends: top and bottom are its ends in cell rows of the page, and each end clears over
 * rows cell rows inward from it. Every layer of one pane names the same ends, so they clear together. No rows, no clearing. */
typedef struct {
    float top, bottom, rows;
} MwuiSoft;

/* A point of a line that winds: where it is in cells from the upper left corner of its node, half the width of the line there and its
 * light, 0 to 1. One that starts begins a strand of its own and is not joined to the point before it. */
typedef struct {
    float x, y;
    float half, light;
    bool starts;
} MwuiTrailPoint;

/* A line that winds (ui_trail.h), which may have several strands. Its points outlive the node. */
typedef struct {
    const MwuiTrailPoint *point;
    int points;
} MwuiTrail;

/* What a row counts as when it is pressed or turned, for the sound of its page. KIND goes by its kind: a choice or a tab
 * selector turns both ways, a slider is quiet, the button on a strap is the strap and any other row counts as nothing. */
typedef enum {
    MWUI_SAY_KIND = 0,
    MWUI_SAY_PRESS,  /* a choice that leads on when it is pressed, and turns nothing */
    MWUI_SAY_TURN,   /* a button that turns something */
    MWUI_SAY_STRAP,  /* a button that counts as the strap */
    MWUI_SAY_LEVEL,  /* a slider that is heard */
    MWUI_SAY_REFUSAL, /* a button that may not act yet */
    MWUI_SAY_SHIFT    /* a row whose page sounds what it does: a grid its own shift (grid_shift.h), a selector the step it turns */
} MwuiSay;

/* When a bare row shows the highlight, which is the yellow background every other row has under the focus and the pointer. NONE is for a
 * row whose page lights it another way, as a grid does with a glow behind the picture, and for words and artwork. No row ever has a line
 * around it. */
typedef enum {
    MWUI_BAR_NONE = 0,
    MWUI_BAR_CURSOR, /* while the row has the focus or the pointer is on it */
    MWUI_BAR_PAGE,   /* the row takes the highlight as with CURSOR and its page draws it: a picture with the id of the row that shows
                        with MWUI_LIGHTS_HIGHLIT, as the warm steel of a strap */
    MWUI_BAR_STANDS  /* always, for a page that keeps a cursor for every seat and names the row each one is on */
} MwuiBar;

typedef struct MwuiNode MwuiNode;
struct MwuiNode {
    const char *text_key; /* the string table key of the text, or NULL */
    const char *value_key; /* a choice or slider row: the key of the value it shows on the right, or NULL */
    const MwuiNode *children;
    const MwuiStep *step; /* a row whose neighbours the page names: the focus moves to them alone. NULL finds the nearest row */
    const MwuiLift *lift; /* a page in a page of consoles: it lies over all before it in the tree and stands as this says. NULL draws it
                             with the rest */
    const MwuiWiden *square; /* a page: keeps its cells square and widens as this says, and so do the pages in it. NULL
                                stretches the grid over the page */
    MwuiKind kind;
    int id;               /* the id the screen's code receives; 0 for a node it never asks about */
    MwuiSkin skin;        /* MWUI_SKIN_NONE takes the kind's default skin. A panel has none: with no skin of its own it is a
                             pane of borderless scanline glass, and every box in it is drawn in the colours of the glass, with
                             no row skin and no focus bar */
    float min_w, min_h;   /* design units; 0 takes the theme's row height or the content's size */
    float weight;         /* share of the free space along the parent's axis; 0 keeps the node at its size */
    int child_count;
    int disabled;         /* a row the screen greys: it keeps its place, its words take the disabled color and focus skips it */
    int undimmed;         /* a disabled row on a page: 1 keeps the light of an idle row, 0 draws it at half of that */
    int value_disabled;   /* a choice: 1 draws its value in the disabled color while the row and its label stay live */
    int columns;          /* a grid: the cells in a row, above zero. Any other kind keeps 0 */
    int stretch;          /* a panel in a box: 1 keeps the full cross size of the box, 0 takes its measured size, clamped and centred */
    MwuiFit fit;          /* an image: how it fills its box */
    int plain;            /* 1 draws a borderless row with no skin or focus bar, in the subtle prompt color */
    int bold;             /* 1 draws the words in Sprite 2, the bold menu font of the boot screens */
    int compact;          /* a panel or a box: 1 gives every row in it the theme's compact height, as a sub page of options */
    float pixel_aspect;   /* an image: display width per height of one source texel, 0 for 1 */
    int alpha;            /* the draw alpha of 255 of this node's skin, image and words: 0 draws opaque, 1 to 254 blend, 255 is opaque */
    int window;           /* a viewport: 1 leaves the wallpaper open over it, so the 3D drawn under the menu shows there, and
                             MWUI_WINDOW_ARENA does so while the arena has a picture */
    int floats;           /* a window: 1 for one that floats over the page. The pictures, fills and marks before it in the tree are
                             cut out of its box, so none of them is drawn over the 3D there. Its rows still take the pointer. A page
                             may have several */
    int slides;           /* a window: 1 for one the game draws in while the doors move. Any other is shut black for as long, since
                             nothing covers what lies behind it */
    int waits;            /* 1 for a part of the glass that stands in the window on the arena until the arena has a picture. Its
                             words go at once then, and its fills and pictures clear over MENU_ARENA_SECONDS */
    int caption;          /* a label or button: 1 draws a line of a notice, caption_h tall in the amber of an idle row at the
                             archive's one font scale, with no skin and no focus bar. A button keeps its focus and its press */
    int lit;              /* a caption: 1 draws it in the light of a chosen row, held still, in place of that of an idle one */
    int lead;             /* a label: 1 draws its words flush left, 0 centres them */
    float pad_x;          /* a pane of glass or a container that wears a skin: its pad across in design units, 0 takes the
                             skin's or the theme's */
    float pad_y;          /* the same, above and below */
    float letters;        /* a row of glass or a plain row: how many times larger its words are than the theme's, 0 for 1 */
    int bare;            /* 1 draws a row or label with no skin: the focus shows in the light of its words and its highlight.
                             letters sizes its words too, never past the height or the width of its box */
    MwuiBar bar;          /* a bare row: when it shows the highlight over its box */
    int round;            /* a bare row or the label of one: 1 draws its highlight as a bar with round ends, and its words are
                             white while the row is chosen. The words of a row that draws the bar stand between its ends */
    int even;             /* a bare label: 1 draws it with the other such labels of its page at one share of their letters, the
                             one the widest of them needs, so no line of them is smaller than its neighbors */
    int leads;            /* a choice: 1 makes a pointer press left of its value accept the row as a button does. A press on
                             the value, and left and right, turn it */
    const char *tall_as;  /* a bare label: words whose size in its box its own never pass, nullptr for none. Shorter words are
                             drawn no taller than these, and longer ones still shrink to fit */
    MwuiAlign align;      /* a label or button: where its words stand */
    int thin;             /* 1 draws the words in the thin font of the archive, its Font 1 */
    int bank;             /* the colour bank of the font the words are drawn from, 0 for its first */
    int seat;             /* a row on a page where every seat has its own cursor: the one seat, from 1, whose cursor stands
                             on it, 0 for a row of every seat */
    int fade_down;        /* a fill: 1 fades it from its alpha at the top to clear at the bottom, a step for each row of cells,
                             and -1 from clear at the top to its alpha at the bottom */
    float glow;           /* a fill: above 0 draws the soft yellow light behind a picture or an arrow, which fades over so many cells
                             inside every edge of the box */
    const MwuiTrail *trail; /* a fill: the line that winds through its box in its rgb, NULL for none */
    float glass;          /* a fill: above 0 draws a pane of the glass of the menus whose four corners are cut at an angle by so many cells */
    int gold;             /* a fill: 1 draws it in the gold of the archive's lines and boxes, 0 in the fade color */
    uint32_t rgb;         /* a fill: its own colour as 0xRRGGBB in place of the two above, 0 for none. An image: the colour its
                             picture is drawn through, 0 for its own colours */
    MwuiSay say;          /* a row: what a press or a turn of it counts as */
    int strap;            /* a button: 1 makes it the button on the strap of a console, which the options input presses */
    int wheels;           /* a button: 1 makes a wheel over it answer ADJUST by the sign of the wheel */
    int swipes;           /* a button: 1 makes a drag across it answer ADJUST by its way, right as a wheel up, in place of
                             its press. Each stretch as long as the button is wide is one answer */
    MwuiPress press;      /* a button: how it takes the pointer and a press */
    MwuiMark mark;        /* a mark: its shape */
    int done;             /* a mark: 1 for a stage that is finished, whose center is solid */
    int fits;             /* a label: 1 lets its words shrink as far as its box asks, for words of any length */
    int anywhere;         /* a button: 1 makes a pointer anywhere, also in the bars beside the picture, count as on it */
    int turns_back;       /* an image or a spacer: the id of the choice whose left arrow it is, 0 for any other picture. A press on it or
                             near it turns that choice back. A button: the id of the choice a secondary press on it turns back, or
                             of the button that press counts as in its place, 0 for one it goes back from */
    int turns_on;         /* an image or a spacer: the id of the choice whose right arrow it is, 0 for any other picture. A primary press on
                             it or near it turns that choice on and a secondary one does nothing, save on a quiet choice */
    int picks;            /* a choice: 1 for one that is picked and then confirmed, as a mode is. A primary press on its words or
                             on its graphic accepts it. 0 for one that is stepped through, which such a press turns on */
    int quiet;            /* a choice: 1 for the one of a floating panel. The pointer brings the lights of its page alone, and a secondary press
                             turns it back on its right arrow too */
    int holds;            /* a page in a page: 1 for a panel that holds the pointer. Only the rows in it take the pointer, and a press or a
                             secondary press off all of them goes back. A seat with a cursor of its own steps over every row as before */
    int graphic_of;       /* a viewport, a fill or an image: the id of the choice that picks whose graphic it is, 0 for any other. The box
                             is the bound of the graphic. The scene narrows it to the room a 3D model in it turns in
                             (UI_SceneModelBound) */
    MwuiHold hold;        /* a child of a square page: where its sides stay when the page is wide. A page in it: the hold its
                             children take */
    int spare;            /* a child of a square page: 1 gives it no area while it does not fit between the two edges */
    int cut;              /* a fill or a tiled or stretched image on a square page: 1 cuts the box and the picture in it at the
                             two edges, so a row of pictures runs on to them with a part of one at each end */
    MwuiLights lights;    /* an image or a glow: it is the light of the row of its id, and when it shows */
    float reach;          /* a spare box: the cells past its right side that must fit too, so the parts of one picture that
                             stands in several boxes come and go together */
    int sweep;            /* a fill: 1 past the MenuCover whose sweep to black it draws, 0 for none */
    int rock;             /* a fill: 1 draws the healed rock of the wallpaper in its box, at the place it has in the window */
    int chrome;          /* the root page of a screen: the set of steel consoles it wears, 0 for none. Its boxes held to a
                             side slide as doors when the set changes, and two screens of one set change in place */
    MwuiScrolls scrolls; /* the root page of a screen: the way its grid scrolls */
    int black_surround;  /* the root page of a screen: 1 puts black behind it in place of the screen's backdrop */
    int late;            /* a picture on a page: 1 fades it in once the doors of the page have shut */
    int refusal;         /* a label from a white bank: 1 draws its words in the red of a refusal */
    int pane;            /* a fill or picture of the glass of a page: 1 keeps it with the glass. It is hidden while doors move,
                             also when it is held to the side of one, and folds as a pane on a page that folds whole */
    int stays;           /* a child of a page that folds whole or of a page of consoles: 1 stands in its place from the first
                             picture of the page to the last, as the steel of the Controller Pak page does */
    MwuiDoor door;       /* a child of a page of consoles: the door it slides with, wherever it is held and whether it stays */
    MwuiGrow grow;        /* a child of a square page: what it does with the cells the bays of the page gain */
    MwuiCells cells;      /* a child of a page: its box. A page inside a page groups children on the same grid and has none */
    MwuiCells part;       /* a stretched image: the part of the picture to draw in its own pixels, no width for the whole */
    MwuiCells seen;       /* a fill or an image on a square page: the columns it shows in, which move as its box does, no width for all.
                             The box and the picture in it are cut at both ends, so it comes out from under what slides over it */
    MwuiSoft soft;        /* a fill or an image on a page: the pane it is a layer of, whose ends clear into what is behind */
};

/* The window of a viewport on the arena, which is shut while the arena loads. */
enum { MWUI_WINDOW_ARENA = 2 };

/* A text key that begins with '=' is literal text: the words after the '=' are drawn as they are and the scene's text
 * callback is not asked. */
#define MWUI_LITERAL_PREFIX '='

/* A line may hold one keycap among its words: the image key of a steel cap ("cap/=ENTER") between two of these marks.
 * The cap is drawn in place of the marks and the key, as tall as the line. */
#define MWUI_CAP_MARK "\002"

/* Declares the children of a node from a constant array in one place. */
#define MWUI_CHILDREN(array) .children = (array), .child_count = (int)(sizeof(array) / sizeof((array)[0]))

typedef struct {
    float x0, y0, x1, y1;
} MwuiRect;

/* The box of some cells of a page that fills a box: the grid covers the whole page, so it stretches with a wide window. Each
 * edge is on a whole pixel, so two boxes that share a cell edge share the pixel edge. The game draws its 3D where this puts
 * it. */
MwuiRect mwui_page_box(MwuiRect page, MwuiCells cells);

/* The side of a cell of a square page in a box of w by h, in the units of the box. */
static inline float mwui_square_cell(float w, float h, const MwuiWiden *widen)
{
    return fminf(w / fmaxf((float)MWUI_PAGE_COLUMNS, widen->least), h / (float)MWUI_PAGE_ROWS);
}

/* The columns of a square page in a box of w by h. */
static inline float mwui_square_columns(float w, float h, const MwuiWiden *widen)
{
    const float cell = mwui_square_cell(w, h, widen);
    float columns = cell > 0.0f ? w / cell : (float)MWUI_PAGE_COLUMNS;
    if (widen->most > 0.0f && columns > widen->most)
        columns = widen->most;
    /* w / (w / least) can round to under least. */
    return fmaxf(columns, widen->least);
}

/* The box of some cells of a square page that fills a box, on whole pixels: the cells are as large as the box allows and square,
 * the page stands in the middle of the box, and the sides of the cells stay where hold says. */
MwuiRect mwui_square_box(MwuiRect page, const MwuiWiden *widen, MwuiCells cells, MwuiHold hold);

typedef struct {
    const MwuiNode *node;
    MwuiRect rect; /* window pixels */
    int depth;     /* 0 for the root */
    int focusable; /* 1 for a button or slider */
    int glass;     /* 1 for a pane of glass and every box in it */
    float cut_left, cut_right; /* the shares of the width of its picture that are cut off at its two sides, 0 for none */
} MwuiBox;

/* The skin a node wears: its own, or the default of its kind. */
MwuiSkin mwui_node_skin(const MwuiNode *node);

/* Tells whether a node is a pane of glass: a panel with no skin of its own. */
bool mwui_node_is_glass(const MwuiNode *node);

/* The boxes point at the tree's nodes, so the tree must outlive them. A screen that builds its root by value keeps that
 * root in storage that lasts as long as its boxes.
 *
 * Solves the tree into view. scale is window pixels per design unit. Writes the boxes in tree order (parents before
 * children) and returns their count, or -1 for a missing argument, a scale not above zero, an empty view or a capacity
 * too small to hold the tree. A box never leaves its parent: a tree that cannot fit shrinks its weighted children first,
 * then every fixed child evenly. */
int mwui_layout(const MwuiNode *root, const MwuiTheme *theme, MwuiRect view, float scale, MwuiBox *out, int capacity);

/* The size a tree asks for at a scale, in window pixels: what a root needs to hold its children, its border and its own
 * minimum. False for a missing argument or a scale not above zero. A screen uses it to centre a tree in the window. */
bool mwui_measure(const MwuiNode *root, const MwuiTheme *theme, float scale, float *width, float *height);

/* The cross size of a panel without stretch, in window pixels: its measured size clamped to the theme's panel_min_w and
 * panel_max_w at a scale, never past box, the room the panel's parent offers. A panel that names a min_w under the theme's
 * keeps its own. A panel with stretch takes box. A VBOX or HBOX child panel is sized and centred with this, and a root
 * panel is sized with it by the scene. */
float mwui_panel_cross(const MwuiNode *panel, const MwuiTheme *theme, float scale, float measured, float box);

typedef enum { MWUI_DIR_UP, MWUI_DIR_DOWN, MWUI_DIR_LEFT, MWUI_DIR_RIGHT } MwuiDir;

/* Most boxes mwui_hit reads, the most a layout writes. */
enum { MWUI_HIT_MAX_BOXES = 640 };

/* The width of the track of a slider or a bar in a row, in window pixels at scale window pixels per design unit: slider_w of the
 * theme, or a quarter of a row too narrow for it, so that the track gives way and the words keep their size. */
float mwui_slider_track(const MwuiTheme *theme, float scale, float row_w);

/* The pointer boxes of the focusable boxes with an id, in tree order, for motech_pointer_step. A
 * button and a text entry row are buttons, a slider keeps its track, a choice is a stepper and a tab selector is a tab. The
 * track of a slider is the right edge of its row less the theme's padding, as wide as mwui_slider_track, at scale window pixels per design
 * unit, and it is the whole row for a null theme. Returns the box count, or -1 for a missing argument, a scale not above zero
 * with a theme, a capacity too small or two boxes of one id. */
int mwui_pointer_boxes(const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale, MoTechPointerBox *out,
                       int capacity);

/* The id of the row whose box holds a point, the last of them in tree order, or 0 when none does. A greyed row over another one takes
 * the point from it and answers 0. It has no grace: mwui_target_at has. */
int mwui_hit(const MwuiBox *boxes, int count, float x, float y);

/* The one grace of the pointer in design units: how far past its edge the pointer still takes a row, an arrow, the words or the graphic
 * of a choice and the track of a slider. */
static constexpr float MWUI_POINTER_REACH = 6.0f;

/* The room between the words of a row and its value or its track, in design units. */
static constexpr float MWUI_ROW_GUTTER = 4.0f;

/* The parts of a row the pointer can be on. STEP is all between the arrows of a selector that is stepped through. One that picks has
 * PICK on its words and its graphic and GAP on the bare glass around them. TRACK is the track of a slider. NONE is any other row and the
 * words of a slider. */
typedef enum {
    MWUI_PART_NONE = 0,
    MWUI_PART_BACK,
    MWUI_PART_STEP,
    MWUI_PART_PICK,
    MWUI_PART_GAP,
    MWUI_PART_ON,
    MWUI_PART_TRACK
} MwuiPart;

/* What the pointer is on: a row, 0 for none, and the part of it. */
typedef struct {
    int id;
    MwuiPart part;
} MwuiTarget;

/* Finds what the pointer takes at a point. The clicks and the lights under the pointer both ask this and nothing else.
 * A box that holds the point comes first: the last row in tree order, and in it an arrow before the graphic behind it. With no box on the
 * point, the one with the nearest edge takes it, in a straight line and up to MWUI_POINTER_REACH at scale window pixels per design unit.
 * So two boxes share the room between them at its middle. The parts of a row compete in the same way. A greyed row competes as any other
 * and takes nothing, so a press on it never lands on its neighbor. No row for a null theme or a scale not above zero. */
MwuiTarget mwui_target_at(const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale, float x, float y);

/* The place of the panel that holds the pointer in the boxes, the last one of a tree with several, or -1 for none. */
int mwui_pointer_holder(const MwuiBox *boxes, int count);

/* The end of the boxes a box holds: the first one after it that is no deeper than it is. */
int mwui_box_end(const MwuiBox *boxes, int count, int at);

/* The place of an arrow of a tab selector: in the 4 by 10 shape of its picture, height tall in the middle of the row and one
 * pad off the edge of the row. It depends on the row alone, so the arrow stands still whatever the tab is called. */
MwuiRect mwui_tab_arrow(const MwuiTheme *theme, float scale, MwuiRect row, float height, bool right);

/* The cells of the picture of a < > arrow of an option row, w by h with its left side at x: in the middle of the height of the row,
 * however tall the row is. Every arrow picture of a page stands where this puts it. */
static inline MwuiCells mwui_arrow_cells(MwuiCells row, float x, float w, float h)
{
    return (MwuiCells){x, row.y + 0.5f * (row.h - h), w, h};
}

/* The box of an arrow of a choice or tab selector: its picture, and for a tab selector all from the arrow to the edge of the row and as
 * tall as the row. False for a row that is no focusable choice or tab selector or that shows no such arrow. */
bool mwui_arrow_box(const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale, int id, bool right, MwuiRect *box);

/* The focusable choice or tab selector a row is, or that a button over the middle of one names in turns_back. NULL for any other. */
const MwuiBox *mwui_selector_of(const MwuiBox *boxes, int count, int id);

/* The picture or the room that is an arrow of a choice, or NULL for a row that shows none. The scene draws the arrows of a tab selector itself. */
const MwuiBox *mwui_arrow_picture(const MwuiBox *boxes, int count, int id, bool right);

/* The id of the first focusable box in tree order, or 0 when there is none. */
int mwui_focus_first(const MwuiBox *boxes, int count);

/* The id of the focusable box nearest the current one in a direction, or the current id when none lies that way. A box that
 * stands in line with the current one, so that the two overlap across the direction, comes before every box that does not,
 * and of two as near the one with the nearer middle. A current id that is not focusable starts from the first focusable box.
 * A box that names its own steps moves to those rows alone, and stays when a direction names none or one that is not there. */
int mwui_focus_step(const MwuiBox *boxes, int count, int current, MwuiDir dir);

#ifdef __cplusplus
}
#endif

#endif
