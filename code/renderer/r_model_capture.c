/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The load time model converter (r_model_capture.h). */
#include "r_model_capture.h"
#include "r_queue.h"
#include "r_render.h"
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SLOTS = 32, RECORD_BYTES = 16, VERTEX_HEADER = 8 };

bool R_CaptureModelPackSection(const uint8_t *pack, size_t pack_bytes, uint32_t index, const uint8_t **data, size_t *bytes) {
    int32_t count, begin, end;
    if (!pack || pack_bytes < 4)
        return false;
    memcpy(&count, pack, 4);
    /* count sections have count + 1 offsets: a section ends where the next starts, the last at the closing offset. */
    if (count < 0 || index >= (uint32_t)count || 4 + ((size_t)index + 2) * 4 > pack_bytes)
        return false;
    memcpy(&begin, pack + 4 + (size_t)index * 4, 4);
    memcpy(&end, pack + 4 + ((size_t)index + 1) * 4, 4);
    /* no closing offset: the last section runs to the pack's end. A rebuilt block leaves the word where it would be
     * as the allocation held it, so any value that is no end inside the pack counts as none. */
    if (index + 1 == (uint32_t)count && (end <= begin || (size_t)end > pack_bytes))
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

static int32_t add_vertex(R_CaptureModel *m, size_t *capacity, const R_CaptureModelVertex *v) {
    if (!grow((void **)&m->vertices, capacity, m->vertex_count + 1, sizeof *m->vertices))
        return -1;
    m->vertices[m->vertex_count] = *v;
    return (int32_t)m->vertex_count++;
}

static bool add_index(R_CaptureModel *m, size_t *capacity, uint32_t index) {
    if (!grow((void **)&m->indices, capacity, m->index_count + 1, sizeof *m->indices))
        return false;
    m->indices[m->index_count++] = index;
    return true;
}

static void read_record(const uint8_t *records, size_t index, uint16_t bone, R_CaptureModelVertex *v) {
    const uint8_t *record = records + index * RECORD_BYTES;
    memcpy(v->pos, record, 6);
    memcpy(v->st, record + 8, 4);
    memcpy(v->color, record + 12, 4);
    v->bone = bone;
    v->st_final = 0;
    v->record = (uint32_t)index;
}

/* vcap and icap are the capacities the decode grows the model's arrays into. */
static R_CaptureModelError decode(const uint8_t *in, size_t bytes, const uint8_t *records, size_t record_count, size_t *record,
                             R_CaptureModel *m, size_t *vcap, size_t *icap) {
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
                    return R_CAPTURE_MODEL_TRUNCATED;
                const uint32_t value = (uint32_t)in[at] << 8 | in[at + 1];
                at += 2;
                const uint32_t corner[3] = {value >> 10 & 31, value >> 5 & 31, value & 31};
                for (int k = 0; k < 3; ++k)
                    if (slot[corner[k]] < 0)
                        return R_CAPTURE_MODEL_UNLOADED_SLOT;
                for (int k = 0; k < 3; ++k)
                    if (!add_index(m, icap, (uint32_t)slot[corner[k]]))
                        return R_CAPTURE_MODEL_NO_MEMORY;
            }
            continue;
        }
        switch (tag & 0x60u) {
        case 0x20: {
            if (at + 2 > bytes)
                return R_CAPTURE_MODEL_TRUNCATED;
            const uint32_t value = (uint32_t)in[at] << 8u | in[at + 1];
            at += 2;
            const uint32_t first = value >> 5u & 31u;
            uint32_t n = value & 31u;
            if (n == 0)
                n = 32;
            if (*record + n > record_count)
                return R_CAPTURE_MODEL_PAST_RECORDS;
            for (uint32_t k = 0; k < n; ++k) {
                R_CaptureModelVertex v;
                read_record(records, *record + k, bone, &v);
                const int32_t index = add_vertex(m, vcap, &v);
                if (index < 0)
                    return R_CAPTURE_MODEL_NO_MEMORY;
                slot[(first + k) % SLOTS] = index;
            }
            *record += n;
            break;
        }
        case 0x40:
            if (at + 2 > bytes)
                return R_CAPTURE_MODEL_TRUNCATED;
            bone = in[at + 1];
            if (bone + 1u > m->bone_count)
                m->bone_count = bone + 1u;
            at += 2;
            break;
        case 0x60: {
            /* the tag, then the four bytes of s and t (Geometry_ExpandModelCommands reads five in all) */
            if (at + 5 > bytes)
                return R_CAPTURE_MODEL_TRUNCATED;
            const uint32_t s = tag & 31;
            const uint32_t value = (uint32_t)in[at + 1] << 24 | (uint32_t)in[at + 2] << 16 | (uint32_t)in[at + 3] << 8 |
                                   in[at + 4];
            at += 5;
            if (slot[s] < 0)
                return R_CAPTURE_MODEL_UNLOADED_SLOT;
            R_CaptureModelVertex v = m->vertices[slot[s]];
            v.st[0] = (int16_t)(value >> 16);
            v.st[1] = (int16_t)(value & 0xFFFFu);
            v.st_final = 1;
            const int32_t index = add_vertex(m, vcap, &v);
            if (index < 0)
                return R_CAPTURE_MODEL_NO_MEMORY;
            slot[s] = index; /* earlier triangles keep the vertex they drew with */
            break;
        }
        default:
            return R_CAPTURE_MODEL_UNKNOWN_TAG;
        }
    }
    return R_CAPTURE_MODEL_OK;
}

R_CaptureModelError R_CaptureModelDecodePart(const uint8_t *commands, size_t command_bytes, const uint8_t *records,
                                      size_t record_count, size_t *record, R_CaptureModel *model) {
    if (!commands || !record || !model)
        return R_CAPTURE_MODEL_BAD_PACK;
    /* A capacity no larger than the allocation only costs an early realloc. */
    size_t vcap = model->vertex_count, icap = model->index_count;
    return decode(commands, command_bytes, records, record_count, record, model, &vcap, &icap);
}

void R_CaptureModelFree(R_CaptureModel *model) {
    if (!model)
        return;
    free(model->vertices);
    free(model->indices);
    free(model->parts);
    memset(model, 0, sizeof *model);
}

R_CaptureModelError R_CaptureModelDecode(const uint8_t *pack, size_t pack_bytes, R_CaptureModel *model) {
    const uint8_t *vertex_section, *part_list;
    size_t vertex_bytes, part_list_bytes;
    if (!model)
        return R_CAPTURE_MODEL_BAD_PACK;
    memset(model, 0, sizeof *model);
    if (!R_CaptureModelPackSection(pack, pack_bytes, 0, &vertex_section, &vertex_bytes) ||
        !R_CaptureModelPackSection(pack, pack_bytes, 2, &part_list, &part_list_bytes) || vertex_bytes < VERTEX_HEADER)
        return R_CAPTURE_MODEL_BAD_PACK;
    const uint8_t *records = vertex_section + VERTEX_HEADER;
    const size_t record_count = (vertex_bytes - VERTEX_HEADER) / RECORD_BYTES;
    int32_t part_count;
    if (part_list_bytes < 4)
        return R_CAPTURE_MODEL_BAD_PACK;
    memcpy(&part_count, part_list, 4);
    if (part_count < 0)
        return R_CAPTURE_MODEL_BAD_PACK;
    model->parts = calloc(part_count ? (size_t)part_count : 1, sizeof *model->parts);
    if (!model->parts)
        return R_CAPTURE_MODEL_NO_MEMORY;
    size_t record = 0, vcap = 0, icap = 0;
    R_CaptureModelError error = R_CAPTURE_MODEL_OK;
    for (int32_t i = 0; i < part_count && error == R_CAPTURE_MODEL_OK; ++i) {
        const uint8_t *part, *material, *commands;
        size_t part_bytes, material_bytes, command_bytes;
        if (!R_CaptureModelPackSection(part_list, part_list_bytes, (uint32_t)i, &part, &part_bytes) ||
            !R_CaptureModelPackSection(part, part_bytes, 0, &material, &material_bytes) ||
            !R_CaptureModelPackSection(part, part_bytes, 1, &commands, &command_bytes)) {
            error = R_CAPTURE_MODEL_BAD_PACK;
            break;
        }
        R_CaptureModelPart *p = &model->parts[model->part_count++];
        p->material = material;
        p->material_bytes = material_bytes;
        p->first_index = (uint32_t)model->index_count;
        error = decode(commands, command_bytes, records, record_count, &record, model, &vcap, &icap);
        p->index_count = (uint32_t)(model->index_count - p->first_index);
    }
    model->records_used = record;
    if (error != R_CAPTURE_MODEL_OK)
        R_CaptureModelFree(model);
    return error;
}

void R_CaptureModelMatrixFromFixed(const uint8_t record[64], float out[16]) {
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

static R_CaptureTextureLookup texture_lookup;
static void *texture_lookup_user;

void R_CaptureModelSetTextureLookup(R_CaptureTextureLookup lookup, void *user) {
    texture_lookup = lookup;
    texture_lookup_user = user;
}

/* The picture of one frame of a texture pack in one palette, from the lookup, registered (R_RegisterTexture). The pack
 * is read only for its sections: section 0 the info bytes, section 1 the frames, section 2 the palettes (a pack of count
 * 0 when the format has none). */
static R_TextureHandle lookup_texture(const uint8_t *pack, size_t pack_bytes, uint32_t frame, uint32_t palette,
                                      uint32_t *width, uint32_t *height) {
    const uint8_t *info, *frames, *texels, *palettes, *colours = NULL;
    size_t info_bytes, frames_bytes, texel_bytes, palettes_bytes, colour_bytes = 0;
    const int step = !texture_lookup                                                         ? 1
                     : !R_CaptureModelPackSection(pack, pack_bytes, 0, &info, &info_bytes) ? 2
                     : info_bytes < 4                                                       ? 3
                     : !R_CaptureModelPackSection(pack, pack_bytes, 1, &frames, &frames_bytes) ? 4
                     : !R_CaptureModelPackSection(frames, frames_bytes, frame, &texels, &texel_bytes) ? 5
                                                                                               : 0;
    if (step) {
        static unsigned logged;
        if (++logged <= 8) { /* card xcNMc5gz-DPj: the step a texture pack's sections refuse at, with its table */
            int32_t w[6] = {0};
            memcpy(w, pack, sizeof w);
            fprintf(stderr, "r-capture: texture pack %p refused at step %d, %zu bytes, words %d %d %d %d %d %d\n",
                    (const void *)pack, step, pack_bytes, w[0], w[1], w[2], w[3], w[4], w[5]);
        }
        return R_TEXTURE_NONE;
    }
    if (R_CaptureModelPackSection(pack, pack_bytes, 2, &palettes, &palettes_bytes) &&
        !R_CaptureModelPackSection(palettes, palettes_bytes, palette, &colours, &colour_bytes))
        colours = NULL;
    /* The last section of a pack Textload_PrepareTextureVariation rebuilds has no closing offset, and the word where one
     * would be holds what the allocation held: a small leftover reads as a short section. A frame or palette that is its
     * pack's last section runs on to the end of the section holding the pack, which holds all its bytes; the lookup keys
     * only the bytes the format reads. */
    int32_t frame_count = 0, palette_count = 0;
    memcpy(&frame_count, frames, 4);
    texel_bytes = frame + 1 == (uint32_t)frame_count ? (size_t)(frames + frames_bytes - texels) : texel_bytes;
    if (colours) {
        memcpy(&palette_count, palettes, 4);
        if (palette + 1 == (uint32_t)palette_count)
            colour_bytes = (size_t)(palettes + palettes_bytes - colours);
    }
    uint8_t *rgba = NULL;
    uint32_t w = 0, h = 0;
    if (!texture_lookup(texture_lookup_user, info, texels, texel_bytes, colours, colour_bytes, &w, &h, &rgba))
        return R_TEXTURE_NONE;
    const R_TextureHandle handle = R_RegisterTexture(w, h, rgba);
    free(rgba);
    if (handle != R_TEXTURE_NONE) {
        *width = w;
        *height = h;
    }
    return handle;
}

bool R_CaptureModelPartDraw(const R_CaptureModel *model, size_t part, const float (*posed)[3], const R_CaptureTexFrame *tex,
                          R_MaterialHandle material, R_Vertex *vertices, uint32_t *indices, R_Draw *draw) {
    if (!model || part >= model->part_count || !vertices || !indices || !draw || !model->parts[part].index_count)
        return false;
    const R_CaptureModelPart *p = &model->parts[part];
    const float w = tex && tex->width > 0.0f ? tex->width : 1.0f, h = tex && tex->height > 0.0f ? tex->height : 1.0f;
    const float ss = tex ? (float)tex->scale_s / 65536.0f : 1.0f, st = tex ? (float)tex->scale_t / 65536.0f : 1.0f;
    for (size_t i = 0; i < model->vertex_count; ++i) {
        const R_CaptureModelVertex *v = &model->vertices[i];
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
    R_DrawInit(draw);
    draw->vertices = vertices;
    draw->vertex_count = model->vertex_count;
    draw->indices = indices;
    draw->index_count = p->index_count;
    draw->material = material;
    return true;
}

size_t R_CaptureModelSkin(const R_CaptureModel *model, const float (*bones)[16], size_t bone_count, float (*out)[3]) {
    if (!model || !out)
        return 0;
    for (size_t i = 0; i < model->vertex_count; ++i) {
        const R_CaptureModelVertex *v = &model->vertices[i];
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
 * gDPSetCombineLERP arguments: colour a b c d, alpha a b c d of the first cycle, then the same of the second. The detail
 * texture groups of modes 5, 12, 35, 36 and 37, (TEXEL1 - TEXEL0) * LOD_FRACTION + TEXEL0, are written as their value at
 * fraction 0, which is TEXEL0: the close up look, without the fade toward the detail texture with distance. Modes 26 and
 * 27 read TEXEL1 as a factor, and their materials load one texture into the one tile they set, so the second tile shows
 * that texture too: TEXEL1 is written as TEXEL0. */
enum { K_C, K_T, K_P, K_S, K_E, K_I, K_Z, K_EA, K_CA };
static const uint8_t k_combine_modes[R_CAPTURE_MODEL_COMBINE_MODES][16] = {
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
    /* 26 */ {K_E, K_P, K_T, K_P, K_T, K_Z, K_E, K_Z, K_Z, K_Z, K_Z, K_C, K_Z, K_Z, K_Z, K_C},
    /* 27 */ {K_T, K_Z, K_E, K_Z, K_T, K_Z, K_E, K_Z, K_Z, K_Z, K_Z, K_C, K_Z, K_Z, K_Z, K_C},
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

bool R_CaptureModelCombineMode(uint32_t mode, R_DrawState *state) {
    static const uint32_t input[] = {
        [K_C] = R_CI_COMBINED, [K_T] = R_CI_TEXEL,  [K_P] = R_CI_PRIM,     [K_S] = R_CI_SHADE,
        [K_E] = R_CI_ENV,      [K_I] = R_CI_ONE,    [K_Z] = R_CI_ZERO,     [K_EA] = R_CI_ENV_ALPHA,
        [K_CA] = R_CI_COMBINED_ALPHA};
    if (mode >= R_CAPTURE_MODEL_COMBINE_MODES || !state)
        return false;
    const uint8_t *row = k_combine_modes[mode];
    for (unsigned cycle = 0; cycle < 2; ++cycle)
        for (unsigned channel = 0; channel < 2; ++channel)
            for (unsigned slot = 0; slot < 4; ++slot)
                state->combine[R_COMBINE_SLOT(cycle, channel, slot)] = input[row[cycle * 8 + channel * 4 + slot]];
    state->combiner_mode = R_COMBINER_GUEST;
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
    /* a closing word past the open bound is the allocation's leftover, not an end */
    return end > last && (size_t)(end - last) <= k_open_section ? (size_t)end : (size_t)last + k_open_section;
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
    size_t bytes; /* the pack's size when it was kept */
    uint64_t check;
    R_CaptureModel model;
} KeptModel;

static pthread_mutex_t kept_lock = PTHREAD_MUTEX_INITIALIZER;
static KeptModel *kept;
static size_t kept_count, kept_capacity;

/* A kept model is of the pack's current generation while the memory at its address still holds the pack it was kept
 * from. Once the game reloads or overwrites that memory the pack is another one and the mesh is stale. */
static bool kept_current(const KeptModel *k) {
    const uint8_t *at = (const uint8_t *)k->expanded;
    return pack_size(at) == k->bytes && pack_check(at, k->bytes) == k->check;
}

/* Drops kept[i] and its mesh, keeping the order of the rest. The caller holds kept_lock. */
static void kept_evict(size_t i) {
    R_CaptureModelFree(&kept[i].model);
    memmove(&kept[i], &kept[i + 1], (kept_count - i - 1) * sizeof *kept);
    --kept_count;
}

static bool keep_model(const void *expanded, R_CaptureModel model);

bool R_CaptureModelRememberOverride(const void *expanded) {
    const uint8_t *vertices, *parts, *part, *image;
    size_t bytes = pack_size(expanded), vsize, psize, size, isize;
    uint32_t header[2], dims[2];
    if (!R_CaptureModelPackSection(expanded, bytes, 0, &vertices, &vsize) || vsize < sizeof header ||
        !R_CaptureModelPackSection(expanded, bytes, 2, &parts, &psize) ||
        !R_CaptureModelPackSection(parts, psize, 0, &part, &size) ||
        !R_CaptureModelPackSection(part, size, 1, &image, &isize) || isize != sizeof dims)
        return false;
    memcpy(header, vertices, sizeof header);
    memcpy(dims, image, sizeof dims);
    uint32_t n = header[1];
    if (header[0] != RECORD_BYTES || !n || n % 3 || n > (vsize - sizeof header) / RECORD_BYTES ||
        !!dims[0] != !!dims[1] || dims[0] > 2048 || dims[1] > 2048 ||
        dims[0] * dims[1] * 4 > vsize - sizeof header - n * RECORD_BYTES)
        return false;
    vertices += sizeof header;
    R_CaptureModel m = {.part_count = 1, .vertex_count = n, .index_count = n, .records_used = n,
                        .width = dims[0], .height = dims[1], .rgba = dims[0] ? vertices + n * RECORD_BYTES : NULL};
    m.parts = calloc(1, sizeof *m.parts);
    m.indices = calloc(n, sizeof *m.indices);
    m.vertices = calloc(n, sizeof *m.vertices);
    if (!m.parts || !m.indices || !m.vertices) {
        R_CaptureModelFree(&m);
        return false;
    }
    m.parts->index_count = n;
    for (uint32_t i = 0; i < n; ++i) {
        uint16_t bone;
        memcpy(&bone, vertices + i * RECORD_BYTES + 6, sizeof bone);
        read_record(vertices, i, bone, &m.vertices[i]);
        m.indices[i] = i;
        if (m.bone_count <= bone)
            m.bone_count = bone + 1u;
    }
    return keep_model(expanded, m);
}

bool R_CaptureModelRemember(const void *packed, const void *expanded) {
    const uint8_t *in = packed;
    const size_t in_bytes = pack_size(in);
    R_CaptureModel model;
    const R_CaptureModelError error = R_CaptureModelDecode(in, in_bytes, &model);
    if (error != R_CAPTURE_MODEL_OK) {
        static unsigned refused;
        if (++refused <= 20) /* the first models the decoder refuses and why (R_CaptureModelError) */
            fprintf(stderr, "r-capture: model %p of %zu bytes refused, error %d\n", packed, in_bytes, (int)error);
        return false;
    }
    return keep_model(expanded, model);
}

static bool keep_model(const void *expanded, R_CaptureModel model) {
    const uint8_t *out = expanded, *out_parts;
    const size_t out_bytes = pack_size(out);
    size_t out_parts_bytes;
    if (!R_CaptureModelPackSection(out, out_bytes, 2, &out_parts, &out_parts_bytes)) {
        R_CaptureModelFree(&model);
        return false;
    }
    /* The materials the draws read are the expanded records: the packed ones go with the packed pack. */
    for (size_t i = 0; i < model.part_count; ++i) {
        const uint8_t *part, *material;
        size_t part_bytes, material_bytes;
        if (!R_CaptureModelPackSection(out_parts, out_parts_bytes, (uint32_t)i, &part, &part_bytes) ||
            !R_CaptureModelPackSection(part, part_bytes, 0, &material, &material_bytes)) {
            R_CaptureModelFree(&model);
            return false;
        }
        model.parts[i].material = material;
        model.parts[i].material_bytes = material_bytes;
        model.parts[i].record = part;
    }
    const uint64_t check = pack_check(out, out_bytes);
    pthread_mutex_lock(&kept_lock);
    /* the new pack's memory is its own now: a model kept from any other pack that overlaps it is a past generation */
    for (size_t i = 0; i < kept_count;) {
        const uintptr_t begin = kept[i].expanded, end = begin + kept[i].bytes;
        if (begin != (uintptr_t)expanded && begin < (uintptr_t)expanded + out_bytes && (uintptr_t)expanded < end)
            kept_evict(i);
        else
            ++i;
    }
    KeptModel *slot = NULL;
    for (size_t i = 0; i < kept_count && !slot; ++i)
        if (kept[i].expanded == (uintptr_t)expanded)
            slot = &kept[i];
    if (slot) {
        R_CaptureModelFree(&slot->model);
    } else if (grow((void **)&kept, &kept_capacity, kept_count + 1, sizeof *kept)) {
        slot = &kept[kept_count++];
    }
    if (slot)
        *slot = (KeptModel){(uintptr_t)expanded, out_bytes, check, model};
    pthread_mutex_unlock(&kept_lock);
    if (!slot)
        R_CaptureModelFree(&model);
    return slot != NULL;
}

const R_CaptureModel *R_CaptureModelFind(const void *expanded) {
    const R_CaptureModel *found = NULL;
    pthread_mutex_lock(&kept_lock);
    for (size_t i = 0; i < kept_count; ++i) {
        if (kept[i].expanded != (uintptr_t)expanded)
            continue;
        if (kept_current(&kept[i]))
            found = &kept[i].model;
        else
            kept_evict(i); /* the address holds another generation: the stale mesh goes */
        break;
    }
    pthread_mutex_unlock(&kept_lock);
    return found;
}

bool R_CaptureModelFindPart(const void *record, const void **expanded, uint32_t *part) {
    bool found = false;
    pthread_mutex_lock(&kept_lock);
    for (size_t m = 0; m < kept_count && !found;) {
        const R_CaptureModel *model = &kept[m].model;
        size_t p = 0;
        while (p < model->part_count && model->parts[p].record != record)
            ++p;
        if (p == model->part_count) {
            ++m;
        } else if (kept_current(&kept[m])) {
            *expanded = (const void *)kept[m].expanded;
            *part = (uint32_t)p;
            found = true;
        } else {
            kept_evict(m); /* a past generation's part at this address: drop it and look on */
        }
    }
    pthread_mutex_unlock(&kept_lock);
    return found;
}

size_t R_CaptureModelCount(void) {
    pthread_mutex_lock(&kept_lock);
    const size_t n = kept_count;
    pthread_mutex_unlock(&kept_lock);
    return n;
}

void R_CaptureModelReset(void) {
    pthread_mutex_lock(&kept_lock);
    for (size_t i = 0; i < kept_count; ++i)
        R_CaptureModelFree(&kept[i].model);
    free(kept);
    kept = NULL;
    kept_count = kept_capacity = 0;
    pthread_mutex_unlock(&kept_lock);
}

enum { OML_Z_CMP = 0x10, OML_Z_UPD = 0x20, OML_ZMODE_SHIFT = 10, OML_FORCE_BL = 0x4000 };

void R_CaptureModelRenderMode(uint32_t mode_word, bool zbuffer, R_DrawState *state) {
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
    R_TextureHandle direct;         /* a texture handed over as pixels (R_CaptureMaterialIntensity), or none */
    uint32_t direct_w, direct_h;
} Capture;

static Capture capture = {.scale_s = 65536u, .scale_t = 65536u, .direct = R_TEXTURE_NONE};

void R_CaptureMaterialBegin(void) {
    const uint32_t s = capture.scale_s, t = capture.scale_t;
    memset(&capture, 0, sizeof capture);
    capture.scale_s = s;
    capture.scale_t = t;
    capture.direct = R_TEXTURE_NONE;
}

void R_CaptureMaterialZbuffer(bool on) { capture.no_zbuffer = !on; }

void R_CaptureMaterialIntensity(const void *texels, uint32_t width, uint32_t height) {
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
void R_CaptureMaterialCombine(uint32_t mode) {
    capture.combine = mode;
    capture.combine_set = true;
}
void R_CaptureMaterialRender(uint32_t c1, uint32_t c2) {
    capture.render = c1 | c2;
    capture.render_set = true;
}
void R_CaptureMaterialPrim(uint32_t r, uint32_t g, uint32_t b, uint32_t a) {
    capture.prim[0] = (uint8_t)r, capture.prim[1] = (uint8_t)g, capture.prim[2] = (uint8_t)b, capture.prim[3] = (uint8_t)a;
}
void R_CaptureMaterialEnv(uint32_t r, uint32_t g, uint32_t b, uint32_t a) {
    capture.env[0] = (uint8_t)r, capture.env[1] = (uint8_t)g, capture.env[2] = (uint8_t)b, capture.env[3] = (uint8_t)a;
}

enum { OML_SETOTHERMODE_L = 0xE2, OML_RENDER_SHIFT = 3 };
static uint32_t other_mode_l; /* the low other mode word as the game's commands left it */

void R_CaptureOtherMode(unsigned int cmd, unsigned int sft, unsigned int len, unsigned int data) {
    if (cmd != OML_SETOTHERMODE_L || !len || sft >= 32u || len > 32u - sft)
        return;
    const uint32_t mask = (len == 32u ? 0xFFFFFFFFu : ((1u << len) - 1u)) << sft;
    other_mode_l = (other_mode_l & ~mask) | (data & mask);
    if (sft + len > OML_RENDER_SHIFT) /* the command touched the render mode */
        R_CaptureMaterialRender(other_mode_l & ~((1u << OML_RENDER_SHIFT) - 1u), 0);
}
void R_CapturePrim(unsigned int rgba) { R_CaptureMaterialPrim(rgba >> 24, rgba >> 16 & 255u, rgba >> 8 & 255u, rgba & 255u); }
void R_CaptureEnv(unsigned int rgba) { R_CaptureMaterialEnv(rgba >> 24, rgba >> 16 & 255u, rgba >> 8 & 255u, rgba & 255u); }
void R_CaptureMaterialTexture(const void *pack, uint32_t frame, uint32_t palette, uint32_t wrap_s, uint32_t wrap_t) {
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

void R_CaptureMaterialLights(const void *ambient, const void *directional) {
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

void R_CaptureMaterialUntextured(void) {
    capture.textured = false;
    capture.pack = NULL;
    capture.direct = R_TEXTURE_NONE;
}
void R_CaptureMaterialScale(uint32_t scale_s, uint32_t scale_t) {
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
            fprintf(stderr, "r-capture: texture pack %p frame %u is no pack: %d %d %d %d\n", capture.pack,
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
    const R_TextureHandle handle = lookup_texture(capture.pack, bytes, capture.frame, capture.palette, width, height);
    static unsigned long decoded;
    if (++decoded <= 20 || decoded % 500 == 0) /* the first frames looked up and then a count, to read what a run loads */
        fprintf(stderr, "r-capture: texture %lu pack %p frame %u palette %u -> %u (%ux%u), kept %zu\n", decoded,
                capture.pack, capture.frame, capture.palette, handle, handle != R_TEXTURE_NONE ? *width : 0u,
                handle != R_TEXTURE_NONE ? *height : 0u, kept_texture_count);
    if (handle != R_TEXTURE_NONE &&
        grow((void **)&kept_textures, &kept_texture_capacity, kept_texture_count + 1, sizeof *kept_textures))
        kept_textures[kept_texture_count++] =
            (KeptTexture){(uintptr_t)capture.pack, check, capture.frame, capture.palette, *width, *height, handle, epoch};
    return handle;
}

static uint32_t wrap_of(uint32_t g_tx) { return (g_tx & 2u) ? R_WRAP_CLAMP : (g_tx & 1u) ? R_WRAP_MIRROR : R_WRAP_REPEAT; }

/* Materials the native path could not build, by reason: no combine mode chosen, texture not decoded, combine mode not
 * modelled. */
static unsigned long material_refused[3];

bool R_CaptureMaterialBuild(R_CaptureMaterial *out) {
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
    if (!R_CaptureModelCombineMode(capture.combine, &def.state)) {
        material_refused[2]++;
        return false;
    }
    if (capture.render_set)
        R_CaptureModelRenderMode(capture.render, !capture.no_zbuffer, &def.state);
    def.state.sampler.wrap_u = wrap_of(capture.wrap_s);
    def.state.sampler.wrap_v = wrap_of(capture.wrap_t);
    out->material = R_RegisterMaterial(&def);
    if (out->material == R_MATERIAL_NONE)
        return false;
    out->tex = (R_CaptureTexFrame){(float)w, (float)h, capture.scale_s, capture.scale_t};
    for (int k = 0; k < 4; ++k) {
        out->prim[k] = (float)capture.prim[k] / 255.0f;
        out->env[k] = (float)capture.env[k] / 255.0f;
    }
    return true;
}

typedef struct {
    bool projection_set, viewport_set, modelview_set, scissor_set, preview;
    float projection[16]; /* guest row major, row vectors: the same memory is the column major matrix of column vectors */
    float modelview[16];  /* the same layout */
    R_Viewport viewport;
    R_Scissor scissor;    /* quarter pixels of the active surface */
    uint32_t surface_width, surface_height; /* active framebuffer dimensions in pixels, 0 when unset */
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
static void attach_frame(R_Draw *draw, R_Vertex *vertices, size_t count, const float ref[16], const void *ref_record,
                         R_InterpFactor factors[2]) {
    float inv[16];
    if (!invert_rows(ref, inv))
        return; /* the eye space positions stay, with identity matrices: no interpolation */
    for (size_t i = 0; i < count; ++i) {
        const float x = vertices[i].position[0], y = vertices[i].position[1], z = vertices[i].position[2];
        for (int k = 0; k < 3; ++k)
            vertices[i].position[k] = x * inv[k] + y * inv[4 + k] + z * inv[8 + k] + inv[12 + k];
    }
    memcpy(draw->model, ref, sizeof draw->model); /* row major rows: the column major matrix of the same memory */
    if (ref_record && R_RenderSample(ref_record, &factors[0])) {
        draw->model_factors = &factors[0];
        draw->model_factor_count = 1;
    }
    if (view.projection_record && R_RenderSample(view.projection_record, &factors[1])) {
        draw->projection_factors = &factors[1];
        draw->projection_factor_count = 1;
    }
}

/* The active surface in quarter pixels. Refuses (false) when no surface dimensions were declared. */
static bool view_surface_quarters(float *width, float *height) {
    if (!view.surface_width || !view.surface_height)
        return false;
    *width = (float)view.surface_width * 4.0f;
    *height = (float)view.surface_height * 4.0f;
    return true;
}

/* Applies the active surface, preview state, viewport and scissor to a native draw. False when surface is unset. */
static bool apply_view(R_Draw *draw) {
    if (!view_surface_quarters(&draw->ref_width, &draw->ref_height))
        return false;
    draw->fit_frame = view.preview;
    if (view.viewport_set)
        draw->viewport = view.viewport;
    if (view.scissor_set)
        draw->scissor = view.scissor;
    return true;
}

static void multiply_rows(float out[16], const float a[16], const float b[16]) {
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            out[r * 4 + c] = a[r * 4] * b[c] + a[r * 4 + 1] * b[4 + c] + a[r * 4 + 2] * b[8 + c] + a[r * 4 + 3] * b[12 + c];
}

void R_CaptureMatrix(const void *record, unsigned int param) {
    enum { MTX_PROJECTION = 4, MTX_LOAD = 2 };
    float m[16], product[16];
    if (!record)
        return;
    R_CaptureModelMatrixFromFixed(record, m);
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

void R_CaptureSurface(uint32_t width, uint32_t height) {
    if (!width || !height) {
        view.surface_width = 0;
        view.surface_height = 0;
        return;
    }
    view.surface_width = width;
    view.surface_height = height;
}

void R_CapturePreview(bool active) {
    view.preview = active;
    R_QueuePreview(active);
}

void R_CaptureViewport(const void *record) {
    int16_t vp[8];
    float ref_w, ref_h;
    if (!record || !view_surface_quarters(&ref_w, &ref_h)) {
        view.viewport_set = false;
        return;
    }
    memcpy(vp, record, sizeof vp);
    const float sx = vp[0], sy = vp[1], tx = vp[4], ty = vp[5];
    const float x = tx - sx, y = ty - sy, w = 2.0f * sx, h = 2.0f * sy;
    view.viewport = (R_Viewport){x, y, w, h, 0.0f, 1.0f, true};
    /* a viewport that covers the whole active surface is no viewport */
    if (x <= 0.0f && y <= 0.0f && x + w >= ref_w && y + h >= ref_h)
        view.viewport.enabled = false;
    view.viewport_set = true;
}

void R_CaptureScissor(unsigned int ulx, unsigned int uly, unsigned int lrx, unsigned int lry) {
    float ref_w, ref_h;
    if (!view_surface_quarters(&ref_w, &ref_h)) {
        view.scissor_set = false;
        return;
    }
    view.scissor = (R_Scissor){(int32_t)ulx, (int32_t)uly, lrx > ulx ? lrx - ulx : 0u, lry > uly ? lry - uly : 0u, true};
    /* a scissor that covers the whole active surface is none */
    if (ulx == 0 && uly == 0 && (float)lrx >= ref_w && (float)lry >= ref_h)
        view.scissor.enabled = false;
    view.scissor_set = true;
}

void R_CaptureViewProjection(const void *record) {
    if (!record)
        return;
    R_CaptureModelMatrixFromFixed(record, view.projection);
    view.projection_set = true;
    view.projection_record = record;
}

void R_CaptureViewReset(void) {
    memset(&view, 0, sizeof view);
    R_QueuePreview(false);
}


void R_CaptureViewModelview(const void *record) {
    if (!record)
        return;
    R_CaptureModelMatrixFromFixed(record, view.modelview);
    view.modelview_set = true;
    view.modelview_record = record;
}


bool R_CaptureApplyView(R_Draw *draw) {
    if (!draw || !view.projection_set || !view.modelview_set || !apply_view(draw))
        return false;
    memcpy(draw->projection, view.projection, sizeof draw->projection);
    memcpy(draw->model, view.modelview, sizeof draw->model);
    return true;
}

uint64_t R_CaptureRibbon(const void *first, const void *second, const void *m0, const void *m1,
                         uint32_t count, bool closed) {
    if (count < 2 || count > (UINT16_MAX + 1u) / 2u || !m0 || !m1)
        return 0;
    const R_CaptureVertexRun rows[] = {{first, count, m0}, {second, count, m1}};
    const uint32_t edges = closed ? count : count - 1;
    uint16_t *indices = malloc(6 * edges * sizeof *indices);
    if (!indices)
        return 0;
    for (uint32_t i = 0; i < edges; ++i) {
        const uint32_t next = (i + 1) % count;
        uint16_t *quad = indices + 6 * i;
        quad[0] = quad[3] = (uint16_t)i;
        quad[1] = (uint16_t)(count + i);
        quad[2] = quad[4] = (uint16_t)(count + next);
        quad[5] = (uint16_t)next;
    }
    const uint64_t id = R_CaptureModelSubmitRuns(rows, 2, indices, 6 * edges);
    free(indices);
    return id;
}

uint64_t R_CaptureModelSubmitVertices(const void *records, uint32_t count, const uint16_t *indices, uint32_t index_count) {
    const R_CaptureVertexRun run = {records, count, NULL};
    return R_CaptureModelSubmitRuns(&run, 1, indices, index_count);
}

uint64_t R_CaptureModelSubmitRuns(const R_CaptureVertexRun *runs, uint32_t run_count, const uint16_t *indices,
                                  uint32_t index_count) {
    R_CaptureMaterial material;
    uint32_t count = 0;
    bool needs_modelview = false;
    for (uint32_t r = 0; runs && r < run_count; ++r) {
        if (!runs[r].records || !runs[r].count)
            return 0;
        count += runs[r].count;
        needs_modelview |= runs[r].matrix == NULL;
    }
    if (!count || !indices || !index_count || !view.projection_set || !view.surface_width || !view.surface_height ||
        (needs_modelview && !view.modelview_set) || !R_CaptureMaterialBuild(&material))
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
                    R_CaptureModelMatrixFromFixed(runs[run].matrix, own);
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
        R_Draw draw;
        R_DrawInit(&draw);
        draw.vertices = vertices;
        draw.vertex_count = count;
        draw.indices = wide;
        draw.index_count = index_count;
        draw.material = material.material;
        memcpy(draw.projection, view.projection, sizeof draw.projection);
        if (!apply_view(&draw)) {
            free(vertices);
            free(wide);
            return 0;
        }
        draw.override_colors = true;
        memcpy(draw.prim_color, material.prim, sizeof draw.prim_color);
        memcpy(draw.env_color, material.env, sizeof draw.env_color);
        /* the first run's matrix is the frame the interpolation moves the draw by */
        float first[16];
        const float *ref = view.modelview;
        const void *ref_record = view.modelview_record;
        if (runs[0].matrix) {
            R_CaptureModelMatrixFromFixed(runs[0].matrix, first);
            ref = first;
            ref_record = runs[0].matrix;
        }
        R_InterpFactor factors[2];
        attach_frame(&draw, vertices, count, ref, ref_record, factors);
        id = R_RenderSubmitDraw(&draw);
    }
    free(vertices);
    free(wide);
    return id;
}

static uint64_t submit_part(const R_CaptureModel *model, uint32_t part, const void *bones, uint32_t bone_count, bool lit);
/* Parts kept on their display lists, by reason: no model kept, no such part, no projection, lit with no lights, bones,
 * material, a kept list being recorded. */
static unsigned long refused[7];

/* ---- kept lists of native part draws (native_replay_*) */
typedef struct {
    uintptr_t expanded;
    uint32_t part, bone_count;
    const void *bones, *vertex_base;
    bool lit;
    R_CaptureMaterial material;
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
static const R_CaptureMaterial *material_override;

static Replay *find_replay(uintptr_t key, bool create) {
    for (size_t i = 0; i < replay_count; ++i)
        if (replays[i].key == key)
            return &replays[i];
    if (!create || !grow((void **)&replays, &replay_capacity, replay_count + 1, sizeof *replays))
        return NULL;
    replays[replay_count] = (Replay){.key = key};
    return &replays[replay_count++];
}

void R_CaptureReplayBegin(const void *key) {
    replay_open = key ? find_replay((uintptr_t)key, true) : NULL;
    if (replay_open) {
        replay_open->count = 0;
        replay_open->valid = true;
    }
}

void R_CaptureReplayEnd(void) { replay_open = NULL; }

/* Records the part draw into the open replay with the material and lights chosen now. */
static void replay_record(const void *expanded, uint32_t part, const void *bones, uint32_t bone_count, bool lit,
                          const void *vertex_base) {
    ReplayEntry e = {(uintptr_t)expanded, part, bone_count, bones, vertex_base, lit, {0}, lights};
    if (!R_CaptureMaterialBuild(&e.material) || (lit && !lights.set) ||
        !grow((void **)&replay_open->entries, &replay_open->capacity, replay_open->count + 1, sizeof e)) {
        replay_open->valid = false;
        return;
    }
    replay_open->entries[replay_open->count++] = e;
}

size_t R_CaptureReplaySubmit(const void *key, const void *at) {
    Replay *r = key ? find_replay((uintptr_t)key, false) : NULL;
    if (!r || !r->valid || !r->count || !view.projection_set || replay_open)
        return 0;
    for (size_t i = 0; i < r->count; ++i) /* every part must still be kept, or none is drawn natively */
        if (!R_CaptureModelFind((const void *)r->entries[i].expanded))
            return 0;
    const LightCapture saved = lights;
    size_t drawn = 0;
    for (size_t i = 0; i < r->count; ++i) {
        const ReplayEntry *e = &r->entries[i];
        lights = e->lights;
        material_override = &e->material;
        const uint64_t id = R_CaptureModelSubmitPart((const void *)e->expanded, e->part, e->bones, e->bone_count, e->lit,
                                                     e->vertex_base);
        material_override = NULL;
        if (!id)
            abort();
        R_QueueDraw(at, id);
        ++drawn;
    }
    lights = saved;
    return drawn;
}

void R_CaptureDrawPart(const void *at, const void *record, const void *bones, uint32_t bone_count,
                       bool lit, const void *vertex_base) {
    const void *expanded = NULL;
    uint32_t part = 0;
    if (!R_CaptureModelFindPart(record, &expanded, &part)) {
        (void)fprintf(stderr, "geometry: unknown mesh part %p\n", record);
        abort();
    }
    const uint64_t id = R_CaptureModelSubmitPart(expanded, part, bones, bone_count, lit, vertex_base);
    if (replay_open && replay_open->valid)
        return;
    if (!id) {
        (void)fprintf(stderr, "geometry: rejected mesh %p part %u\n", expanded, part);
        abort();
    }
    R_QueueDraw(at, id);
}

uint64_t R_CaptureModelSubmitPart(const void *expanded, uint32_t part, const void *bones, uint32_t bone_count,
                                       bool lit, const void *vertex_base) {
    const R_CaptureModel *model = R_CaptureModelFind(expanded);
    const Capture saved = capture;
    if (!material_override && model && model->rgba) {
        capture.direct = R_RegisterTexture(model->width, model->height, model->rgba);
        if (capture.direct == R_TEXTURE_NONE)
            abort();
        capture.direct_w = model->width;
        capture.direct_h = model->height;
        capture.scale_s = capture.scale_t = 65536;
        capture.wrap_s = capture.wrap_t = 0;
        R_CaptureMaterialCombine(13);
    }
    if (replay_open) {
        replay_record(expanded, part, bones, bone_count, lit, vertex_base);
        capture = saved;
        return 0;
    }
    R_CaptureModel swapped_model;
    R_CaptureModelVertex *swapped = NULL;
    if (model && vertex_base && model->vertex_count) {
        /* another vertex buffer of the same layout stands in for section 0: its positions and colours, the model's
         * triangles, bones and texture coordinates */
        swapped = malloc(model->vertex_count * sizeof *swapped);
        if (!swapped)
            abort();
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
    capture = saved;
    free(swapped);
    static unsigned long tried, drawn;
    ++tried;
    drawn += id != 0;
    if (tried == 1 || tried % 1000 == 0) /* how much of the model parts the native path draws */
        (void)fprintf(stderr,
                "r-capture: parts tried %lu drawn %lu, models kept %zu, kept on lists for no model %lu, no part %lu, "
                "no projection %lu, no lights %lu, bones %lu, material %lu (no combine %lu, texture %lu, combine mode %lu), "
                "recorded %lu\n",
                tried, drawn, R_CaptureModelCount(), refused[0], refused[1], refused[2], refused[3], refused[4],
                refused[5], material_refused[0], material_refused[1], material_refused[2], refused[6]);
    return id;
}

static uint64_t submit_part(const R_CaptureModel *model, uint32_t part, const void *bones, uint32_t bone_count, bool lit) {
    R_CaptureMaterial material;
    if (model && bone_count == 0) /* the matrix array of a segment: as many records as the model selects */
        bone_count = model->bone_count ? model->bone_count : 1;
    const bool shaded = lit || lights.set;
    const int why = !model ? 0
                    : part >= model->part_count || !model->parts[part].index_count ? 1
                    : !view.projection_set || !view.surface_width || !view.surface_height ? 2
                    : shaded && !lights.set                                        ? 3
                    : !bones || !bone_count || (model->bone_count > bone_count && bone_count != 1) ? 4
                    : !(material_override ? (material = *material_override, true) : R_CaptureMaterialBuild(&material)) ? 5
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
            R_CaptureModelMatrixFromFixed((const uint8_t *)bones + (size_t)b * 64, matrices[b]);
        if (bone_count == 1) {
            /* one record poses every vertex, whatever bone it names */
            for (size_t i = 0; i < model->vertex_count; ++i) {
                const R_CaptureModelVertex *v = &model->vertices[i];
                const float x = v->pos[0], y = v->pos[1], z = v->pos[2], *m = matrices[0];
                posed[i][0] = x * m[0] + y * m[4] + z * m[8] + m[12];
                posed[i][1] = x * m[1] + y * m[5] + z * m[9] + m[13];
                posed[i][2] = x * m[2] + y * m[6] + z * m[10] + m[14];
            }
        } else {
            R_CaptureModelSkin(model, (const float (*)[16])matrices, bone_count, posed);
        }
        R_Draw draw;
        if (R_CaptureModelPartDraw(model, part, (const float (*)[3])posed, &material.tex, material.material, vertices,
                                 indices, &draw)) {
            for (size_t i = 0; shaded && i < model->vertex_count; ++i) {
                /* the colour bytes are a signed normal: pose it, then light it as the RSP does */
                const R_CaptureModelVertex *v = &model->vertices[i];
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
            if (apply_view(&draw)) {
                draw.override_colors = true;
                memcpy(draw.prim_color, material.prim, sizeof draw.prim_color);
                memcpy(draw.env_color, material.env, sizeof draw.env_color);
                /* the bone of the part's first triangle is the frame the interpolation moves it by */
                const uint32_t first_bone = bone_count > 1 ? model->vertices[indices[0]].bone : 0;
                const uint32_t ref = first_bone < bone_count ? first_bone : 0;
                R_InterpFactor factors[2];
                attach_frame(&draw, vertices, model->vertex_count, matrices[ref], (const uint8_t *)bones + (size_t)ref * 64,
                             factors);
                id = R_RenderSubmitDraw(&draw);
            }
        }
    }
    free(matrices);
    free(posed);
    free(vertices);
    free(indices);
    return id;
}
