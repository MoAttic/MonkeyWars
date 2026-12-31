/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file steel_pack.c
 * @brief Loads the steel cap pack (PNG atlas, cap slices, font and atlas.json) through the VFS.
 */
#include "steel_pack.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_texture.h"
#include "motech/status.h"

#define PACK_DIR "textures/ui/buttons/"
#define ATLAS_JSON "data/ui/buttons/atlas.json"

typedef struct Loaded {
    SteelPack pack;
    Pack_Image atlas, font, left, mid, right;
    SteelIconRec *icons;
    char (*names)[STEEL_NAME_MAX];
    SteelGlyphRec *glyphs;
} Loaded;

static Loaded *g_loaded;

/**
 * Reads one text file through the VFS.
 * @return a MoTechStatus, the text in *text is NUL terminated and freed with motech_vfs_free
 * @param vfs the vfs
 * @param path the path
 * @param text the text
 */
static int read_text(const MoTechVfs *vfs, const char *path, char **text)
{
    void *data = nullptr;
    size_t size = 0;
    const int status = motech_vfs_read(vfs, path, &data, &size);
    if (status == MOTECH_OK)
        *text = data;
    return status;
}
/**
 * Reads and decodes one PNG of the pack.
 * @return a MoTechStatus
 * @param vfs the vfs
 * @param name the name
 * @param out the out
 */
static int load_png(MoTechVfs *vfs, const char *name, Pack_Image *out)
{
    char path[96];
    const int written = snprintf(path, sizeof path, PACK_DIR "%s", name);
    if (written < 0 || (size_t)written >= sizeof path)
        return MOTECH_ERR_INVALID;
    return Pack_ImageLoad(vfs, path, out);
}
/**
 * Reads one decimal int at text.
 * @return the position after the number, or nullptr when there is no number or it does not fit an int
 * @param text the text
 * @param value the value
 */
static const char *parse_int(const char *text, int *value)
{
    char *stop = nullptr;
    errno = 0;
    const long v = strtol(text, &stop, 10);
    const bool unread = stop == text || errno == ERANGE;
    const bool outside = v < INT_MIN || v > INT_MAX;
    if (unread || outside)
        return nullptr;
    *value = (int)v;
    return stop;
}
/**
 * Finds `"name":` inside [p, end).
 * @return the position after the colon, or nullptr
 * @param p the p
 * @param end the end
 * @param name the name
 */
static const char *find_key(const char *p, const char *end, const char *name)
{
    char needle[64];
    const int written = snprintf(needle, sizeof needle, "\"%s\":", name);
    if (written < 0 || (size_t)written >= sizeof needle)
        return nullptr;
    const size_t n = (size_t)written;
    for (const char *at = p; (size_t)(end - at) > n; ++at)
        if (strncmp(at, needle, n) == 0)
            return at + n;
    return nullptr;
}
/**
 * Reads the integer after "key": inside the object [p, end).
 * @return true when the object holds the key with an int
 * @param p the p
 * @param end the end
 * @param key the key
 * @param value the value
 */
static bool read_int(const char *p, const char *end, const char *key, int *value)
{
    const char *at = find_key(p, end, key);
    return at && parse_int(at, value);
}
/**
 * Walks from an opening brace or bracket to the one that closes it, skipping the quoted strings, which may hold either.
 * @return the position after the closing mark, or nullptr when it is not inside [at, end)
 * @param at the opening mark
 * @param end the end
 * @param entries receives the objects opened directly inside, may be nullptr
 */
static const char *close_of(const char *at, const char *end, size_t *entries)
{
    int depth = 0;
    size_t count = 0;
    for (const char *q = at; q < end; ++q) {
        if (*q == '"') {
            for (++q; q < end && *q != '"'; ++q)
                if (*q == '\\')
                    ++q;
        } else if (*q == '{' || *q == '[') {
            if (++depth == 2 && *q == '{')
                ++count;
        } else if (*q == '}' || *q == ']') {
            if (--depth == 0) {
                if (entries)
                    *entries = count;
                return q + 1;
            }
        }
    }
    return nullptr;
}
/**
 * Finds the object or array that follows `"name":` inside [p, end).
 * @return the position of its opening mark and its end in *obj_end, or nullptr
 * @param p the p
 * @param end the end
 * @param name the name
 * @param obj_end the obj end
 * @param entries receives the objects opened directly inside, may be nullptr
 */
static const char *find_object(const char *p, const char *end, const char *name, const char **obj_end, size_t *entries)
{
    const char *at = find_key(p, end, name);
    if (!at)
        return nullptr;
    while (at < end && *at != '{' && *at != '[')
        ++at;
    if (at >= end)
        return nullptr;
    *obj_end = close_of(at, end, entries);
    return *obj_end ? at : nullptr;
}
/**
 * Reads the three channels of a tone array.
 * @return true when the tone holds three numbers of 0 to 255
 * @param tones the tones
 * @param end the end
 * @param name the name
 * @param out the out
 */
static bool read_tone(const char *tones, const char *end, const char *name, uint8_t out[3])
{
    const char *tone_end;
    const char *at = find_object(tones, end, name, &tone_end, nullptr);
    if (!at || *at != '[')
        return false;
    ++at;
    for (int i = 0; i < 3; ++i) {
        int v = 0;
        at = parse_int(at, &v);
        if (!at || v < 0 || v > UINT8_MAX)
            return false;
        out[i] = (uint8_t)v;
        if (*at == ',')
            ++at;
    }
    return true;
}
/**
 * Reads the rectangle of an icon, stopping at the first number the object lacks.
 * @return true when the object holds all four
 * @param obj the obj
 * @param obj_end the obj end
 * @param rec the rec
 */
static bool read_rect(const char *obj, const char *obj_end, SteelIconRec *rec)
{
    const bool placed = read_int(obj, obj_end, "x", &rec->x) && read_int(obj, obj_end, "y", &rec->y);
    return placed && read_int(obj, obj_end, "w", &rec->w) && read_int(obj, obj_end, "h", &rec->h);
}
/**
 * Parses the icon table of atlas.json.
 * @return a MoTechStatus
 * @param json the json
 * @param end the end
 * @param l the l
 */
static int parse_icons(const char *json, const char *end, Loaded *l)
{
    const char *icons_end;
    size_t count = 0;
    const char *icons = find_object(json, end, "icons", &icons_end, &count);
    if (!icons || count == 0 || count > INT_MAX)
        return MOTECH_ERR_FORMAT;
    l->icons = calloc(count, sizeof *l->icons);
    l->names = calloc(count, sizeof *l->names);
    if (!l->icons || !l->names)
        return MOTECH_ERR_NOMEM;
    const char *p = icons + 1;
    for (size_t n = 0; n < count; ++n) {
        const char *q = strchr(p, '"');
        if (!q || q >= icons_end)
            return MOTECH_ERR_FORMAT;
        const char *name_end = strchr(q + 1, '"');
        if (!name_end || name_end >= icons_end || (size_t)(name_end - q - 1) >= STEEL_NAME_MAX)
            return MOTECH_ERR_FORMAT;
        memcpy(l->names[n], q + 1, (size_t)(name_end - q - 1));
        const char *obj_end;
        const char *obj = find_object(q, icons_end, l->names[n], &obj_end, nullptr);
        if (!obj)
            return MOTECH_ERR_FORMAT;
        SteelIconRec *rec = &l->icons[n];
        rec->name = l->names[n];
        if (!read_rect(obj, obj_end, rec))
            return MOTECH_ERR_FORMAT;
        p = obj_end;
    }
    l->pack.icons = l->icons;
    l->pack.icon_count = (int)count;
    return MOTECH_OK;
}
/**
 * Reads the character of the quoted glyph name that starts at q, one letter or a backslash and one.
 * @return false when the name does not close there
 * @param q the opening quote
 * @param ch receives the character
 * @param after receives the closing quote
 */
static bool glyph_name(const char *q, char *ch, const char **after)
{
    const bool escaped = q[1] == '\\';
    *ch = escaped ? q[2] : q[1];
    *after = q + (escaped ? 3 : 2);
    return **after == '"';
}
/**
 * Parses the glyph table of atlas.json.
 * @return a MoTechStatus
 * @param json the json
 * @param end the end
 * @param l the l
 */
static int parse_glyphs(const char *json, const char *end, Loaded *l)
{
    const char *glyphs_end;
    size_t count = 0;
    const char *glyphs = find_object(json, end, "glyphs", &glyphs_end, &count);
    if (!glyphs || count == 0 || count > INT_MAX)
        return MOTECH_ERR_FORMAT;
    l->glyphs = calloc(count, sizeof *l->glyphs);
    if (!l->glyphs)
        return MOTECH_ERR_NOMEM;
    const char *g = glyphs + 1;
    for (size_t n = 0; n < count; ++n) {
        const char *q = strchr(g, '"');
        if (!q || glyphs_end - q < 4)
            return MOTECH_ERR_FORMAT;
        char ch;
        const char *after;
        if (!glyph_name(q, &ch, &after))
            return MOTECH_ERR_FORMAT;
        const char *obj = strchr(after + 1, '{');
        const char *obj_end = obj && obj < glyphs_end ? close_of(obj, glyphs_end, nullptr) : nullptr;
        if (!obj_end)
            return MOTECH_ERR_FORMAT;
        SteelGlyphRec *rec = &l->glyphs[n];
        rec->ch = ch;
        if (!read_int(obj, obj_end, "x", &rec->x) || !read_int(obj, obj_end, "w", &rec->w))
            return MOTECH_ERR_FORMAT;
        g = obj_end;
    }
    l->pack.glyphs = l->glyphs;
    l->pack.glyph_count = (int)count;
    return MOTECH_OK;
}
/**
 * Parses atlas.json into the tones and the icon and glyph tables.
 * @return a MoTechStatus
 * @param json the json
 * @param l the l
 */
static int parse_meta(const char *json, Loaded *l)
{
    const char *end = json + strlen(json);
    if (!read_int(json, end, "height", &l->pack.cap_h))
        return MOTECH_ERR_FORMAT;
    const char *tones_end;
    const char *tones = find_object(json, end, "tones", &tones_end, nullptr);
    if (!tones || !read_tone(tones, tones_end, "ink", l->pack.ink) ||
        !read_tone(tones, tones_end, "ink_shade", l->pack.shade))
        return MOTECH_ERR_FORMAT;
    const int status = parse_icons(json, end, l);
    return status == MOTECH_OK ? parse_glyphs(json, end, l) : status;
}
/**
 * Whether an icon lies inside the atlas and fits a cap.
 * @return true when it does
 * @param r the r
 * @param atlas the atlas
 */
static bool icon_fits(const SteelIconRec *r, const Pack_Image *atlas)
{
    const bool wide = r->w >= 1 && r->w <= STEEL_CAP_MAX_W;
    const bool tall = r->h >= 1 && r->h <= STEEL_CAP_H;
    const bool placed = r->x >= 0 && r->y >= 0;
    if (!wide || !tall || !placed)
        return false;
    return (int64_t)r->x + r->w <= (int64_t)atlas->width && (int64_t)r->y + r->h <= (int64_t)atlas->height;
}
/**
 * Whether a glyph lies inside the font and fits a cap.
 * @return true when it does
 * @param g the g
 * @param font the font
 */
static bool glyph_fits(const SteelGlyphRec *g, const Pack_Image *font)
{
    const bool wide = g->w >= 1 && g->w <= STEEL_CAP_MAX_W;
    return wide && g->x >= 0 && (int64_t)g->x + g->w <= (int64_t)font->width;
}
/**
 * Whether the pictures hold everything the tables name. The renderer copies these rectangles into a buffer of
 * STEEL_CAP_MAX_W by STEEL_CAP_H texels, so one that reaches outside a picture or a cap is refused here, once.
 * @return true when every rectangle lies inside its picture and fits a cap
 * @param l the l
 */
static bool pack_fits(const Loaded *l)
{
    const uint32_t rows = STEEL_CAP_H;
    const bool sliced = l->left.height == rows && l->mid.height == rows && l->right.height == rows;
    if (l->pack.cap_h != STEEL_CAP_H || !sliced || l->mid.width == 0)
        return false;
    for (int i = 0; i < l->pack.icon_count; ++i)
        if (!icon_fits(&l->icons[i], &l->atlas))
            return false;
    for (int i = 0; i < l->pack.glyph_count; ++i)
        if (!glyph_fits(&l->glyphs[i], &l->font))
            return false;
    return true;
}
/**
 * Frees one loaded pack and every buffer of it.
 * @param l the l, may be nullptr
 */
static void loaded_free(Loaded *l)
{
    if (!l)
        return;
    steel_sheet_free(l->pack.sheet);
    Pack_ImageFree(&l->atlas);
    Pack_ImageFree(&l->font);
    Pack_ImageFree(&l->left);
    Pack_ImageFree(&l->mid);
    Pack_ImageFree(&l->right);
    free(l->icons);
    free(l->names);
    free(l->glyphs);
    free(l);
}
/**
 * Frees every buffer and leaves no pack in use.
 */
void SteelPack_Unload(void)
{
    loaded_free(g_loaded);
    g_loaded = nullptr;
}
/**
 * The directory holds atlas.png and atlas.json, font.png, cap-left.png, cap-middle.png and cap-right.png.
 * @param vfs the vfs
 * @return MOTECH_OK or a negative MoTechStatus
 */
int SteelPack_Load(MoTechVfs *vfs)
{
    if (!vfs)
        return MOTECH_ERR_INVALID;
    Loaded *l = calloc(1, sizeof *l);
    if (!l)
        return MOTECH_ERR_NOMEM;
    char *json = nullptr;
    int status = read_text(vfs, ATLAS_JSON, &json);
    if (status == MOTECH_OK)
        status = parse_meta(json, l);
    motech_vfs_free(json);
    if (status == MOTECH_OK)
        status = load_png(vfs, "atlas.png", &l->atlas);
    if (status == MOTECH_OK)
        status = load_png(vfs, "font.png", &l->font);
    if (status == MOTECH_OK)
        status = load_png(vfs, "cap-left.png", &l->left);
    if (status == MOTECH_OK)
        status = load_png(vfs, "cap-middle.png", &l->mid);
    if (status == MOTECH_OK)
        status = load_png(vfs, "cap-right.png", &l->right);
    if (status == MOTECH_OK && !pack_fits(l))
        status = MOTECH_ERR_FORMAT;
    if (status != MOTECH_OK) {
        loaded_free(l);
        return status;
    }
    l->pack.atlas = l->atlas.rgba;
    l->pack.atlas_w = (int)l->atlas.width;
    l->pack.atlas_h = (int)l->atlas.height;
    l->pack.font = l->font.rgba;
    l->pack.font_w = (int)l->font.width;
    l->pack.font_h = (int)l->font.height;
    l->pack.left = l->left.rgba;
    l->pack.left_w = (int)l->left.width;
    l->pack.mid = l->mid.rgba;
    l->pack.mid_w = (int)l->mid.width;
    l->pack.right = l->right.rgba;
    l->pack.right_w = (int)l->right.width;
    status = steel_sheet_build(&l->pack, &l->pack.sheet);
    if (status != MOTECH_OK) {
        loaded_free(l);
        return status;
    }
    SteelPack_Unload();
    g_loaded = l;
    return MOTECH_OK;
}
/**
 * Returns the loaded pack, or nullptr before SteelPack_Load succeeded.
 * @return the pointer, or nullptr when there is none
 */
const SteelPack *SteelPack_Current(void)
{
    return g_loaded ? &g_loaded->pack : nullptr;
}
