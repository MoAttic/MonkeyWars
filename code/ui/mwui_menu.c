/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The declarative menu framework: tree layout, 9 rect slices, hit test and focus steps. See mwui_menu.h. */
#include "mwui_menu.h"
#include "bay_extra.h"
#include <float.h>
#include <math.h>

/* The most children of a container. A page places each child by its own cells, so only the boxes of the caller bound it. */
enum { MAX_DEPTH = 32, MAX_CHILDREN = 128 };

/* The focus step, in window pixels: the distance under which two middles or two edges are the same place, and the weight of
 * the distance across the direction for a box out of line and for one in line. */
#define FOCUS_SAME_PLACE 0.5f
#define FOCUS_CROSS_WEIGHT 4.0f
#define FOCUS_TIE_WEIGHT 0.001f

/* The part of a cell a spare box may pass an edge by, which is the rounding of its place. */
#define SPARE_SLACK 0.01f

/* Tells whether a scale is a finite number above zero. */
static bool scale_ok(float scale)
{
    return isfinite(scale) && scale > 0.0f;
}

bool mwui_node_is_glass(const MwuiNode *node)
{
    if (!node)
        return false;
    const bool pane = node->kind == MWUI_PANEL && node->skin == MWUI_SKIN_NONE;
    const bool worn = node->plain || node->caption || node->bare;
    return pane && !worn;
}

MwuiSkin mwui_node_skin(const MwuiNode *node)
{
    if (!node)
        return MWUI_SKIN_NONE;
    if (node->plain || node->caption || node->bare)
        return MWUI_SKIN_NONE;
    if (node->skin != MWUI_SKIN_NONE)
        return node->skin;
    switch ((int)node->kind) {
    case MWUI_BUTTON:
    case MWUI_CHOICE:
    case MWUI_TEXT_ENTRY:
    case MWUI_SLIDER: /* the row is a button: the track and its fill are drawn in it by the engine */
        return MWUI_SKIN_BUTTON;
    default:
        return MWUI_SKIN_NONE;
    }
}

/**
 * Tells whether a node holds children.
 * @param n the node
 * @return 1 for a panel, box, grid or page, else 0
 */
static int is_container(const MwuiNode *n)
{
    const bool boxed = n->kind == MWUI_VBOX || n->kind == MWUI_HBOX || n->kind == MWUI_GRID;
    return boxed || n->kind == MWUI_PANEL || n->kind == MWUI_PAGE;
}

/**
 * Tells whether a node is a control, greyed or not.
 * @param n the node
 * @return true for a button, slider, choice, tab selector or text entry
 */
static bool is_control(const MwuiNode *n)
{
    const bool pressed = n->kind == MWUI_BUTTON || n->kind == MWUI_SLIDER || n->kind == MWUI_CHOICE;
    const bool entered = n->kind == MWUI_TABS || n->kind == MWUI_TEXT_ENTRY;
    return pressed || entered;
}

/**
 * Tells whether a node takes the focus.
 * @param n the node
 * @return 1 for a control that is not greyed, else 0
 */
static int is_focusable(const MwuiNode *n)
{
    return !n->disabled && is_control(n);
}

/**
 * The rows a grid needs for its children.
 * @param n the grid node, its columns above zero
 * @return the row count, at least 1 for a grid with children, 0 for an empty one
 */
static int grid_rows(const MwuiNode *n)
{
    /* Rounded up without adding the columns to the count, which overflows for huge columns. */
    return n->child_count > 0 ? (n->child_count - 1) / n->columns + 1 : 0;
}

typedef struct {
    float l, r, t, b;
} Border;

/* Only a pane of glass and a container that wears a skin have a border: the pad, and for a skin its insets, all scaled. */
static Border border_of(const MwuiNode *n, const MwuiTheme *theme, float scale)
{
    Border b = {0, 0, 0, 0};
    if (mwui_node_is_glass(n)) {
        b.l = b.r = (n->pad_x > 0.0f ? n->pad_x : theme->spacing.pad) * scale;
        b.t = b.b = (n->pad_y > 0.0f ? n->pad_y : theme->spacing.pad) * scale;
        return b;
    }
    const MwuiSkin skin = mwui_node_skin(n);
    const MwuiSkinSpec *spec = is_container(n) ? mwui_theme_skin(theme, skin) : NULL;
    if (!spec)
        return b;
    /* A node may keep its own pad across, then a skin its own: 0 on an axis takes the theme's. */
    const MwuiSkinPad own = theme->skin_pad[skin];
    const float skin_x = own.x > 0.0f ? own.x : theme->spacing.pad;
    const float skin_y = own.y > 0.0f ? own.y : theme->spacing.pad;
    const float pad_x = (n->pad_x > 0.0f ? n->pad_x : skin_x) * scale;
    const float pad_y = (n->pad_y > 0.0f ? n->pad_y : skin_y) * scale;
    const float cell = mwui_skin_texel(spec) * scale; /* window pixels a source texel covers */
    b.l = (float)spec->inset_left * cell + pad_x;
    b.r = (float)spec->inset_right * cell + pad_x;
    b.t = (float)spec->inset_top * cell + pad_y;
    b.b = (float)spec->inset_bottom * cell + pad_y;
    return b;
}

typedef struct {
    float w, h;
} Size;

/* A panel without stretch in a VBOX or HBOX is centred at its own size on the cross axis. */
static int is_free_panel(const MwuiNode *parent, const MwuiNode *child)
{
    const bool lined = parent->kind == MWUI_VBOX || parent->kind == MWUI_HBOX;
    return lined && child->kind == MWUI_PANEL && !child->stretch;
}

/* A width held between the theme's panel_min_w and panel_max_w at a scale. */
static float panel_band(const MwuiTheme *theme, float scale, float w)
{
    const float lo = theme->spacing.panel_min_w * scale, hi = theme->spacing.panel_max_w * scale;
    if (w < lo)
        return lo;
    return w > hi ? hi : w;
}

float mwui_panel_cross(const MwuiNode *panel, const MwuiTheme *theme, float scale, float measured, float box)
{
    const bool given = panel && theme;
    if (!given || !scale_ok(scale) || !isfinite(box))
        return 0.0f;
    if (panel->stretch)
        return box;
    const bool narrow = panel->min_w > 0.0f && panel->min_w < theme->spacing.panel_min_w;
    const float w = narrow ? fminf(measured, theme->spacing.panel_max_w * scale) : panel_band(theme, scale, measured);
    return w > box ? box : w;
}

static Size measure(const MwuiNode *n, const MwuiTheme *theme, float scale, int depth);

/* The size of a grid: every cell as large as its largest child. */
static Size measure_grid(const MwuiNode *n, const MwuiTheme *theme, float scale, int depth)
{
    const Border b = border_of(n, theme, scale);
    const float gap = theme->spacing.gap * scale;
    float cell_w = 0, cell_h = 0;
    for (int i = 0; i < n->child_count && n->columns > 0; i++) {
        const Size c = measure(&n->children[i], theme, scale, depth + 1);
        cell_w = c.w > cell_w ? c.w : cell_w;
        cell_h = c.h > cell_h ? c.h : cell_h;
    }
    const int rows = n->columns > 0 ? grid_rows(n) : 0;
    const int cols = n->child_count < n->columns ? n->child_count : n->columns;
    const float gaps_w = cols > 1 ? gap * (float)(cols - 1) : 0.0f;
    const float gaps_h = rows > 1 ? gap * (float)(rows - 1) : 0.0f;
    return (Size){(float)cols * cell_w + gaps_w + b.l + b.r, (float)rows * cell_h + gaps_h + b.t + b.b};
}

/* The size of a VBOX, HBOX or panel: its children in a line. */
static Size measure_line(const MwuiNode *n, const MwuiTheme *theme, float scale, int depth)
{
    const Border b = border_of(n, theme, scale);
    const int count = n->child_count < MAX_CHILDREN ? n->child_count : MAX_CHILDREN;
    const float gap = theme->spacing.gap * scale;
    float main = 0, cross = 0;
    const int horizontal = n->kind == MWUI_HBOX;
    for (int i = 0; i < count; i++) {
        Size c = measure(&n->children[i], theme, scale, depth + 1);
        if (n->kind == MWUI_VBOX && is_free_panel(n, &n->children[i]))
            c.w = mwui_panel_cross(&n->children[i], theme, scale, c.w, FLT_MAX);
        main += horizontal ? c.w : c.h;
        const float x = horizontal ? c.h : c.w;
        if (x > cross)
            cross = x;
    }
    if (count > 1)
        main += gap * (float)(count - 1);
    const float width = horizontal ? main : cross;
    const float height = horizontal ? cross : main;
    return (Size){width + b.l + b.r, height + b.t + b.b};
}

/* The size of a node without children. A spacer and a viewport have none of their own. */
static Size measure_leaf(const MwuiNode *n, const MwuiTheme *theme, float scale)
{
    if (n->kind == MWUI_SPACER || n->kind == MWUI_VIEWPORT)
        return (Size){0, 0};
    const bool track = n->kind == MWUI_SLIDER || n->kind == MWUI_BAR;
    const float height = !track && n->caption ? theme->spacing.caption_h : theme->spacing.row_h;
    return (Size){theme->spacing.slider_w * scale, height * scale};
}

/* The theme with the lower rows of a page under Options, which a compact node gives all it holds. */
static MwuiTheme compact_theme(const MwuiTheme *theme)
{
    MwuiTheme low = *theme;
    low.spacing.row_h = low.spacing.compact_h;
    return low;
}

static Size measure(const MwuiNode *n, const MwuiTheme *theme, float scale, int depth)
{
    MwuiTheme low;
    if (n->compact) {
        low = compact_theme(theme);
        theme = &low;
    }
    Size s = {0, 0};
    if (depth > MAX_DEPTH)
        return s;
    /* A page fills the room it is given: its cells follow from that room. */
    if (n->kind == MWUI_GRID)
        s = measure_grid(n, theme, scale, depth);
    else if (!is_container(n))
        s = measure_leaf(n, theme, scale);
    else if (n->kind != MWUI_PAGE)
        s = measure_line(n, theme, scale, depth);
    if (n->min_w * scale > s.w)
        s.w = n->min_w * scale;
    if (n->min_h * scale > s.h)
        s.h = n->min_h * scale;
    return s;
}

static int count_nodes(const MwuiNode *n, int depth)
{
    if (depth > MAX_DEPTH)
        return -1;
    int total = 1;
    if (n->kind == MWUI_GRID && n->columns <= 0)
        return -1;
    if (n->kind != MWUI_GRID && n->columns != 0)
        return -1;
    if (is_container(n)) {
        if (n->kind != MWUI_PAGE && n->child_count > MAX_CHILDREN)
            return -1;
        for (int i = 0; i < n->child_count; i++) {
            const int c = count_nodes(&n->children[i], depth + 1);
            if (c < 0)
                return -1;
            total += c;
        }
    }
    return total;
}

typedef struct {
    const MwuiTheme *theme;
    float scale;
    MwuiBox *out;
    int written;
} Solve;

MwuiRect mwui_page_box(MwuiRect page, MwuiCells cells)
{
    const float cell_w = (page.x1 - page.x0) / (float)MWUI_PAGE_COLUMNS;
    const float cell_h = (page.y1 - page.y0) / (float)MWUI_PAGE_ROWS;
    return (MwuiRect){floorf(page.x0 + cells.x * cell_w + 0.5f), floorf(page.y0 + cells.y * cell_h + 0.5f),
                      floorf(page.x0 + (cells.x + cells.w) * cell_w + 0.5f),
                      floorf(page.y0 + (cells.y + cells.h) * cell_h + 0.5f)};
}

/* A square page in a box: its left top corner, the side of a cell in window pixels and the columns it is wide. */
typedef struct {
    float x, y, cell, columns;
} SquarePage;

static SquarePage square_page(MwuiRect page, const MwuiWiden *widen)
{
    const float w = page.x1 - page.x0, h = page.y1 - page.y0;
    const float cell = mwui_square_cell(w, h, widen), columns = mwui_square_columns(w, h, widen);
    return (SquarePage){page.x0 + (w - columns * cell) * 0.5f, page.y0 + (h - (float)MWUI_PAGE_ROWS * cell) * 0.5f, cell,
                        columns};
}

/* Moves the two sides of some cells to where hold keeps them on a page of so many columns. */
static MwuiCells held_cells(float columns, MwuiCells cells, MwuiHold hold)
{
    const float wider = columns - (float)MWUI_PAGE_COLUMNS;
    const int left = hold == MWUI_HOLD_LEFT || hold == MWUI_HOLD_SPAN || hold == MWUI_HOLD_LEFT_CENTRE;
    const int right = hold == MWUI_HOLD_RIGHT || hold == MWUI_HOLD_SPAN || hold == MWUI_HOLD_CENTRE_RIGHT;
    float x0 = 0.0f;
    if (!left)
        x0 = hold == MWUI_HOLD_RIGHT ? wider : wider * 0.5f;
    float x1 = wider;
    if (!right)
        x1 = hold == MWUI_HOLD_LEFT ? 0.0f : wider * 0.5f;
    return (MwuiCells){cells.x + x0, cells.y, cells.w + x1 - x0, cells.h};
}

static MwuiRect square_rect(const SquarePage *at, MwuiCells cells)
{
    return (MwuiRect){floorf(at->x + cells.x * at->cell + 0.5f), floorf(at->y + cells.y * at->cell + 0.5f),
                      floorf(at->x + (cells.x + cells.w) * at->cell + 0.5f),
                      floorf(at->y + (cells.y + cells.h) * at->cell + 0.5f)};
}

MwuiRect mwui_square_box(MwuiRect page, const MwuiWiden *widen, MwuiCells cells, MwuiHold hold)
{
    const SquarePage at = square_page(page, widen);
    return square_rect(&at, held_cells(at.columns, cells, hold));
}

/* The square page a node stands in: how it widens, NULL outside one, the hold its children take and how far they move for each
 * cell a bay gains. */
typedef struct {
    const MwuiWiden *square;
    MwuiHold hold;
    float shift;
} PageHold;

/* The box of a child of a square page. A spare one that does not fit between the edges has no area. */
static MwuiRect square_child(MwuiRect page, PageHold in, const MwuiNode *child)
{
    const MwuiWiden *widen = in.square;
    const SquarePage at = square_page(page, widen);
    const MwuiGrow grow = {in.shift + child->grow.x, child->grow.w};
    MwuiCells cells = held_cells(at.columns, bay_extra_cells(page, widen, child->cells, grow),
                                 child->hold != MWUI_HOLD_PAGE ? child->hold : in.hold);
    const bool past_left = cells.x < widen->left - SPARE_SLACK;
    const bool past_right = cells.x + cells.w + child->reach > at.columns - widen->right + SPARE_SLACK;
    const bool outside = past_left || past_right;
    if (child->spare && outside)
        cells.w = cells.h = 0.0f;
    return square_rect(&at, cells);
}

/* The columns a child of a square page is cut to: those between the two edges, those it shows in, or what the two share. */
static MwuiRect cut_room(MwuiRect page, PageHold in, const MwuiNode *child)
{
    const MwuiWiden *widen = in.square;
    const SquarePage at = square_page(page, widen);
    MwuiRect room = {-INFINITY, 0.0f, INFINITY, 0.0f};
    if (child->cut)
        room = square_rect(&at, (MwuiCells){widen->left - widen->behind, 0.0f,
                                            at.columns - widen->left - widen->right + 2.0f * widen->behind, 0.0f});
    if (child->seen.w > 0.0f) {
        const MwuiNode columns = {.hold = child->hold, .grow = {.x = child->grow.x}, .cells = child->seen};
        const MwuiRect seen = square_child(page, in, &columns);
        room.x0 = fmaxf(room.x0, seen.x0);
        room.x1 = fminf(room.x1, seen.x1);
    }
    return room;
}

/* Cuts a solved child of a square page that asks for it, on whole pixels, and names the shares of its picture that went. A box past an
 * end is left with no width. */
static void cut_box(MwuiRect page, PageHold in, MwuiBox *box)
{
    const bool cuts = box->node->cut || box->node->seen.w > 0.0f;
    if (!in.square || !cuts)
        return;
    const MwuiRect room = cut_room(page, in, box->node);
    const MwuiRect whole = box->rect;
    const float width = whole.x1 - whole.x0;
    if (!(width > 0.0f))
        return;
    box->rect.x0 = fminf(fmaxf(whole.x0, room.x0), whole.x1);
    box->rect.x1 = fmaxf(fminf(whole.x1, room.x1), box->rect.x0);
    box->cut_left = (box->rect.x0 - whole.x0) / width;
    box->cut_right = (whole.x1 - box->rect.x1) / width;
}

static void place(Solve *s, const MwuiNode *n, MwuiRect rect, int depth, PageHold page);

/* Places the children of a page, each by its own cells. */
static void place_page(Solve *s, const MwuiNode *n, MwuiRect rect, int depth, PageHold page)
{
    PageHold here = page;
    if (n->square)
        here.square = n->square;
    if (n->hold != MWUI_HOLD_PAGE)
        here.hold = n->hold;
    here.shift += n->grow.x;
    for (int i = 0; i < n->child_count; i++) {
        const MwuiNode *child = &n->children[i];
        MwuiRect child_rect = rect;
        if (child->kind != MWUI_PAGE)
            child_rect = here.square ? square_child(rect, here, child)
                                     : mwui_page_box(rect, child->cells);
        MwuiBox *placed = &s->out[s->written];
        place(s, child, child_rect, depth + 1, here);
        cut_box(rect, here, placed);
    }
}

/* The room inside the border of a container. */
static MwuiRect content_box(const Solve *s, const MwuiNode *n, MwuiRect rect)
{
    const Border b = border_of(n, s->theme, s->scale);
    MwuiRect in = {rect.x0 + b.l, rect.y0 + b.t, rect.x1 - b.r, rect.y1 - b.b};
    if (in.x1 < in.x0)
        in.x1 = in.x0;
    if (in.y1 < in.y0)
        in.y1 = in.y0;
    return in;
}

/* Places the children of a grid in equal cells. */
static void place_grid(Solve *s, const MwuiNode *n, MwuiRect in, int depth, PageHold page)
{
    const int cols = n->columns;
    const int rows = grid_rows(n);
    const float gap_x = cols > 1 ? s->theme->spacing.gap * s->scale : 0.0f;
    const float gap_y = rows > 1 ? s->theme->spacing.gap * s->scale : 0.0f;
    const float cell_w = (in.x1 - in.x0 - gap_x * (float)(cols > 1 ? cols - 1 : 0)) / (float)cols;
    const float cell_h = rows > 0 ? (in.y1 - in.y0 - gap_y * (float)(rows - 1)) / (float)rows : 0.0f;
    for (int i = 0; i < n->child_count; i++) {
        const int column = i % cols, row = i / cols;
        const float x = in.x0 + (float)column * (cell_w + gap_x);
        const float y = in.y0 + (float)row * (cell_h + gap_y);
        const float right_edge = x + (cell_w > 0.0f ? cell_w : 0.0f);
        place(s, &n->children[i], (MwuiRect){x, y, right_edge, y + (cell_h > 0.0f ? cell_h : 0.0f)}, depth + 1, page);
    }
}

/* The children of a line: their sizes along and across it, and the sums of the fixed and the weighted ones along it. */
typedef struct {
    float size[MAX_CHILDREN], cross[MAX_CHILDREN];
    float fixed, weighted, weight_sum;
} Line;

static void measure_children(const Solve *s, const MwuiNode *n, int depth, bool horizontal, Line *line)
{
    for (int i = 0; i < n->child_count; i++) {
        const Size c = measure(&n->children[i], s->theme, s->scale, depth + 1);
        line->size[i] = horizontal ? c.w : c.h;
        line->cross[i] = horizontal ? c.h : c.w;
        if (n->children[i].weight > 0.0f) {
            line->weighted += line->size[i];
            line->weight_sum += n->children[i].weight;
        } else {
            line->fixed += line->size[i];
        }
    }
}

/* Shares the free room of a line among the weighted children. */
static void grow_line(const MwuiNode *n, Line *line, float free_room)
{
    for (int i = 0; i < n->child_count; i++)
        if (n->children[i].weight > 0.0f)
            line->size[i] += free_room * n->children[i].weight / line->weight_sum;
}

/* Takes what a line lacks from the weighted children first, then from the fixed ones. */
static void shrink_line(const MwuiNode *n, Line *line, float deficit)
{
    const float take = deficit < line->weighted ? deficit : line->weighted;
    if (line->weighted > 0.0f)
        for (int i = 0; i < n->child_count; i++)
            if (n->children[i].weight > 0.0f)
                line->size[i] *= 1.0f - take / line->weighted;
    const float left = deficit - take;
    if (left > 0.0f && line->fixed > 0.0f) {
        const float k = left < line->fixed ? 1.0f - left / line->fixed : 0.0f;
        for (int i = 0; i < n->child_count; i++)
            if (n->children[i].weight <= 0.0f)
                line->size[i] *= k;
    }
}

/* The box of a child that starts at a place along a line, cut at the end of the room. */
static MwuiRect line_slot(MwuiRect in, bool horizontal, float at, float size)
{
    MwuiRect r = in;
    if (horizontal) {
        r.x0 = at > in.x1 ? in.x1 : at;
        r.x1 = at + size > in.x1 ? in.x1 : at + size;
    } else {
        r.y0 = at > in.y1 ? in.y1 : at;
        r.y1 = at + size > in.y1 ? in.y1 : at + size;
    }
    return r;
}

/* Centres a free panel on the cross axis of its line at its own size. */
static MwuiRect centred_slot(const Solve *s, const MwuiNode *child, MwuiRect in, MwuiRect r, bool horizontal, float cross)
{
    if (horizontal) { /* the cross axis is the height: the panel keeps its own, centred */
        const float room_y = in.y1 - in.y0;
        const float h = cross > room_y ? room_y : cross;
        r.y0 = in.y0 + (room_y - h) * 0.5f;
        r.y1 = r.y0 + h;
    } else {
        const float room_x = in.x1 - in.x0;
        const float w = mwui_panel_cross(child, s->theme, s->scale, cross, room_x);
        r.x0 = in.x0 + (room_x - w) * 0.5f;
        r.x1 = r.x0 + w;
    }
    return r;
}

/* Places the children of a VBOX, HBOX or panel one after the other. */
static void place_line(Solve *s, const MwuiNode *n, MwuiRect in, int depth, PageHold page)
{
    const int count = n->child_count;
    const bool horizontal = n->kind == MWUI_HBOX;
    const float room = horizontal ? in.x1 - in.x0 : in.y1 - in.y0;
    Line line = {.fixed = 0};
    measure_children(s, n, depth, horizontal, &line);
    float gap = count > 1 ? s->theme->spacing.gap * s->scale : 0.0f;
    if (count > 1 && gap * (float)(count - 1) > room)
        gap = room / (float)(count - 1);
    const float free_room = room - line.fixed - line.weighted - gap * (float)(count > 1 ? count - 1 : 0);
    if (free_room >= 0.0f)
        grow_line(n, &line, free_room);
    else
        shrink_line(n, &line, -free_room);
    float at = horizontal ? in.x0 : in.y0;
    for (int i = 0; i < count; i++) {
        MwuiRect r = line_slot(in, horizontal, at, line.size[i]);
        if (is_free_panel(n, &n->children[i]))
            r = centred_slot(s, &n->children[i], in, r, horizontal, line.cross[i]);
        at += line.size[i] + gap;
        place(s, &n->children[i], r, depth + 1, page);
    }
}

static void place(Solve *s, const MwuiNode *n, MwuiRect rect, int depth, PageHold page)
{
    MwuiBox *box = &s->out[s->written++];
    box->node = n;
    box->rect = rect;
    box->depth = depth;
    box->focusable = is_focusable(n);
    box->cut_left = box->cut_right = 0.0f;
    if (!is_container(n))
        return;
    const MwuiTheme *const outer = s->theme;
    MwuiTheme low;
    if (n->compact) {
        low = compact_theme(outer);
        s->theme = &low;
    }
    if (n->kind == MWUI_PAGE)
        place_page(s, n, rect, depth, page);
    else if (n->kind == MWUI_GRID)
        place_grid(s, n, content_box(s, n, rect), depth, page);
    else
        place_line(s, n, content_box(s, n, rect), depth, page);
    s->theme = outer;
}

/* Tells whether a box has an area. */
static bool has_area(MwuiRect r)
{
    return r.x1 > r.x0 && r.y1 > r.y0;
}

/* Tells whether a view has finite edges and an area. */
static bool view_ok(MwuiRect view)
{
    const bool left_top = isfinite(view.x0) && isfinite(view.y0);
    const bool right_bottom = isfinite(view.x1) && isfinite(view.y1);
    return left_top && right_bottom && has_area(view);
}

/* Boxes stand in tree order, so a pane holds every box after it that is deeper than it is. */
static void mark_glass(MwuiBox *out, int written)
{
    int pane = -1;
    for (int i = 0; i < written; i++) {
        if (pane >= 0 && out[i].depth <= pane)
            pane = -1;
        if (pane < 0 && mwui_node_is_glass(out[i].node))
            pane = out[i].depth;
        out[i].glass = pane >= 0;
    }
}

int mwui_layout(const MwuiNode *root, const MwuiTheme *theme, MwuiRect view, float scale, MwuiBox *out, int capacity)
{
    if (!root || !theme || !out)
        return -1;
    if (!scale_ok(scale) || !view_ok(view))
        return -1;
    const int need = count_nodes(root, 0);
    if (need < 0 || need > capacity)
        return -1;
    Solve s = {theme, scale, out, 0};
    place(&s, root, view, 0, (PageHold){NULL, MWUI_HOLD_CENTRE, 0.0f});
    mark_glass(out, s.written);
    return s.written;
}

bool mwui_measure(const MwuiNode *root, const MwuiTheme *theme, float scale, float *width, float *height)
{
    const bool given = root && theme;
    const bool wanted = width && height;
    if (!given || !wanted || !scale_ok(scale))
        return false;
    if (count_nodes(root, 0) < 0)
        return false;
    const Size s = measure(root, theme, scale, 0);
    *width = s.w;
    *height = s.h;
    return true;
}

float mwui_slider_track(const MwuiTheme *theme, float scale, float row_w)
{
    return fminf(theme->spacing.slider_w * scale, row_w * 0.25f);
}

/* Half the side of the box of a button that a pointer anywhere is on: past every window and the point a bar press maps to. */
static constexpr float ANYWHERE_EDGE = 2.0e9f;

/* The kind of pointer box of a focusable node. */
static MoTechPointerBoxKind pointer_kind(MwuiKind kind)
{
    switch ((int)kind) {
    case MWUI_SLIDER:
        return MOTECH_POINTER_SLIDER;
    case MWUI_CHOICE:
        return MOTECH_POINTER_STEPPER;
    case MWUI_TABS:
        return MOTECH_POINTER_TAB;
    default:
        return MOTECH_POINTER_BUTTON;
    }
}

/* The box in which a pointer is on a row. */
static MwuiRect taken_box(const MwuiBox *b)
{
    return b->node->anywhere ? (MwuiRect){-ANYWHERE_EDGE, -ANYWHERE_EDGE, ANYWHERE_EDGE, ANYWHERE_EDGE} : b->rect;
}

/* The pointer box of a solved box, with the track of a slider when there is a theme. */
static MoTechPointerBox pointer_box(const MwuiBox *b, const MwuiTheme *theme, float scale)
{
    const MoTechPointerBoxKind kind = pointer_kind(b->node->kind);
    const MwuiRect on = taken_box(b);
    const MoTechViewportRect rect = {on.x0, on.y0, on.x1 - on.x0, on.y1 - on.y0};
    MoTechViewportRect track = rect;
    if (kind == MOTECH_POINTER_SLIDER && theme) {
        const float right = b->rect.x1 - theme->spacing.pad * scale;
        const float left = fmaxf(right - mwui_slider_track(theme, scale, rect.w), b->rect.x0);
        if (right > left)
            track = (MoTechViewportRect){left, rect.y, right - left, rect.h};
    }
    return (MoTechPointerBox){(uint32_t)b->node->id, kind, rect, track, true};
}

/* Tells whether a pointer box before a place in a list has an id. */
static bool has_id(const MoTechPointerBox *boxes, int count, uint32_t id)
{
    for (int i = 0; i < count; i++)
        if (boxes[i].id == id)
            return true;
    return false;
}

int mwui_pointer_boxes(const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale, MoTechPointerBox *out,
                       int capacity)
{
    const bool sized = count >= 0 && capacity >= 0;
    if (!out || !sized)
        return -1;
    const bool unlisted = !boxes && count > 0;
    const bool unscaled = theme && !scale_ok(scale);
    if (unlisted || unscaled)
        return -1;
    int written = 0;
    for (int i = 0; i < count; i++) {
        const MwuiBox *b = &boxes[i];
        if (!b->focusable || b->node->id <= 0)
            continue;
        if (written >= capacity || has_id(out, written, (uint32_t)b->node->id))
            return -1;
        out[written++] = pointer_box(b, theme, scale);
    }
    return written;
}

/* Tells whether a box holds a point. Its last edges belong to the box after it. */
static bool holds(MwuiRect box, float x, float y)
{
    const bool across = x >= box.x0 && x < box.x1, down = y >= box.y0 && y < box.y1;
    return across && down;
}

/* The square of the distance from a point to the nearest edge of a box, 0 on it. */
static float apart_from(MwuiRect r, float x, float y)
{
    const float dx = fmaxf(fmaxf(r.x0 - x, x - r.x1), 0.0f), dy = fmaxf(fmaxf(r.y0 - y, y - r.y1), 0.0f);
    return dx * dx + dy * dy;
}

/* The boxes that compete for a point: the one that holds it leads, else the nearest one within the grace. */
typedef struct Contest {
    float x, y;
    float grace; /* the square of the grace in window pixels */
    float best;  /* the square of the distance of the nearest box so far */
    bool held;   /* a box holds the point */
} Contest;

/* Opens a contest for a point with a grace in window pixels. */
static Contest contest_at(float x, float y, float grace)
{
    return (Contest){.x = x, .y = y, .grace = grace * grace, .best = INFINITY};
}

/* Lets a box compete and tells whether it leads now. Of two that hold the point or are as near the first one stays. */
static bool leads(Contest *contest, MwuiRect box)
{
    if (contest->held || !has_area(box))
        return false;
    contest->held = holds(box, contest->x, contest->y);
    if (contest->held)
        return true;
    const float apart = apart_from(box, contest->x, contest->y);
    if (apart > contest->grace || !(apart < contest->best))
        return false;
    contest->best = apart;
    return true;
}

/* Tells whether no other focusable box has the id of a row. */
static bool is_named_once(const MwuiBox *boxes, int count, const MwuiBox *row)
{
    for (int i = 0; i < count; i++)
        if (&boxes[i] != row && boxes[i].focusable && boxes[i].node->id == row->node->id)
            return false;
    return true;
}

int mwui_box_end(const MwuiBox *boxes, int count, int at)
{
    int end = at + 1;
    while (end < count && boxes[end].depth > boxes[at].depth)
        end++;
    return end;
}

int mwui_pointer_holder(const MwuiBox *boxes, int count)
{
    for (int i = count - 1; boxes && i >= 0; i--)
        if (boxes[i].node->holds)
            return i;
    return -1;
}

/* The boxes whose rows the pointer may take: those of the panel that holds it, or all of them. */
typedef struct {
    int first, end;
} PointerSpan;

static PointerSpan pointer_span(const MwuiBox *boxes, int count)
{
    const int holder = mwui_pointer_holder(boxes, count);
    if (holder < 0)
        return (PointerSpan){0, count};
    return (PointerSpan){holder, mwui_box_end(boxes, count, holder)};
}

/* The row that takes a point with a grace in window pixels, 0 for the boxes alone, or NULL for none. A greyed row competes as any other
 * and takes nothing, and so does one that shares its id, as a click on it could mean the other. The rows compete from the last one to
 * the first, as a later one lies over those before it. A panel that holds the pointer lets no row outside it compete. */
static const MwuiBox *row_at(const MwuiBox *boxes, int count, float x, float y, float grace)
{
    const bool listed = boxes && count > 0 && count <= MWUI_HIT_MAX_BOXES;
    if (!listed || !isfinite(x) || !isfinite(y))
        return NULL;
    Contest contest = contest_at(x, y, grace);
    const MwuiBox *found = NULL;
    const PointerSpan span = pointer_span(boxes, count);
    for (int i = span.end - 1; i >= span.first; i--) {
        const MwuiBox *b = &boxes[i];
        if (is_control(b->node) && b->node->id > 0 && leads(&contest, taken_box(b)))
            found = b;
    }
    const bool taken = contest.held || grace > 0.0f;
    const bool live = taken && found && found->focusable;
    return live && is_named_once(boxes, count, found) ? found : NULL;
}

int mwui_hit(const MwuiBox *boxes, int count, float x, float y)
{
    const MwuiBox *row = row_at(boxes, count, x, y, 0.0f);
    return row ? row->node->id : 0;
}

/* The width of the picture of an arrow for each unit of its height. */
static constexpr float ARROW_ASPECT = 0.4f;

MwuiRect mwui_tab_arrow(const MwuiTheme *theme, float scale, MwuiRect row, float height, bool right)
{
    const float pad = theme->spacing.pad * scale, width = height * ARROW_ASPECT;
    const float x0 = right ? row.x1 - pad - width : row.x0 + pad;
    const float y0 = (row.y0 + row.y1 - height) * 0.5f;
    return (MwuiRect){x0, y0, x0 + width, y0 + height};
}

/* The focusable box of a row, or NULL when there is none. */
static const MwuiBox *row_box(const MwuiBox *boxes, int count, int id)
{
    for (int i = 0; i < count; i++)
        if (boxes[i].focusable && boxes[i].node->id == id)
            return &boxes[i];
    return NULL;
}

/* Tells whether a kind of row is turned by left and right and shows it with arrows. */
static bool is_selector(MwuiKind kind)
{
    return kind == MWUI_CHOICE || kind == MWUI_TABS;
}

/* A button that turns the row back is no arrow. */
const MwuiBox *mwui_arrow_picture(const MwuiBox *boxes, int count, int id, bool right)
{
    for (int i = 0; boxes && id > 0 && i < count; i++) {
        const MwuiNode *node = boxes[i].node;
        const int turns = right ? node->turns_on : node->turns_back;
        if (node->kind != MWUI_BUTTON && turns == id && has_area(boxes[i].rect))
            return &boxes[i];
    }
    return NULL;
}

const MwuiBox *mwui_selector_of(const MwuiBox *boxes, int count, int id)
{
    const MwuiBox *row = id > 0 ? row_box(boxes, count, id) : NULL;
    if (row && row->node->kind == MWUI_BUTTON)
        row = row->node->turns_back > 0 ? row_box(boxes, count, row->node->turns_back) : NULL;
    return row && is_selector(row->node->kind) ? row : NULL;
}

bool mwui_arrow_box(const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale, int id, bool right, MwuiRect *box)
{
    const bool given = boxes && theme;
    if (!given || !box)
        return false;
    if (id <= 0 || !scale_ok(scale))
        return false;
    const MwuiBox *row = row_box(boxes, count, id);
    if (!row || !is_selector(row->node->kind))
        return false;
    if (row->node->kind == MWUI_TABS) {
        const MwuiRect at = row->rect, arrow = mwui_tab_arrow(theme, scale, at, at.y1 - at.y0, right);
        *box = right ? (MwuiRect){arrow.x0, at.y0, at.x1, at.y1} : (MwuiRect){at.x0, at.y0, arrow.x1, at.y1};
        return true;
    }
    const MwuiBox *arrow = mwui_arrow_picture(boxes, count, id, right);
    if (!arrow)
        return false;
    *box = arrow->rect;
    return true;
}

/* The part of a selector that takes the point of a contest. The arrows compete first, as they lie over the graphic. */
static MwuiPart selector_part(const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale, const MwuiBox *row, Contest contest)
{
    static const MwuiPart arrows[2] = {MWUI_PART_BACK, MWUI_PART_ON};
    const int id = row->node->id;
    MwuiPart part = row->node->picks ? MWUI_PART_GAP : MWUI_PART_STEP;
    for (int right = 0; right < 2; right++) {
        MwuiRect box;
        if (mwui_arrow_box(boxes, count, theme, scale, id, right != 0, &box) && leads(&contest, box))
            part = arrows[right];
    }
    for (int i = 0; i < count; i++) {
        const MwuiNode *node = boxes[i].node;
        const bool words = node->kind == MWUI_LABEL && node->id == id;
        const bool middle = words || node->graphic_of == id;
        if (middle && leads(&contest, boxes[i].rect))
            part = row->node->picks ? MWUI_PART_PICK : MWUI_PART_STEP;
    }
    return part;
}

/* The part of a slider that takes the point of a contest. The track counts to the edge of the row, and the words of the level end one
 * gutter before it. */
static MwuiPart slider_part(const MwuiTheme *theme, float scale, const MwuiBox *row, Contest contest)
{
    const float from = pointer_box(row, theme, scale).track.x;
    const MwuiRect at = row->rect, words = {at.x0, at.y0, from - MWUI_ROW_GUTTER * scale, at.y1};
    MwuiPart part = MWUI_PART_NONE;
    if (leads(&contest, (MwuiRect){from, at.y0, at.x1, at.y1}))
        part = MWUI_PART_TRACK;
    if (row->node->value_key && leads(&contest, words))
        part = MWUI_PART_NONE;
    return part;
}

MwuiTarget mwui_target_at(const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale, float x, float y)
{
    static const MwuiTarget none = {0, MWUI_PART_NONE};
    if (!theme || !scale_ok(scale))
        return none;
    const float grace = MWUI_POINTER_REACH * scale;
    const MwuiBox *row = row_at(boxes, count, x, y, grace);
    if (!row)
        return none;
    MwuiTarget target = {row->node->id, MWUI_PART_NONE};
    if (is_selector(row->node->kind))
        target.part = selector_part(boxes, count, theme, scale, row, contest_at(x, y, grace));
    else if (row->node->kind == MWUI_SLIDER)
        target.part = slider_part(theme, scale, row, contest_at(x, y, grace));
    return target;
}

/* A box with so much room on every side. */
static MwuiRect grown(MwuiRect box, float by)
{
    return (MwuiRect){box.x0 - by, box.y0 - by, box.x1 + by, box.y1 + by};
}

float mwui_outline_line(float scale)
{
    return fmaxf(1.0f, roundf(MWUI_OUTLINE_LINE * scale));
}

MwuiRect mwui_arrow_outline(MwuiRect row, MwuiRect arrow, float scale)
{
    const MwuiRect room = grown(row, -2.0f * mwui_outline_line(scale)), wide = grown(arrow, MWUI_OUTLINE_ROOM * scale);
    return (MwuiRect){fmaxf(wide.x0, room.x0), fmaxf(wide.y0, room.y0), fminf(wide.x1, room.x1), fminf(wide.y1, room.y1)};
}

int mwui_focus_first(const MwuiBox *boxes, int count)
{
    for (int i = 0; boxes && i < count; i++)
        if (boxes[i].focusable && boxes[i].node->id != 0)
            return boxes[i].node->id;
    return 0;
}

/* The row that the named steps of a box give for a direction, or the current one when that row is not there. */
static int named_step(const MwuiBox *boxes, int count, const MwuiStep *step, MwuiDir dir, int current)
{
    int next;
    if (dir == MWUI_DIR_RIGHT)
        next = step->right;
    else if (dir == MWUI_DIR_LEFT)
        next = step->left;
    else
        next = dir == MWUI_DIR_UP ? step->up : step->down;
    return next != 0 && row_box(boxes, count, next) ? next : current;
}

/* How a box stands from another in a direction: whether it is in line with it, and its score, the lower the nearer.
 * False for a box that does not lie that way. */
static bool toward(const MwuiBox *from, const MwuiBox *b, MwuiDir dir, int *in_line, float *score)
{
    const float dx = (b->rect.x0 + b->rect.x1) * 0.5f - (from->rect.x0 + from->rect.x1) * 0.5f;
    const float dy = (b->rect.y0 + b->rect.y1) * 0.5f - (from->rect.y0 + from->rect.y1) * 0.5f;
    const bool vertical = dir == MWUI_DIR_UP || dir == MWUI_DIR_DOWN;
    const float main = vertical ? dy : dx;
    const float cross = vertical ? dx : dy;
    const float along = (dir == MWUI_DIR_DOWN || dir == MWUI_DIR_RIGHT) ? main : -main;
    /* Two boxes with one middle stand apart by the rounding of the layout at most, which is no direction. */
    if (!(along > FOCUS_SAME_PLACE))
        return false;
    const float overlap = vertical ? fminf(from->rect.x1, b->rect.x1) - fmaxf(from->rect.x0, b->rect.x0)
                                   : fminf(from->rect.y1, b->rect.y1) - fmaxf(from->rect.y0, b->rect.y0);
    *in_line = overlap > FOCUS_SAME_PLACE;
    /* In line the middle only parts two boxes as near as each other: the cells of one row under a full width row. */
    *score = along + (*in_line ? FOCUS_TIE_WEIGHT : FOCUS_CROSS_WEIGHT) * fabsf(cross);
    return true;
}

/* Whether a box that lies the way of a step is nearer than the best one so far: one in line before one out of line. */
static bool nearer(bool first, int in_line, int best_inline, float score, float best_score)
{
    const bool closer = in_line == best_inline && score < best_score;
    return first || in_line > best_inline || closer;
}

int mwui_focus_step(const MwuiBox *boxes, int count, int current, MwuiDir dir)
{
    const MwuiBox *from = boxes && current != 0 ? row_box(boxes, count, current) : NULL;
    if (!from)
        return mwui_focus_first(boxes, count);
    if (from->node->step)
        return named_step(boxes, count, from->node->step, dir, current);
    int best = current;
    int best_inline = 0;
    float best_score = 0;
    for (int i = 0; i < count; i++) {
        const MwuiBox *b = &boxes[i];
        if (!b->focusable || b->node->id == 0 || b == from)
            continue;
        int in_line = 0;
        float score = 0;
        if (!toward(from, b, dir, &in_line, &score))
            continue;
        if (nearer(best == current, in_line, best_inline, score, best_score)) {
            best = b->node->id;
            best_inline = in_line;
            best_score = score;
        }
    }
    return best;
}
