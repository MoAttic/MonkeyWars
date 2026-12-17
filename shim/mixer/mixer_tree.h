/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Native mixer, program side: the instrument, sound, envelope and key map records of a control container decoded once
 * into host order descriptors on the native heap, so playback never reads the bank through guest memory. The input is
 * the container bytes in ROM order (the same bytes mixer_bank_load takes). Every record is identified by its byte
 * offset in the container, which is also what a guest pointer into the mapped container resolves to. A record that is
 * shared by several parents is decoded once and linked, never copied. */
#ifndef MIXER_TREE_H
#define MIXER_TREE_H
#include "mixer_bank.h"

typedef struct {
    int32_t attack, decay, release; /* microseconds, as stored */
    uint8_t attackVolume, decayVolume;
} MixerEnvelope;

typedef struct {
    uint8_t velocityMin, velocityMax, keyMin, keyMax, keyBase;
    int8_t detune;
} MixerKeyMap;

typedef struct {
    uint32_t id;
    const MixerEnvelope *envelope; /* NULL when the record links none */
    const MixerKeyMap *keyMap;     /* NULL when the record links none */
    const MixerWave *wave;         /* NULL when the record links none; owned by the bank that was passed to load */
    uint8_t pan, volume, flags;
} MixerSound;

typedef struct {
    uint32_t id;
    uint8_t volume, pan, priority, flags;
    int16_t bendRange;
    uint32_t soundCount;
    const MixerSound *const *sounds; /* soundCount entries, a NULL where the container links none */
} MixerInstrument;

typedef struct {
    uint32_t id;
    int32_t sampleRate;
    const MixerInstrument *percussion; /* NULL when none */
    uint32_t instrumentCount;
    const MixerInstrument *const *instruments; /* instrumentCount entries, a NULL where the container links none */
} MixerProgramBank;

typedef struct MixerTree MixerTree;

/* Decodes every record reachable from the container header. waves is the bank decoded from the same container: a
 * sound may link only a wave that bank holds. Returns NULL (nothing allocated) when the container is malformed:
 * a count or offset leaves the buffer, a record sits unaligned, one offset is read as two record types, the records
 * overlap (more links than the buffer can hold), or a link names a wave the bank lacks. */
MixerTree *mixer_tree_load(const uint8_t *ctl, size_t len, const MixerBank *waves);
void mixer_tree_free(MixerTree *tree);

/* The record whose own byte offset in the container is id; NULL when there is none. */
const MixerSound *mixer_tree_sound(const MixerTree *tree, uint32_t id);
const MixerInstrument *mixer_tree_instrument(const MixerTree *tree, uint32_t id);
const MixerProgramBank *mixer_tree_program(const MixerTree *tree, uint32_t id);
/* The n-th (0 to 3) big endian word at the start of the container as stored, 0 for none. */
uint32_t mixer_tree_head(const MixerTree *tree, unsigned n);
/* The container's file table: how many files, the byte offset of the n-th file record, and how many program banks it
 * lists. mixer_tree_file_program is the n-th bank of file f (NULL where the file links none, or out of range). */
size_t mixer_tree_file_count(const MixerTree *tree);
uint32_t mixer_tree_file_offset(const MixerTree *tree, size_t file);
size_t mixer_tree_file_programs(const MixerTree *tree, size_t file);
const MixerProgramBank *mixer_tree_file_program(const MixerTree *tree, size_t file, size_t n);
#endif
