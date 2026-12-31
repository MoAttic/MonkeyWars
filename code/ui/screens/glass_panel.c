/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The floating glass panel of character select. See glass_panel.h.
 */
#include "ui/screens/glass_panel.h"

#include <math.h>

#include "qcommon/com_curves.h"
#include "ui/glass_shade.h"
#include "ui/menu_transition.h"
#include "ui/ui_text.h"

/* ---- how it moves ------------------------------------------------------------------------------------------------- */

/** Taken off a time that is compared, far over the rounding of a sum of steps. */
static constexpr double ROUNDING = 1e-6;
/** How far a row travels as it gives way, as a share of the height of the panel, and how fast the one that leaves fades. */
static constexpr float ROW_TRAVEL = 0.3f, ROW_FADE = 1.8f;

/** Gives how long a phase takes. */
static double phase_seconds(GlassPanelPhase phase) {
    return menu_anim_seconds(phase == GLASS_PANEL_FOLDS ? &MENU_ANIM_FOLD_OUT : &MENU_ANIM_CALM_IN);
}

void GlassPanel_Show(GlassPanel *panel, int row, bool large) {
    const bool open = GlassPanel_IsOpen(panel), leaves_middle = panel->large && !large;
    if (!open || leaves_middle) {
        *panel = (GlassPanel){.phase = GLASS_PANEL_OPENS, .large = large, .row = row};
    } else if (row != panel->row) {
        *panel = (GlassPanel){.phase = GLASS_PANEL_STEPS, .large = panel->large, .row = row, .before = panel->row};
    }
}

void GlassPanel_Fold(GlassPanel *panel) {
    if (GlassPanel_IsOpen(panel)) {
        panel->phase = GLASS_PANEL_FOLDS;
        panel->seconds = 0.0;
    }
}

bool GlassPanel_Step(GlassPanel *panel, double seconds) {
    if (!GlassPanel_Moves(panel)) {
        return false;
    }
    panel->seconds += seconds;
    if (panel->seconds >= phase_seconds(panel->phase) - ROUNDING) {
        panel->phase = panel->phase == GLASS_PANEL_FOLDS ? GLASS_PANEL_SHUT : GLASS_PANEL_STANDS;
        panel->seconds = 0.0;
    }
    return true;
}

bool GlassPanel_Moves(const GlassPanel *panel) {
    return panel->phase != GLASS_PANEL_SHUT && panel->phase != GLASS_PANEL_STANDS;
}

bool GlassPanel_IsOpen(const GlassPanel *panel) {
    return panel->phase != GLASS_PANEL_SHUT && panel->phase != GLASS_PANEL_FOLDS;
}

/** Finds how the glass, its row and the row that leaves stand now. */
static void find_lifts(const GlassPanel *panel, GlassPanelPage *page) {
    static constexpr MwuiLift REST = {.x = 1.0f, .y = 1.0f, .share = 1.0f};
    page->glass_lift = page->now_lift = page->before_lift = REST;
    if (panel->phase == GLASS_PANEL_STEPS) {
        const float way = Com_Smoothstep((float)(panel->seconds / phase_seconds(panel->phase)));
        page->now_lift.down = ROW_TRAVEL * (1.0f - way);
        page->now_lift.share = way;
        page->before_lift.down = -ROW_TRAVEL * way;
        page->before_lift.share = fmaxf(1.0f - ROW_FADE * way, 0.0f);
    } else if (GlassPanel_Moves(panel)) {
        const MenuPose pose = menu_anim_pose(panel->phase == GLASS_PANEL_FOLDS ? &MENU_ANIM_FOLD_OUT : &MENU_ANIM_CALM_IN, panel->seconds);
        page->glass_lift.x = pose.glass.x1 - pose.glass.x0;
        page->glass_lift.y = pose.glass.y1 - pose.glass.y0;
        page->now_lift.x = pose.rows.x;
        page->now_lift.y = pose.rows.y;
    }
}

/* ---- where its parts stand ---------------------------------------------------------------------------------------- */

/** What stands on a panel, in cells from its top left corner. */
typedef struct Layout {
    const GlassShape *shape;
    const char *line;
    float heading, heading_letters; /* the middle of its name and the size of its letters */
    float value_letters;
    float words;          /* the room a line of words has down */
    float bar, bar_high;  /* how far the bar stands in from the sides, and its height */
    float bar_middle;     /* the row its middle stands on */
    float arrow;          /* the middle of an arrow from the side of the panel */
    float arrow_high;     /* the height of its gold */
    float arrow_end;      /* the width of the end of the bar that takes a press on it */
    float sign;           /* the side of a picture in place of the value */
} Layout;

static constexpr Layout k_layouts[2] = {
    {.shape = &GLASS_SHAPE_SMALL, .line = GLASS_SHADE_LINE_SMALL, .heading = 5.1f, .heading_letters = 0.59f, .value_letters = 0.79f,
     .words = 15.0f, .bar = 3.4f, .bar_high = 13.0f, .bar_middle = 15.8f, .arrow = 8.5f, .arrow_high = 8.0f, .arrow_end = 10.2f,
     .sign = 9.7f},
    {.shape = &GLASS_SHAPE_LARGE, .line = GLASS_SHADE_LINE, .heading = 7.8f, .heading_letters = 0.96f, .value_letters = 1.27f,
     .words = 22.0f, .bar = 5.3f, .bar_high = 19.0f, .bar_middle = 24.5f, .arrow = 12.8f, .arrow_high = 11.9f, .arrow_end = 15.4f,
     .sign = 15.6f}};
/** The middle of the large panel on the menu grid, and the room the small one leaves under it in its bay. */
static constexpr float LARGE_X = 142.0f, LARGE_Y = 110.0f, SMALL_FOOT = 1.0f;
/** How much larger an arrow is under the pointer. */
static constexpr float LIT_GROWTH = 1.14f;

MwuiCells GlassPanel_Cells(const GlassPanel *panel, const BayView *bay) {
    const GlassShape *shape = k_layouts[panel->large].shape;
    const float x = panel->large ? LARGE_X : bay->cells.x + 0.5f * bay->cells.w;
    const float y = panel->large ? LARGE_Y - 0.5f * shape->high : bay->cells.y + bay->cells.h - SMALL_FOOT - shape->high;
    return (MwuiCells){x - 0.5f * shape->wide, y, shape->wide, shape->high};
}

MwuiCells GlassPanel_Sign(const GlassPanel *panel, const BayView *bay) {
    const Layout *layout = &k_layouts[panel->large];
    const MwuiCells at = GlassPanel_Cells(panel, bay);
    return (MwuiCells){at.x + 0.5f * (at.w - layout->sign), at.y + layout->bar_middle - 0.5f * layout->sign, layout->sign, layout->sign};
}

/** Builds a picture stretched over its box. */
static MwuiNode picture(const char *key, MwuiCells cells) {
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .cells = cells};
}

/** Builds a picture of an arrow, whose gold is so high, round a place. */
static MwuiNode arrow(const char *key, float x, float y, float high) {
    const float wide = high * (GLASS_ARROW_WIDE + 2.0f * GLASS_ARROW_ROOM), tall = high * (1.0f + 2.0f * GLASS_ARROW_ROOM);
    return picture(key, (MwuiCells){x - 0.5f * wide, y - 0.5f * tall, wide, tall});
}

/** Builds the glass in its line, the bar and the two arrows, with their lights for the player who has the pointer. */
static int build_glass(const Layout *layout, const GlassPanelPlace *place, MwuiCells at, bool open, MwuiNode out[GLASS_PANEL_GLASS_NODES]) {
    static const char *const gold[] = {GLASS_SHADE_ARROW_LEFT, GLASS_SHADE_ARROW_RIGHT};
    static const char *const lit[] = {GLASS_SHADE_ARROW_LIT_LEFT, GLASS_SHADE_ARROW_LIT_RIGHT};
    const float middle = at.y + layout->bar_middle;
    const MwuiCells bar = {at.x + layout->bar, middle - 0.5f * layout->bar_high, at.w - 2.0f * layout->bar, layout->bar_high};
    const bool lights = open && place->hand;
    int count = 0;
    out[count++] = (MwuiNode){.kind = MWUI_FILL, .glass = layout->shape->slope, .graphic_of = open ? place->row : 0, .cells = at};
    out[count++] = picture(layout->line, at);
    out[count++] = picture(GLASS_SHADE_BAR, bar);
    if (lights) {
        out[count] = picture(GLASS_SHADE_BAR_LIT, bar);
        out[count].id = place->row;
        out[count++].lights = MWUI_LIGHTS_MIDDLE;
    }
    for (int right = 0; right < 2; right++) {
        const float x = right ? at.x + at.w - layout->arrow : at.x + layout->arrow;
        if (open) {
            const float end = right ? bar.x + bar.w - layout->arrow_end : bar.x;
            out[count++] = (MwuiNode){.kind = MWUI_SPACER, .turns_back = right ? 0 : place->row, .turns_on = right ? place->row : 0,
                                      .cells = {end, bar.y, layout->arrow_end, bar.h}};
        }
        out[count++] = arrow(gold[right], x, middle, layout->arrow_high);
        if (lights) {
            out[count] = arrow(lit[right], x, middle, layout->arrow_high * LIT_GROWTH);
            out[count].id = place->row;
            out[count++].lights = right ? MWUI_LIGHTS_ON : MWUI_LIGHTS_BACK;
        }
    }
    return count;
}

/** Builds a row: the box of the panel, which it moves about, its name over its value or the picture. */
static int build_row(const Layout *layout, const GlassPanelRow *row, MwuiCells at, MwuiNode out[GLASS_PANEL_ROW_NODES]) {
    const float side = layout->bar + layout->arrow_end;
    int count = 0;
    out[count++] = (MwuiNode){.kind = MWUI_SPACER, .cells = at};
    out[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = row->heading, .bare = 1, .fits = 1, .letters = layout->heading_letters,
                              .align = MWUI_ALIGN_CENTRE,
                              .cells = {at.x + layout->bar, at.y + layout->heading - 0.5f * layout->words, at.w - 2.0f * layout->bar, layout->words}};
    if (row->value != nullptr) {
        out[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = row->value, .bare = 1, .thin = 1, .fits = 1, .bank = UI_FONT_STYLE_THIN_WHITE,
                                  .letters = layout->value_letters, .align = MWUI_ALIGN_CENTRE,
                                  .cells = {at.x + side, at.y + layout->bar_middle - 0.5f * layout->words, at.w - 2.0f * side, layout->words}};
        return count;
    }
    for (int i = 0; i < row->signs && i < GLASS_PANEL_SIGN_NODES; i++) {
        out[count++] = row->sign[i];
    }
    return count;
}

/** Adds what takes a press: the choice over the panel, or over the whole fighter whose bay it stands in, and a button over a fighter apart. */
static int build_controls(const GlassPanel *panel, const GlassPanelPlace *place, MwuiCells at, float shift, MwuiNode *out) {
    MwuiNode choice = {.kind = MWUI_CHOICE, .id = place->row, .bare = 1, .picks = 1, .quiet = 1, .say = MWUI_SAY_SHIFT, .step = &k_glass_panel_step,
                       .cells = at};
    if (!panel->large) {
        choice.cells = place->window->cells;
        choice.grow = (MwuiGrow){.x = place->window->grow.x - shift, .w = place->window->grow.w};
    }
    out[0] = choice;
    if (!panel->large) {
        return 1;
    }
    out[1] = (MwuiNode){.kind = MWUI_BUTTON, .id = place->take, .turns_back = place->row, .bare = 1, .press = MWUI_PRESS_KEEPS,
                        .step = &k_glass_panel_step, .hold = place->window->hold, .grow = place->window->grow, .cells = place->window->cells};
    return 2;
}

MwuiNode GlassPanel_Build(const GlassPanel *panel, const GlassPanelPlace *place, const GlassPanelRow *now, const GlassPanelRow *before,
                          GlassPanelPage *page) {
    if (panel->phase == GLASS_PANEL_SHUT) {
        return (MwuiNode){.kind = MWUI_PAGE};
    }
    const Layout *layout = &k_layouts[panel->large];
    const MwuiCells at = GlassPanel_Cells(panel, place->bay);
    const bool open = GlassPanel_IsOpen(panel);
    /* it stands in the middle of the page, or with the middle of its bay */
    const float shift = panel->large ? 0.0f : place->bay->grow.x + 0.5f * place->bay->grow.w;
    find_lifts(panel, page);
    int count = open ? build_controls(panel, place, at, shift, page->part) : 0;
    page->part[count++] = (MwuiNode){.kind = MWUI_PAGE, .lift = &page->glass_lift, .children = page->glass,
                                     .child_count = build_glass(layout, place, at, open, page->glass)};
    if (panel->phase == GLASS_PANEL_STEPS) {
        page->part[count++] = (MwuiNode){.kind = MWUI_PAGE, .lift = &page->before_lift, .children = page->before,
                                         .child_count = build_row(layout, before, at, page->before)};
    }
    page->part[count++] = (MwuiNode){.kind = MWUI_PAGE, .lift = &page->now_lift, .children = page->now,
                                     .child_count = build_row(layout, now, at, page->now)};
    return (MwuiNode){.kind = MWUI_PAGE, .hold = panel->large ? MWUI_HOLD_CENTRE : place->bay->hold, .grow = {.x = shift},
                      .holds = open && place->hand, .children = page->part, .child_count = count};
}
