/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef DET_H
#define DET_H

#include <stddef.h>
#include <stdint.h>

#include "renderer/r_framequeue.h"

/* FNV-1a over values fed one field at a time, so struct padding never reaches a digest. */
typedef struct {
    uint64_t hash;
} Det_Digest;

void Det_Bytes(Det_Digest *digest, const void *data, size_t size);
void Det_U64(Det_Digest *digest, uint64_t value);
void Det_F32(Det_Digest *digest, float value);
void Det_Floats(Det_Digest *digest, const float *values, size_t count);
/* Every field of every pass, draw state, material, batch, vertex, index and texture of a finished
 * frame. */
void Det_Packet(Det_Digest *digest, const R_FramePacket *packet);

/* The byte this process fills fresh memory with. Outputs the code under test should write are pre
 * filled with it. */
unsigned char Det_Poison(void);

/* A scenario feeds everything it observes into the digest. variant 0 and 1 are two different
 * inputs. */
typedef void (*Det_Scenario)(Det_Digest *digest, int variant);

/* Binds a fake platform to the renderer plugin, for scenarios that record frames. */
void Det_PlatformBind(void);

void Det_FontScenario(Det_Digest *digest, int variant);
void Det_ConsoleScenario(Det_Digest *digest, int variant);
void Det_HudScenario(Det_Digest *digest, int variant);
void Det_InterpEvalScenario(Det_Digest *digest, int variant);
void Det_InterpHistoryScenario(Det_Digest *digest, int variant);

/* Remembers a patterned glyph for every digit and capital of a language. */
void Det_RememberRomGlyphs(int language, int width, int height);

#endif
