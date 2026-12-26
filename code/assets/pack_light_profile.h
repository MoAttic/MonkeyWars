/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The light profile of a level, motech.light-profile/2: what the artist chose for its suns, lamps, sky, ground,
 * shadow tint, rim light and style. The baker reads the whole of it. The running game takes the suns, the live lamps and
 * the light from all sides, as MoTech lights in world units.
 *
 * The reader is strict: another version, a missing, unknown or out of range member refuses the profile.
 */
#ifndef PACK_LIGHT_PROFILE_H
#define PACK_LIGHT_PROFILE_H

#include <stddef.h>
#include <stdint.h>

#include "assets/pack_light.h"
#include "motech/light_style.h"
#include "motech/pack.h"
#include "motech/scene.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { PACK_LAMPS_MAX = 64 };

/** The lights that shine while the game runs, and what the level adds to them. */
typedef struct Pack_LightProfile {
    /* The suns first and then the live lamps. A strength is scaled by pi, since MoTech divides diffuse light by it, and that
     * of a lamp by the square of the units in a metre. */
    MoTechLight lights[PACK_LIGHT_NAMED_MAX];
    char names[PACK_LIGHT_NAMED_MAX][PACK_LIGHT_NAME_BYTES];
    uint32_t light_count;
    /* The lamps whose light the bake holds already, in the same units. The game lights bodies with them, never walls. */
    MoTechLight baked_lights[PACK_LAMPS_MAX];
    uint32_t baked_light_count;
    MoTechLevelLight level;
    char digest[PACK_LIGHT_DIGEST_BYTES]; /* sha256 of the file, which a bake of this profile names */
} Pack_LightProfile;

/**
 * Reads a light profile.
 * @param text The document.
 * @param size Its size.
 * @param level What its member level must say, such as ragewars:0000.
 * @param out Receives the profile, zero on failure.
 * @param why Receives one line with the reason on failure.
 * @param capacity Size of why.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing argument, MOTECH_ERR_FORMAT for a profile that breaks the form, or
 *         MOTECH_ERR_UNSUPPORTED for a live lamp that is placed from a list of its level.
 */
int Pack_LightProfileParse(const void *text, size_t size, const char *level, Pack_LightProfile *out, char *why,
                           size_t capacity);

/**
 * Loads the light profile of a level, light_profile.json beside its baked light.
 * @param vfs Mounted MoTech virtual file system.
 * @param level Level id.
 * @param out Receives the profile, zero on failure.
 * @param why Receives one line with the reason on failure.
 * @param capacity Size of why.
 * @return The status of Pack_LightProfileParse, MOTECH_ERR_NOT_FOUND when the level has no profile, or the status of the read
 *         that failed.
 */
int Pack_LightProfileLoad(MoTechVfs *vfs, uint32_t level, Pack_LightProfile *out, char *why, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif
