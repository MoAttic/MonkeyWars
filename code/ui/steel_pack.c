/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file steel_pack.c
 * @brief Loads the steel cap pack (PNG atlas, cap slices, font and atlas.json) through the VFS.
 */
#include "steel_pack.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui_png.h"

#define PACK_DIR "images/ui/buttons/"

typedef struct Loaded {
    SteelPack pack;
    UI_Pixmap atlas, font, left, mid, right;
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
static int load_png(const MoTechVfs *vfs, const char *name, UI_Pixmap *out)
{
    char path[96];
    snprintf(path, sizeof path, PACK_DIR "%s", name);
    void *data = nullptr;
    size_t size = 0;
    const int read = motech_vfs_read(vfs, path, &data, &size);
    if (read != MOTECH_OK)
        return read;
    const int decoded = UI_PngDecode(data, size, out);
    motech_vfs_free(data);
    return decoded;
}
/**
 * Reads the integer after "key": inside the object that starts at p.
 * @return the position after the number, or nullptr when the key is absent in the object
 * @param p the p
 * @param end the end
 * @param key the key
 * @param value the value
 */
static const char *read_int(const char *p, const char *end, const char *key, int *value)
{
    char needle[16];
    snprintf(needle, sizeof needle, "\"%s\":", key);
    const char *at = p;
    const size_t n = strlen(needle);
    while (at + n < end && strncmp(at, needle, n) != 0)
        ++at;
    if (at + n >= end)
        return nullptr;
    char *stop = nullptr;
    *value = (int)strtol(at + n, &stop, 10);
    return stop;
}
/**
 * Finds the object that follows `"name":` inside [p, end).
 * @return the position of its opening brace and its end in *obj_end, or nullptr
 * @param p the p
 * @param end the end
 * @param name the name
 * @param obj_end the obj end
 */
static const char *find_object(const char *p, const char *end, const char *name, const char **obj_end)
{
    char needle[64];
    snprintf(needle, sizeof needle, "\"%s\":", name);
    const size_t n = strlen(needle);
    const char *at = p;
    while (at + n < end && strncmp(at, needle, n) != 0)
        ++at;
    if (at + n >= end)
        return nullptr;
    at += n;
    while (at < end && *at != '{' && *at != '[')
        ++at;
    if (at >= end)
        return nullptr;
    const char open = *at, close = open == '{' ? '}' : ']';
    int depth = 0;
    const char *q = at;
    for (; q < end; ++q) {
        if (*q == open)
            ++depth;
        else if (*q == close && --depth == 0)
            break;
    }
    if (q >= end)
        return nullptr;
    *obj_end = q + 1;
    return at;
}
/**
 * Reads the three channels of a tone array.
 * @return true when the tone was found
 * @param tones the tones
 * @param end the end
 * @param name the name
 * @param out the out
 */
static bool read_tone(const char *tones, const char *end, const char *name, uint8_t out[3])
{
    const char *tone_end;
    const char *at = find_object(tones, end, name, &tone_end);
    if (!at)
        return false;
    int v[3];
    char *stop = (char *)at + 1;
    for (int i = 0; i < 3; ++i) {
        v[i] = (int)strtol(stop, &stop, 10);
        if (*stop == ',')
            ++stop;
    }
    for (int i = 0; i < 3; ++i)
        out[i] = (uint8_t)v[i];
    return true;
}
/**
 * Parses atlas.json into the icon and glyph tables.
 * @return a MoTechStatus
 * @param json the json
 * @param l the l
 */
static int parse_meta(const char *json, Loaded *l)
{
    const size_t length = strlen(json);
    const char *end = json + length;
    int height = 0;
    if (!read_int(json, end, "height", &height))
        return MOTECH_ERR_FORMAT;
    l->pack.cap_h = height;
    const char *tones_end;
    const char *tones = find_object(json, end, "tones", &tones_end);
    if (!tones || !read_tone(tones, tones_end, "ink", l->pack.ink) || !read_tone(tones, tones_end, "ink_shade", l->pack.shade))
        return MOTECH_ERR_FORMAT;
    const char *icons_end;
    const char *icons = find_object(json, end, "icons", &icons_end);
    if (!icons)
        return MOTECH_ERR_FORMAT;
    size_t count = 0;
    for (const char *p = icons + 1; p < icons_end; ++p)
        if (*p == '{')
            ++count;
    l->icons = calloc(count, sizeof *l->icons);
    l->names = calloc(count, sizeof *l->names);
    if (!l->icons || !l->names)
        return MOTECH_ERR_NOMEM;
    size_t n = 0;
    const char *p = icons + 1;
    while (n < count) {
        const char *q = strchr(p, '"');
        if (!q || q >= icons_end)
            return MOTECH_ERR_FORMAT;
        const char *name_end = strchr(q + 1, '"');
        if (!name_end || (size_t)(name_end - q - 1) >= STEEL_NAME_MAX)
            return MOTECH_ERR_FORMAT;
        memcpy(l->names[n], q + 1, (size_t)(name_end - q - 1));
        const char *obj_end;
        const char *obj = find_object(q, icons_end, l->names[n], &obj_end);
        if (!obj)
            return MOTECH_ERR_FORMAT;
        SteelIconRec *rec = &l->icons[n];
        rec->name = l->names[n];
        if (!read_int(obj, obj_end, "x", &rec->x) || !read_int(obj, obj_end, "y", &rec->y) ||
            !read_int(obj, obj_end, "w", &rec->w) || !read_int(obj, obj_end, "h", &rec->h))
            return MOTECH_ERR_FORMAT;
        ++n;
        p = obj_end;
    }
    l->pack.icons = l->icons;
    l->pack.icon_count = (int)count;
    const char *glyphs_end;
    const char *glyphs = find_object(json, end, "glyphs", &glyphs_end);
    if (!glyphs)
        return MOTECH_ERR_FORMAT;
    size_t gcount = 0;
    for (const char *g = glyphs + 1; g < glyphs_end; ++g)
        if (*g == '{')
            ++gcount;
    l->glyphs = calloc(gcount + 1, sizeof *l->glyphs);
    if (!l->glyphs)
        return MOTECH_ERR_NOMEM;
    size_t gn = 0;
    const char *g = glyphs + 1;
    while (gn < gcount) {
        const char *q = strchr(g, '"');
        if (!q || q >= glyphs_end)
            return MOTECH_ERR_FORMAT;
        char ch = q[1];
        const char *after = q + 2;
        if (ch == '\\') {
            ch = q[2];
            after = q + 3;
        }
        if (*after != '"')
            return MOTECH_ERR_FORMAT;
        const char *obj = strchr(after, '{');
        const char *obj_end = obj ? strchr(obj, '}') : nullptr;
        if (!obj || !obj_end)
            return MOTECH_ERR_FORMAT;
        SteelGlyphRec *rec = &l->glyphs[gn];
        rec->ch = ch;
        if (!read_int(obj, obj_end, "x", &rec->x) || !read_int(obj, obj_end, "w", &rec->w))
            return MOTECH_ERR_FORMAT;
        ++gn;
        g = obj_end + 1;
    }
    l->pack.glyphs = l->glyphs;
    l->pack.glyph_count = (int)gcount;
    return MOTECH_OK;
}
/**
 * Frees every buffer and leaves no pack in use.
 */
void SteelPack_Unload(void)
{
    if (!g_loaded)
        return;
    UI_PixmapFree(&g_loaded->atlas);
    UI_PixmapFree(&g_loaded->font);
    UI_PixmapFree(&g_loaded->left);
    UI_PixmapFree(&g_loaded->mid);
    UI_PixmapFree(&g_loaded->right);
    free(g_loaded->icons);
    free(g_loaded->names);
    free(g_loaded->glyphs);
    free(g_loaded);
    g_loaded = nullptr;
}
/**
 * The directory holds atlas.png and atlas.json, font.png, cap-left.png, cap-middle.png and cap-right.png.
 * @param vfs the vfs
 * @return MOTECH_OK or a negative MoTechStatus
 */
int SteelPack_Load(const MoTechVfs *vfs)
{
    if (!vfs)
        return MOTECH_ERR_INVALID;
    Loaded *l = calloc(1, sizeof *l);
    if (!l)
        return MOTECH_ERR_NOMEM;
    char *json = nullptr;
    int status = read_text(vfs, PACK_DIR "atlas.json", &json);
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
    if (status == MOTECH_OK && ((int)l->left.height != l->pack.cap_h || (int)l->mid.height != l->pack.cap_h ||
                                (int)l->right.height != l->pack.cap_h))
        status = MOTECH_ERR_FORMAT;
    if (status != MOTECH_OK) {
        Loaded *keep = g_loaded;
        g_loaded = l;
        SteelPack_Unload();
        g_loaded = keep;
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
