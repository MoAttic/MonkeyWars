/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The recording side of the HUD suite: the renderer, resource cache and option calls of the
 * game units, replaced at link time. Every draw is hashed and kept, and every block the units
 * allocate is filled with the poison byte.
 */
#ifndef HUD_RECORD_H
#define HUD_RECORD_H

#include <stddef.h>
#include <stdint.h>

#include "renderer/r_public.h"

/** What one record draws. */
typedef enum HudRecordKind {
    HUD_RECORD_PASS,
    HUD_RECORD_DEPTH,
    HUD_RECORD_FILL,
    HUD_RECORD_IMAGE,
    HUD_RECORD_TEXT
} HudRecordKind;

/** One draw, in the pixels of the pass it is drawn in. A pass holds its viewport instead. */
typedef struct HudRecord {
    HudRecordKind kind;
    int player;
    float box[4]; /* x0 y0 x1 y1, or x y width height of a pass, or x y scaleX scaleY of a text */
    float uv[4];
    uint8_t rgba[4];
    int resource; /* resource id the texture of an image came from, -1 when unknown */
    int entry;    /* table entry of that resource */
    char text[32];
    R_ImagePlay play; /* the table entries an icon runs through, with a rate of 0 for a picture that stands */
} HudRecord;

enum { HUD_RECORD_CAPACITY = 4096, HUD_RESOURCE_ENTRIES = 64, HUD_TILE_SIDE = 4 };

/** Everything recorded since Hud_RecordReset. */
typedef struct HudRecording {
    HudRecord records[HUD_RECORD_CAPACITY];
    size_t count; /* records kept */
    size_t total; /* draws made, also past the capacity */
    uint64_t digest;
    int locks; /* resources taken and not yet given back */
} HudRecording;

extern HudRecording g_hudRecording;
/** What every option reads. 0 keeps the flash corners in the centred layout, 1 moves them to the corners. */
extern int g_hudOption;

/**
 * Forgets the recording and sets the byte every later allocation is filled with.
 * @param poison The byte.
 * @param targetWidth Width of the frame target.
 * @param targetHeight Height of the frame target.
 */
void Hud_RecordReset(uint8_t poison, uint32_t targetWidth, uint32_t targetHeight);

/**
 * Drops the kept draws so that a search sees only those made after it. The digest, the texture names and the poison stay,
 * which costs far less than Hud_RecordReset when it is done for every built frame.
 */
void Hud_RecordClear(void);

/**
 * Adds bytes to a running FNV-1a digest.
 * @param digest The digest so far.
 * @param data The bytes.
 * @param size How many.
 * @return The new digest.
 */
uint64_t Hud_Hash(uint64_t digest, const void *data, size_t size);

#endif
