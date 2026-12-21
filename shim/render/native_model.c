/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The load time model converter (native_model.h). */
#include "native_model.h"
#include <stdlib.h>
#include <string.h>

enum { SLOTS = 32, RECORD_BYTES = 16, VERTEX_HEADER = 8 };

bool n64c_model_pack_section(const uint8_t *pack, size_t pack_bytes, uint32_t index, const uint8_t **data, size_t *bytes) {
    int32_t count, begin, end;
    if (!pack || pack_bytes < 4)
        return false;
    memcpy(&count, pack, 4);
    /* count sections have count + 1 offsets: a section ends where the next starts, the last at the closing offset. */
    if (count < 0 || index >= (uint32_t)count || 4 + ((size_t)index + 2) * 4 > pack_bytes)
        return false;
    memcpy(&begin, pack + 4 + (size_t)index * 4, 4);
    memcpy(&end, pack + 4 + ((size_t)index + 1) * 4, 4);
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

static int32_t add_vertex(N64cModel *m, size_t *capacity, const N64cModelVertex *v) {
    if (!grow((void **)&m->vertices, capacity, m->vertex_count + 1, sizeof *m->vertices))
        return -1;
    m->vertices[m->vertex_count] = *v;
    return (int32_t)m->vertex_count++;
}

static bool add_index(N64cModel *m, size_t *capacity, uint32_t index) {
    if (!grow((void **)&m->indices, capacity, m->index_count + 1, sizeof *m->indices))
        return false;
    m->indices[m->index_count++] = index;
    return true;
}

static void read_record(const uint8_t *record, uint16_t bone, N64cModelVertex *v) {
    memcpy(v->pos, record, 6);
    memcpy(v->st, record + 8, 4);
    memcpy(v->color, record + 12, 4);
    v->bone = bone;
    v->st_final = 0;
}

/* vcap and icap are the capacities the decode grows the model's arrays into. */
static N64cModelError decode(const uint8_t *in, size_t bytes, const uint8_t *records, size_t record_count, size_t *record,
                             N64cModel *m, size_t *vcap, size_t *icap) {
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
                    return N64C_MODEL_TRUNCATED;
                const uint32_t value = (uint32_t)in[at] << 8 | in[at + 1];
                at += 2;
                const uint32_t corner[3] = {value >> 10 & 31, value >> 5 & 31, value & 31};
                for (int k = 0; k < 3; ++k)
                    if (slot[corner[k]] < 0)
                        return N64C_MODEL_UNLOADED_SLOT;
                for (int k = 0; k < 3; ++k)
                    if (!add_index(m, icap, (uint32_t)slot[corner[k]]))
                        return N64C_MODEL_NO_MEMORY;
            }
            continue;
        }
        switch (tag & 0x60) {
        case 0x20: {
            if (at + 2 > bytes)
                return N64C_MODEL_TRUNCATED;
            const uint32_t value = (uint32_t)in[at] << 8 | in[at + 1];
            at += 2;
            const uint32_t first = value >> 5 & 31;
            uint32_t n = value & 31;
            if (n == 0)
                n = 32;
            if (*record + n > record_count)
                return N64C_MODEL_PAST_RECORDS;
            for (uint32_t k = 0; k < n; ++k) {
                N64cModelVertex v;
                read_record(records + (*record + k) * RECORD_BYTES, bone, &v);
                const int32_t index = add_vertex(m, vcap, &v);
                if (index < 0)
                    return N64C_MODEL_NO_MEMORY;
                slot[(first + k) % SLOTS] = index;
            }
            *record += n;
            break;
        }
        case 0x40:
            if (at + 2 > bytes)
                return N64C_MODEL_TRUNCATED;
            bone = in[at + 1];
            if (bone + 1u > m->bone_count)
                m->bone_count = bone + 1u;
            at += 2;
            break;
        case 0x60: {
            if (at + 6 > bytes)
                return N64C_MODEL_TRUNCATED;
            const uint32_t s = tag & 31;
            const uint32_t value = (uint32_t)in[at + 2] << 24 | (uint32_t)in[at + 3] << 16 | (uint32_t)in[at + 4] << 8 |
                                   in[at + 5];
            at += 6;
            if (slot[s] < 0)
                return N64C_MODEL_UNLOADED_SLOT;
            N64cModelVertex v = m->vertices[slot[s]];
            v.st[0] = (int16_t)(value >> 16);
            v.st[1] = (int16_t)(value & 0xFFFFu);
            v.st_final = 1;
            const int32_t index = add_vertex(m, vcap, &v);
            if (index < 0)
                return N64C_MODEL_NO_MEMORY;
            slot[s] = index; /* earlier triangles keep the vertex they drew with */
            break;
        }
        default:
            return N64C_MODEL_UNKNOWN_TAG;
        }
    }
    return N64C_MODEL_OK;
}

N64cModelError n64c_model_decode_part(const uint8_t *commands, size_t command_bytes, const uint8_t *records,
                                      size_t record_count, size_t *record, N64cModel *model) {
    if (!commands || !record || !model)
        return N64C_MODEL_BAD_PACK;
    /* A capacity no larger than the allocation only costs an early realloc. */
    size_t vcap = model->vertex_count, icap = model->index_count;
    return decode(commands, command_bytes, records, record_count, record, model, &vcap, &icap);
}

void n64c_model_free(N64cModel *model) {
    if (!model)
        return;
    free(model->vertices);
    free(model->indices);
    free(model->parts);
    memset(model, 0, sizeof *model);
}

N64cModelError n64c_model_decode(const uint8_t *pack, size_t pack_bytes, N64cModel *model) {
    const uint8_t *vertex_section, *part_list;
    size_t vertex_bytes, part_list_bytes;
    if (!model)
        return N64C_MODEL_BAD_PACK;
    memset(model, 0, sizeof *model);
    if (!n64c_model_pack_section(pack, pack_bytes, 0, &vertex_section, &vertex_bytes) ||
        !n64c_model_pack_section(pack, pack_bytes, 2, &part_list, &part_list_bytes) || vertex_bytes < VERTEX_HEADER)
        return N64C_MODEL_BAD_PACK;
    const uint8_t *records = vertex_section + VERTEX_HEADER;
    const size_t record_count = (vertex_bytes - VERTEX_HEADER) / RECORD_BYTES;
    int32_t part_count;
    if (part_list_bytes < 4)
        return N64C_MODEL_BAD_PACK;
    memcpy(&part_count, part_list, 4);
    if (part_count < 0)
        return N64C_MODEL_BAD_PACK;
    model->parts = calloc(part_count ? (size_t)part_count : 1, sizeof *model->parts);
    if (!model->parts)
        return N64C_MODEL_NO_MEMORY;
    size_t record = 0, vcap = 0, icap = 0;
    N64cModelError error = N64C_MODEL_OK;
    for (int32_t i = 0; i < part_count && error == N64C_MODEL_OK; ++i) {
        const uint8_t *part, *material, *commands;
        size_t part_bytes, material_bytes, command_bytes;
        if (!n64c_model_pack_section(part_list, part_list_bytes, (uint32_t)i, &part, &part_bytes) ||
            !n64c_model_pack_section(part, part_bytes, 0, &material, &material_bytes) ||
            !n64c_model_pack_section(part, part_bytes, 1, &commands, &command_bytes)) {
            error = N64C_MODEL_BAD_PACK;
            break;
        }
        N64cModelPart *p = &model->parts[model->part_count++];
        p->material = material;
        p->material_bytes = material_bytes;
        p->first_index = (uint32_t)model->index_count;
        error = decode(commands, command_bytes, records, record_count, &record, model, &vcap, &icap);
        p->index_count = (uint32_t)(model->index_count - p->first_index);
    }
    model->records_used = record;
    if (error != N64C_MODEL_OK)
        n64c_model_free(model);
    return error;
}

void n64c_model_matrix_from_fixed(const uint8_t record[64], float out[16]) {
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

size_t n64c_model_skin(const N64cModel *model, const float (*bones)[16], size_t bone_count, float (*out)[3]) {
    if (!model || !out)
        return 0;
    for (size_t i = 0; i < model->vertex_count; ++i) {
        const N64cModelVertex *v = &model->vertices[i];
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
