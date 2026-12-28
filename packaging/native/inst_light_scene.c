/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scene of inst_light_scene.h. The places of the corners decide the walls of a light file, so they are worked out in
 * doubles, in one order, and rounded to floats at the end. */
#include "packaging/native/inst_light_scene.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "packaging/native/inst_png.h"
#include "qcommon/com_json.h"

#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#endif

enum {
    PACKED_BYTES = 28, FREE_BYTES = 52, VOLUME_BYTES = 76,
    SECTOR_PARTS = 5,
    PIECE_HIDDEN = 0x40,       /* a piece that the game never draws */
    ACTOR_VARIANT = 14, ACTOR_VARIATION = 18, /* bytes of an actor record: the model, and the frame of its pictures */
    SUN = 17,                  /* where level_info.bin holds the way to the sun, three signed bytes */
    LIGHTS = 64,               /* the most volumes that light one piece */
    SOLID = 128,               /* the least alpha of a solid pixel */
    FILE_LIMIT = 64 << 20,
    PATH_BYTES = 160
};
static const double METRES = 0.02;           /* of a unit of the game */
static const double HEIGHT = 5.119999886;    /* world units of one step of a packed height */
static const double BOX = 10.23999977;       /* world units of one step of a packed box */
static const double GRID = 5.12, NEAR = 0.3; /* the level grid, and how far from it a corner still moves onto it */
/* The steps of the numbers of a light volume: distances, angles, shares and colours. */
static const double FAR = 2.38418579e-05, SMALL = 9.31322575e-09, SHARE = 2 * 4.65661287e-10, TINT = 2.37487257e-06;
static const double TABLE = 64.0;           /* steps of the game's tables of distances */
static const double AMBIENT = 0.2196078598; /* the share of the level's own sun that every side gets */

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
    double low[3], high[3];
    bool hidden;
} Piece;

typedef enum { VOLUME_BALL, VOLUME_BLOCK, VOLUME_CONE } Shape;

typedef struct {
    unsigned shape;
    Matrix into; /* world units to the volume, which spans -1 to 1 */
    double low[3], high[3], falloff, least, colour[3], axis[3];
    bool darkens, chosen, flat; /* a chosen one lights only its members, and a flat one nothing */
    Bytes members;              /* a big endian count and numbers */
} Volume;

typedef struct {
    double place[3], normal[3];
    float baked[4];
} Vertex;

/** One material of a model. */
typedef struct {
    Vertex *vertices;
    size_t vertex_count;
    uint32_t *corners;
    size_t corner_count;
    char (*pictures)[PATH_BYTES];
    size_t picture_count;
    double plain[3]; /* the paint of a part without a picture */
} Part;

typedef struct {
    char path[PATH_BYTES];
    Part *parts;
    size_t part_count;
} Model;

typedef struct {
    char path[PATH_BYTES];
    double paint[3];
} Paint;

struct InstLightShelf {
    const Pack_Pk3 *pack;
    Model **models;
    size_t model_count, model_room;
    Paint *paints;
    size_t paint_count, paint_room;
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

static void to_unit(double v[3])
{
    const double length = sqrt(dot(v, v));
    for (int k = 0; k < 3 && length > 0.0; ++k) v[k] /= length;
}

/** Turns a way through a matrix, which does not move it. */
static void matrix_way(const Matrix *m, const double way[3], double out[3])
{
    for (int r = 0; r < 3; ++r) out[r] = m->v[r][0] * way[0] + m->v[r][1] * way[1] + m->v[r][2] * way[2];
}

static void matrix_place(const Matrix *m, const double place[3], double out[3])
{
    for (int r = 0; r < 3; ++r)
        out[r] = m->v[r][0] * place[0] + m->v[r][1] * place[1] + m->v[r][2] * place[2] + m->v[r][3];
}

/* ---- The sectors ---- */

/** Reads a pack directory: a count, that many offsets, and the end. items is freed by the caller. */
static bool read_parts(Bytes data, Parts *out)
{
    *out = (Parts){0};
    const size_t count = data.size >= 8 ? le32(data.data) : SIZE_MAX;
    if (data.size < 8 || count > data.size / 4 || 8 + 4 * count > data.size) return data.size >= 4 && le32(data.data) == 0;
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
    const double place[3] = {record[25] * spacing * (bits & 0x10u ? -1 : 1), (int16_t)le16(record + 16) * HEIGHT,
                             record[26] * spacing * (bits & 0x20u ? -1 : 1)};
    *out = (Piece){.object = le16(record + 8), .actor = le16(record + 14), .hidden = le16(record + 12) & PIECE_HIDDEN};
    for (size_t k = 0; k < 3; ++k) {
        out->low[k] = place[k] + s8(record + 18 + 2 * k) * BOX - 0.5;
        out->high[k] = place[k] + s8(record + 19 + 2 * k) * BOX + 0.5;
    }
    place_matrix((const double[3][3]){{c, 0, s}, {0, 1, 0}, {-s, 0, c}}, (const double[3]){scale, scale, scale}, place, &out->matrix);
}

static bool free_piece(const uint8_t *record, Piece *out)
{
    double place[3], scale[3];
    *out = (Piece){.object = le16(record + 40), .actor = le16(record + 44), .hidden = record[46] & PIECE_HIDDEN};
    for (size_t k = 0; k < 3; ++k) {
        place[k] = le_float(record + 4 + 4 * k);
        scale[k] = le_float(record + 16 + 4 * k);
        out->low[k] = place[k] + float_of((uint32_t)le16(record + 28 + 2 * k) << 16u) - 0.5;
        out->high[k] = place[k] + float_of((uint32_t)le16(record + 34 + 2 * k) << 16u) + 0.5;
    }
    const double x = s8(record + 47), y = s8(record + 48), z = s8(record + 49), w = s8(record + 50);
    const double length = x * x + y * y + z * z + w * w, n = length > 0.0 ? 2 / length : 0.0;
    const double turn[3][3] = {{1 - n * (y * y + z * z), n * (x * y - z * w), n * (x * z + y * w)},
                               {n * (x * y + z * w), 1 - n * (x * x + z * z), n * (y * z - x * w)},
                               {n * (x * z - y * w), n * (y * z + x * w), 1 - n * (x * x + y * y)}};
    place_matrix(turn, scale, place, &out->matrix);
    return length > 0.0;
}

typedef struct {
    double v[3][3];
} Turn;

/** Gives the turn of the game about x, y or z. */
static Turn axis_turn(int axis, double angle)
{
    static const int others[3][2] = {{1, 2}, {2, 0}, {0, 1}};
    const int a = others[axis][0], b = others[axis][1];
    Turn out = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    out.v[a][a] = out.v[b][b] = cos(angle);
    out.v[b][a] = sin(angle);
    out.v[a][b] = -out.v[b][a];
    return out;
}

static Turn times(Turn a, Turn b)
{
    Turn out = {0};
    for (int k = 0; k < 27; ++k) out.v[k / 9][k / 3 % 3] += a.v[k / 9][k % 3] * b.v[k % 3][k / 3 % 3];
    return out;
}

/** Reads a light volume. One that is flat holds no point, so it lights nothing. */
static void read_volume(const uint8_t *record, Volume *out)
{
    double at[3], angle[3], wide[3];
    *out = (Volume){0};
    for (size_t k = 0; k < 3; ++k) {
        at[k] = (int32_t)le32(record + 4 * k) * FAR;
        angle[k] = (int32_t)le32(record + 12 + 4 * k) * SMALL;
        wide[k] = (int32_t)le32(record + 24 + 4 * k) * FAR;
        out->colour[k] = le32(record + 60 + 4 * k) * TINT;
    }
    out->falloff = (int32_t)le32(record + 36) * SHARE;
    out->least = (int32_t)le32(record + 40) * SHARE;
    out->shape = record[44];
    out->darkens = record[52] != 0;
    out->chosen = record[72] != 0;
    if (out->shape == VOLUME_BLOCK) {
        const Turn down = times(axis_turn(1, angle[1]), axis_turn(2, angle[0]));
        for (int k = 0; k < 3; ++k) {
            out->axis[k] = -down.v[k][1];
            angle[k] = 0.0;
        }
    }
    out->flat = wide[0] == 0.0 || wide[1] == 0.0 || wide[2] == 0.0;
    if (out->flat) return;
    const Turn about = times(axis_turn(0, angle[0]), times(axis_turn(1, angle[1]), axis_turn(2, angle[2])));
    for (int k = 0; k < 3; ++k) {
        const double reach = fabs(about.v[k][0] * wide[0]) + fabs(about.v[k][1] * wide[1]) + fabs(about.v[k][2] * wide[2]);
        out->low[k] = at[k] - reach;
        out->high[k] = at[k] + reach;
        double *row = out->into.v[k];
        for (int r = 0; r < 3; ++r) row[r] = about.v[r][k] / wide[k];
        row[3] = -(row[0] * at[0] + row[1] * at[1] + row[2] * at[2]);
    }
}

/** Tells whether a volume lights the piece with that number. The game takes off one of three marks, the largest that fits. */
static bool is_member(Bytes list, size_t number)
{
    const size_t count = list.size >= 2 ? (size_t)list.data[0] << 8u | list.data[1] : 0;
    for (size_t i = 0; i < count && 4 + 2 * i <= list.size; ++i) {
        int stored = (int16_t)((unsigned)list.data[2 + 2 * i] << 8u | list.data[3 + 2 * i]);
        for (int mark = 6000; mark > 0; mark -= 2000)
            if (stored >= mark) {
                stored -= mark;
                break;
            }
        if (stored >= 0 && (size_t)stored == number) return true;
    }
    return false;
}

/** The pieces and the volumes of a sector. */
typedef struct {
    Piece *pieces;
    size_t piece_count;
    Volume *volumes;
    size_t volume_count;
} Sector;

static void sector_free(Sector *sector)
{
    free(sector->pieces);
    free(sector->volumes);
    *sector = (Sector){0};
}

/** Reads the volumes of a sector. The game walks the member lists from the last one, so the first volume has the last list. */
static bool read_volumes(Bytes part, Bytes members, Sector *out)
{
    uint8_t *records = nullptr;
    Parts lists = {0};
    bool good = read_records(part, VOLUME_BYTES, &records, &out->volume_count), chosen = false;
    out->volumes = calloc(out->volume_count + 1, sizeof *out->volumes);
    good = good && out->volumes;
    for (size_t i = 0; good && i < out->volume_count; ++i) {
        read_volume(records + i * VOLUME_BYTES, &out->volumes[i]);
        chosen = chosen || out->volumes[i].chosen;
    }
    if (good && chosen && members.size >= 4) good = read_parts(members, &lists) && (!lists.count || lists.count == out->volume_count);
    for (size_t i = 0; good && i < lists.count; ++i) out->volumes[i].members = lists.items[lists.count - 1 - i];
    free(lists.items);
    free(records);
    return good;
}

/** Reads a sector. One without parts is empty space. */
static bool read_sector(Bytes data, double spacing, Sector *out)
{
    Parts parts = {0};
    uint8_t *near = nullptr, *loose = nullptr;
    size_t near_count = 0, loose_count = 0;
    *out = (Sector){0};
    bool good = read_parts(data, &parts);
    if (good && parts.count) {
        good = parts.count == SECTOR_PARTS && read_records(parts.items[0], PACKED_BYTES, &near, &near_count) &&
               read_records(parts.items[1], FREE_BYTES, &loose, &loose_count) &&
               read_volumes(parts.items[3], parts.items[4], out);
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
    if (!good) sector_free(out);
    return good;
}

/* ---- The light of the cartridge ---- */

/** Gives a squared distance as the tables of the game hold it. */
static double stepped(double square) { return floor(square * TABLE) / TABLE; }

/** Tells how far a place in a volume lies from its middle, from 0 to 1, and the way of the light there. False outside of it. */
static bool away_from(const Volume *volume, const double local[3], double *away, double way[3])
{
    memcpy(way, local, 3 * sizeof *way);
    *away = 0.0;
    if (volume->shape == VOLUME_BALL) {
        const double square = dot(local, local);
        *away = sqrt(sqrt(stepped(square)));
        if (square > 1.0) return false;
    } else if (volume->shape == VOLUME_CONE) {
        const double square = local[1] * local[1] + local[2] * local[2];
        if (local[0] <= 0.0 || square > local[0] * local[0]) return false;
        *away = sqrt(stepped(square)) / local[0];
    } else if (volume->shape == VOLUME_BLOCK) {
        *away = fmax(fabs(local[0]), fmax(fabs(local[1]), fabs(local[2])));
        memcpy(way, volume->axis, 3 * sizeof *way);
    }
    to_unit(way);
    return true;
}

/** Gives the share of the light of a volume that a vertex gets, below 0 for a volume that darkens. */
static double reaches(const Volume *volume, const double place[3], const double normal[3])
{
    double local[3], way[3], turned[3], away;
    matrix_place(&volume->into, place, local);
    for (int k = 0; k < 3; ++k)
        if (place[k] < volume->low[k] || place[k] >= volume->high[k] || local[k] <= -1.0 || local[k] >= 1.0) return 0.0;
    if (!away_from(volume, local, &away, way)) return 0.0;
    matrix_way(&volume->into, normal, turned);
    to_unit(turned);
    const double near = 1.0 - away, amount = near < volume->falloff ? near / volume->falloff : 1.0;
    const double towards = fmax(0.0, -dot(way, turned));
    const double given = fmax(0.0, amount * (volume->least + towards * (1.0 - volume->least)));
    return volume->darkens ? -given : given;
}

/** What lights one piece. */
typedef struct {
    const Volume *items[LIGHTS];
    size_t count;
    const double *day; /* the way to the sun of a level without volumes, or nullptr */
} Lights;

static void lights_of(const Sector *sector, size_t number, const double *day, Lights *out)
{
    const Piece *piece = &sector->pieces[number];
    *out = (Lights){.day = day};
    for (size_t i = 0; i < sector->volume_count && out->count < LIGHTS; ++i) {
        const Volume *volume = &sector->volumes[i];
        bool touches = !volume->flat && (!volume->chosen || is_member(volume->members, number));
        for (int k = 0; k < 3; ++k) touches = touches && piece->high[k] > volume->low[k] && piece->low[k] < volume->high[k];
        if (touches) out->items[out->count++] = volume;
    }
}

/** Gives the colour of a vertex, from 0 to 1: its baked light, the sun and the volumes. One that is not lit is white. */
static void shade(const Vertex *vertex, const Matrix *matrix, const Lights *lights, float out[3])
{
    double sum[3] = {(double)vertex->baked[0], (double)vertex->baked[1], (double)vertex->baked[2]}, place[3], normal[3];
    if (!(vertex->baked[3] > 0.0f)) {
        out[0] = out[1] = out[2] = 1.0f;
        return;
    }
    const double stored[3] = {vertex->normal[0] * 127, vertex->normal[1] * 127, vertex->normal[2] * 127};
    matrix_place(matrix, vertex->place, place);
    matrix_way(matrix, stored, normal);
    if (lights->day) {
        const double grey = (fmax(0.0, dot(normal, lights->day)) + AMBIENT) * 255;
        for (int k = 0; k < 3; ++k) sum[k] += grey;
    }
    for (size_t i = 0; i < lights->count; ++i) {
        const double amount = reaches(lights->items[i], place, normal);
        for (int k = 0; k < 3; ++k) sum[k] += lights->items[i]->colour[k] * amount;
    }
    for (int k = 0; k < 3; ++k) out[k] = (float)(floor(fmin(255.0, fmax(5.0, sum[k]))) / 255);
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
    const size_t step = form == 5126 ? 4 : form == 5123 ? 2 : 0;
    if (!view || !kind || strcmp(kind, kinds[wide - 1]) != 0 || !step || items <= 0 || start < 0 || (size_t)start > blob.size ||
        (size_t)items > (blob.size - (size_t)start) / (step * wide))
        return nullptr;
    const uint8_t *at = blob.data + start;
    *count = (size_t)items;
    double *out = malloc(*count * wide * sizeof *out);
    for (size_t i = 0; out && i < *count * wide; ++i) out[i] = step == 4 ? le_float(at + 4 * i) : le16(at + 2 * i);
    return out;
}

/** Reads the paint of a part: the pictures of its variations, or its plain colour. */
static bool read_paint(const Com_Json *material, Part *out)
{
    const Com_Json *extras = Com_JsonMember(material, "extras"), *pictures = Com_JsonMember(extras, "variations");
    const Com_Json *prim = Com_JsonMember(extras, "prim");
    out->picture_count = Com_JsonSize(pictures);
    out->pictures = calloc(out->picture_count + 1, sizeof *out->pictures);
    for (size_t i = 0; out->pictures && i < out->picture_count; ++i) {
        const char *path = Com_JsonGetString(Com_JsonAt(pictures, i), nullptr);
        if (!path || strlen(path) >= PATH_BYTES) return false;
        memcpy(out->pictures[i], path, strlen(path) + 1);
    }
    for (size_t k = 0; k < 3; ++k) {
        const double stored = prim ? round(Com_JsonGetNumber(Com_JsonAt(prim, k)) / 255 * 1e4) / 1e4 : 1.0;
        out->plain[k] = stored * stored;
    }
    return out->pictures != nullptr;
}

/** Reads one primitive. */
static bool read_part(const Com_Json *doc, Bytes blob, const Com_Json *primitive, Part *out)
{
    static const char *const names[3] = {"POSITION", "NORMAL", "_BAKED_LIGHT"};
    static const size_t wide[3] = {3, 3, 4};
    const Com_Json *attributes = Com_JsonMember(primitive, "attributes");
    double *held[3] = {nullptr}, *corners = nullptr;
    size_t counts[3] = {0};
    bool good = true;
    for (size_t i = 0; i < 3 && good; ++i) {
        const Com_Json *number = Com_JsonMember(attributes, names[i]);
        held[i] = number ? read_numbers(doc, blob, Com_JsonGetInteger(number), wide[i], &counts[i]) : nullptr;
        good = held[i] && counts[i] == counts[0];
    }
    if (good) corners = read_numbers(doc, blob, Com_JsonGetInteger(Com_JsonMember(primitive, "indices")), 1, &out->corner_count);
    out->vertex_count = counts[0];
    out->vertices = good ? calloc(counts[0], sizeof *out->vertices) : nullptr;
    out->corners = corners ? calloc(out->corner_count, sizeof *out->corners) : nullptr;
    good = out->vertices && out->corners && out->corner_count % 3 == 0;
    for (size_t i = 0; good && i < out->vertex_count; ++i) {
        memcpy(out->vertices[i].place, held[0] + 3 * i, sizeof out->vertices[i].place);
        memcpy(out->vertices[i].normal, held[1] + 3 * i, sizeof out->vertices[i].normal);
        for (size_t k = 0; k < 4; ++k) out->vertices[i].baked[k] = (float)held[2][4 * i + k];
    }
    for (size_t i = 0; good && i < out->corner_count; ++i) {
        good = corners[i] < (double)out->vertex_count;
        out->corners[i] = (uint32_t)corners[i];
    }
    for (size_t i = 0; i < 3; ++i) free(held[i]);
    free(corners);
    const Com_Json *material = Com_JsonAt(Com_JsonMember(doc, "materials"), (size_t)Com_JsonGetInteger(Com_JsonMember(primitive, "material")));
    return good && material && read_paint(material, out);
}

static void model_free(Model *model)
{
    for (size_t i = 0; model && i < model->part_count; ++i) {
        free(model->parts[i].vertices);
        free(model->parts[i].corners);
        free(model->parts[i].pictures);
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
        Pack_Pk3Read(shelf->pack, path, FILE_LIMIT, &bytes, &size) != MOTECH_OK) {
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

/** Gives the four bytes of a pixel. */
static void pixel_of(const InstPng *png, size_t x, size_t y, uint8_t out[4])
{
    const uint8_t *row = png->rows + y * png->stride;
    const unsigned half = png->depth == 4 ? row[x / 2] >> (x % 2 ? 0u : 4u) & 15u : 0u;
    if (png->type == INST_PNG_RGBA) {
        memcpy(out, row + 4 * x, 4);
    } else if (png->type == INST_PNG_RGB) {
        memcpy(out, row + 3 * x, 3);
        out[3] = 255;
    } else if (png->type == INST_PNG_INDEXED) {
        const size_t entry = png->depth == 4 ? half : row[x];
        memcpy(out, png->palette + 3 * entry, 3);
        out[3] = entry < png->alpha_count ? png->alpha[entry] : 255;
    } else {
        out[0] = out[1] = out[2] = (uint8_t)(png->depth == 4 ? half * 17u : row[x]);
        out[3] = 255;
    }
}

/** Gives the mean light that the solid pixels of a picture give back. */
static bool paint_of(const Read *read, const char *path, double out[3])
{
    InstLightShelf *shelf = read->shelf;
    for (size_t i = 0; i < shelf->paint_count; ++i)
        if (strcmp(shelf->paints[i].path, path) == 0) {
            memcpy(out, shelf->paints[i].paint, sizeof shelf->paints[i].paint);
            return true;
        }
    void *bytes = nullptr;
    size_t size = 0;
    InstPng png = {0};
    if (!grow((void **)&shelf->paints, shelf->paint_count, &shelf->paint_room, sizeof *shelf->paints) ||
        Pack_Pk3Read(shelf->pack, path, FILE_LIMIT, &bytes, &size) != MOTECH_OK)
        return refuse(read, "%s cannot be read", path);
    const int bad = inst_png_read(bytes, size, &png);
    free(bytes);
    if (bad) return refuse(read, "%s is no picture of the importer", path);
    uint64_t sums[3] = {0}, solid = 0;
    for (size_t i = 0; i < (size_t)png.width * png.height; ++i) {
        uint8_t pixel[4];
        pixel_of(&png, i % png.width, i / png.width, pixel);
        for (int k = 0; pixel[3] >= SOLID && k < 3; ++k) sums[k] += (uint64_t)pixel[k] * pixel[k];
        solid += pixel[3] >= SOLID;
    }
    inst_png_free(&png);
    Paint *paint = &shelf->paints[shelf->paint_count++];
    memcpy(paint->path, path, strlen(path) + 1);
    for (int k = 0; k < 3; ++k) out[k] = paint->paint[k] = solid ? (double)sums[k] / (double)(solid * 65025) : 0.0;
    return true;
}

/* ---- The scene ---- */

/** Moves a place near a line of the grid onto it. Halves go to the even line. */
static double on_grid(double at)
{
    const double down = floor(at / GRID), part = at / GRID - down;
    const double whole = part > 0.5 || (part == 0.5 && fmod(down, 2.0) != 0.0) ? down + 1.0 : down;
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
static bool add_part(const Read *read, const Part *part, const Piece *piece, int variation, const Lights *lights, uint32_t number,
                     InstLightScene *out)
{
    double paint[3];
    memcpy(paint, part->plain, sizeof paint);
    const int count = (int)part->picture_count;
    if (count && !paint_of(read, part->pictures[(variation % count + count) % count], paint)) return false;
    const bool turned = mirrored(&piece->matrix);
    for (size_t i = 0; i < part->corner_count; i += 3) {
        size_t room = out->face_room;
        if (!grow((void **)&out->faces, out->face_count, &room, sizeof *out->faces) ||
            !grow((void **)&out->old, out->face_count, &out->face_room, sizeof *out->old))
            return refuse(read, "no memory for the level");
        InstLightFace *face = &out->faces[out->face_count];
        InstLightOld *old = &out->old[out->face_count++];
        face->piece = number;
        for (size_t k = 0; k < 3; ++k) {
            const Vertex *vertex = &part->vertices[part->corners[i + (turned && k ? 3 - k : k)]];
            weld(&piece->matrix, vertex->place, face->corner[k]);
            shade(vertex, &piece->matrix, lights, old->corner[k]);
            old->paint[k] = (float)paint[k];
        }
    }
    return true;
}

/** Adds one piece. */
static bool add_piece(const Read *read, const Sector *sector, size_t place, size_t number, Bytes actor, const double *day,
                      InstLightScene *out)
{
    const Piece *piece = &sector->pieces[number];
    const int variant = s8(actor.data + ACTOR_VARIANT), variation = s8(actor.data + ACTOR_VARIATION);
    if (variant < 0) return true;
    const Model *model = model_of(read, piece->object, (unsigned)variant);
    if (!model) return false;
    Lights lights;
    lights_of(sector, number, day, &lights);
    InstLightPiece made = {.sector = (uint32_t)place, .prop = (uint32_t)number, .object = piece->object,
                           .variant = (uint32_t)variant, .turned = mirrored(&piece->matrix)};
    for (size_t i = 0; i < model->part_count; ++i) {
        if (!add_part(read, &model->parts[i], piece, variation, &lights, (uint32_t)out->piece_count, out)) return false;
        made.corners += (uint32_t)model->parts[i].corner_count;
    }
    if (!made.corners) return true;
    if (!grow((void **)&out->pieces, out->piece_count, &out->piece_room, sizeof *out->pieces)) return refuse(read, "no memory for the level");
    out->pieces[out->piece_count++] = made;
    return true;
}

/** Adds every piece of the sectors. */
static bool add_sectors(const Read *read, const Sector *sectors, size_t count, const double *day, InstLightScene *out)
{
    Parts actors = {0};
    bool good = read_parts((Bytes){read->shelf->actors, read->shelf->actors_size}, &actors) || refuse(read, "scene_geometry.bin is broken");
    for (size_t s = 0; good && s < count; ++s)
        for (size_t i = 0; good && i < sectors[s].piece_count; ++i) {
            const Piece *piece = &sectors[s].pieces[i];
            if (piece->hidden) continue;
            good = (piece->actor < actors.count && actors.items[piece->actor].size > ACTOR_VARIATION) ||
                   refuse(read, "a piece names actor %u, which the pack does not hold", piece->actor);
            good = good && add_piece(read, &sectors[s], s, i, actors.items[piece->actor], day, out);
        }
    free(actors.items);
    return good;
}

/** Reads the sectors and joins them. */
static bool read_scene(const Read *read, Bytes info, Bytes index, InstLightScene *out)
{
    Parts parts = {0};
    if (info.size < SUN + 3 || !read_parts(index, &parts)) return refuse(read, "the level has no sectors");
    const double spacing = le_float(info.data);
    Sector *sectors = calloc(parts.count + 1, sizeof *sectors);
    bool good = sectors && isfinite(spacing) && spacing > 0.0, volumes = false;
    for (size_t i = 0; good && i < parts.count; ++i) {
        good = read_sector(parts.items[i], spacing, &sectors[i]);
        for (size_t v = 0; v < sectors[i].volume_count; ++v) volumes = volumes || !sectors[i].volumes[v].flat;
    }
    double sun[3] = {s8(info.data + SUN), s8(info.data + SUN + 1), s8(info.data + SUN + 2)};
    to_unit(sun); /* it lights a level only when no sector holds a light volume */
    good = good ? add_sectors(read, sectors, parts.count, volumes ? nullptr : sun, out) : refuse(read, "a sector is broken");
    if (good && !out->face_count) good = refuse(read, "the level draws no still piece");
    for (size_t i = 0; sectors && i < parts.count; ++i) sector_free(&sectors[i]);
    free(sectors);
    free(parts.items);
    return good;
}

InstLightShelf *inst_light_shelf_open(const Pack_Pk3 *pack)
{
    InstLightShelf *out = calloc(1, sizeof *out);
    void *bytes = nullptr;
    if (out && Pack_Pk3Read(pack, "data/world/scene_geometry.bin", FILE_LIMIT, &bytes, &out->actors_size) != MOTECH_OK) {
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
    free(shelf->paints);
    free(shelf->actors);
    free(shelf);
}

bool inst_light_scene_read(InstLightShelf *shelf, unsigned level, InstLightScene *out, char *why, size_t capacity)
{
    const Read read = {shelf, why, capacity};
    char path[PATH_BYTES];
    void *info = nullptr, *index = nullptr;
    size_t info_size = 0, index_size = 0;
    *out = (InstLightScene){0};
    if (capacity) why[0] = '\0';
    bool good = snprintf(path, sizeof path, "levels/%04u/level_info.bin", level) > 0 &&
                Pack_Pk3Read(shelf->pack, path, FILE_LIMIT, &info, &info_size) == MOTECH_OK &&
                snprintf(path, sizeof path, "levels/%04u/scene_index.bin", level) > 0 &&
                Pack_Pk3Read(shelf->pack, path, FILE_LIMIT, &index, &index_size) == MOTECH_OK;
    good = good ? read_scene(&read, (Bytes){info, info_size}, (Bytes){index, index_size}, out) : refuse(&read, "%s cannot be read", path);
    free(info);
    free(index);
    if (!good) inst_light_scene_free(out);
    return good;
}

void inst_light_scene_free(InstLightScene *scene)
{
    free(scene->faces);
    free(scene->old);
    free(scene->pieces);
    *scene = (InstLightScene){0};
}
