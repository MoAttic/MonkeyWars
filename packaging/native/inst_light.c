/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The light pack of inst_light.h. */
#include "packaging/native/inst_light.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_pk3.h"
#include "packaging/native/inst_light_scene.h"
#include "packaging/native/inst_light_tiles.h"
#include "packaging/native/inst_light_walls.h"
#include "packaging/native/inst_png.h"
#include "packaging/native/inst_zip.h"
#include "qcommon/com_json.h"
#include "qcommon/com_sha256.h"

enum {
    LEVELS = 36,
    PATH_BYTES = 512,
    FILE_LIMIT = 64 << 20,
    PIECE_BYTES = 24,
    CORNERS_HEAD = 16,
    PROBE_HEAD = 52,
    PROBE_BYTES = INST_LIGHT_PROBE + 1
};
static const double DARK_PAINT = 1e-4; /* stored paint under which the colour of the light is that of the vertex */
static const double DIMMEST = 1e-6;    /* the least scale of a probe */

/** One level at work. */
typedef struct {
    InstZipWriter *zip;
    unsigned level;
    InstLightTiles tiles;
    InstLightScene scene;
    InstLightWalls walls;
    float (*old)[3]; /* the old light of the wall at hand */
    uint8_t *light, *open;
    char *err;
    size_t capacity;
} Work;

/** Notes why the pack is refused. Gives false. */
static bool refuse(const Work *work, const char *reason)
{
    if (work->capacity && snprintf(work->err, work->capacity, "the light of level %04u: %s", work->level, reason) < 0) work->err[0] = '\0';
    return false;
}

/** Reads a whole file, freed by the caller, or gives nullptr. */
static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *file = fopen(path, "rb");
    if (!file) return nullptr;
    uint8_t *bytes = nullptr;
    const long length = fseek(file, 0, SEEK_END) ? -1 : ftell(file);
    if (length > 0 && length <= FILE_LIMIT && !fseek(file, 0, SEEK_SET)) bytes = malloc((size_t)length);
    if (bytes && fread(bytes, 1, (size_t)length, file) != (size_t)length) {
        free(bytes);
        bytes = nullptr;
    }
    *size = bytes ? (size_t)length : 0;
    (void)fclose(file); /* it was only read */
    return bytes;
}

/* ---- The old light ---- */

static double decoded(double stored) { return stored <= 0.04045 ? stored / 12.92 : pow((stored + 0.055) / 1.055, 2.4); }
static double encoded(double light) { return light <= 0.0031308 ? light * 12.92 : 1.055 * pow(light, 1 / 2.4) - 0.055; }

/** Gives the light that shows on a paint what the game showed, which multiplied the stored colours of both. */
static double brings_back(double vertex, double paint)
{
    const double stored = encoded(paint);
    return stored > DARK_PAINT ? decoded(stored * vertex) / paint : vertex;
}

/** Works out the old light of each texel of a wall. */
static const float (*look(void *context, size_t number))[3]
{
    Work *work = context;
    const InstLightWall *wall = &work->walls.walls[number];
    for (int i = 0; i < wall->size[0] * wall->size[1]; ++i) {
        double weights[3];
        const uint32_t face = inst_light_walls_face(&work->walls, work->scene.faces, number, i % wall->size[0], i / wall->size[0], weights);
        const InstLightOld *old = &work->scene.old[face];
        for (int k = 0; k < 3; ++k) {
            const double vertex = weights[0] * (double)old->corner[0][k] + weights[1] * (double)old->corner[1][k] +
                                  weights[2] * (double)old->corner[2][k];
            work->old[i][k] = (float)sqrt(fmax(0.0, brings_back(vertex, (double)old->paint[k])));
        }
    }
    return (const float (*)[3])work->old;
}

/** Unpacks both images. */
static bool unpack(Work *work)
{
    const size_t texels = INST_LIGHT_WIDTH * work->walls.height;
    size_t most = 1;
    InstLightTile *walls = calloc(work->walls.count, sizeof *walls);
    for (size_t i = 0; walls && i < work->walls.count; ++i) {
        const InstLightWall *wall = &work->walls.walls[i];
        const size_t size = (size_t)wall->size[0] * (size_t)wall->size[1];
        walls[i] = (InstLightTile){wall->size[0], wall->size[1], wall->corner[0], wall->corner[1]};
        most = size > most ? size : most;
    }
    work->light = calloc(texels, 3);
    work->open = calloc(texels, INST_LIGHT_CHANNELS);
    work->old = calloc(most, sizeof *work->old);
    const bool good = walls && work->light && work->open && work->old &&
                      inst_light_tiles_unpack(&work->tiles, walls, work->walls.count, look, work, INST_LIGHT_WIDTH, work->light, work->open);
    free(walls);
    return good || refuse(work, "its numbers do not end where its walls do");
}

/* ---- The files ---- */

static void put_word(uint8_t *at, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) at[i] = (uint8_t)(value >> (8u * i));
}

static void put_real(uint8_t *at, float value)
{
    uint32_t bits;
    static_assert(sizeof bits == sizeof value, "a float is one word");
    memcpy(&bits, &value, sizeof bits);
    put_word(at, bits);
}

/** Adds a file of the level to the pack. */
static bool add(const Work *work, const void *bytes, size_t size, const char *name)
{
    char path[PATH_BYTES];
    const int length = snprintf(path, sizeof path, "levels/ragewars-light/%04u/%s", work->level, name);
    return length > 0 && (size_t)length < sizeof path && inst_zip_writer_add(work->zip, path, bytes, size) == 0;
}

/** Writes the pieces and where their corners lie in the images. */
static bool add_corners(const Work *work)
{
    const size_t pieces = work->scene.piece_count, corners = 3 * work->scene.face_count;
    const size_t size = CORNERS_HEAD + pieces * PIECE_BYTES + corners * 8;
    uint8_t *file = malloc(size);
    if (!file) return false;
    memcpy(file, "MTBL", 4);
    put_word(file + 4, 1);
    put_word(file + 8, (uint32_t)pieces);
    put_word(file + 12, (uint32_t)corners);
    uint8_t *row = file + CORNERS_HEAD, *at = row + pieces * PIECE_BYTES;
    size_t held = 0;
    for (size_t i = 0; i < pieces; ++i) {
        const InstLightPiece *piece = &work->scene.pieces[i];
        const uint32_t words[] = {piece->sector, piece->prop, piece->object, piece->variant, (uint32_t)held, piece->corners};
        for (size_t k = 0; k < sizeof words / sizeof *words; ++k, row += 4) put_word(row, words[k]);
        for (size_t c = held; c < held + piece->corners; ++c, at += 8) {
            const size_t corner = piece->turned && c % 3 ? 3 - c % 3 : c % 3;
            const InstLightWall *wall = &work->walls.walls[work->walls.of[c / 3]];
            const double *where = work->walls.where[c / 3][corner];
            put_real(at, (float)((wall->corner[0] + where[0] + 0.5) / INST_LIGHT_WIDTH));
            put_real(at + 4, (float)((wall->corner[1] + where[1] + 0.5) / (double)work->walls.height));
        }
        held += piece->corners;
    }
    const bool good = add(work, file, size, "baked_light.bin");
    free(file);
    return good;
}

/** Writes a grid of one probe, which stands for the whole level. */
static bool add_probe(const Work *work)
{
    uint8_t file[PROBE_HEAD + PROBE_BYTES] = {'M', 'T', 'L', 'P'};
    put_word(file + 4, 1);
    for (size_t k = 0; k < 3; ++k) {
        put_real(file + 20 + 4 * k, 1.0f);
        put_word(file + 32 + 4 * k, 1);
    }
    file[PROBE_HEAD] = 1; /* it is open */
    for (size_t part = 0; part < 2; ++part) {
        const float *values = work->tiles.probe + part * INST_LIGHT_PROBE / 2;
        double most = DIMMEST;
        for (size_t i = 0; i < INST_LIGHT_PROBE / 2; ++i) most = fmax(most, (double)values[i]);
        put_real(file + 44 + 4 * part, (float)most);
        for (size_t i = 0; i < INST_LIGHT_PROBE / 2; ++i)
            file[PROBE_HEAD + 1 + part * INST_LIGHT_PROBE / 2 + i] = (uint8_t)(255 * sqrt((double)values[i] / most) + 0.5);
    }
    return add(work, file, sizeof file, "light_probes.bin");
}

/** Writes an image of the level. rows null makes a black one. */
static bool add_image(const Work *work, uint8_t *rows, uint8_t type, const char *format)
{
    InstPng png = {.width = INST_LIGHT_WIDTH, .height = (uint32_t)work->walls.height, .depth = rows ? 8 : 4, .type = type, .rows = rows};
    png.stride = inst_png_stride(png.width, png.depth, png.type);
    uint8_t *black = rows ? nullptr : calloc(png.height, png.stride), *file = nullptr;
    size_t size = 0;
    if (!rows) png.rows = black;
    char path[PATH_BYTES];
    const int length = snprintf(path, sizeof path, "textures/ragewars-light/%04u_%s.png", work->level, format);
    const bool good = png.rows && length > 0 && (size_t)length < sizeof path && !inst_png_write(&png, &file, &size) &&
                      inst_zip_writer_add(work->zip, path, file, size) == 0;
    free(file);
    free(black);
    return good;
}

/** Makes the member of the document that names an image of the level. */
static Com_Json *image_of(const Work *work, const char *name, double scale)
{
    char path[PATH_BYTES];
    Com_Json *out = Com_JsonObject();
    const int length = snprintf(path, sizeof path, "textures/ragewars-light/%04u_%s.png", work->level, name);
    if (length <= 0 || (size_t)length >= sizeof path || !Com_JsonSet(out, "image", Com_JsonString(path)) ||
        (scale > 0.0 && !Com_JsonSet(out, "scale", Com_JsonFloat(scale)))) {
        Com_JsonFree(out);
        return nullptr;
    }
    return out;
}

/** Writes the document that names the other files. */
static bool add_document(const Work *work, const char *profile)
{
    static const char *const letters[] = {"r", "g", "b", "a"};
    const InstLightTiles *tiles = &work->tiles;
    char name[PATH_BYTES], corners[PATH_BYTES], probes[PATH_BYTES], source[PATH_BYTES];
    bool good = snprintf(name, sizeof name, "ragewars:%04u", work->level) > 0 &&
                snprintf(corners, sizeof corners, "levels/ragewars-light/%04u/baked_light.bin", work->level) > 0 &&
                snprintf(probes, sizeof probes, "levels/ragewars-light/%04u/light_probes.bin", work->level) > 0 &&
                snprintf(source, sizeof source, "levels/%04u/scene_index.bin", work->level) > 0;
    Com_Json *doc = Com_JsonObject(), *sources = Com_JsonObject(), *parts = Com_JsonObject(), *channels = Com_JsonObject();
    Com_Json *visibility = image_of(work, "visibility", 0.0);
    good = good && Com_JsonSet(sources, source, Com_JsonString(tiles->source));
    good = Com_JsonSet(parts, "lamps", image_of(work, "lamps", (double)tiles->scale)) && good;
    good = Com_JsonSet(parts, "sky", image_of(work, "none", DIMMEST)) && good;
    good = Com_JsonSet(parts, "bounce", image_of(work, "none", DIMMEST)) && good;
    for (size_t i = 0; i < tiles->named_count; ++i)
        good = Com_JsonSet(channels, tiles->named[i].name, Com_JsonString(letters[tiles->named[i].channel])) && good;
    good = Com_JsonSet(visibility, "channels", channels) && good;
    good = Com_JsonSet(doc, "schema", Com_JsonString("motech.baked-light/1")) && good;
    good = Com_JsonSet(doc, "level", Com_JsonString(name)) && good;
    good = Com_JsonSet(doc, "source", sources) && good;
    good = Com_JsonSet(doc, "profile", Com_JsonString(profile)) && good;
    good = Com_JsonSet(doc, "width", Com_JsonInteger(INST_LIGHT_WIDTH)) && good;
    good = Com_JsonSet(doc, "height", Com_JsonInteger((long long)work->walls.height)) && good;
    good = Com_JsonSet(doc, "texels_per_metre", Com_JsonFloat((double)tiles->density)) && good;
    good = Com_JsonSet(doc, "corners", Com_JsonString(corners)) && good;
    good = Com_JsonSet(doc, "probes", Com_JsonString(probes)) && good;
    good = Com_JsonSet(doc, "parts", parts) && good;
    good = Com_JsonSet(doc, "visibility", visibility) && good;
    good = Com_JsonSet(doc, "exposure", Com_JsonFloat((double)tiles->exposure)) && good;
    good = Com_JsonSet(doc, "ceiling", Com_JsonFloat((double)tiles->ceiling)) && good;
    size_t size = 0;
    char *text = good ? Com_JsonDump(doc, -1, &size) : nullptr;
    good = text && add(work, text, size, "baked_light.json");
    free(text);
    Com_JsonFree(doc);
    return good;
}

/** Tells whether the light was baked from the build of the level that the pack holds. */
static bool same_build(const Work *work, const Pack_Pk3 *pack)
{
    char path[PATH_BYTES], digest[65];
    void *bytes = nullptr;
    size_t size = 0;
    if (snprintf(path, sizeof path, "levels/%04u/scene_index.bin", work->level) <= 0 ||
        Pack_Pk3Read(pack, path, FILE_LIMIT, &bytes, &size) != MOTECH_OK)
        return false;
    Com_SHA256(bytes, size, digest);
    free(bytes);
    return strcmp(digest, work->tiles.source) == 0;
}

/** Makes the files of a level from its tracked ones. */
static bool build_level(Work *work, const Pack_Pk3 *pack, InstLightShelf *shelf, const uint8_t *file, size_t size, const uint8_t *profile,
                        size_t profile_size)
{
    char why[256], digest[65];
    if (!inst_light_tiles_open(file, size, &work->tiles)) return refuse(work, "the file is no motech.light-tiles/1");
    if (!same_build(work, pack)) return refuse(work, "it was baked from another build of the level");
    if (!inst_light_scene_read(shelf, work->level, &work->scene, why, sizeof why)) return refuse(work, why);
    if (!inst_light_walls_make(work->scene.faces, work->scene.face_count, (double)work->tiles.density, &work->walls) ||
        inst_light_walls_check(&work->walls) != work->tiles.walls)
        return refuse(work, "the level has other walls than the light");
    if (!unpack(work)) return false;
    Com_SHA256(profile, profile_size, digest);
    return (add(work, profile, profile_size, "light_profile.json") && add_corners(work) &&
            add_probe(work) && add_image(work, work->light, INST_PNG_RGB, "lamps") && add_image(work, work->open, INST_PNG_RGBA, "visibility") &&
            add_image(work, nullptr, INST_PNG_GRAY, "none") && add_document(work, digest)) ||
           refuse(work, "its files cannot be written");
}

/**
 * Makes one level when it has a tracked file.
 * @return 1 when it was written, 0 without a file, -1 on failure.
 */
static int take_level(Work *work, const Pack_Pk3 *pack, InstLightShelf *shelf, const char *folder)
{
    char path[PATH_BYTES];
    size_t size = 0, profile_size = 0;
    int length = snprintf(path, sizeof path, "%s/%04u.tiles", folder, work->level);
    uint8_t *file = length > 0 && (size_t)length < sizeof path ? read_file(path, &size) : nullptr;
    if (!file) return 0;
    length = snprintf(path, sizeof path, "%s/%04u.json", folder, work->level);
    uint8_t *profile = length > 0 && (size_t)length < sizeof path ? read_file(path, &profile_size) : nullptr;
    const bool good = profile ? build_level(work, pack, shelf, file, size, profile, profile_size) : refuse(work, "it has no profile");
    inst_light_scene_free(&work->scene);
    inst_light_walls_free(&work->walls);
    free(work->old);
    free(work->light);
    free(work->open);
    free(profile);
    free(file);
    work->old = nullptr;
    work->light = work->open = nullptr;
    return good ? 1 : -1;
}

int inst_light_build(const char *pack_path, const char *folder, const char *out_path, char *err, size_t capacity)
{
    char why[256] = "";
    Pack_Pk3 *pack = Pack_Pk3Open(pack_path, why, sizeof why);
    InstLightShelf *shelf = pack ? inst_light_shelf_open(pack) : nullptr;
    Work work = {.zip = shelf ? inst_zip_writer_create(out_path, why, sizeof why) : nullptr, .err = err, .capacity = capacity};
    int written = work.zip ? 0 : -1;
    if (capacity && snprintf(err, capacity, "%s", why[0] ? why : "the pack of the game cannot be read") < 0) err[0] = '\0';
    for (unsigned level = 0; written >= 0 && level < LEVELS; ++level) {
        work.level = level;
        const int made = take_level(&work, pack, shelf, folder);
        written = made < 0 ? -1 : written + made;
    }
    if (written == 0) {
        if (capacity && snprintf(err, capacity, "%s holds no light file", folder) < 0) err[0] = '\0';
        written = -1;
    }
    if (written > 0 && inst_zip_writer_finish(work.zip, err, capacity) != 0) {
        written = -1;
        (void)remove(out_path); /* it may not stand there */
    } else if (written < 0 && work.zip) {
        inst_zip_writer_abort(work.zip);
    }
    inst_light_shelf_close(shelf);
    if (pack) Pack_Pk3Close(pack);
    return written;
}
