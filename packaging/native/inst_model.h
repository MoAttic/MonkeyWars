/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_MODEL_H
#define INST_MODEL_H
/**
 * @module The ROM model decoder. An object of the world's root group 0 (objects_index) holds, in its section 1, a pack
 * whose only section is the RNC stream of the model pack. The model pack has section 0 the vertex records (an eight
 * byte header, then 16 byte records: position s16 x3, a flag, s and t s16 in s10.5, colour or normal bytes x4),
 * section 1 the baked light (a stride and a count word, then a packed 00RRGGBB word for each record, count 0 without),
 * section 2 the parts (one pack per part: the 24 byte material record, then the packed commands) and, for a skinned
 * model, section 5 {record bytes, bone count, records}. All words are big endian.
 *
 * Commands, a byte and its pair: 0x80 set is a triangle of three 5 bit slots (a second pair with 0x80 set is a second
 * triangle), 0x20 loads n records into slots, 0x40 selects the bone of the loads that follow, 0x60 changes the s and t of
 * one slot and 0x00 ends the part.
 */
#include <stddef.h>
#include <stdint.h>

/* The root group of the world slice that lists the objects. */
#define INST_MODEL_GROUP 0u

/* The part material flag bits that pick how the game shades a vertex (G_LIGHTING is set only when neither is on). */
#define INST_MODEL_FLAG_UNSHADED 0x02u /* the combiner has no shade term, so the vertex bytes are never read */
#define INST_MODEL_FLAG_CPU_LIT 0x40u  /* the game lights the vertices itself (Lighting_BuildLitModel), not the RSP */

/* The part material flag bit of a part seen from both sides. The game sets G_CULL_BACK for every other one, so the inside of a
 * collar or a helmet never draws through its outside. */
#define INST_MODEL_FLAG_TWO_SIDED 0x04u

/* The part material flag bits of a texture alpha from the shade and of a second texture level. No cartridge part of a
 * supported ROM sets either, and the pack has no form for them, so an import that meets one stops. */
#define INST_MODEL_FLAGS_UNSUPPORTED 0x3000u

/* The vertex record flag bit (byte 7) that keeps the stored colour: the game's CPU lighting never rewrites it. */
#define INST_MODEL_VERTEX_KEEP_COLOR 0x80u

/**
 * Reads the colour and normal of one 16 byte vertex record. Bytes 12 to 14 of the cartridge record are a signed normal
 * in every shaded part. A part with INST_MODEL_FLAG_CPU_LIT draws with G_LIGHTING off, but only after the game wrote the
 * colour it lit from that normal into the bytes (Lighting_ApplyVertexColors), so its vertex is a white normal too. The one
 * stored colour is that of a vertex of such a part whose record flag holds INST_MODEL_VERTEX_KEEP_COLOR, which the game
 * leaves alone. A vertex of an INST_MODEL_FLAG_UNSHADED part has no shade term and neither reading applies. The combiner
 * takes the alpha of a part from its texture and its material, never from a vertex, so every vertex is opaque.
 *
 * @param record The 16 byte record, big endian.
 * @param flags The part material flag word.
 * @param color Receives the RGBA bytes.
 * @param normal Receives the unit normal, zero for an unshaded vertex or a kept colour.
 */
void inst_model_vertex_look(const uint8_t *record, uint32_t flags, uint8_t color[4], float normal[3]);

/**
 * Reads one packed word of the baked light. Each channel is a signed byte that counts for two, so a baked light may darken
 * what the light volumes add.
 *
 * @param word The word, 00RRGGBB.
 * @param baked Receives red, green and blue from -256 to 254, 255 being full scale.
 */
void inst_model_baked_light(uint32_t word, float baked[3]);

/**
 * Counts the objects of the world slice.
 *
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param count Receives the object count.
 * @return 0 on success, -1 for a slice with no objects group.
 */
int inst_model_count(const uint8_t *world, size_t size, size_t *count);

/**
 * Counts the model variants of one object in root group 0.
 *
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param object The portable 0 based index of the object in root group 0.
 * @param count Receives the variant count in section 1 (0 when the object has no model pack).
 * @return 0 on success, -1 with errno EINVAL on bad arguments or ENOENT when the object is missing.
 */
int inst_model_variant_count(const uint8_t *world, size_t size, size_t object, size_t *count);

/**
 * Decodes one model variant of an object into a GLB file.
 *
 * @param world The world slice.
 * @param size Its length.
 * @param object The portable 0 based index of the object in root group 0.
 * @param variant The 0 based variant index in the object's section 1 pack.
 * @param glb Receives a malloc'd file, freed by the caller.
 * @param glb_size Receives its length.
 * @return 0 on success. -1 with errno ENOENT for an object or variant that has no model and EILSEQ for bytes that do not decode.
 */
int inst_model_build_variant(const uint8_t *world, size_t size, size_t object, size_t variant, uint8_t **glb,
                             size_t *glb_size);

/**
 * Decodes variant 0 of one object into a GLB file.
 *
 * @param world The world slice.
 * @param size Its length.
 * @param object The portable 0 based index of the object in root group 0.
 * @param glb Receives a malloc'd file, freed by the caller.
 * @param glb_size Receives its length.
 * @return 0 on success. -1 with errno ENOENT for an object that has no model and EILSEQ for bytes that do not decode.
 */
int inst_model_build(const uint8_t *world, size_t size, size_t object, uint8_t **glb, size_t *glb_size);
/**
 * Names the file of one model variant: models/NNNN.glb, with _VV before the ending for every variant but the first.
 *
 * @param out Receives the pack path.
 * @param capacity Room in out.
 * @param object The object.
 * @param variant The variant.
 * @return 0 on success, -1 when the path does not fit.
 */
int inst_model_path(char *out, size_t capacity, size_t object, size_t variant);

/**
 * Finds how far the decoder moves the vertices of one bone of a fighter's bust, which closes the holes of the bust.
 *
 * @param records The 64 bit FNV hash of the model's vertex records.
 * @param bone The bone.
 * @param delta Receives the move, in the space of the bone. A bone that stays leaves it unchanged.
 * @return True for a bone that moves.
 */
bool inst_model_bone_shift(uint64_t records, uint32_t bone, float delta[3]);
#endif
