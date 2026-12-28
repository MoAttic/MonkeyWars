/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The first person clips of a pack weapon: the keys of its tracks and the joints they give at a time.
 */
#ifndef PACK_WEAPON_VIEW_H
#define PACK_WEAPON_VIEW_H

#include "assets/pack_weapon.h"
#include "motech/pack.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The keys of every clip, in one block. A key is the place x y z and the turn x y z w of a joint in the space of its parent. */
typedef struct Pack_WeaponTracks {
    float (*keys[PACK_VIEW_CLIPS])[7]; /* frames * joint_count rows, nullptr for a clip the weapon does not bring */
    void *storage;
} Pack_WeaponTracks;

/**
 * Loads the tracks a weapon names. The file is MTCL version 1, the form of the tracks of a character.
 * @param vfs The files.
 * @param spec The weapon.
 * @param out Receives the keys, empty on failure.
 * @param why Receives the reason of a refusal.
 * @param capacity The size of why.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT, MOTECH_ERR_NOMEM or the status of the read.
 */
int Pack_WeaponTracksLoad(const MoTechVfs *vfs, const Pack_WeaponSpec *spec, Pack_WeaponTracks *out, char *why, size_t capacity);

/**
 * Releases the keys.
 * @param tracks The tracks.
 */
void Pack_WeaponTracksFree(Pack_WeaponTracks *tracks);

/**
 * Gives the length of a clip.
 * @param spec The weapon.
 * @param clip The clip.
 * @return Seconds, 0 for a clip the weapon does not bring.
 */
float Pack_WeaponClipSeconds(const Pack_WeaponSpec *spec, Pack_ViewClipId clip);

/**
 * Poses the joints at a time of a clip, between its two nearest frames. A clip that does not loop holds its last frame.
 * @param spec The weapon.
 * @param tracks Its keys.
 * @param clip A clip the weapon brings.
 * @param seconds The time from the start of the clip.
 * @param out Receives a column major matrix for each joint, in the space of the model.
 */
void Pack_WeaponPoseAt(const Pack_WeaponSpec *spec, const Pack_WeaponTracks *tracks, Pack_ViewClipId clip, float seconds,
                       float (*out)[16]);

/**
 * Writes a place, a turn and a size as a column major matrix.
 * @param position The place.
 * @param rotation The unit turn x y z w.
 * @param scale The size.
 * @param out Receives the matrix.
 */
void Pack_WeaponMatrix(const float position[3], const float rotation[4], float scale, float out[16]);

/**
 * Multiplies two column major matrices.
 * @param a The left one.
 * @param b The right one.
 * @param out Receives a times b. It may be neither of the two.
 */
void Pack_WeaponMultiply(const float a[16], const float b[16], float out[16]);

#ifdef __cplusplus
}
#endif

#endif
