/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scene of inst_light_scene.h. The places of the corners decide the walls of a light file, so they are worked out in
 * doubles, in one order, and rounded to floats at the end. */
#include "packaging/native/inst_light_scene.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/com_json.h"

#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#endif

enum {
    PACKED_BYTES = 28, FREE_BYTES = 52,
    SECTOR_PARTS = 5,
    PIECE_HIDDEN = 0x40,       /* a piece that the game never draws */
    ACTOR_VARIANT = 14,        /* the byte of an actor record that names the model */
    FILE_LIMIT = 64 << 20,
    PATH_BYTES = 160
};
static const double METRES = 0.02;           /* of a unit of the game */
static const double HEIGHT = 5.119999886;    /* world units of one step of a packed height */
static const double GRID = 5.12, NEAR = 0.3; /* the level grid, and how far from it a corner still moves onto it */

typedef struct {
    const uint8_t *data;
    size_t size;
} Bytes;

/** The parts of a pack directory. */
typedef struct {
    Bytes *items;
    size_t count;
} Parts;

/** Three rows of four: object units, z up, to world units. */
typedef struct {
    double v[3][4];
} Matrix;

typedef struct {
    unsigned object, actor;
    Matrix matrix;
    bool hidden;
} Piece;

/** One material of a model. */
typedef struct {
    double *places; /* three for each vertex */
    size_t vertex_count;
    uint32_t *corners;
    size_t corner_count;
} Part;

typedef struct {
    char path[PATH_BYTES];
    Part *parts;
    size_t part_count;
} Model;

struct InstLightShelf {
    const MoTechArchive *pack;
    Model **models;
    size_t model_count, model_room;
    uint8_t *actors;
    size_t actors_size;
};

/** One reading. */
typedef struct {
    InstLightShelf *shelf;
    char *why;
    size_t capacity;
} Read;

/** Notes why a scene is refused. Gives false. */
[[gnu::format(printf, 2, 3)]] static bool refuse(const Read *read, const char *format, ...)
{
    va_list list;
    va_start(list, format);
    if (read->capacity && vsnprintf(read->why, read->capacity, format, list) < 0) read->why[0] = '\0';
    va_end(list);
    return false;
}

/** Makes room for one more item. */
static bool grow(void **items, size_t count, size_t *room, size_t size)
{
    if (count < *room) return true;
    const size_t next = *room ? 2 * *room : 64;
    void *bigger = realloc(*items, next * size);
    if (!bigger) return false;
    *items = bigger;
    *room = next;
    return true;
}

/* ---- Numbers ---- */

static uint32_t le32(const uint8_t *at)
{
    return (uint32_t)at[0] | (uint32_t)at[1] << 8u | (uint32_t)at[2] << 16u | (uint32_t)at[3] << 24u;
}

static unsigned le16(const uint8_t *at) { return at[0] | (unsigned)at[1] << 8u; }
static int s8(const uint8_t *at) { return (int8_t)at[0]; }

static double float_of(uint32_t bits)
{
    float out;
    static_assert(sizeof out == sizeof bits, "a float is one word");
    memcpy(&out, &bits, sizeof out);
    return (double)out;
}

static double le_float(const uint8_t *at) { return float_of(le32(at)); }
static double dot(const double a[3], const double b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

/* ---- The sectors ---- */

/** Reads a pack directory: a count, that many offsets, and the end. items is freed by the caller. */
static bool read_parts(Bytes data, Parts *out)
{
    *out = (Parts){0};
    const size_t count = data.size >= 8 ? le32(data.data) : SIZE_MAX;
    const bool whole = count <= data.size / 4 && 8 + 4 * count <= data.size, empty = data.size >= 4 && le32(data.data) == 0;
    if (!whole) return empty;
    out->items = calloc(count + 1, sizeof *out->items);
    if (!out->items) return false;
    size_t start = le32(data.data + 4);
    for (size_t i = 0; i < count; ++i) {
        const size_t end = le32(data.data + 8 + 4 * i);
        if (start < 8 + 4 * count || end < start || end > data.size) {
            free(out->items);
            *out = (Parts){0};
            return false;
        }
        out->items[i] = (Bytes){data.data + start, end - start};
        start = end;
    }
    out->count = count;
    return true;
}

/** Reads the records of a part, whose bytes stand one plane after the other. The result is freed by the caller. */
static bool read_records(Bytes part, size_t size, uint8_t **out, size_t *count)
{
    *out = nullptr;
    *count = part.size >= 8 ? le32(part.data + 4) : 0;
    if (part.size < 8) return false;
    if (!*count) return true;
    if (le32(part.data) != size || *count > (part.size - 8) / size) return false;
    *out = malloc(*count * size);
    for (size_t i = 0; *out && i < *count * size; ++i) (*out)[i] = part.data[8 + i % size * *count + i / size];
    return *out != nullptr;
}

/** Scales the columns of a turn and swaps the second and the third, as the game does. */
static void place_matrix(const double turn[3][3], const double scale[3], const double place[3], Matrix *out)
{
    for (int r = 0; r < 3; ++r) {
        out->v[r][0] = turn[r][0] * scale[0];
        out->v[r][1] = turn[r][2] * scale[2];
        out->v[r][2] = turn[r][1] * scale[1];
        out->v[r][3] = place[r];
    }
}

static void packed_piece(const uint8_t *record, double spacing, Piece *out)
{
    static const double quarters[4][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}}; /* sine and cosine of the quarter turns */
    const unsigned bits = record[24];
    const double scale = le_float(record + 4), s = quarters[bits & 3u][0], c = quarters[bits & 3u][1];
    const int across = bits & 0x10u ? -1 : 1;
    const int along = bits & 0x20u ? -1 : 1;
    const double place[3] = {record[25] * spacing * across, (int16_t)le16(record + 16) * HEIGHT, record[26] * spacing * along};
    *out = (Piece){.object = le16(record + 8), .actor = le16(record + 14), .hidden = le16(record + 12) & PIECE_HIDDEN};
    place_matrix((const double[3][3]){{c, 0, s}, {0, 1, 0}, {-s, 0, c}}, (const double[3]){scale, scale, scale}, place, &out->matrix);
}

static bool free_piece(const uint8_t *record, Piece *out)
{
    double place[3], scale[3];
    *out = (Piece){.object = le16(record + 40), .actor = le16(record + 44), .hidden = record[46] & PIECE_HIDDEN};
    for (size_t k = 0; k < 3; ++k) {
        place[k] = le_float(record + 4 + 4 * k);
        scale[k] = le_float(record + 16 + 4 * k);
    }
    const double x = s8(record + 47), y = s8(record + 48), z = s8(record + 49), w = s8(record + 50);
    const double length = x * x + y * y + z * z + w * w, n = length > 0.0 ? 2 / length : 0.0;
    const double turn[3][3] = {{1 - n * (y * y + z * z), n * (x * y - z * w), n * (x * z + y * w)},
                               {n * (x * y + z * w), 1 - n * (x * x + z * z), n * (y * z - x * w)},
                               {n * (x * z - y * w), n * (y * z + x * w), 1 - n * (x * x + y * y)}};
    place_matrix(turn, scale, place, &out->matrix);
    return length > 0.0;
}

/** The pieces of a sector. */
typedef struct {
    Piece *pieces;
    size_t piece_count;
} Sector;

/** Reads a sector. One without parts is empty space. */
static bool read_sector(Bytes data, double spacing, Sector *out)
{
    Parts parts = {0};
    uint8_t *near = nullptr, *loose = nullptr;
    size_t near_count = 0, loose_count = 0;
    *out = (Sector){0};
    bool good = read_parts(data, &parts);
    if (good && parts.count) {
        good = parts.count == SECTOR_PARTS && read_records(parts.items[0], PACKED_BYTES, &near, &near_count);
        good = good && read_records(parts.items[1], FREE_BYTES, &loose, &loose_count);
        out->pieces = calloc(near_count + loose_count + 1, sizeof *out->pieces);
        good = good && out->pieces;
        for (size_t i = 0; good && i < near_count; ++i)
            packed_piece(near + i * PACKED_BYTES, spacing, &out->pieces[out->piece_count++]);
        for (size_t i = 0; good && i < loose_count; ++i)
            good = free_piece(loose + i * FREE_BYTES, &out->pieces[out->piece_count++]);
    }
    free(near);
    free(loose);
    free(parts.items);
    if (!good) {
        free(out->pieces);
        *out = (Sector){0};
    }
    return good;
}

/* ---- The models ---- */

/** Reads the numbers of an accessor as doubles, freed by the caller. */
static double *read_numbers(const Com_Json *doc, Bytes blob, long long number, size_t wide, size_t *count)
{
    static const char *const kinds[] = {"SCALAR", "VEC2", "VEC3", "VEC4"};
    const Com_Json *accessors = Com_JsonMember(doc, "accessors"), *views = Com_JsonMember(doc, "bufferViews");
    const Com_Json *entry = number >= 0 ? Com_JsonAt(accessors, (size_t)number) : nullptr;
    const Com_Json *view = Com_JsonAt(views, (size_t)Com_JsonGetInteger(Com_JsonMember(entry, "bufferView")));
    const char *kind = Com_JsonGetString(Com_JsonMember(entry, "type"), nullptr);
    const long long form = Com_JsonGetInteger(Com_JsonMember(entry, "componentType"));
    const long long items = Com_JsonGetInteger(Com_JsonMember(entry, "count"));
    const long long start = Com_JsonGetInteger(Com_JsonMember(view, "byteOffset")) + Com_JsonGetInteger(Com_JsonMember(entry, "byteOffset"));
    const bool reals = form == 5126, known = reals || form == 5123, typed = kind && strcmp(kind, kinds[wide - 1]) == 0;
    const bool inside = start >= 0 && (size_t)start <= blob.size;
    if (!view || !typed || !known) return nullptr;
    const size_t step = reals ? 4 : 2;
    if (!inside || items <= 0 || (size_t)items > (blob.size - (size_t)start) / (step * wide)) return nullptr;
    const uint8_t *at = blob.data + start;
    *count = (size_t)items;
    double *out = malloc(*count * wide * sizeof *out);
    for (size_t i = 0; out && i < *count * wide; ++i) out[i] = step == 4 ? le_float(at + 4 * i) : le16(at + 2 * i);
    return out;
}

/** Reads one primitive. */
static bool read_part(const Com_Json *doc, Bytes blob, const Com_Json *primitive, Part *out)
{
    const Com_Json *place = Com_JsonMember(Com_JsonMember(primitive, "attributes"), "POSITION");
    out->places = place ? read_numbers(doc, blob, Com_JsonGetInteger(place), 3, &out->vertex_count) : nullptr;
    double *corners = out->places ? read_numbers(doc, blob, Com_JsonGetInteger(Com_JsonMember(primitive, "indices")), 1, &out->corner_count)
                                  : nullptr;
    out->corners = corners ? calloc(out->corner_count, sizeof *out->corners) : nullptr;
    bool good = out->corners && out->corner_count % 3 == 0;
    for (size_t i = 0; good && i < out->corner_count; ++i) {
        good = corners[i] < (double)out->vertex_count;
        out->corners[i] = (uint32_t)corners[i];
    }
    free(corners);
    return good;
}

static void model_free(Model *model)
{
    for (size_t i = 0; model && i < model->part_count; ++i) {
        free(model->parts[i].places);
        free(model->parts[i].corners);
    }
    if (model) free(model->parts);
    free(model);
}

/** Reads a model file that the importer wrote. */
static Model *read_model(const uint8_t *bytes, size_t size)
{
    const size_t text = size > 28 && memcmp(bytes, "glTF", 4) == 0 ? le32(bytes + 12) : SIZE_MAX;
    if (text > size - 28 || 28 + text + le32(bytes + 20 + text) > size) return nullptr;
    const Bytes blob = {bytes + 28 + text, le32(bytes + 20 + text)};
    Com_Json *doc = Com_JsonParse((const char *)bytes + 20, text);
    const Com_Json *meshes = Com_JsonMember(doc, "meshes");
    size_t count = 0;
    for (size_t m = 0; m < Com_JsonSize(meshes); ++m) count += Com_JsonSize(Com_JsonMember(Com_JsonAt(meshes, m), "primitives"));
    Model *out = calloc(1, sizeof *out);
    if (out) out->parts = calloc(count + 1, sizeof *out->parts);
    bool good = out && out->parts;
    for (size_t m = 0; good && m < Com_JsonSize(meshes); ++m) {
        const Com_Json *primitives = Com_JsonMember(Com_JsonAt(meshes, m), "primitives");
        for (size_t p = 0; good && p < Com_JsonSize(primitives); ++p)
            good = read_part(doc, blob, Com_JsonAt(primitives, p), &out->parts[out->part_count++]);
    }
    Com_JsonFree(doc);
    if (!good) {
        model_free(out);
        out = nullptr;
    }
    return out;
}

static const Model *model_of(const Read *read, unsigned object, unsigned variant)
{
    InstLightShelf *shelf = read->shelf;
    char path[PATH_BYTES];
    const int length = variant ? snprintf(path, sizeof path, "models/%04u_%02u.glb", object, variant)
                               : snprintf(path, sizeof path, "models/%04u.glb", object);
    if (length < 0 || (size_t)length >= sizeof path) return nullptr;
    for (size_t i = 0; i < shelf->model_count; ++i)
        if (strcmp(shelf->models[i]->path, path) == 0) return shelf->models[i];
    void *bytes = nullptr;
    size_t size = 0;
    if (!grow((void **)&shelf->models, shelf->model_count, &shelf->model_room, sizeof(Model *)) ||
        motech_archive_read_unchecked(shelf->pack, path, FILE_LIMIT, &bytes, &size) != MOTECH_OK) {
        refuse(read, "%s cannot be read", path);
        return nullptr;
    }
    Model *model = read_model(bytes, size);
    free(bytes);
    if (!model) {
        refuse(read, "%s is no model of the importer", path);
        return nullptr;
    }
    memcpy(model->path, path, sizeof path);
    shelf->models[shelf->model_count++] = model;
    return model;
}

/* ---- The scene ---- */

/** Moves a place near a line of the grid onto it. Halves go to the even line. */
static double on_grid(double at)
{
    const double down = floor(at / GRID), part = at / GRID - down;
    const bool odd = fmod(down, 2.0) != 0.0, up = part == 0.5 ? odd : part > 0.5;
    const double whole = up ? down + 1.0 : down;
    return fabs(whole * GRID - at) <= NEAR ? whole * GRID : at;
}

/** Places a corner: on the grid in the scaled frame of its piece and then on that of the level, as the renderer does. */
static void weld(const Matrix *matrix, const double point[3], double out[3])
{
    double sum[3] = {0};
    for (int axis = 0; axis < 3; ++axis) {
        const double column[3] = {matrix->v[0][axis], matrix->v[1][axis], matrix->v[2][axis]};
        const double scale = sqrt(dot(column, column));
        if (!(scale > 0.0)) continue;
        const double local = on_grid(point[axis] * scale);
        for (int r = 0; r < 3; ++r) sum[r] += column[r] / scale * local;
    }
    for (int r = 0; r < 3; ++r) out[r] = (double)(float)(on_grid(sum[r] + matrix->v[r][3]) * METRES);
}

/** Tells whether a piece is mirrored. The swap of y and z is a mirror too. */
static bool mirrored(const Matrix *matrix)
{
    const double (*m)[4] = matrix->v;
    return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) + m[0][1] * (m[1][2] * m[2][0] - m[1][0] * m[2][2]) +
               m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]) < 0.0;
}

/** Adds the faces of one part of a placed piece. */
static bool add_part(const Read *read, const Part *part, const Piece *piece, uint32_t number, InstLightScene *out)
{
    const bool turned = mirrored(&piece->matrix);
    for (size_t i = 0; i < part->corner_count; i += 3) {
        if (!grow((void **)&out->faces, out->face_count, &out->face_room, sizeof *out->faces)) return refuse(read, "no memory for the level");
        InstLightFace *face = &out->faces[out->face_count++];
        face->piece = number;
        for (size_t k = 0; k < 3; ++k)
            weld(&piece->matrix, part->places + 3 * (size_t)part->corners[i + (turned && k ? 3 - k : k)], face->corner[k]);
    }
    return true;
}

/** Adds one piece. */
static bool add_piece(const Read *read, const Sector *sector, size_t place, size_t number, Bytes actor, InstLightScene *out)
{
    const Piece *piece = &sector->pieces[number];
    const int variant = s8(actor.data + ACTOR_VARIANT);
    if (variant < 0) return true;
    const Model *model = model_of(read, piece->object, (unsigned)variant);
    if (!model) return false;
    InstLightPiece made = {.sector = (uint32_t)place, .prop = (uint32_t)number, .object = piece->object,
                           .variant = (uint32_t)variant, .turned = mirrored(&piece->matrix)};
    for (size_t i = 0; i < model->part_count; ++i) {
        if (!add_part(read, &model->parts[i], piece, (uint32_t)out->piece_count, out)) return false;
        made.corners += (uint32_t)model->parts[i].corner_count;
    }
    if (!made.corners) return true;
    if (!grow((void **)&out->pieces, out->piece_count, &out->piece_room, sizeof *out->pieces)) return refuse(read, "no memory for the level");
    out->pieces[out->piece_count++] = made;
    return true;
}

/** Adds the pieces that the game draws of one sector. */
static bool add_sector(const Read *read, Bytes data, size_t place, double spacing, const Parts *actors, InstLightScene *out)
{
    Sector sector;
    bool good = read_sector(data, spacing, &sector) || refuse(read, "a sector is broken");
    for (size_t i = 0; good && i < sector.piece_count; ++i) {
        const Piece *piece = &sector.pieces[i];
        if (piece->hidden) continue;
        const bool held = piece->actor < actors->count && actors->items[piece->actor].size > ACTOR_VARIANT;
        good = held ? add_piece(read, &sector, place, i, actors->items[piece->actor], out)
                    : refuse(read, "a piece names actor %u, which the pack does not hold", piece->actor);
    }
    free(sector.pieces);
    return good;
}

/** Adds every piece of the sectors. */
static bool read_scene(const Read *read, Bytes info, Bytes index, InstLightScene *out)
{
    Parts sectors = {0}, actors = {0};
    const double spacing = info.size >= 4 ? le_float(info.data) : 0.0;
    const bool spaced = isfinite(spacing) && spacing > 0.0;
    bool good = read_parts(index, &sectors) && sectors.count && spaced;
    if (!good) refuse(read, "the level has no sectors");
    if (good && !read_parts((Bytes){read->shelf->actors, read->shelf->actors_size}, &actors)) good = refuse(read, "scene_geometry.bin is broken");
    for (size_t s = 0; good && s < sectors.count; ++s)
        good = add_sector(read, sectors.items[s], s, spacing, &actors, out);
    free(sectors.items);
    free(actors.items);
    if (good && !out->face_count) good = refuse(read, "the level draws no still piece");
    return good;
}

InstLightShelf *inst_light_shelf_open(const MoTechArchive *pack)
{
    InstLightShelf *out = calloc(1, sizeof *out);
    void *bytes = nullptr;
    if (out && motech_archive_read_unchecked(pack, "data/world/scene_geometry.bin", FILE_LIMIT, &bytes, &out->actors_size) != MOTECH_OK) {
        free(out);
        return nullptr;
    }
    if (out) {
        out->pack = pack;
        out->actors = bytes;
    }
    return out;
}

void inst_light_shelf_close(InstLightShelf *shelf)
{
    if (!shelf) return;
    for (size_t i = 0; i < shelf->model_count; ++i) model_free(shelf->models[i]);
    free(shelf->models);
    free(shelf->actors);
    free(shelf);
}

/** Reads a file of a level, freed by the caller. */
static bool read_level_file(const Read *read, unsigned level, const char *name, void **bytes, size_t *size)
{
    char path[PATH_BYTES];
    const int length = snprintf(path, sizeof path, "levels/%04u/%s", level, name);
    if (length > 0 && motech_archive_read_unchecked(read->shelf->pack, path, FILE_LIMIT, bytes, size) == MOTECH_OK) return true;
    return refuse(read, "%s cannot be read", path);
}

bool inst_light_scene_read(InstLightShelf *shelf, unsigned level, InstLightScene *out, char *why, size_t capacity)
{
    const Read read = {shelf, why, capacity};
    void *info = nullptr, *index = nullptr;
    size_t info_size = 0, index_size = 0;
    *out = (InstLightScene){0};
    if (capacity) why[0] = '\0';
    const bool held = read_level_file(&read, level, "level_info.bin", &info, &info_size) &&
                      read_level_file(&read, level, "scene_index.bin", &index, &index_size);
    const bool good = held && read_scene(&read, (Bytes){info, info_size}, (Bytes){index, index_size}, out);
    free(info);
    free(index);
    if (!good) inst_light_scene_free(out);
    return good;
}

void inst_light_scene_free(InstLightScene *scene)
{
    free(scene->faces);
    free(scene->pieces);
    *scene = (InstLightScene){0};
}
