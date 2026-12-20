/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Unified menu Container placement and procedural Rev 4 shader textures. See n64c_menu_layout.h. */
#include "n64c_menu_layout.h"
#include "n64c_design.h"
#include "n64c_shade.h"
#include <math.h>
#include <string.h>

static void rect_to_px(N64cRect norm, float target_w, float target_h, float out[4])
{
    out[0] = (float)(norm.x0 * target_w);
    out[1] = (float)(norm.y0 * target_h);
    out[2] = (float)(norm.x1 * target_w);
    out[3] = (float)(norm.y1 * target_h);
}

static bool rect_px_valid(const float r[4]) { return r[2] > r[0] && r[3] > r[1]; }

static uint8_t to_u8(double v)
{
    if (!(v > 0.0)) return 0;
    if (v >= 1.0) return 255;
    return (uint8_t)(v * 255.0 + 0.5);
}

bool n64c_menu_layout_solve(N64cMenuLayout *out, int screen_container_kind, float target_w, float target_h)
{
    if (!out) return false;
    memset(out, 0, sizeof *out);
    if (screen_container_kind == N64C_SCREEN_CONTAINER_NONE || !(target_w > 0.0f) || !(target_h > 0.0f) ||
        !isfinite(target_w) || !isfinite(target_h))
        return false;
    N64cContainerKind kind;
    switch (screen_container_kind) {
    case N64C_SCREEN_CONTAINER_FLOATING_PANEL: kind = N64C_CONTAINER_FLOATING_PANEL; break;
    case N64C_SCREEN_CONTAINER_SPLIT_RAIL: kind = N64C_CONTAINER_SPLIT_RAIL; break;
    case N64C_SCREEN_CONTAINER_THREE_COLUMN: kind = N64C_CONTAINER_THREE_COLUMN; break;
    default: return false;
    }
    n64c_container_solve(&out->container, kind, (double)target_w, (double)target_h, 0.0);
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

/* Maps rect[4] from source box src[4] into destination box dst[4] using uniform aspect-preserving fit centered in dst. */
static bool map_fit_centered(const float src[4], const float dst[4], float rect[4], float uv[4])
{
    const float sw = src[2] - src[0], sh = src[3] - src[1];
    const float dw = dst[2] - dst[0], dh = dst[3] - dst[1];
    if (!(sw > 0.0f) || !(sh > 0.0f) || !(dw > 0.0f) || !(dh > 0.0f)) return false;
    const float sx = dw / sw, sy = dh / sh;
    const float s = sx < sy ? sx : sy;
    const float ox = dst[0] + (dw - sw * s) * 0.5f;
    const float oy = dst[1] + (dh - sh * s) * 0.5f;
    const float px0 = ox + (rect[0] - src[0]) * s;
    const float py0 = oy + (rect[1] - src[1]) * s;
    const float px1 = ox + (rect[2] - src[0]) * s;
    const float py1 = oy + (rect[3] - src[1]) * s;
    const float cx0 = px0 > dst[0] ? px0 : dst[0];
    const float cy0 = py0 > dst[1] ? py0 : dst[1];
    const float cx1 = px1 < dst[2] ? px1 : dst[2];
    const float cy1 = py1 < dst[3] ? py1 : dst[3];
    if (!(px1 > px0) || !(py1 > py0) || !(cx1 > cx0) || !(cy1 > cy0)) return false;
    if (uv) {
        const float u0 = uv[0], v0 = uv[1], du = uv[2] - uv[0], dv = uv[3] - uv[1];
        uv[0] = u0 + du * (cx0 - px0) / (px1 - px0);
        uv[2] = u0 + du * (cx1 - px0) / (px1 - px0);
        uv[1] = v0 + dv * (cy0 - py0) / (py1 - py0);
        uv[3] = v0 + dv * (cy1 - py0) / (py1 - py0);
    }
    rect[0] = cx0;
    rect[1] = cy0;
    rect[2] = cx1;
    rect[3] = cy1;
    return true;
}

/* Maps rect[4] from source box src[4] into destination box dst[4] using uniform aspect-preserving fit,
 * centered horizontally and anchored flush to the bottom edge (used for portrait top bays sitting over the 010 bar). */
static bool map_fit_bottom(const float src[4], const float dst[4], float rect[4], float uv[4])
{
    const float sw = src[2] - src[0], sh = src[3] - src[1];
    const float dw = dst[2] - dst[0], dh = dst[3] - dst[1];
    if (!(sw > 0.0f) || !(sh > 0.0f) || !(dw > 0.0f) || !(dh > 0.0f)) return false;
    const float sx = dw / sw, sy = dh / sh;
    const float s = sx < sy ? sx : sy;
    const float ox = dst[0] + (dw - sw * s) * 0.5f;
    const float oy = dst[3] - sh * s;
    const float px0 = ox + (rect[0] - src[0]) * s;
    const float py0 = oy + (rect[1] - src[1]) * s;
    const float px1 = ox + (rect[2] - src[0]) * s;
    const float py1 = oy + (rect[3] - src[1]) * s;
    const float cx0 = px0 > dst[0] ? px0 : dst[0];
    const float cy0 = py0 > dst[1] ? py0 : dst[1];
    const float cx1 = px1 < dst[2] ? px1 : dst[2];
    const float cy1 = py1 < dst[3] ? py1 : dst[3];
    if (!(px1 > px0) || !(py1 > py0) || !(cx1 > cx0) || !(cy1 > cy0)) return false;
    if (uv) {
        const float u0 = uv[0], v0 = uv[1], du = uv[2] - uv[0], dv = uv[3] - uv[1];
        uv[0] = u0 + du * (cx0 - px0) / (px1 - px0);
        uv[2] = u0 + du * (cx1 - px0) / (px1 - px0);
        uv[1] = v0 + dv * (cy0 - py0) / (py1 - py0);
        uv[3] = v0 + dv * (cy1 - py0) / (py1 - py0);
    }
    rect[0] = cx0;
    rect[1] = cy0;
    rect[2] = cx1;
    rect[3] = cy1;
    return true;
}

/* Exact ROM bay cutout sub-box in reference space so portrait top bays expand 50/50 across safe width with zero flanks. */
static void portrait_bay_src(bool is_right, bool is_lower, float left_end, float right_start, float ref_w, float ref_h,
                             float src[4])
{
    if (!is_right) {
        src[0] = left_end * N64C_DESIGN_LEFT_BAY_X0;
        src[2] = left_end * N64C_DESIGN_LEFT_BAY_X1;
    } else {
        const float rw = ref_w - right_start;
        src[0] = right_start + rw * N64C_DESIGN_RIGHT_BAY_X0;
        src[2] = right_start + rw * N64C_DESIGN_RIGHT_BAY_X1;
    }
    src[1] = ref_h * (is_lower ? N64C_DESIGN_LOWER_BAY_Y0 : N64C_DESIGN_UPPER_BAY_Y0);
    src[3] = ref_h * (is_lower ? N64C_DESIGN_LOWER_BAY_Y1 : N64C_DESIGN_UPPER_BAY_Y1);
}

void n64c_menu_layout_fit_floating_content(N64cMenuLayout *layout, const float content_ref[4], float ref_w, float ref_h)
{
    if (!layout || !layout->active || layout->screen_kind != N64C_SCREEN_CONTAINER_FLOATING_PANEL || !content_ref ||
        !(ref_w > 0.0f) || !(ref_h > 0.0f))
        return;
    const float cw = content_ref[2] - content_ref[0];
    const float ch = content_ref[3] - content_ref[1];
    if (!(cw > 1.0f) || !(ch > 1.0f)) return;
    const float pad_x = (cw * 0.24f > ref_w * 0.08f) ? cw * 0.24f : ref_w * 0.08f;
    const float pad_y = (ch * 0.24f > ref_h * 0.08f) ? ch * 0.24f : ref_h * 0.08f;
    float src[4] = {
        content_ref[0] - pad_x,
        content_ref[1] - pad_y,
        content_ref[2] + pad_x,
        content_ref[3] + pad_y,
    };
    if (src[0] < 0.0f) src[0] = 0.0f;
    if (src[1] < 0.0f) src[1] = 0.0f;
    if (src[2] > ref_w) src[2] = ref_w;
    if (src[3] > ref_h) src[3] = ref_h;
    const float sw = src[2] - src[0], sh = src[3] - src[1];
    const float gw = layout->glass[2] - layout->glass[0], gh = layout->glass[3] - layout->glass[1];
    if (!(sw > 0.0f) || !(sh > 0.0f) || !(gw > 0.0f) || !(gh > 0.0f)) return;
    const float gcx = (layout->glass[0] + layout->glass[2]) * 0.5f;
    const float gcy = (layout->glass[1] + layout->glass[3]) * 0.5f;
    float s = (gw / sw) < (gh / sh) ? (gw / sw) : (gh / sh);
    if (!layout->container.portrait) {
        const float s_full = (gw / ref_w) < (gh / ref_h) ? (gw / ref_w) : (gh / ref_h);
        const float s_cap = s_full * 1.30f;
        if (s > s_cap) s = s_cap;
    }
    const float nw = sw * s;
    const float nh = sh * s;
    layout->glass[0] = gcx - nw * 0.5f;
    layout->glass[1] = gcy - nh * 0.5f;
    layout->glass[2] = gcx + nw * 0.5f;
    layout->glass[3] = gcy + nh * 0.5f;
    layout->has_floating_src = true;
    memcpy(layout->floating_src, src, sizeof src);
}

/* Maps rect[4] affinely from src[4] into dst[4] and clips to dst[4]. Used for rail art and rail-attached widgets so
 * they stay locked to the rail's exact cutout proportions. */
static bool map_affine_clip(const float src[4], const float dst[4], float rect[4], float uv[4])
{
    const float sw = src[2] - src[0], sh = src[3] - src[1];
    const float dw = dst[2] - dst[0], dh = dst[3] - dst[1];
    if (!(sw > 0.0f) || !(sh > 0.0f) || !(dw > 0.0f) || !(dh > 0.0f)) return false;
    const float sx = dw / sw, sy = dh / sh;
    const float px0 = dst[0] + (rect[0] - src[0]) * sx;
    const float py0 = dst[1] + (rect[1] - src[1]) * sy;
    const float px1 = dst[0] + (rect[2] - src[0]) * sx;
    const float py1 = dst[1] + (rect[3] - src[1]) * sy;
    const float cx0 = px0 > dst[0] ? px0 : dst[0];
    const float cy0 = py0 > dst[1] ? py0 : dst[1];
    const float cx1 = px1 < dst[2] ? px1 : dst[2];
    const float cy1 = py1 < dst[3] ? py1 : dst[3];
    if (!(px1 > px0) || !(py1 > py0) || !(cx1 > cx0) || !(cy1 > cy0)) return false;
    if (uv) {
        const float u0 = uv[0], v0 = uv[1], du = uv[2] - uv[0], dv = uv[3] - uv[1];
        uv[0] = u0 + du * (cx0 - px0) / (px1 - px0);
        uv[2] = u0 + du * (cx1 - px0) / (px1 - px0);
        uv[1] = v0 + dv * (cy0 - py0) / (py1 - py0);
        uv[3] = v0 + dv * (cy1 - py0) / (py1 - py0);
    }
    rect[0] = cx0;
    rect[1] = cy0;
    rect[2] = cx1;
    rect[3] = cy1;
    return true;
}

/* Cartridge rail column boundaries in reference space (derived strictly from n64c_design.h). */
static void cartridge_zones(int screen_kind, float ref_w, float *left_end, float *right_start)
{
    const float rail_frac = (float)N64C_DESIGN_RAIL_W / (float)N64C_DESIGN_MENU_W;
    const float bezel_frac = (float)N64C_DESIGN_BEZEL_W / (float)N64C_DESIGN_MENU_W;
    if (screen_kind == N64C_SCREEN_CONTAINER_THREE_COLUMN) {
        *left_end = ref_w * rail_frac;
        *right_start = ref_w * (1.0f - rail_frac);
    } else if (screen_kind == N64C_SCREEN_CONTAINER_SPLIT_RAIL) {
        *left_end = ref_w * rail_frac;
        *right_start = ref_w * (1.0f - bezel_frac);
    } else {
        *left_end = 0.0f;
        *right_start = ref_w;
    }
}

bool n64c_menu_layout_place_2d(const N64cMenuLayout *layout, int role, bool is_backdrop, float ref_w, float ref_h,
                               float rect[4], float uv[4])
{
    if (!layout || !layout->active || !(ref_w > 0.0f) || !(ref_h > 0.0f) || !rect) return false;
    const float rw = rect[2] - rect[0], rh = rect[3] - rect[1];
    if (!(rw > 0.0f) || !(rh > 0.0f)) return false;

    /* 1. Healed rock backdrop: ALWAYS strictly inside layout->glass with aspect-preserving cover UVs. */
    if (role == N64C_MENU_ROLE_ROCK || is_backdrop) {
        if (!rect_px_valid(layout->glass)) return false;
        const float src_aspect = rw / rh;
        cover_rect(layout->glass, src_aspect, rect, uv);
        return true;
    }

    /* 2. Console rail art (left rail / right rail or bezel): locked to solved rail rects on landscape, hidden on portrait. */
    if (role == N64C_MENU_ROLE_RAIL_LEFT) {
        if (layout->container.portrait || !rect_px_valid(layout->left_rail)) return false;
        rect[0] = layout->left_rail[0];
        rect[1] = layout->left_rail[1];
        rect[2] = layout->left_rail[2];
        rect[3] = layout->left_rail[3];
        return true;
    }
    if (role == N64C_MENU_ROLE_RAIL_RIGHT) {
        if (layout->container.portrait || !rect_px_valid(layout->right_rail)) return false;
        rect[0] = layout->right_rail[0];
        rect[1] = layout->right_rail[1];
        rect[2] = layout->right_rail[2];
        rect[3] = layout->right_rail[3];
        return true;
    }

    /* 3. Floating panel screens (Main Menu, Options, etc.): single 9-Slice amber panel framing the foreground content. */
    if (layout->screen_kind == N64C_SCREEN_CONTAINER_FLOATING_PANEL) {
        if (role == N64C_MENU_ROLE_GLASS_PANEL) return false;
        const float src[4] = {
            layout->has_floating_src ? layout->floating_src[0] : 0.0f,
            layout->has_floating_src ? layout->floating_src[1] : 0.0f,
            layout->has_floating_src ? layout->floating_src[2] : ref_w,
            layout->has_floating_src ? layout->floating_src[3] : ref_h,
        };
        return map_fit_centered(src, layout->glass, rect, uv);
    }

    /* 4. Split-Rail & Three-Column screens: route each item to its exact zone (left rail, right rail, or center glass). */
    float left_end = 0.0f, right_start = ref_w;
    cartridge_zones(layout->screen_kind, ref_w, &left_end, &right_start);
    const float mid_x = (rect[0] + rect[2]) * 0.5f;
    const float mid_y = (rect[1] + rect[3]) * 0.5f;
    const float margin = ref_w * 0.015f;
    const float src_glass[4] = {left_end, 0.0f, right_start, ref_h};

    if (role == N64C_MENU_ROLE_GLASS_PANEL) {
        if (layout->container.portrait) return false;
        return map_affine_clip(src_glass, layout->glass, rect, uv);
    }

    if (layout->container.portrait) {
        /* Portrait vertical reflow: left-rail bay cutouts expand 50/50 across safe width above the 010 medallion bar. */
        if (rect[2] <= left_end + margin) {
            const bool is_lower = mid_y >= ref_h * 0.5f;
            float src_bay[4];
            portrait_bay_src(false, is_lower, left_end, right_start, ref_w, ref_h, src_bay);
            const float *dst_bay = is_lower ? layout->lower_bay : layout->upper_bay;
            return map_fit_bottom(src_bay, dst_bay, rect, uv);
        }
        if (rect[0] >= right_start - margin) {
            /* Right rail widgets on 3-column portrait share the top bay strip or hide if narrow bezel. */
            if (layout->screen_kind != N64C_SCREEN_CONTAINER_THREE_COLUMN) return false;
            const bool is_lower = mid_y >= ref_h * 0.5f;
            float src_bay[4];
            portrait_bay_src(true, is_lower, left_end, right_start, ref_w, ref_h, src_bay);
            const float *dst_bay = is_lower ? layout->lower_bay : layout->upper_bay;
            return map_fit_bottom(src_bay, dst_bay, rect, uv);
        }
        return map_fit_centered(src_glass, layout->glass, rect, uv);
    }

    /* Landscape: rail-attached overlays (Pause weapon icons, bay headers, P1..P4 badges) stay locked to their rail. */
    if (rect[2] <= left_end + margin && rect_px_valid(layout->left_rail)) {
        const float src_left[4] = {0.0f, 0.0f, left_end, ref_h};
        return map_affine_clip(src_left, layout->left_rail, rect, uv);
    }
    if (layout->screen_kind == N64C_SCREEN_CONTAINER_THREE_COLUMN &&
        rect[0] >= right_start - margin && rect_px_valid(layout->right_rail)) {
        const float src_right[4] = {right_start, 0.0f, ref_w, ref_h};
        return map_affine_clip(src_right, layout->right_rail, rect, uv);
    }

    /* Full-width center glass overlays: translucent curved glass backing panels stretch edge-to-edge across
     * layout->glass with the exact same affine map as N64C_MENU_ROLE_GLASS_PANEL so the curved left strip and dark
     * glass panel meet flush against the left rail with zero seam; foreground text, menus, portraits, and circuit
     * trees fit centered at 1:1 unstretched aspect. */
    const float glass_src_w = right_start - left_end;
    const bool in_glass = (mid_x >= left_end - margin) &&
        (layout->screen_kind == N64C_SCREEN_CONTAINER_SPLIT_RAIL || mid_x <= right_start + margin);
    if (in_glass) {
        if ((rw >= glass_src_w * 0.55f && rh >= ref_h * 0.65f) || rw >= glass_src_w * 0.80f) {
            const bool flush_right = (rw >= glass_src_w * 0.55f && rh >= ref_h * 0.65f &&
                                      rect[2] >= right_start - ref_w * 0.12f);
            if (!map_affine_clip(src_glass, layout->glass, rect, uv)) return false;
            if (flush_right) rect[2] = layout->glass[2];
            return true;
        }
        return map_fit_centered(src_glass, layout->glass, rect, uv);
    }
    const float src_console[4] = {0.0f, 0.0f, ref_w, ref_h};
    return map_fit_centered(src_console, layout->console, rect, uv);
}

bool n64c_menu_layout_preview_frame_box(const N64cMenuLayout *layout, float ref_w, float ref_h, const float clip[4],
                                        float frame_box[4])
{
    if (!layout || !layout->active || !(ref_w > 0.0f) || !(ref_h > 0.0f) || !clip || !frame_box) return false;
    const float cw = clip[2], ch = clip[3];
    if (!(cw > 0.0f) || !(ch > 0.0f)) return false;

    if (layout->screen_kind == N64C_SCREEN_CONTAINER_FLOATING_PANEL) {
        const float gw = layout->glass[2] - layout->glass[0];
        const float gh = layout->glass[3] - layout->glass[1];
        const float s = (gw / ref_w) < (gh / ref_h) ? (gw / ref_w) : (gh / ref_h);
        frame_box[2] = ref_w * s;
        frame_box[3] = ref_h * s;
        frame_box[0] = layout->glass[0] + (gw - frame_box[2]) * 0.5f;
        frame_box[1] = layout->glass[1] + (gh - frame_box[3]) * 0.5f;
        return frame_box[2] > 0.0f && frame_box[3] > 0.0f;
    }

    float left_end = 0.0f, right_start = ref_w;
    cartridge_zones(layout->screen_kind, ref_w, &left_end, &right_start);
    const float cx = clip[0] + cw * 0.5f;
    const float cy = clip[1] + ch * 0.5f;
    const bool is_right = (layout->screen_kind == N64C_SCREEN_CONTAINER_THREE_COLUMN) && (cx > ref_w * 0.5f);
    const bool is_lower = cy >= ref_h * 0.5f;

    if (!layout->container.portrait) {
        /* Landscape: map the cartridge's rail coordinates affinely onto layout->left_rail / right_rail so every 3D bay
         * (character half-bay beside weapon icons, or full lower arena bay) lands pixel-exact inside the rail cutout. */
        const float *dst_rail = (is_right && rect_px_valid(layout->right_rail)) ? layout->right_rail : layout->left_rail;
        const float src_x0 = is_right ? right_start : 0.0f;
        const float src_w = is_right ? (ref_w - right_start) : left_end;
        if (!rect_px_valid(dst_rail) || !(src_w > 0.0f)) return false;
        const float sx = (dst_rail[2] - dst_rail[0]) / src_w;
        const float sy = (dst_rail[3] - dst_rail[1]) / ref_h;
        frame_box[0] = dst_rail[0] - src_x0 * sx;
        frame_box[1] = dst_rail[1];
        frame_box[2] = ref_w * sx;
        frame_box[3] = ref_h * sy;
        return frame_box[2] > 0.0f && frame_box[3] > 0.0f;
    }

    /* Portrait: map the exact ROM bay cutout into upper_bay / lower_bay using the exact same source box and bottom-anchored
     * uniform fit as place_2d, expanding both top bays 50/50 across safe width flush above the 010 medallion bar. */
    const float *dst_bay = is_lower ? layout->lower_bay : layout->upper_bay;
    if (!rect_px_valid(dst_bay)) return false;
    float src_bay[4];
    portrait_bay_src(is_right, is_lower, left_end, right_start, ref_w, ref_h, src_bay);
    const float sw = src_bay[2] - src_bay[0], sh = src_bay[3] - src_bay[1];
    const float dw = dst_bay[2] - dst_bay[0], dh = dst_bay[3] - dst_bay[1];
    if (!(sw > 0.0f) || !(sh > 0.0f) || !(dw > 0.0f) || !(dh > 0.0f)) return false;
    const float s = (dw / sw) < (dh / sh) ? (dw / sw) : (dh / sh);
    const float ox = dst_bay[0] + (dw - sw * s) * 0.5f;
    const float oy = dst_bay[3] - sh * s;
    frame_box[0] = ox - src_bay[0] * s;
    frame_box[1] = oy - src_bay[1] * s;
    frame_box[2] = ref_w * s;
    frame_box[3] = ref_h * s;
    return frame_box[2] > 0.0f && frame_box[3] > 0.0f;
}

void n64c_menu_layout_backdrop_rgba(uint8_t *rgba, int w, int h)
{
    if (!rgba || w <= 0 || h <= 0) return;
    for (int y = 0; y < h; ++y) {
        const double yy = ((double)y + 0.5) / (double)h * 2.0 - 1.0;
        for (int x = 0; x < w; ++x) {
            const double xx = ((double)x + 0.5) / (double)w * 2.0 - 1.0;
            double rgb[3];
            n64c_shade_backdrop(xx, yy, rgb);
            uint8_t *p = rgba + ((size_t)y * (size_t)w + (size_t)x) * 4u;
            p[0] = to_u8(rgb[0]);
            p[1] = to_u8(rgb[1]);
            p[2] = to_u8(rgb[2]);
            p[3] = 255;
        }
    }
}

void n64c_menu_layout_scan_mul_rgba(uint8_t *rgba, int h, double glass_h)
{
    if (!rgba || h <= 0) return;
    const double bands = n64c_shade_scan_bands(glass_h > 1.0 ? glass_h : 1.0);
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

void n64c_menu_layout_amber_add_rgba(uint8_t *rgba, int w, int h, double glass_h)
{
    if (!rgba || w <= 0 || h <= 0) return;
    const double bands = n64c_shade_scan_bands(glass_h > 1.0 ? glass_h : 1.0);
    const double two_pi = 6.283185307179586;
    const double zero[3] = {0.0, 0.0, 0.0};
    for (int y = 0; y < h; ++y) {
        const double v = ((double)y + 0.5) / (double)h;
        const double yy = v * 2.0 - 1.0;
        for (int x = 0; x < w; ++x) {
            const double xx = ((double)x + 0.5) / (double)w * 2.0 - 1.0;
            const double vig = n64c_shade_vignette(xx, yy);
            double add[3];
            n64c_shade_amber_glass(v, glass_h > 1.0 ? glass_h : 1.0, vig, zero, add);
            (void)bands;
            (void)two_pi;
            uint8_t *p = rgba + ((size_t)y * (size_t)w + (size_t)x) * 4u;
            p[0] = to_u8(add[0]);
            p[1] = to_u8(add[1]);
            p[2] = to_u8(add[2]);
            p[3] = 255;
        }
    }
}

void n64c_menu_layout_sheen_rgba(uint8_t *rgba, int w, int h, double dt_phase)
{
    if (!rgba || w <= 0 || h <= 0) return;
    for (int y = 0; y < h; ++y) {
        const double v = ((double)y + 0.5) / (double)h;
        for (int x = 0; x < w; ++x) {
            const double u = ((double)x + 0.5) / (double)w;
            const double s = n64c_shade_sheen(u, v, dt_phase);
            uint8_t *p = rgba + ((size_t)y * (size_t)w + (size_t)x) * 4u;
            p[0] = to_u8(s * 0.90);
            p[1] = to_u8(s * 0.94);
            p[2] = to_u8(s * 1.00);
            p[3] = 255;
        }
    }
}

void n64c_menu_layout_medallion_rgba(uint8_t *rgba, int size)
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
