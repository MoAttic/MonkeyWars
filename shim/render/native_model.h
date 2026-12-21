/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_MODEL_H
#define N64C_NATIVE_MODEL_H
/* The load time model converter. A model pack holds its vertices (section 0: an eight byte header, then 16 byte vertex
 * records: position s16 x3, a flag, texture coordinates s16 x2 in s10.5, then colour or normal bytes x4) and its parts
 * (section 2: one pack per part, whose section 0 is the part's material record and section 1 its packed command bytes).
 * Geometry_ExpandModelCommands turns the packed commands into guest display lists. This module reads the same bytes into
 * one native mesh instead, so the game can submit the model with R_NativeDraw and no display list opcode at run time.
 *
 * The packed commands, as Geometry_ExpandModelCommands reads them (bytes, big end first in each pair):
 *   0x80 set: one triangle, three 5 bit vertex slots in bits 10 to 14, 5 to 9 and 0 to 4 of the pair. A second pair
 *             with 0x80 set right after it is a second triangle.
 *   0x20: a vertex load of n (low 5 bits of the pair, 0 meaning 32) records into the slots from bits 5 to 9. The records
 *         are the model's next ones: the loads of all parts walk section 0 once, in order.
 *   0x40: a bone select, the byte after the tag naming the 64 byte matrix the loads that follow are posed by.
 *   0x60: a texture coordinate change of the slot in the tag's low 5 bits, to the s (high half) and t (low half) of the
 *         four bytes after the byte after the tag, in the units the vertex transform leaves (already scaled).
 *   0x00: the end of the part.
 * A vertex is posed by the bone selected when it loads, so one triangle can join vertices of two bones (a skinned seam).
 * The mesh keeps the bone of each vertex, and n64c_model_skin poses the whole mesh on the CPU for a frame's bones.
 *
 * It fails closed: a slot read before any load, a load past the records, or a command that runs off its bytes stops the
 * decode with false. Nothing here has a fixed count. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int16_t pos[3];
    int16_t st[2];      /* s10.5 */
    uint8_t color[4];   /* colour, or the normal and alpha of a lit material */
    uint16_t bone;      /* the matrix selected when the vertex loaded, 0 before any */
    uint8_t st_final;   /* 1: st came from a texture coordinate change and is already scaled */
} N64cModelVertex;

typedef struct {
    const uint8_t *material;  /* the part's material record (section 0 of the part pack), borrowed from the pack */
    size_t material_bytes;
    uint32_t first_index;     /* the part's triangles are indices [first_index, first_index + index_count) */
    uint32_t index_count;
} N64cModelPart;

typedef struct {
    N64cModelVertex *vertices;
    size_t vertex_count;
    uint32_t *indices;        /* triangle list into vertices */
    size_t index_count;
    N64cModelPart *parts;
    size_t part_count;
    uint32_t bone_count;      /* one more than the highest bone a vertex uses, 0 when none was selected */
    size_t records_used;      /* section 0 records the loads consumed */
} N64cModel;

/* What stopped a decode, for the caller's report. */
typedef enum {
    N64C_MODEL_OK = 0,
    N64C_MODEL_BAD_PACK,      /* a section offset or count that does not fit the pack */
    N64C_MODEL_UNLOADED_SLOT, /* a triangle or texture coordinate change named a slot no load filled */
    N64C_MODEL_PAST_RECORDS,  /* a load reached past the last vertex record */
    N64C_MODEL_TRUNCATED,     /* a command ran off the end of its bytes */
    N64C_MODEL_UNKNOWN_TAG,   /* a tag with none of 0x80, 0x60 set and not the end */
    N64C_MODEL_NO_MEMORY
} N64cModelError;

/* A section of a pack ({count, offsets...} in host words, each offset from the pack's start). pack_bytes bounds the pack.
 * False when the index or the section does not fit. */
bool n64c_model_pack_section(const uint8_t *pack, size_t pack_bytes, uint32_t index, const uint8_t **data, size_t *bytes);

/* Decodes one part's packed commands into the mesh, reading records from *record (advanced past every load). The part's
 * material is not read here. */
N64cModelError n64c_model_decode_part(const uint8_t *commands, size_t command_bytes, const uint8_t *records,
                                      size_t record_count, size_t *record, N64cModel *model);

/* Decodes a whole model pack of pack_bytes (the unpacked pack Geometry_ExpandModelCommands reads, sections 0 and 2) into
 * model, which starts zeroed. On an error model holds nothing. Free with n64c_model_free. */
N64cModelError n64c_model_decode(const uint8_t *pack, size_t pack_bytes, N64cModel *model);
void n64c_model_free(N64cModel *model);

/* A guest matrix record (64 bytes: the 16 integer halves then the 16 fraction halves, as 32 bit host words, two entries a
 * word with the first in the high half) as 16 floats, row major in the guest's row vector convention. */
void n64c_model_matrix_from_fixed(const uint8_t record[64], float out[16]);

/* Poses every vertex by its bone: out[i] is the vertex position as a row vector times bones[bone] (16 floats each, row
 * major, row vector convention, the translation in the last row). A vertex whose bone is past bone_count keeps its
 * position. Returns the count written, the model's vertex count. */
size_t n64c_model_skin(const N64cModel *model, const float (*bones)[16], size_t bone_count, float (*out)[3]);

#ifdef __cplusplus
}
#endif
#endif
