/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Unified menu Container placement and procedural Rev 4 shader textures. See ui_layout.h. */
#include "ui_layout.h"
#include "ui_pointer.h"
#include "design.h"
#include "shade.h"
#include <math.h>
#include <string.h>

bool UI_PakWellStrip(const float rect[4])
{
    const float w = rect[2] - rect[0], h = rect[3] - rect[1];
    return rect[0] >= MENU_PAK_WELL_X0 - 2.0f && rect[2] <= MENU_PAK_WELL_X1 + 2.0f &&
           rect[1] >= MENU_PAK_WELL_Y0 - 3.0f && rect[3] <= MENU_PAK_WELL_Y1 + 3.0f &&
           ((w >= 48.0f && h <= 14.0f) || (w <= 20.0f && h >= 96.0f));
}

bool UI_GlassTiles(const MenuLayout *layout, float pitch, float uv[2])
{
    if (!layout || !layout->active || !uv || !(pitch > 0.0f) || !isfinite(pitch))
        return false;
    const float mid = (layout->glass[0] + layout->glass[2]) * 0.5f;
    uv[0] = 0.5f + (layout->glass_fill[0] - mid) / pitch;
    uv[1] = 0.5f + (layout->glass_fill[2] - mid) / pitch;
    return uv[1] > uv[0];
}

static void rect_to_px(NineRect norm, float target_w, float target_h, float out[4])
{
    out[0] = (float)(norm.x0 * target_w);
    out[1] = (float)(norm.y0 * target_h);
    out[2] = (float)(norm.x1 * target_w);
    out[3] = (float)(norm.y1 * target_h);
}

static bool rect_px_valid(const float r[4]) { return r[2] > r[0] && r[3] > r[1]; }

static bool rect_finite(const float r[4], int n)
{
    for (int i = 0; i < n; ++i)
        if (!isfinite(r[i])) return false;
    return true;
}

static uint8_t to_u8(double v)
{
    if (!(v > 0.0)) return 0;
    if (v >= 1.0) return 255;
    return (uint8_t)(v * 255.0 + 0.5);
}

/* The cartridge's settled console art as fractions of its menu surface (design.h). */
static void design_sources(int screen_kind, float left[4], float right[4], float rows[2])
{
    const float mw = (float)DESIGN_MENU_W, mh = (float)DESIGN_MENU_H;
    left[0] = (float)DESIGN_RAIL_X / mw;
    left[1] = (float)DESIGN_RAIL_Y / mh;
    left[2] = (float)(DESIGN_RAIL_X + DESIGN_RAIL_W) / mw;
    left[3] = (float)(DESIGN_RAIL_Y + DESIGN_RAIL_H) / mh;
    if (screen_kind == SCREEN_CONTAINER_THREE_COLUMN) {
        right[0] = (float)DESIGN_RIGHT_RAIL_X / mw;
        right[1] = left[1];
        right[2] = (float)(DESIGN_RIGHT_RAIL_X + DESIGN_RAIL_W) / mw;
        right[3] = left[3];
    } else {
        right[0] = (float)DESIGN_BEZEL_X / mw;
        right[1] = (float)DESIGN_BEZEL_Y / mh;
        right[2] = (float)(DESIGN_BEZEL_X + DESIGN_BEZEL_W) / mw;
        right[3] = (float)(DESIGN_BEZEL_Y + DESIGN_BEZEL_H) / mh;
    }
    rows[0] = (float)DESIGN_ROCK_Y / mh;
    rows[1] = (float)(DESIGN_ROCK_Y + DESIGN_ROCK_H) / mh;
}

/* The glass tucked under the rails and the header and footer bands across it. A portrait stack has no rails beside the
 * glass, so it keeps its glass and only gains the bands. */
static void solve_glass_fill(MenuLayout *l)
{
    memcpy(l->glass_fill, l->glass, sizeof l->glass_fill);
    if (!l->container.portrait) {
        const bool three = l->screen_kind == SCREEN_CONTAINER_THREE_COLUMN;
        if (rect_px_valid(l->left_rail))
            l->glass_fill[0] -= (l->left_rail[2] - l->left_rail[0]) * MENU_GLASS_TUCK;
        if (rect_px_valid(l->right_rail))
            l->glass_fill[2] += (l->right_rail[2] - l->right_rail[0]) * MENU_GLASS_TUCK * (three ? 1.0f : 2.0f);
        if (l->glass_fill[0] < l->console[0]) l->glass_fill[0] = l->console[0];
        if (l->glass_fill[2] > l->console[2]) l->glass_fill[2] = l->console[2];
    }
    const float gh = l->glass[3] - l->glass[1];
    if (!(gh > 0.0f) || l->screen_kind != SCREEN_CONTAINER_SPLIT_RAIL) return;
    const float solid = gh * MENU_BAND_SOLID, fade = gh * MENU_BAND_FADE;
    l->title_band[0] = l->footer_band[0] = l->glass_fill[0];
    l->title_band[2] = l->footer_band[2] = l->glass_fill[2];
    l->title_band[1] = l->glass[1];
    l->title_band[3] = l->glass[1] + solid + fade;
    l->footer_band[1] = l->glass[3] - solid - fade;
    l->footer_band[3] = l->glass[3];
}

bool UI_LayoutSolve(MenuLayout *out, int screen_container_kind, float target_w, float target_h)
{
    if (!out) return false;
    memset(out, 0, sizeof *out);
    if (screen_container_kind == SCREEN_CONTAINER_NONE || !(target_w > 0.0f) || !(target_h > 0.0f) ||
        !isfinite(target_w) || !isfinite(target_h))
        return false;
    if (screen_container_kind == SCREEN_CONTAINER_NINE_PAGE) {
        /* No rails and no glass of its own: the page takes the whole window, and every item is mapped by the nine rect. */
        out->container.valid = true;
        out->active = true;
        out->screen_kind = screen_container_kind;
        out->target_w = target_w;
        out->target_h = target_h;
        out->console[2] = out->glass[2] = out->glass_fill[2] = target_w;
        out->console[3] = out->glass[3] = out->glass_fill[3] = target_h;
        return true;
    }
    ContainerKind kind;
    switch (screen_container_kind) {
    case SCREEN_CONTAINER_SPLIT_RAIL: kind = CONTAINER_SPLIT_RAIL; break;
    case SCREEN_CONTAINER_THREE_COLUMN: kind = UI_CONTAINER_THREE_COLUMN; break;
    default: return false;
    }
    container_solve(&out->container, kind, (double)target_w, (double)target_h, 0.0);
    if (!out->container.valid) return false;
    out->active = true;
    out->screen_kind = screen_container_kind;
    out->target_w = target_w;
    out->target_h = target_h;
    rect_to_px(out->container.console, target_w, target_h, out->console);
    rect_to_px(out->container.glass, target_w, target_h, out->glass);
    rect_to_px(out->container.left_rail, target_w, target_h, out->left_rail);
    rect_to_px(out->container.right_rail, target_w, target_h, out->right_rail);
    rect_to_px(out->container.upper_bay, target_w, target_h, out->upper_bay);
    rect_to_px(out->container.lower_bay, target_w, target_h, out->lower_bay);
    rect_to_px(out->container.right_upper_bay, target_w, target_h, out->right_upper_bay);
    rect_to_px(out->container.right_lower_bay, target_w, target_h, out->right_lower_bay);
    rect_to_px(out->container.medallion_bar, target_w, target_h, out->medallion_bar);
    design_sources(screen_container_kind, out->src_left, out->src_right, out->src_glass_rows);
    solve_glass_fill(out);
    return true;
}

static void shift_rect(float r[4], float dx, float dy)
{
    if (!rect_px_valid(r)) return; /* a bay this layout does not have stays empty */
    r[0] += dx;
    r[2] += dx;
    r[1] += dy;
    r[3] += dy;
}

/* Moves one rail and its bays to where the cartridge has its art, by how far the art is from its settled place. The shift
 * already applied (slide) is taken back first, so a frame that sets the sources again never adds up. */
static void slide_rail(const float art[4], const float settled[4], float slide[2], float rail[4], float bay_a[4],
                       float bay_b[4])
{
    if (!rect_px_valid(rail) || !(art[2] > art[0]) || !(art[3] > art[1])) return;
    float dx = art[0] - settled[0], dy = art[1] - settled[1];
    if (fabsf(dx) <= MENU_SLIDE_DEADZONE) dx = 0.0f;
    if (fabsf(dy) <= MENU_SLIDE_DEADZONE) dy = 0.0f;
    const float x = dx * (rail[2] - rail[0]) / (art[2] - art[0]);
    const float y = dy * (rail[3] - rail[1]) / (art[3] - art[1]);
    const float mx = x - slide[0], my = y - slide[1];
    shift_rect(rail, mx, my);
    shift_rect(bay_a, mx, my);
    shift_rect(bay_b, mx, my);
    slide[0] = x;
    slide[1] = y;
}

void UI_LayoutSetSources(MenuLayout *layout, const float left[4], const float right[4],
                                  const float glass_rows[2])
{
    if (!layout || !layout->active) return;
    float l[4], r[4];
    memcpy(l, left && rect_finite(left, 4) && rect_px_valid(left) ? left : layout->src_left, sizeof l);
    memcpy(r, right && rect_finite(right, 4) && rect_px_valid(right) ? right : layout->src_right, sizeof r);
    /* The glass lies between the two: art that overlaps keeps the sources the layout holds. */
    if (l[2] < r[0]) {
        memcpy(layout->src_left, l, sizeof l);
        memcpy(layout->src_right, r, sizeof r);
        if (!layout->container.portrait) {
            float settled_left[4], settled_right[4], rows[2];
            design_sources(layout->screen_kind, settled_left, settled_right, rows);
            slide_rail(layout->src_left, settled_left, layout->slide_left, layout->left_rail, layout->upper_bay,
                       layout->lower_bay);
            slide_rail(layout->src_right, settled_right, layout->slide_right, layout->right_rail,
                       layout->right_upper_bay, layout->right_lower_bay);
        }
    }
    if (glass_rows && rect_finite(glass_rows, 2) && glass_rows[1] > glass_rows[0]) {
        layout->src_glass_rows[0] = glass_rows[0];
        layout->src_glass_rows[1] = glass_rows[1];
    }
}

bool UI_LayoutUncutRect(float rect[4], float s, float t, float step_s, float step_t, float tex_w, float tex_h)
{
    if (!rect || !(step_s > 0.0f) || !(step_t > 0.0f) || !(tex_w > 0.0f) || !(tex_h > 0.0f) ||
        !isfinite(s) || !isfinite(t))
        return false;
    const float x0 = rect[0] - s / step_s, y0 = rect[1] - t / step_t;
    rect[0] = x0;
    rect[1] = y0;
    rect[2] = x0 + tex_w / step_s;
    rect[3] = y0 + tex_h / step_t;
    return true;
}

/* Aspect-preserving centered cover of dst[4] by a source rectangle of aspect src_aspect, cutting uv[4] around center. */
static void cover_rect(const float dst[4], float src_aspect, float rect[4], float uv[4])
{
    const float dw = dst[2] - dst[0], dh = dst[3] - dst[1];
    if (uv && dw > 0.0f && dh > 0.0f && src_aspect > 0.0f) {
        const float dst_aspect = dw / dh;
        const float keep_u = dst_aspect < src_aspect ? dst_aspect / src_aspect : 1.0f;
        const float keep_v = dst_aspect > src_aspect ? src_aspect / dst_aspect : 1.0f;
        const float cu = (uv[0] + uv[2]) * 0.5f, cv = (uv[1] + uv[3]) * 0.5f;
        const float hu = (uv[2] - uv[0]) * 0.5f * keep_u;
        const float hv = (uv[3] - uv[1]) * 0.5f * keep_v;
        uv[0] = cu - hu;
        uv[2] = cu + hu;
        uv[1] = cv - hv;
        uv[3] = cv + hv;
    }
    rect[0] = dst[0];
    rect[1] = dst[1];
    rect[2] = dst[2];
    rect[3] = dst[3];
}

/* Puts the placed rectangle px[4] into rect[4] cut to box[4], cutting uv[4] with it. False when nothing is left. */
static bool clip_placed(const float box[4], const float px[4], float rect[4], float uv[4])
{
    const float cx0 = px[0] > box[0] ? px[0] : box[0];
    const float cy0 = px[1] > box[1] ? px[1] : box[1];
    const float cx1 = px[2] < box[2] ? px[2] : box[2];
    const float cy1 = px[3] < box[3] ? px[3] : box[3];
    if (!(px[2] > px[0]) || !(px[3] > px[1]) || !(cx1 > cx0) || !(cy1 > cy0)) return false;
    if (uv) {
        const float u0 = uv[0], v0 = uv[1], du = uv[2] - uv[0], dv = uv[3] - uv[1];
        uv[0] = u0 + du * (cx0 - px[0]) / (px[2] - px[0]);
        uv[2] = u0 + du * (cx1 - px[0]) / (px[2] - px[0]);
        uv[1] = v0 + dv * (cy0 - px[1]) / (px[3] - px[1]);
        uv[3] = v0 + dv * (cy1 - px[1]) / (px[3] - px[1]);
    }
    rect[0] = cx0;
    rect[1] = cy0;
    rect[2] = cx1;
    rect[3] = cy1;
    return true;
}

/* Maps rect[4] from source box src[4] into destination box dst[4] using uniform aspect-preserving fit, anchored by
 * anchor_y (0.5 centres it, 1 sits it on the bottom edge), and clips it to dst. */
static bool map_fit(const float src[4], const float dst[4], float anchor_y, float rect[4], float uv[4])
{
    const float sw = src[2] - src[0], sh = src[3] - src[1];
    const float dw = dst[2] - dst[0], dh = dst[3] - dst[1];
    if (!(sw > 0.0f) || !(sh > 0.0f) || !(dw > 0.0f) || !(dh > 0.0f)) return false;
    const float s = dw / sw < dh / sh ? dw / sw : dh / sh;
    const float ox = dst[0] + (dw - sw * s) * 0.5f;
    const float oy = dst[1] + (dh - sh * s) * anchor_y;
    const float px[4] = {ox + (rect[0] - src[0]) * s, oy + (rect[1] - src[1]) * s, ox + (rect[2] - src[0]) * s,
                         oy + (rect[3] - src[1]) * s};
    return clip_placed(dst, px, rect, uv);
}

/* Portrait: the cartridge's rail column boundaries in reference space, from design.h. */
static void cartridge_zones(int screen_kind, float ref_w, float *left_end, float *right_start)
{
    const float rail_frac = (float)DESIGN_RAIL_W / (float)DESIGN_MENU_W;
    const float bezel_frac = (float)DESIGN_BEZEL_W / (float)DESIGN_MENU_W;
    *left_end = ref_w * rail_frac;
    *right_start = ref_w * (1.0f - (screen_kind == SCREEN_CONTAINER_THREE_COLUMN ? rail_frac : bezel_frac));
}

/* Portrait: the ROM bay cutout sub-box in reference space, so the two top bays share the safe width. */
static void portrait_bay_src(bool is_right, bool is_lower, float left_end, float right_start, float ref_w, float ref_h,
                             float src[4])
{
    if (!is_right) {
        src[0] = left_end * DESIGN_LEFT_BAY_X0;
        src[2] = left_end * DESIGN_LEFT_BAY_X1;
    } else {
        const float rw = ref_w - right_start;
        src[0] = right_start + rw * DESIGN_RIGHT_BAY_X0;
        src[2] = right_start + rw * DESIGN_RIGHT_BAY_X1;
    }
    src[1] = ref_h * (is_lower ? DESIGN_LOWER_BAY_Y0 : DESIGN_UPPER_BAY_Y0);
    src[3] = ref_h * (is_lower ? DESIGN_LOWER_BAY_Y1 : DESIGN_UPPER_BAY_Y1);
}

/* The landscape map of page fractions to target pixels. Each piece is target = origin + (fraction - source) * scale. */
typedef struct {
    float left_sx, left_sy, right_sx, right_sy, glass_sx, glass_sy;
    bool right; /* the layout has a right rail or bezel */
} PageMap;

static bool page_map(const MenuLayout *l, PageMap *m)
{
    const float *L = l->src_left, *R = l->src_right, *G = l->src_glass_rows;
    if (!rect_px_valid(l->left_rail) || !rect_px_valid(l->glass) || !(L[2] > L[0]) || !(L[3] > L[1]) ||
        !(R[0] > L[2]) || !(G[1] > G[0]))
        return false;
    m->left_sx = (l->left_rail[2] - l->left_rail[0]) / (L[2] - L[0]);
    m->left_sy = (l->left_rail[3] - l->left_rail[1]) / (L[3] - L[1]);
    m->right = rect_px_valid(l->right_rail) && R[2] > R[0] && R[3] > R[1];
    m->right_sx = m->right ? (l->right_rail[2] - l->right_rail[0]) / (R[2] - R[0]) : 0.0f;
    m->right_sy = m->right ? (l->right_rail[3] - l->right_rail[1]) / (R[3] - R[1]) : 0.0f;
    m->glass_sx = (l->glass[2] - l->glass[0]) / (R[0] - L[2]);
    m->glass_sy = (l->glass[3] - l->glass[1]) / (G[1] - G[0]);
    return true;
}

static float left_x(const MenuLayout *l, const PageMap *m, float f) { return l->left_rail[0] + (f - l->src_left[0]) * m->left_sx; }
static float left_y(const MenuLayout *l, const PageMap *m, float f) { return l->left_rail[1] + (f - l->src_left[1]) * m->left_sy; }
static float right_x(const MenuLayout *l, const PageMap *m, float f) { return l->right_rail[0] + (f - l->src_right[0]) * m->right_sx; }
static float right_y(const MenuLayout *l, const PageMap *m, float f) { return l->right_rail[1] + (f - l->src_right[1]) * m->right_sy; }
static float glass_y(const MenuLayout *l, const PageMap *m, float f) { return l->glass[1] + (f - l->src_glass_rows[0]) * m->glass_sy; }

/* The x of a page fraction across the whole console: the left art's map up to its right edge, the right art's map from
 * its left edge and the glass stretched between. The container puts the glass edge on each rail edge, so the pieces meet
 * with no break and a strip that straddles a rail edge stays flush against it. */
static float console_x(const MenuLayout *l, const PageMap *m, float f)
{
    if (f <= l->src_left[2]) return left_x(l, m, f);
    if (m->right && f >= l->src_right[0]) return right_x(l, m, f);
    return l->glass[0] + (f - l->src_left[2]) * m->glass_sx;
}

/* The glass foreground map: the rail's scale about the centre of the cartridge's glass, put on the centre of the window's
 * glass. */
static float glass_fore_x(const MenuLayout *l, const PageMap *m, float f)
{
    const float src_c = (l->src_left[2] + l->src_right[0]) * 0.5f, dst_c = (l->glass[0] + l->glass[2]) * 0.5f;
    return dst_c + (f - src_c) * m->left_sx;
}

static float glass_fore_y(const MenuLayout *l, const PageMap *m, float f)
{
    const float src_c = (l->src_glass_rows[0] + l->src_glass_rows[1]) * 0.5f, dst_c = (l->glass[1] + l->glass[3]) * 0.5f;
    return dst_c + (f - src_c) * m->left_sy;
}

static bool place_landscape(const MenuLayout *l, int role, float ref_w, float ref_h, float rect[4], float uv[4])
{
    PageMap m;
    if (!page_map(l, &m)) return false;
    const float f[4] = {rect[0] / ref_w, rect[1] / ref_h, rect[2] / ref_w, rect[3] / ref_h};
    const float mid_x = (f[0] + f[2]) * 0.5f;
    const float *L = l->src_left, *R = l->src_right;
    float px[4];
    const float *box;
    const float margin = (R[0] - L[2]) * MENU_GLASS_SNAP;
    const bool spans = f[0] <= L[2] + margin && f[2] >= R[0] - margin;
    if (spans && (role == MENU_ROLE_GLASS_PANEL || (mid_x >= L[2] && (!m.right || mid_x <= R[0])))) {
        /* Full rows tuck under both rails. Narrow curved strips keep the original rail intersection. */
        px[0] = l->glass_fill[0];
        px[2] = l->glass_fill[2];
        px[1] = glass_y(l, &m, f[1]);
        px[3] = glass_y(l, &m, f[3]);
        box = l->glass_fill;
    } else if (role == MENU_ROLE_GLASS_PANEL) {
        /* A glass strip keeps its place against the rail edge it straddles and runs the height of the glass. */
        px[0] = console_x(l, &m, f[0]);
        px[2] = console_x(l, &m, f[2]);
        px[1] = glass_y(l, &m, f[1]);
        px[3] = glass_y(l, &m, f[3]);
        box = l->console;
    } else if (mid_x < L[2]) {
        px[0] = left_x(l, &m, f[0]);
        px[2] = left_x(l, &m, f[2]);
        px[1] = left_y(l, &m, f[1]);
        px[3] = left_y(l, &m, f[3]);
        box = l->left_rail;
    } else if (m.right && mid_x > R[0]) {
        px[0] = right_x(l, &m, f[0]);
        px[2] = right_x(l, &m, f[2]);
        px[1] = right_y(l, &m, f[1]);
        px[3] = right_y(l, &m, f[3]);
        box = l->right_rail;
    } else {
        /* Glass foreground (text, medals, the circuit tree): one unstretched map at the rail's scale about the glass
         * centre, so a line of glyphs keeps its spacing and the content sits centred in a glass of any width. */
        px[0] = glass_fore_x(l, &m, f[0]);
        px[2] = glass_fore_x(l, &m, f[2]);
        px[1] = glass_fore_y(l, &m, f[1]);
        px[3] = glass_fore_y(l, &m, f[3]);
        box = l->glass;
    }
    return clip_placed(box, px, rect, uv);
}

static bool place_portrait(const MenuLayout *layout, int role, float ref_w, float ref_h, float rect[4], float uv[4])
{
    float left_end = 0.0f, right_start = ref_w;
    cartridge_zones(layout->screen_kind, ref_w, &left_end, &right_start);
    const float mid_y = (rect[1] + rect[3]) * 0.5f;
    const float src_glass[4] = {left_end, 0.0f, right_start, ref_h};
    if (role == MENU_ROLE_GLASS_PANEL) return false;
    const bool is_lower = mid_y >= ref_h * 0.5f;
    float src_bay[4];
    if (rect[2] <= left_end) {
        /* The left rail's bay cutouts share the safe width above the medallion bar. */
        portrait_bay_src(false, is_lower, left_end, right_start, ref_w, ref_h, src_bay);
        return map_fit(src_bay, is_lower ? layout->lower_bay : layout->upper_bay, 1.0f, rect, uv);
    }
    if (rect[0] >= right_start) {
        if (layout->screen_kind != SCREEN_CONTAINER_THREE_COLUMN) return false;
        portrait_bay_src(true, is_lower, left_end, right_start, ref_w, ref_h, src_bay);
        return map_fit(src_bay, is_lower ? layout->lower_bay : layout->upper_bay, 1.0f, rect, uv);
    }
    return map_fit(src_glass, layout->glass, 0.5f, rect, uv);
}

/* The nine rect page, a true nine slice on both axes. The page's wood (columns 0 to the page width, rows
 * MENU_NINE_WOOD_Y0 to Y1) is the source. One corner scale s is the largest that keeps the whole wood inside the
 * window. The two side columns (MENU_NINE_SIDE of the width each) and the top and bottom bands keep s, so corners
 * and bevels keep their proportion, and the middle column and the middle rows take every extra pixel, so the wood
 * reaches all four window edges at any aspect: no stone bars, no letterbox. A piece that is art (reaches
 * MENU_NINE_ART of the page across or down) has both edges mapped, so it stretches with its cells. Any smaller piece
 * (a glyph, an icon, a cursor) has its centre mapped and keeps its size, so no text is ever stretched. */
typedef struct {
    float s;
    float x_lo, x_hi, x_a, x_b, tw;
    float y_lo, y_hi, y_a, y_b, th;
} NineMap;

static NineMap nine_map(const MenuLayout *l, float ref_w, float ref_h)
{
    NineMap m;
    m.tw = l->target_w;
    m.th = l->target_h;
    m.x_lo = 0.0f;
    m.x_hi = ref_w;
    m.x_a = m.x_b = ref_w * MENU_NINE_SIDE;
    m.y_lo = ref_h * MENU_NINE_WOOD_Y0;
    m.y_hi = ref_h * MENU_NINE_WOOD_Y1;
    m.y_a = (m.y_hi - m.y_lo) * MENU_NINE_BAND_TOP;
    m.y_b = (m.y_hi - m.y_lo) * MENU_NINE_BAND_BOTTOM;
    const float sx = m.tw / (m.x_hi - m.x_lo), sy = m.th / (m.y_hi - m.y_lo);
    m.s = sx < sy ? sx : sy;
    return m;
}

/* One axis: v in the source span [lo, hi] with fixed end bands a and b, into a target span of length t. Past the span the
 * map goes on at the corner scale, so the part cut off stays outside the window. */
static float nine_axis(float v, float lo, float hi, float a, float b, float s, float t)
{
    if (v <= lo + a) return (v - lo) * s;
    if (v >= hi - b) return t - (hi - v) * s;
    return a * s + (v - lo - a) * (t - (a + b) * s) / (hi - lo - a - b);
}

static float nine_px_x(const NineMap *m, float x) { return nine_axis(x, m->x_lo, m->x_hi, m->x_a, m->x_b, m->s, m->tw); }
static float nine_px_y(const NineMap *m, float y) { return nine_axis(y, m->y_lo, m->y_hi, m->y_a, m->y_b, m->s, m->th); }

static bool place_nine(const MenuLayout *l, float ref_w, float ref_h, float rect[4], float uv[4])
{
    const NineMap m = nine_map(l, ref_w, ref_h);
    const float rw = rect[2] - rect[0], rh = rect[3] - rect[1];
    float px[4];
    if (rw >= ref_w * MENU_NINE_ART || rh >= ref_h * MENU_NINE_ART) {
        /* The Pak rail texture has a one texel shadow at the outside ends. Clip it in source
         * space and extend the metal itself to the window, without shifting the inner corners. */
        if (uv && rw >= ref_w * MENU_NINE_ART) {
            const float step = (uv[2] - uv[0]) / rw * ref_w / 320.0f;
            if (rect[0] <= ref_w / 320.0f) {
                uv[0] += step;
                rect[0] = 0.0f;
            }
            if (rect[2] >= ref_w * 319.0f / 320.0f) {
                uv[2] -= step;
                rect[2] = ref_w;
            }
        }
        px[0] = nine_px_x(&m, rect[0]);
        px[2] = nine_px_x(&m, rect[2]);
        px[1] = nine_px_y(&m, rect[1]);
        px[3] = nine_px_y(&m, rect[3]);
    } else {
        const float cx = nine_px_x(&m, (rect[0] + rect[2]) * 0.5f);
        /* Content keeps room above it: the centres are squeezed into the window below the top pad. */
        const float pad = MENU_NINE_TOP_PAD * m.th;
        const float cy = pad + nine_px_y(&m, (rect[1] + rect[3]) * 0.5f) * (m.th - pad) / m.th;
        px[0] = cx - rw * m.s * 0.5f;
        px[2] = cx + rw * m.s * 0.5f;
        px[1] = cy - rh * m.s * 0.5f;
        px[3] = cy + rh * m.s * 0.5f;
    }
    const float window[4] = {0.0f, 0.0f, m.tw, m.th};
    return clip_placed(window, px, rect, uv);
}

bool UI_LayoutPakWell(const MenuLayout *layout, float rect[4])
{
    if (!layout || !layout->active || layout->screen_kind != SCREEN_CONTAINER_NINE_PAGE || !rect)
        return false;
    rect[0] = MENU_PAK_WELL_X0;
    rect[1] = MENU_PAK_WELL_Y0;
    rect[2] = MENU_PAK_WELL_X1;
    rect[3] = MENU_PAK_WELL_Y1;
    return place_nine(layout, 320.0f, 240.0f, rect, NULL);
}

bool UI_LayoutNinePlace(const MenuLayout *layout, float ref_w, float ref_h, float rect[4])
{
    if (!layout || !layout->active || layout->screen_kind != SCREEN_CONTAINER_NINE_PAGE || !(ref_w > 0.0f) ||
        !(ref_h > 0.0f) || !rect || !(rect[2] > rect[0]) || !(rect[3] > rect[1]))
        return false;
    return place_nine(layout, ref_w, ref_h, rect, NULL);
}

int UI_LayoutPakPlace(float window_w, float window_h, float ref_w, float ref_h, float rect[4])
{
    MenuLayout page;
    return UI_LayoutSolve(&page, SCREEN_CONTAINER_NINE_PAGE, window_w, window_h) &&
           UI_LayoutNinePlace(&page, ref_w, ref_h, rect);
}

bool UI_LayoutPlace2d(const MenuLayout *layout, int role, bool is_backdrop, float ref_w, float ref_h,
                               float rect[4], float uv[4])
{
    if (!layout || !layout->active || !(ref_w > 0.0f) || !(ref_h > 0.0f) || !rect) return false;
    const float rw = rect[2] - rect[0], rh = rect[3] - rect[1];
    if (!(rw > 0.0f) || !(rh > 0.0f)) return false;

    /* The healed rock backdrop fills the glass (tucked under the rails) with aspect-preserving cover UVs. */
    if (role == MENU_ROLE_ROCK || is_backdrop) {
        if (!rect_px_valid(layout->glass_fill)) return false;
        cover_rect(layout->glass_fill, rw / rh, rect, uv);
        return true;
    }
    if (layout->screen_kind == SCREEN_CONTAINER_NINE_PAGE && role != MENU_ROLE_RAIL_LEFT &&
        role != MENU_ROLE_RAIL_RIGHT)
        return place_nine(layout, ref_w, ref_h, rect, uv);
    /* The rail art is the rail rect on landscape and hides on portrait. */
    if (role == MENU_ROLE_RAIL_LEFT || role == MENU_ROLE_RAIL_RIGHT) {
        const float *rail = role == MENU_ROLE_RAIL_LEFT ? layout->left_rail : layout->right_rail;
        if (layout->container.portrait || !rect_px_valid(rail)) return false;
        memcpy(rect, rail, 4 * sizeof *rect);
        return true;
    }
    return layout->container.portrait ? place_portrait(layout, role, ref_w, ref_h, rect, uv)
                                      : place_landscape(layout, role, ref_w, ref_h, rect, uv);
}

bool UI_LayoutPreviewFrameBox(const MenuLayout *layout, float ref_w, float ref_h, const float clip[4],
                                        float frame_box[4])
{
    if (!layout || !layout->active || !(ref_w > 0.0f) || !(ref_h > 0.0f) || !clip || !frame_box) return false;
    const float cw = clip[2], ch = clip[3];
    if (!(cw > 0.0f) || !(ch > 0.0f)) return false;

    if (!layout->container.portrait) {
        /* The draw's whole page takes the map of the art its clip sits over, so the preview keeps its place in its bay
         * exactly as the 2D items drawn over that art do. */
        PageMap m;
        if (!page_map(layout, &m)) return false;
        const float fx = (clip[0] + cw * 0.5f) / ref_w;
        float sx = m.left_sx, sy = m.left_sy, x0, y0;
        if (fx < layout->src_left[2]) {
            x0 = left_x(layout, &m, 0.0f);
            y0 = left_y(layout, &m, 0.0f);
        } else if (m.right && fx > layout->src_right[0]) {
            sx = m.right_sx;
            sy = m.right_sy;
            x0 = right_x(layout, &m, 0.0f);
            y0 = right_y(layout, &m, 0.0f);
        } else {
            x0 = glass_fore_x(layout, &m, 0.0f);
            y0 = glass_fore_y(layout, &m, 0.0f);
        }
        frame_box[0] = x0;
        frame_box[1] = y0;
        frame_box[2] = sx;
        frame_box[3] = sy;
        return frame_box[2] > 0.0f && frame_box[3] > 0.0f;
    }

    /* Portrait: the ROM bay cutout fits its top bay with the same source box and bottom anchor as place_2d. */
    float left_end = 0.0f, right_start = ref_w;
    cartridge_zones(layout->screen_kind, ref_w, &left_end, &right_start);
    const float cx = clip[0] + cw * 0.5f, cy = clip[1] + ch * 0.5f;
    const bool is_right = layout->screen_kind == SCREEN_CONTAINER_THREE_COLUMN && cx > ref_w * 0.5f;
    const bool is_lower = cy >= ref_h * 0.5f;
    const float *dst_bay = is_lower ? layout->lower_bay : layout->upper_bay;
    if (!rect_px_valid(dst_bay)) return false;
    float src_bay[4];
    portrait_bay_src(is_right, is_lower, left_end, right_start, ref_w, ref_h, src_bay);
    const float sw = src_bay[2] - src_bay[0], sh = src_bay[3] - src_bay[1];
    const float dw = dst_bay[2] - dst_bay[0], dh = dst_bay[3] - dst_bay[1];
    if (!(sw > 0.0f) || !(sh > 0.0f) || !(dw > 0.0f) || !(dh > 0.0f)) return false;
    const float s = dw / sw < dh / sh ? dw / sw : dh / sh;
    const float ox = dst_bay[0] + (dw - sw * s) * 0.5f;
    const float oy = dst_bay[3] - sh * s;
    frame_box[0] = ox - src_bay[0] * s;
    frame_box[1] = oy - src_bay[1] * s;
    frame_box[2] = ref_w * s;
    frame_box[3] = ref_h * s;
    return frame_box[2] > 0.0f && frame_box[3] > 0.0f;
}

void UI_LayoutBackdropRgba(uint8_t *rgba, int w, int h)
{
    if (!rgba || w <= 0 || h <= 0) return;
    for (int y = 0; y < h; ++y) {
        const double yy = ((double)y + 0.5) / (double)h * 2.0 - 1.0;
        for (int x = 0; x < w; ++x) {
            const double xx = ((double)x + 0.5) / (double)w * 2.0 - 1.0;
            double rgb[3];
            shade_backdrop(xx, yy, rgb);
            uint8_t *p = rgba + ((size_t)y * (size_t)w + (size_t)x) * 4u;
            p[0] = to_u8(rgb[0]);
            p[1] = to_u8(rgb[1]);
            p[2] = to_u8(rgb[2]);
            p[3] = 255;
        }
    }
}

void UI_LayoutBandRgba(uint8_t *rgba, int h, bool from_bottom)
{
    if (!rgba || h <= 0) return;
    const double solid = (double)MENU_BAND_SOLID / ((double)MENU_BAND_SOLID + (double)MENU_BAND_FADE);
    for (int y = 0; y < h; ++y) {
        double v = ((double)y + 0.5) / (double)h;
        if (from_bottom) v = 1.0 - v;
        double a = MENU_BAND_ALPHA;
        if (v > solid) {
            const double t = (v - solid) / (1.0 - solid);
            a *= 1.0 - t * t * (3.0 - 2.0 * t); /* smoothstep out */
        }
        uint8_t *p = rgba + (size_t)y * 4u;
        p[0] = p[1] = p[2] = 0;
        p[3] = to_u8(a);
    }
}

void UI_LayoutScanMulRgba(uint8_t *rgba, int h, double glass_h)
{
    if (!rgba || h <= 0) return;
    const double bands = shade_scan_bands(glass_h > 1.0 ? glass_h : 1.0);
    const double two_pi = 6.283185307179586;
    for (int y = 0; y < h; ++y) {
        const double v = ((double)y + 0.5) / (double)h;
        const double wave = 0.5 + 0.5 * sin(v * bands * two_pi);
        const double scan = 0.55 + 0.45 * wave;
        const uint8_t c = to_u8(scan);
        uint8_t *p = rgba + (size_t)y * 4u;
        p[0] = c;
        p[1] = c;
        p[2] = c;
        p[3] = 255;
    }
}

void UI_LayoutAmberAddRgba(uint8_t *rgba, int w, int h, double glass_h)
{
    if (!rgba || w <= 0 || h <= 0) return;
    const double zero[3] = {0.0, 0.0, 0.0};
    for (int y = 0; y < h; ++y) {
        const double v = ((double)y + 0.5) / (double)h;
        const double yy = v * 2.0 - 1.0;
        for (int x = 0; x < w; ++x) {
            const double xx = ((double)x + 0.5) / (double)w * 2.0 - 1.0;
            const double vig = shade_vignette(xx, yy);
            double add[3];
            shade_amber_glass(v, glass_h > 1.0 ? glass_h : 1.0, vig, zero, add);
            uint8_t *p = rgba + ((size_t)y * (size_t)w + (size_t)x) * 4u;
            p[0] = to_u8(add[0]);
            p[1] = to_u8(add[1]);
            p[2] = to_u8(add[2]);
            p[3] = 255;
        }
    }
}

void UI_LayoutMedallionRgba(uint8_t *rgba, int size)
{
    if (!rgba || size <= 0) return;
    for (int y = 0; y < size; ++y) {
        const double dy = ((double)y + 0.5) / (double)size * 2.0 - 1.0;
        for (int x = 0; x < size; ++x) {
            const double dx = ((double)x + 0.5) / (double)size * 2.0 - 1.0;
            const double r2 = dx * dx + dy * dy;
            const double glow = r2 < 1.0 ? exp(-r2 * 4.0) * (1.0 - r2) : 0.0;
            uint8_t *p = rgba + ((size_t)y * (size_t)size + (size_t)x) * 4u;
            p[0] = to_u8(glow * 0.92);
            p[1] = to_u8(glow * 0.58);
            p[2] = to_u8(glow * 0.14);
            p[3] = 255;
        }
    }
}
