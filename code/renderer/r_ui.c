/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_ui.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

static bool valid_image(const R_Texture *image) {
    return image && image->rgba8 && image->width && image->height &&
           image->width <= SIZE_MAX / 4u / image->height;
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
        buffers->vertex_capacity < 4 || (uint64_t)buffers->vertex_capacity > UINT32_MAX ||
        !buffers->indices || buffers->index_capacity < 6 ||
        (uint64_t)buffers->index_capacity > UINT32_MAX || !buffers->materials ||
        !buffers->material_capacity || !buffers->batches || !buffers->batch_capacity ||
        (image_count && !images))
        return false;
    size_t image_bytes = 0;
    for (size_t i = 0; i < image_count; ++i) {
        if (!valid_image(&images[i]) ||
            images[i].width > (SIZE_MAX - image_bytes) / ((size_t)4 * images[i].height))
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
    float depth = 0.9f - 0.8f * (float)vertex / (float)builder->buffers.vertex_capacity;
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
bool R_UIFinish(const R_UIBuilder *builder, R_Mesh *mesh) {
    if (!builder || !mesh || !R_ValidateMesh(&builder->mesh))
        return false;
    *mesh = builder->mesh;
    return true;
}
