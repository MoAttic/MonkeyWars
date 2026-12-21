/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The load time model converter (native_model.h). */
#include "native_model.h"
#include "native_queue.h"
#include "native_render.h"
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SLOTS = 32, RECORD_BYTES = 16, VERTEX_HEADER = 8 };

bool native_model_pack_section(const uint8_t *pack, size_t pack_bytes, uint32_t index, const uint8_t **data, size_t *bytes) {
    int32_t count, begin, end;
    if (!pack || pack_bytes < 4)
        return false;
    memcpy(&count, pack, 4);
    /* count sections have count + 1 offsets: a section ends where the next starts, the last at the closing offset. */
    if (count < 0 || index >= (uint32_t)count || 4 + ((size_t)index + 2) * 4 > pack_bytes)
        return false;
    memcpy(&begin, pack + 4 + (size_t)index * 4, 4);
    memcpy(&end, pack + 4 + ((size_t)index + 1) * 4, 4);
    if (index + 1 == (uint32_t)count && end <= begin) /* no closing offset: the last section runs to the pack's end */
        end = (int32_t)pack_bytes;
    if (begin < 0 || end < begin || (size_t)end > pack_bytes)
        return false;
    *data = pack + begin;
    *bytes = (size_t)(end - begin);
    return true;
}

static bool grow(void **items, size_t *capacity, size_t need, size_t size) {
    if (need <= *capacity)
        return true;
    size_t next = *capacity ? *capacity : 64;
    while (next < need)
        next *= 2;
    void *grown = realloc(*items, next * size);
    if (!grown)
        return false;
    *items = grown;
    *capacity = next;
    return true;
}

static int32_t add_vertex(NativeModel *m, size_t *capacity, const NativeModelVertex *v) {
    if (!grow((void **)&m->vertices, capacity, m->vertex_count + 1, sizeof *m->vertices))
        return -1;
    m->vertices[m->vertex_count] = *v;
    return (int32_t)m->vertex_count++;
}

static bool add_index(NativeModel *m, size_t *capacity, uint32_t index) {
    if (!grow((void **)&m->indices, capacity, m->index_count + 1, sizeof *m->indices))
        return false;
    m->indices[m->index_count++] = index;
    return true;
}

static void read_record(const uint8_t *records, size_t index, uint16_t bone, NativeModelVertex *v) {
    const uint8_t *record = records + index * RECORD_BYTES;
    memcpy(v->pos, record, 6);
    memcpy(v->st, record + 8, 4);
    memcpy(v->color, record + 12, 4);
    v->bone = bone;
    v->st_final = 0;
    v->record = (uint32_t)index;
}

/* vcap and icap are the capacities the decode grows the model's arrays into. */
static NativeModelError decode(const uint8_t *in, size_t bytes, const uint8_t *records, size_t record_count, size_t *record,
                             NativeModel *m, size_t *vcap, size_t *icap) {
    int32_t slot[SLOTS];
    uint16_t bone = 0;
    for (unsigned i = 0; i < SLOTS; ++i)
        slot[i] = -1;
    size_t at = 0;
    while (at < bytes && in[at] != 0) {
        const uint8_t tag = in[at];
        if (tag & 0x80) {
            for (int tri = 0; tri < 2; ++tri) {
                if (tri == 1 && !(at < bytes && (in[at] & 0x80)))
                    break;
                if (at + 2 > bytes)
                    return NATIVE_MODEL_TRUNCATED;
                const uint32_t value = (uint32_t)in[at] << 8 | in[at + 1];
                at += 2;
                const uint32_t corner[3] = {value >> 10 & 31, value >> 5 & 31, value & 31};
                for (int k = 0; k < 3; ++k)
                    if (slot[corner[k]] < 0)
                        return NATIVE_MODEL_UNLOADED_SLOT;
                for (int k = 0; k < 3; ++k)
                    if (!add_index(m, icap, (uint32_t)slot[corner[k]]))
                        return NATIVE_MODEL_NO_MEMORY;
            }
            continue;
        }
        switch (tag & 0x60) {
        case 0x20: {
            if (at + 2 > bytes)
                return NATIVE_MODEL_TRUNCATED;
            const uint32_t value = (uint32_t)in[at] << 8 | in[at + 1];
            at += 2;
            const uint32_t first = value >> 5 & 31;
            uint32_t n = value & 31;
            if (n == 0)
                n = 32;
            if (*record + n > record_count)
                return NATIVE_MODEL_PAST_RECORDS;
            for (uint32_t k = 0; k < n; ++k) {
                NativeModelVertex v;
                read_record(records, *record + k, bone, &v);
                const int32_t index = add_vertex(m, vcap, &v);
                if (index < 0)
                    return NATIVE_MODEL_NO_MEMORY;
                slot[(first + k) % SLOTS] = index;
            }
            *record += n;
            break;
        }
        case 0x40:
            if (at + 2 > bytes)
                return NATIVE_MODEL_TRUNCATED;
            bone = in[at + 1];
            if (bone + 1u > m->bone_count)
                m->bone_count = bone + 1u;
            at += 2;
            break;
        case 0x60: {
            /* the tag, then the four bytes of s and t (Geometry_ExpandModelCommands reads five in all) */
            if (at + 5 > bytes)
                return NATIVE_MODEL_TRUNCATED;
            const uint32_t s = tag & 31;
            const uint32_t value = (uint32_t)in[at + 1] << 24 | (uint32_t)in[at + 2] << 16 | (uint32_t)in[at + 3] << 8 |
                                   in[at + 4];
            at += 5;
            if (slot[s] < 0)
                return NATIVE_MODEL_UNLOADED_SLOT;
            NativeModelVertex v = m->vertices[slot[s]];
            v.st[0] = (int16_t)(value >> 16);
            v.st[1] = (int16_t)(value & 0xFFFFu);
            v.st_final = 1;
            const int32_t index = add_vertex(m, vcap, &v);
            if (index < 0)
                return NATIVE_MODEL_NO_MEMORY;
            slot[s] = index; /* earlier triangles keep the vertex they drew with */
            break;
        }
        default:
            return NATIVE_MODEL_UNKNOWN_TAG;
        }
    }
    return NATIVE_MODEL_OK;
}

NativeModelError native_model_decode_part(const uint8_t *commands, size_t command_bytes, const uint8_t *records,
                                      size_t record_count, size_t *record, NativeModel *model) {
    if (!commands || !record || !model)
        return NATIVE_MODEL_BAD_PACK;
    /* A capacity no larger than the allocation only costs an early realloc. */
    size_t vcap = model->vertex_count, icap = model->index_count;
    return decode(commands, command_bytes, records, record_count, record, model, &vcap, &icap);
}

void native_model_free(NativeModel *model) {
    if (!model)
        return;
    free(model->vertices);
    free(model->indices);
    free(model->parts);
    memset(model, 0, sizeof *model);
}

NativeModelError native_model_decode(const uint8_t *pack, size_t pack_bytes, NativeModel *model) {
    const uint8_t *vertex_section, *part_list;
    size_t vertex_bytes, part_list_bytes;
    if (!model)
        return NATIVE_MODEL_BAD_PACK;
    memset(model, 0, sizeof *model);
    if (!native_model_pack_section(pack, pack_bytes, 0, &vertex_section, &vertex_bytes) ||
        !native_model_pack_section(pack, pack_bytes, 2, &part_list, &part_list_bytes) || vertex_bytes < VERTEX_HEADER)
        return NATIVE_MODEL_BAD_PACK;
    const uint8_t *records = vertex_section + VERTEX_HEADER;
    const size_t record_count = (vertex_bytes - VERTEX_HEADER) / RECORD_BYTES;
    int32_t part_count;
    if (part_list_bytes < 4)
        return NATIVE_MODEL_BAD_PACK;
    memcpy(&part_count, part_list, 4);
    if (part_count < 0)
        return NATIVE_MODEL_BAD_PACK;
    model->parts = calloc(part_count ? (size_t)part_count : 1, sizeof *model->parts);
    if (!model->parts)
        return NATIVE_MODEL_NO_MEMORY;
    size_t record = 0, vcap = 0, icap = 0;
    NativeModelError error = NATIVE_MODEL_OK;
    for (int32_t i = 0; i < part_count && error == NATIVE_MODEL_OK; ++i) {
        const uint8_t *part, *material, *commands;
        size_t part_bytes, material_bytes, command_bytes;
        if (!native_model_pack_section(part_list, part_list_bytes, (uint32_t)i, &part, &part_bytes) ||
            !native_model_pack_section(part, part_bytes, 0, &material, &material_bytes) ||
            !native_model_pack_section(part, part_bytes, 1, &commands, &command_bytes)) {
            error = NATIVE_MODEL_BAD_PACK;
            break;
        }
        NativeModelPart *p = &model->parts[model->part_count++];
        p->material = material;
        p->material_bytes = material_bytes;
        p->first_index = (uint32_t)model->index_count;
        error = decode(commands, command_bytes, records, record_count, &record, model, &vcap, &icap);
        p->index_count = (uint32_t)(model->index_count - p->first_index);
    }
    model->records_used = record;
    if (error != NATIVE_MODEL_OK)
        native_model_free(model);
    return error;
}

void native_model_matrix_from_fixed(const uint8_t record[64], float out[16]) {
    uint32_t words[16];
    memcpy(words, record, sizeof words);
    for (unsigned e = 0; e < 16; ++e) {
        const uint32_t iw = words[e / 2], fw = words[8 + e / 2];
        const uint16_t ip = (uint16_t)((e & 1) ? iw & 0xFFFFu : iw >> 16);
        const uint16_t fp = (uint16_t)((e & 1) ? fw & 0xFFFFu : fw >> 16);
        const int32_t fixed = (int32_t)((uint32_t)ip << 16 | fp);
        out[e] = (float)fixed / 65536.0f;
    }
}

R_TextureHandle native_model_texture(const uint8_t *pack, size_t pack_bytes, uint32_t frame, uint32_t palette,
                                   uint32_t *width, uint32_t *height) {
    const uint8_t *info, *frames, *texels, *palettes, *colors = NULL;
    size_t info_bytes, frames_bytes, texel_bytes, palettes_bytes, color_bytes = 0;
    if (!native_model_pack_section(pack, pack_bytes, 0, &info, &info_bytes) || info_bytes < 4 ||
        !native_model_pack_section(pack, pack_bytes, 1, &frames, &frames_bytes) ||
        !native_model_pack_section(frames, frames_bytes, frame, &texels, &texel_bytes) ||
        !native_model_pack_section(pack, pack_bytes, 2, &palettes, &palettes_bytes))
        return R_TEXTURE_NONE;
    const int format = info[0];
    /* Formats 4 and 5 load a mip chain through fixed tile lists (g_enemyConstantWordsBlock1 to 5): level 0 is RGBA16
     * 32 by 32 or I4 64 by 64 whatever the info says, stored as TMEM holds it (the load sets no line step), so every
     * odd row has the two 32 bit halves of each 64 bit word swapped. */
    const bool fixed = format == 4 || format == 5;
    const int log2_w = format == 4 ? 5 : format == 5 ? 6 : info[2];
    const int log2_h = format == 4 ? 5 : format == 5 ? 6 : info[3];
    if (format > 5 || log2_w > 10 || log2_h > 10)
        return R_TEXTURE_NONE;
    const size_t texels_n = (size_t)1 << (log2_w + log2_h);
    /* bits a texel takes and palette entries a frame reads: CI8, CI4, RGBA32, CI4 on IA16 colours, RGBA16, I4 */
    static const uint8_t eighths[6] = {8, 4, 32, 4, 16, 4};
    static const uint16_t palette_entries[6] = {256, 16, 0, 16, 0, 0};
    const size_t need = (texels_n * eighths[format] + 7) / 8, entries = palette_entries[format];
    if (texel_bytes < need)
        return R_TEXTURE_NONE;
    if (entries && (!native_model_pack_section(palettes, palettes_bytes, palette, &colors, &color_bytes) ||
                    color_bytes < entries * 2))
        return R_TEXTURE_NONE;
    const uint32_t w = 1u << log2_w, h = 1u << log2_h;
    uint8_t *rgba = malloc(texels_n * 4);
    if (!rgba)
        return R_TEXTURE_NONE;
    const size_t row_bytes = ((size_t)eighths[format] << log2_w) / 8;
    for (size_t i = 0; i < texels_n; ++i) {
        uint8_t *o = rgba + i * 4;
        const size_t x = i & (w - 1), y = i >> log2_w;
        const size_t swap = fixed && (y & 1) ? 4 : 0;
        unsigned index = 0, v;
        switch (format) {
        case 2: /* RGBA32 */
            memcpy(o, texels + i * 4, 4);
            continue;
        case 4: { /* RGBA16 5551, big endian */
            const size_t at = (y * row_bytes + x * 2) ^ swap;
            v = (unsigned)texels[at] << 8 | texels[at + 1];
            o[0] = (uint8_t)((v >> 11 & 31) << 3 | (v >> 11 & 31) >> 2);
            o[1] = (uint8_t)((v >> 6 & 31) << 3 | (v >> 6 & 31) >> 2);
            o[2] = (uint8_t)((v >> 1 & 31) << 3 | (v >> 1 & 31) >> 2);
            o[3] = (v & 1) ? 255 : 0;
            continue;
        }
        case 5: { /* I4, the high nibble first: the intensity in every channel, alpha too, as the RDP reads it */
            const uint8_t b = texels[(y * row_bytes + x / 2) ^ swap];
            const uint8_t n = (x & 1) ? (b & 15u) : (b >> 4);
            o[0] = o[1] = o[2] = o[3] = (uint8_t)(n << 4 | n);
            continue;
        }
        case 0: /* CI8 */
            index = texels[i];
            break;
        default: /* CI4, the high nibble first */
            index = (i & 1) ? (texels[i >> 1] & 15u) : (texels[i >> 1] >> 4);
            break;
        }
        v = (unsigned)colors[index * 2] << 8 | colors[index * 2 + 1];
        if (format == 3) { /* IA16 colours: intensity then alpha */
            o[0] = o[1] = o[2] = colors[index * 2];
            o[3] = colors[index * 2 + 1];
        } else { /* RGBA16 colours */
            o[0] = (uint8_t)((v >> 11 & 31) << 3 | (v >> 11 & 31) >> 2);
            o[1] = (uint8_t)((v >> 6 & 31) << 3 | (v >> 6 & 31) >> 2);
            o[2] = (uint8_t)((v >> 1 & 31) << 3 | (v >> 1 & 31) >> 2);
            o[3] = (v & 1) ? 255 : 0;
        }
    }
    const R_TextureHandle handle = R_RegisterTexture(w, h, rgba);
    free(rgba);
    if (handle != R_TEXTURE_NONE) {
        if (width)
            *width = w;
        if (height)
            *height = h;
    }
    return handle;
}

bool native_model_part_draw(const NativeModel *model, size_t part, const float (*posed)[3], const NativeModelTexFrame *tex,
                          R_MaterialHandle material, R_Vertex *vertices, uint32_t *indices, R_NativeDraw *draw) {
    if (!model || part >= model->part_count || !vertices || !indices || !draw || !model->parts[part].index_count)
        return false;
    const NativeModelPart *p = &model->parts[part];
    const float w = tex && tex->width > 0.0f ? tex->width : 1.0f, h = tex && tex->height > 0.0f ? tex->height : 1.0f;
    const float ss = tex ? (float)tex->scale_s / 65536.0f : 1.0f, st = tex ? (float)tex->scale_t / 65536.0f : 1.0f;
    for (size_t i = 0; i < model->vertex_count; ++i) {
        const NativeModelVertex *v = &model->vertices[i];
        R_Vertex *o = &vertices[i];
        for (int k = 0; k < 3; ++k)
            o->position[k] = posed ? posed[i][k] : (float)v->pos[k];
        for (int k = 0; k < 4; ++k)
            o->color[k] = (float)v->color[k] / 255.0f;
        /* s10.5 texels; a changed coordinate already carries the scale */
        o->uv[0] = (float)v->st[0] / 32.0f * (v->st_final ? 1.0f : ss) / w;
        o->uv[1] = (float)v->st[1] / 32.0f * (v->st_final ? 1.0f : st) / h;
    }
    memcpy(indices, model->indices + p->first_index, (size_t)p->index_count * sizeof *indices);
    R_NativeDrawInit(draw);
    draw->vertices = vertices;
    draw->vertex_count = model->vertex_count;
    draw->indices = indices;
    draw->index_count = p->index_count;
    draw->material = material;
    return true;
}

size_t native_model_skin(const NativeModel *model, const float (*bones)[16], size_t bone_count, float (*out)[3]) {
    if (!model || !out)
        return 0;
    for (size_t i = 0; i < model->vertex_count; ++i) {
        const NativeModelVertex *v = &model->vertices[i];
        const float x = v->pos[0], y = v->pos[1], z = v->pos[2];
        if (!bones || v->bone >= bone_count) {
            out[i][0] = x;
            out[i][1] = y;
            out[i][2] = z;
            continue;
        }
        const float *m = bones[v->bone];
        out[i][0] = x * m[0] + y * m[4] + z * m[8] + m[12];
        out[i][1] = x * m[1] + y * m[5] + z * m[9] + m[13];
        out[i][2] = x * m[2] + y * m[6] + z * m[10] + m[14];
    }
    return model->vertex_count;
}

/* Geometry_SetCombineMode's table (code/game/src/ENGINE/GEOMETRY/GEOMETRY_SETUPMATERIAL.c), each row the sixteen
 * gDPSetCombineLERP arguments: colour a b c d, alpha a b c d of the first cycle, then the same of the second. K_X is an
 * input the renderer does not model (TEXEL1, LOD_FRACTION). The detail texture groups of modes 5, 12, 35, 36 and 37,
 * (TEXEL1 - TEXEL0) * LOD_FRACTION + TEXEL0, are written as their value at fraction 0, which is TEXEL0: the close up
 * look, without the fade toward the detail texture with distance. */
enum { K_C, K_T, K_P, K_S, K_E, K_I, K_Z, K_EA, K_CA, K_X };
static const uint8_t k_combine_modes[NATIVE_MODEL_COMBINE_MODES][16] = {
    /*  0 */ {K_P, K_E, K_T, K_E, K_S, K_Z, K_T, K_Z, K_Z, K_Z, K_Z, K_C, K_Z, K_Z, K_Z, K_C},
    /*  1 */ {K_P, K_E, K_T, K_E, K_S, K_Z, K_T, K_Z, K_Z, K_Z, K_Z, K_C, K_C, K_Z, K_E, K_Z},
    /*  2 */ {K_P, K_E, K_T, K_E, K_T, K_Z, K_P, K_Z, K_Z, K_Z, K_Z, K_C, K_Z, K_Z, K_Z, K_C},
    /*  3 */ {K_P, K_E, K_T, K_E, K_S, K_Z, K_T, K_Z, K_C, K_Z, K_S, K_Z, K_Z, K_Z, K_Z, K_C},
    /*  4 */ {K_P, K_E, K_T, K_E, K_T, K_Z, K_P, K_Z, K_C, K_Z, K_S, K_Z, K_Z, K_Z, K_Z, K_C},
    /*  5 */ {K_Z, K_Z, K_Z, K_T, K_Z, K_Z, K_Z, K_T, K_Z, K_Z, K_Z, K_C, K_Z, K_Z, K_Z, K_S},
    /*  6 */ {K_Z, K_Z, K_Z, K_T, K_T, K_Z, K_P, K_Z, K_Z, K_Z, K_Z, K_C, K_Z, K_Z, K_Z, K_C},
    /*  7 */ {K_Z, K_Z, K_Z, K_T, K_T, K_Z, K_P, K_Z, K_Z, K_Z, K_Z, K_C, K_C, K_Z, K_E, K_Z},
    /*  8 */ {K_Z, K_Z, K_Z, K_T, K_T, K_Z, K_P, K_Z, K_E, K_C, K_EA, K_C, K_Z, K_Z, K_Z, K_C},
    /*  9 */ {K_Z, K_Z, K_Z, K_T, K_T, K_Z, K_P, K_Z, K_E, K_C, K_S, K_C, K_Z, K_Z, K_Z, K_C},
    /* 10 */ {K_Z, K_Z, K_Z, K_T, K_T, K_Z, K_P, K_Z, K_Z, K_Z, K_Z, K_E, K_C, K_Z, K_E, K_Z},
    /* 11 */ {K_Z, K_Z, K_Z, K_T, K_T, K_Z, K_P, K_Z, K_E, K_C, K_EA, K_C, K_C, K_Z, K_P, K_Z},
    /* 12 */ {K_Z, K_Z, K_Z, K_T, K_Z, K_Z, K_Z, K_T, K_C, K_Z, K_S, K_Z, K_Z, K_Z, K_Z, K_S},
    /* 13 */ {K_T, K_Z, K_S, K_Z, K_T, K_Z, K_P, K_Z, K_Z, K_Z, K_Z, K_C, K_Z, K_Z, K_Z, K_C},
    /* 14 */ {K_T, K_Z, K_S, K_Z, K_T, K_Z, K_P, K_Z, K_Z, K_Z, K_Z, K_C, K_C, K_Z, K_E, K_Z},
    /* 15 */ {K_T, K_Z, K_S, K_Z, K_T, K_Z, K_P, K_Z, K_E, K_C, K_EA, K_C, K_Z, K_Z, K_Z, K_C},
    /* 16 */ {K_T, K_Z, K_S, K_Z, K_T, K_Z, K_P, K_Z, K_Z, K_Z, K_Z, K_E, K_C, K_Z, K_E, K_Z},
    /* 17 */ {K_T, K_Z, K_S, K_Z, K_T, K_Z, K_P, K_Z, K_E, K_C, K_EA, K_C, K_C, K_Z, K_P, K_Z},
    /* 18 */ {K_Z, K_Z, K_Z, K_P, K_Z, K_Z, K_Z, K_P, K_Z, K_Z, K_Z, K_C, K_Z, K_Z, K_Z, K_C},
    /* 19 */ {K_P, K_Z, K_S, K_Z, K_Z, K_Z, K_Z, K_P, K_Z, K_Z, K_Z, K_C, K_Z, K_Z, K_Z, K_C},
    /* 20 */ {K_P, K_Z, K_S, K_Z, K_Z, K_Z, K_Z, K_P, K_Z, K_Z, K_Z, K_C, K_C, K_Z, K_E, K_Z},
    /* 21 */ {K_P, K_Z, K_S, K_Z, K_Z, K_Z, K_Z, K_P, K_E, K_C, K_EA, K_C, K_Z, K_Z, K_Z, K_C},
    /* 22 */ {K_Z, K_Z, K_Z, K_P, K_Z, K_Z, K_Z, K_P, K_E, K_C, K_S, K_C, K_Z, K_Z, K_Z, K_C},
    /* 23 */ {K_P, K_Z, K_S, K_Z, K_Z, K_Z, K_Z, K_P, K_Z, K_Z, K_Z, K_E, K_C, K_Z, K_E, K_Z},
    /* 24 */ {K_Z, K_Z, K_Z, K_T, K_T, K_Z, K_P, K_Z, K_Z, K_Z, K_Z, K_T, K_T, K_Z, K_P, K_Z},
    /* 25 */ {K_Z, K_Z, K_Z, K_P, K_Z, K_Z, K_Z, K_P, K_Z, K_Z, K_Z, K_P, K_Z, K_Z, K_Z, K_P},
    /* 26 */ {K_E, K_P, K_X, K_P, K_T, K_Z, K_E, K_Z, K_Z, K_Z, K_Z, K_C, K_Z, K_Z, K_Z, K_C},
    /* 27 */ {K_T, K_Z, K_E, K_Z, K_X, K_Z, K_E, K_Z, K_Z, K_Z, K_Z, K_C, K_Z, K_Z, K_Z, K_C},
    /* 28 */ {K_Z, K_Z, K_Z, K_S, K_Z, K_Z, K_Z, K_S, K_Z, K_Z, K_Z, K_S, K_Z, K_Z, K_Z, K_S},
    /* 29 */ {K_P, K_E, K_T, K_E, K_T, K_Z, K_P, K_Z, K_P, K_E, K_T, K_E, K_T, K_Z, K_P, K_Z},
    /* 30 */ {K_Z, K_Z, K_Z, K_P, K_Z, K_Z, K_Z, K_I, K_Z, K_Z, K_Z, K_P, K_Z, K_Z, K_Z, K_I},
    /* 31 */ {K_Z, K_Z, K_Z, K_E, K_Z, K_Z, K_Z, K_I, K_Z, K_Z, K_Z, K_E, K_Z, K_Z, K_Z, K_I},
    /* 32 */ {K_E, K_S, K_T, K_S, K_S, K_Z, K_T, K_Z, K_E, K_S, K_T, K_S, K_S, K_Z, K_T, K_Z},
    /* 33 */ {K_T, K_Z, K_S, K_Z, K_Z, K_Z, K_Z, K_S, K_T, K_Z, K_S, K_Z, K_Z, K_Z, K_Z, K_S},
    /* 34 */ {K_Z, K_Z, K_Z, K_Z, K_T, K_Z, K_P, K_Z, K_Z, K_Z, K_Z, K_C, K_Z, K_Z, K_Z, K_C},
    /* 35 */ {K_Z, K_Z, K_Z, K_T, K_Z, K_Z, K_Z, K_P, K_P, K_E, K_C, K_E, K_Z, K_Z, K_Z, K_C},
    /* 36 */ {K_P, K_Z, K_S, K_Z, K_Z, K_Z, K_Z, K_T, K_C, K_E, K_CA, K_E, K_Z, K_Z, K_Z, K_P},
    /* 37 */ {K_E, K_Z, K_S, K_Z, K_Z, K_Z, K_Z, K_T, K_P, K_C, K_CA, K_C, K_Z, K_Z, K_Z, K_P},
    /* 38 */ {K_Z, K_Z, K_Z, K_I, K_T, K_Z, K_P, K_Z, K_Z, K_Z, K_Z, K_C, K_Z, K_Z, K_Z, K_C},
    /* 39 */ {K_Z, K_Z, K_Z, K_I, K_T, K_Z, K_S, K_Z, K_Z, K_Z, K_Z, K_C, K_Z, K_Z, K_Z, K_C},
    /* 40 */ {K_T, K_Z, K_S, K_Z, K_T, K_Z, K_S, K_Z, K_T, K_Z, K_S, K_Z, K_T, K_Z, K_S, K_Z},
    /* 41 */ {K_P, K_E, K_T, K_E, K_S, K_Z, K_T, K_Z, K_P, K_E, K_T, K_E, K_S, K_Z, K_T, K_Z},
};

bool native_model_combine_mode(uint32_t mode, R_DrawState *state) {
    static const uint32_t input[] = {
        [K_C] = R_CI_COMBINED, [K_T] = R_CI_TEXEL,  [K_P] = R_CI_PRIM,     [K_S] = R_CI_SHADE,
        [K_E] = R_CI_ENV,      [K_I] = R_CI_ONE,    [K_Z] = R_CI_ZERO,     [K_EA] = R_CI_ENV_ALPHA,
        [K_CA] = R_CI_COMBINED_ALPHA};
    if (mode >= NATIVE_MODEL_COMBINE_MODES || !state)
        return false;
    const uint8_t *row = k_combine_modes[mode];
    for (unsigned i = 0; i < 16; ++i)
        if (row[i] == K_X)
            return false;
    for (unsigned cycle = 0; cycle < 2; ++cycle)
        for (unsigned channel = 0; channel < 2; ++channel)
            for (unsigned slot = 0; slot < 4; ++slot)
                state->combine[R_COMBINE_SLOT(cycle, channel, slot)] = input[row[cycle * 8 + channel * 4 + slot]];
    state->combiner_mode = R_COMBINER_N64;
    state->two_cycle = true;
    return true;
}

/* A pack's size from its closing offset, 0 when its count is not a pack's. Some packs carry no closing offset (the
 * texture blocks Textload_PrepareTextureVariation rebuilds, whose last section the game reads by index): their last
 * section is bounded at k_open_section bytes past its start, which stays inside the game's memory, and the readers
 * check every record they take against what the section must hold. */
enum { k_open_section = 0x10000 };
static size_t pack_size(const uint8_t *pack) {
    int32_t count, last, end;
    if (!pack)
        return 0;
    memcpy(&count, pack, 4);
    if (count <= 0 || count > 4096)
        return 0;
    memcpy(&last, pack + 4 + (size_t)(count - 1) * 4, 4);
    memcpy(&end, pack + 4 + (size_t)count * 4, 4);
    if (last <= 0)
        return 0;
    return end > last ? (size_t)end : (size_t)last + k_open_section;
}

/* The check of an expanded pack: its size and its first bytes (the section table and the start of the vertices). */
static uint64_t pack_check(const uint8_t *pack, size_t bytes) {
    uint64_t h = UINT64_C(1469598103934665603) ^ bytes;
    const size_t n = bytes < 512 ? bytes : 512;
    for (size_t i = 0; i < n; ++i)
        h = (h ^ pack[i]) * UINT64_C(1099511628211);
    return h;
}

typedef struct {
    uintptr_t expanded;
    uint64_t check;
    NativeModel model;
} KeptModel;

static pthread_mutex_t kept_lock = PTHREAD_MUTEX_INITIALIZER;
static KeptModel *kept;
static size_t kept_count, kept_capacity;

bool native_model_remember(const void *packed, const void *expanded) {
    const uint8_t *in = packed, *out = expanded;
    const size_t in_bytes = pack_size(in), out_bytes = pack_size(out);
    const uint8_t *out_parts;
    size_t out_parts_bytes;
    if (!in_bytes || !out_bytes || !native_model_pack_section(out, out_bytes, 2, &out_parts, &out_parts_bytes))
        return false;
    NativeModel model;
    const NativeModelError error = native_model_decode(in, in_bytes, &model);
    if (error != NATIVE_MODEL_OK) {
        static unsigned refused;
        if (++refused <= 20) /* the first models the decoder refuses and why (NativeModelError) */
            fprintf(stderr, "native-model: model %p of %zu bytes refused, error %d\n", packed, in_bytes, (int)error);
        return false;
    }
    /* The materials the draws read are the expanded records: the packed ones go with the packed pack. */
    for (size_t i = 0; i < model.part_count; ++i) {
        const uint8_t *part, *material, *list;
        size_t part_bytes, material_bytes, list_bytes;
        if (!native_model_pack_section(out_parts, out_parts_bytes, (uint32_t)i, &part, &part_bytes) ||
            !native_model_pack_section(part, part_bytes, 0, &material, &material_bytes) ||
            !native_model_pack_section(part, part_bytes, 1, &list, &list_bytes)) {
            native_model_free(&model);
            return false;
        }
        model.parts[i].material = material;
        model.parts[i].material_bytes = material_bytes;
        model.parts[i].list = list;
    }
    const uint64_t check = pack_check(out, out_bytes);
    pthread_mutex_lock(&kept_lock);
    KeptModel *slot = NULL;
    for (size_t i = 0; i < kept_count && !slot; ++i)
        if (kept[i].expanded == (uintptr_t)expanded)
            slot = &kept[i];
    if (slot) {
        native_model_free(&slot->model);
    } else if (grow((void **)&kept, &kept_capacity, kept_count + 1, sizeof *kept)) {
        slot = &kept[kept_count++];
    }
    if (slot)
        *slot = (KeptModel){(uintptr_t)expanded, check, model};
    pthread_mutex_unlock(&kept_lock);
    if (!slot)
        native_model_free(&model);
    return slot != NULL;
}

const NativeModel *native_model_find(const void *expanded) {
    const size_t bytes = pack_size(expanded);
    if (!bytes)
        return NULL;
    const uint64_t check = pack_check(expanded, bytes);
    const NativeModel *found = NULL;
    pthread_mutex_lock(&kept_lock);
    for (size_t i = 0; i < kept_count && !found; ++i)
        if (kept[i].expanded == (uintptr_t)expanded && kept[i].check == check)
            found = &kept[i].model;
    pthread_mutex_unlock(&kept_lock);
    return found;
}

size_t native_model_count(void) {
    pthread_mutex_lock(&kept_lock);
    const size_t n = kept_count;
    pthread_mutex_unlock(&kept_lock);
    return n;
}

void native_model_reset(void) {
    pthread_mutex_lock(&kept_lock);
    for (size_t i = 0; i < kept_count; ++i)
        native_model_free(&kept[i].model);
    free(kept);
    kept = NULL;
    kept_count = kept_capacity = 0;
    pthread_mutex_unlock(&kept_lock);
}

enum { OML_Z_CMP = 0x10, OML_Z_UPD = 0x20, OML_ZMODE_SHIFT = 10, OML_FORCE_BL = 0x4000 };

void native_model_render_mode(uint32_t mode_word, bool zbuffer, R_DrawState *state) {
    if (!state)
        return;
    state->depth_test = zbuffer && (mode_word & OML_Z_CMP);
    state->depth_write = zbuffer && (mode_word & OML_Z_UPD) && (mode_word >> OML_ZMODE_SHIFT & 3u) < 2u;
    state->blend_mode = (mode_word & OML_FORCE_BL) ? R_BLEND_ALPHA : R_BLEND_NONE;
}

typedef struct {
    bool combine_set, render_set, textured, no_zbuffer;
    uint32_t combine, render;
    uint8_t prim[4], env[4];
    const void *pack;
    uint32_t frame, palette, wrap_s, wrap_t;
    uint32_t scale_s, scale_t;
    R_TextureHandle direct;         /* a texture handed over as pixels (native_material_intensity), or none */
    uint32_t direct_w, direct_h;
} Capture;

static Capture capture = {.scale_s = 65536u, .scale_t = 65536u, .direct = R_TEXTURE_NONE};

void native_material_begin(void) {
    const uint32_t s = capture.scale_s, t = capture.scale_t;
    memset(&capture, 0, sizeof capture);
    capture.scale_s = s;
    capture.scale_t = t;
    capture.direct = R_TEXTURE_NONE;
}

void native_material_zbuffer(bool on) { capture.no_zbuffer = !on; }

void native_material_intensity(const void *texels, uint32_t width, uint32_t height) {
    capture.textured = false;
    capture.pack = NULL;
    capture.direct = R_TEXTURE_NONE;
    if (!texels || !width || !height || width > 1024 || height > 1024)
        return;
    uint8_t *rgba = malloc((size_t)width * height * 4);
    if (!rgba)
        return;
    for (size_t i = 0; i < (size_t)width * height; ++i) /* I8: the intensity in every channel, alpha too */
        memset(rgba + i * 4, ((const uint8_t *)texels)[i], 4);
    capture.direct = R_RegisterTexture(width, height, rgba); /* equal pixels register once */
    free(rgba);
    capture.direct_w = width;
    capture.direct_h = height;
    capture.wrap_s = capture.wrap_t = 2u; /* clamped, as the cartridge's mask tile */
}
void native_material_combine(uint32_t mode) {
    capture.combine = mode;
    capture.combine_set = true;
}
void native_material_render(uint32_t c1, uint32_t c2) {
    capture.render = c1 | c2;
    capture.render_set = true;
}
void native_material_prim(uint32_t r, uint32_t g, uint32_t b, uint32_t a) {
    capture.prim[0] = (uint8_t)r, capture.prim[1] = (uint8_t)g, capture.prim[2] = (uint8_t)b, capture.prim[3] = (uint8_t)a;
}
void native_material_env(uint32_t r, uint32_t g, uint32_t b, uint32_t a) {
    capture.env[0] = (uint8_t)r, capture.env[1] = (uint8_t)g, capture.env[2] = (uint8_t)b, capture.env[3] = (uint8_t)a;
}

enum { OML_SETOTHERMODE_L = 0xE2, OML_RENDER_SHIFT = 3 };
static uint32_t other_mode_l; /* the low other mode word as the game's commands left it */

void native_gbi_other_mode(unsigned int cmd, unsigned int sft, unsigned int len, unsigned int data) {
    if (cmd != OML_SETOTHERMODE_L || !len || sft >= 32u || len > 32u - sft)
        return;
    const uint32_t mask = (len == 32u ? 0xFFFFFFFFu : ((1u << len) - 1u)) << sft;
    other_mode_l = (other_mode_l & ~mask) | (data & mask);
    if (sft + len > OML_RENDER_SHIFT) /* the command touched the render mode */
        native_material_render(other_mode_l & ~((1u << OML_RENDER_SHIFT) - 1u), 0);
}
void native_gbi_prim(unsigned int rgba) { native_material_prim(rgba >> 24, rgba >> 16 & 255u, rgba >> 8 & 255u, rgba & 255u); }
void native_gbi_env(unsigned int rgba) { native_material_env(rgba >> 24, rgba >> 16 & 255u, rgba >> 8 & 255u, rgba & 255u); }
void native_material_texture(const void *pack, uint32_t frame, uint32_t palette, uint32_t wrap_s, uint32_t wrap_t) {
    capture.pack = pack;
    capture.frame = frame;
    capture.palette = palette;
    capture.wrap_s = wrap_s;
    capture.wrap_t = wrap_t;
    capture.textured = pack != NULL;
    capture.direct = R_TEXTURE_NONE;
}
typedef struct {
    bool set;
    float ambient[3], color[3], dir[3];
} LightCapture;
static LightCapture lights;

void native_material_lights(const void *ambient, const void *directional) {
    if (!ambient || !directional) {
        lights.set = false;
        return;
    }
    const uint8_t *a = ambient, *d = directional;
    float n[3];
    for (int k = 0; k < 3; ++k) {
        lights.ambient[k] = (float)a[k] / 255.0f;
        lights.color[k] = (float)d[k] / 255.0f;
        n[k] = (float)(int8_t)d[8 + k];
    }
    const float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    for (int k = 0; k < 3; ++k)
        lights.dir[k] = len > 0.0f ? n[k] / len : 0.0f;
    lights.set = true;
}

void native_material_untextured(void) {
    capture.textured = false;
    capture.pack = NULL;
    capture.direct = R_TEXTURE_NONE;
}
void native_material_scale(uint32_t scale_s, uint32_t scale_t) {
    capture.scale_s = scale_s;
    capture.scale_t = scale_t;
}

/* The textures decoded so far, by pack, frame, palette and the pack's check. */
typedef struct {
    uintptr_t pack;
    uint64_t check;
    uint32_t frame, palette, width, height;
    R_TextureHandle handle;
    uint64_t epoch;
} KeptTexture;
static KeptTexture *kept_textures;
static size_t kept_texture_count, kept_texture_capacity;

static R_TextureHandle capture_texture(uint32_t *width, uint32_t *height) {
    const size_t bytes = pack_size(capture.pack);
    if (!bytes) {
        static unsigned rejected;
        if (capture.pack && ++rejected <= 10) { /* the first texture packs that read as no pack, with their first words */
            int32_t w[4];
            memcpy(w, capture.pack, sizeof w);
            fprintf(stderr, "native-model: texture pack %p frame %u is no pack: %d %d %d %d\n", capture.pack,
                    capture.frame, w[0], w[1], w[2], w[3]);
        }
        return R_TEXTURE_NONE;
    }
    const uint64_t check = pack_check(capture.pack, bytes), epoch = R_RegistryEpoch();
    for (size_t i = 0; i < kept_texture_count; ++i) {
        KeptTexture *k = &kept_textures[i];
        if (k->pack == (uintptr_t)capture.pack && k->frame == capture.frame && k->palette == capture.palette &&
            k->check == check && k->epoch == epoch) {
            *width = k->width;
            *height = k->height;
            return k->handle;
        }
    }
    const R_TextureHandle handle = native_model_texture(capture.pack, bytes, capture.frame, capture.palette, width, height);
    static unsigned long decoded;
    if (++decoded <= 20 || decoded % 500 == 0) /* the first frames decoded and then a count, to read what a run loads */
        fprintf(stderr, "native-model: texture %lu pack %p frame %u palette %u -> %u (%ux%u), kept %zu\n", decoded,
                capture.pack, capture.frame, capture.palette, handle, handle != R_TEXTURE_NONE ? *width : 0u,
                handle != R_TEXTURE_NONE ? *height : 0u, kept_texture_count);
    if (handle != R_TEXTURE_NONE &&
        grow((void **)&kept_textures, &kept_texture_capacity, kept_texture_count + 1, sizeof *kept_textures))
        kept_textures[kept_texture_count++] =
            (KeptTexture){(uintptr_t)capture.pack, check, capture.frame, capture.palette, *width, *height, handle, epoch};
    return handle;
}

static uint32_t wrap_of(uint32_t g_tx) { return (g_tx & 2u) ? R_WRAP_CLAMP : (g_tx & 1u) ? R_WRAP_MIRROR : R_WRAP_REPEAT; }

/* The wrap the tile lists of formats 4 and 5 set in place of the loader's: RGBA16 repeats, or mirrors both ways when the
 * loader asks to mirror s, and I4 always repeats. Other formats keep the loader's wrap. */
static void fixed_wrap(uint32_t *wrap_s, uint32_t *wrap_t) {
    const uint8_t *info;
    size_t info_bytes;
    const size_t bytes = pack_size(capture.pack);
    if (!bytes || !native_model_pack_section(capture.pack, bytes, 0, &info, &info_bytes) || info_bytes < 1)
        return;
    if (info[0] == 4)
        *wrap_s = *wrap_t = (capture.wrap_s & 1u) ? 1u : 0u;
    else if (info[0] == 5)
        *wrap_s = *wrap_t = 0u;
}

/* Materials the native path could not build, by reason: no combine mode chosen, texture not decoded, combine mode not
 * modelled. */
static unsigned long material_refused[3];

bool native_material_build(NativeModelMaterial *out) {
    if (!out || !capture.combine_set) {
        material_refused[0]++;
        return false;
    }
    uint32_t w = 1, h = 1;
    R_TextureHandle texture = R_TEXTURE_NONE;
    if (capture.direct != R_TEXTURE_NONE) {
        texture = capture.direct;
        w = capture.direct_w;
        h = capture.direct_h;
    } else if (capture.textured && (texture = capture_texture(&w, &h)) == R_TEXTURE_NONE) {
        material_refused[1]++;
        return false;
    }
    R_MaterialDef def = R_MaterialDefault(texture);
    if (!native_model_combine_mode(capture.combine, &def.state)) {
        material_refused[2]++;
        return false;
    }
    if (capture.render_set)
        native_model_render_mode(capture.render, !capture.no_zbuffer, &def.state);
    uint32_t wrap_s = capture.wrap_s, wrap_t = capture.wrap_t;
    if (capture.direct == R_TEXTURE_NONE && capture.textured)
        fixed_wrap(&wrap_s, &wrap_t);
    def.state.sampler.wrap_u = wrap_of(wrap_s);
    def.state.sampler.wrap_v = wrap_of(wrap_t);
    out->material = R_RegisterMaterial(&def);
    if (out->material == R_MATERIAL_NONE)
        return false;
    out->tex = (NativeModelTexFrame){(float)w, (float)h, capture.scale_s, capture.scale_t};
    for (int k = 0; k < 4; ++k) {
        out->prim[k] = (float)capture.prim[k] / 255.0f;
        out->env[k] = (float)capture.env[k] / 255.0f;
    }
    return true;
}

typedef struct {
    bool projection_set, viewport_set, modelview_set, scissor_set;
    float projection[16]; /* guest row major, row vectors: the same memory is the column major matrix of column vectors */
    float modelview[16];  /* the same layout */
    R_Viewport viewport;
    R_Scissor scissor;    /* quarter pixels of the colour image */
    float ref_width, ref_height;
    uint32_t image_width; /* the colour image the list draws into, 0 before one is named */
    /* the records the projection and the modelview were loaded from, NULL after a multiply: the frame interpolation's
     * samples are keyed by them */
    const void *projection_record, *modelview_record;
} ViewCapture;
static ViewCapture view;

/* The inverse of a row major 4x4 matrix by Gauss-Jordan elimination. False for a singular one. */
static bool invert_rows(const float in[16], float out[16]) {
    float a[4][8];
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 8; ++c)
            a[r][c] = c < 4 ? in[r * 4 + c] : (c - 4 == r ? 1.0f : 0.0f);
    for (int c = 0; c < 4; ++c) {
        int pivot = c;
        for (int r = c + 1; r < 4; ++r)
            if (fabsf(a[r][c]) > fabsf(a[pivot][c]))
                pivot = r;
        if (fabsf(a[pivot][c]) < 1e-12f)
            return false;
        for (int k = 0; k < 8; ++k) {
            const float t = a[c][k];
            a[c][k] = a[pivot][k];
            a[pivot][k] = t;
        }
        const float scale = 1.0f / a[c][c];
        for (int k = 0; k < 8; ++k)
            a[c][k] *= scale;
        for (int r = 0; r < 4; ++r)
            if (r != c && a[r][c] != 0.0f) {
                const float f = a[r][c];
                for (int k = 0; k < 8; ++k)
                    a[r][k] -= f * a[c][k];
            }
    }
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            out[r * 4 + c] = a[r][4 + c];
    return true;
}

/* Sets the frame of a draw whose positions were posed in eye space by the matrices of a tick: they are taken back into
 * the space of the reference matrix ref (the record ref_record), which becomes the draw's model matrix, so the frame
 * interpolation can move the draw between ticks by that record's sample, and the projection by the loaded projection
 * record's sample, which also carries the late mouse look. factors holds two and must live as long as the draw is built. */
static void attach_frame(R_NativeDraw *draw, R_Vertex *vertices, size_t count, const float ref[16], const void *ref_record,
                         R_NativeInterpFactor factors[2]) {
    float inv[16];
    if (!invert_rows(ref, inv))
        return; /* the eye space positions stay, with identity matrices: no interpolation */
    for (size_t i = 0; i < count; ++i) {
        const float x = vertices[i].position[0], y = vertices[i].position[1], z = vertices[i].position[2];
        for (int k = 0; k < 3; ++k)
            vertices[i].position[k] = x * inv[k] + y * inv[4 + k] + z * inv[8 + k] + inv[12 + k];
    }
    memcpy(draw->model, ref, sizeof draw->model); /* row major rows: the column major matrix of the same memory */
    if (ref_record && native_render_sample(ref_record, &factors[0])) {
        draw->model_factors = &factors[0];
        draw->model_factor_count = 1;
    }
    if (view.projection_record && native_render_sample(view.projection_record, &factors[1])) {
        draw->projection_factors = &factors[1];
        draw->projection_factor_count = 1;
    }
}

/* The design space a viewport or scissor of the current colour image is measured on: its quarter pixels. The menu
 * surface is 284 by 222, every other image 4:3, and 320 wide when none was named. */
static void view_reference(float *width, float *height) {
    const float w = view.image_width >= 64 ? (float)view.image_width : 320.0f;
    *width = w * 4.0f;
    *height = (w == 284.0f ? 222.0f : w * 0.75f) * 4.0f;
}

/* The loaded viewport and scissor of a native draw, in the design space they were loaded on. */
static void apply_view(R_NativeDraw *draw) {
    if (!view.viewport_set && !view.scissor_set)
        return;
    view_reference(&draw->ref_width, &draw->ref_height);
    if (view.viewport_set)
        draw->viewport = view.viewport;
    if (view.scissor_set)
        draw->scissor = view.scissor;
}

static void multiply_rows(float out[16], const float a[16], const float b[16]) {
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            out[r * 4 + c] = a[r * 4] * b[c] + a[r * 4 + 1] * b[4 + c] + a[r * 4 + 2] * b[8 + c] + a[r * 4 + 3] * b[12 + c];
}

void native_gbi_matrix(const void *record, unsigned int param) {
    enum { MTX_PROJECTION = 4, MTX_LOAD = 2 };
    float m[16], product[16];
    if (!record)
        return;
    native_model_matrix_from_fixed(record, m);
    float *target = (param & MTX_PROJECTION) ? view.projection : view.modelview;
    bool *set = (param & MTX_PROJECTION) ? &view.projection_set : &view.modelview_set;
    const void **source = (param & MTX_PROJECTION) ? &view.projection_record : &view.modelview_record;
    if ((param & MTX_LOAD) || !*set) {
        memcpy(target, m, sizeof m);
        *source = record;
    } else { /* a multiply: the new matrix applies before the one loaded, as row vectors take them */
        multiply_rows(product, m, target);
        memcpy(target, product, sizeof product);
        *source = NULL; /* a product of records: no one sample moves it */
    }
    *set = true;
}

void native_gbi_color_image(unsigned int width) { view.image_width = width; }

void native_gbi_viewport(const void *record) {
    int16_t vp[8];
    if (!record)
        return;
    memcpy(vp, record, sizeof vp);
    float ref_w, ref_h;
    view_reference(&ref_w, &ref_h);
    const float sx = vp[0], sy = vp[1], tx = vp[4], ty = vp[5];
    const float x = tx - sx, y = ty - sy, w = 2.0f * sx, h = 2.0f * sy;
    view.viewport = (R_Viewport){x, y, w, h, 0.0f, 1.0f, true};
    /* a viewport that covers the whole colour image is no viewport */
    if (x <= 0.0f && y <= 0.0f && x + w >= ref_w && y + h >= ref_h)
        view.viewport.enabled = false;
    view.viewport_set = true;
}

void native_gbi_scissor(unsigned int ulx, unsigned int uly, unsigned int lrx, unsigned int lry) {
    float ref_w, ref_h;
    view_reference(&ref_w, &ref_h);
    view.scissor = (R_Scissor){(int32_t)ulx, (int32_t)uly, lrx > ulx ? lrx - ulx : 0u, lry > uly ? lry - uly : 0u, true};
    /* a scissor that covers the whole colour image is none */
    if (ulx == 0 && uly == 0 && (float)lrx >= ref_w && (float)lry >= ref_h)
        view.scissor.enabled = false;
    view.scissor_set = true;
}

void native_view_projection(const void *record) {
    if (!record)
        return;
    native_model_matrix_from_fixed(record, view.projection);
    view.projection_set = true;
    view.projection_record = record;
}

void native_view_reset(void) { memset(&view, 0, sizeof view); }

/* Stores a native draw in the renderer's draw store and returns its id (render/native_render.h). */
static uint64_t store_draw(const R_NativeDraw *draw) { return n64c_native_render_submit_draw(draw); }

void native_view_modelview(const void *record) {
    if (!record)
        return;
    native_model_matrix_from_fixed(record, view.modelview);
    view.modelview_set = true;
    view.modelview_record = record;
}

static int recording;

uint64_t native_model_submit_vertices(const void *records, uint32_t count, const uint16_t *indices, uint32_t index_count) {
    const NativeVertexRun run = {records, count, NULL};
    return native_model_submit_runs(&run, 1, indices, index_count);
}

uint64_t native_model_submit_runs(const NativeVertexRun *runs, uint32_t run_count, const uint16_t *indices,
                                  uint32_t index_count) {
    NativeModelMaterial material;
    uint32_t count = 0;
    bool needs_modelview = false;
    for (uint32_t r = 0; runs && r < run_count; ++r) {
        if (!runs[r].records || !runs[r].count)
            return 0;
        count += runs[r].count;
        needs_modelview |= runs[r].matrix == NULL;
    }
    if (recording || !count || !indices || !index_count || !view.projection_set ||
        (needs_modelview && !view.modelview_set) || !native_material_build(&material))
        return 0;
    for (uint32_t i = 0; i < index_count; ++i)
        if (indices[i] >= count)
            return 0;
    R_Vertex *vertices = malloc(count * sizeof *vertices);
    uint32_t *wide = malloc(index_count * sizeof *wide);
    uint64_t id = 0;
    if (vertices && wide) {
        const float ss = (float)material.tex.scale_s / 65536.0f / material.tex.width;
        const float st = (float)material.tex.scale_t / 65536.0f / material.tex.height;
        float own[16];
        const float *m = view.modelview;
        uint32_t run = 0, in_run = 0;
        for (uint32_t i = 0; i < count; ++i, ++in_run) {
            if (i == 0 || in_run == runs[run].count) { /* a new run and the matrix it is posed by */
                if (i != 0) {
                    ++run;
                    in_run = 0;
                }
                if (runs[run].matrix) {
                    native_model_matrix_from_fixed(runs[run].matrix, own);
                    m = own;
                } else {
                    m = view.modelview;
                }
            }
            const uint8_t *r = (const uint8_t *)runs[run].records + (size_t)in_run * RECORD_BYTES;
            int16_t p[3], t[2];
            memcpy(p, r, 6);
            memcpy(t, r + 8, 4);
            const float x = p[0], y = p[1], z = p[2];
            vertices[i].position[0] = x * m[0] + y * m[4] + z * m[8] + m[12];
            vertices[i].position[1] = x * m[1] + y * m[5] + z * m[9] + m[13];
            vertices[i].position[2] = x * m[2] + y * m[6] + z * m[10] + m[14];
            for (int k = 0; k < 4; ++k)
                vertices[i].color[k] = (float)r[12 + k] / 255.0f;
            vertices[i].uv[0] = (float)t[0] / 32.0f * ss; /* s10.5 texels times the G_TEXTURE scale */
            vertices[i].uv[1] = (float)t[1] / 32.0f * st;
        }
        for (uint32_t i = 0; i < index_count; ++i)
            wide[i] = indices[i];
        R_NativeDraw draw;
        R_NativeDrawInit(&draw);
        draw.vertices = vertices;
        draw.vertex_count = count;
        draw.indices = wide;
        draw.index_count = index_count;
        draw.material = material.material;
        memcpy(draw.projection, view.projection, sizeof draw.projection);
        apply_view(&draw);
        draw.override_colors = true;
        memcpy(draw.prim_color, material.prim, sizeof draw.prim_color);
        memcpy(draw.env_color, material.env, sizeof draw.env_color);
        /* the first run's matrix is the frame the interpolation moves the draw by */
        float first[16];
        const float *ref = view.modelview;
        const void *ref_record = view.modelview_record;
        if (runs[0].matrix) {
            native_model_matrix_from_fixed(runs[0].matrix, first);
            ref = first;
            ref_record = runs[0].matrix;
        }
        R_NativeInterpFactor factors[2];
        attach_frame(&draw, vertices, count, ref, ref_record, factors);
        id = store_draw(&draw);
    }
    free(vertices);
    free(wide);
    return id;
}

static uint64_t submit_part(const NativeModel *model, uint32_t part, const void *bones, uint32_t bone_count, bool lit);
/* Parts kept on their display lists, by reason: no model kept, no such part, no projection, lit with no lights, bones,
 * material, a kept list being recorded. */
static unsigned long refused[7];

void native_model_recording(bool on) {
    recording += on ? 1 : -1;
    if (recording < 0)
        recording = 0;
}

uint64_t native_model_submit_list(const void *list, const void *bones, uint32_t bone_count, bool lit,
                                  const void *vertex_base) {
    uintptr_t expanded = 0;
    uint32_t part = 0;
    if (!list)
        return 0;
    pthread_mutex_lock(&kept_lock);
    for (size_t m = 0; m < kept_count && !expanded; ++m)
        for (size_t p = 0; p < kept[m].model.part_count; ++p)
            if (kept[m].model.parts[p].list == list) {
                expanded = kept[m].expanded;
                part = (uint32_t)p;
                break;
            }
    pthread_mutex_unlock(&kept_lock);
    /* the submit finds the model again by its expanded pack and its check, so a reused address draws nothing stale */
    return expanded ? native_model_submit_part((const void *)expanded, part, bones, bone_count, lit, vertex_base) : 0;
}

/* ---- kept lists of native part draws (native_replay_*) */
typedef struct {
    uintptr_t expanded;
    uint32_t part, bone_count;
    const void *bones, *vertex_base;
    bool lit;
    NativeModelMaterial material;
    LightCapture lights;
} ReplayEntry;
typedef struct {
    uintptr_t key;
    ReplayEntry *entries;
    size_t count, capacity;
    bool valid;
} Replay;
static Replay *replays;
static size_t replay_count, replay_capacity;
static Replay *replay_open; /* the replay being recorded, NULL when none */
static const NativeModelMaterial *material_override;

static Replay *find_replay(uintptr_t key, bool create) {
    for (size_t i = 0; i < replay_count; ++i)
        if (replays[i].key == key)
            return &replays[i];
    if (!create || !grow((void **)&replays, &replay_capacity, replay_count + 1, sizeof *replays))
        return NULL;
    replays[replay_count] = (Replay){.key = key};
    return &replays[replay_count++];
}

void native_replay_begin(const void *key) {
    replay_open = key ? find_replay((uintptr_t)key, true) : NULL;
    if (replay_open) {
        replay_open->count = 0;
        replay_open->valid = true;
    }
}

void native_replay_end(void) { replay_open = NULL; }

/* Records the part draw into the open replay with the material and lights chosen now. */
static void replay_record(const void *expanded, uint32_t part, const void *bones, uint32_t bone_count, bool lit,
                          const void *vertex_base) {
    ReplayEntry e = {(uintptr_t)expanded, part, bone_count, bones, vertex_base, lit, {0}, lights};
    if (!native_material_build(&e.material) || (lit && !lights.set) ||
        !grow((void **)&replay_open->entries, &replay_open->capacity, replay_open->count + 1, sizeof e)) {
        replay_open->valid = false; /* a part the native path cannot draw: the whole kept list stays on its display list */
        return;
    }
    replay_open->entries[replay_open->count++] = e;
}

size_t native_replay_submit(const void *key, const void *at) {
    Replay *r = key ? find_replay((uintptr_t)key, false) : NULL;
    if (!r || !r->valid || !r->count || !view.projection_set || recording || replay_open)
        return 0;
    for (size_t i = 0; i < r->count; ++i) /* every part must still be kept, or none is drawn natively */
        if (!native_model_find((const void *)r->entries[i].expanded))
            return 0;
    const LightCapture saved = lights;
    size_t drawn = 0;
    for (size_t i = 0; i < r->count; ++i) {
        const ReplayEntry *e = &r->entries[i];
        lights = e->lights;
        material_override = &e->material;
        const uint64_t id = native_model_submit_part((const void *)e->expanded, e->part, e->bones, e->bone_count, e->lit,
                                                     e->vertex_base);
        material_override = NULL;
        if (id) {
            native_queue_draw(at, id);
            ++drawn;
        }
    }
    lights = saved;
    return drawn;
}

uint64_t native_model_submit_part(const void *expanded, uint32_t part, const void *bones, uint32_t bone_count,
                                       bool lit, const void *vertex_base) {
    if (replay_open) { /* the game records a kept list: the part keeps its display list call and joins the replay */
        replay_record(expanded, part, bones, bone_count, lit, vertex_base);
        return 0;
    }
    const NativeModel *model = native_model_find(expanded);
    NativeModel swapped_model;
    NativeModelVertex *swapped = NULL;
    if (model && vertex_base && model->vertex_count) {
        /* another vertex buffer of the same layout stands in for section 0: its positions and colours, the model's
         * triangles, bones and texture coordinates */
        swapped = malloc(model->vertex_count * sizeof *swapped);
        if (!swapped)
            return 0;
        const uint8_t *records = (const uint8_t *)vertex_base + VERTEX_HEADER;
        for (size_t i = 0; i < model->vertex_count; ++i) {
            swapped[i] = model->vertices[i];
            memcpy(swapped[i].pos, records + (size_t)swapped[i].record * RECORD_BYTES, 6);
            memcpy(swapped[i].color, records + (size_t)swapped[i].record * RECORD_BYTES + 12, 4);
        }
        swapped_model = *model;
        swapped_model.vertices = swapped;
        model = &swapped_model;
    }
    const uint64_t id = submit_part(model, part, bones, bone_count, lit);
    free(swapped);
    static unsigned long tried, drawn;
    ++tried;
    drawn += id != 0;
    if (tried == 1 || tried % 1000 == 0) /* how much of the model parts the native path draws */
        fprintf(stderr,
                "native-model: parts tried %lu drawn %lu, models kept %zu, kept on lists for no model %lu, no part %lu, "
                "no projection %lu, no lights %lu, bones %lu, material %lu (no combine %lu, texture %lu, combine mode %lu), "
                "recorded %lu\n",
                tried, drawn, native_model_count(), refused[0], refused[1], refused[2], refused[3], refused[4],
                refused[5], material_refused[0], material_refused[1], material_refused[2], refused[6]);
    return id;
}

static uint64_t submit_part(const NativeModel *model, uint32_t part, const void *bones, uint32_t bone_count, bool lit) {
    NativeModelMaterial material;
    if (model && bone_count == 0) /* the matrix array of a segment: as many records as the model selects */
        bone_count = model->bone_count ? model->bone_count : 1;
    const bool shaded = lit || lights.set;
    const int why = recording                                                      ? 6
                    : !model                                                       ? 0
                    : part >= model->part_count || !model->parts[part].index_count ? 1
                    : !view.projection_set                                         ? 2
                    : shaded && !lights.set                                        ? 3
                    : !bones || !bone_count || (model->bone_count > bone_count && bone_count != 1) ? 4
                    : !(material_override ? (material = *material_override, true) : native_material_build(&material)) ? 5
                                                                                   : -1;
    if (why >= 0) {
        refused[why]++;
        return 0;
    }
    float (*matrices)[16] = malloc((size_t)bone_count * sizeof *matrices);
    float (*posed)[3] = malloc((model->vertex_count ? model->vertex_count : 1) * sizeof *posed);
    R_Vertex *vertices = malloc((model->vertex_count ? model->vertex_count : 1) * sizeof *vertices);
    uint32_t *indices = malloc(model->parts[part].index_count * sizeof *indices);
    uint64_t id = 0;
    if (matrices && posed && vertices && indices) {
        for (uint32_t b = 0; b < bone_count; ++b)
            native_model_matrix_from_fixed((const uint8_t *)bones + (size_t)b * 64, matrices[b]);
        if (bone_count == 1) {
            /* one record poses every vertex, whatever bone it names */
            for (size_t i = 0; i < model->vertex_count; ++i) {
                const NativeModelVertex *v = &model->vertices[i];
                const float x = v->pos[0], y = v->pos[1], z = v->pos[2], *m = matrices[0];
                posed[i][0] = x * m[0] + y * m[4] + z * m[8] + m[12];
                posed[i][1] = x * m[1] + y * m[5] + z * m[9] + m[13];
                posed[i][2] = x * m[2] + y * m[6] + z * m[10] + m[14];
            }
        } else {
            native_model_skin(model, (const float (*)[16])matrices, bone_count, posed);
        }
        R_NativeDraw draw;
        if (native_model_part_draw(model, part, (const float (*)[3])posed, &material.tex, material.material, vertices,
                                 indices, &draw)) {
            for (size_t i = 0; shaded && i < model->vertex_count; ++i) {
                /* the colour bytes are a signed normal: pose it, then light it as the RSP does */
                const NativeModelVertex *v = &model->vertices[i];
                const float *m = bone_count == 1 ? matrices[0] : v->bone < bone_count ? matrices[v->bone] : NULL;
                float n[3] = {(float)(int8_t)v->color[0], (float)(int8_t)v->color[1], (float)(int8_t)v->color[2]}, p[3];
                for (int k = 0; k < 3; ++k)
                    p[k] = m ? n[0] * m[k] + n[1] * m[4 + k] + n[2] * m[8 + k] : n[k];
                const float len = sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
                float cosine = len > 0.0f ? (p[0] * lights.dir[0] + p[1] * lights.dir[1] + p[2] * lights.dir[2]) / len : 0.0f;
                if (cosine < 0.0f)
                    cosine = 0.0f;
                for (int k = 0; k < 3; ++k) {
                    const float c = lights.ambient[k] + lights.color[k] * cosine;
                    vertices[i].color[k] = c > 1.0f ? 1.0f : c;
                }
            }
            memcpy(draw.projection, view.projection, sizeof draw.projection);
            apply_view(&draw);
            draw.override_colors = true;
            memcpy(draw.prim_color, material.prim, sizeof draw.prim_color);
            memcpy(draw.env_color, material.env, sizeof draw.env_color);
            /* the bone of the part's first triangle is the frame the interpolation moves it by */
            const uint32_t first_bone = bone_count > 1 ? model->vertices[indices[0]].bone : 0;
            const uint32_t ref = first_bone < bone_count ? first_bone : 0;
            R_NativeInterpFactor factors[2];
            attach_frame(&draw, vertices, model->vertex_count, matrices[ref], (const uint8_t *)bones + (size_t)ref * 64,
                         factors);
            id = store_draw(&draw);
        }
    }
    free(matrices);
    free(posed);
    free(vertices);
    free(indices);
    return id;
}
