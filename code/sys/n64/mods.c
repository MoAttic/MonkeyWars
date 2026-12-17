/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "mods.h"
#include "native_json.h"
#include "../../game/include/PORT/MUSIC_TRACKS.H"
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
    model_obj_limit = 2 * 1024 * 1024,
    model_json_limit = 64 * 1024,
    model_tex_limit = 256 * 1024,
    model_max_vertices = 4096,
    model_max_triangles = 4096,
    model_max_tex_dim = 64,
    model_max_texels = 2048,
    batch_vertices = 30 /* 10 triangles a gSPVertex load: the N64 F3DEX2 vertex buffer is 32 */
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
static NativeJson *active_manifest;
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
} N64Vtx;
_Static_assert(sizeof(N64Vtx) == 16, "N64 Vtx must be 16 bytes");

typedef struct {
    uint32_t w0;
    uint32_t w1;
} N64Gfx;
_Static_assert(sizeof(N64Gfx) == 8, "N64 Gfx must be 8 bytes");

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
} N64MeshMaterial;
_Static_assert(sizeof(N64MeshMaterial) == 32, "MeshMaterial must be 32 bytes");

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
static const char *SafeString(const NativeJson *value)
{
    size_t length;
    const char *text = NativeJson_GetString(value, &length);
    return text && safe_relpath(text, length) ? text : NULL;
}

static NativeJson *metadata(const Com_FsSearch *mounts, const char *name)
{
    size_t size;
    void *bytes = Com_FsReadAll(mounts, name, 65536, &size);
    if (!bytes)
        return NULL;
    NativeJson *parsed = NativeJson_Parse(bytes, size);
    free(bytes);
    return parsed;
}

static char *display_name(const char *dir, const char *id)
{
    Com_FsSearch local = {0};
    if (!Com_FsAppendDirectory(&local, dir))
        return Copy(id);
    NativeJson *info = metadata(&local, "mod.json");
    Com_FsSearchFree(&local);
    size_t length;
    const char *name = NativeJson_GetString(NativeJson_Member(info, "name"), &length);
    bool printable = name && length;
    for (size_t i = 0; printable && i < length; ++i)
        printable = (unsigned char)name[i] >= 32 && (unsigned char)name[i] < 127;
    char *chosen = Copy(printable ? name : id);
    NativeJson_Free(info);
    return chosen;
}

static void load_crosshair(void)
{
    NativeJson *info = metadata(&search, "Crosshairs/default.json");
    const char *tex = SafeString(NativeJson_Member(info, "texture"));
    char *name = tex ? Concat("Textures/", tex, (const char *)NULL) : NULL;
    NativeJson_Free(info);
    if (!name)
        return;
    size_t size;
    void *bytes = Mods_Read(name, 256 * 1024, &size);
    free(name);
    if (!bytes)
        return;
    SDL_IOStream *io = SDL_IOFromConstMem(bytes, size);
    SDL_Surface *bmp = io ? SDL_LoadBMP_IO(io, true) : NULL;
    SDL_Surface *rgba = bmp && bmp->w <= 128 && bmp->h <= 128 ? SDL_ConvertSurface(bmp, SDL_PIXELFORMAT_RGBA32) : NULL;
    unsigned char *pixels = rgba ? malloc((size_t)rgba->w * (size_t)rgba->h * 4) : NULL;
    if (pixels) {
        const unsigned char *source = rgba->pixels;
        const size_t row = (size_t)rgba->w * 4, size_out = row * (size_t)rgba->h;
        for (int y = 0; y < rgba->h; ++y)
            memcpy(pixels + (size_t)y * row, source + (size_t)y * (size_t)rgba->pitch, row);
        for (size_t i = 0; i < size_out; i += 4)
            if (pixels[i] == 255 && pixels[i + 1] == 0 && pixels[i + 2] == 255)
                pixels[i + 3] = 0;
        free(reticle);
        reticle = pixels;
        crosshair = (ModCrosshair){reticle, rgba->w, rgba->h, ++crosshair_revision};
    }
    SDL_DestroySurface(rgba);
    SDL_DestroySurface(bmp);
    free(bytes);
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

/* ---- OBJ models ---- */
static bool is_pow2(int v) { return v > 0 && (v & (v - 1)) == 0; }

static uint32_t log2_pow2(int v)
{
    uint32_t r = 0;
    while ((1 << r) < v)
        ++r;
    return r;
}

static bool load_rgba16_bmp(const char *path, int *out_w, int *out_h, uint8_t **out_texels, size_t *out_size)
{
    size_t size = 0;
    void *bytes = Mods_Read(path, model_tex_limit, &size);
    if (!bytes || !size) {
        free(bytes);
        return false;
    }
    bool loaded = false;
    SDL_IOStream *io = SDL_IOFromConstMem(bytes, size);
    SDL_Surface *bmp = io ? SDL_LoadBMP_IO(io, true) : NULL;
    SDL_Surface *rgba = NULL;
    if (bmp && (bmp->w <= 0 || bmp->h <= 0 || bmp->w > model_max_tex_dim || bmp->h > model_max_tex_dim ||
                !is_pow2(bmp->w) || !is_pow2(bmp->h) || bmp->w * bmp->h > model_max_texels)) {
        fprintf(stderr, "mods: invalid model texture %s (%dx%d, require power of two up to 2048 texels)\n", path,
                bmp->w, bmp->h);
    } else if (bmp) {
        rgba = SDL_ConvertSurface(bmp, SDL_PIXELFORMAT_RGBA32);
    }
    const size_t texels_size = rgba ? (size_t)rgba->w * (size_t)rgba->h * 2 : 0;
    uint8_t *texels = rgba ? malloc(texels_size) : NULL;
    if (texels) {
        const uint8_t *pixels = rgba->pixels;
        size_t dst = 0;
        for (int y = 0; y < rgba->h; ++y) {
            const uint8_t *row = pixels + (size_t)y * (size_t)rgba->pitch;
            for (int x = 0; x < rgba->w; ++x) {
                const uint8_t r = row[x * 4 + 0] >> 3;
                const uint8_t g = row[x * 4 + 1] >> 3;
                const uint8_t b = row[x * 4 + 2] >> 3;
                const uint8_t a = row[x * 4 + 3] >= 128 ? 1u : 0u;
                const uint16_t px = (uint16_t)((r << 11) | (g << 6) | (b << 1) | a);
                texels[dst++] = (uint8_t)(px >> 8);
                texels[dst++] = (uint8_t)(px & 0xFF);
            }
        }
        free(*out_texels);
        *out_texels = texels;
        *out_size = texels_size;
        *out_w = rgba->w;
        *out_h = rgba->h;
        loaded = true;
    }
    SDL_DestroySurface(rgba);
    SDL_DestroySurface(bmp);
    free(bytes);
    return loaded;
}

/* One part of a face index ("12" of "12/3/4") as a nonzero int. */
static bool parse_obj_number(const char *text, int *out)
{
    char *end = NULL;
    const long value = strtol(text, &end, 10);
    if (!end || *end != '\0' || value == 0 || value < INT_MIN || value > INT_MAX)
        return false;
    *out = (int)value;
    return true;
}

/* token holds length bytes and no whitespace, NUL terminated after them. The parts split at the first two slashes
 * of the whole token, and each part is then read up to any NUL byte it holds, as a C string. The slashes are cut. */
static bool parse_obj_index(char *token, size_t length, int *v_out, int *vt_out, int *vn_out)
{
    *v_out = 0;
    *vt_out = 0;
    *vn_out = 0;
    char *s1 = memchr(token, '/', length);
    if (s1)
        *s1 = '\0';
    if (s1 == token || !length || !parse_obj_number(token, v_out))
        return false;
    if (!s1)
        return true;
    char *p1 = s1 + 1;
    char *s2 = memchr(p1, '/', length - (size_t)(p1 - token));
    if (s2)
        *s2 = '\0';
    const char *end = token + length;
    if ((s2 ? s2 : end) > p1 && !parse_obj_number(p1, vt_out))
        return false;
    if (s2 && s2 + 1 < end && !parse_obj_number(s2 + 1, vn_out))
        return false;
    return true;
}

static bool resolve_obj_index(int raw, size_t count, size_t *index_out)
{
    if (raw > 0) {
        const size_t idx = (size_t)(raw - 1);
        if (idx >= count)
            return false;
        *index_out = idx;
        return true;
    }
    if (raw < 0) {
        const size_t neg = (size_t)(-(long long)raw);
        if (neg > count)
            return false;
        *index_out = count - neg;
        return true;
    }
    return false;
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
static float JsonFloat(const NativeJson *value)
{
    switch (NativeJson_Type(value)) {
    case NATIVE_JSON_INTEGER: return (float)NativeJson_GetInteger(value);
    case NATIVE_JSON_UNSIGNED: return (float)(unsigned long long)NativeJson_GetInteger(value);
    default: return (float)NativeJson_GetNumber(value);
    }
}

static bool parse_vec3_json(const NativeJson *j, Vec3 *out)
{
    if (!NativeJson_IsArray(j) || NativeJson_Size(j) != 3)
        return false;
    for (size_t i = 0; i < 3; ++i)
        if (!NativeJson_IsNumber(NativeJson_At(j, i)))
            return false;
    const Vec3 v = {JsonFloat(NativeJson_At(j, 0)), JsonFloat(NativeJson_At(j, 1)), JsonFloat(NativeJson_At(j, 2))};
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

/* A line of an OBJ file read the way a C++ stream extracts words and floats from it. */
typedef struct {
    const char *at, *end;
} Line;

static bool Space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r'; }

static void SkipBlank(Line *line)
{
    while (line->at < line->end && Space(*line->at))
        ++line->at;
}

/* The next whitespace delimited word into a malloc'd C string, NULL at the end of the line. */
static char *Word(Line *line, size_t *length)
{
    SkipBlank(line);
    const char *start = line->at;
    while (line->at < line->end && !Space(*line->at))
        ++line->at;
    if (line->at == start)
        return NULL;
    *length = (size_t)(line->at - start);
    char *word = malloc(*length + 1);
    if (word) {
        memcpy(word, start, *length);
        word[*length] = '\0';
    }
    return word;
}

static bool Digit(const Line *line) { return line->at < line->end && *line->at >= '0' && *line->at <= '9'; }

/* A float as a stream extracts it: sign, digits, a point and digits, then an exponent only after a digit. The text
 * taken must convert whole, else the read fails. */
static bool Float(Line *line, float *out)
{
    SkipBlank(line);
    const char *start = line->at;
    bool mantissa = false;
    if (line->at < line->end && (*line->at == '+' || *line->at == '-'))
        ++line->at;
    while (Digit(line)) {
        ++line->at;
        mantissa = true;
    }
    if (line->at < line->end && *line->at == '.') {
        ++line->at;
        while (Digit(line)) {
            ++line->at;
            mantissa = true;
        }
    }
    if (mantissa && line->at < line->end && (*line->at == 'e' || *line->at == 'E')) {
        ++line->at;
        if (line->at < line->end && (*line->at == '+' || *line->at == '-'))
            ++line->at;
        while (Digit(line))
            ++line->at;
    }
    char text[128];
    const size_t length = (size_t)(line->at - start);
    if (!length || length >= sizeof text)
        return false;
    memcpy(text, start, length);
    text[length] = '\0';
    char *end = NULL;
    const float value = strtof(text, &end);
    if (end == text || *end)
        return false;
    *out = value;
    return true;
}

typedef struct {
    uint8_t bone;
    ModModelVertex v[3];
} RawTri;

typedef struct {
    int v, vt, vn;
} FaceVert;

typedef struct {
    List positions, normals, uvs, tris, faces;
} Mesh;

static void FreeMesh(Mesh *mesh)
{
    free(mesh->positions.items);
    free(mesh->normals.items);
    free(mesh->uvs.items);
    free(mesh->tris.items);
    free(mesh->faces.items);
}

static bool make_vertex(const Mesh *mesh, const FaceVert *f, ModModelVertex *mv, bool *has_normal)
{
    size_t vi = 0;
    if (!resolve_obj_index(f->v, mesh->positions.count, &vi))
        return false;
    mv->pos = ((const Vec3 *)mesh->positions.items)[vi];
    mv->uv = (Vec2){0.f, 0.f};
    if (f->vt != 0) {
        size_t ti = 0;
        if (!resolve_obj_index(f->vt, mesh->uvs.count, &ti))
            return false;
        mv->uv = ((const Vec2 *)mesh->uvs.items)[ti];
    }
    if (f->vn != 0) {
        size_t ni = 0;
        if (!resolve_obj_index(f->vn, mesh->normals.count, &ni))
            return false;
        mv->normal = ((const Vec3 *)mesh->normals.items)[ni];
        *has_normal = true;
    } else {
        mv->normal = (Vec3){0.f, 1.f, 0.f};
        *has_normal = false;
    }
    return true;
}

/* model.json beside model.obj. False when it is present and not valid. */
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
    NativeJson *info = NativeJson_Parse(jbytes, jsize);
    free(jbytes);
    if (!NativeJson_IsObject(info)) {
        fprintf(stderr, "mods: invalid JSON in %s\n", json_path);
        NativeJson_Free(info);
        free(json_path);
        return false;
    }
    free(json_path);
    bool ok = true;
    const NativeJson *scale = NativeJson_Member(info, "scale");
    if (scale) {
        if (NativeJson_IsNumber(scale)) {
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
    const NativeJson *offset = NativeJson_Member(info, "offset");
    if (ok && offset && !parse_vec3_json(offset, &model->offset))
        ok = false;
    const NativeJson *rotation = NativeJson_Member(info, "rotation");
    if (ok && rotation && !parse_vec3_json(rotation, &model->rotation))
        ok = false;
    const NativeJson *fit = NativeJson_Member(info, "fit_bounds");
    if (ok && fit) {
        ok = NativeJson_IsBool(fit);
        model->fit_bounds = NativeJson_GetBool(fit);
    }
    const NativeJson *sided = NativeJson_Member(info, "double_sided");
    if (ok && sided) {
        ok = NativeJson_IsBool(sided);
        model->double_sided = NativeJson_GetBool(sided);
    }
    const NativeJson *bone = NativeJson_Member(info, "bone");
    if (ok && bone) {
        const int b = (int)NativeJson_GetInteger(bone);
        ok = NativeJson_IsInteger(bone) && b >= 0 && b <= 255;
        if (ok)
            *default_bone = (uint8_t)b;
    }
    const NativeJson *c = NativeJson_Member(info, "color");
    if (ok && c) {
        ok = NativeJson_IsArray(c) && (NativeJson_Size(c) == 3 || NativeJson_Size(c) == 4);
        for (size_t i = 0; ok && i < NativeJson_Size(c); ++i) {
            const NativeJson *channel = NativeJson_At(c, i);
            const int v = (int)NativeJson_GetInteger(channel);
            ok = NativeJson_IsInteger(channel) && v >= 0 && v <= 255;
            if (ok)
                model->color[i] = (uint8_t)v;
        }
        if (ok && NativeJson_Size(c) == 3)
            model->color[3] = 255;
    }
    const NativeJson *texture = NativeJson_Member(info, "texture");
    if (ok && texture) {
        size_t length;
        const char *text = NativeJson_GetString(texture, &length);
        ok = text && safe_relpath(text, length);
        if (ok) {
            *explicit_texture = Copy(text);
            ok = *explicit_texture != NULL;
        }
    }
    NativeJson_Free(info);
    return ok;
}

static bool load_texture(const char *dir, const char *obj_path, const char *explicit_texture, ModModel *model)
{
    if (explicit_texture && *explicit_texture) {
        char *tex_path = Concat(dir, "/", explicit_texture, (const char *)NULL);
        if (tex_path && Com_FsLocate(&search, tex_path) < 0) {
            free(tex_path);
            tex_path = Concat("Textures/", explicit_texture, (const char *)NULL);
        }
        const bool loaded =
            tex_path && load_rgba16_bmp(tex_path, &model->tex_w, &model->tex_h, &model->tex_rgba16, &model->tex_size);
        free(tex_path);
        if (!loaded)
            fprintf(stderr, "mods: rejecting %s due to missing or invalid texture %s\n", obj_path, explicit_texture);
        return loaded;
    }
    char *auto_tex = Concat(dir, "/texture.bmp", (const char *)NULL);
    bool loaded = auto_tex != NULL;
    if (auto_tex && Com_FsLocate(&search, auto_tex) >= 0 &&
        !load_rgba16_bmp(auto_tex, &model->tex_w, &model->tex_h, &model->tex_rgba16, &model->tex_size)) {
        fprintf(stderr, "mods: rejecting %s due to invalid texture %s\n", obj_path, auto_tex);
        loaded = false;
    }
    free(auto_tex);
    return loaded;
}

/* One OBJ line into the mesh. False ends the load (with its message already printed). */
static bool obj_line(Mesh *mesh, Line *ls, const char *obj_path, uint8_t default_bone, uint8_t *current_bone)
{
    size_t length;
    char *op = Word(ls, &length);
    if (!op)
        return true;
    bool ok = true;
    if (length == 1 && op[0] == 'v') {
        Vec3 p = {0};
        if (!Float(ls, &p.x) || !Float(ls, &p.y) || !Float(ls, &p.z) || !isfinite(p.x) || !isfinite(p.y) ||
            !isfinite(p.z)) {
            fprintf(stderr, "mods: invalid vertex in %s\n", obj_path);
            ok = false;
        } else if (mesh->positions.count >= model_max_vertices * 4) {
            ok = false;
        } else {
            Vec3 *slot = Push(&mesh->positions, sizeof p);
            ok = slot != NULL;
            if (slot)
                *slot = p;
        }
    } else if (length == 2 && !strcmp(op, "vn")) {
        Vec3 n = {0};
        if (!Float(ls, &n.x) || !Float(ls, &n.y) || !Float(ls, &n.z) || !isfinite(n.x) || !isfinite(n.y) ||
            !isfinite(n.z)) {
            fprintf(stderr, "mods: invalid normal in %s\n", obj_path);
            ok = false;
        } else {
            Vec3 *slot = Push(&mesh->normals, sizeof n);
            ok = slot != NULL;
            if (slot)
                *slot = normalize_vec(n);
        }
    } else if (length == 2 && !strcmp(op, "vt")) {
        Vec2 t = {0};
        if (!Float(ls, &t.u) || !Float(ls, &t.v) || !isfinite(t.u) || !isfinite(t.v)) {
            fprintf(stderr, "mods: invalid uv in %s\n", obj_path);
            ok = false;
        } else {
            Vec2 *slot = Push(&mesh->uvs, sizeof t);
            ok = slot != NULL;
            if (slot)
                *slot = t;
        }
    } else if (length == 1 && (op[0] == 'g' || op[0] == 'o')) {
        size_t group_length;
        char *group = Word(ls, &group_length);
        if (group && StartsWith(group, "bone_")) {
            char *end = NULL;
            const long b = strtol(group + 5, &end, 10);
            if (!end || *end != '\0' || b < 0 || b > 255) {
                fprintf(stderr, "mods: invalid bone group %s in %s\n", group, obj_path);
                ok = false;
            } else {
                *current_bone = (uint8_t)b;
            }
        } else {
            *current_bone = default_bone;
        }
        free(group);
    } else if (length == 1 && op[0] == 'f') {
        mesh->faces.count = 0;
        size_t token_length;
        char *tok;
        while (ok && (tok = Word(ls, &token_length)) != NULL) {
            FaceVert f = {0};
            char *shown = malloc(token_length + 1);
            if (shown)
                memcpy(shown, tok, token_length + 1);
            if (!parse_obj_index(tok, token_length, &f.v, &f.vt, &f.vn)) {
                fprintf(stderr, "mods: invalid face index %s in %s\n", shown ? shown : "", obj_path);
                ok = false;
            } else {
                FaceVert *slot = Push(&mesh->faces, sizeof f);
                ok = slot != NULL;
                if (slot)
                    *slot = f;
            }
            free(shown);
            free(tok);
        }
        if (ok && mesh->faces.count < 3) {
            fprintf(stderr, "mods: degenerate face in %s\n", obj_path);
            ok = false;
        }
        const FaceVert *fv = mesh->faces.items;
        for (size_t i = 1; ok && i + 1 < mesh->faces.count; ++i) {
            if (mesh->tris.count >= model_max_triangles) {
                fprintf(stderr, "mods: triangle limit exceeded in %s\n", obj_path);
                ok = false;
                break;
            }
            RawTri t = {0};
            t.bone = *current_bone;
            bool hn0 = false, hn1 = false, hn2 = false;
            if (!make_vertex(mesh, &fv[0], &t.v[0], &hn0) || !make_vertex(mesh, &fv[i], &t.v[1], &hn1) ||
                !make_vertex(mesh, &fv[i + 1], &t.v[2], &hn2)) {
                fprintf(stderr, "mods: out-of-range face index in %s\n", obj_path);
                ok = false;
                break;
            }
            if (!hn0 || !hn1 || !hn2) {
                const Vec3 e1 = {t.v[1].pos.x - t.v[0].pos.x, t.v[1].pos.y - t.v[0].pos.y, t.v[1].pos.z - t.v[0].pos.z};
                const Vec3 e2 = {t.v[2].pos.x - t.v[0].pos.x, t.v[2].pos.y - t.v[0].pos.y, t.v[2].pos.z - t.v[0].pos.z};
                const Vec3 fn = normalize_vec(cross_vec(e1, e2));
                if (!hn0)
                    t.v[0].normal = fn;
                if (!hn1)
                    t.v[1].normal = fn;
                if (!hn2)
                    t.v[2].normal = fn;
            }
            RawTri *slot = Push(&mesh->tris, sizeof t);
            ok = slot != NULL;
            if (slot)
                *slot = t;
        }
    }
    free(op);
    return ok;
}

/* The triangles placed, bounded, ordered by bone (keeping their order within a bone) and cut into batches. */
static bool build_model(Mesh *mesh, const char *obj_path, ModModel *model)
{
    if (mesh->positions.count < 3 || !mesh->tris.count) {
        fprintf(stderr, "mods: empty mesh in %s\n", obj_path);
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
                    fprintf(stderr, "mods: vertex coordinates out of N64 range in %s\n", obj_path);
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
        fprintf(stderr, "mods: zero-extent mesh in %s\n", obj_path);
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
            fprintf(stderr, "mods: expanded vertex limit exceeded in %s\n", obj_path);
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
    char *obj_path = Concat(dir, "/model.obj", (const char *)NULL);
    if (!obj_path)
        return NULL;
    size_t obj_size = 0;
    char *obj_bytes = Mods_Read(obj_path, model_obj_limit, &obj_size);
    ModModel *model = obj_bytes && obj_size ? calloc(1, sizeof *model) : NULL;
    if (!model) {
        free(obj_bytes);
        free(obj_path);
        return NULL;
    }
    model->source_path = obj_path;
    model->color[0] = model->color[1] = model->color[2] = model->color[3] = 255;
    model->scale = (Vec3){1.f, 1.f, 1.f};
    uint8_t default_bone = 0;
    char *explicit_texture = NULL;
    bool ok = read_model_json(dir, model, &default_bone, &explicit_texture) &&
              load_texture(dir, obj_path, explicit_texture, model);
    free(explicit_texture);

    Mesh mesh = {0};
    uint8_t current_bone = default_bone;
    for (const char *at = obj_bytes, *end = obj_bytes + obj_size; ok && at < end;) {
        const char *newline = memchr(at, '\n', (size_t)(end - at));
        const char *stop = newline ? newline : end;
        Line ls = {at, stop};
        at = newline ? newline + 1 : end;
        if (ls.end > ls.at && ls.end[-1] == '\r')
            --ls.end;
        const char *hash = memchr(ls.at, '#', (size_t)(ls.end - ls.at));
        if (hash)
            ls.end = hash;
        ok = obj_line(&mesh, &ls, obj_path, default_bone, &current_bone);
    }
    ok = ok && build_model(&mesh, obj_path, model);
    FreeMesh(&mesh);
    free(obj_bytes);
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
    const NativeJson *models = NativeJson_Member(active_manifest, "models");
    if (!NativeJson_IsObject(models))
        return NULL;
    static const char *const categories[] = {"weapons", "characters"};
    for (size_t i = 0; i < COUNT(categories); ++i) {
        const NativeJson *cat = NativeJson_Member(models, categories[i]);
        if (!NativeJson_IsObject(cat))
            continue;
        const char *dir = SafeString(NativeJson_Member(cat, id));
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

static bool try_register_obj_model(const char *id, uint32_t offset, uint32_t bytes)
{
    const char *dir = manifest_model_dir(id);
    if (dir && *dir) {
        char *obj = Concat(dir, "/model.obj", (const char *)NULL);
        const bool located = obj && Com_FsLocate(&search, obj) >= 0;
        free(obj);
        if (located)
            return register_model(dir, offset, bytes);
    }
    char *weapon_dir = Concat("models/weapons/", id, (const char *)NULL);
    char *char_dir = Concat("models/characters/", id, (const char *)NULL);
    char *weapon_obj = Concat("models/weapons/", id, "/model.obj", (const char *)NULL);
    char *char_obj = Concat("models/characters/", id, "/model.obj", (const char *)NULL);
    bool registered = false;
    if (weapon_dir && char_dir && weapon_obj && char_obj) {
        const long w_layer = Com_FsLocate(&search, weapon_obj);
        const long c_layer = Com_FsLocate(&search, char_obj);
        if (w_layer >= 0 || c_layer >= 0)
            registered = register_model(w_layer >= 0 && (c_layer < 0 || w_layer <= c_layer) ? weapon_dir : char_dir,
                                        offset, bytes);
    }
    free(weapon_dir);
    free(char_dir);
    free(weapon_obj);
    free(char_obj);
    return registered;
}

static void ClearMount(void)
{
    Com_FsSearchFree(&search);
    ClearRanges(&cart_assets);
    ClearRanges(&model_overrides);
    ClearRanges(&cart_model_ranges);
    NativeJson_Free(active_manifest);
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
    char *mods = user_dir ? NativeJson_Join(user_dir, COM_FS_MODS) : NULL;
    DIR *listing = mods ? opendir(mods) : NULL;
    for (struct dirent *entry; listing && (entry = readdir(listing)) != NULL;) {
        const char *id = entry->d_name;
        if (!strcmp(id, ".") || !strcmp(id, "..") || !Com_FsValidGame(id))
            continue;
        char *path = NativeJson_Join(mods, id);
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
        active_manifest = metadata(&search, "mod.json");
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
        try_register_obj_model(id, offset, bytes);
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
static float *try_music_key(const NativeJson *music, const char *key, unsigned rate, size_t *frames)
{
    if (!key)
        return NULL;
    const NativeJson *entry = NativeJson_Member(music, key);
    if (!NativeJson_IsString(entry))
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
    const NativeJson *music = NativeJson_Member(active_manifest, "music");
    if (NativeJson_IsObject(music)) {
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
    const uint32_t sec0_vtx = 8u + m->total_vertices * (uint32_t)sizeof(N64Vtx);
    const uint32_t sec0_len =
        !m->tex_size ? align8(sec0_vtx) : align8(align8(sec0_vtx) + (uint32_t)m->tex_size);
    size += sec0_len;
    size += align8(len1);
    /* Section 2: Pack(1 part) -> Pack(2 sections: 32B MeshMaterial + Gfx display list). */
    const uint32_t dl_bytes = model_dl_command_count(m, extra) * (uint32_t)sizeof(N64Gfx);
    const uint32_t part_bytes = 16u + (uint32_t)sizeof(N64MeshMaterial) + align8(dl_bytes);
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
    const N64Gfx command = {w0, w1};
    memcpy(gfx->at, &command, sizeof command);
    gfx->at += sizeof command;
}

/* The scale and offset that fit the model to the bounds of the original model's Section 0 vertices. */
static bool fit_transform(const ModModel *m, const void *old_sec0, uint32_t old_len0, Vec3 *fit_scale,
                          Vec3 *fit_offset)
{
    if (!m->fit_bounds || !old_sec0 || old_len0 < 8 + sizeof(N64Vtx))
        return false;
    uint32_t old_stride = 0, old_count = 0;
    memcpy(&old_stride, old_sec0, 4);
    memcpy(&old_count, (const uint8_t *)old_sec0 + 4, 4);
    const uint32_t avail = (old_len0 - 8u) / (uint32_t)sizeof(N64Vtx);
    const uint32_t count = old_count < avail ? old_count : avail;
    if (old_stride != sizeof(N64Vtx) || count == 0)
        return false;
    Vec3 omin = {1e30f, 1e30f, 1e30f}, omax = {-1e30f, -1e30f, -1e30f};
    for (uint32_t i = 0; i < count; ++i) {
        N64Vtx ov;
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
    write_i32(base, sec0_start + 0, (int32_t)sizeof(N64Vtx));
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
            N64Vtx nv = {0};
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

    const uint32_t sec0_vtx = 8u + m->total_vertices * (uint32_t)sizeof(N64Vtx);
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
    write_i32(base, part_start + 8, 16 + (int32_t)sizeof(N64MeshMaterial));   /* section 1: Gfx */

    N64MeshMaterial mat = {0};
    mat.flags = m->double_sided ? 4 : 0;
    for (int i = 0; i < 4; ++i) {
        mat.primaryColor[i] = m->color[i];
        mat.secondaryColor[i] = 255;
    }
    memcpy(base + part_start + 16u, &mat, sizeof mat);

    uint8_t *const dl_start = base + part_start + 16u + sizeof(N64MeshMaterial);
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
    const uint32_t part_bytes = 16u + (uint32_t)sizeof(N64MeshMaterial) + align8(dl_bytes);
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
