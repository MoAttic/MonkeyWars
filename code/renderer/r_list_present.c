/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_list_present.h"
#include "ui/ui_filter.h"
#include "r_console.h"
#include "ui/ui_scene.h"
#include "r_list.h"
#include "r_render.h"
#include "ui/ui_image.h"
#include "renderer/r_lights.h"
#include "ui/design.h"
#include "ui/ui_menu.h"
#include "ui/ui_layout.h"
#include "ui/prompt.h"
#include "ui/rail_plate.h"
#include "ui/mwui_skin.h"

extern __attribute__((weak)) int input_menu_prompt_cap(int glyph, SteelCap *out, PromptNoun *noun);
#include "ui/shade.h"

#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* The placement of an item on the target (r_item_place.h). With none set an item is the 320 by 240 reference
 * scaled to the target. The math behind it is plain float arithmetic over the target size it is handed, so a target of
 * any size, up to 100K a side, places the same layout scaled to it, and nothing in it reads time. */
static _Atomic(R_ItemPlaceFn) g_item_place;

/* The units of a texture rectangle as the RDP holds them: edges in quarter pixels (10.2), the start texel with 5
 * fraction bits (s10.5) and the step per pixel with 10 (s5.10). */
#define R_PRESENT_QUARTERS 4.0f
#define R_PRESENT_TEXEL_UNITS 32.0f
#define R_PRESENT_STEP_UNITS 1024.0f

void R_PresentSetPlace(R_ItemPlaceFn place) { atomic_store(&g_item_place, place); }

/* Rect is in the reference space on entry and in target pixels on return. uv (4 floats, may be NULL) is cut with it. */
static bool place_rect(const R_ListPlace *place, bool fill, float target_w, float target_h, float rect[4],
                       float uv[4]) {
    R_ItemPlaceFn fn = atomic_load(&g_item_place);
    if (fn) {
        const float in[4] = {rect[0], rect[1], rect[2], rect[3]};
        const bool placed = fn(place, fill, target_w, target_h, rect, uv);
        static unsigned long logged;
        /* card xcNMc5gz-DPj, the 4P divider: the borders of split screen panels only, so whole screen views spend none */
        if (fill && place && place->border != R_PLACE_NONE && (place->panel_known || place->panel_slot >= 0) &&
            logged < 96) {
            logged++;
            fprintf(stderr,
                    "native-place: border %u panel %d known %d %.2f..%.2f image %u rect %.1f %.1f %.1f %.1f -> %.2f %.2f "
                    "%.2f %.2f on %.0fx%.0f\n",
                    (unsigned)place->border, (int)place->panel_slot, (int)place->panel_known, place->panel_left,
                    place->panel_right, (unsigned)place->image_width, in[0], in[1], in[2], in[3], rect[0], rect[1], rect[2],
                    rect[3], target_w, target_h);
        }
        return placed;
    }
    /* A fill's edges are in the colour image it was drawn on, every other item's in the 320 by 240 screen. */
    const float sx = target_w / (fill ? R_PlaceFillRefWidth(place) : (float)R_REF_WIDTH);
    const float sy = target_h / (fill ? R_PlaceFillRefHeight(place) : (float)R_REF_HEIGHT);
    rect[0] *= sx;
    rect[1] *= sy;
    rect[2] *= sx;
    rect[3] *= sy;
    return true;
}

/* The console art the frame drew, for the Container map: the uncut rects of the left and right rail art and the rows of
 * the healed rock, as fractions of the 320 by 240 page. A rail that slides in is cut at the screen edge, so its rect is
 * taken back to the whole art from its start texel and step. The last of each in the list is the one that stands. */
static void layout_sources_from_list(MenuLayout *layout, const R_List *list) {
    float left[4], right[4], rows[2];
    bool have_left = false, have_right = false, have_rows = false;
    const float ref_w = (float)R_REF_WIDTH, ref_h = (float)R_REF_HEIGHT;
    for (size_t i = 0; i < list->count; ++i) {
        const R_ListItem *it = &list->items[i];
        if (it->kind != R_LIST_TEXRECT)
            continue;
        const int role = (int)it->rect.role;
        if (role != MENU_ROLE_RAIL_LEFT && role != MENU_ROLE_RAIL_RIGHT && role != MENU_ROLE_ROCK)
            continue;
        R_Texture texture;
        if (!R_TextureStoreGet(it->rect.texture, &texture))
            continue;
        float rect[4] = {(float)it->rect.left / R_PRESENT_QUARTERS, (float)it->rect.top / R_PRESENT_QUARTERS,
                         (float)it->rect.right / R_PRESENT_QUARTERS, (float)it->rect.bottom / R_PRESENT_QUARTERS};
        if (!UI_LayoutUncutRect(rect, (float)it->rect.s / R_PRESENT_TEXEL_UNITS,
                                         (float)it->rect.t / R_PRESENT_TEXEL_UNITS,
                                         (float)it->rect.dsdx / R_PRESENT_STEP_UNITS,
                                         (float)it->rect.dtdy / R_PRESENT_STEP_UNITS, (float)texture.width,
                                         (float)texture.height))
            continue;
        const float page[4] = {rect[0] / ref_w, rect[1] / ref_h, rect[2] / ref_w, rect[3] / ref_h};
        if (role == MENU_ROLE_ROCK) {
            rows[0] = page[1];
            rows[1] = page[3];
            have_rows = true;
        } else {
            memcpy(role == MENU_ROLE_RAIL_LEFT ? left : right, page, sizeof page);
            *(role == MENU_ROLE_RAIL_LEFT ? &have_left : &have_right) = true;
        }
    }
    UI_LayoutSetSources(layout, have_left ? left : NULL, have_right ? right : NULL, have_rows ? rows : NULL);
}

typedef struct {
    unsigned char *base;
    size_t size;
} ArenaChunk;

/* The draws of one frame: owned ones (made here from fills and rectangles) and borrowed ones (stored draws held for the
 * frame and put back when it is drawn). The frame keeps its arrays and its draw memory from one frame to the next and
 * only grows them, so a steady frame allocates nothing: the end of a frame resets the counts and the arena offset. */
typedef struct {
    const R_Draw **draws;
    size_t count, capacity;
    R_Draw **owned; /* draws that came from malloc (the console's) and are freed with the frame */
    size_t owned_count, owned_capacity;
    uint64_t *held;
    size_t held_count, held_capacity;
    ArenaChunk *chunks; /* the draws made for this frame, laid out in these blocks and never freed one by one */
    size_t chunk_count, chunk_capacity, chunk_at, chunk_used;
} FrameDraws;

enum { ARENA_CHUNK_BYTES = 64 * 1024 };

/* 16 aligned memory for one draw that lives until the frame is released, NULL when memory ran out. */
static void *frame_alloc(FrameDraws *f, size_t bytes) {
    if (!bytes || bytes > SIZE_MAX - 16u)
        return NULL;
    bytes = (bytes + 15u) & ~(size_t)15u;
    while (f->chunk_at < f->chunk_count) {
        const ArenaChunk *c = &f->chunks[f->chunk_at];
        if (c->size - f->chunk_used >= bytes) {
            void *memory = c->base + f->chunk_used;
            f->chunk_used += bytes;
            return memory;
        }
        ++f->chunk_at;
        f->chunk_used = 0;
    }
    if (f->chunk_count == f->chunk_capacity) {
        const size_t grown = f->chunk_capacity ? f->chunk_capacity * 2 : 8;
        ArenaChunk *bigger = realloc(f->chunks, grown * sizeof *bigger);
        if (!bigger)
            return NULL;
        f->chunks = bigger;
        f->chunk_capacity = grown;
    }
    const size_t size = bytes > ARENA_CHUNK_BYTES ? bytes : ARENA_CHUNK_BYTES;
    unsigned char *base = malloc(size);
    if (!base)
        return NULL;
    f->chunks[f->chunk_count] = (ArenaChunk){base, size};
    f->chunk_at = f->chunk_count++;
    f->chunk_used = bytes;
    return base;
}


/* Places a 3D draw of a HUD element (the skull, hourglass and pickup icons the game draws as models inside its HUD spans)
 * where the HUD rules put the element: its picture is projected to a box on the reference screen, the placement hook
 * says where that box lands on the target, and the draw is moved there through a viewport of the whole reference shifted
 * by the difference, which keeps its aspect correction and its size. NULL when the draw is no HUD mesh, has nothing on
 * screen, or stays where it is. */
static R_Draw *place_hud_mesh(FrameDraws *frame, const R_Draw *draw, const void *place_in, float target_w,
                                    float target_h) {
    const R_ListPlace *place = place_in;
    const R_ItemPlaceFn place_fn = atomic_load(&g_item_place);
    enum { REF_W = R_REF_WIDTH, REF_H = R_REF_HEIGHT };
    if (!place_fn || place->hud_anchor == 0 || !draw->vertices || !draw->vertex_count || draw->fit_frame ||
        target_w <= 0.0f || target_h <= 0.0f)
        return NULL;
    float mv[16], mvp[16];
    R_MatrixMultiply(mv, draw->view, draw->model);
    R_MatrixMultiply(mvp, draw->projection, mv);
    float box[4] = {1e30f, 1e30f, -1e30f, -1e30f};
    const bool vp = draw->viewport.enabled && draw->ref_width > 0.0f && draw->ref_height > 0.0f;
    for (size_t i = 0; i < draw->vertex_count; ++i) {
        const float *p = draw->vertices[i].position;
        const float cx = mvp[0] * p[0] + mvp[4] * p[1] + mvp[8] * p[2] + mvp[12];
        const float cy = mvp[1] * p[0] + mvp[5] * p[1] + mvp[9] * p[2] + mvp[13];
        const float cw = mvp[3] * p[0] + mvp[7] * p[1] + mvp[11] * p[2] + mvp[15];
        if (cw <= 1e-6f)
            continue;
        float x = (cx / cw + 1.0f) * 0.5f, y = (1.0f - cy / cw) * 0.5f; /* 0 to 1 across the view */
        if (vp) {
            x = (draw->viewport.x + x * draw->viewport.width) / draw->ref_width;
            y = (draw->viewport.y + y * draw->viewport.height) / draw->ref_height;
        }
        box[0] = fminf(box[0], x * REF_W), box[1] = fminf(box[1], y * REF_H);
        box[2] = fmaxf(box[2], x * REF_W), box[3] = fmaxf(box[3], y * REF_H);
    }
    if (box[0] > box[2])
        return NULL;
    const float centre_x = (box[0] + box[2]) * 0.5f, centre_y = (box[1] + box[3]) * 0.5f;
    float rect[4] = {box[0], box[1], box[2], box[3]};
    if (!place_fn(place, false, target_w, target_h, rect, NULL))
        return NULL;
    /* Where the draw lands unplaced: a perspective picture keeps its 4:3 height and widens (Hor+) or keeps its width and
     * grows (Vert+) about the centre; any other projection stretches over the target. */
    float at_x, at_y;
    if (R_IsPerspective(draw->projection)) {
        const float scale = target_w * REF_H >= target_h * REF_W ? target_h / REF_H : target_w / REF_W;
        at_x = target_w * 0.5f + (centre_x - REF_W * 0.5f) * scale;
        at_y = target_h * 0.5f + (centre_y - REF_H * 0.5f) * scale;
    } else {
        at_x = centre_x / REF_W * target_w;
        at_y = centre_y / REF_H * target_h;
    }
    const float dx = (rect[0] + rect[2]) * 0.5f - at_x, dy = (rect[1] + rect[3]) * 0.5f - at_y;
    if (fabsf(dx) < 0.5f && fabsf(dy) < 0.5f)
        return NULL;
    const size_t bytes = R_DrawCloneBytes(draw);
    R_Draw *moved = bytes ? R_DrawCloneInto(frame_alloc(frame, bytes), draw) : NULL;
    if (!moved)
        return NULL;
    if (!vp) {
        moved->ref_width = REF_W;
        moved->ref_height = REF_H;
        moved->viewport = (R_Viewport){0.0f, 0.0f, REF_W, REF_H, 0.0f, 1.0f, true};
    }
    const float to_ref_x = moved->ref_width / target_w, to_ref_y = moved->ref_height / target_h;
    moved->viewport.x += dx * to_ref_x;
    moved->viewport.y += dy * to_ref_y;
    if (moved->scissor.enabled) {
        moved->scissor.x += (int32_t)lroundf(dx * to_ref_x);
        moved->scissor.y += (int32_t)lroundf(dy * to_ref_y);
    }
    return moved;
}

/* Places the quads of a 2D draw (the glyphs and the quads of R_DrawFromQuads: four vertices a quad, top left, top
 * right, bottom right, bottom left, no depth, in the design space of the draw). Returns a copy in the frame's arena laid
 * out in target pixels, or NULL when the draw is not such a quad draw or nothing of it is left. */
static R_Draw *place_quad_draw(FrameDraws *frame, const R_Draw *draw, const R_ListPlace *place,
                                     const MenuLayout *menu_layout, float target_w, float target_h) {
    R_MaterialDef def;
    const bool use_container = menu_layout && menu_layout->active;
    if ((!use_container && !atomic_load(&g_item_place)) || draw->use_guest_matrices || draw->lit || draw->scissor.enabled ||
        draw->viewport.enabled || draw->ref_width <= 0.0f ||
        draw->ref_height <= 0.0f || !draw->vertices || !draw->indices || draw->vertex_count == 0 ||
        draw->vertex_count % 4 != 0 || draw->index_count != draw->vertex_count / 4 * 6 ||
        !R_MaterialFromHandle(draw->material, &def) || def.state.depth_test)
        return NULL;
    const size_t bytes = R_DrawCloneBytes(draw);
    R_Draw *copy = bytes ? R_DrawCloneInto(frame_alloc(frame, bytes), draw) : NULL;
    if (!copy)
        return NULL;
    R_Vertex *vertices = (R_Vertex *)copy->vertices; /* the clone owns them */
    bool placed_any = false;
    for (size_t q = 0; q < copy->vertex_count / 4; ++q) {
        R_Vertex *v = &vertices[q * 4];
        float rect[4] = {(v[0].position[0] + 1.0f) * 0.5f * draw->ref_width,
                         (1.0f - v[0].position[1]) * 0.5f * draw->ref_height,
                         (v[2].position[0] + 1.0f) * 0.5f * draw->ref_width,
                         (1.0f - v[2].position[1]) * 0.5f * draw->ref_height};
        /* The design space of the draw is the reference of the rectangle. */
        const float to_ref_x = (float)R_REF_WIDTH / draw->ref_width;
        const float to_ref_y = (float)R_REF_HEIGHT / draw->ref_height;
        rect[0] *= to_ref_x;
        rect[2] *= to_ref_x;
        rect[1] *= to_ref_y;
        rect[3] *= to_ref_y;
        float uv[4] = {v[0].uv[0], v[0].uv[1], v[2].uv[0], v[2].uv[1]};
        const bool ok = use_container
                            ? UI_LayoutPlace2d(menu_layout, MENU_ROLE_NONE, false,
                                                        (float)R_REF_WIDTH, (float)R_REF_HEIGHT,
                                                        rect, uv)
                            : place_rect(place, false, target_w, target_h, rect, uv);
        if (!ok) {
            /* Nothing of the quad is left: collapse it so it draws nothing. */
            for (int k = 0; k < 4; ++k)
                v[k].position[0] = v[k].position[1] = 0.0f;
            continue;
        }
        placed_any = true;
        const float x0 = 2.0f * rect[0] / target_w - 1.0f, x1 = 2.0f * rect[2] / target_w - 1.0f;
        const float y0 = 1.0f - 2.0f * rect[1] / target_h, y1 = 1.0f - 2.0f * rect[3] / target_h;
        const float px[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
        const float tex[4][2] = {{uv[0], uv[1]}, {uv[2], uv[1]}, {uv[2], uv[3]}, {uv[0], uv[3]}};
        for (int k = 0; k < 4; ++k) {
            v[k].position[0] = px[k][0];
            v[k].position[1] = px[k][1];
            v[k].uv[0] = tex[k][0];
            v[k].uv[1] = tex[k][1];
        }
    }
    if (!placed_any)
        return NULL; /* the arena takes the copy back with the frame */
    copy->ref_width = target_w;
    copy->ref_height = target_h;
    return copy;
}

/* Cached Rev 4 procedural shader materials (rebuilt only on registry clear or glass height change: O(1) textures). */
typedef struct {
    uint64_t epoch;
    R_MaterialHandle backdrop;
    R_MaterialHandle scan_mul;
    R_MaterialHandle amber_add;
    R_MaterialHandle medallion;
    R_MaterialHandle band_title;  /* the black band behind the header text, solid at the top */
    R_MaterialHandle band_footer; /* the black band behind the footer text, solid at the bottom */
    R_MaterialHandle plate;       /* the tileable metal plate laid over the baked art of the left rail */
    R_MaterialHandle grid;
    R_MaterialHandle keyboard;
    R_MaterialHandle disc;        /* the chrome disc laid over a baked button socket */
    R_MaterialHandle socket_cap;  /* the prompt cap drawn in the rail's socket, for socket_key */
    char socket_key[48];
    int scan_glass_h;
} MenuShadeCache;

/* What a texture rectangle needs of its native texture, found once per registry epoch. A native texture id names the same
 * texels for as long as the process runs, so the handle only goes stale when the registry is cleared (a new epoch). */
typedef struct {
    uint64_t epoch; /* the registry epoch plus one, 0 when the slot is empty */
    R_TextureHandle texture;
    R_MaterialHandle material;
    bool linear; /* the filter the material was made with */
} TextureSlot;

struct R_Present {
    R_PresentBackend backend;
    R_Build build;
    R_MaterialHandle flat; /* the untextured material of the fills */
    MenuShadeCache shade;
    R_PresentDrawFilter filter;
    void *filter_user;
    R_Console *console; /* the drop down console, drawn over every frame (r_console.h) */
    UI_SceneDraw *ui_layers; /* the layers a game screen wears from the mod's theme (ui_scene.h) */
    UI_SceneDraw *ui_scene;  /* the declarative menu the game mod has up, under the console (ui_scene.h) */
    FrameDraws frame;           /* the frame's arrays and draw memory, kept from frame to frame */
    R_CommandList commands;     /* the frame's passes, kept so a frame reuses the pass array */
    TextureSlot *textures;      /* a native texture id's handle and material, so a rectangle does not hash its texels */
    size_t texture_capacity;
};

static double wall_seconds(void) {
    struct timespec ts;
    /* clock_gettime, not timespec_get: bionic declares that from API 29 (the floor is API 26) and mingw-w64 has none. */
    if (clock_gettime(CLOCK_REALTIME, &ts) == 0)
        return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
    return 0.0;
}

static R_MaterialHandle register_procedural_material(uint32_t w, uint32_t h, const uint8_t *rgba, R_BlendMode blend,
                                                     R_Wrap wrap) {
    const R_TextureHandle tex = R_RegisterTexture(w, h, rgba);
    if (tex == R_TEXTURE_NONE)
        return R_MATERIAL_NONE;
    R_MaterialDef def = R_MaterialDefault(tex);
    def.state.depth_test = false;
    def.state.depth_write = false;
    def.state.blend_mode = blend;
    def.state.sampler.wrap_u = wrap;
    def.state.sampler.wrap_v = wrap;
    def.state.sampler.filter = R_FILTER_LINEAR;
    return R_RegisterMaterial(&def);
}

static void menu_shade_sync(MenuShadeCache *cache, double glass_h) {
    const uint64_t epoch = R_RegistryEpoch();
    if (cache->epoch != epoch) {
        memset(cache, 0, sizeof *cache);
        cache->epoch = epoch;
        cache->backdrop = cache->scan_mul = cache->amber_add = cache->medallion = R_MATERIAL_NONE;
        cache->band_title = cache->band_footer = R_MATERIAL_NONE;
        cache->plate = cache->grid = cache->keyboard = cache->disc = cache->socket_cap = R_MATERIAL_NONE;
    }
    if (cache->grid == R_MATERIAL_NONE) {
        /* A thirty unit character cell with clipped corners and a clear centre. */
        enum { side = 60 };
        uint8_t grid[side * side * 4];
        for (int y = 0; y < side; ++y) {
            for (int x = 0; x < side; ++x) {
                const int dx = abs(2 * x + 1 - side), dy = abs(2 * y + 1 - side);
                const int edge = dx > dy ? dx : dy;
                uint8_t *p = grid + ((size_t)y * side + (size_t)x) * 4u;
                p[0] = 194;
                p[1] = 130;
                p[2] = 36;
                p[3] = (edge >= 56 || dx + dy >= 100) && dx + dy <= 106 ? 44 : 0;
            }
        }
        cache->grid = register_procedural_material(side, side, grid, R_BLEND_ALPHA, R_WRAP_REPEAT);
    }
    if (cache->keyboard == R_MATERIAL_NONE) {
        const MwuiTheme *theme = mwui_theme_shared();
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, MWUI_SKIN_SOCKET);
        uint8_t pixels[36 * 36 * 4];
        if (mwui_skin_pixels(theme, MWUI_SKIN_SOCKET, pixels, sizeof pixels) == sizeof pixels)
            cache->keyboard = register_procedural_material((uint32_t)spec->width, (uint32_t)spec->height, pixels,
                                                           R_BLEND_NONE, R_WRAP_CLAMP);
    }
    if (cache->disc == R_MATERIAL_NONE) {
        uint8_t *buf = malloc((size_t)RAIL_PLATE_TEX * RAIL_PLATE_TEX * 4u);
        if (buf) {
            rail_plate_disc_rgba(buf, RAIL_PLATE_TEX);
            cache->disc = register_procedural_material(RAIL_PLATE_TEX, RAIL_PLATE_TEX, buf, R_BLEND_ALPHA,
                                                       R_WRAP_CLAMP);
            free(buf);
        }
    }
    if (cache->plate == R_MATERIAL_NONE) {
        uint8_t *buf = malloc((size_t)RAIL_PLATE_TEX * RAIL_PLATE_TEX * 4u);
        if (buf) {
            rail_plate_rgba(buf, RAIL_PLATE_TEX);
            cache->plate = register_procedural_material(RAIL_PLATE_TEX, RAIL_PLATE_TEX, buf, R_BLEND_NONE,
                                                        R_WRAP_CLAMP);
            free(buf);
        }
    }
    if (cache->band_title == R_MATERIAL_NONE || cache->band_footer == R_MATERIAL_NONE) {
        enum { kBandH = 64 };
        uint8_t *buf = malloc((size_t)kBandH * 4u);
        if (buf) {
            UI_LayoutBandRgba(buf, kBandH, false);
            cache->band_title = register_procedural_material(1, kBandH, buf, R_BLEND_ALPHA, R_WRAP_CLAMP);
            UI_LayoutBandRgba(buf, kBandH, true);
            cache->band_footer = register_procedural_material(1, kBandH, buf, R_BLEND_ALPHA, R_WRAP_CLAMP);
            free(buf);
        }
    }
    if (cache->backdrop == R_MATERIAL_NONE) {
        enum { kBg = 128 };
        uint8_t *buf = malloc((size_t)kBg * kBg * 4u);
        if (buf) {
            UI_LayoutBackdropRgba(buf, kBg, kBg);
            cache->backdrop = register_procedural_material(kBg, kBg, buf, R_BLEND_NONE, R_WRAP_CLAMP);
            free(buf);
        }
    }
    if (cache->medallion == R_MATERIAL_NONE) {
        enum { kMed = 64 };
        uint8_t *buf = malloc((size_t)kMed * kMed * 4u);
        if (buf) {
            UI_LayoutMedallionRgba(buf, kMed);
            cache->medallion = register_procedural_material(kMed, kMed, buf, R_BLEND_ADDITIVE, R_WRAP_CLAMP);
            free(buf);
        }
    }
    const int bucket_h = glass_h > 1.0 ? (int)lround(glass_h) : 0;
    if (bucket_h > 0 && (cache->scan_mul == R_MATERIAL_NONE || cache->amber_add == R_MATERIAL_NONE ||
                         abs(cache->scan_glass_h - bucket_h) > 8)) {
        const int tex_h = bucket_h < 64 ? 64 : (bucket_h > 1024 ? 1024 : bucket_h);
        uint8_t *mul_buf = malloc((size_t)tex_h * 4u);
        if (mul_buf) {
            UI_LayoutScanMulRgba(mul_buf, tex_h, (double)bucket_h);
            cache->scan_mul = register_procedural_material(1, (uint32_t)tex_h, mul_buf, R_BLEND_MULTIPLY, R_WRAP_CLAMP);
            free(mul_buf);
        }
        enum { kAmberW = 32 };
        uint8_t *add_buf = malloc((size_t)kAmberW * (size_t)tex_h * 4u);
        if (add_buf) {
            UI_LayoutAmberAddRgba(add_buf, kAmberW, tex_h, (double)bucket_h);
            cache->amber_add =
                register_procedural_material(kAmberW, (uint32_t)tex_h, add_buf, R_BLEND_ADDITIVE, R_WRAP_CLAMP);
            free(add_buf);
        }
        cache->scan_glass_h = bucket_h;
    }
}

static R_MaterialHandle ensure_flat_material(R_Present *present) {
    if (present->flat == R_MATERIAL_NONE) {
        R_MaterialDef def = R_MaterialDefault(R_TEXTURE_NONE);
        def.state.depth_test = false;
        def.state.depth_write = false;
        def.state.blend_mode = R_BLEND_ALPHA;
        present->flat = R_RegisterMaterial(&def);
    }
    return present->flat;
}

/* The handle and material of a native texture's rectangle, from the slot of its id when the registry is still of the epoch
 * the slot was made in. */
static bool texture_material(R_Present *present, uint32_t id, const R_Texture *texture, bool linear,
                             R_MaterialHandle *material) {
    const uint64_t epoch = R_RegistryEpoch() + 1u;
    TextureSlot *slot = NULL;
    if (id < R_TEXTURE_STORE_MAX_ID) {
        if (id >= present->texture_capacity) {
            size_t grown = present->texture_capacity ? present->texture_capacity : 256;
            while (grown <= id)
                grown *= 2;
            TextureSlot *bigger = realloc(present->textures, grown * sizeof *bigger);
            if (bigger) {
                memset(bigger + present->texture_capacity, 0, (grown - present->texture_capacity) * sizeof *bigger);
                present->textures = bigger;
                present->texture_capacity = grown;
            }
        }
        if (id < present->texture_capacity)
            slot = &present->textures[id];
    }
    if (slot && slot->epoch == epoch && slot->linear == linear && slot->material != R_MATERIAL_NONE) {
        *material = slot->material;
        return true;
    }
    const R_TextureHandle handle = slot && slot->epoch == epoch && slot->texture != R_TEXTURE_NONE
                                       ? slot->texture
                                       : R_RegisterTexture(texture->width, texture->height, texture->rgba8);
    R_MaterialHandle made = R_MATERIAL_NONE;
    if (handle != R_TEXTURE_NONE) {
        R_MaterialDef def = R_MaterialDefault(handle);
        def.state.depth_test = false;
        def.state.depth_write = false;
        def.state.blend_mode = R_BLEND_ALPHA;
        def.state.sampler.wrap_u = def.state.sampler.wrap_v = R_WRAP_CLAMP;
        def.state.sampler.filter = linear ? R_FILTER_LINEAR : R_FILTER_NEAREST;
        made = R_RegisterMaterial(&def);
    }
    if (slot)
        *slot = (TextureSlot){epoch, handle, made, linear};
    *material = made;
    return made != R_MATERIAL_NONE;
}

static R_Draw *make_rect_quad(FrameDraws *frame, R_MaterialHandle material, float x0, float y0, float x1, float y1,
                                    float u0, float v0, float u1, float v1, const float color[4], float target_w,
                                    float target_h) {
    if (material == R_MATERIAL_NONE || !(x1 > x0) || !(y1 > y0))
        return NULL;
    R_MaterialDef def;
    if (!R_MaterialFromHandle(material, &def))
        return NULL;
    const R_Texture *tex = def.texture == R_TEXTURE_NONE ? NULL : R_TextureFromHandle(def.texture);
    const float tw = tex ? (float)tex->width : 1.0f;
    const float th = tex ? (float)tex->height : 1.0f;
    R_Quad q;
    memset(&q, 0, sizeof q);
    q.x = x0;
    q.y = y0;
    q.width = R_PlaceSpan(x0, x1);
    q.height = R_PlaceSpan(y0, y1);
    q.src_x = u0 * tw;
    q.src_y = v0 * th;
    q.src_width = (u1 - u0) * tw;
    q.src_height = (v1 - v0) * th;
    memcpy(q.color, color, sizeof q.color);
    return R_DrawFromQuadsInto(frame_alloc(frame, R_DrawQuadsBytes(1)), &q, 1, material, target_w, target_h,
                                     NULL);
}

void R_PresentSetFilter(R_Present *present, R_PresentDrawFilter filter, void *user) {
    if (!present)
        return;
    present->filter = filter;
    present->filter_user = user;
}

static void destroy_frame(FrameDraws *f);

R_Present *R_PresentOpen(const R_PresentBackend *backend) {
    if (!backend || !backend->render || !backend->update_resources)
        return NULL;
    R_Present *present = calloc(1, sizeof *present);
    if (!present)
        return NULL;
    present->backend = *backend;
    present->flat = R_MATERIAL_NONE;
    present->shade.epoch = UINT64_MAX;
    present->shade.backdrop = R_MATERIAL_NONE;
    present->shade.scan_mul = R_MATERIAL_NONE;
    present->shade.amber_add = R_MATERIAL_NONE;
    present->shade.medallion = R_MATERIAL_NONE;
    present->shade.band_title = R_MATERIAL_NONE;
    present->shade.band_footer = R_MATERIAL_NONE;
    return present;
}

void R_PresentClose(R_Present *present) {
    if (!present)
        return;
    R_BuildRelease(&present->build);
    destroy_frame(&present->frame);
    R_Free(&present->commands);
    free(present->textures);
    R_ConsoleClose(present->console);
    UI_SceneClose(present->ui_scene);
    UI_SceneClose(present->ui_layers);
    free(present);
}

/* Whether the area (x, y, width, height) reaches every edge of a ref_w by ref_h space, give or take a few pixels. */
static bool area_covers_ref(float x, float y, float width, float height, float ref_w, float ref_h) {
    const float slack = 4.0f;
    return x <= slack && y <= slack && x + width >= ref_w - slack && y + height >= ref_h - slack;
}

bool R_PresentIsPreview(const R_Draw *draw, const R_ListPlace *place) {
    if (!draw || !place || draw->vertex_count == 0 || !(draw->viewport.enabled || draw->scissor.enabled) ||
        place->panel_slot >= 0 || place->panel_known)
        return false;
    if (!(draw->ref_width > 0.0f && draw->ref_height > 0.0f))
        return true; /* in surface pixels: there is no whole to compare with, so a clipped draw is a preview */
    /* The world of a one player match is drawn through the whole view, so a viewport and a scissor that reach every edge
     * make it no preview. A menu preview is clipped to its bay by one of them. */
    const bool viewport_whole = !draw->viewport.enabled || area_covers_ref(draw->viewport.x, draw->viewport.y,
                                                                           draw->viewport.width, draw->viewport.height,
                                                                           draw->ref_width, draw->ref_height);
    const bool scissor_whole = !draw->scissor.enabled || area_covers_ref((float)draw->scissor.x, (float)draw->scissor.y,
                                                                         (float)draw->scissor.width,
                                                                         (float)draw->scissor.height, draw->ref_width,
                                                                         draw->ref_height);
    return !(viewport_whole && scissor_whole);
}

bool R_PresentCoversTarget(const float rect[4], float target_w, float target_h) {
    return rect[0] <= 0.5f && rect[1] <= 0.5f && rect[2] >= target_w - 0.5f && rect[3] >= target_h - 0.5f;
}

bool R_PresentPreviewsAfterBackdrop(const R_Draw **draws, size_t count, size_t backdrop_end) {
    if (!draws || backdrop_end == 0 || backdrop_end > count)
        return true;
    size_t previews = 0;
    for (size_t i = 0; i < backdrop_end; ++i)
        previews += draws[i]->fit_frame;
    if (previews == 0)
        return true;
    const R_Draw **moved = malloc(backdrop_end * sizeof *moved);
    if (!moved)
        return false;
    size_t kept = 0, at = 0;
    for (size_t i = 0; i < backdrop_end; ++i) {
        if (draws[i]->fit_frame)
            moved[backdrop_end - previews + at++] = draws[i];
        else
            moved[kept++] = draws[i];
    }
    memcpy(draws, moved, backdrop_end * sizeof *moved);
    free(moved);
    return true;
}

static bool grow(void **array, size_t *capacity, size_t count, size_t element) {
    if (count < *capacity)
        return true;
    const size_t grown = *capacity ? *capacity * 2 : 64;
    if (grown < *capacity || grown > SIZE_MAX / element)
        return false;
    void *bigger = realloc(*array, grown * element);
    if (!bigger)
        return false;
    *array = bigger;
    *capacity = grown;
    return true;
}

static bool add_draw(FrameDraws *f, const R_Draw *draw) {
    if (!grow((void **)&f->draws, &f->capacity, f->count, sizeof *f->draws))
        return false;
    f->draws[f->count++] = draw;
    return true;
}

static bool add_owned(FrameDraws *f, R_Draw *draw) {
    if (!grow((void **)&f->owned, &f->owned_capacity, f->owned_count, sizeof *f->owned)) {
        R_DrawFree(draw);
        return false;
    }
    f->owned[f->owned_count++] = draw;
    return add_draw(f, draw);
}

/* A stored draw the frame holds until it is drawn. False (the caller puts it back) when memory ran out. */
static bool add_held(FrameDraws *f, uint64_t id, const R_Draw *draw) {
    if (!grow((void **)&f->held, &f->held_capacity, f->held_count, sizeof *f->held) || !add_draw(f, draw))
        return false;
    f->held[f->held_count++] = id;
    return true;
}

/* The frame's dynamic lights as the lit native draws read them, packed as the interpreter packs them: the world lights in
 * their order and the viewmodel lights after them, so a pass that is not the weapon pass takes the first
 * world_light_count. A frame with no lights, or with lighting off, is an empty set: lit draws still draw, shaded by their
 * own vertex lighting. Pure data from the frame's light sidecar, so frame rate and resolution never enter. */
typedef struct {
    R_LightSet set;
    R_PointLight lights[R_MAX_DYNAMIC_LIGHTS];
    R_ShadowCaster casters[R_MAX_SHADOW_CASTERS];
} FrameLights;

static void frame_lights_fill(FrameLights *out) {
    R_LightFrame lf;
    memset(out, 0, sizeof *out);
    memset(&lf, 0, sizeof lf);
    R_LightsSnapshot(&lf);
    size_t at = 0, world = 0;
    if (lf.enabled && lf.count > 0) {
        const size_t count = lf.count < R_MAX_DYNAMIC_LIGHTS ? (size_t)lf.count : (size_t)R_MAX_DYNAMIC_LIGHTS;
        for (int pass = 0; pass < 2; ++pass) {
            for (size_t i = 0; i < count; ++i) {
                const R_DynamicLight *light = &lf.lights[i];
                if (((light->flags & R_LIGHT_VIEWMODEL) != 0) != (pass == 1))
                    continue;
                R_PointLight *p = &out->lights[at++];
                memcpy(p->position, light->pos, sizeof p->position);
                p->inv_radius = 1.0f / (light->radius > 1.0f ? light->radius : 1.0f);
                memcpy(p->color, light->color, sizeof p->color);
                p->intensity = light->intensity;
                p->falloff = light->falloff > 0.0f ? light->falloff : R_LIGHT_FALLOFF_DEFAULT;
                /* 1 casts a shadow, plus 2 for a gun flash (a viewmodel light of the muzzle kind). */
                p->shadow = ((light->flags & R_LIGHT_SHADOW) ? 1.0f : 0.0f) +
                            ((light->flags & (R_LIGHT_VIEWMODEL | R_LIGHT_MUZZLE)) ==
                                     (R_LIGHT_VIEWMODEL | R_LIGHT_MUZZLE)
                                 ? 2.0f
                                 : 0.0f);
                p->wrap = light->wrap;
                p->spec_scale = light->spec_scale;
            }
            if (pass == 0)
                world = at;
        }
    }
    out->set.lights = out->lights;
    out->set.light_count = at;
    out->set.world_light_count = world;
    size_t casters = 0;
    if (lf.enabled && lf.caster_count > 0) {
        casters = lf.caster_count < R_MAX_SHADOW_CASTERS ? (size_t)lf.caster_count : (size_t)R_MAX_SHADOW_CASTERS;
        for (size_t i = 0; i < casters; ++i) {
            out->casters[i] = lf.casters[i];
        }
    }
    out->set.casters = out->casters;
    out->set.caster_count = casters;
    memcpy(out->set.camera, lf.camera_pos, sizeof out->set.camera);
}

/* Ends the frame: the held draws go back and the draws it made are dropped. The arrays and the arena stay for the next. */
static void release_frame(FrameDraws *f) {
    for (size_t i = 0; i < f->held_count; ++i)
        R_RenderDrawPut(f->held[i]);
    for (size_t i = 0; i < f->owned_count; ++i)
        R_DrawFree(f->owned[i]);
    f->count = f->owned_count = f->held_count = 0;
    f->chunk_at = f->chunk_used = 0;
}

static void destroy_frame(FrameDraws *f) {
    release_frame(f);
    for (size_t i = 0; i < f->chunk_count; ++i)
        free(f->chunks[i].base);
    free((void *)f->draws);
    free(f->owned);
    free(f->held);
    free(f->chunks);
    memset(f, 0, sizeof *f);
}


static bool console_sink(void *user, R_Draw *draw) { return add_owned(user, draw); }

static bool emit_obsidian_backdrop(R_Present *present, FrameDraws *frame, float target_w, float target_h,
                                   bool *emitted) {
    if (*emitted || present->shade.backdrop == R_MATERIAL_NONE)
        return true;
    static const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    R_Draw *bg = make_rect_quad(frame, present->shade.backdrop, 0.0f, 0.0f, target_w, target_h, 0.0f, 0.0f, 1.0f,
                                      1.0f, white, target_w, target_h);
    if (!bg)
        return false;
    *emitted = true;
    return add_draw(frame, bg);
}

static bool emit_glass_fx(R_Present *present, FrameDraws *frame, const MenuLayout *layout, bool *emitted) {
    if (*emitted)
        return true;
    *emitted = true;
    /* The nine rect page has no glass of its own: its stone is the page, with no scanline glass over it. */
    if (layout->screen_kind == SCREEN_CONTAINER_NINE_PAGE)
        return true;
    const float *g = layout->glass_fill;
    const float tw = layout->target_w, th = layout->target_h;
    static const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    if (present->shade.scan_mul != R_MATERIAL_NONE) {
        R_Draw *mul = make_rect_quad(frame, present->shade.scan_mul, g[0], g[1], g[2], g[3], 0.0f, 0.0f, 1.0f,
                                           1.0f, white, tw, th);
        if (!mul || !add_draw(frame, mul))
            return false;
    }
    if (present->shade.amber_add != R_MATERIAL_NONE) {
        R_Draw *add = make_rect_quad(frame, present->shade.amber_add, g[0], g[1], g[2], g[3], 0.0f, 0.0f, 1.0f,
                                           1.0f, white, tw, th);
        if (!add || !add_draw(frame, add))
            return false;
    }
    if (UI_MenuPresentation().owner == RAIL_OWNER_CHARACTER_SELECT && !layout->container.portrait) {
        /* Continue the three original columns at the rail scale, cutting partial cells at both rails. */
        const float pitch = (layout->left_rail[3] - layout->left_rail[1]) * 30.0f / (float)RAIL_ART_H;
        float u[2];
        if (!UI_GlassTiles(layout, pitch, u))
            return false;
        const float mid = (layout->glass[0] + layout->glass[2]) * 0.5f;
        for (int i = 0; i < 2; ++i) {
            const float a = i ? 2.0f : u[0], b = i ? u[1] : -1.0f;
            if (b <= a)
                continue;
            R_Draw *grid = make_rect_quad(frame, present->shade.grid, mid + (a - 0.5f) * pitch, g[1],
                                          mid + (b - 0.5f) * pitch, g[3], a, -0.25f, b,
                                          (g[3] - g[1]) / pitch - 0.25f, white, tw, th);
            if (!grid || !add_draw(frame, grid))
                return false;
        }
    }
    /* The black bands behind the header and footer text of a split rail page, over the glass and under its text. */
    const struct {
        R_MaterialHandle material;
        const float *rect;
    } bands[2] = {{present->shade.band_title, layout->title_band}, {present->shade.band_footer, layout->footer_band}};
    for (int i = 0; i < 2; ++i) {
        const float *b = bands[i].rect;
        if (bands[i].material == R_MATERIAL_NONE || !(b[2] > b[0] && b[3] > b[1]))
            continue;
        R_Draw *band = make_rect_quad(frame, bands[i].material, b[0], b[1], b[2], b[3], 0.0f, 0.0f, 1.0f, 1.0f,
                                            white, tw, th);
        if (!band || !add_draw(frame, band))
            return false;
    }
    return true;
}

static bool emit_rail_fx(R_Present *present, FrameDraws *frame, const MenuLayout *layout) {
    if (layout->screen_kind != SCREEN_CONTAINER_SPLIT_RAIL &&
        layout->screen_kind != SCREEN_CONTAINER_THREE_COLUMN)
        return true;
    const float tw = layout->target_w, th = layout->target_h;
    const double t_sec = wall_seconds();
    const float pulse = (float)shade_pulse(t_sec);
    if (layout->container.portrait) {
        const float *bar = layout->medallion_bar;
        if (bar[2] > bar[0] && bar[3] > bar[1]) {
            bool drew_rom_bar = false;
            const uint32_t bar_tex_id = UI_MedallionBarTexture();
            R_Texture bar_tex;
            if (bar_tex_id != 0 && R_TextureStoreGet(bar_tex_id, &bar_tex)) {
                const R_TextureHandle h = R_RegisterTexture(bar_tex.width, bar_tex.height, bar_tex.rgba8);
                if (h != R_TEXTURE_NONE) {
                    R_MaterialDef def = R_MaterialDefault(h);
                    def.state.depth_test = false;
                    def.state.depth_write = false;
                    def.state.blend_mode = R_BLEND_ALPHA;
                    def.state.sampler.wrap_u = def.state.sampler.wrap_v = R_WRAP_CLAMP;
                    def.state.sampler.filter = R_FILTER_LINEAR;
                    const R_MaterialHandle mat = R_RegisterMaterial(&def);
                    static const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
                    R_Draw *img = make_rect_quad(frame, mat, bar[0], bar[1], bar[2], bar[3], 0.0f, 0.0f, 1.0f,
                                                       1.0f, white, tw, th);
                    if (img) {
                        if (!add_draw(frame, img))
                            return false;
                        drew_rom_bar = true;
                    }
                }
            }
            if (!drew_rom_bar) {
                const R_MaterialHandle flat = ensure_flat_material(present);
                if (flat != R_MATERIAL_NONE) {
                    static const float steel[4] = {0.11f, 0.12f, 0.14f, 0.96f};
                    R_Draw *body = make_rect_quad(frame, flat, bar[0], bar[1], bar[2], bar[3], 0.0f, 0.0f, 1.0f,
                                                        1.0f, steel, tw, th);
                    if (body && !add_draw(frame, body))
                        return false;
                }
            }
            if (present->shade.medallion != R_MATERIAL_NONE) {
                const float r = (bar[3] - bar[1]) * 0.42f;
                const float cx = drew_rom_bar ? (bar[0] + (bar[2] - bar[0]) * DESIGN_BAR_SOCKET_X)
                                              : (bar[0] + bar[2]) * 0.5f;
                const float cy = (bar[1] + bar[3]) * 0.5f;
                const float glow[4] = {pulse * 0.50f, pulse * 0.50f, pulse * 0.50f, 1.0f};
                R_Draw *med = make_rect_quad(frame, present->shade.medallion, cx - r, cy - r, cx + r, cy + r,
                                                   0.0f, 0.0f, 1.0f, 1.0f, glow, tw, th);
                if (med && !add_draw(frame, med))
                    return false;
            }
        }
        return true;
    }
    /* Landscape: the breathing medallion pulse. The steel rails stay as the cartridge's art. */
    if (present->shade.medallion != R_MATERIAL_NONE) {
        const ContainerMedallion meds[2] = {layout->container.medallion, layout->container.right_medallion};
        const float glow[4] = {pulse * 0.42f, pulse * 0.42f, pulse * 0.42f, 1.0f};
        for (int i = 0; i < 2; ++i) {
            if (!(meds[i].r > 0.0))
                continue;
            const float cx = (float)(meds[i].cx * tw);
            const float cy = (float)(meds[i].cy * th);
            const float rr = (float)(meds[i].r * tw) * 1.45f;
            R_Draw *mg = make_rect_quad(frame, present->shade.medallion, cx - rr, cy - rr, cx + rr, cy + rr,
                                              0.0f, 0.0f, 1.0f, 1.0f, glow, tw, th);
            if (mg && !add_draw(frame, mg))
                return false;
        }
    }
    return true;
}

static bool preview_apply_container_box(R_Draw *draw, const MenuLayout *layout, unsigned *occupied) {
    if (!draw || !layout || !layout->active || !(draw->ref_width > 0.0f) || !(draw->ref_height > 0.0f))
        return false;
    float clip[4];
    if (draw->scissor.enabled && draw->scissor.width > 0 && draw->scissor.height > 0) {
        clip[0] = (float)draw->scissor.x;
        clip[1] = (float)draw->scissor.y;
        clip[2] = (float)draw->scissor.width;
        clip[3] = (float)draw->scissor.height;
    } else if (draw->viewport.enabled && draw->viewport.width > 0.0f && draw->viewport.height > 0.0f) {
        clip[0] = draw->viewport.x;
        clip[1] = draw->viewport.y;
        clip[2] = draw->viewport.width;
        clip[3] = draw->viewport.height;
    } else {
        return false;
    }
    float fb[4];
    if (!UI_LayoutPreviewFrameBox(layout, draw->ref_width, draw->ref_height, clip, fb))
        return false;
    const float cx = (clip[0] + clip[2] * 0.5f) / draw->ref_width;
    const float cy = (clip[1] + clip[3] * 0.5f) / draw->ref_height;
    if (cx < layout->src_left[2] || cx > layout->src_right[0])
        *occupied |= 1u << ((cx > layout->src_right[0] ? 1u : 0u) + (cy >= 0.5f ? 2u : 0u));
    draw->has_frame_box = true;
    memcpy(draw->frame_box, fb, sizeof fb);
    /* The Trial Catalog's bust is held strictly inside its bay's inner bezel: the scissor takes the bezel's rect in. */
    if (UI_MenuPresentation().owner == RAIL_OWNER_TRIAL_CATALOG && !layout->container.portrait &&
        (clip[0] + clip[2] * 0.5f) / draw->ref_width < layout->src_left[2]) {
        draw->has_scissor_limit = true;
        rail_plate_bust_limit(layout->left_rail, draw->scissor_limit);
    }
    return true;
}

/* Moves the last count draws of the frame to index at, keeping their order and every other draw's. */
static void move_last_to(FrameDraws *f, size_t at, size_t count) {
    if (count == 0 || count > f->count || at > f->count - count)
        return;
    const R_Draw *moved[4];
    if (count > sizeof moved / sizeof *moved)
        return;
    memcpy(moved, f->draws + (f->count - count), count * sizeof *moved);
    memmove(f->draws + at + count, f->draws + at, (f->count - count - at) * sizeof *moved);
    memcpy(f->draws + at, moved, count * sizeof *moved);
}

/* The Controller Pak page's centre well: one dark scanline panel over the whole inner rect of the silver frame, laid down
 * after the rock and before the frame and words. It replaces the split wood strips and both side shadows. */
static bool emit_pak_well(R_Present *present, FrameDraws *frame, const MenuLayout *layout, size_t at) {
    float well[4];
    if (!UI_LayoutPakWell(layout, well) || !(well[2] > well[0]) || !(well[3] > well[1]))
        return true;
    const size_t before = frame->count;
    static const float wood[4] = {0.22f, 0.175f, 0.10f, 1.0f};
    static const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    const R_MaterialHandle flat = ensure_flat_material(present);
    R_Draw *base = make_rect_quad(frame, flat, well[0], well[1], well[2], well[3], 0.0f, 0.0f, 1.0f, 1.0f, wood,
                                        layout->target_w, layout->target_h);
    if (!base || !add_draw(frame, base))
        return false;
    if (present->shade.scan_mul != R_MATERIAL_NONE) {
        R_Draw *lines = make_rect_quad(frame, present->shade.scan_mul, well[0], well[1], well[2], well[3], 0.0f,
                                             0.0f, 1.0f, 1.0f, white, layout->target_w, layout->target_h);
        if (!lines || !add_draw(frame, lines))
            return false;
    }
    move_last_to(frame, at < before ? at : before, frame->count - before);
    return true;
}

/* What a game screen wears from the mod's theme: Character Select the full bleed scanlines, and the Trial Catalog and the
 * Pause Bay the loadout bay (the shared dark steel backdrop, the scanlines and the inset frame). The Trial Catalog's left
 * rail also takes the diagonal sidebar bevel. */
static int screen_layer_backdrop(int owner) {
    if (owner == RAIL_OWNER_CHARACTER_SELECT || owner == RAIL_OWNER_PLAYER_STATS)
        return UI_BACKDROP_SCANLINES;
    if (owner == RAIL_OWNER_TRIAL_CATALOG || owner == RAIL_OWNER_PAUSE_BAY)
        return UI_BACKDROP_LOADOUT;
    return UI_BACKDROP_NONE;
}

static bool emit_screen_layers(UI_SceneDraw **cache, FrameDraws *frame, const MenuLayout *layout, int part,
                               size_t *inserted) {
    const int owner = UI_MenuPresentation().owner;
    UI_Layers layers = {screen_layer_backdrop(owner), part, {0.0f, 0.0f, 0.0f, 0.0f}};
    if (inserted)
        *inserted = 0;
    if (layers.backdrop == UI_BACKDROP_NONE || layout->container.portrait)
        return true;
    if (owner == RAIL_OWNER_TRIAL_CATALOG && layout->left_rail[2] > layout->left_rail[0]) {
        memcpy(layers.sidebar, layout->left_rail, sizeof layers.sidebar);
    }
    if (!*cache)
        *cache = UI_SceneOpen();
    if (!*cache)
        return false;
    const size_t before = frame->count;
    int skipped = 0;
    const bool ok = UI_LayersEmit(*cache, &layers, layout->target_w, layout->target_h, console_sink,
                                          frame, &skipped);
    if (inserted)
        *inserted = frame->count - before;
    return ok && skipped == 0;
}

/* The metal plate over what the cartridge baked into the left rail art (rail_plate.h) and the prompt cap of the active
 * input device in the socket. A patch is taken out to whole pixels so no edge of the baked art shows past it. */
static bool emit_rail_plates(R_Present *present, FrameDraws *frame, const MenuLayout *layout, unsigned occupied) {
    RailPatch patches[RAIL_PLATE_PATCH_MAX + RAIL_CHARACTER_PATCH_MAX];
    static const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    if ((layout->screen_kind != SCREEN_CONTAINER_SPLIT_RAIL &&
         layout->screen_kind != SCREEN_CONTAINER_THREE_COLUMN) ||
        layout->container.portrait)
        return true;
    const int owner = UI_MenuPresentation().owner;
    int count = rail_plate_patches(owner, patches, RAIL_PLATE_PATCH_MAX);
    if (owner == RAIL_OWNER_PAUSE_BAY)
        count = rail_empty_bay(owner, patches);
    if (owner == RAIL_OWNER_CHARACTER_SELECT)
        count += rail_character_patches(occupied, patches + count);
    const bool keyboard = count > 0 && input_menu_family() == INPUT_FAMILY_KBM;
    for (int i = 0; i < count; ++i) {
        RailPlateQuad tiles[RAIL_PLATE_TILE_MAX];
        const float *rail = patches[i].rail == MWUI_RAIL_RIGHT ? layout->right_rail : layout->left_rail;
        float whole[4];
        if (!(rail[2] > rail[0]) || !(rail[3] > rail[1]))
            continue;
        if (patches[i].kind == RAIL_PATCH_SOCKET) {
            /* A keyboard recess covers the complete baked ring, including the corners of its bounding box. */
            float px[4];
            if (keyboard) {
                patches[i].rect[0] -= 1.5f;
                patches[i].rect[2] += 1.5f;
            }
            rail_plate_to_pixels(rail, patches[i].rect, px);
            const R_MaterialHandle socket = keyboard ? present->shade.keyboard : present->shade.disc;
            R_Draw *recess = make_rect_quad(frame, socket, px[0], px[1], px[2], px[3], 0.0f, 0.0f, 1.0f,
                                            1.0f, white, layout->target_w, layout->target_h);
            if (!recess || !add_draw(frame, recess))
                return false;
            continue;
        }
        uint32_t fill_rgb;
        if (rail_plate_fill_rgb(patches[i].kind, &fill_rgb)) {
            /* The empty space under the weapon slots is the dark recessed bay, one flat fill. */
            float px[4];
            const float color[4] = {(float)(fill_rgb >> 16 & 0xffu) / 255.0f, (float)(fill_rgb >> 8 & 0xffu) / 255.0f,
                                    (float)(fill_rgb & 0xffu) / 255.0f, 1.0f};
            const R_MaterialHandle flat = ensure_flat_material(present);
            rail_plate_to_pixels(rail, patches[i].rect, px);
            px[0] = floorf(px[0]);
            px[1] = floorf(px[1]);
            px[2] = ceilf(px[2]);
            px[3] = ceilf(px[3]);
            R_Draw *bay = make_rect_quad(frame, flat, px[0], px[1], px[2], px[3], 0.0f, 0.0f, 1.0f, 1.0f, color,
                                               layout->target_w, layout->target_h);
            if (!bay || !add_draw(frame, bay))
                return false;
            continue;
        }
        rail_plate_to_pixels(rail, patches[i].rect, whole);
        whole[0] = floorf(whole[0]);
        whole[1] = floorf(whole[1]);
        whole[2] = ceilf(whole[2]);
        whole[3] = ceilf(whole[3]);
        /* The tiles are cut in art units, so the whole pixel rect is taken back to art units for them. */
        const float w = (rail[2] - rail[0]) / (float)RAIL_ART_W, h = (rail[3] - rail[1]) / (float)RAIL_ART_H;
        const float cover[4] = {(whole[0] - rail[0]) / w, (whole[1] - rail[1]) / h, (whole[2] - rail[0]) / w,
                                (whole[3] - rail[1]) / h};
        const int n = rail_plate_tiles(cover, tiles, RAIL_PLATE_TILE_MAX);
        for (int t = 0; t < n; ++t) {
            float px[4];
            rail_plate_to_pixels(rail, tiles[t].rect, px);
            R_Draw *quad = make_rect_quad(frame, present->shade.plate, px[0], px[1], px[2], px[3],
                                                tiles[t].uv[0], tiles[t].uv[1], tiles[t].uv[2], tiles[t].uv[3], white,
                                                layout->target_w, layout->target_h);
            if (!quad || !add_draw(frame, quad))
                return false;
        }
    }
    if (count > 0 && patches[0].kind == RAIL_PATCH_SOCKET) {
        SteelCap cap;
        char key[48];
        int cap_w, cap_h;
        /* The input layer is linked into the game and not into every renderer test: weak, so the presenter pulls none of it
         * in, and a binary without it shows the cap of the menu's device family. */
        if (input_menu_prompt_cap)
            input_menu_prompt_cap(RAIL_SOCKET_GLYPH, &cap, NULL);
        else
            rail_plate_socket_cap(input_menu_family(), &cap);
        snprintf(key, sizeof key, "%s|%s", cap.icon, cap.code);
        if (present->shade.socket_cap == R_MATERIAL_NONE || strcmp(present->shade.socket_key, key) != 0) {
            enum { kScale = 4 };
            int cw, ch;
            steel_cap_size(&cap, &cw, &ch);
            if (cw > STEEL_CAP_MAX_W)
                cw = STEEL_CAP_MAX_W;
            uint8_t *buf = calloc((size_t)cw * kScale * (size_t)ch * kScale, 4u);
            present->shade.socket_cap = R_MATERIAL_NONE;
            if (buf) {
                steel_cap_render(&cap, buf, cw * kScale, kScale);
                present->shade.socket_cap = register_procedural_material((uint32_t)(cw * kScale), (uint32_t)(ch * kScale),
                                                                         buf, R_BLEND_ALPHA, R_WRAP_CLAMP);
                free(buf);
            }
            snprintf(present->shade.socket_key, sizeof present->shade.socket_key, "%s", key);
        }
        steel_cap_size(&cap, &cap_w, &cap_h);
        for (int i = 0; i < count && present->shade.socket_cap != R_MATERIAL_NONE; ++i) {
            if (patches[i].kind != RAIL_PATCH_SOCKET)
                continue;
            const float *rail = patches[i].rail == MWUI_RAIL_RIGHT ? layout->right_rail : layout->left_rail;
            float art[4], px[4];
            if (!(rail[2] > rail[0]) || !(rail[3] > rail[1]))
                continue;
            rail_plate_cap_rect(patches[i].rail, cap_w, cap_h, art);
            rail_plate_to_pixels(rail, art, px);
            R_Draw *quad = make_rect_quad(frame, present->shade.socket_cap, px[0], px[1], px[2], px[3], 0.0f, 0.0f,
                                                1.0f, 1.0f, white, layout->target_w, layout->target_h);
            if (quad && !add_draw(frame, quad))
                return false;
        }
    }
    return true;
}

bool R_PresentList(R_Present *present, const R_List *list_in, bool list_ok, uint32_t target_width,
                              uint32_t target_height, const float clear[4], R_PresentStats *stats) {
    R_PresentStats none;
    if (!stats)
        stats = &none;
    memset(stats, 0, sizeof *stats);
    if (!present || !list_in || !target_width || !target_height)
        return false;
    /* The registry may have been cleared since the last frame, so the fill material is looked up again (it is shared by
     * content, so this costs one lookup). */
    present->flat = R_MATERIAL_NONE;
    MenuLayout menu_layout;
    const bool use_container = UI_LayoutSolve(&menu_layout, UI_MenuContainerKind(),
                                                      (float)target_width, (float)target_height);
    if (use_container && menu_layout.screen_kind != SCREEN_CONTAINER_NINE_PAGE)
        layout_sources_from_list(&menu_layout, list_in);
    if (use_container)
        menu_shade_sync(&present->shade, (double)(menu_layout.glass[3] - menu_layout.glass[1]));
    const R_List list = *list_in; /* a view of the caller's items: they are not freed here */
    FrameDraws frame = present->frame; /* the arrays and arena of the last frame, empty, handed back at the end */
    bool ok = list_ok;
    bool emitted_obsidian = false;
    const bool pak = use_container && menu_layout.screen_kind == SCREEN_CONTAINER_NINE_PAGE &&
                     UI_MenuPresentation().owner == PAK_PAGE_OWNER;
    unsigned occupied = 0;
    bool emitted_glass_fx = false;
    size_t backdrop_end = 0; /* the draws up to and including the first rectangle that covers the whole target or glass */
    stats->items = list.count;
    for (size_t i = 0; ok && i < list.count; ++i) {
        const R_ListItem *item = &list.items[i];
        if (item->kind == R_LIST_DRAW) {
            const R_Draw *draw = R_RenderDrawAcquire(item->draw);
            if (!draw) {
                stats->skipped_missing++;
                continue;
            }
            /* The sky fan needs the guest's own matrices, which the pass builder refuses, so it waits for its own
             * extraction. A lit draw reads the frame's lights, which are set before the passes are built. */
            if (draw->use_guest_matrices) {
                R_RenderDrawPut(item->draw);
                stats->skipped_unsupported++;
                continue;
            }
            /* A 2D quad draw (a glyph) lands where the Container layout or HUD/panel/zoom spans put it. */
            R_Draw *placed = place_quad_draw(&frame, draw, &item->place, use_container ? &menu_layout : NULL,
                                                   (float)target_width, (float)target_height);
            if (placed) {
                if (use_container && !emitted_obsidian) {
                    ok = emit_obsidian_backdrop(present, &frame, (float)target_width, (float)target_height,
                                                &emitted_obsidian);
                    if (ok && backdrop_end == 0)
                        backdrop_end = frame.count;
                }
                R_RenderDrawPut(item->draw);
                stats->draws++;
                if (ok)
                    ok = add_draw(&frame, placed);
                continue;
            }
            /* The filter may stand a changed copy in for the draw (the matrices of a picture between two ticks). The copy
             * borrows the stored draw's vertices, so the stored draw stays held until the frame is released. The filter
             * owns the copy's memory, so the frame never frees it. */
            R_Draw *standin = present->filter ? present->filter(present->filter_user, draw) : NULL;
            /* A mesh draw through a partial viewport or scissor and no split screen panel is a menu's 3D preview (the
             * Character Select, Trial Catalog, and Pause bay previews). Under the Container layout it maps directly
             * into its solved rail bay; outside a Container it maps into the centred 4:3 frame. */
            const bool preview = item->place.hud_anchor == 0 && R_PresentIsPreview(draw, &item->place);
            if (preview && !standin) {
                const size_t framed_bytes = R_DrawCloneBytes(draw);
                R_Draw *framed = framed_bytes ? R_DrawCloneInto(frame_alloc(&frame, framed_bytes), draw) : NULL;
                if (!framed) {
                    R_RenderDrawPut(item->draw);
                    ok = false;
                    break;
                }
                framed->fit_frame = true;
                if (use_container)
                    preview_apply_container_box(framed, &menu_layout, &occupied);
                R_RenderDrawPut(item->draw);
                stats->draws++;
                ok = add_draw(&frame, framed);
                continue;
            }
            R_Draw *hud = place_hud_mesh(&frame, standin ? standin : draw, &item->place, (float)target_width,
                                               (float)target_height);
            if (hud) { /* a copy of its own: the stored draw is let go */
                R_RenderDrawPut(item->draw);
                stats->draws++;
                ok = add_draw(&frame, hud);
                continue;
            }
            if (standin) {
                standin->fit_frame = preview;
                if (preview && use_container)
                    preview_apply_container_box(standin, &menu_layout, &occupied);
                if (!grow((void **)&frame.held, &frame.held_capacity, frame.held_count, sizeof *frame.held)) {
                    R_RenderDrawPut(item->draw);
                    ok = false;
                    break;
                }
                frame.held[frame.held_count++] = item->draw;
                stats->draws++;
                ok = add_draw(&frame, standin);
                continue;
            }
            if (!add_held(&frame, item->draw, draw)) {
                R_RenderDrawPut(item->draw);
                ok = false;
                break;
            }
            stats->draws++;
        } else if (item->kind == R_LIST_DEPTH_CLEAR) {
            R_Draw *marker = frame_alloc(&frame, sizeof *marker);
            if (!marker) {
                ok = false;
                break;
            }
            R_DrawInit(marker);
            marker->depth_clear = true;
            stats->depth_clears++;
            ok = add_draw(&frame, marker);
        } else if (item->kind == R_LIST_FILL) {
            const R_MaterialHandle flat = ensure_flat_material(present);
            R_Quad quad;
            memset(&quad, 0, sizeof quad);
            quad.x = (float)item->left;
            quad.y = (float)item->top;
            quad.width = (float)(item->right - item->left);
            quad.height = (float)(item->bottom - item->top);
            quad.color[0] = (float)item->r / 255.0f;
            quad.color[1] = (float)item->g / 255.0f;
            quad.color[2] = (float)item->b / 255.0f;
            quad.color[3] = (float)item->a / 255.0f;
            float rect[4] = {quad.x, quad.y, quad.x + quad.width, quad.y + quad.height};
            const bool placed = use_container
                                    ? UI_LayoutPlace2d(&menu_layout, MENU_ROLE_NONE, false,
                                                                R_PlaceFillRefWidth(&item->place),
                                                                R_PlaceFillRefHeight(&item->place), rect, NULL)
                                    : place_rect(&item->place, true, (float)target_width, (float)target_height, rect, NULL);
            if (!placed) {
                stats->skipped_missing++;
                continue;
            }
            if (use_container && !emitted_obsidian) {
                ok = emit_obsidian_backdrop(present, &frame, (float)target_width, (float)target_height, &emitted_obsidian);
                if (!ok)
                    break;
                if (backdrop_end == 0)
                    backdrop_end = frame.count;
            }
            quad.x = rect[0];
            quad.y = rect[1];
            quad.width = R_PlaceSpan(rect[0], rect[2]);
            quad.height = R_PlaceSpan(rect[1], rect[3]);
            R_Draw *draw = flat == R_MATERIAL_NONE || quad.width <= 0.0f || quad.height <= 0.0f
                                     ? NULL
                                     : R_DrawFromQuadsInto(frame_alloc(&frame, R_DrawQuadsBytes(1)), &quad, 1,
                                                                 flat, (float)target_width, (float)target_height, NULL);
            if (!draw) {
                stats->skipped_missing++;
                continue;
            }
            stats->fills++;
            ok = add_draw(&frame, draw);
        } else if (item->kind == R_LIST_TEXRECT) {
            R_Texture texture;
            if (!R_TextureStoreGet(item->rect.texture, &texture)) {
                stats->skipped_missing++;
                continue;
            }
            R_MaterialHandle material = R_MATERIAL_NONE;
            (void)texture_material(present, item->rect.texture, &texture, UI_FilterLinear(), &material);
            R_Quad quad;
            memset(&quad, 0, sizeof quad);
            /* The rectangle is in quarter pixels, the texture start in texels with 5 fraction bits and the step per
             * pixel with 10, as the RDP holds them. */
            quad.x = (float)item->rect.left / R_PRESENT_QUARTERS;
            quad.y = (float)item->rect.top / R_PRESENT_QUARTERS;
            quad.width = (float)(item->rect.right - item->rect.left) / R_PRESENT_QUARTERS;
            quad.height = (float)(item->rect.bottom - item->rect.top) / R_PRESENT_QUARTERS;
            quad.src_x = (float)item->rect.s / R_PRESENT_TEXEL_UNITS;
            quad.src_y = (float)item->rect.t / R_PRESENT_TEXEL_UNITS;
            quad.src_width = quad.width * (float)item->rect.dsdx / R_PRESENT_STEP_UNITS;
            quad.src_height = quad.height * (float)item->rect.dtdy / R_PRESENT_STEP_UNITS;
            quad.color[0] = (float)(item->rect.rgba >> 24 & 0xffu) / 255.0f;
            quad.color[1] = (float)(item->rect.rgba >> 16 & 0xffu) / 255.0f;
            quad.color[2] = (float)(item->rect.rgba >> 8 & 0xffu) / 255.0f;
            quad.color[3] = (float)(item->rect.rgba & 0xffu) / 255.0f;
            float rect[4] = {quad.x, quad.y, quad.x + quad.width, quad.y + quad.height};
            float uv[4] = {quad.src_x, quad.src_y, quad.src_x + quad.src_width, quad.src_y + quad.src_height};
            if (pak && UI_PakWellStrip(rect))
                continue;
            const int role = (int)item->rect.role;
            const bool is_rock = use_container && (role == MENU_ROLE_ROCK || item->place.backdrop);
            const bool placed = use_container
                                    ? UI_LayoutPlace2d(&menu_layout, role, is_rock,
                                                                (float)R_REF_WIDTH,
                                                                (float)R_REF_HEIGHT, rect, uv)
                                    : place_rect(&item->place, false, (float)target_width, (float)target_height, rect, uv);
            if (!placed) {
                stats->skipped_missing++;
                continue;
            }
            if (use_container && !emitted_obsidian) {
                ok = emit_obsidian_backdrop(present, &frame, (float)target_width, (float)target_height, &emitted_obsidian);
                if (!ok)
                    break;
                if (backdrop_end == 0)
                    backdrop_end = frame.count;
            }
            if (is_rock && menu_layout.screen_kind != SCREEN_CONTAINER_NINE_PAGE) {
                /* Rev 4 amber CRT glass base tint (shade_amber_glass): exact rock * (0.52, 0.40, 0.22). */
                quad.color[0] *= 0.52f;
                quad.color[1] *= 0.40f;
                quad.color[2] *= 0.22f;
            }
            quad.x = rect[0];
            quad.y = rect[1];
            quad.width = R_PlaceSpan(rect[0], rect[2]);
            quad.height = R_PlaceSpan(rect[1], rect[3]);
            quad.src_x = uv[0];
            quad.src_y = uv[1];
            quad.src_width = uv[2] - uv[0];
            quad.src_height = uv[3] - uv[1];
            R_Draw *draw = material == R_MATERIAL_NONE || quad.width <= 0.0f || quad.height <= 0.0f
                                     ? NULL
                                     : R_DrawFromQuadsInto(frame_alloc(&frame, R_DrawQuadsBytes(1)), &quad, 1,
                                                                 material, (float)target_width, (float)target_height,
                                                                 NULL);
            if (!draw) {
                stats->skipped_missing++;
                continue;
            }
            stats->texrects++;
            ok = add_draw(&frame, draw);
            if (ok && is_rock) {
                ok = emit_glass_fx(present, &frame, &menu_layout, &emitted_glass_fx);
                if (ok)
                    backdrop_end = frame.count;
            } else if (ok && !use_container && backdrop_end == 0 &&
                       R_PresentCoversTarget(rect, (float)target_width, (float)target_height)) {
                backdrop_end = frame.count;
            }
        }
    }
    if (ok && use_container) { /* the loadout backdrop lies over the rock and its glass and under the rails */
        size_t under = 0;
        ok = emit_screen_layers(&present->ui_layers, &frame, &menu_layout, UI_LAYER_UNDER, &under);
        if (ok && under > 0) {
            move_last_to(&frame, backdrop_end, under);
            backdrop_end += under;
        }
    }
    if (ok && pak)
        ok = emit_pak_well(present, &frame, &menu_layout, backdrop_end);
    if (ok && use_container)
        ok = emit_rail_plates(present, &frame, &menu_layout, occupied);
    if (ok && use_container)
        ok = emit_rail_fx(present, &frame, &menu_layout);
    if (ok && use_container)
        ok = emit_screen_layers(&present->ui_layers, &frame, &menu_layout, UI_LAYER_OVER, NULL);
    if (ok && UI_SceneActive()) {
        if (!present->ui_scene)
            present->ui_scene = UI_SceneOpen();
        if (present->ui_scene) {
            int skipped = 0;
            ok = UI_SceneEmit(present->ui_scene, (float)target_width, (float)target_height, console_sink,
                                           &frame, &skipped);
        }
    }
    if (ok && !present->console)
        present->console = R_ConsoleOpen();
    if (ok && present->console)
        ok = R_ConsoleEmit(present->console, (float)target_width, (float)target_height, wall_seconds(),
                                      console_sink, &frame);
    /* A menu's 3D preview is written before the page, so the page's wallpaper would paint over it: it draws just after the
     * wallpaper instead, under the console frame and the rest of the page. */
    R_PresentPreviewsAfterBackdrop(frame.draws, frame.count, backdrop_end);
    bool drawn = false;
    FrameLights frame_lights;
    frame_lights_fill(&frame_lights);
    R_BuildSetLights(&present->build, &frame_lights.set);
    if (ok) {
        static const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        R_CommandList commands = present->commands;
        R_BeginKeep(&commands, clear ? clear : black); /* keeps the pass array of the last frame */
        if (frame.count == 0 || R_BuildPasses(&commands, &present->build, frame.draws, frame.count, target_width,
                                                    target_height, clear ? clear : black, R_TEXFILTER_HARDWARE)) {
            bool resources = true;
            if (frame.count != 0 && present->build.table_changed) {
                const R_Mesh mesh = R_BuildResources(&present->build);
                resources = present->backend.update_resources(present->backend.user, &mesh, present->build.first_new);
            }
            stats->passes = commands.pass_count;
            drawn = resources && present->backend.render(present->backend.user, &commands);
        }
        present->commands = commands; /* the pass array may have grown */
    }
    R_BuildSetLights(&present->build, NULL); /* the set lives on this stack frame */
    release_frame(&frame);
    present->frame = frame;
    return drawn;
}

bool R_PresentCapture(R_Present *present, const char *path) {
    return present && path && present->backend.capture && present->backend.capture(present->backend.user, path);
}
