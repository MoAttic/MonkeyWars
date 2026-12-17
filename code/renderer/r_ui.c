/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_ui.h"
#include <math.h>
#include <string.h>

static bool valid_image(const R_Texture *image) {
    return image && image->rgba8 && image->width && image->height &&
           image->width <= R_MAX_TEXTURE_SIZE && image->height <= R_MAX_TEXTURE_SIZE;
}

static bool valid_rgba(const float rgba[4]) {
    if (!rgba)
        return false;
    for (size_t i = 0; i < 4; ++i)
        if (!isfinite(rgba[i]) || rgba[i] < 0 || rgba[i] > 1)
            return false;
    return true;
}

static bool valid_paint(const R_UIPaint *paint) {
    if (!paint || paint->wrap_u > R_WRAP_MIRROR || paint->wrap_v > R_WRAP_MIRROR ||
        paint->filter > R_FILTER_LINEAR || paint->alpha_mode > R_ALPHA_BLEND ||
        !isfinite(paint->alpha_cutoff) || paint->alpha_cutoff < 0 || paint->alpha_cutoff > 1)
        return false;
    return valid_rgba(paint->rgba);
}

static bool valid_rect(R_UIRect rect) {
    return isfinite(rect.x) && isfinite(rect.y) && isfinite(rect.width) && isfinite(rect.height) &&
           rect.width > 0 && rect.height > 0 && isfinite(rect.x + rect.width) &&
           isfinite(rect.y + rect.height);
}

bool R_UIBegin(R_UIBuilder *builder, const R_UIBuffers *buffers, const R_Texture *images,
               size_t image_count, float viewport_width, float viewport_height) {
    if (!builder || !buffers || !isfinite(viewport_width) || !isfinite(viewport_height) ||
        viewport_width <= 0 || viewport_height <= 0 || !buffers->vertices ||
        buffers->vertex_capacity < 4 || buffers->vertex_capacity > R_MAX_VERTICES ||
        !buffers->indices || buffers->index_capacity < 6 ||
        buffers->index_capacity > R_MAX_INDICES || !buffers->materials ||
        !buffers->material_capacity || buffers->material_capacity > R_MAX_MATERIALS ||
        !buffers->batches || !buffers->batch_capacity || buffers->batch_capacity > R_MAX_BATCHES ||
        image_count > R_MAX_TEXTURES || (image_count && !images))
        return false;
    size_t image_bytes = 0;
    for (size_t i = 0; i < image_count; ++i) {
        if (!valid_image(&images[i]) ||
            images[i].width > (R_MAX_TEXTURE_BYTES - image_bytes) / ((size_t)4 * images[i].height))
            return false;
        image_bytes += (size_t)images[i].width * images[i].height * 4u;
    }
    *builder = (R_UIBuilder){.mesh = {.vertices = buffers->vertices,
                                      .indices = buffers->indices,
                                      .textures = images,
                                      .texture_count = image_count,
                                      .materials = buffers->materials,
                                      .batches = buffers->batches},
                             .buffers = *buffers,
                             .viewport_width = viewport_width,
                             .viewport_height = viewport_height};
    return true;
}

static bool same_material(const R_Material *a, const R_Material *b) {
    return a->texture_index == b->texture_index && a->wrap_u == b->wrap_u &&
           a->wrap_v == b->wrap_v && a->filter == b->filter && a->alpha_mode == b->alpha_mode &&
           a->alpha_cutoff == b->alpha_cutoff;
}

static bool add_quad_colors(R_UIBuilder *builder, uint32_t image_index, R_UIRect destination,
                            R_UIRect source_pixels, const R_UIPaint *paint,
                            const float corner_rgba[4][4]) {
    if (!builder || !valid_paint(paint) || !valid_rect(destination) || !valid_rect(source_pixels) ||
        (image_index != R_TEXTURE_NONE && image_index >= builder->mesh.texture_count))
        return false;
    for (size_t i = 0; i < 4; ++i)
        if (!valid_rgba(corner_rgba[i]))
            return false;
    const R_Texture *image =
        image_index == R_TEXTURE_NONE ? NULL : &builder->mesh.textures[image_index];
    float image_width = image ? (float)image->width : 1.0f;
    float image_height = image ? (float)image->height : 1.0f;
    if (image && (source_pixels.x < 0 || source_pixels.y < 0 ||
                  source_pixels.x + source_pixels.width > image_width ||
                  source_pixels.y + source_pixels.height > image_height))
        return false;
    float x0 = 2.0f * destination.x / builder->viewport_width - 1.0f;
    float x1 = 2.0f * (destination.x + destination.width) / builder->viewport_width - 1.0f;
    float y0 = 1.0f - 2.0f * destination.y / builder->viewport_height;
    float y1 = 1.0f - 2.0f * (destination.y + destination.height) / builder->viewport_height;
    float u0 = source_pixels.x / image_width;
    float u1 = (source_pixels.x + source_pixels.width) / image_width;
    float v0 = source_pixels.y / image_height;
    float v1 = (source_pixels.y + source_pixels.height) / image_height;
    if (!isfinite(x0) || !isfinite(x1) || !isfinite(y0) || !isfinite(y1) || !isfinite(u0) ||
        !isfinite(u1) || !isfinite(v0) || !isfinite(v1) ||
        builder->mesh.vertex_count > builder->buffers.vertex_capacity - 4 ||
        builder->mesh.index_count > builder->buffers.index_capacity - 6)
        return false;

    const R_Material wanted = {.texture_index = image_index,
                               .wrap_u = paint->wrap_u,
                               .wrap_v = paint->wrap_v,
                               .filter = paint->filter,
                               .alpha_mode = paint->alpha_mode,
                               .alpha_cutoff = paint->alpha_cutoff};
    size_t material_index = 0;
    while (material_index < builder->mesh.material_count &&
           !same_material(&builder->buffers.materials[material_index], &wanted))
        ++material_index;
    if (material_index == builder->mesh.material_count &&
        material_index >= builder->buffers.material_capacity)
        return false;
    bool extend =
        builder->mesh.batch_count &&
        builder->buffers.batches[builder->mesh.batch_count - 1].material_index == material_index;
    if (!extend && builder->mesh.batch_count >= builder->buffers.batch_capacity)
        return false;
    size_t vertex = builder->mesh.vertex_count;
    size_t index = builder->mesh.index_count;
    /* Later UI quads are closer so opaque backgrounds cannot hide text at
     * equal depth. The range leaves room on both ends of 0..1 clip depth. */
    float depth = 0.9f - 0.8f * (float)vertex / (float)R_MAX_VERTICES;
    const float positions[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
    const float uvs[4][2] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
    for (size_t i = 0; i < 4; ++i) {
        R_Vertex *out = &builder->buffers.vertices[vertex + i];
        *out = (R_Vertex){.position = {positions[i][0], positions[i][1], depth},
                          .uv = {uvs[i][0], uvs[i][1]}};
        memcpy(out->color, corner_rgba[i], sizeof(out->color));
    }
    const uint32_t quad_indices[6] = {(uint32_t)vertex,       (uint32_t)(vertex + 1),
                                      (uint32_t)(vertex + 2), (uint32_t)vertex,
                                      (uint32_t)(vertex + 2), (uint32_t)(vertex + 3)};
    memcpy(&builder->buffers.indices[index], quad_indices, sizeof(quad_indices));
    if (material_index == builder->mesh.material_count) {
        builder->buffers.materials[material_index] = wanted;
        ++builder->mesh.material_count;
    }
    if (extend) {
        builder->buffers.batches[builder->mesh.batch_count - 1].index_count += 6;
    } else {
        builder->buffers.batches[builder->mesh.batch_count++] =
            (R_Batch){.first_index = (uint32_t)index,
                      .index_count = 6,
                      .material_index = (uint32_t)material_index};
    }
    builder->mesh.vertex_count += 4;
    builder->mesh.index_count += 6;
    return true;
}

bool R_UIAddQuad(R_UIBuilder *builder, uint32_t image_index, R_UIRect destination,
                 R_UIRect source_pixels, const R_UIPaint *paint) {
    if (!paint)
        return false;
    float corners[4][4];
    for (size_t i = 0; i < 4; ++i)
        memcpy(corners[i], paint->rgba, sizeof(corners[i]));
    return add_quad_colors(builder, image_index, destination, source_pixels, paint, corners);
}

bool R_UIAddGradientQuad(R_UIBuilder *builder, R_UIRect destination, const float rgba_tl[4],
                         const float rgba_tr[4], const float rgba_br[4], const float rgba_bl[4],
                         const R_UIPaint *paint) {
    if (!rgba_tl || !rgba_tr || !rgba_br || !rgba_bl)
        return false;
    float corners[4][4];
    memcpy(corners[0], rgba_tl, sizeof(corners[0]));
    memcpy(corners[1], rgba_tr, sizeof(corners[1]));
    memcpy(corners[2], rgba_br, sizeof(corners[2]));
    memcpy(corners[3], rgba_bl, sizeof(corners[3]));
    const R_UIRect unit = {.x = 0.0f, .y = 0.0f, .width = 1.0f, .height = 1.0f};
    return add_quad_colors(builder, R_TEXTURE_NONE, destination, unit, paint, corners);
}

static bool next_utf8(const unsigned char **cursor, uint32_t *codepoint) {
    const unsigned char *p = *cursor;
    uint32_t code = *p++;
    if (code < 0x80) {
        *cursor = p;
        *codepoint = code;
        return true;
    }
    uint32_t minimum;
    unsigned int continuation;
    if (code >= 0xc2 && code <= 0xdf) {
        code &= 0x1fu;
        minimum = 0x80;
        continuation = 1;
    } else if (code >= 0xe0 && code <= 0xef) {
        code &= 0x0fu;
        minimum = 0x800;
        continuation = 2;
    } else if (code >= 0xf0 && code <= 0xf4) {
        code &= 0x07u;
        minimum = 0x10000;
        continuation = 3;
    } else {
        return false;
    }
    for (unsigned int i = 0; i < continuation; ++i) {
        if (*p < 0x80 || *p > 0xbf)
            return false;
        code = (code << 6) | (*p++ & 0x3fu);
    }
    if (code < minimum || code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff))
        return false;
    *cursor = p;
    *codepoint = code;
    return true;
}

static bool text_pass(R_UIBuilder *builder, const R_UIFont *font, uint32_t style_index,
                      const char *utf8, float x, float top, float scale_x, float scale_y,
                      const R_UIPaint *paint, bool draw, size_t *quads, float *out_width,
                      float *out_height) {
    const unsigned char *cursor = (const unsigned char *)utf8;
    float pen_x = x;
    float line_top = top;
    float max_width = 0.0f;
    size_t lines = 1;
    bool first = true;
    if (quads)
        *quads = 0;
    while (*cursor) {
        uint32_t codepoint = 0;
        if (!next_utf8(&cursor, &codepoint))
            return false;
        if (codepoint == '\n') {
            float line_w = pen_x - x;
            if (line_w > max_width)
                max_width = line_w;
            pen_x = x;
            line_top += font->line_height * scale_y;
            lines++;
            first = true;
            if (!isfinite(line_top))
                return false;
            continue;
        }
        if (!first)
            pen_x += font->letter_spacing * scale_x;
        R_UIGlyph glyph;
        uint32_t image_index = R_TEXTURE_NONE;
        if (!font->lookup(font->context, codepoint, style_index, &glyph, &image_index) ||
            glyph.codepoint != codepoint || !isfinite(glyph.advance) ||
            !isfinite(glyph.bearing_x) || !isfinite(glyph.bearing_y) || glyph.advance < 0 ||
            !isfinite(pen_x))
            return false;
        if (glyph.width && glyph.height) {
            if (image_index == R_TEXTURE_NONE)
                return false;
            const R_UIRect destination = {
                .x = pen_x + glyph.bearing_x * scale_x,
                .y = line_top + (font->baseline_from_top + glyph.bearing_y) * scale_y,
                .width = (float)glyph.width * scale_x,
                .height = (float)glyph.height * scale_y};
            const R_UIRect source = {.x = (float)glyph.atlas_x,
                                     .y = (float)glyph.atlas_y,
                                     .width = (float)glyph.width,
                                     .height = (float)glyph.height};
            if (!valid_rect(destination) || !valid_rect(source))
                return false;
            if (builder) {
                if (image_index >= builder->mesh.texture_count ||
                    !valid_image(&builder->mesh.textures[image_index]) ||
                    source.x + source.width > (float)builder->mesh.textures[image_index].width ||
                    source.y + source.height > (float)builder->mesh.textures[image_index].height)
                    return false;
                if (draw && !R_UIAddQuad(builder, image_index, destination, source, paint))
                    return false;
            }
            if (quads)
                ++*quads;
        }
        pen_x += glyph.advance * scale_x;
        if (!isfinite(pen_x))
            return false;
        first = false;
    }
    if (pen_x - x > max_width)
        max_width = pen_x - x;
    if (out_width)
        *out_width = max_width;
    if (out_height)
        *out_height = (float)lines * font->line_height * scale_y;
    return true;
}

bool R_UIMeasureText(const R_UIFont *font, uint32_t style_index, const char *utf8, float scale_x,
                     float scale_y, float *out_width, float *out_height) {
    if (!font || !font->lookup || !utf8 || !isfinite(scale_x) || !isfinite(scale_y) ||
        scale_x < 1.0f || scale_y <= 0.0f || !isfinite(font->line_height) ||
        !isfinite(font->baseline_from_top) || !isfinite(font->letter_spacing) ||
        font->line_height <= 0.0f)
        return false;
    return text_pass(NULL, font, style_index, utf8, 0.0f, 0.0f, scale_x, scale_y, NULL, false, NULL,
                     out_width, out_height);
}

bool R_UIAddTextScaled(R_UIBuilder *builder, const R_UIFont *font, uint32_t style_index,
                       const char *utf8, float x, float top, float scale_x, float scale_y,
                       const R_UIPaint *paint) {
    if (!builder || !font || !font->lookup || !utf8 || !valid_paint(paint) || !isfinite(x) ||
        !isfinite(top) || !isfinite(scale_x) || !isfinite(scale_y) || scale_x < 1.0f ||
        scale_y <= 0.0f || !isfinite(font->line_height) || !isfinite(font->baseline_from_top) ||
        !isfinite(font->letter_spacing) || font->line_height <= 0.0f)
        return false;
    size_t quads = 0;
    if (!text_pass(builder, font, style_index, utf8, x, top, scale_x, scale_y, paint, false, &quads,
                   NULL, NULL) ||
        quads > (builder->buffers.vertex_capacity - builder->mesh.vertex_count) / 4 ||
        quads > (builder->buffers.index_capacity - builder->mesh.index_count) / 6)
        return false;
    const size_t old_vertices = builder->mesh.vertex_count;
    const size_t old_indices = builder->mesh.index_count;
    const size_t old_materials = builder->mesh.material_count;
    const size_t old_batches = builder->mesh.batch_count;
    R_Batch old_last = {0};
    if (old_batches)
        old_last = builder->buffers.batches[old_batches - 1];
    if (!text_pass(builder, font, style_index, utf8, x, top, scale_x, scale_y, paint, true, &quads,
                   NULL, NULL)) {
        builder->mesh.vertex_count = old_vertices;
        builder->mesh.index_count = old_indices;
        builder->mesh.material_count = old_materials;
        builder->mesh.batch_count = old_batches;
        if (old_batches)
            builder->buffers.batches[old_batches - 1] = old_last;
        return false;
    }
    return true;
}

bool R_UIAddText(R_UIBuilder *builder, const R_UIFont *font, uint32_t style_index, const char *utf8,
                 float x, float top, const R_UIPaint *paint) {
    return R_UIAddTextScaled(builder, font, style_index, utf8, x, top, 1.0f, 1.0f, paint);
}

bool R_UIFinish(const R_UIBuilder *builder, R_Mesh *mesh) {
    if (!builder || !mesh || !R_ValidateMesh(&builder->mesh))
        return false;
    *mesh = builder->mesh;
    return true;
}
