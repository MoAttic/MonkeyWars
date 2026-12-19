/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Container layout of the menu consoles. See n64c_container.h. The numbers below are measured on the ROM's own
 * extracted rails (extracted-ui-002 and 003, 100 by 217) and bezels, and are fractions, never window pixels. */
#include "n64c_container.h"
#include <math.h>

#define RAIL_ASPECT (100.0 / 217.0) /* width over height of a rail */
#define BEZEL_ASPECT (26.0 / 209.0)
#define BAR_ASPECT (111.0 / 34.0)

/* Bay cutouts as fractions of a rail. 002 is the left rail, 003 the right one. */
static const N64cRect k_left_upper = {0.180, 0.060, 0.830, 0.419};
static const N64cRect k_left_lower = {0.180, 0.581, 0.830, 0.935};
static const N64cRect k_right_upper = {0.160, 0.060, 0.810, 0.419};
static const N64cRect k_right_lower = {0.160, 0.581, 0.810, 0.935};
static const double k_left_medallion_x = 0.22;
static const double k_right_medallion_x = 0.78;
static const double k_medallion_y = 109.0 / 217.0;
static const double k_medallion_r = 0.10; /* of the rail width */

static double min_d(double a, double b) { return a < b ? a : b; }
static double max_d(double a, double b) { return a > b ? a : b; }

static N64cRect inside(N64cRect rail, N64cRect frac)
{
    const double w = rail.x1 - rail.x0;
    const double h = rail.y1 - rail.y0;
    return (N64cRect){rail.x0 + frac.x0 * w, rail.y0 + frac.y0 * h, rail.x0 + frac.x1 * w, rail.y0 + frac.y1 * h};
}

/* Pixels to the window's own 0.0 to 1.0. */
static N64cRect norm(N64cRect r, double w, double h)
{
    return (N64cRect){r.x0 / w, r.y0 / h, r.x1 / w, r.y1 / h};
}

static void solve_landscape(N64cContainerLayout *l, N64cContainerKind kind, double w, double h, N64cRect safe)
{
    const double safe_w = safe.x1 - safe.x0;
    const double safe_h = safe.y1 - safe.y0;
    const double console_h = safe_h;
    const double console_w = min_d(safe_w, console_h * N64C_CONTAINER_MAX_ASPECT);
    const double cx0 = (w - console_w) / 2.0;
    const N64cRect console = {cx0, safe.y0, cx0 + console_w, safe.y0 + console_h};
    N64cRect glass = console;
    N64cRect left_rail = {0, 0, 0, 0}, right_rail = {0, 0, 0, 0}, ub = {0, 0, 0, 0}, lb = ub, rub = ub, rlb = ub;
    N64cContainerMedallion med = {0, 0, 0}, rmed = {0, 0, 0};
    if (kind == N64C_CONTAINER_FLOATING_PANEL) {
        const double pw = console_w * 0.66;
        const double ph = console_h * 0.86;
        const double px = console.x0 + (console_w - pw) / 2.0;
        const double py = console.y0 + (console_h - ph) / 2.0;
        glass = (N64cRect){px, py, px + pw, py + ph};
    } else {
        const bool three = kind == N64C_CONTAINER_THREE_COLUMN;
        const double rail_w = min_d(console_h * RAIL_ASPECT, console_w * (three ? 0.29 : 0.34));
        const double rail_h = rail_w / RAIL_ASPECT;
        const double ry0 = console.y0 + (console_h - rail_h) / 2.0;
        left_rail = (N64cRect){console.x0, ry0, console.x0 + rail_w, ry0 + rail_h};
        ub = inside(left_rail, k_left_upper);
        lb = inside(left_rail, k_left_lower);
        med = (N64cContainerMedallion){left_rail.x0 + k_left_medallion_x * rail_w, left_rail.y0 + k_medallion_y * rail_h,
                                       k_medallion_r * rail_w};
        double glass_right = console.x1;
        if (three) {
            right_rail = (N64cRect){console.x1 - rail_w, ry0, console.x1, ry0 + rail_h};
            rub = inside(right_rail, k_right_upper);
            rlb = inside(right_rail, k_right_lower);
            glass_right = right_rail.x0;
            rmed = (N64cContainerMedallion){right_rail.x0 + k_right_medallion_x * rail_w,
                                            right_rail.y0 + k_medallion_y * rail_h, k_medallion_r * rail_w};
        } else {
            const double bezel_w = rail_h * BEZEL_ASPECT;
            right_rail = (N64cRect){console.x1 - bezel_w, ry0, console.x1, ry0 + rail_h};
            glass_right = right_rail.x0;
        }
        glass = (N64cRect){left_rail.x1, ry0, glass_right, ry0 + rail_h};
    }
    l->console = norm(console, w, h);
    l->glass = norm(glass, w, h);
    l->left_rail = norm(left_rail, w, h);
    l->right_rail = norm(right_rail, w, h);
    l->upper_bay = norm(ub, w, h);
    l->lower_bay = norm(lb, w, h);
    l->right_upper_bay = norm(rub, w, h);
    l->right_lower_bay = norm(rlb, w, h);
    l->medallion_bar = (N64cRect){0, 0, 0, 0};
    l->medallion = (N64cContainerMedallion){med.cx / w, med.cy / h, med.r / w};
    l->right_medallion = (N64cContainerMedallion){rmed.cx / w, rmed.cy / h, rmed.r / w};
}

static void solve_portrait(N64cContainerLayout *l, N64cContainerKind kind, double w, double h, N64cRect safe)
{
    const double safe_w = safe.x1 - safe.x0;
    const double safe_h = safe.y1 - safe.y0;
    N64cRect glass = safe;
    N64cRect ub = {0, 0, 0, 0}, lb = ub, bar = ub;
    if (kind == N64C_CONTAINER_FLOATING_PANEL) {
        const double ph = min_d(safe_h * 0.54, safe_w * 1.48);
        const double py = safe.y0 + (safe_h - ph) / 2.0;
        glass = (N64cRect){safe.x0, py, safe.x1, py + ph};
    } else {
        const double strip_h = 0.28 * safe_h;
        const double mid = safe.x0 + safe_w / 2.0;
        ub = (N64cRect){safe.x0, safe.y0, mid, safe.y0 + strip_h};
        lb = (N64cRect){mid, safe.y0, safe.x1, safe.y0 + strip_h};
        const double bar_h = min_d(safe_w / BAR_ASPECT, 0.12 * safe_h);
        const double bar_w = bar_h * BAR_ASPECT;
        const double bx = safe.x0 + (safe_w - bar_w) / 2.0;
        bar = (N64cRect){bx, ub.y1, bx + bar_w, ub.y1 + bar_h};
        glass = (N64cRect){safe.x0, bar.y1, safe.x1, safe.y1};
    }
    l->console = norm(safe, w, h);
    l->glass = norm(glass, w, h);
    l->left_rail = (N64cRect){0, 0, 0, 0};
    l->right_rail = l->left_rail;
    l->upper_bay = norm(ub, w, h);
    l->lower_bay = norm(lb, w, h);
    l->right_upper_bay = l->left_rail;
    l->right_lower_bay = l->left_rail;
    l->medallion_bar = norm(bar, w, h);
    l->medallion = (N64cContainerMedallion){0, 0, 0};
}

void n64c_container_solve(N64cContainerLayout *out, N64cContainerKind kind, double window_w, double window_h,
                          double safe_zone_pct)
{
    *out = (N64cContainerLayout){0};
    out->kind = kind;
    if (!(window_w > 0.0 && window_h > 0.0) || !isfinite(window_w) || !isfinite(window_h))
        return;
    const double pct = isfinite(safe_zone_pct) ? max_d(0.0, min_d(safe_zone_pct, 0.5)) : 0.0;
    const double shorter = min_d(window_w, window_h);
    const double pad = max_d(shorter * 0.04, pct * shorter);
    const N64cRect safe = {pad, pad, window_w - pad, window_h - pad};
    if (n64c_rect_empty(safe))
        return;
    out->valid = true;
    out->safe = norm(safe, window_w, window_h);
    out->portrait = window_w / window_h < N64C_CONTAINER_PORTRAIT_BELOW;
    if (out->portrait)
        solve_portrait(out, kind, window_w, window_h, safe);
    else
        solve_landscape(out, kind, window_w, window_h, safe);
}

bool n64c_container_scissor(N64cRect r, int window_w, int window_h, int out[4])
{
    out[0] = out[1] = out[2] = out[3] = 0;
    if (window_w <= 0 || window_h <= 0 || n64c_rect_empty(r))
        return false;
    const double x0 = ceil(r.x0 * window_w);
    const double y0 = ceil(r.y0 * window_h);
    const double x1 = floor(r.x1 * window_w);
    const double y1 = floor(r.y1 * window_h);
    if (!(x1 > x0 && y1 > y0))
        return false;
    out[0] = (int)x0;
    out[1] = (int)y0;
    out[2] = (int)(x1 - x0);
    out[3] = (int)(y1 - y0);
    return true;
}
