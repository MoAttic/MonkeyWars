/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The collision section of a pack arena: its zones, which carry the fog and the water. It holds no solid ground. */
#ifndef LEVEL_ZONE_H
#define LEVEL_ZONE_H

#include <stddef.h>

#include "level/level_build.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Writes the region records, vertices, triangles and blocks. MOTECH_OK, or a negative status with a line in why. */
int LevelZone_Build(const LevelSource *source, LevelBytes *collision, char *why, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif /* LEVEL_ZONE_H */
