/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The strict reader of motech.baked-light/1 and the lookups of a loaded bake. */
#include "assets/pack_light.h"

#include <inttypes.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_additive.h"
#include "assets/pack_json.h"
#include "qcommon/com_game.h"
#include "qcommon/com_sha256.h"

enum {
    PATH_BYTES = 256,
    CORNERS_HEADER = 16,
    PIECE_BYTES = 24,
    CORNER_BYTES = 8,
    PROBES_HEADER = 52,
    PROBE_BYTES = 37,
    PROBE_SIDE_LIMIT = 4096, /* probes along one axis: 8 kilometres at 2 metres */
    IMAGE_SIDE_LIMIT = 16384,
    PARTS = 3
};

/** The parts of the light that are mixed, by their names in the file. */
static const struct {
    const char *name;
    MoTechLightPart part;
} k_parts[PARTS] = {{"lamps", MOTECH_LIGHT_PART_LAMPS}, {"sky", MOTECH_LIGHT_PART_SKY},
                    {"bounce", MOTECH_LIGHT_PART_BOUNCE}};

/** What one load works on. */
typedef struct Load {
    MoTechVfs *vfs;
    char *why;
    size_t capacity;
} Load;

/** The files of a level. */
typedef struct Files {
    char path[PATH_BYTES];   /* the document */
    char source[PATH_BYTES]; /* the level file that the bake must match */
    char level[PATH_BYTES];  /* the name that the document gives the level */
} Files;

/** The size of the images and the files that the document names. The paths live as long as the document. */
typedef struct Form {
    uint32_t width, height;
    const char *corners;
    const char *probes;
} Form;

/**
 * Notes why a bake is refused.
 * @param load The load.
 * @param status Status to give back.
 * @param format The reason.
 * @return status.
 */
[[gnu::format(printf, 3, 4)]] static int refuse(const Load *load, int status, const char *format, ...) {
    if (load->why && load->capacity) {
        va_list list;
        va_start(list, format);
        /* A long reason may be cut. */
        if (vsnprintf(load->why, load->capacity, format, list) < 0)
            load->why[0] = '\0';
        va_end(list);
    }
    return status;
}

/** Reads a little endian word. */
static uint32_t word(const uint8_t *at) {
    return (uint32_t)at[0] | (uint32_t)at[1] << 8u | (uint32_t)at[2] << 16u | (uint32_t)at[3] << 24u;
}

/** Reads a little endian float. */
static float real(const uint8_t *at) {
    const uint32_t bits = word(at);
    float out;
    static_assert(sizeof out == sizeof bits, "a float is one word");
    memcpy(&out, &bits, sizeof out);
    return out;
}

/**
 * Reads a file that the bake names. One that is absent is a broken bake and not a level without one.
 * @param load The load.
 * @param path Pack path.
 * @param bytes Receives the file, given back with motech_vfs_free.
 * @param size Receives its size.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int read_named(const Load *load, const char *path, void **bytes, size_t *size) {
    const int status = motech_vfs_read(load->vfs, path, bytes, size);
    if (status == MOTECH_OK)
        return MOTECH_OK;
    return refuse(load, status == MOTECH_ERR_NOT_FOUND ? MOTECH_ERR_FORMAT : status, "%s: the file cannot be read", path);
}

/**
 * Gives a member that must be a pack path.
 * @param value The member.
 * @return The path, or nullptr.
 */
static const char *path_of(const Com_Json *value) {
    const char *path = Com_JsonGetString(value, nullptr);
    return path && path[0] && strlen(path) < PATH_BYTES ? path : nullptr;
}

/** Orders two pieces by sector and then prop. */
static int piece_order(const void *left, const void *right) {
    const Pack_LightPiece *a = left, *b = right;
    if (a->sector != b->sector)
        return a->sector < b->sector ? -1 : 1;
    return a->prop < b->prop ? -1 : a->prop > b->prop;
}

/**
 * Reads the pieces.
 * @param load The load.
 * @param path Pack path of baked-light.bin.
 * @param at The first piece in the file.
 * @param out Receives them, with its counts set and its room made.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
static int read_pieces(const Load *load, const char *path, const uint8_t *at, Pack_BakedLight *out) {
    for (uint32_t i = 0; i < out->piece_count; ++i, at += PIECE_BYTES) {
        const Pack_LightPiece piece = {.sector = word(at),
                                       .prop = word(at + 4),
                                       .object = word(at + 8),
                                       .variant = word(at + 12),
                                       .first_corner = word(at + 16),
                                       .corner_count = word(at + 20)};
        out->pieces[i] = piece;
        const bool whole = piece.corner_count > 0 && piece.corner_count % 3u == 0;
        const bool inside = piece.first_corner <= out->corner_count &&
                            piece.corner_count <= out->corner_count - piece.first_corner;
        if (!whole || !inside)
            return refuse(load, MOTECH_ERR_FORMAT, "%s: piece %" PRIu32 " has no whole triangles in the file", path, i);
    }
    return MOTECH_OK;
}

/**
 * Reads the places of the corners in the image.
 * @param load The load.
 * @param path Pack path of baked-light.bin.
 * @param at The first corner in the file.
 * @param out Receives them, with its counts set and its room made.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
static int read_places(const Load *load, const char *path, const uint8_t *at, Pack_BakedLight *out) {
    for (uint32_t i = 0; i < out->corner_count; ++i, at += CORNER_BYTES)
        for (int k = 0; k < 2; ++k) {
            const float value = real(at + (size_t)k * 4u);
            out->corners[i][k] = value;
            if (!(value >= 0.0f && value <= 1.0f))
                return refuse(load, MOTECH_ERR_FORMAT, "%s: corner %" PRIu32 " lies outside the image", path, i);
        }
    return MOTECH_OK;
}

/**
 * Orders the pieces for the lookup and checks that none is there twice.
 * @param load The load.
 * @param path Pack path of baked-light.bin.
 * @param out The pieces.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
static int order_pieces(const Load *load, const char *path, Pack_BakedLight *out) {
    qsort(out->pieces, out->piece_count, sizeof *out->pieces, piece_order);
    for (uint32_t i = 1; i < out->piece_count; ++i)
        if (piece_order(&out->pieces[i - 1], &out->pieces[i]) == 0)
            return refuse(load, MOTECH_ERR_FORMAT, "%s: prop %" PRIu32 " of sector %" PRIu32 " is there twice", path,
                          out->pieces[i].prop, out->pieces[i].sector);
    return MOTECH_OK;
}

/**
 * Reads the pieces and their corners.
 * @param load The load.
 * @param path Pack path of baked-light.bin.
 * @param out Receives them.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int read_corners(const Load *load, const char *path, Pack_BakedLight *out) {
    void *bytes = nullptr;
    size_t size = 0;
    int status = read_named(load, path, &bytes, &size);
    if (status != MOTECH_OK)
        return status;
    const uint8_t *file = bytes;
    const bool headed = size >= CORNERS_HEADER && memcmp(file, "MTBL", 4) == 0 && word(file + 4) == 1;
    const uint32_t pieces = headed ? word(file + 8) : 0;
    const uint32_t corners = headed ? word(file + 12) : 0;
    if (pieces == 0 || corners == 0 ||
        (uint64_t)CORNERS_HEADER + (uint64_t)pieces * PIECE_BYTES + (uint64_t)corners * CORNER_BYTES != size) {
        motech_vfs_free(bytes);
        return refuse(load, MOTECH_ERR_FORMAT, "%s: the header does not fit the file", path);
    }
    out->pieces = calloc(pieces, sizeof *out->pieces);
    out->corners = calloc(corners, sizeof *out->corners);
    if (!out->pieces || !out->corners) {
        motech_vfs_free(bytes);
        return refuse(load, MOTECH_ERR_NOMEM, "%s: no memory", path);
    }
    out->piece_count = pieces;
    out->corner_count = corners;
    const uint8_t *at = file + CORNERS_HEADER;
    status = read_pieces(load, path, at, out);
    if (status == MOTECH_OK)
        status = read_places(load, path, at + (size_t)pieces * PIECE_BYTES, out);
    motech_vfs_free(bytes);
    return status == MOTECH_OK ? order_pieces(load, path, out) : status;
}

/**
 * Tells whether a scale of the light can be used.
 * @param scale The scale.
 * @return True for a finite one that is not negative.
 */
static bool scale_valid(float scale) {
    return isfinite(scale) && scale >= 0.0f;
}

/**
 * Reads the head of the grid of weak light.
 * @param file The file.
 * @param size Its size.
 * @param out Receives the grid and the scales.
 * @param total Receives the count of the probes.
 * @return True for a head that fits the file.
 */
static bool read_probe_head(const uint8_t *file, size_t size, Pack_LightProbes *out, uint64_t *total) {
    if (size < PROBES_HEADER || memcmp(file, "MTLP", 4) != 0 || word(file + 4) != 1)
        return false;
    *total = 1;
    for (size_t k = 0; k < 3; ++k) {
        out->origin[k] = real(file + 8 + k * 4);
        out->step[k] = real(file + 20 + k * 4);
        out->count[k] = word(file + 32 + k * 4);
        const bool placed = isfinite(out->origin[k]) && isfinite(out->step[k]) && out->step[k] > 0.0f;
        const bool counted = out->count[k] > 0 && out->count[k] <= PROBE_SIDE_LIMIT;
        if (!placed || !counted)
            return false;
        *total *= out->count[k];
    }
    out->sky_scale = real(file + 44);
    out->bounce_scale = real(file + 48);
    return scale_valid(out->sky_scale) && scale_valid(out->bounce_scale) && PROBES_HEADER + *total * PROBE_BYTES == size;
}

/**
 * Checks the byte that heads each probe: 1 for one in the open, 0 for one inside a wall.
 * @param probes The probes.
 * @param total Their count.
 * @param open Receives whether one stands in the open.
 * @return True when each is 0 or 1.
 */
static bool probes_valid(const uint8_t *probes, uint64_t total, bool *open) {
    *open = false;
    for (uint64_t i = 0; i < total; ++i) {
        const uint8_t valid = probes[i * PROBE_BYTES];
        if (valid > 1)
            return false;
        *open = *open || valid == 1;
    }
    return true;
}

/**
 * Reads the grid of weak light.
 * @param load The load.
 * @param path Pack path of light-probes.bin.
 * @param out Receives it.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int read_probes(const Load *load, const char *path, Pack_LightProbes *out) {
    void *bytes = nullptr;
    size_t size = 0;
    const int status = read_named(load, path, &bytes, &size);
    if (status != MOTECH_OK)
        return status;
    const uint8_t *file = bytes;
    uint64_t total = 0;
    bool open = false;
    const bool ok = read_probe_head(file, size, out, &total) && probes_valid(file + PROBES_HEADER, total, &open);
    if (ok && open) {
        out->probes = malloc((size_t)(total * PROBE_BYTES));
        if (out->probes)
            memcpy(out->probes, file + PROBES_HEADER, (size_t)(total * PROBE_BYTES));
    }
    motech_vfs_free(bytes);
    if (!ok || !open)
        return refuse(load, MOTECH_ERR_FORMAT, "%s: %s", path,
                      ok ? "every probe lies inside a wall" : "the header does not fit the file");
    return out->probes ? MOTECH_OK : refuse(load, MOTECH_ERR_NOMEM, "%s: no memory", path);
}

/**
 * Reads one image of the bake.
 * @param load The load.
 * @param value The member with its path.
 * @param width Width that the bake states.
 * @param height Height that it states.
 * @param out Receives the image.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int read_image(const Load *load, const Com_Json *value, uint32_t width, uint32_t height, Pack_Image *out) {
    const char *path = path_of(value);
    if (!path)
        return refuse(load, MOTECH_ERR_FORMAT, "baked-light.json: an image has no path");
    const int status = Pack_ImageLoad(load->vfs, path, out);
    if (status != MOTECH_OK)
        return refuse(load, status == MOTECH_ERR_NOT_FOUND ? MOTECH_ERR_FORMAT : status, "%s: the image cannot be read", path);
    if (out->width != width || out->height != height)
        return refuse(load, MOTECH_ERR_FORMAT, "%s: the image is %" PRIu32 " by %" PRIu32 " and not %" PRIu32 " by %" PRIu32,
                      path, out->width, out->height, width, height);
    return MOTECH_OK;
}

/**
 * Gives the weighed light of one texel: every part turned back into light, weighed by the style and added.
 * @param parts The images.
 * @param scales Their scales.
 * @param style The style.
 * @param texel Index of the texel.
 * @return The light.
 */
static MoTechVec3 texel_light(const Pack_Image parts[PARTS], const float scales[PARTS], const MoTechLightStyle *style,
                              size_t texel) {
    MoTechVec3 sum = {0.0f, 0.0f, 0.0f};
    for (size_t p = 0; p < PARTS; ++p) {
        const uint8_t *stored = parts[p].rgba + texel * 4u;
        float light[3];
        for (size_t k = 0; k < 3; ++k) {
            const float root = (float)stored[k] / 255.0f;
            light[k] = scales[p] * root * root;
        }
        sum = motech_vec3_add(sum, motech_light_style_weigh(style, k_parts[p].part, (MoTechVec3){light[0], light[1], light[2]}));
    }
    return sum;
}

/**
 * Mixes the parts into one image. The weights of a level are fixed, so the shader reads one image and not three.
 * @param load The load.
 * @param parts The images, all of one size.
 * @param scales Their scales.
 * @param style The style.
 * @param out Receives the image and its scale.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int mix(const Load *load, const Pack_Image parts[PARTS], const float scales[PARTS], const MoTechLightStyle *style,
               Pack_BakedLight *out) {
    const size_t texels = (size_t)parts[0].width * parts[0].height;
    out->light.rgba = malloc(texels * 4u);
    if (!out->light.rgba)
        return refuse(load, MOTECH_ERR_NOMEM, "baked-light.json: no memory for the mixed light");
    out->light.width = parts[0].width;
    out->light.height = parts[0].height;
    float most = 0.0f;
    for (size_t i = 0; i < texels; ++i) {
        const MoTechVec3 light = texel_light(parts, scales, style, i);
        most = fmaxf(most, fmaxf(light.x, fmaxf(light.y, light.z)));
    }
    out->light_scale = most;
    for (size_t i = 0; i < texels; ++i) {
        const MoTechVec3 light = texel_light(parts, scales, style, i);
        const float value[3] = {light.x, light.y, light.z};
        uint8_t *stored = out->light.rgba + i * 4u;
        for (size_t k = 0; k < 3; ++k)
            stored[k] = most > 0.0f ? (uint8_t)lrintf(sqrtf(fminf(value[k] / most, 1.0f)) * 255.0f) : 0u;
        stored[3] = 255u;
    }
    return MOTECH_OK;
}

/**
 * Reads the channels of the suns and live lamps.
 * @param load The load.
 * @param value The member channels.
 * @param out Receives them.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
static int read_channels(const Load *load, const Com_Json *value, Pack_BakedLight *out) {
    static const char *const letters[] = {"r", "g", "b", "a"};
    if (!Com_JsonIsObject(value) || Com_JsonSize(value) > PACK_LIGHT_NAMED_MAX)
        return refuse(load, MOTECH_ERR_FORMAT, "baked-light.json: visibility names no channels or more than %d",
                      PACK_LIGHT_NAMED_MAX);
    for (size_t i = 0; i < Com_JsonSize(value); ++i) {
        const char *name = Com_JsonKeyAt(value, i, nullptr);
        Pack_LightChannel *channel = &out->channels[out->channel_count];
        uint32_t letter = 0;
        while (letter < 4 && !Pack_JsonIs(Com_JsonAt(value, i), letters[letter]))
            ++letter;
        const size_t length = strlen(name);
        if (letter == 4 || length == 0 || length >= sizeof channel->name)
            return refuse(load, MOTECH_ERR_FORMAT, "baked-light.json: the light %.63s has no channel r, g, b or a", name);
        memcpy(channel->name, name, length + 1);
        channel->channel = letter;
        ++out->channel_count;
    }
    return MOTECH_OK;
}

/**
 * Checks that the bake was made from this build of the level.
 * @param load The load.
 * @param source The member source.
 * @param path Pack path of the file that must match.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int check_source(const Load *load, const Com_Json *source, const char *path) {
    const char *wanted = Com_JsonIsObject(source) ? Com_JsonGetString(Com_JsonMember(source, path), nullptr) : nullptr;
    if (!wanted)
        return refuse(load, MOTECH_ERR_FORMAT, "baked-light.json: source does not name %s", path);
    void *bytes = nullptr;
    size_t size = 0;
    const int status = read_named(load, path, &bytes, &size);
    if (status != MOTECH_OK)
        return status;
    char digest[PACK_LIGHT_DIGEST_BYTES];
    Com_SHA256(bytes, size, digest);
    motech_vfs_free(bytes);
    if (strcmp(digest, wanted) != 0)
        return refuse(load, MOTECH_ERR_FORMAT, "%s: the light was baked from another build of this level", path);
    return MOTECH_OK;
}

/**
 * Reads a whole image side.
 * @param value The member.
 * @param out Receives it.
 * @return True for a whole number from 1 to IMAGE_SIDE_LIMIT.
 */
static bool side(const Com_Json *value, uint32_t *out) {
    if (!Com_JsonIsInteger(value))
        return false;
    const double read = Com_JsonGetNumber(value);
    if (!(read >= 1.0 && read <= (double)IMAGE_SIDE_LIMIT))
        return false;
    *out = (uint32_t)read;
    return true;
}

/**
 * Reads the size, the exposure and the ceiling of the light.
 * @param doc The document.
 * @param form Receives the image size.
 * @param out Receives the exposure and the ceiling.
 * @return True when each is inside its range.
 */
static bool read_measures(const Com_Json *doc, Form *form, Pack_BakedLight *out) {
    float density = 0.0f;
    if (!side(Com_JsonMember(doc, "width"), &form->width) || !side(Com_JsonMember(doc, "height"), &form->height))
        return false;
    if (!Pack_JsonFloat(Com_JsonMember(doc, "texels_per_metre"), 0.0, &density) || !(density > 0.0f))
        return false;
    if (!Pack_JsonFloat(Com_JsonMember(doc, "exposure"), 0.0, &out->exposure) || !(out->exposure > 0.0f))
        return false;
    return Pack_JsonFloat(Com_JsonMember(doc, "ceiling"), 0.2, &out->ceiling) && out->ceiling <= 1.0f;
}

/**
 * Reads what the document itself says of the light.
 * @param doc The document.
 * @param level What its member level must say.
 * @param form Receives the image size and the paths.
 * @param out Receives the profile, the exposure and the ceiling.
 * @return True for a whole document of the level.
 */
static bool read_form(const Com_Json *doc, const char *level, Form *form, Pack_BakedLight *out) {
    static const char *const names[] = {"schema", "level", "source",     "profile",  "width",   "height", "texels_per_metre",
                                        "corners", "probes", "parts", "visibility", "exposure", "ceiling", nullptr};
    static const char *const part_names[] = {"lamps", "sky", "bounce", nullptr};
    static const char *const visibility_names[] = {"image", "channels", nullptr};
    if (!Pack_JsonOnly(doc, names) || !Pack_JsonIs(Com_JsonMember(doc, "schema"), "motech.baked-light/1") ||
        !Pack_JsonIs(Com_JsonMember(doc, "level"), level))
        return false;
    if (!Pack_JsonOnly(Com_JsonMember(doc, "parts"), part_names) ||
        !Pack_JsonOnly(Com_JsonMember(doc, "visibility"), visibility_names) || !read_measures(doc, form, out))
        return false;
    form->corners = path_of(Com_JsonMember(doc, "corners"));
    form->probes = path_of(Com_JsonMember(doc, "probes"));
    const char *profile = Com_JsonGetString(Com_JsonMember(doc, "profile"), nullptr);
    if (!profile || strlen(profile) != PACK_LIGHT_DIGEST_BYTES - 1)
        return false;
    memcpy(out->profile, profile, PACK_LIGHT_DIGEST_BYTES);
    return form->corners && form->probes;
}

/**
 * Reads the images of the parts and mixes them.
 * @param load The load.
 * @param parts The member parts.
 * @param form The size of the images.
 * @param style The style.
 * @param out Receives the mixed light.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int read_parts(const Load *load, const Com_Json *parts, const Form *form, const MoTechLightStyle *style,
                      Pack_BakedLight *out) {
    static const char *const image_names[] = {"image", "scale", nullptr};
    Pack_Image images[PARTS] = {0};
    float scales[PARTS] = {0};
    int status = MOTECH_OK;
    for (size_t p = 0; p < PARTS && status == MOTECH_OK; ++p) {
        const Com_Json *part = Com_JsonMember(parts, k_parts[p].name);
        if (!Pack_JsonOnly(part, image_names) || !Pack_JsonFloat(Com_JsonMember(part, "scale"), 0.0, &scales[p]))
            status = refuse(load, MOTECH_ERR_FORMAT, "baked-light.json: the part %s has no image and scale", k_parts[p].name);
        else
            status = read_image(load, Com_JsonMember(part, "image"), form->width, form->height, &images[p]);
    }
    if (status == MOTECH_OK)
        status = mix(load, images, scales, style, out);
    for (size_t p = 0; p < PARTS; ++p)
        Pack_ImageFree(&images[p]);
    return status;
}

/**
 * Reads the document and every file it names.
 * @param load The load.
 * @param doc The document.
 * @param files What its members level and source must say.
 * @param style The style.
 * @param out Receives the light.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int read_document(const Load *load, const Com_Json *doc, const Files *files, const MoTechLightStyle *style,
                         Pack_BakedLight *out) {
    const Com_Json *visibility = Com_JsonMember(doc, "visibility");
    Form form = {0};
    if (!read_form(doc, files->level, &form, out))
        return refuse(load, MOTECH_ERR_FORMAT, "baked-light.json: it is no whole motech.baked-light/1 of %s", files->level);
    int status = check_source(load, Com_JsonMember(doc, "source"), files->source);
    if (status == MOTECH_OK)
        status = read_channels(load, Com_JsonMember(visibility, "channels"), out);
    if (status == MOTECH_OK)
        status = read_corners(load, form.corners, out);
    if (status == MOTECH_OK)
        status = read_probes(load, form.probes, &out->air);
    if (status == MOTECH_OK)
        status = read_image(load, Com_JsonMember(visibility, "image"), form.width, form.height, &out->visibility);
    return status == MOTECH_OK ? read_parts(load, Com_JsonMember(doc, "parts"), &form, style, out) : status;
}

/**
 * Names the files of a level.
 * @param load The load.
 * @param level The level.
 * @param files Receives them.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for no level, or MOTECH_ERR_INVALID for a path that is too long.
 */
static int name_files(const Load *load, uint32_t level, Files *files) {
    bool fits;
    if (level < PACK_LEVEL_FIRST) {
        fits = snprintf(files->path, PATH_BYTES, COM_GAME_LEVEL_LIGHT PRIu32 "/baked-light.json", level) < PATH_BYTES &&
               snprintf(files->source, PATH_BYTES, "levels/%04" PRIu32 "/scene_index.bin", level) < PATH_BYTES &&
               snprintf(files->level, PATH_BYTES, COM_GAME_LEVEL_NAME PRIu32, level) < PATH_BYTES;
    } else {
        const Pack_Arena *arena = Pack_ArenaByLevel(level);
        if (!arena)
            return refuse(load, MOTECH_ERR_NOT_FOUND, "level %" PRIu32 " is no arena of a pack", level);
        fits = snprintf(files->path, PATH_BYTES, "%s/baked-light.json", arena->directory) < PATH_BYTES &&
               snprintf(files->source, PATH_BYTES, "%s/level.glb", arena->directory) < PATH_BYTES &&
               snprintf(files->level, PATH_BYTES, "%s", arena->name) < PATH_BYTES;
    }
    return fits ? MOTECH_OK : refuse(load, MOTECH_ERR_INVALID, "the path of level %" PRIu32 " is too long", level);
}

int Pack_BakedLightLoad(MoTechVfs *vfs, uint32_t level, const MoTechLightStyle *style, Pack_BakedLight *out, char *why,
                        size_t capacity) {
    const Load load = {vfs, why, capacity};
    if (why && capacity)
        why[0] = '\0';
    if (!out)
        return refuse(&load, MOTECH_ERR_INVALID, "no place for the baked light");
    *out = (Pack_BakedLight){0};
    if (!vfs || !style || !motech_light_style_valid(style))
        return refuse(&load, MOTECH_ERR_INVALID, "a baked light needs a mounted pack and a valid style");
    Files files;
    int status = name_files(&load, level, &files);
    if (status != MOTECH_OK)
        return status;
    void *bytes = nullptr;
    size_t size = 0;
    status = motech_vfs_read(vfs, files.path, &bytes, &size);
    if (status != MOTECH_OK)
        return refuse(&load, status, "%s: the file cannot be read", files.path);
    Com_Json *doc = Com_JsonParse(bytes, size);
    motech_vfs_free(bytes);
    status = doc ? read_document(&load, doc, &files, style, out)
                 : refuse(&load, MOTECH_ERR_FORMAT, "%s: it is no JSON", files.path);
    Com_JsonFree(doc);
    if (status != MOTECH_OK)
        Pack_BakedLightFree(out);
    return status;
}

void Pack_BakedLightFree(Pack_BakedLight *light) {
    if (!light)
        return;
    free(light->pieces);
    free(light->corners);
    free(light->air.probes);
    Pack_ImageFree(&light->light);
    Pack_ImageFree(&light->visibility);
    *light = (Pack_BakedLight){0};
}

const Pack_LightPiece *Pack_BakedLightPiece(const Pack_BakedLight *light, uint32_t sector, uint32_t prop) {
    if (!light || light->piece_count == 0)
        return nullptr;
    const Pack_LightPiece key = {.sector = sector, .prop = prop};
    return bsearch(&key, light->pieces, light->piece_count, sizeof key, piece_order);
}

int Pack_BakedLightChannel(const Pack_BakedLight *light, const char *name) {
    for (uint32_t i = 0; light && name && i < light->channel_count; ++i)
        if (strcmp(light->channels[i].name, name) == 0)
            return (int)light->channels[i].channel;
    return -1;
}

/**
 * Adds a share of one probe to a cube.
 * @param air The grid.
 * @param index Number of the probe.
 * @param share Its weight.
 * @param out The cube.
 */
static void probe_add(const Pack_LightProbes *air, size_t index, float share, Pack_LightCube *out) {
    const uint8_t *stored = air->probes + index * PROBE_BYTES + 1u;
    for (size_t face = 0; face < PACK_LIGHT_FACES; ++face)
        for (size_t k = 0; k < 3; ++k) {
            const float sky = (float)stored[face * 3u + k] / 255.0f;
            const float bounce = (float)stored[(PACK_LIGHT_FACES + face) * 3u + k] / 255.0f;
            out->sky[face][k] += share * air->sky_scale * sky * sky;
            out->bounce[face][k] += share * air->bounce_scale * bounce * bounce;
        }
}

/** The place of a point in the grid: the probes on both sides of it along each axis and how far it is from the lower. */
typedef struct Cell {
    float place[3];
    size_t low[3], high[3];
    float part[3];
} Cell;

/**
 * Gives the number of a probe.
 * @param air The grid.
 * @param x Its place along the first axis.
 * @param y Its place along the second axis.
 * @param z Its place along the third axis.
 * @return The number.
 */
static size_t probe_index(const Pack_LightProbes *air, size_t x, size_t y, size_t z) {
    const size_t row = air->count[0], plane = row * air->count[1];
    return x + y * row + z * plane;
}

/**
 * Finds the place of a point in the grid. A point outside takes the nearest place on its edge.
 * @param air The grid.
 * @param metres The point.
 * @return The place.
 */
static Cell cell_at(const Pack_LightProbes *air, const float metres[3]) {
    Cell cell;
    for (size_t k = 0; k < 3; ++k) {
        const float last = (float)(air->count[k] - 1u);
        cell.place[k] = fminf(fmaxf((metres[k] - air->origin[k]) / air->step[k], 0.0f), last);
        cell.low[k] = (size_t)cell.place[k];
        cell.high[k] = cell.low[k] + 1u < air->count[k] ? cell.low[k] + 1u : cell.low[k];
        cell.part[k] = cell.place[k] - (float)cell.low[k];
    }
    return cell;
}

/**
 * Adds the shares of the open probes around a place.
 * @param air The grid.
 * @param cell The place.
 * @param out The cube.
 * @return The sum of the shares, 0 when every probe lies inside a wall.
 */
static float add_around(const Pack_LightProbes *air, const Cell *cell, Pack_LightCube *out) {
    float total = 0.0f;
    for (unsigned corner = 0; corner < 8u; ++corner) {
        float share = 1.0f;
        size_t at[3];
        for (size_t k = 0; k < 3; ++k) {
            const bool far = (corner >> k & 1u) != 0;
            at[k] = far ? cell->high[k] : cell->low[k];
            share *= far ? cell->part[k] : 1.0f - cell->part[k];
        }
        const size_t index = probe_index(air, at[0], at[1], at[2]);
        if (share > 0.0f && air->probes[index * PROBE_BYTES]) {
            probe_add(air, index, share, out);
            total += share;
        }
    }
    return total;
}

/**
 * Finds the open probe nearest to a place.
 * @param air The grid.
 * @param cell The place.
 * @return Its number, SIZE_MAX when none is open.
 */
static size_t nearest_open(const Pack_LightProbes *air, const Cell *cell) {
    size_t best = SIZE_MAX;
    float nearest = INFINITY;
    for (size_t z = 0; z < air->count[2]; ++z)
        for (size_t y = 0; y < air->count[1]; ++y)
            for (size_t x = 0; x < air->count[0]; ++x) {
                const size_t index = probe_index(air, x, y, z);
                if (!air->probes[index * PROBE_BYTES])
                    continue;
                const float away[3] = {((float)x - cell->place[0]) * air->step[0],
                                       ((float)y - cell->place[1]) * air->step[1],
                                       ((float)z - cell->place[2]) * air->step[2]};
                const float distance = away[0] * away[0] + away[1] * away[1] + away[2] * away[2];
                if (distance < nearest) {
                    nearest = distance;
                    best = index;
                }
            }
    return best;
}

void Pack_LightAirAt(const Pack_LightProbes *air, const float metres[3], Pack_LightCube *out) {
    *out = (Pack_LightCube){0};
    if (!air || !air->probes)
        return;
    if (air->count[0] == 0 || air->count[1] == 0 || air->count[2] == 0)
        return;
    const Cell cell = cell_at(air, metres);
    const float total = add_around(air, &cell, out);
    if (total > 0.0f) {
        for (size_t face = 0; face < PACK_LIGHT_FACES; ++face)
            for (size_t k = 0; k < 3; ++k) {
                out->sky[face][k] /= total;
                out->bounce[face][k] /= total;
            }
        return;
    }
    /* Every probe around the place lies inside a wall. */
    const size_t best = nearest_open(air, &cell);
    if (best != SIZE_MAX)
        probe_add(air, best, 1.0f, out);
}

void Pack_LightCubeFacing(const float faces[PACK_LIGHT_FACES][3], const float normal[3], float out[3]) {
    for (size_t k = 0; k < 3; ++k)
        out[k] = 0.0f;
    for (size_t axis = 0; axis < 3; ++axis) {
        const float *face = faces[axis * 2u + (normal[axis] < 0.0f ? 1u : 0u)];
        for (size_t k = 0; k < 3; ++k)
            out[k] += normal[axis] * normal[axis] * face[k];
    }
}
