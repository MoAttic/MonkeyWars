/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "pack_mods.h"
#include "com_json.h"
#include "../../packaging/native/inst_png.h"
#include "../game/include/PORT/MUSIC_TRACKS.H"
#include "qcommon/com_fs.h"
#include <SDL3/SDL.h>
#define STB_VORBIS_HEADER_ONLY
#define STB_VORBIS_NO_STDIO
#include <stb_vorbis.c>
#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define COUNT(items) (sizeof(items) / sizeof *(items))

enum {
    sound_limit = 64 * 1024 * 1024,
    model_glb_limit = 2 * 1024 * 1024,
    model_json_limit = 64 * 1024,
    model_tex_limit = 256 * 1024,
    model_max_vertices = 4096,
    model_max_triangles = 4096,
    model_max_tex_dim = 64,
    model_max_texels = 2048,
    batch_vertices = 30 /* 10 triangles a gSPVertex load: the F3DEX2 vertex buffer is 32 */
};

typedef struct { float x, y, z; } Vec3;
typedef struct { float u, v; } Vec2;

typedef struct {
    Vec3 pos;
    Vec3 normal;
    Vec2 uv;
} ModModelVertex;

typedef struct {
    uint8_t bone;
    uint32_t count; /* 3 * triangles, at most batch_vertices */
    ModModelVertex vertices[batch_vertices];
} ModModelBatch;

typedef struct {
    char *source_path;
    ModModelBatch *batches;
    size_t batch_count;
    uint8_t color[4];
    Vec3 scale, offset, rotation, min_bound, max_bound;
    bool fit_bounds;
    bool double_sided;
    uint8_t max_bone;
    uint32_t total_vertices;
    uint32_t total_triangles;
    int tex_w;
    int tex_h;
    uint8_t *tex_rgba16; /* big-endian RGBA16 */
    size_t tex_size;
} ModModel;

/* Ranges keyed by their first ROM byte, kept sorted by it: one table type serves the cartridge assets, the model
 * overrides and the cartridge model labels. */
typedef struct {
    uint32_t start;
    uint32_t end;          /* models and labels */
    uint8_t *bytes;        /* assets */
    size_t size;           /* assets */
    ModModel *model;       /* model overrides */
    char *id;              /* model labels */
} Range;
typedef struct {
    Range *items;
    size_t count, capacity;
} Ranges;

typedef struct {
    char *id, *name;
} Mod;

static Mod *choices;
static size_t choice_count, choice_capacity;
static char *user_dir, *active_game;
static atomic_int selected, pending = -1;
static atomic_bool tracing;
static ModSave save_choice;
static Com_FsSearch search;
static Com_Json *active_manifest;
static Ranges cart_assets, model_overrides, cart_model_ranges;
static unsigned char *reticle;
static ModCrosshair crosshair;
static unsigned crosshair_revision;

typedef struct {
    int16_t ob[3];
    uint16_t flag;
    int16_t tc[2];
    int8_t n[3];
    uint8_t a;
} Pack_Vtx;
_Static_assert(sizeof(Pack_Vtx) == 16, "Vtx must be 16 bytes");

typedef struct {
    uint32_t w0;
    uint32_t w1;
} Pack_Gfx;
_Static_assert(sizeof(Pack_Gfx) == 8, "Gfx must be 8 bytes");

typedef struct {
    int32_t flags;
    int16_t renderMode;
    uint8_t mode;
    uint8_t reserved7;
    int32_t texture;
    uint8_t reservedC[4];
    uint8_t primaryColor[4];
    uint8_t secondaryColor[4];
    uint16_t width;
    uint16_t height;
    uint8_t pad1C[4];
} Pack_MeshMaterial;
_Static_assert(sizeof(Pack_MeshMaterial) == 32, "MeshMaterial must be 32 bytes");

/* ---- small helpers ---- */
static char *Copy(const char *text)
{
    const size_t size = strlen(text) + 1;
    char *copy = malloc(size);
    if (copy)
        memcpy(copy, text, size);
    return copy;
}

/* The concatenation of the parts (malloc'd, NULL terminated list), NULL when memory is gone. */
static char *Concat(const char *first, ...)
{
    va_list parts;
    size_t size = 1;
    va_start(parts, first);
    for (const char *part = first; part; part = va_arg(parts, const char *))
        size += strlen(part);
    va_end(parts);
    char *text = malloc(size);
    if (!text)
        return NULL;
    text[0] = '\0';
    va_start(parts, first);
    for (const char *part = first; part; part = va_arg(parts, const char *))
        strcat(text, part);
    va_end(parts);
    return text;
}

static bool StartsWith(const char *text, const char *prefix) { return !strncmp(text, prefix, strlen(prefix)); }

/* The range whose start is the greatest at or below key (a map's upper_bound, one back), or NULL. */
static Range *Below(const Ranges *ranges, uint32_t key)
{
    size_t low = 0, high = ranges->count;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (ranges->items[middle].start <= key)
            low = middle + 1;
        else
            high = middle;
    }
    return low ? &ranges->items[low - 1] : NULL;
}

static void FreeModel(ModModel *model)
{
    if (!model)
        return;
    free(model->source_path);
    free(model->batches);
    free(model->tex_rgba16);
    free(model);
}

static void FreeRange(Range *range)
{
    free(range->bytes);
    FreeModel(range->model);
    free(range->id);
}

/* The entry for start, emptied when it already held one, so the caller fills it as new. NULL when memory is gone. */
static Range *Slot(Ranges *ranges, uint32_t start)
{
    Range *below = Below(ranges, start);
    if (below && below->start == start) {
        FreeRange(below);
        *below = (Range){.start = start};
        return below;
    }
    const size_t index = below ? (size_t)(below - ranges->items) + 1 : 0;
    if (ranges->count == ranges->capacity) {
        const size_t grown = ranges->capacity ? ranges->capacity * 2 : 16;
        Range *bigger = realloc(ranges->items, grown * sizeof *bigger);
        if (!bigger)
            return NULL;
        ranges->items = bigger;
        ranges->capacity = grown;
    }
    memmove(&ranges->items[index + 1], &ranges->items[index], (ranges->count - index) * sizeof *ranges->items);
    ++ranges->count;
    ranges->items[index] = (Range){.start = start};
    return &ranges->items[index];
}

static void ClearRanges(Ranges *ranges)
{
    for (size_t i = 0; i < ranges->count; ++i)
        FreeRange(&ranges->items[i]);
    free(ranges->items);
    *ranges = (Ranges){0};
}

static bool safe_relpath(const char *path, size_t size)
{
    if (!size || path[0] == '/' || path[0] == '\\')
        return false;
    if (memchr(path, '\\', size) || memchr(path, '\0', size))
        return false;
    size_t start = 0;
    while (start < size) {
        const char *slash = memchr(path + start, '/', size - start);
        const size_t end = slash ? (size_t)(slash - path) : size;
        const size_t length = end - start;
        const char *segment = path + start;
        if (!length || (length == 1 && segment[0] == '.') || (length == 2 && segment[0] == '.' && segment[1] == '.'))
            return false;
        if (!slash)
            break;
        start = end + 1;
    }
    return true;
}

/* A string member a mod's metadata names as a resource path, or NULL. */
static const char *SafeString(const Com_Json *value)
{
    size_t length;
    const char *text = Com_JsonGetString(value, &length);
    return text && safe_relpath(text, length) ? text : NULL;
}

static Com_Json *metadata(const Com_FsSearch *mounts, const char *name)
{
    size_t size;
    void *bytes = Com_FsReadAll(mounts, name, 65536, &size);
    if (!bytes)
        return NULL;
    Com_Json *parsed = Com_JsonParse(bytes, size);
    free(bytes);
    return parsed;
}

/* The mod.json of a mount when it is a version 1.1 file. Any other version is reported and the metadata is ignored. */
static Com_Json *mod_metadata(const Com_FsSearch *mounts)
{
    Com_Json *info = metadata(mounts, "mod.json");
    size_t length;
    const char *version = Com_JsonGetString(Com_JsonMember(info, "version"), &length);
    if (!info || (version && !strcmp(version, "1.1")))
        return info;
    fprintf(stderr, "mods: mod.json is not version 1.1, its metadata is ignored\n");
    Com_JsonFree(info);
    return NULL;
}

static char *display_name(const char *dir, const char *id)
{
    Com_FsSearch local = {0};
    if (!Com_FsAppendDirectory(&local, dir))
        return Copy(id);
    Com_Json *info = mod_metadata(&local);
    Com_FsSearchFree(&local);
    size_t length;
    const char *name = Com_JsonGetString(Com_JsonMember(info, "name"), &length);
    bool printable = name && length;
    for (size_t i = 0; printable && i < length; ++i)
        printable = (unsigned char)name[i] >= 32 && (unsigned char)name[i] < 127;
    char *chosen = Copy(printable ? name : id);
    Com_JsonFree(info);
    return chosen;
}

/* ---- PNG pictures ---- */

/* A PNG as 8 bit RGBA, malloc'd, or NULL for a picture that is damaged, too large or of a kind the reader refuses. */
static uint8_t *decode_png(const void *bytes, size_t size, int *out_w, int *out_h)
{
    InstPng png;
    if (inst_png_read(bytes, size, &png))
        return NULL;
    const bool sized = png.width && png.height && png.width <= INST_PNG_MAX_SIDE && png.height <= INST_PNG_MAX_SIDE;
    uint8_t *rgba = sized ? malloc((size_t)png.width * png.height * 4u) : NULL;
    bool ok = rgba != NULL;
    for (uint32_t y = 0; ok && y < png.height; ++y) {
        const uint8_t *row = png.rows + (size_t)y * png.stride;
        for (uint32_t x = 0; ok && x < png.width; ++x) {
            uint8_t *out = rgba + ((size_t)y * png.width + x) * 4u;
            const unsigned nibble = png.depth == 4 ? ((x & 1u) ? row[x / 2u] & 15u : row[x / 2u] >> 4) : 0;
            out[3] = 255;
            if (png.type == INST_PNG_GRAY) {
                out[0] = out[1] = out[2] = png.depth == 8 ? row[x] : (uint8_t)(nibble * 17u);
            } else if (png.type == INST_PNG_RGB && png.depth == 8) {
                memcpy(out, row + x * 3u, 3);
            } else if (png.type == INST_PNG_RGBA && png.depth == 8) {
                memcpy(out, row + x * 4u, 4);
            } else if (png.type == INST_PNG_INDEXED) {
                const size_t entry = png.depth == 8 ? row[x] : nibble;
                ok = entry < png.palette_count;
                if (ok) {
                    memcpy(out, png.palette + entry * 3u, 3);
                    out[3] = entry < png.alpha_count ? png.alpha[entry] : 255;
                }
            } else {
                ok = false;
            }
        }
    }
    *out_w = (int)png.width;
    *out_h = (int)png.height;
    inst_png_free(&png);
    if (!ok) {
        free(rgba);
        return NULL;
    }
    return rgba;
}

static void load_crosshair(void)
{
    Com_Json *info = metadata(&search, "Crosshairs/default.json");
    const char *tex = SafeString(Com_JsonMember(info, "texture"));
    char *name = tex ? Concat("Textures/", tex, (const char *)NULL) : NULL;
    Com_JsonFree(info);
    if (!name)
        return;
    size_t size;
    void *bytes = Mods_Read(name, 256 * 1024, &size);
    free(name);
    if (!bytes)
        return;
    int width = 0, height = 0;
    unsigned char *pixels = decode_png(bytes, size, &width, &height);
    free(bytes);
    if (!pixels)
        return;
    if (width > 128 || height > 128) {
        free(pixels);
        return;
    }
    for (size_t i = 0; i < (size_t)width * (size_t)height * 4u; i += 4)
        if (pixels[i] == 255 && pixels[i + 1] == 0 && pixels[i + 2] == 255)
            pixels[i + 3] = 0;
    free(reticle);
    reticle = pixels;
    crosshair = (ModCrosshair){reticle, width, height, ++crosshair_revision};
}

static void SDLCALL save_pending(void *unused)
{
    (void)unused;
    const int index = atomic_load(&pending);
    if (index < 0 || index >= Mods_Count())
        return;
    if (save_choice && save_choice(choices[index].id))
        atomic_store(&selected, index);
    atomic_store(&pending, -1);
}

/* ---- music ---- */
static float *convert_music(const SDL_AudioSpec *from, const void *data, size_t bytes, unsigned rate, size_t *frames)
{
    const SDL_AudioSpec stereo = {SDL_AUDIO_F32, 2, (int)rate};
    const int frame_size = SDL_AUDIO_FRAMESIZE(*from);
    if (from->freq <= 0 || frame_size <= 0)
        return NULL;
    const uint64_t source_frames = bytes / (size_t)frame_size;
    if (!source_frames || bytes > sound_limit ||
        source_frames * rate / (unsigned)from->freq > sound_limit / (2 * sizeof(float)))
        return NULL;
    Uint8 *output = NULL;
    int converted = 0;
    if (!SDL_ConvertAudioSamples(from, data, (int)bytes, &stereo, &output, &converted))
        return NULL;
    *frames = (size_t)converted / (2 * sizeof(float));
    if (*frames)
        return (float *)output;
    SDL_free(output);
    return NULL;
}

static float *decode_wav(const void *data, size_t size, unsigned rate, size_t *frames)
{
    SDL_IOStream *io = SDL_IOFromConstMem(data, size);
    if (!io)
        return NULL;
    SDL_AudioSpec spec;
    Uint8 *samples = NULL;
    Uint32 length = 0;
    if (!SDL_LoadWAV_IO(io, true, &spec, &samples, &length))
        return NULL;
    float *result = convert_music(&spec, samples, length, rate, frames);
    SDL_free(samples);
    return result;
}

static float *decode_ogg(const void *data, size_t size, unsigned rate, size_t *frames)
{
    stb_vorbis *ogg = stb_vorbis_open_memory(data, (int)size, NULL, NULL);
    if (!ogg)
        return NULL;
    float *result = NULL;
    const stb_vorbis_info info = stb_vorbis_get_info(ogg);
    const unsigned length = stb_vorbis_stream_length_in_samples(ogg);
    const int channels = info.channels;
    if (channels >= 1 && channels <= 2 && length && length <= sound_limit / ((size_t)channels * sizeof(float))) {
        const size_t count = (size_t)length * (size_t)channels;
        float *samples = malloc(count * sizeof *samples);
        if (samples) {
            const int got = stb_vorbis_get_samples_float_interleaved(ogg, channels, samples, (int)count);
            if (got > 0) {
                const SDL_AudioSpec spec = {SDL_AUDIO_F32, channels, (int)info.sample_rate};
                result = convert_music(&spec, samples, (size_t)got * (size_t)channels * sizeof(float), rate, frames);
            }
            free(samples);
        }
    }
    stb_vorbis_close(ogg);
    return result;
}

static bool ends_with_ci(const char *s, const char *suffix)
{
    const size_t size = strlen(s), n = strlen(suffix);
    if (size < n)
        return false;
    for (size_t i = 0; i < n; ++i)
        if (tolower((unsigned char)s[size - n + i]) != tolower((unsigned char)suffix[i]))
            return false;
    return true;
}

static float *try_decode_music_path(const char *path, unsigned rate, size_t *frames)
{
    const bool is_ogg = ends_with_ci(path, ".ogg");
    const bool is_wav = ends_with_ci(path, ".wav");
    if (!is_ogg && !is_wav)
        return NULL;
    size_t size = 0;
    void *data = Mods_Read(path, sound_limit, &size);
    if (!data || !size) {
        free(data);
        return NULL;
    }
    float *samples = is_ogg ? decode_ogg(data, size, rate, frames) : decode_wav(data, size, rate, frames);
    free(data);
    if (!samples) {
        *frames = 0;
        fprintf(stderr, "mods: malformed music override %s, falling back\n", path);
    } else if (Mods_Tracing()) {
        fprintf(stderr, "mods-trace: music path=%s frames=%zu\n", path, *frames);
    }
    return samples;
}

static float *try_decode_music_stem(const char *stem, unsigned rate, size_t *frames)
{
    char *wav = Concat(stem, ".wav", (const char *)NULL), *ogg = Concat(stem, ".ogg", (const char *)NULL);
    float *samples = NULL;
    if (wav && ogg) {
        const long wav_layer = Com_FsLocate(&search, wav);
        const long ogg_layer = Com_FsLocate(&search, ogg);
        if (wav_layer >= 0 || ogg_layer >= 0) {
            const bool ogg_first = ogg_layer >= 0 && (wav_layer < 0 || ogg_layer < wav_layer);
            const char *first = ogg_first ? ogg : wav, *second = ogg_first ? wav : ogg;
            const long second_layer = ogg_first ? wav_layer : ogg_layer;
            samples = try_decode_music_path(first, rate, frames);
            if (!samples && second_layer >= 0)
                samples = try_decode_music_path(second, rate, frames);
        }
    }
    free(wav);
    free(ogg);
    return samples;
}

/* ---- models ---- */
static bool is_pow2(int v) { return v > 0 && (v & (v - 1)) == 0; }

static uint32_t log2_pow2(int v)
{
    uint32_t r = 0;
    while ((1 << r) < v)
        ++r;
    return r;
}

static bool load_rgba16_png(const char *path, int *out_w, int *out_h, uint8_t **out_texels, size_t *out_size)
{
    size_t size = 0;
    void *bytes = Mods_Read(path, model_tex_limit, &size);
    if (!bytes || !size) {
        free(bytes);
        return false;
    }
    int width = 0, height = 0;
    uint8_t *rgba = decode_png(bytes, size, &width, &height);
    free(bytes);
    if (!rgba)
        return false;
    if (width > model_max_tex_dim || height > model_max_tex_dim || !is_pow2(width) || !is_pow2(height) ||
        width * height > model_max_texels) {
        fprintf(stderr, "mods: invalid model texture %s (%dx%d, require power of two up to 2048 texels)\n", path,
                width, height);
        free(rgba);
        return false;
    }
    const size_t texels_size = (size_t)width * (size_t)height * 2;
    uint8_t *texels = malloc(texels_size);
    if (!texels) {
        free(rgba);
        return false;
    }
    for (size_t i = 0; i < (size_t)width * (size_t)height; ++i) {
        const uint8_t *pixel = rgba + i * 4u;
        const uint16_t packed = (uint16_t)(((pixel[0] >> 3) << 11) | ((pixel[1] >> 3) << 6) | ((pixel[2] >> 3) << 1) |
                                           (pixel[3] >= 128 ? 1u : 0u));
        texels[i * 2u] = (uint8_t)(packed >> 8);
        texels[i * 2u + 1u] = (uint8_t)(packed & 0xFF);
    }
    free(rgba);
    free(*out_texels);
    *out_texels = texels;
    *out_size = texels_size;
    *out_w = width;
    *out_h = height;
    return true;
}

static Vec3 rotate_xyz(Vec3 p, Vec3 deg)
{
    const float kDegToRad = 3.14159265358979323846f / 180.f;
    if (deg.x != 0.f) {
        const float r = deg.x * kDegToRad, c = cosf(r), s = sinf(r);
        p = (Vec3){p.x, p.y * c - p.z * s, p.y * s + p.z * c};
    }
    if (deg.y != 0.f) {
        const float r = deg.y * kDegToRad, c = cosf(r), s = sinf(r);
        p = (Vec3){p.x * c + p.z * s, p.y, -p.x * s + p.z * c};
    }
    if (deg.z != 0.f) {
        const float r = deg.z * kDegToRad, c = cosf(r), s = sinf(r);
        p = (Vec3){p.x * c - p.y * s, p.x * s + p.y * c, p.z};
    }
    return p;
}

static Vec3 normalize_vec(Vec3 v)
{
    const float len = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    if (!(len > 1e-6f) || !isfinite(len))
        return (Vec3){0.f, 1.f, 0.f};
    return (Vec3){v.x / len, v.y / len, v.z / len};
}

static Vec3 cross_vec(Vec3 a, Vec3 b)
{
    return (Vec3){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

static float MinF(float a, float b) { return b < a ? b : a; }
static float MaxF(float a, float b) { return a < b ? b : a; }

/* A number as a float, converted straight from its stored kind. */
static float JsonFloat(const Com_Json *value)
{
    switch (Com_JsonType(value)) {
    case COM_JSON_INTEGER: return (float)Com_JsonGetInteger(value);
    case COM_JSON_UNSIGNED: return (float)(unsigned long long)Com_JsonGetInteger(value);
    default: return (float)Com_JsonGetNumber(value);
    }
}

static bool parse_vec3_json(const Com_Json *j, Vec3 *out)
{
    if (!Com_JsonIsArray(j) || Com_JsonSize(j) != 3)
        return false;
    for (size_t i = 0; i < 3; ++i)
        if (!Com_JsonIsNumber(Com_JsonAt(j, i)))
            return false;
    const Vec3 v = {JsonFloat(Com_JsonAt(j, 0)), JsonFloat(Com_JsonAt(j, 1)), JsonFloat(Com_JsonAt(j, 2))};
    if (!isfinite(v.x) || !isfinite(v.y) || !isfinite(v.z))
        return false;
    *out = v;
    return true;
}

/* A growing array of fixed size elements. */
typedef struct {
    void *items;
    size_t count, capacity;
} List;

static void *Push(List *list, size_t size)
{
    if (list->count == list->capacity) {
        const size_t grown = list->capacity ? list->capacity * 2 : 64;
        void *bigger = realloc(list->items, grown * size);
        if (!bigger)
            return NULL;
        list->items = bigger;
        list->capacity = grown;
    }
    return (char *)list->items + list->count++ * size;
}

typedef struct {
    uint8_t bone;
    ModModelVertex v[3];
} RawTri;

typedef struct {
    List tris;
} Mesh;

static void FreeMesh(Mesh *mesh) { free(mesh->tris.items); }

/* ---- glTF binary models (model.glb) ---- */
enum {
    glb_magic = 0x46546C67u, /* "glTF" */
    glb_chunk_json = 0x4E4F534Au,
    glb_chunk_bin = 0x004E4942u,
    glb_json_limit = 256 * 1024,
    gl_unsigned_byte = 5121,
    gl_unsigned_short = 5123,
    gl_unsigned_int = 5125,
    gl_float = 5126,
    gl_triangles = 4
};

typedef struct {
    const uint8_t *data;
    size_t count, stride;
    unsigned component;
} Accessor;

static uint32_t Le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static float LeFloat(const uint8_t *p)
{
    const uint32_t bits = Le32(p);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static bool JsonUnsigned(const Com_Json *value, uint32_t *out)
{
    if (!Com_JsonIsInteger(value))
        return false;
    const long long number = Com_JsonGetInteger(value);
    if (number < 0 || number > (long long)UINT32_MAX)
        return false;
    *out = (uint32_t)number;
    return true;
}

/* An optional unsigned member: false only when it is present and not an unsigned number. */
static bool JsonOptional(const Com_Json *object, const char *key, uint32_t *out)
{
    return !Com_JsonContains(object, key) || JsonUnsigned(Com_JsonMember(object, key), out);
}

static size_t ComponentBytes(unsigned component)
{
    switch (component) {
    case gl_unsigned_byte: return 1;
    case gl_unsigned_short: return 2;
    case gl_unsigned_int:
    case gl_float: return 4;
    default: return 0;
    }
}

/* The accessor a primitive names, bounded by its buffer view and by the BIN chunk. width 1 is an index list. */
static bool AccessorOf(const Com_Json *root, const uint8_t *bin, size_t bin_size, uint32_t index, unsigned width,
                       Accessor *out)
{
    const Com_Json *accessor = Com_JsonAt(Com_JsonMember(root, "accessors"), index);
    if (!Com_JsonIsObject(accessor) || Com_JsonContains(accessor, "sparse"))
        return false;
    size_t type_length;
    const char *type = Com_JsonGetString(Com_JsonMember(accessor, "type"), &type_length);
    const char *wanted = width == 1 ? "SCALAR" : width == 2 ? "VEC2" : "VEC3";
    uint32_t view_index, component, count, offset = 0;
    if (!type || strcmp(type, wanted) || !JsonUnsigned(Com_JsonMember(accessor, "bufferView"), &view_index) ||
        !JsonUnsigned(Com_JsonMember(accessor, "componentType"), &component) ||
        !JsonUnsigned(Com_JsonMember(accessor, "count"), &count) || !JsonOptional(accessor, "byteOffset", &offset) ||
        !count)
        return false;
    const bool index_type = component == gl_unsigned_byte || component == gl_unsigned_short ||
                            component == gl_unsigned_int;
    if (width == 1 ? !index_type : component != gl_float)
        return false;
    const Com_Json *view = Com_JsonAt(Com_JsonMember(root, "bufferViews"), view_index);
    uint32_t buffer = 0, view_offset = 0, view_length = 0, view_stride = 0;
    if (!Com_JsonIsObject(view) || !JsonUnsigned(Com_JsonMember(view, "byteLength"), &view_length) ||
        !JsonOptional(view, "buffer", &buffer) || buffer != 0 || !JsonOptional(view, "byteOffset", &view_offset) ||
        !JsonOptional(view, "byteStride", &view_stride))
        return false;
    const uint64_t element = (uint64_t)ComponentBytes(component) * width;
    const uint64_t stride = view_stride ? view_stride : element;
    const uint64_t span = (uint64_t)(count - 1u) * stride + element;
    if (stride < element || (uint64_t)offset + span > view_length || (uint64_t)view_offset + view_length > bin_size)
        return false;
    out->data = bin + view_offset + offset;
    out->count = count;
    out->stride = (size_t)stride;
    out->component = component;
    return true;
}

static float AccessorFloat(const Accessor *a, size_t i, unsigned k) { return LeFloat(a->data + i * a->stride + k * 4u); }

static size_t AccessorIndex(const Accessor *a, size_t i)
{
    const uint8_t *p = a->data + i * a->stride;
    if (a->component == gl_unsigned_byte)
        return p[0];
    return a->component == gl_unsigned_short ? (size_t)((unsigned)p[0] | (unsigned)p[1] << 8) : Le32(p);
}

static bool FiniteVec3(Vec3 v) { return isfinite(v.x) && isfinite(v.y) && isfinite(v.z); }

/* One triangle list of a mesh. glTF has v down the picture, the display lists here have it up. */
static bool AddPrimitive(Mesh *mesh, const Com_Json *root, const uint8_t *bin, size_t bin_size, const Com_Json *primitive,
                         uint8_t bone, const char *path)
{
    uint32_t mode = gl_triangles, index = 0;
    const Com_Json *attributes = Com_JsonMember(primitive, "attributes");
    Accessor position = {0}, normal = {0}, uv = {0}, indices = {0};
    bool has_normal = false, has_uv = false, has_indices = false;
    if (!JsonOptional(primitive, "mode", &mode) || mode != gl_triangles) {
        fprintf(stderr, "mods: %s holds a primitive that is not a triangle list\n", path);
        return false;
    }
    if (!JsonUnsigned(Com_JsonMember(attributes, "POSITION"), &index) ||
        !AccessorOf(root, bin, bin_size, index, 3, &position)) {
        fprintf(stderr, "mods: invalid POSITION accessor in %s\n", path);
        return false;
    }
    if (Com_JsonContains(attributes, "NORMAL")) {
        has_normal = JsonUnsigned(Com_JsonMember(attributes, "NORMAL"), &index) &&
                     AccessorOf(root, bin, bin_size, index, 3, &normal) && normal.count == position.count;
        if (!has_normal) {
            fprintf(stderr, "mods: invalid NORMAL accessor in %s\n", path);
            return false;
        }
    }
    if (Com_JsonContains(attributes, "TEXCOORD_0")) {
        has_uv = JsonUnsigned(Com_JsonMember(attributes, "TEXCOORD_0"), &index) &&
                 AccessorOf(root, bin, bin_size, index, 2, &uv) && uv.count == position.count;
        if (!has_uv) {
            fprintf(stderr, "mods: invalid TEXCOORD_0 accessor in %s\n", path);
            return false;
        }
    }
    if (Com_JsonContains(primitive, "indices")) {
        has_indices = JsonUnsigned(Com_JsonMember(primitive, "indices"), &index) &&
                      AccessorOf(root, bin, bin_size, index, 1, &indices);
        if (!has_indices) {
            fprintf(stderr, "mods: invalid index accessor in %s\n", path);
            return false;
        }
    }
    const size_t corners = has_indices ? indices.count : position.count;
    if (corners % 3u) {
        fprintf(stderr, "mods: %s holds a triangle list that is not a whole number of triangles\n", path);
        return false;
    }
    for (size_t t = 0; t < corners / 3u; ++t) {
        if (mesh->tris.count >= model_max_triangles) {
            fprintf(stderr, "mods: triangle limit exceeded in %s\n", path);
            return false;
        }
        RawTri tri = {0};
        tri.bone = bone;
        for (size_t k = 0; k < 3; ++k) {
            const size_t at = has_indices ? AccessorIndex(&indices, t * 3u + k) : t * 3u + k;
            if (at >= position.count) {
                fprintf(stderr, "mods: out-of-range index in %s\n", path);
                return false;
            }
            ModModelVertex *vertex = &tri.v[k];
            vertex->pos = (Vec3){AccessorFloat(&position, at, 0), AccessorFloat(&position, at, 1),
                                 AccessorFloat(&position, at, 2)};
            vertex->normal = has_normal ? normalize_vec((Vec3){AccessorFloat(&normal, at, 0), AccessorFloat(&normal, at, 1),
                                                                AccessorFloat(&normal, at, 2)})
                                        : (Vec3){0.f, 1.f, 0.f};
            vertex->uv = has_uv ? (Vec2){AccessorFloat(&uv, at, 0), 1.f - AccessorFloat(&uv, at, 1)} : (Vec2){0.f, 0.f};
            if (!FiniteVec3(vertex->pos) || !FiniteVec3(vertex->normal) || !isfinite(vertex->uv.u) ||
                !isfinite(vertex->uv.v)) {
                fprintf(stderr, "mods: invalid vertex in %s\n", path);
                return false;
            }
        }
        if (!has_normal) {
            const Vec3 e1 = {tri.v[1].pos.x - tri.v[0].pos.x, tri.v[1].pos.y - tri.v[0].pos.y, tri.v[1].pos.z - tri.v[0].pos.z};
            const Vec3 e2 = {tri.v[2].pos.x - tri.v[0].pos.x, tri.v[2].pos.y - tri.v[0].pos.y, tri.v[2].pos.z - tri.v[0].pos.z};
            const Vec3 flat = normalize_vec(cross_vec(e1, e2));
            tri.v[0].normal = tri.v[1].normal = tri.v[2].normal = flat;
        }
        RawTri *slot = Push(&mesh->tris, sizeof tri);
        if (!slot)
            return false;
        *slot = tri;
    }
    return true;
}

/* A node named bone_N puts its mesh on bone N. Any other node uses the model's default bone. */
static bool NodeBone(const Com_Json *node, uint8_t fallback, uint8_t *bone, const char *path)
{
    size_t length;
    const char *name = Com_JsonGetString(Com_JsonMember(node, "name"), &length);
    *bone = fallback;
    if (!name || !StartsWith(name, "bone_"))
        return true;
    char *end = NULL;
    const long value = strtol(name + 5, &end, 10);
    if (!end || *end || value < 0 || value > 255) {
        fprintf(stderr, "mods: invalid bone node %s in %s\n", name, path);
        return false;
    }
    *bone = (uint8_t)value;
    return true;
}

static bool AddMesh(Mesh *mesh, const Com_Json *root, const uint8_t *bin, size_t bin_size, uint32_t index, uint8_t bone,
                    const char *path)
{
    const Com_Json *primitives = Com_JsonMember(Com_JsonAt(Com_JsonMember(root, "meshes"), index), "primitives");
    if (!Com_JsonIsArray(primitives) || !Com_JsonSize(primitives)) {
        fprintf(stderr, "mods: mesh %u of %s has no primitives\n", (unsigned)index, path);
        return false;
    }
    for (size_t i = 0; i < Com_JsonSize(primitives); ++i)
        if (!AddPrimitive(mesh, root, bin, bin_size, Com_JsonAt(primitives, i), bone, path))
            return false;
    return true;
}

/* The triangles of a binary glTF file, each on the bone of its node. Node transforms are refused: apply them in the
 * editor, so the mesh in the file is the mesh in the game. */
static bool load_glb(const uint8_t *bytes, size_t size, const char *path, uint8_t default_bone, Mesh *mesh)
{
    if (size < 20 || Le32(bytes) != glb_magic || Le32(bytes + 4) != 2u || Le32(bytes + 8) > size ||
        Le32(bytes + 16) != glb_chunk_json) {
        fprintf(stderr, "mods: %s is not a binary glTF 2 file\n", path);
        return false;
    }
    const size_t total = Le32(bytes + 8), json_length = Le32(bytes + 12);
    if (json_length > glb_json_limit || 20u + json_length > total) {
        fprintf(stderr, "mods: invalid JSON chunk in %s\n", path);
        return false;
    }
    const uint8_t *bin = NULL;
    size_t bin_size = 0;
    const size_t next = 20u + ((json_length + 3u) & ~(size_t)3u);
    if (next + 8u <= total && Le32(bytes + next + 4) == glb_chunk_bin) {
        bin_size = Le32(bytes + next);
        if (bin_size > total - next - 8u) {
            fprintf(stderr, "mods: invalid BIN chunk in %s\n", path);
            return false;
        }
        bin = bytes + next + 8u;
    }
    Com_Json *root = Com_JsonParse((const char *)bytes + 20, json_length);
    if (!Com_JsonIsObject(root)) {
        fprintf(stderr, "mods: invalid glTF JSON in %s\n", path);
        Com_JsonFree(root);
        return false;
    }
    bool ok = true;
    const Com_Json *nodes = Com_JsonMember(root, "nodes");
    if (Com_JsonIsArray(nodes)) {
        for (size_t i = 0; ok && i < Com_JsonSize(nodes); ++i) {
            const Com_Json *node = Com_JsonAt(nodes, i);
            uint32_t mesh_index = 0;
            if (!Com_JsonContains(node, "mesh"))
                continue;
            uint8_t bone = 0;
            if (Com_JsonContains(node, "matrix") || Com_JsonContains(node, "translation") ||
                Com_JsonContains(node, "rotation") || Com_JsonContains(node, "scale")) {
                fprintf(stderr, "mods: node transforms are not supported in %s: apply them in the editor\n", path);
                ok = false;
            } else {
                ok = JsonUnsigned(Com_JsonMember(node, "mesh"), &mesh_index) && NodeBone(node, default_bone, &bone, path) &&
                     AddMesh(mesh, root, bin, bin_size, mesh_index, bone, path);
            }
        }
    } else {
        const Com_Json *meshes = Com_JsonMember(root, "meshes");
        for (size_t i = 0; ok && i < Com_JsonSize(meshes); ++i)
            ok = AddMesh(mesh, root, bin, bin_size, (uint32_t)i, default_bone, path);
    }
    Com_JsonFree(root);
    return ok;
}

/* model.json beside model.glb. False when it is present and not valid. */
static bool read_model_json(const char *dir, ModModel *model, uint8_t *default_bone, char **explicit_texture)
{
    char *json_path = Concat(dir, "/model.json", (const char *)NULL);
    if (!json_path)
        return false;
    if (Com_FsLocate(&search, json_path) < 0) {
        free(json_path);
        return true;
    }
    size_t jsize = 0;
    void *jbytes = Mods_Read(json_path, model_json_limit, &jsize);
    if (!jbytes || !jsize) {
        fprintf(stderr, "mods: malformed model metadata %s\n", json_path);
        free(jbytes);
        free(json_path);
        return false;
    }
    Com_Json *info = Com_JsonParse(jbytes, jsize);
    free(jbytes);
    if (!Com_JsonIsObject(info)) {
        fprintf(stderr, "mods: invalid JSON in %s\n", json_path);
        Com_JsonFree(info);
        free(json_path);
        return false;
    }
    free(json_path);
    bool ok = true;
    const Com_Json *scale = Com_JsonMember(info, "scale");
    if (scale) {
        if (Com_JsonIsNumber(scale)) {
            const float s = JsonFloat(scale);
            ok = isfinite(s) && s > 0.f;
            if (ok)
                model->scale = (Vec3){s, s, s};
        } else if (parse_vec3_json(scale, &model->scale)) {
            ok = model->scale.x > 0.f && model->scale.y > 0.f && model->scale.z > 0.f;
        } else {
            ok = false;
        }
    }
    const Com_Json *offset = Com_JsonMember(info, "offset");
    if (ok && offset && !parse_vec3_json(offset, &model->offset))
        ok = false;
    const Com_Json *rotation = Com_JsonMember(info, "rotation");
    if (ok && rotation && !parse_vec3_json(rotation, &model->rotation))
        ok = false;
    const Com_Json *fit = Com_JsonMember(info, "fit_bounds");
    if (ok && fit) {
        ok = Com_JsonIsBool(fit);
        model->fit_bounds = Com_JsonGetBool(fit);
    }
    const Com_Json *sided = Com_JsonMember(info, "double_sided");
    if (ok && sided) {
        ok = Com_JsonIsBool(sided);
        model->double_sided = Com_JsonGetBool(sided);
    }
    const Com_Json *bone = Com_JsonMember(info, "bone");
    if (ok && bone) {
        const int b = (int)Com_JsonGetInteger(bone);
        ok = Com_JsonIsInteger(bone) && b >= 0 && b <= 255;
        if (ok)
            *default_bone = (uint8_t)b;
    }
    const Com_Json *c = Com_JsonMember(info, "color");
    if (ok && c) {
        ok = Com_JsonIsArray(c) && (Com_JsonSize(c) == 3 || Com_JsonSize(c) == 4);
        for (size_t i = 0; ok && i < Com_JsonSize(c); ++i) {
            const Com_Json *channel = Com_JsonAt(c, i);
            const int v = (int)Com_JsonGetInteger(channel);
            ok = Com_JsonIsInteger(channel) && v >= 0 && v <= 255;
            if (ok)
                model->color[i] = (uint8_t)v;
        }
        if (ok && Com_JsonSize(c) == 3)
            model->color[3] = 255;
    }
    const Com_Json *texture = Com_JsonMember(info, "texture");
    if (ok && texture) {
        size_t length;
        const char *text = Com_JsonGetString(texture, &length);
        ok = text && safe_relpath(text, length);
        if (ok) {
            *explicit_texture = Copy(text);
            ok = *explicit_texture != NULL;
        }
    }
    Com_JsonFree(info);
    return ok;
}

static bool load_texture(const char *dir, const char *glb_path, const char *explicit_texture, ModModel *model)
{
    if (explicit_texture && *explicit_texture) {
        char *tex_path = Concat(dir, "/", explicit_texture, (const char *)NULL);
        if (tex_path && Com_FsLocate(&search, tex_path) < 0) {
            free(tex_path);
            tex_path = Concat("Textures/", explicit_texture, (const char *)NULL);
        }
        const bool loaded =
            tex_path && load_rgba16_png(tex_path, &model->tex_w, &model->tex_h, &model->tex_rgba16, &model->tex_size);
        free(tex_path);
        if (!loaded)
            fprintf(stderr, "mods: rejecting %s due to missing or invalid texture %s\n", glb_path, explicit_texture);
        return loaded;
    }
    char *auto_tex = Concat(dir, "/texture.png", (const char *)NULL);
    bool loaded = auto_tex != NULL;
    if (auto_tex && Com_FsLocate(&search, auto_tex) >= 0 &&
        !load_rgba16_png(auto_tex, &model->tex_w, &model->tex_h, &model->tex_rgba16, &model->tex_size)) {
        fprintf(stderr, "mods: rejecting %s due to invalid texture %s\n", glb_path, auto_tex);
        loaded = false;
    }
    free(auto_tex);
    return loaded;
}

/* The triangles placed, bounded, ordered by bone (keeping their order within a bone) and cut into batches. */
static bool build_model(Mesh *mesh, const char *glb_path, ModModel *model)
{
    if (!mesh->tris.count) {
        fprintf(stderr, "mods: empty mesh in %s\n", glb_path);
        return false;
    }
    RawTri *tris = mesh->tris.items;
    const size_t tri_count = mesh->tris.count;
    Vec3 min_b = {1e30f, 1e30f, 1e30f}, max_b = {-1e30f, -1e30f, -1e30f};
    for (size_t i = 0; i < tri_count; ++i) {
        RawTri *t = &tris[i];
        if (model->max_bone < t->bone)
            model->max_bone = t->bone;
        for (int k = 0; k < 3; ++k) {
            Vec3 p = rotate_xyz(t->v[k].pos, model->rotation);
            if (!model->fit_bounds) {
                p = (Vec3){p.x * model->scale.x + model->offset.x, p.y * model->scale.y + model->offset.y,
                           p.z * model->scale.z + model->offset.z};
                if (!isfinite(p.x) || !isfinite(p.y) || !isfinite(p.z) || fabsf(p.x) > 32760.f ||
                    fabsf(p.y) > 32760.f || fabsf(p.z) > 32760.f) {
                    fprintf(stderr, "mods: vertex coordinates out of range in %s\n", glb_path);
                    return false;
                }
            }
            t->v[k].pos = p;
            t->v[k].normal = normalize_vec(rotate_xyz(t->v[k].normal, model->rotation));
            min_b.x = MinF(min_b.x, p.x);
            max_b.x = MaxF(max_b.x, p.x);
            min_b.y = MinF(min_b.y, p.y);
            max_b.y = MaxF(max_b.y, p.y);
            min_b.z = MinF(min_b.z, p.z);
            max_b.z = MaxF(max_b.z, p.z);
        }
    }
    const float ext_x = max_b.x - min_b.x, ext_y = max_b.y - min_b.y, ext_z = max_b.z - min_b.z;
    if (!(ext_x > 1e-6f || ext_y > 1e-6f || ext_z > 1e-6f)) {
        fprintf(stderr, "mods: zero-extent mesh in %s\n", glb_path);
        return false;
    }
    model->min_bound = min_b;
    model->max_bound = max_b;

    /* a stable counting sort by bone */
    RawTri *sorted = malloc(tri_count * sizeof *sorted);
    ModModelBatch *batches = calloc(tri_count, sizeof *batches); /* at least one triangle a batch */
    if (!sorted || !batches) {
        free(sorted);
        free(batches);
        return false;
    }
    size_t starts[257] = {0};
    for (size_t i = 0; i < tri_count; ++i)
        ++starts[tris[i].bone + 1];
    for (int b = 0; b < 256; ++b)
        starts[b + 1] += starts[b];
    for (size_t i = 0; i < tri_count; ++i)
        sorted[starts[tris[i].bone]++] = tris[i];

    size_t batch_count = 0;
    for (size_t i = 0; i < tri_count;) {
        ModModelBatch *batch = &batches[batch_count++];
        batch->bone = sorted[i].bone;
        while (i < tri_count && sorted[i].bone == batch->bone && batch->count + 3 <= batch_vertices) {
            for (int k = 0; k < 3; ++k)
                batch->vertices[batch->count++] = sorted[i].v[k];
            ++i;
        }
        model->total_vertices += batch->count;
        model->total_triangles += batch->count / 3;
        if (model->total_vertices > model_max_vertices) {
            fprintf(stderr, "mods: expanded vertex limit exceeded in %s\n", glb_path);
            free(sorted);
            free(batches);
            return false;
        }
    }
    free(sorted);
    model->batches = batches;
    model->batch_count = batch_count;
    return true;
}

static ModModel *load_mod_model(const char *dir)
{
    char *glb_path = Concat(dir, "/model.glb", (const char *)NULL);
    if (!glb_path)
        return NULL;
    size_t glb_size = 0;
    char *glb_bytes = Mods_Read(glb_path, model_glb_limit, &glb_size);
    ModModel *model = glb_bytes && glb_size ? calloc(1, sizeof *model) : NULL;
    if (!model) {
        free(glb_bytes);
        free(glb_path);
        return NULL;
    }
    model->source_path = glb_path;
    model->color[0] = model->color[1] = model->color[2] = model->color[3] = 255;
    model->scale = (Vec3){1.f, 1.f, 1.f};
    uint8_t default_bone = 0;
    char *explicit_texture = NULL;
    bool ok = read_model_json(dir, model, &default_bone, &explicit_texture) &&
              load_texture(dir, glb_path, explicit_texture, model);
    free(explicit_texture);

    Mesh mesh = {0};
    ok = ok && load_glb((const uint8_t *)glb_bytes, glb_size, glb_path, default_bone, &mesh);
    ok = ok && build_model(&mesh, glb_path, model);
    FreeMesh(&mesh);
    free(glb_bytes);
    if (!ok) {
        FreeModel(model);
        return NULL;
    }
    return model;
}

static const ModModel *find_model_override(uint32_t rom_offset)
{
    const Range *range = Below(&model_overrides, rom_offset);
    return range && rom_offset >= range->start && rom_offset < range->end ? range->model : NULL;
}

static uint32_t align8(uint32_t v) { return (v + 7u) & ~7u; }

static uint32_t model_dl_command_count(const ModModel *m, int extra)
{
    uint32_t cmds = 0;
    if (m->tex_size)
        cmds += 11; /* texture load + LUT off + combine */
    uint32_t prev_bone = UINT32_MAX;
    for (size_t i = 0; i < m->batch_count; ++i) {
        const ModModelBatch *b = &m->batches[i];
        if (extra && b->bone != prev_bone) {
            ++cmds; /* gSPMatrix */
            prev_bone = b->bone;
        }
        ++cmds; /* gSPVertex */
        const uint32_t tri_count = b->count / 3;
        cmds += (tri_count + 1) / 2; /* gSP2Triangles + optional gSP1Triangle */
    }
    if (m->tex_size)
        cmds += 3; /* pipe sync + texture off + restore combine */
    ++cmds;        /* gSPEndDisplayList */
    return cmds;
}

static uint32_t cc_w0(uint32_t a0, uint32_t c0, uint32_t aa0, uint32_t ac0, uint32_t a1, uint32_t c1)
{
    return (0xFCu << 24) | ((a0 & 15u) << 20) | ((c0 & 31u) << 15) | ((aa0 & 7u) << 12) | ((ac0 & 7u) << 9) |
           ((a1 & 15u) << 5) | (c1 & 31u);
}

static uint32_t cc_w1(uint32_t b0, uint32_t b1, uint32_t aa1, uint32_t ac1, uint32_t d0, uint32_t ab0, uint32_t ad0,
                      uint32_t d1, uint32_t ab1, uint32_t ad1)
{
    return ((b0 & 15u) << 28) | ((b1 & 15u) << 24) | ((aa1 & 7u) << 21) | ((ac1 & 7u) << 18) | ((d0 & 7u) << 15) |
           ((ab0 & 7u) << 12) | ((ad0 & 7u) << 9) | ((d1 & 7u) << 6) | ((ab1 & 7u) << 3) | (ad1 & 7u);
}

/* The folder mod.json maps a model id to, or NULL. */
static const char *manifest_model_dir(const char *id)
{
    const Com_Json *models = Com_JsonMember(active_manifest, "models");
    if (!Com_JsonIsObject(models))
        return NULL;
    static const char *const categories[] = {"weapons", "characters"};
    for (size_t i = 0; i < COUNT(categories); ++i) {
        const Com_Json *cat = Com_JsonMember(models, categories[i]);
        if (!Com_JsonIsObject(cat))
            continue;
        const char *dir = SafeString(Com_JsonMember(cat, id));
        if (dir)
            return dir; /* an unsafe weapons entry falls through to the characters entry */
    }
    return NULL;
}

static bool register_model(const char *dir, uint32_t offset, uint32_t bytes)
{
    ModModel *model = load_mod_model(dir);
    if (!model)
        return false;
    Range *slot = Slot(&model_overrides, offset);
    if (!slot) {
        FreeModel(model);
        return false;
    }
    slot->end = offset + bytes;
    slot->model = model;
    return true;
}

static bool try_register_glb_model(const char *id, uint32_t offset, uint32_t bytes)
{
    const char *dir = manifest_model_dir(id);
    if (dir && *dir) {
        char *glb = Concat(dir, "/model.glb", (const char *)NULL);
        const bool located = glb && Com_FsLocate(&search, glb) >= 0;
        free(glb);
        if (located)
            return register_model(dir, offset, bytes);
    }
    char *weapon_dir = Concat("models/weapons/", id, (const char *)NULL);
    char *char_dir = Concat("models/characters/", id, (const char *)NULL);
    char *weapon_glb = Concat("models/weapons/", id, "/model.glb", (const char *)NULL);
    char *char_glb = Concat("models/characters/", id, "/model.glb", (const char *)NULL);
    bool registered = false;
    if (weapon_dir && char_dir && weapon_glb && char_glb) {
        const long w_layer = Com_FsLocate(&search, weapon_glb);
        const long c_layer = Com_FsLocate(&search, char_glb);
        if (w_layer >= 0 || c_layer >= 0)
            registered = register_model(w_layer >= 0 && (c_layer < 0 || w_layer <= c_layer) ? weapon_dir : char_dir,
                                        offset, bytes);
    }
    free(weapon_dir);
    free(char_dir);
    free(weapon_glb);
    free(char_glb);
    return registered;
}

static void ClearMount(void)
{
    Com_FsSearchFree(&search);
    ClearRanges(&cart_assets);
    ClearRanges(&model_overrides);
    ClearRanges(&cart_model_ranges);
    Com_JsonFree(active_manifest);
    active_manifest = NULL;
    crosshair = (ModCrosshair){0};
    free(reticle);
    reticle = NULL;
}

void Mods_SetTrace(bool on) { atomic_store_explicit(&tracing, on, memory_order_relaxed); }
bool Mods_Tracing(void) { return atomic_load_explicit(&tracing, memory_order_relaxed); }

static bool AddChoice(char *id, char *name)
{
    if (id && name && choice_count == choice_capacity) {
        const size_t grown = choice_capacity ? choice_capacity * 2 : 8;
        Mod *bigger = realloc(choices, grown * sizeof *bigger);
        if (bigger) {
            choices = bigger;
            choice_capacity = grown;
        }
    }
    if (!id || !name || choice_count == choice_capacity) {
        free(id);
        free(name);
        return false;
    }
    choices[choice_count++] = (Mod){id, name};
    return true;
}

static int ById(const void *a, const void *b) { return strcmp(((const Mod *)a)->id, ((const Mod *)b)->id); }

void Mods_Open(const char *user, const char *fs_game, ModSave save)
{
    Mods_Close();
    user_dir = Copy(user);
    save_choice = save;
    AddChoice(Copy(""), Copy("Vanilla"));
    char *mods = user_dir ? Com_JsonJoin(user_dir, COM_FS_MODS) : NULL;
    DIR *listing = mods ? opendir(mods) : NULL;
    for (struct dirent *entry; listing && (entry = readdir(listing)) != NULL;) {
        const char *id = entry->d_name;
        if (!strcmp(id, ".") || !strcmp(id, "..") || !Com_FsValidGame(id))
            continue;
        char *path = Com_JsonJoin(mods, id);
        struct stat status;
        if (path && stat(path, &status) == 0 && S_ISDIR(status.st_mode))
            AddChoice(Copy(id), display_name(path, id));
        free(path);
    }
    if (listing)
        closedir(listing);
    free(mods);
    if (choice_count > 1)
        qsort(choices + 1, choice_count - 1, sizeof *choices, ById);
    for (int i = 1; fs_game && i < Mods_Count(); ++i) {
        if (!strcmp(choices[i].id, fs_game)) {
            atomic_store(&selected, i);
            free(active_game);
            active_game = Copy(fs_game);
            break;
        }
    }
}

void Mods_Mount(const char *base)
{
    ClearMount();
    if (Com_FsSearchInitBase(&search, user_dir ? user_dir : "", active_game ? active_game : "", base)) {
        active_manifest = mod_metadata(&search);
        load_crosshair();
    }
}

void Mods_Close(void)
{
    ClearMount();
    for (size_t i = 0; i < choice_count; ++i) {
        free(choices[i].id);
        free(choices[i].name);
    }
    free(choices);
    choices = NULL;
    choice_count = choice_capacity = 0;
    free(active_game);
    active_game = NULL;
    free(user_dir);
    user_dir = NULL;
    atomic_store(&selected, 0);
    atomic_store(&pending, -1);
    save_choice = NULL;
}

int Mods_Count(void) { return choice_count > 1 ? (int)choice_count : 1; }
const char *Mods_Name(int index) { return index ? choices[index].name : "Vanilla"; }
int Mods_Current(void) { return atomic_load(&selected); }

bool Mods_Saving(void) { return atomic_load(&pending) >= 0; }

void Mods_Select(int index)
{
    int idle = -1;
    if (!save_choice || index < 0 || index >= Mods_Count() || index == atomic_load(&selected) ||
        !atomic_compare_exchange_strong(&pending, &idle, index))
        return;
    if (!SDL_RunOnMainThread(save_pending, NULL, false))
        atomic_store(&pending, -1);
}

void Mods_Follow(const char *fs_game)
{
    int index = 0;
    for (int i = 1; fs_game && fs_game[0] && i < Mods_Count(); ++i)
        if (!strcmp(choices[i].id, fs_game))
            index = i;
    atomic_store(&selected, index);
}

void *Mods_Read(const char *name, size_t maximum, size_t *size) { return Com_FsReadAll(&search, name, maximum, size); }

static bool Digits(const char *id) { return *id && strspn(id, "0123456789") == strlen(id); }

bool Mods_AddCartAsset(const char *label, uint32_t offset, uint32_t bytes, ModCartFit fits, void *context)
{
    const char *id;
    char *name;
    if (!strncmp(label, "level.", 6)) {
        id = label + 6;
        name = Concat("levels/", id, "/arena.bin", (const char *)NULL);
    } else if (!strncmp(label, "model.", 6)) {
        id = label + 6;
        if (!Digits(id))
            return true;
        Range *range = Slot(&cart_model_ranges, offset);
        if (range) {
            range->end = offset + bytes;
            range->id = Copy(id);
        }
        try_register_glb_model(id, offset, bytes);
        name = Concat("characters/", id, "/model.bin", (const char *)NULL);
        char *weapon = Concat("weapons/", id, "/model.bin", (const char *)NULL);
        if (name && weapon) {
            const long character_layer = Com_FsLocate(&search, name);
            const long weapon_layer = Com_FsLocate(&search, weapon);
            if (weapon_layer >= 0 && (character_layer < 0 || weapon_layer < character_layer)) {
                free(name);
                name = weapon;
                weapon = NULL;
            }
        }
        free(weapon);
    } else {
        return true;
    }
    if (!Digits(id) || !name) {
        free(name);
        return true;
    }
    size_t size;
    void *data = Mods_Read(name, bytes, &size);
    bool kept = true;
    if (!data || size != bytes) {
        if (Com_FsLocate(&search, name) >= 0) {
            fprintf(stderr, "mods: %s requires %u cartridge bytes\n", name, bytes);
            kept = false;
        }
    } else if (fits && !fits(data, (uint32_t)size, context)) {
        fprintf(stderr, "mods: %s does not match its cartridge layout and is not used\n", name);
        kept = false;
    } else {
        Range *slot = Slot(&cart_assets, offset);
        if (slot) {
            slot->bytes = data;
            slot->size = size;
            data = NULL;
        }
    }
    free(data);
    free(name);
    return kept;
}

void Mods_ApplyCartAssets(uint32_t offset, void *out, uint32_t bytes)
{
    if (!bytes || !cart_assets.count)
        return;
    const uint64_t end = (uint64_t)offset + bytes;
    const Range *below = Below(&cart_assets, offset);
    for (size_t i = below ? (size_t)(below - cart_assets.items) : 0;
         i < cart_assets.count && cart_assets.items[i].start < end; ++i) {
        const Range *asset = &cart_assets.items[i];
        const uint64_t first = offset > asset->start ? offset : asset->start;
        const uint64_t asset_end = (uint64_t)asset->start + asset->size;
        const uint64_t last = end < asset_end ? end : asset_end;
        if (last > first)
            memcpy((uint8_t *)out + (first - offset), asset->bytes + (first - asset->start), (size_t)(last - first));
    }
}

ModCrosshair Mods_Crosshair(void) { return crosshair; }

ModCrosshairPlace Mods_CrosshairPlace(bool menu_up, float px, float py, float pw, float ph)
{
    if (menu_up)
        return (ModCrosshairPlace){false, 0.f, 0.f};
    if (!(pw > 0.f) || !(ph > 0.f))
        return (ModCrosshairPlace){true, 0.f, 0.f};
    return (ModCrosshairPlace){true, 2.f * (px + pw / 2.f) - 1.f, 1.f - 2.f * (py + ph / 2.f)};
}

/* The frontend tracks a mod may call by name, one line each, keyed on the game's own track ids. A track with a
 * fallback plays that alias's file when it has none of its own. */
typedef struct {
    unsigned first, count;
    const char *name, *fallback;
} MusicAlias;
static const MusicAlias music_aliases[] = {
    {MUSIC_TRACK_TITLE, 1, "title", "menu"},
    {MUSIC_TRACK_MENU, 1, "menu", NULL},
    {MUSIC_TRACK_RESULTS_FIRST, MUSIC_TRACK_RESULTS_COUNT, "results", NULL},
};

static const MusicAlias *music_alias_of(unsigned id)
{
    for (size_t i = 0; i < COUNT(music_aliases); ++i)
        if (id >= music_aliases[i].first && id - music_aliases[i].first < music_aliases[i].count)
            return &music_aliases[i];
    return NULL;
}

const char *Mods_MusicAlias(unsigned id)
{
    const MusicAlias *alias = music_alias_of(id);
    return alias ? alias->name : NULL;
}

/* The mod.json "music" entry for key, decoded, or NULL. */
static float *try_music_key(const Com_Json *music, const char *key, unsigned rate, size_t *frames)
{
    if (!key)
        return NULL;
    const Com_Json *entry = Com_JsonMember(music, key);
    if (!Com_JsonIsString(entry))
        return NULL;
    const char *rel = SafeString(entry);
    if (!rel)
        return NULL;
    char *path = StartsWith(rel, "music/") ? Copy(rel) : Concat("music/", rel, (const char *)NULL);
    float *samples = path ? try_decode_music_path(path, rate, frames) : NULL;
    free(path);
    return samples;
}

float *Mods_LoadMusic(unsigned id, unsigned rate, size_t *frames)
{
    *frames = 0;
    if (!rate || rate > INT_MAX || search.count == 0)
        return NULL;

    char id_str[16];
    snprintf(id_str, sizeof id_str, "%u", id);
    const MusicAlias *entry = music_alias_of(id);
    const char *alias = entry ? entry->name : NULL;
    const char *fallback = entry ? entry->fallback : NULL;
    float *samples;

    /* 1. Optional mod.json "music" mapping (exact ID first, then named alias). */
    const Com_Json *music = Com_JsonMember(active_manifest, "music");
    if (Com_JsonIsObject(music)) {
        if ((samples = try_music_key(music, id_str, rate, frames)) != NULL ||
            (samples = try_music_key(music, alias, rate, frames)) != NULL ||
            (samples = try_music_key(music, fallback, rate, frames)) != NULL)
            return samples;
    }

    /* 2. Direct track ID file: music/<id>.wav or music/<id>.ogg. */
    char stem[64];
    snprintf(stem, sizeof stem, "music/%s", id_str);
    if ((samples = try_decode_music_stem(stem, rate, frames)) != NULL)
        return samples;

    /* 3. Frontend/menu track alias: music/title, music/menu, music/results. */
    if (alias) {
        snprintf(stem, sizeof stem, "music/%s", alias);
        if ((samples = try_decode_music_stem(stem, rate, frames)) != NULL)
            return samples;
        if (fallback) {
            snprintf(stem, sizeof stem, "music/%s", fallback);
            if ((samples = try_decode_music_stem(stem, rate, frames)) != NULL)
                return samples;
        }
    }
    return NULL;
}

void Mods_FreeMusic(float *samples) { SDL_free(samples); }

uint32_t Mods_ModelOverrideSize(uint32_t rom_offset, int extra, int sentinel, uint32_t len1, uint32_t len3,
                                uint32_t len4, uint32_t len5, uint32_t bone_count)
{
    if (Mods_Tracing() && cart_model_ranges.count) {
        const Range *range = Below(&cart_model_ranges, rom_offset);
        if (range && rom_offset >= range->start && rom_offset < range->end)
            fprintf(stderr, "mods-trace: expand model.%s rom=0x%x extra=%d bones=%u\n", range->id ? range->id : "",
                    rom_offset, extra, bone_count);
    }
    const ModModel *m = find_model_override(rom_offset);
    if (!m)
        return 0;
    if (extra && bone_count > 0 && m->max_bone >= bone_count) {
        fprintf(stderr, "mods: %s references bone %u outside skeleton (%u bones), falling back\n", m->source_path,
                (unsigned)m->max_bone, bone_count);
        return 0;
    }
    const uint32_t parts = extra ? 6u : (sentinel ? 4u : 3u);
    uint32_t size = (parts * 4u + 15u) & ~7u;
    const uint32_t sec0_vtx = 8u + m->total_vertices * (uint32_t)sizeof(Pack_Vtx);
    const uint32_t sec0_len =
        !m->tex_size ? align8(sec0_vtx) : align8(align8(sec0_vtx) + (uint32_t)m->tex_size);
    size += sec0_len;
    size += align8(len1);
    /* Section 2: Pack(1 part) -> Pack(2 sections: 32B MeshMaterial + Gfx display list). */
    const uint32_t dl_bytes = model_dl_command_count(m, extra) * (uint32_t)sizeof(Pack_Gfx);
    const uint32_t part_bytes = 16u + (uint32_t)sizeof(Pack_MeshMaterial) + align8(dl_bytes);
    const uint32_t sec2_len = 16u + part_bytes;
    size += sec2_len;
    if (extra)
        size += align8(len3) + align8(len4) + align8(len5);
    else if (sentinel)
        size += 8u;
    return size;
}

static void write_i32(uint8_t *base, uint32_t off, int32_t val) { memcpy(base + off, &val, 4); }

static int16_t clamp_s16(float f)
{
    if (f < -32760.f)
        return -32760;
    if (f > 32760.f)
        return 32760;
    return (int16_t)lroundf(f);
}

static int8_t clamp_s8(float f)
{
    const long n = lroundf(f * 127.f);
    return (int8_t)(n < -127L ? -127L : 127L < n ? 127L : n);
}

typedef struct {
    uint8_t *at;
} Emitter;

static void emit(Emitter *gfx, uint32_t w0, uint32_t w1)
{
    const Pack_Gfx command = {w0, w1};
    memcpy(gfx->at, &command, sizeof command);
    gfx->at += sizeof command;
}

/* The scale and offset that fit the model to the bounds of the original model's Section 0 vertices. */
static bool fit_transform(const ModModel *m, const void *old_sec0, uint32_t old_len0, Vec3 *fit_scale,
                          Vec3 *fit_offset)
{
    if (!m->fit_bounds || !old_sec0 || old_len0 < 8 + sizeof(Pack_Vtx))
        return false;
    uint32_t old_stride = 0, old_count = 0;
    memcpy(&old_stride, old_sec0, 4);
    memcpy(&old_count, (const uint8_t *)old_sec0 + 4, 4);
    const uint32_t avail = (old_len0 - 8u) / (uint32_t)sizeof(Pack_Vtx);
    const uint32_t count = old_count < avail ? old_count : avail;
    if (old_stride != sizeof(Pack_Vtx) || count == 0)
        return false;
    Vec3 omin = {1e30f, 1e30f, 1e30f}, omax = {-1e30f, -1e30f, -1e30f};
    for (uint32_t i = 0; i < count; ++i) {
        Pack_Vtx ov;
        memcpy(&ov, (const uint8_t *)old_sec0 + 8 + i * sizeof ov, sizeof ov);
        omin.x = MinF(omin.x, (float)ov.ob[0]);
        omax.x = MaxF(omax.x, (float)ov.ob[0]);
        omin.y = MinF(omin.y, (float)ov.ob[1]);
        omax.y = MaxF(omax.y, (float)ov.ob[1]);
        omin.z = MinF(omin.z, (float)ov.ob[2]);
        omax.z = MaxF(omax.z, (float)ov.ob[2]);
    }
    const float oext = MaxF(MaxF(omax.x - omin.x, omax.y - omin.y), omax.z - omin.z);
    const float mext = MaxF(MaxF(m->max_bound.x - m->min_bound.x, m->max_bound.y - m->min_bound.y),
                            m->max_bound.z - m->min_bound.z);
    if (!(oext > 1.f && mext > 1e-6f))
        return false;
    const float s = oext / mext;
    const Vec3 ocenter = {(omin.x + omax.x) * 0.5f, (omin.y + omax.y) * 0.5f, (omin.z + omax.z) * 0.5f};
    const Vec3 mcenter = {(m->min_bound.x + m->max_bound.x) * 0.5f, (m->min_bound.y + m->max_bound.y) * 0.5f,
                          (m->min_bound.z + m->max_bound.z) * 0.5f};
    *fit_scale = (Vec3){s * m->scale.x, s * m->scale.y, s * m->scale.z};
    *fit_offset = (Vec3){ocenter.x - mcenter.x * fit_scale->x + m->offset.x,
                         ocenter.y - mcenter.y * fit_scale->y + m->offset.y,
                         ocenter.z - mcenter.z * fit_scale->z + m->offset.z};
    return true;
}

int Mods_ModelOverrideBuild(uint32_t rom_offset, void *dst, uint32_t dst_size, int extra, int sentinel,
                            const void *old_sec0, uint32_t old_len0, const void *sec1, uint32_t len1,
                            const void *sec3, uint32_t len3, const void *sec4, uint32_t len4, const void *sec5,
                            uint32_t len5, uint32_t bone_count)
{
    const ModModel *m = find_model_override(rom_offset);
    if (!m || !dst)
        return 0;
    const uint32_t required = Mods_ModelOverrideSize(rom_offset, extra, sentinel, len1, len3, len4, len5, bone_count);
    if (!required || dst_size < required)
        return 0;

    memset(dst, 0, required);
    uint8_t *base = dst;

    /* Optional fit_bounds transform from the original model's Section 0 vertices. */
    Vec3 fit_scale = m->scale;
    Vec3 fit_offset = m->offset;
    const bool use_fit = fit_transform(m, old_sec0, old_len0, &fit_scale, &fit_offset);

    const uint32_t parts = extra ? 6u : (sentinel ? 4u : 3u);
    write_i32(base, 0, (int32_t)parts);
    uint32_t offset = (parts * 4u + 15u) & ~7u;

    /* Section 0: vertex header + Vtx array + optional RGBA16 texture. */
    write_i32(base, 4u, (int32_t)offset);
    const uint32_t sec0_start = offset;
    write_i32(base, sec0_start + 0, (int32_t)sizeof(Pack_Vtx));
    write_i32(base, sec0_start + 4, (int32_t)m->total_vertices);

    uint8_t *vtx_out = base + sec0_start + 8u;
    const float u_scale = m->tex_w > 0 ? (float)(m->tex_w << 5) : 0.f;
    const float v_scale = m->tex_h > 0 ? (float)(m->tex_h << 5) : 0.f;
    for (size_t b = 0; b < m->batch_count; ++b) {
        const ModModelBatch *batch = &m->batches[b];
        for (uint32_t i = 0; i < batch->count; ++i) {
            const ModModelVertex *v = &batch->vertices[i];
            Vec3 p = v->pos;
            if (use_fit)
                p = (Vec3){p.x * fit_scale.x + fit_offset.x, p.y * fit_scale.y + fit_offset.y,
                           p.z * fit_scale.z + fit_offset.z};
            Pack_Vtx nv = {0};
            nv.ob[0] = clamp_s16(p.x);
            nv.ob[1] = clamp_s16(p.y);
            nv.ob[2] = clamp_s16(p.z);
            nv.flag = 0;
            nv.tc[0] = clamp_s16(v->uv.u * u_scale);
            nv.tc[1] = clamp_s16((1.f - v->uv.v) * v_scale);
            nv.n[0] = clamp_s8(v->normal.x);
            nv.n[1] = clamp_s8(v->normal.y);
            nv.n[2] = clamp_s8(v->normal.z);
            nv.a = m->color[3];
            memcpy(vtx_out, &nv, sizeof nv);
            vtx_out += sizeof nv;
        }
    }

    const uint32_t sec0_vtx = 8u + m->total_vertices * (uint32_t)sizeof(Pack_Vtx);
    uint32_t tex_rel_offset = 0;
    uint32_t sec0_len = align8(sec0_vtx);
    if (m->tex_size) {
        tex_rel_offset = align8(sec0_vtx);
        memcpy(base + sec0_start + tex_rel_offset, m->tex_rgba16, m->tex_size);
        sec0_len = align8(tex_rel_offset + (uint32_t)m->tex_size);
    }
    offset += sec0_len;

    /* Section 1: copied verbatim. */
    write_i32(base, 8u, (int32_t)offset);
    if (sec1 && len1)
        memcpy(base + offset, sec1, len1);
    offset += align8(len1);

    /* Section 2: Pack of 1 part -> Pack of [MeshMaterial, F3DEX2 Gfx list]. */
    write_i32(base, 12u, (int32_t)offset);
    const uint32_t sec2_start = offset;
    write_i32(base, sec2_start + 0, 1);  /* 1 part */
    write_i32(base, sec2_start + 4, 16); /* part 0 offset */

    const uint32_t part_start = sec2_start + 16u;
    write_i32(base, part_start + 0, 2);                                       /* material + display list */
    write_i32(base, part_start + 4, 16);                                      /* section 0: MeshMaterial */
    write_i32(base, part_start + 8, 16 + (int32_t)sizeof(Pack_MeshMaterial));   /* section 1: Gfx */

    Pack_MeshMaterial mat = {0};
    mat.flags = m->double_sided ? 4 : 0;
    for (int i = 0; i < 4; ++i) {
        mat.primaryColor[i] = m->color[i];
        mat.secondaryColor[i] = 255;
    }
    memcpy(base + part_start + 16u, &mat, sizeof mat);

    uint8_t *const dl_start = base + part_start + 16u + sizeof(Pack_MeshMaterial);
    Emitter gfx = {dl_start};

    if (m->tex_size) {
        const uint32_t w = (uint32_t)m->tex_w;
        const uint32_t h = (uint32_t)m->tex_h;
        const uint32_t masks = log2_pow2(m->tex_w);
        const uint32_t maskt = log2_pow2(m->tex_h);
        const uint32_t line = (w * 2u + 7u) >> 3;
        const uint32_t row_words = (w * 2u) / 8u > 1u ? (w * 2u) / 8u : 1u;
        const uint32_t dxt = (2048u + row_words - 1u) / row_words;
        emit(&gfx, 0xE7000000u, 0u);                                                        /* gDPPipeSync */
        emit(&gfx, 0xD7000002u, 0xFFFFFFFFu);                                               /* gSPTexture ON */
        emit(&gfx, (0xFDu << 24) | (2u << 19), 0x02000000u + tex_rel_offset);               /* gDPSetTextureImage */
        emit(&gfx, (0xF5u << 24) | (2u << 19), (7u << 24) | (maskt << 14) | (masks << 4));  /* gDPSetTile LOADTILE */
        emit(&gfx, 0xE6000000u, 0u);                                                        /* gDPLoadSync */
        emit(&gfx, 0xF3000000u, (7u << 24) | ((w * h - 1u) << 12) | (dxt & 0xFFFu));        /* gDPLoadBlock */
        emit(&gfx, 0xE7000000u, 0u);                                                        /* gDPPipeSync */
        emit(&gfx, (0xF5u << 24) | (2u << 19) | (line << 9), (maskt << 14) | (masks << 4)); /* gDPSetTile RENDERTILE */
        emit(&gfx, 0xF2000000u, (((w - 1u) << 2) << 12) | ((h - 1u) << 2));                 /* gDPSetTileSize */
        emit(&gfx, 0xE3001001u, 0u);                                                        /* gDPSetTextureLUT */
        /* TEXEL0 * SHADE, alpha = PRIMITIVE (2-cycle, matching Geometry_SetCombineMode(13)) */
        emit(&gfx, cc_w0(1, 4, 7, 7, 31, 31), cc_w1(31, 31, 7, 7, 7, 7, 3, 0, 7, 0));
    }

    uint32_t prev_bone = UINT32_MAX;
    uint32_t vtx_offset = 0;
    for (size_t b = 0; b < m->batch_count; ++b) {
        const ModModelBatch *batch = &m->batches[b];
        if (extra && batch->bone != prev_bone) {
            emit(&gfx, 0xDA380003u, 0x01000000u + (uint32_t)batch->bone * 64u);
            prev_bone = batch->bone;
        }
        const uint32_t count = batch->count;
        emit(&gfx, (0x01u << 24) | (count << 12) | (count << 1), 0x02000000u + 8u + vtx_offset * 16u);
        const uint32_t tri_count = count / 3u;
        for (uint32_t t = 0; t < tri_count;) {
            const uint32_t v0 = t * 3u, v1 = v0 + 1u, v2 = v0 + 2u;
            if (t + 1u < tri_count) {
                const uint32_t u0 = (t + 1u) * 3u, u1 = u0 + 1u, u2 = u0 + 2u;
                emit(&gfx, (0x06u << 24) | ((v0 * 2u) << 16) | ((v1 * 2u) << 8) | (v2 * 2u),
                     ((u0 * 2u) << 16) | ((u1 * 2u) << 8) | (u2 * 2u));
                t += 2u;
            } else {
                emit(&gfx, (0x05u << 24) | ((v0 * 2u) << 16) | ((v1 * 2u) << 8) | (v2 * 2u), 0u);
                t += 1u;
            }
        }
        vtx_offset += count;
    }

    if (m->tex_size) {
        emit(&gfx, 0xE7000000u, 0u); /* gDPPipeSync */
        emit(&gfx, 0xD7000000u, 0u); /* gSPTexture OFF */
        /* Restore combine mode 19 (PRIMITIVE * SHADE, PRIMITIVE) so Geometry_SetupMaterial cache stays in sync. */
        emit(&gfx, cc_w0(3, 4, 7, 7, 31, 31), cc_w1(31, 31, 7, 7, 7, 7, 3, 0, 7, 0));
    }
    emit(&gfx, 0xDF000000u, 0u); /* gSPEndDisplayList */

    const uint32_t dl_bytes = (uint32_t)(gfx.at - dl_start);
    const uint32_t part_bytes = 16u + (uint32_t)sizeof(Pack_MeshMaterial) + align8(dl_bytes);
    write_i32(base, part_start + 12, (int32_t)part_bytes);
    const uint32_t sec2_len = 16u + part_bytes;
    write_i32(base, sec2_start + 8, (int32_t)sec2_len);
    offset += sec2_len;
    write_i32(base, 16u, (int32_t)offset);

    if (extra) {
        if (sec3 && len3)
            memcpy(base + offset, sec3, len3);
        offset += align8(len3);
        write_i32(base, 20u, (int32_t)offset);
        if (sec4 && len4)
            memcpy(base + offset, sec4, len4);
        offset += align8(len4);
        write_i32(base, 24u, (int32_t)offset);
        if (sec5 && len5)
            memcpy(base + offset, sec5, len5);
        offset += align8(len5);
        write_i32(base, 28u, (int32_t)offset);
    } else if (sentinel) {
        write_i32(base, offset, -1);
        write_i32(base, offset + 4u, 0);
        offset += 8u;
        write_i32(base, 20u, (int32_t)offset);
    }
    if (Mods_Tracing())
        fprintf(stderr, "mods-trace: model rom=0x%x source=%s verts=%u tris=%u tex=%dx%d\n", rom_offset,
                m->source_path, m->total_vertices, m->total_triangles, m->tex_w, m->tex_h);
    return 1;
}
