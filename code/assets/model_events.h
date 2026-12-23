/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Repair of the animation sound cues of the model bundles (resource group 0, "objects_index").
 *
 * The cartridge gave the first person Inflator no sound cue on its second animation, which the multiplayer Inflator has.
 * A model bundle is a directory whose section 2 is a directory of animations. An animation is a directory whose section 4
 * is its event table: u32 stride, u32 count, then count records of stride bytes. A record is u16 frame, u16 effect, s16
 * bone, u16 pad, three f32 position, then the params: for effect 0 (play clip) an s16 mode and an s16 sound id at byte 22.
 *
 * Rules (a bundle is found by its content, never by its index, so the same rule holds for every cartridge edition):
 *   inflator-1p-primary  The first person Inflator is the one bundle of seven animations that plays sound 2521 at frame 5 of
 *        animation 6. Its animation 1 has no event. The multiplayer Inflator, the one other bundle that has the event, plays
 *        sound 2510 at frame 0 of animation 1. The event is copied to the first person bundle.
 * A pack that has neither bundle is skipped. A pack that has one and not the other, a bundle that matches twice, or an
 * animation 1 that is neither empty nor the copied event is an error: the repair never guesses.
 * The pack is the little endian native pack the importer writes. Every directory has its end offset equal to its extent and
 * 8 byte aligned sections. Adding the event grows the pack by 32 bytes and moves every offset behind it, so the repaired
 * pack is a new allocation. Any other shape is an error. */
#ifndef PACK_ASSETS_MODEL_EVENTS_H
#define PACK_ASSETS_MODEL_EVENTS_H
#include <stddef.h>
#include <stdint.h>

typedef enum {
    PACK_MEVENT_ABSENT = 0,  /* the pack has neither bundle of the rule */
    PACK_MEVENT_APPLIED = 1, /* the cartridge shape was found and repaired */
    PACK_MEVENT_ALREADY = 2  /* the repaired shape was already there */
} Pack_ModelEventStatus;

#define PACK_MEVENT_RULES 1u

typedef struct {
    Pack_ModelEventStatus status[PACK_MEVENT_RULES];
} Pack_ModelEventReport;

/* Repairs the pack of size bytes into a new allocation: *out holds the repaired pack of *outSize bytes, which the caller
 * releases with free. Returns 0 on success with the report filled, -1 with *why naming the failed rule or check and *out
 * NULL. report and why may be NULL. The input is never written. */
int pack_model_events_repair(const void *pack, size_t size, void **out, size_t *outSize, Pack_ModelEventReport *report,
                             const char **why);
#endif
