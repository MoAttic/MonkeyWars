/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Phase 2 Slice 2C, the guest side of the native animation clip: the game's resource cache holds the expanded animation
 * resource in guest RDRAM, and this decodes it once (anim_clip.h) and hands the pose code a token for the native clip.
 * A token is 0 for no clip, otherwise (generation << 16) | (slot + 1), so a clip that was dropped and replaced never
 * answers to an old token. Every read of guest memory is bounded by n64c_guest_to_host. The game's pose code runs on one
 * thread, and so do the cache hooks that drop a clip: nothing here is locked. Used on 64 bit hosts only. */
#ifndef NATIVE_ASSETS_ANIM_CLIP_GUEST_H
#define NATIVE_ASSETS_ANIM_CLIP_GUEST_H
#include "anim_clip.h"

#include <stdint.h>

/* The token of the clip for the cache node nodeWord whose resource pack starts at packWord, decoding it on first use.
 * 0 when the pack is outside RDRAM, malformed or the table is full (logged once per node). */
uint32_t native_anim_clip_for_resource(uint32_t nodeWord, uint32_t packWord);
/* The clip a token names, or NULL for 0 and for a token whose clip was dropped. */
const NativeAnimClip *native_anim_clip_resolve(uint32_t token);
/* The cache node nodeWord is acquired, released or given another block: forget its clip. */
void native_anim_clip_drop_node(uint32_t nodeWord);
void native_anim_clip_drop_all(void);
/* Clips held now, for the telemetry line. */
uint32_t native_anim_clip_count(void);

/* What a pose reads through a token. Each returns 0 or NULL for a token with no clip and for a joint, channel or frame the
 * clip does not hold, so a stale or refused clip poses as the identity instead of reading anything. */
int native_anim_token_bone(uint32_t token, uint32_t joint, int16_t *translation, int16_t *rotation);
const float *native_anim_token_initial_position(uint32_t token, uint32_t joint);  /* 3 floats */
const int16_t *native_anim_token_initial_rotation(uint32_t token, uint32_t joint); /* 4 halfwords */
const float *native_anim_token_translation(uint32_t token, int channel, uint32_t frame); /* 4 floats */
const float *native_anim_token_rotation(uint32_t token, int channel, uint32_t frame);    /* 4 floats */
/* The frame selection of Gastate_PrepareAnimationFrames for the clip behind token, as record numbers: *blend and
 * frames = rotation first, rotation next, translation first, translation next. 0 (outputs untouched) when it has none. */
int native_anim_token_frames(uint32_t token, float framePosition, int32_t frameCount, int32_t loopStart, float *blend,
                           uint32_t frames[4]);

/* Section 0 of the pack at packWord (Animpool_SpawnAnimationObject): 1 and *out set, or 0 when it is outside RDRAM or
 * malformed. */
int native_anim_object_info_for_resource(uint32_t packWord, uint16_t info[2]); /* count, angle */
/* SetN64_LocatePackSection on the descriptor pack at packWord: the ROM key (bankKey + the section's offset) and size of
 * section index. 1 and both outputs set, or 0 when the descriptor is outside RDRAM, has no such section or its offsets
 * are not ascending. */
int native_anim_locate_section(uint32_t packWord, int32_t bankKey, int32_t index, int32_t *key, int32_t *size);
#endif
