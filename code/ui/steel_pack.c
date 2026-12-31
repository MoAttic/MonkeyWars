/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file steel_pack.c
 * @brief Loads the button pack (atlas, cap slices, font and their two JSON tables) through the VFS.
 */
#include "steel_pack.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_json.h"
#include "assets/pack_texture.h"
#include "motech/status.h"

#define PACK_DIR "textures/ui/buttons/"
#define ATLAS_JSON "data/ui/buttons/atlas.json"
#define METRICS_JSON "data/ui/buttons/cap-metrics.json"

/** The three pictures of a style. */
enum { SLICE_LEFT, SLICE_MIDDLE, SLICE_RIGHT, SLICE_COUNT };

/** The largest column, row or width a table may name, far below the range of an int. */
enum { TEXELS_MAX = 1 << 16 };

/** What a style is called in cap-metrics.json and how its files start. */
static const struct {
    const char *name, *file;
} k_styles[STEEL_STYLE_COUNT] = {
    [STEEL_STYLE_KEY] = {"key", "cap"},
    [STEEL_STYLE_PILL_RED] = {"pill-red", "pill-red"},
    [STEEL_STYLE_PILL_BLACK] = {"pill-black", "pill-black"},
};

/** The icons that are a word over slices and have no picture in the atlas. */
static const struct {
    const char *name;
    SteelStyle style;
    const char *word;
} k_drawn[] = {
    {"mouse_4", STEEL_STYLE_KEY, "MOUSE 4"},
    {"mouse_5", STEEL_STYLE_KEY, "MOUSE 5"},
    {"legacy_start", STEEL_STYLE_PILL_RED, "START"},
    {"xbox_guide", STEEL_STYLE_PILL_BLACK, "XBOX"},
};

/** The icons that show the picture of another one: the classic D pad is the D pad of every pad. */
static const struct {
    const char *name, *picture;
} k_shared[] = {
    {"legacy_dpad", "pad_dpad"},
    {"legacy_dpad_up", "pad_dpad_up"},
    {"legacy_dpad_down", "pad_dpad_down"},
    {"legacy_dpad_left", "pad_dpad_left"},
    {"legacy_dpad_right", "pad_dpad_right"},
};

enum { DRAWN = sizeof k_drawn / sizeof k_drawn[0], SHARED = sizeof k_shared / sizeof k_shared[0] };

typedef struct Loaded {
    SteelPack pack;
    Pack_Image atlas, font, slices[STEEL_STYLE_COUNT][SLICE_COUNT];
    SteelIconRec *icons;
    char (*names)[STEEL_NAME_MAX];
    SteelGlyphRec *glyphs;
} Loaded;

static Loaded *g_loaded;

/**
 * Reads one JSON file through the VFS.
 * @param vfs the vfs
 * @param path the path
 * @param out receives the document, freed with Com_JsonFree
 * @return a MoTechStatus, MOTECH_ERR_FORMAT for a text that is no JSON
 */
static int read_json(const MoTechVfs *vfs, const char *path, Com_Json **out)
{
    void *data = nullptr;
    size_t size = 0;
    const int status = motech_vfs_read(vfs, path, &data, &size);
    if (status != MOTECH_OK)
        return status;
    *out = Com_JsonParse(data, size);
    motech_vfs_free(data);
    return *out ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

/**
 * Reads and decodes one PNG of the pack.
 * @param vfs the vfs
 * @param name the start of the file name
 * @param part the end of it, without the extension
 * @param out receives the picture
 * @return a MoTechStatus
 */
static int load_png(MoTechVfs *vfs, const char *name, const char *part, Pack_Image *out)
{
    char path[96];
    const int written = snprintf(path, sizeof path, PACK_DIR "%s%s.png", name, part);
    if (written < 0 || (size_t)written >= sizeof path)
        return MOTECH_ERR_INVALID;
    return Pack_ImageLoad(vfs, path, out);
}

/**
 * Reads a whole number of a table.
 * @param object the object that holds it
 * @param key its member name
 * @param least the smallest number taken
 * @param out receives the number
 * @return true for a whole number from least to TEXELS_MAX
 */
static bool read_texels(const Com_Json *object, const char *key, int least, int *out)
{
    const Com_Json *value = Com_JsonMember(object, key);
    if (Com_JsonType(value) != COM_JSON_INTEGER)
        return false;
    const long long read = Com_JsonGetInteger(value);
    if (read < least || read > TEXELS_MAX)
        return false;
    *out = (int)read;
    return true;
}

/**
 * Tells whether a table is made for caps of STEEL_CAP_H rows.
 * @param table the table
 * @return true when it says so
 */
static bool cap_high(const Com_Json *table)
{
    int height = 0;
    return read_texels(table, "height", 0, &height) && height == STEEL_CAP_H;
}

/**
 * Reads the rectangle of a stored icon.
 * @param object the object of the icon
 * @param atlas the picture it lies in
 * @param rec receives the rectangle
 * @return true for four numbers of a rectangle inside the atlas that is a cap high and no wider than the widest cap
 */
static bool read_rect(const Com_Json *object, const Pack_Image *atlas, SteelIconRec *rec)
{
    static const char *const members[] = {"x", "y", "w", "h", nullptr};
    const bool placed = read_texels(object, "x", 0, &rec->x) && read_texels(object, "y", 0, &rec->y);
    const bool sized = read_texels(object, "w", 1, &rec->w) && read_texels(object, "h", 1, &rec->h);
    if (!Pack_JsonOnly(object, members) || !placed || !sized)
        return false;
    const bool fits = rec->w <= STEEL_CAP_MAX_W && rec->h == STEEL_CAP_H;
    const bool wide = (uint32_t)(rec->x + rec->w) <= atlas->width;
    const bool high = (uint32_t)(rec->y + rec->h) <= atlas->height;
    return fits && wide && high;
}

/**
 * Adds an icon to the table.
 * @param l the pack that is being read, with room for the icon
 * @param name its name
 * @return the record, all clear but for the name, or nullptr for a name that is too long or there already
 */
static SteelIconRec *add_icon(Loaded *l, const char *name)
{
    if (strlen(name) >= STEEL_NAME_MAX)
        return nullptr;
    for (int i = 0; i < l->pack.icon_count; ++i)
        if (strcmp(l->names[i], name) == 0)
            return nullptr;
    char *held = l->names[l->pack.icon_count];
    memcpy(held, name, strlen(name) + 1);
    SteelIconRec *rec = &l->icons[l->pack.icon_count++];
    *rec = (SteelIconRec){.name = held};
    return rec;
}

/**
 * Finds a stored icon.
 * @param l the pack
 * @param name the name
 * @return the record, or nullptr
 */
static const SteelIconRec *stored_icon(const Loaded *l, const char *name)
{
    for (int i = 0; i < l->pack.icon_count; ++i)
        if (strcmp(l->names[i], name) == 0)
            return &l->icons[i];
    return nullptr;
}

/**
 * Reads the stored icons of atlas.json.
 * @param doc the document
 * @param l the pack that is being read, its atlas in place
 * @return a MoTechStatus
 */
static int read_icons(const Com_Json *doc, Loaded *l)
{
    static const char *const members[] = {"height", "icons", nullptr};
    const Com_Json *icons = Com_JsonMember(doc, "icons");
    const size_t count = Com_JsonSize(icons);
    const bool known = Pack_JsonOnly(doc, members) && Com_JsonIsObject(icons);
    if (!known || !cap_high(doc) || count > TEXELS_MAX)
        return MOTECH_ERR_FORMAT;
    l->icons = calloc(count + DRAWN + SHARED, sizeof *l->icons);
    l->names = calloc(count + DRAWN + SHARED, sizeof *l->names);
    if (!l->icons || !l->names)
        return MOTECH_ERR_NOMEM;
    l->pack.icons = l->icons;
    for (size_t i = 0; i < count; ++i) {
        SteelIconRec *rec = add_icon(l, Com_JsonKeyAt(icons, i, nullptr));
        if (!rec || !read_rect(Com_JsonAt(icons, i), &l->atlas, rec))
            return MOTECH_ERR_FORMAT;
    }
    return MOTECH_OK;
}

/**
 * Adds the icons that are drawn from slices and those that share a picture.
 * @param l the pack that is being read, its stored icons, slices and font in place
 * @return a MoTechStatus, MOTECH_ERR_FORMAT for a word the font cannot set or a picture the atlas lacks
 */
static int add_made_icons(Loaded *l)
{
    for (int i = 0; i < DRAWN; ++i) {
        const int width = steel_word_width(&l->pack, k_drawn[i].style, k_drawn[i].word);
        SteelIconRec *rec = width > 0 ? add_icon(l, k_drawn[i].name) : nullptr;
        if (!rec)
            return MOTECH_ERR_FORMAT;
        rec->w = width;
        rec->h = STEEL_CAP_H;
        rec->style = k_drawn[i].style;
        memcpy(rec->word, k_drawn[i].word, strlen(k_drawn[i].word) + 1);
    }
    for (int i = 0; i < SHARED; ++i) {
        const SteelIconRec *picture = stored_icon(l, k_shared[i].picture);
        SteelIconRec *rec = picture ? add_icon(l, k_shared[i].name) : nullptr;
        if (!rec)
            return MOTECH_ERR_FORMAT;
        const char *name = rec->name;
        *rec = *picture;
        rec->name = name;
    }
    return MOTECH_OK;
}

/**
 * Reads a letter of the font.
 * @param name its name, one character
 * @param length the bytes of the name
 * @param object its column and width
 * @param font the picture of the font
 * @param rec receives the letter
 * @return true for one printed character inside the picture
 */
static bool read_glyph(const char *name, size_t length, const Com_Json *object, const Pack_Image *font, SteelGlyphRec *rec)
{
    static const char *const members[] = {"x", "w", nullptr};
    const char *after = name;
    if (length == 0)
        return false;
    rec->ch = steel_next_char(&after);
    if (after != name + length || rec->ch <= ' ')
        return false;
    const bool placed = read_texels(object, "x", 0, &rec->x) && read_texels(object, "w", 1, &rec->w);
    return Pack_JsonOnly(object, members) && placed && (uint32_t)(rec->x + rec->w) <= font->width;
}

/**
 * Reads the font of cap-metrics.json. The space joins the letters with its width.
 * @param font the object of the font
 * @param l the pack that is being read, its font picture in place
 * @return a MoTechStatus
 */
static int read_font(const Com_Json *font, Loaded *l)
{
    static const char *const members[] = {"height", "top", "space", "glyphs", nullptr};
    const Com_Json *glyphs = Com_JsonMember(font, "glyphs");
    const size_t count = Com_JsonSize(glyphs);
    int top = 0, space = 0;
    const bool known = Pack_JsonOnly(font, members) && Com_JsonIsObject(glyphs);
    const bool sized = read_texels(font, "top", 0, &top) && read_texels(font, "space", 1, &space);
    if (!known || !sized || count > TEXELS_MAX)
        return MOTECH_ERR_FORMAT;
    if (!cap_high(font) || top != 0 || l->font.height != STEEL_CAP_H)
        return MOTECH_ERR_FORMAT;
    l->glyphs = calloc(count + 1, sizeof *l->glyphs);
    if (!l->glyphs)
        return MOTECH_ERR_NOMEM;
    for (size_t i = 0; i < count; ++i) {
        size_t length = 0;
        const char *name = Com_JsonKeyAt(glyphs, i, &length);
        if (!read_glyph(name, length, Com_JsonAt(glyphs, i), &l->font, &l->glyphs[i]))
            return MOTECH_ERR_FORMAT;
    }
    l->glyphs[count] = (SteelGlyphRec){.ch = ' ', .w = space};
    l->pack.glyphs = l->glyphs;
    l->pack.glyph_count = (int)count + 1;
    return MOTECH_OK;
}

/**
 * Tells whether a picture is a slice of a cap.
 * @param image the picture
 * @param width the width its table names
 * @return true for a picture of that width, a cap high
 */
static bool is_slice(const Pack_Image *image, int width)
{
    return image->width == (uint32_t)width && image->height == STEEL_CAP_H;
}

/**
 * Reads the measures of a style and joins them with its three pictures.
 * @param object the object of the style
 * @param images the left, the middle and the right picture
 * @param out receives the slices
 * @return true for measures that match the pictures and a narrowest cap that holds both ends
 */
static bool read_style(const Com_Json *object, const Pack_Image images[SLICE_COUNT], SteelSlices *out)
{
    static const char *const members[] = {"left", "middle", "right", "least", "pad", nullptr};
    const bool ends = read_texels(object, "left", 1, &out->left_w) && read_texels(object, "right", 1, &out->right_w);
    const bool rest = read_texels(object, "middle", 1, &out->mid_w) && read_texels(object, "pad", 0, &out->pad);
    if (!Pack_JsonOnly(object, members) || !ends || !rest)
        return false;
    if (!read_texels(object, "least", out->left_w + out->right_w, &out->least_w) || out->least_w > STEEL_CAP_MAX_W)
        return false;
    out->left = images[SLICE_LEFT].rgba;
    out->mid = images[SLICE_MIDDLE].rgba;
    out->right = images[SLICE_RIGHT].rgba;
    return is_slice(&images[SLICE_LEFT], out->left_w) && is_slice(&images[SLICE_MIDDLE], out->mid_w) &&
           is_slice(&images[SLICE_RIGHT], out->right_w);
}

/**
 * Reads cap-metrics.json.
 * @param doc the document
 * @param l the pack that is being read, its pictures in place
 * @return a MoTechStatus
 */
static int read_metrics(const Com_Json *doc, Loaded *l)
{
    static const char *const members[] = {"height", "slices", "font", nullptr};
    const Com_Json *slices = Com_JsonMember(doc, "slices");
    if (!Pack_JsonOnly(doc, members) || !cap_high(doc) || Com_JsonSize(slices) != STEEL_STYLE_COUNT)
        return MOTECH_ERR_FORMAT;
    for (int i = 0; i < STEEL_STYLE_COUNT; ++i)
        if (!read_style(Com_JsonMember(slices, k_styles[i].name), l->slices[i], &l->pack.slices[i]))
            return MOTECH_ERR_FORMAT;
    return read_font(Com_JsonMember(doc, "font"), l);
}

/**
 * Reads every picture of the pack.
 * @param vfs the vfs
 * @param l the pack that is being read
 * @return a MoTechStatus
 */
static int load_pictures(MoTechVfs *vfs, Loaded *l)
{
    static const char *const parts[SLICE_COUNT] = {"-left", "-middle", "-right"};
    int status = load_png(vfs, "atlas", "", &l->atlas);
    if (status == MOTECH_OK)
        status = load_png(vfs, "font", "", &l->font);
    for (int i = 0; i < STEEL_STYLE_COUNT * SLICE_COUNT && status == MOTECH_OK; ++i) {
        const int style = i / SLICE_COUNT, part = i % SLICE_COUNT;
        status = load_png(vfs, k_styles[style].file, parts[part], &l->slices[style][part]);
    }
    l->pack.atlas = l->atlas.rgba;
    l->pack.atlas_w = (int)l->atlas.width;
    l->pack.atlas_h = (int)l->atlas.height;
    l->pack.font = l->font.rgba;
    l->pack.font_w = (int)l->font.width;
    return status;
}

/**
 * Frees one loaded pack and every buffer of it.
 * @param l the pack, may be nullptr
 */
static void loaded_free(Loaded *l)
{
    if (!l)
        return;
    steel_sheet_free(l->pack.sheet);
    Pack_ImageFree(&l->atlas);
    Pack_ImageFree(&l->font);
    for (int i = 0; i < STEEL_STYLE_COUNT * SLICE_COUNT; ++i)
        Pack_ImageFree(&l->slices[i / SLICE_COUNT][i % SLICE_COUNT]);
    free(l->icons);
    free(l->names);
    free(l->glyphs);
    free(l);
}

/**
 * Reads the whole pack and builds its sheet.
 * @param vfs the vfs
 * @param l the pack that is being read
 * @return a MoTechStatus, MOTECH_ERR_FORMAT for a pack that is not whole
 */
static int load_all(MoTechVfs *vfs, Loaded *l)
{
    int status = load_pictures(vfs, l);
    if (status != MOTECH_OK)
        return status;
    Com_Json *atlas = nullptr, *metrics = nullptr;
    status = read_json(vfs, ATLAS_JSON, &atlas);
    if (status == MOTECH_OK)
        status = read_json(vfs, METRICS_JSON, &metrics);
    if (status == MOTECH_OK)
        status = read_icons(atlas, l);
    if (status == MOTECH_OK)
        status = read_metrics(metrics, l);
    Com_JsonFree(atlas);
    Com_JsonFree(metrics);
    if (status == MOTECH_OK)
        status = add_made_icons(l);
    if (status == MOTECH_OK && !steel_pack_complete(&l->pack))
        status = MOTECH_ERR_FORMAT;
    return status == MOTECH_OK ? steel_sheet_build(&l->pack, &l->pack.sheet) : status;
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
 * Reads the pack. One that is refused leaves the pack in use as it is.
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
    const int status = load_all(vfs, l);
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
