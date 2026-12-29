/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The reader of the first person tracks and the pose at a time of a clip.
 */
#include "assets/pack_weapon_view.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"

enum { KEY_FLOATS = 7, KEY_BYTES = KEY_FLOATS * 4, HEADER_BYTES = 16 };
static constexpr float UNIT_SLACK = 0.001f;

/**
 * Reads a little endian word.
 * @param p Four bytes.
 * @return The word.
 */
static uint32_t word(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8U | (uint32_t)p[2] << 16U | (uint32_t)p[3] << 24U;
}

/**
 * Copies the keys of the clips and checks each.
 * @param view The view.
 * @param bytes The file.
 * @param size Its length.
 * @param out The tracks, whose storage holds room for all keys.
 * @param why Receives the reason of a refusal.
 * @param capacity The size of why.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
static int copy_keys(const Pack_WeaponView *view, const uint8_t *bytes, size_t size, Pack_WeaponTracks *out, char *why,
                     size_t capacity) {
    float (*next)[KEY_FLOATS] = out->storage;
    for (size_t c = 0; c < PACK_VIEW_CLIPS; ++c) {
        const Pack_ViewClip *clip = &view->clips[c];
        const size_t rows = (size_t)clip->frames * view->joint_count;
        if (rows == 0)
            continue;
        if (clip->offset > size || rows > (size - clip->offset) / KEY_BYTES) {
            Com_Text(why, capacity, "%s: a clip has keys past the file", view->tracks);
            return MOTECH_ERR_FORMAT;
        }
        out->keys[c] = next;
        for (size_t k = 0; k < rows; ++k, ++next) {
            float *key = *next;
            memcpy(key, bytes + clip->offset + k * KEY_BYTES, KEY_BYTES);
            const float length = sqrtf(key[3] * key[3] + key[4] * key[4] + key[5] * key[5] + key[6] * key[6]);
            if (!isfinite(key[0] + key[1] + key[2]) || !(fabsf(length - 1.0f) <= UNIT_SLACK)) {
                Com_Text(why, capacity, "%s: a key has no place or a turn off unit length", view->tracks);
                return MOTECH_ERR_FORMAT;
            }
        }
    }
    return MOTECH_OK;
}

/**
 * Loads the tracks a view names.
 * @param vfs The files.
 * @param view The view.
 * @param out Receives the keys, empty on failure.
 * @param why Receives the reason of a refusal.
 * @param capacity The size of why.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT, MOTECH_ERR_NOMEM or the status of the read.
 */
int Pack_WeaponTracksLoad(const MoTechVfs *vfs, const Pack_WeaponView *view, Pack_WeaponTracks *out, char *why, size_t capacity) {
    *out = (Pack_WeaponTracks){};
    void *bytes = nullptr;
    size_t size = 0, rows = 0;
    uint32_t clips = 0;
    int status = motech_vfs_read(vfs, view->tracks, &bytes, &size);
    if (status != MOTECH_OK) {
        Com_Text(why, capacity, "%s: cannot be read (%s)", view->tracks, motech_status_name(status));
        return status;
    }
    for (size_t c = 0; c < PACK_VIEW_CLIPS; ++c) {
        rows += (size_t)view->clips[c].frames * view->joint_count;
        clips += view->clips[c].frames != 0;
    }
    const uint8_t *file = bytes;
    const bool tracks = size >= HEADER_BYTES && memcmp(file, "MTCL", 4) == 0 && word(file + 4) == 1;
    if (!tracks || word(file + 8) != view->joint_count || word(file + 12) != clips) {
        Com_Text(why, capacity, "%s: no MTCL version 1 file of these joints and clips", view->tracks);
        status = MOTECH_ERR_FORMAT;
    } else {
        out->storage = malloc(rows * KEY_BYTES);
        status = out->storage ? copy_keys(view, file, size, out, why, capacity) : MOTECH_ERR_NOMEM;
    }
    motech_vfs_free(bytes);
    if (status != MOTECH_OK)
        Pack_WeaponTracksFree(out);
    return status;
}

/**
 * Releases the keys.
 * @param tracks The tracks.
 */
void Pack_WeaponTracksFree(Pack_WeaponTracks *tracks) {
    free(tracks->storage);
    *tracks = (Pack_WeaponTracks){};
}

/**
 * Gives the length of a clip.
 * @param view The view.
 * @param clip The clip.
 * @return Seconds, 0 for a clip the view does not bring.
 */
float Pack_WeaponClipSeconds(const Pack_WeaponView *view, Pack_ViewClipId clip) {
    const Pack_ViewClip *row = &view->clips[clip];
    return row->frames == 0 ? 0.0f : (float)row->frames / row->rate;
}

/**
 * Writes a place, a turn and a size as a column major matrix.
 * @param position The place.
 * @param rotation The unit turn x y z w.
 * @param scale The size.
 * @param out Receives the matrix.
 */
void Pack_WeaponMatrix(const float position[3], const float rotation[4], float scale, float out[16]) {
    const float x = rotation[0], y = rotation[1], z = rotation[2], w = rotation[3];
    const float matrix[16] = {scale * (1.0f - 2.0f * (y * y + z * z)), scale * 2.0f * (x * y + z * w), scale * 2.0f * (x * z - y * w), 0.0f,
                              scale * 2.0f * (x * y - z * w), scale * (1.0f - 2.0f * (x * x + z * z)), scale * 2.0f * (y * z + x * w), 0.0f,
                              scale * 2.0f * (x * z + y * w), scale * 2.0f * (y * z - x * w), scale * (1.0f - 2.0f * (x * x + y * y)), 0.0f,
                              position[0], position[1], position[2], 1.0f};
    memcpy(out, matrix, sizeof matrix);
}

/**
 * Multiplies two column major matrices.
 * @param a The left one.
 * @param b The right one.
 * @param out Receives a times b. It may be neither of the two.
 */
void Pack_WeaponMultiply(const float a[16], const float b[16], float out[16]) {
    for (size_t column = 0; column < 4; ++column) {
        for (size_t row = 0; row < 4; ++row) {
            float sum = 0.0f;
            for (size_t k = 0; k < 4; ++k)
                sum += a[k * 4 + row] * b[column * 4 + k];
            out[column * 4 + row] = sum;
        }
    }
}

/**
 * Blends two keys, the turn along the shorter way.
 * @param from The key at 0.
 * @param to The key at 1.
 * @param share Where between them.
 * @param out Receives the key.
 */
static void blend(const float from[KEY_FLOATS], const float to[KEY_FLOATS], float share, float out[KEY_FLOATS]) {
    const float dot = from[3] * to[3] + from[4] * to[4] + from[5] * to[5] + from[6] * to[6];
    const float sign = dot < 0.0f ? -1.0f : 1.0f;
    float squares = 0.0f;
    for (size_t i = 0; i < 3; ++i)
        out[i] = from[i] + (to[i] - from[i]) * share;
    for (size_t i = 3; i < KEY_FLOATS; ++i) {
        out[i] = from[i] * (1.0f - share) + to[i] * sign * share;
        squares += out[i] * out[i];
    }
    const float length = sqrtf(squares); /* two unit turns less than half a turn apart never blend to nothing */
    for (size_t i = 3; i < KEY_FLOATS; ++i)
        out[i] /= length;
}

/**
 * Poses the joints at a time of a clip.
 * @param view The view.
 * @param tracks Its keys.
 * @param clip A clip the view brings.
 * @param seconds The time from the start of the clip.
 * @param out Receives a column major matrix for each joint, in the space of the model.
 */
void Pack_WeaponPoseAt(const Pack_WeaponView *view, const Pack_WeaponTracks *tracks, Pack_ViewClipId clip, float seconds,
                       float (*out)[16]) {
    const Pack_ViewClip *row = &view->clips[clip];
    const float frames = (float)row->frames, last = frames - 1.0f;
    float at = fmaxf(seconds, 0.0f) * row->rate;
    at = row->loop ? fmodf(at, frames) : fminf(at, last);
    const uint32_t first = (uint32_t)at < row->frames ? (uint32_t)at : row->frames - 1;
    uint32_t second = first + 1;
    if (second == row->frames)
        second = row->loop ? 0 : first;
    const float (*keys)[KEY_FLOATS] = (const float (*)[KEY_FLOATS])tracks->keys[clip];
    for (uint32_t j = 0; j < view->joint_count; ++j) {
        float key[KEY_FLOATS], local[16];
        blend(keys[(size_t)first * view->joint_count + j], keys[(size_t)second * view->joint_count + j], at - (float)first, key);
        Pack_WeaponMatrix(key, key + 3, 1.0f, local);
        const int32_t parent = view->joints[j].parent;
        if (parent < 0)
            memcpy(out[j], local, sizeof local);
        else
            Pack_WeaponMultiply(out[parent], local, out[j]);
    }
}
