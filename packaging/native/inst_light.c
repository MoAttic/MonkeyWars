/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The light pack of inst_light.h. Several threads make the levels, and the one that asked writes them in their order, so the pack has the
 * same bytes on every machine. */
#define _XOPEN_SOURCE 700
#include "packaging/native/inst_light.h"

#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/pack_archive.h"
#include "packaging/native/inst_light_image.h"
#include "packaging/native/inst_light_scene.h"
#include "packaging/native/inst_light_tiles.h"
#include "packaging/native/inst_light_walls.h"
#include "packaging/native/inst_step.h"
#include "packaging/native/inst_zip.h"
#include "qcommon/com_json.h"
#include "qcommon/com_sha256.h"

enum {
    THREADS = 4,
    ENTRIES = 7, /* the files of a level */
    PATH_BYTES = 128,
    WHY_BYTES = 256,
    FILE_LIMIT = 64 << 20,
    PIECE_BYTES = 24,
    CORNERS_HEAD = 16,
    AIR_START = 8 /* bytes of light-probes.bin before the origin */
};
static const double DIMMEST = 1e-6; /* the scale of a black image */
static const char STAMP[] = "levels/ragewars-light/made.json";

/** One file of the pack. */
typedef struct {
    char path[PATH_BYTES];
    uint8_t *bytes;
    size_t size;
} Entry;

/** One level at work, and then its files. */
typedef struct {
    unsigned level;
    size_t build; /* of the light files */
    InstLightTiles tiles;
    InstLightScene scene;
    InstLightWalls walls;
    Entry entries[ENTRIES];
    size_t entry_count;
    char why[WHY_BYTES]; /* why it is refused */
} Level;

/** The width and height of a wall in texels. */
typedef int WallSize[2];

/** The whole work. */
typedef struct {
    const char *pack_path;
    Level *levels;
    atomic_size_t next, done;
    atomic_bool failed;
} Work;

/** Notes why a level is refused. Gives false. */
static bool refuse(Level *level, const char *reason)
{
    if (snprintf(level->why, sizeof level->why, "the light of level %04u: %s", level->level, reason) < 0) level->why[0] = '\0';
    return false;
}

/** Keeps a file for the pack. It takes bytes, which may be nullptr when memory is gone. */
static bool keep(Level *level, uint8_t *bytes, size_t size, const char *folder, const char *name)
{
    Entry *entry = &level->entries[level->entry_count];
    const bool image = strcmp(folder, "textures") == 0;
    const int length = snprintf(entry->path, sizeof entry->path, "%s/ragewars-light/%04u%c%s", folder, level->level, image ? '_' : '/', name);
    const bool fits = length > 0 && (size_t)length < sizeof entry->path;
    if (!bytes || !fits) {
        free(bytes);
        return false;
    }
    entry->bytes = bytes;
    entry->size = size;
    ++level->entry_count;
    return true;
}

static uint8_t *copy_of(const void *bytes, size_t size)
{
    uint8_t *out = malloc(size + 1);
    if (out) memcpy(out, bytes, size);
    return out;
}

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

/** Makes the pieces and where their corners lie in the images. */
static bool make_corners(Level *level)
{
    const InstLightScene *scene = &level->scene;
    const InstLightWalls *walls = &level->walls;
    const size_t corners = 3 * scene->face_count, size = CORNERS_HEAD + scene->piece_count * PIECE_BYTES + corners * 8;
    uint8_t *file = malloc(size);
    if (!file) return false;
    memcpy(file, "MTBL", 4);
    put_word(file + 4, 1);
    put_word(file + 8, (uint32_t)scene->piece_count);
    put_word(file + 12, (uint32_t)corners);
    uint8_t *row = file + CORNERS_HEAD, *at = row + scene->piece_count * PIECE_BYTES;
    size_t held = 0;
    for (size_t i = 0; i < scene->piece_count; ++i) {
        const InstLightPiece *piece = &scene->pieces[i];
        const uint32_t words[] = {piece->sector, piece->prop, piece->object, piece->variant, (uint32_t)held, piece->corners};
        for (size_t k = 0; k < sizeof words / sizeof *words; ++k, row += 4) put_word(row, words[k]);
        for (size_t c = held; c < held + piece->corners; ++c, at += 8) {
            const bool swapped = piece->turned && c % 3;
            const size_t corner = swapped ? 3 - c % 3 : c % 3;
            const InstLightWall *wall = &walls->walls[walls->of[c / 3]];
            const double *where = walls->where[c / 3][corner];
            put_real(at, (float)((wall->corner[0] + where[0] + 0.5) / (double)INST_LIGHT_WIDTH));
            put_real(at + 4, (float)((wall->corner[1] + where[1] + 0.5) / (double)walls->height));
        }
        held += piece->corners;
    }
    return keep(level, file, size, "levels", "baked-light.bin");
}

/** Makes both images of the texels, and the black one. */
static bool make_images(Level *level)
{
    const InstLightWalls *walls = &level->walls;
    const size_t count = INST_LIGHT_WIDTH * walls->height;
    WallSize *sizes = calloc(walls->count, sizeof *sizes);
    uint8_t *light = calloc(count, 3), *open = calloc(count, INST_LIGHT_CHANNELS), *black = calloc(count, 1), *texels = nullptr;
    const bool drawn = light && open && black, room = sizes && drawn;
    for (size_t i = 0; room && i < walls->count; ++i) memcpy(sizes[i], walls->walls[walls->order[i]].size, sizeof sizes[i]);
    if (room) texels = inst_light_tiles_unpack(&level->tiles, (const int (*)[2])sizes, walls->count, level->build);
    const uint8_t *at = texels;
    for (size_t i = 0; texels && i < walls->count; ++i) {
        const InstLightWall *wall = &walls->walls[walls->order[i]];
        for (int t = 0; t < wall->size[0] * wall->size[1]; ++t, at += INST_LIGHT_TEXEL) {
            const size_t to = (size_t)(wall->corner[1] + t / wall->size[0]) * INST_LIGHT_WIDTH + (size_t)(wall->corner[0] + t % wall->size[0]);
            memcpy(light + 3 * to, at, 3);
            memcpy(open + INST_LIGHT_CHANNELS * to, at + 3, INST_LIGHT_CHANNELS);
        }
    }
    bool good = texels || refuse(level, "it does not come out as it was baked");
    const struct {
        const uint8_t *pixels;
        size_t channels;
        const char *name;
    } images[] = {{light, 3, "lamps.png"}, {black, 1, "none.png"}, {open, INST_LIGHT_CHANNELS, "visibility.png"}};
    for (size_t i = 0; good && i < sizeof images / sizeof *images; ++i) {
        size_t size = 0;
        uint8_t *file = inst_light_image_write(INST_LIGHT_WIDTH, (uint32_t)walls->height, images[i].channels, images[i].pixels, &size);
        good = keep(level, file, size, "textures", images[i].name);
    }
    free(sizes);
    free(light);
    free(open);
    free(black);
    free(texels);
    return good;
}

/** Makes the grid of light in the air. */
static bool make_air(Level *level)
{
    const InstLightFiles *files = &inst_light_files[level->level];
    InstLightAir air;
    if (!inst_light_air_open(files->air, files->air_size, &air) || air.build_count != level->tiles.build_count)
        return refuse(level, "the file is no monkeywars.light-air/1");
    uint8_t *probes = inst_light_air_unpack(&air, level->build);
    if (!probes) return refuse(level, "the light in the air does not come out as it was baked");
    const size_t size = air.probe_count * INST_LIGHT_PROBE, head = AIR_START + INST_LIGHT_AIR_HEAD;
    uint8_t *file = malloc(head + size);
    if (file) {
        memcpy(file, "MTLP", 4);
        put_word(file + 4, 1);
        memcpy(file + AIR_START, air.builds[level->build].head, INST_LIGHT_AIR_HEAD);
        memcpy(file + head, probes, size);
    }
    free(probes);
    return keep(level, file, head + size, "levels", "light-probes.bin");
}

/** Makes the member of the document that names an image of the level. scale 0 leaves its scale out. */
static Com_Json *image_of(const Level *level, const char *name, double scale)
{
    char path[PATH_BYTES];
    Com_Json *out = Com_JsonObject();
    const int length = snprintf(path, sizeof path, "textures/ragewars-light/%04u_%s.png", level->level, name);
    bool good = length > 0 && (size_t)length < sizeof path;
    good = good && Com_JsonSet(out, "image", Com_JsonString(path));
    if (good && scale > 0.0) good = Com_JsonSet(out, "scale", Com_JsonFloat(scale));
    if (good) return out;
    Com_JsonFree(out);
    return nullptr;
}

/** Makes a text from a format that takes the number of the level. */
[[gnu::format(printf, 1, 2)]] static Com_Json *name_of(const char *format, ...)
{
    char text[PATH_BYTES];
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(text, sizeof text, format, args);
    va_end(args);
    return length > 0 && (size_t)length < sizeof text ? Com_JsonString(text) : nullptr;
}

/** Names the channel of each named light. Sets every one, also after a failure. */
static bool set_channels(Com_Json *channels, const InstLightTiles *tiles)
{
    static const char *const letters[] = {"r", "g", "b", "a"};
    bool good = true;
    for (size_t i = 0; i < tiles->named_count; ++i)
        good = Com_JsonSet(channels, tiles->named[i].name, Com_JsonString(letters[tiles->named[i].channel])) && good;
    return good;
}

/** Names the image of each part of the light. Sets every one, also after a failure. */
static bool set_parts(Com_Json *parts, const Level *level)
{
    const InstLightTiles *tiles = &level->tiles;
    bool good = Com_JsonSet(parts, "lamps", image_of(level, "lamps", tiles->builds[level->build].scale));
    good = Com_JsonSet(parts, "sky", image_of(level, "none", DIMMEST)) && good;
    good = Com_JsonSet(parts, "bounce", image_of(level, "none", DIMMEST)) && good;
    return good;
}

/** Sets the sizes of the light and the files of its corners and probes. Sets every one, also after a failure. */
static bool set_sizes(Com_Json *doc, const Level *level)
{
    bool good = Com_JsonSet(doc, "width", Com_JsonInteger(INST_LIGHT_WIDTH));
    good = Com_JsonSet(doc, "height", Com_JsonInteger((long long)level->walls.height)) && good;
    good = Com_JsonSet(doc, "texels_per_metre", Com_JsonFloat(level->tiles.density)) && good;
    good = Com_JsonSet(doc, "corners", name_of("levels/ragewars-light/%04u/baked-light.bin", level->level)) && good;
    good = Com_JsonSet(doc, "probes", name_of("levels/ragewars-light/%04u/light-probes.bin", level->level)) && good;
    return good;
}

/** Makes the document that names the other files. */
static bool make_document(Level *level)
{
    const InstLightTiles *tiles = &level->tiles;
    const InstLightFiles *files = &inst_light_files[level->level];
    char source[PATH_BYTES], profile[65];
    Com_SHA256(files->profile, files->profile_size, profile);
    bool good = snprintf(source, sizeof source, "levels/%04u/scene_index.bin", level->level) > 0;
    Com_Json *doc = Com_JsonObject(), *sources = Com_JsonObject(), *parts = Com_JsonObject(), *channels = Com_JsonObject();
    Com_Json *visibility = image_of(level, "visibility", 0.0);
    good = good && Com_JsonSet(sources, source, Com_JsonString(tiles->builds[level->build].source));
    good = set_parts(parts, level) && good;
    good = set_channels(channels, tiles) && good;
    good = Com_JsonSet(visibility, "channels", channels) && good;
    good = Com_JsonSet(doc, "schema", Com_JsonString("motech.baked-light/1")) && good;
    good = Com_JsonSet(doc, "level", name_of("ragewars:%04u", level->level)) && good;
    good = Com_JsonSet(doc, "source", sources) && good;
    good = Com_JsonSet(doc, "profile", Com_JsonString(profile)) && good;
    good = set_sizes(doc, level) && good;
    good = Com_JsonSet(doc, "parts", parts) && good;
    good = Com_JsonSet(doc, "visibility", visibility) && good;
    good = Com_JsonSet(doc, "exposure", Com_JsonFloat(tiles->builds[level->build].exposure)) && good;
    good = Com_JsonSet(doc, "ceiling", Com_JsonFloat(tiles->ceiling)) && good;
    size_t size = 0;
    char *text = good ? Com_JsonDump(doc, -1, &size) : nullptr;
    Com_JsonFree(doc);
    return keep(level, (uint8_t *)text, size, "levels", "baked-light.json");
}

/** Finds the light that was baked from the build of the level that the pack holds. */
static bool find_build(Level *level, const MoTechArchive *pack)
{
    char path[PATH_BYTES], digest[65];
    void *bytes = nullptr;
    size_t size = 0;
    if (snprintf(path, sizeof path, "levels/%04u/scene_index.bin", level->level) <= 0 ||
        motech_archive_read_unchecked(pack, path, FILE_LIMIT, &bytes, &size) != MOTECH_OK)
        return refuse(level, "the pack of the game has no such level");
    Com_SHA256(bytes, size, digest);
    free(bytes);
    while (level->build < level->tiles.build_count && strcmp(digest, level->tiles.builds[level->build].source) != 0) ++level->build;
    return level->build < level->tiles.build_count || refuse(level, "it was baked from other builds of the level");
}

/** Makes the files of a level. */
static bool make_level(Level *level, const MoTechArchive *pack, InstLightShelf *shelf)
{
    const InstLightFiles *files = &inst_light_files[level->level];
    char why[WHY_BYTES - 32] = "";
    if (!inst_light_tiles_open(files->tiles, files->tiles_size, &level->tiles)) return refuse(level, "the file is no monkeywars.light-tiles/1");
    if (!find_build(level, pack)) return false;
    if (!inst_light_scene_read(shelf, level->level, &level->scene, why, sizeof why)) return refuse(level, why);
    const bool laid = inst_light_walls_make(level->scene.faces, level->scene.face_count, level->tiles.density, &level->walls);
    if (!laid || level->walls.height != level->tiles.rows || inst_light_walls_check(&level->walls) != level->tiles.walls)
        return refuse(level, "the level has other walls than the light");
    bool good = keep(level, copy_of(files->profile, files->profile_size), files->profile_size, "levels", "light-profile.json");
    good = good && make_corners(level) && make_document(level);
    good = good && make_air(level) && make_images(level);
    if (!good && !level->why[0]) refuse(level, "no memory for its files");
    return good;
}

/** Makes one level after another until none is left. */
static void take_levels(Work *work, InstLightProgressFn progress, void *progress_ctx)
{
    MoTechArchive *pack = nullptr;
    const int opened = motech_archive_open_file(work->pack_path, true, &pack);
    InstLightShelf *shelf = pack ? inst_light_shelf_open(pack) : nullptr;
    const char *unread = opened != MOTECH_OK ? motech_status_name(opened) : "the pack of the game cannot be read";
    for (size_t i = atomic_fetch_add(&work->next, 1); i < inst_light_file_count && !atomic_load(&work->failed); i = atomic_fetch_add(&work->next, 1)) {
        Level *level = &work->levels[i];
        level->level = (unsigned)i;
        const bool good = shelf ? make_level(level, pack, shelf) : refuse(level, unread);
        inst_light_scene_free(&level->scene);
        inst_light_walls_free(&level->walls);
        if (!good) atomic_store(&work->failed, true);
        const size_t done = atomic_fetch_add(&work->done, 1) + 1;
        if (progress) {
            char text[INST_STEP_TEXT_CAP];
            inst_step_counted(text, INST_STEP_INDEXING, nullptr, done, inst_light_file_count);
            progress((float)done / (float)inst_light_file_count, text, progress_ctx);
        }
    }
    inst_light_shelf_close(shelf);
    if (pack) motech_archive_close(pack);
}

static void *run(void *work)
{
    take_levels(work, nullptr, nullptr);
    return nullptr;
}

/** Makes every level on several threads. One that cannot start leaves its share to the others. */
static void make_levels(Work *work, InstLightProgressFn progress, void *progress_ctx)
{
    pthread_t threads[THREADS - 1];
    size_t started = 0;
    while (started < THREADS - 1 && pthread_create(&threads[started], nullptr, run, work) == 0) ++started;
    take_levels(work, progress, progress_ctx);
    for (size_t i = 0; i < started; ++i) (void)pthread_join(threads[i], nullptr); /* the thread is ours and is joined once */
}

/** Makes the file that tells what the light pack was made of. */
static char *stamp_of(const char *edition, size_t *size)
{
    Com_Json *doc = Com_JsonObject();
    const bool good = Com_JsonSet(doc, "edition", Com_JsonString(edition)) && Com_JsonSet(doc, "files", Com_JsonString(inst_light_files_digest));
    char *out = good ? Com_JsonDump(doc, -1, size) : nullptr;
    Com_JsonFree(doc);
    return out;
}

/** Writes the files of all levels in their order. */
static bool write_pack(const Work *work, const char *edition, const char *out_path, char *err, size_t capacity)
{
    InstZipWriter *zip = inst_zip_writer_create(out_path, err, capacity);
    if (!zip) return false;
    size_t size = 0;
    char *stamp = stamp_of(edition, &size);
    bool good = stamp && inst_zip_writer_add(zip, STAMP, stamp, size) == 0;
    free(stamp);
    for (size_t i = 0; i < inst_light_file_count; ++i)
        for (size_t k = 0; good && k < work->levels[i].entry_count; ++k) {
            const Entry *entry = &work->levels[i].entries[k];
            good = inst_zip_writer_add(zip, entry->path, entry->bytes, entry->size) == 0;
        }
    if (good) {
        good = inst_zip_writer_finish(zip, err, capacity) == 0;
    } else {
        inst_zip_writer_abort(zip);
        if (capacity && snprintf(err, capacity, "%s cannot be written", out_path) < 0) err[0] = '\0';
    }
    if (!good && remove(out_path) != 0 && errno != ENOENT) (void)fprintf(stderr, "light: %s stays behind\n", out_path);
    return good;
}

int inst_light_build(const char *pack_path, const char *edition, const char *out_path, InstLightProgressFn progress, void *progress_ctx,
                     char *err, size_t capacity)
{
    Level *levels = calloc(inst_light_file_count + 1, sizeof(Level));
    bool good = levels != nullptr;
    Work work = {.pack_path = pack_path, .levels = levels};
    if (capacity) err[0] = '\0';
    if (good) {
        make_levels(&work, progress, progress_ctx);
        for (size_t i = 0; good && i < inst_light_file_count; ++i) {
            good = !work.levels[i].why[0];
            if (!good && capacity && snprintf(err, capacity, "%s", work.levels[i].why) < 0) err[0] = '\0';
        }
        good = good && write_pack(&work, edition, out_path, err, capacity);
        for (size_t i = 0; i < inst_light_file_count * ENTRIES; ++i) free(work.levels[i / ENTRIES].entries[i % ENTRIES].bytes);
    } else if (capacity && snprintf(err, capacity, "no memory for the light") < 0) {
        err[0] = '\0';
    }
    free(work.levels);
    return good ? 0 : -1;
}

bool inst_light_current(const char *path, const char *edition)
{
    MoTechArchive *pack = nullptr;
    const int opened = motech_archive_open_file(path, true, &pack);
    void *have = nullptr;
    size_t size = 0, wanted_size = 0;
    const bool read = opened == MOTECH_OK && motech_archive_read_unchecked(pack, STAMP, WHY_BYTES, &have, &size) == MOTECH_OK;
    char *wanted = read ? stamp_of(edition, &wanted_size) : nullptr;
    const bool same = wanted && size == wanted_size && memcmp(have, wanted, size) == 0;
    free(wanted);
    free(have);
    if (pack) motech_archive_close(pack);
    return same;
}
