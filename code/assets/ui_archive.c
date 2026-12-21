/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ui_archive.h"

#include <stdlib.h>
#include <string.h>

/* Why the last decode refused, for the loader's log line. */
static const char *g_refusal = "";
#define REFUSE(why) (g_refusal = (why), false)
const char *native_ui_archive_refusal(void) { return g_refusal; }

static uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}
static int32_t bes32(const uint8_t *p) { return (int32_t)be32(p); }
static int16_t bes16(const uint8_t *p) { return (int16_t)be16(p); }

/* [offset, offset + len) lies inside a buffer of size bytes, both non negative. */
static bool span_ok(int64_t offset, int64_t len, size_t size)
{
    return offset >= 0 && len >= 0 && (uint64_t)offset <= size && (uint64_t)len <= size - (uint64_t)offset;
}

static void *alloc_array(size_t count, size_t each)
{
    if (!count || !each || count > SIZE_MAX / each) return NULL;
    return calloc(count, each);
}

/* A section named by the header: offset and length inside the archive, length a whole number of records. */
static bool section_ok(int32_t offset, int32_t len, size_t size, int32_t record)
{
    return span_ok(offset, len, size) && (record <= 0 || len % record == 0) && offset % 4 == 0;
}

static bool decode_header(NativeUiHeader *h, const uint8_t *data, size_t size)
{
    int32_t word[21];
    if (size < NATIVE_UI_HEADER_BYTES) return false;
    for (int i = 0; i < 21; i++) word[i] = bes32(data + 4 * i);
    *h = (NativeUiHeader){word[0], word[1], word[2], word[3], word[4], word[5], word[6], word[7], word[8], word[9],
                        word[10], word[11], word[12], word[13], word[14], word[15], word[16], word[17], word[18],
                        word[19], word[20]};
    return section_ok(h->textureTable, h->textureTableLen, size, NATIVE_UI_TEXTURE_BYTES) &&
           section_ok(h->fontTable, h->fontTableLen, size, NATIVE_UI_FONT_BYTES) &&
           section_ok(h->fontClutTable, h->fontClutTableLen, size, 4) &&
           section_ok(h->fontData, h->fontDataLen, size, 0) &&
           section_ok(h->languageTable, h->languageTableLen, size, NATIVE_UI_LANGUAGE_BYTES) &&
           span_ok(h->stringTable, h->stringTableLen, size) &&
           section_ok(h->screenTable, h->screenTableLen, size, NATIVE_UI_SCREEN_BYTES) &&
           section_ok(h->screenData, h->screenDataLen, size, 0) &&
           section_ok(h->textureData, h->textureDataLen, size, 0) &&
           span_ok(h->charData, h->charDataLen, size);
}

static bool decode_textures(NativeUiArchive *a, const uint8_t *data)
{
    const NativeUiHeader *h = &a->header;
    a->textureCount = (uint32_t)h->textureTableLen / NATIVE_UI_TEXTURE_BYTES;
    if (!a->textureCount) return true;
    a->textures = alloc_array(a->textureCount, sizeof *a->textures);
    if (!a->textures) return false;
    for (uint32_t i = 0; i < a->textureCount; i++) {
        const uint8_t *r = data + h->textureTable + (size_t)i * NATIVE_UI_TEXTURE_BYTES;
        NativeUiTexture *t = &a->textures[i];
        int64_t pixels;
        t->bitsPerPixel = bes16(r + 8);
        t->width = bes16(r + 10);
        t->height = bes16(r + 12);
        t->clutColors = bes16(r + 14);
        t->flags = be16(r + 16);
        t->imageOffset = bes32(r + 20);
        t->clutOffset = bes32(r + 24);
        if (t->bitsPerPixel != 4 && t->bitsPerPixel != 8 && t->bitsPerPixel != 16 && t->bitsPerPixel != 32) return false;
        if (t->width < 0 || t->height < 0 || t->clutColors < 0) return false;
        /* every row is padded to a multiple of 8 bytes, the texture memory's row width: 8 pixels at 8 bits, 16 at 4,
         * 4 at 16 and 2 at 32 */
        pixels = ((int64_t)t->width * t->bitsPerPixel + 63) / 64 * 8 * t->height;
        if (!span_ok(t->imageOffset, pixels, (size_t)h->textureDataLen)) return false;
        if (!span_ok(t->clutOffset, (int64_t)t->clutColors * 2, (size_t)h->textureDataLen)) return false;
    }
    return true;
}

static bool decode_fonts(NativeUiArchive *a, const uint8_t *data)
{
    const NativeUiHeader *h = &a->header;
    uint32_t clutWords = (uint32_t)h->fontClutTableLen / 4, clutBase = 0;
    a->fontCount = (uint32_t)h->fontTableLen / NATIVE_UI_FONT_BYTES;
    if (!a->fontCount) return true;
    a->fonts = alloc_array(a->fontCount, sizeof *a->fonts);
    if (!a->fonts) return false;
    for (uint32_t i = 0; i < a->fontCount; i++) {
        const uint8_t *r = data + h->fontTable + (size_t)i * NATIVE_UI_FONT_BYTES;
        NativeUiFont *f = &a->fonts[i];
        int32_t glyphTable = bes32(r + 20);
        f->clutColors = bes16(r + 8);
        f->verticalOffset = bes16(r + 10);
        f->lineHeight = bes16(r + 12);
        f->bitmapCount = bes16(r + 14);
        f->letterSpacing = bes16(r + 16);
        if (f->clutColors < 0 || f->clutColors > 256 || f->bitmapCount < 0) return false;
        f->clutStride = ((int32_t)f->clutColors * 2 + 7) & ~7;
        if (!span_ok(glyphTable, (int64_t)NATIVE_UI_GLYPHS * 8, (size_t)h->fontDataLen)) return false;
        for (int g = 0; g < NATIVE_UI_GLYPHS; g++) {
            const uint8_t *p = data + h->fontData + glyphTable + 8 * g;
            NativeUiGlyph *glyph = &f->glyphs[g];
            glyph->bitmap = be32(p);
            glyph->width = (int8_t)p[4];
            glyph->height = (int8_t)p[5];
            glyph->offsetX = (int8_t)p[6];
            glyph->offsetY = (int8_t)p[7];
            if (glyph->bitmap > (uint32_t)h->charDataLen) return false;
        }
        if (f->bitmapCount > 0) {
            int32_t offset;
            size_t bytes = (size_t)f->bitmapCount * (size_t)f->clutStride;
            if (clutBase >= clutWords) return false;
            offset = bes32(data + h->fontClutTable + 4 * (size_t)clutBase);
            if (!span_ok(offset, (int64_t)bytes, (size_t)h->charDataLen)) return false;
            f->clut = malloc(bytes);
            if (!f->clut) return false;
            memcpy(f->clut, data + h->charData + offset, bytes);
            clutBase += (uint32_t)f->bitmapCount;
        }
    }
    return true;
}

static bool decode_languages(NativeUiArchive *a, const uint8_t *data)
{
    const NativeUiHeader *h = &a->header;
    a->languageCount = (uint32_t)h->languageTableLen / NATIVE_UI_LANGUAGE_BYTES;
    if (!a->languageCount) return true;
    a->languages = alloc_array(a->languageCount, sizeof *a->languages);
    if (!a->languages) return false;
    for (uint32_t i = 0; i < a->languageCount; i++) {
        const uint8_t *r = data + h->languageTable + (size_t)i * NATIVE_UI_LANGUAGE_BYTES;
        NativeUiStringTable *t = &a->languages[i];
        int32_t start = bes32(r), count = bes32(r + 4), end = h->stringTableLen;
        int32_t index = 1;
        if (i + 1 < a->languageCount) end = bes32(data + h->languageTable + (size_t)(i + 1) * NATIVE_UI_LANGUAGE_BYTES);
        if (start < 0 || end < start || end > h->stringTableLen || count < 0 || count > end - start) return false;
        t->count = count;
        t->textLen = end - start;
        if (!count) continue;
        t->text = malloc((size_t)t->textLen);
        t->strings = alloc_array((size_t)count, sizeof *t->strings);
        if (!t->text || !t->strings) return false;
        memcpy(t->text, data + h->stringTable + start, (size_t)t->textLen);
        t->strings[0] = t->text;
        for (int32_t c = 0; c + 1 < t->textLen && index < count; c++) {
            if (!t->text[c]) t->strings[index++] = t->text + c + 1;
        }
        /* every string needs its terminator: the last one ends at a NUL inside the section */
        if (index != count || !memchr(t->strings[count - 1], 0, (size_t)(t->text + t->textLen - t->strings[count - 1]))) {
            return false;
        }
    }
    return true;
}

static bool decode_screen_table(NativeUiArchive *a, const uint8_t *data)
{
    const NativeUiHeader *h = &a->header;
    a->screenCount = (uint32_t)h->screenTableLen / NATIVE_UI_SCREEN_BYTES;
    if (!a->screenCount) return true;
    a->screens = alloc_array(a->screenCount, sizeof *a->screens);
    if (!a->screens) return false;
    for (uint32_t i = 0; i < a->screenCount; i++) {
        const uint8_t *r = data + h->screenTable + (size_t)i * NATIVE_UI_SCREEN_BYTES;
        NativeUiScreen *s = &a->screens[i];
        s->offset = bes32(r);
        s->size = bes32(r + 4);
        if (!span_ok(s->offset, s->size, (size_t)h->screenDataLen) || s->offset % 4 || s->size % 4) return false;
    }
    return true;
}

/* Words of widget tail that follow the 0x2C byte header, or -1 for a type the archive does not hold. These are the
 * record sizes the manifest layouts name (menu_archive_widget_pages): the 36 pages tile exactly with them. */
static int tail_words(unsigned type, unsigned flags)
{
    (void)flags;
    switch (type) {
    case 1: return 0;
    case 2: return 8;
    case 3: return 1;
    case 4: return 4;
    case 6: return 4;
    case 8: return 3;
    case 9: return 6;
    default: return -1;
    }
}

/* The page-relative offset a stored widget link names, or -1. stored is relative to the first screen's start. */
static int64_t link_offset(uint32_t stored, int64_t pageBase, int32_t pageSize)
{
    int64_t rel = (int64_t)stored - pageBase;
    if (rel < 0 || rel > (int64_t)pageSize - NATIVE_UI_WIDGET_HEADER_BYTES || rel % 4) return -1;
    return rel;
}

typedef struct {
    uint32_t parent, next, child;   /* raw stored words */
} RawLinks;

static bool decode_widget(NativeUiWidget *w, RawLinks *raw, const uint8_t *page, uint32_t offset, int32_t pageSize,
                          const NativeUiArchive *a)
{
    const uint8_t *r = page + offset;
    int words;
    w->offset = offset;
    raw->parent = be32(r);
    raw->next = be32(r + 4);
    raw->child = be32(r + 8);
    w->id = be16(r + 12);
    w->type = be16(r + 14);
    w->alpha = r[16];
    w->alpha2 = r[17];
    w->flags = be16(r + 18);
    for (int i = 0; i < 6; i++) w->rect[i] = bes16(r + 20 + 2 * i);
    {
        uint32_t sx = be32(r + 32), sy = be32(r + 36);
        memcpy(&w->scaleX, &sx, sizeof sx);
        memcpy(&w->scaleY, &sy, sizeof sy);
    }
    w->word28 = be32(r + 40);
    words = tail_words(w->type, w->flags);
    if (words < 0) return REFUSE("widget type not held by the archive");
    if ((int64_t)offset + NATIVE_UI_WIDGET_HEADER_BYTES + 4 * (int64_t)words > pageSize) return REFUSE("widget record runs past its screen");
    w->tailWords = (uint32_t)words;
    for (int i = 0; i < words; i++) w->tail[i] = be32(r + NATIVE_UI_WIDGET_HEADER_BYTES + 4 * i);
    memcpy(w->tailRaw, r + NATIVE_UI_WIDGET_HEADER_BYTES, 4 * (size_t)words);
    if ((w->flags & NATIVE_UI_WIDGET_FLAG_LINKS) && (words < 4 || w->type == 8)) return REFUSE("widget link flag on a record without link words");
    /* The Original archive has image widgets naming no texture: the loader has always read those as texture 0. */
    if (w->type == 3 && (int32_t)w->tail[0] < 0) w->tail[0] = 0;
    if (w->type == 3 && w->tail[0] >= a->textureCount) w->tail[0] = 0;
    if (w->type == 4) w->tail[3] = 0; /* the text pointer cache, filled at run time */
    if (w->type == 8) {
        for (int i = 0; i < 3; i++) {
            uint32_t packed = w->tail[i];
            w->ref[i].screen = (uint16_t)(packed >> 16);
            w->ref[i].offset = (uint16_t)(packed & 0xFFFF);
            if (!packed) continue;
            if (w->ref[i].screen >= a->screenCount || (int32_t)w->ref[i].offset >= a->screens[w->ref[i].screen].size) {
                return REFUSE("button reference names a byte past its screen");
            }
        }
    }
    return true;
}

/* Decodes the widget tree of screen s: a walk of next and child links where every record is visited once, so a
 * cycle or a record two parents share fails. Links resolve to pointers into the one array once its size is known. */
static bool decode_screen_tree(NativeUiArchive *a, uint32_t index, const uint8_t *data)
{
    const NativeUiHeader *h = &a->header;
    NativeUiScreen *s = &a->screens[index];
    const uint8_t *page = data + h->screenData + s->offset;
    int64_t pageBase = (int64_t)s->offset - a->screens[0].offset;
    size_t capacity = (size_t)s->size / NATIVE_UI_WIDGET_HEADER_BYTES, slots = (size_t)s->size / 4 + 1;
    size_t depth = 0, count = 0;
    uint32_t *stack = NULL, *seen = NULL;
    RawLinks *raw = NULL;
    NativeUiWidget *widgets = NULL;
    bool ok = false;
    if (s->size < NATIVE_UI_WIDGET_HEADER_BYTES) return true; /* a page with no widget tree */
    stack = alloc_array(2 * capacity + 1, sizeof *stack);
    seen = alloc_array(slots, sizeof *seen); /* widget index + 1 per page word, 0 = none */
    raw = alloc_array(capacity, sizeof *raw);
    widgets = alloc_array(capacity, sizeof *widgets);
    if (!stack || !seen || !raw || !widgets) goto done;
    stack[depth++] = 0;
    while (depth) {
        uint32_t offset = stack[--depth];
        NativeUiWidget *w;
        if (seen[offset / 4] || count == capacity) {
            g_refusal = "widget record reached twice";
            goto done;
        } /* shared record, cycle, or more records than fit */
        w = &widgets[count];
        if (!decode_widget(w, &raw[count], page, offset, s->size, a)) goto done;
        seen[offset / 4] = (uint32_t)++count;
        if (raw[count - 1].next) {
            int64_t rel = link_offset(raw[count - 1].next, pageBase, s->size);
            if (rel < 0 || depth >= 2 * capacity) {
                g_refusal = "next link names no record";
                goto done;
            }
            stack[depth++] = (uint32_t)rel;
        }
        if (raw[count - 1].child) {
            int64_t rel = link_offset(raw[count - 1].child, pageBase, s->size);
            if (rel < 0 || depth >= 2 * capacity) {
                g_refusal = "child link names no record";
                goto done;
            }
            stack[depth++] = (uint32_t)rel;
        }
    }
    for (size_t i = 0; i < count; i++) {
        NativeUiWidget *w = &widgets[i];
        uint32_t stored[6];
        NativeUiWidget **out[6] = {&w->parent, &w->next, &w->child, &w->extra, NULL, NULL};
        size_t n = 0;
        stored[n] = raw[i].parent;
        /* a leaf of type 2 carries no parent link, as the original loader clears it */
        if (w->type == 2 && !raw[i].next && !raw[i].child) stored[n] = 0;
        n++;
        stored[n++] = raw[i].next;
        stored[n++] = raw[i].child;
        stored[n++] = (w->type == 2) ? w->tail[6] : 0;
        for (size_t k = 0; k < n; k++) {
            int64_t rel;
            uint32_t at;
            if (!stored[k]) continue;
            rel = link_offset(stored[k], pageBase, s->size);
            at = rel < 0 ? 0 : seen[rel / 4];
            if (k == 3 && (rel < 0 || !at)) continue; /* an extra word that names no record has always read as none */
            if (rel < 0 || !at) {
                g_refusal = "parent, next or child link names no record";
                goto done;
            }
            *out[k] = &widgets[at - 1];
        }
        if (w->flags & NATIVE_UI_WIDGET_FLAG_LINKS) {
            for (int k = 0; k < 4; k++) {
                int64_t rel;
                uint32_t at;
                if (!w->tail[k]) continue;
                rel = link_offset(w->tail[k], pageBase, s->size);
                at = rel < 0 ? 0 : seen[rel / 4];
                if (rel < 0 || !at) {
                    g_refusal = "link word names no record";
                    goto done;
                }
                w->link[k] = &widgets[at - 1];
            }
        }
    }
    s->widgets = widgets;
    s->widgetCount = (uint32_t)count;
    widgets = NULL;
    ok = true;
done:
    free(stack);
    free(seen);
    free(raw);
    free(widgets);
    return ok;
}

void native_ui_archive_free(NativeUiArchive *a)
{
    if (!a) return;
    for (uint32_t i = 0; a->screens && i < a->screenCount; i++) free(a->screens[i].widgets);
    for (uint32_t i = 0; a->languages && i < a->languageCount; i++) {
        free(a->languages[i].text);
        free(a->languages[i].strings);
    }
    for (uint32_t i = 0; a->fonts && i < a->fontCount; i++) free(a->fonts[i].clut);
    free(a->screens);
    free(a->languages);
    free(a->fonts);
    free(a->textures);
    free(a);
}

NativeUiArchive *native_ui_archive_decode(const uint8_t *data, size_t size)
{
    NativeUiArchive *a;
    if (!data) return NULL;
    a = calloc(1, sizeof *a);
    if (!a) return NULL;
    if (!decode_header(&a->header, data, size) || !decode_textures(a, data) || !decode_fonts(a, data) ||
        !decode_languages(a, data) || !decode_screen_table(a, data)) {
        native_ui_archive_free(a);
        return NULL;
    }
    for (uint32_t i = 0; i < a->screenCount; i++) {
        if (!decode_screen_tree(a, i, data)) {
            native_ui_archive_free(a);
            return NULL;
        }
    }
    return a;
}

NativeUiWidget *native_ui_screen_clone(const NativeUiArchive *a, uint32_t screen, uint32_t *count)
{
    const NativeUiScreen *s;
    NativeUiWidget *copy;
    if (!a || screen >= a->screenCount || !a->screens[screen].widgets) return NULL;
    s = &a->screens[screen];
    copy = alloc_array(s->widgetCount, sizeof *copy);
    if (!copy) return NULL;
    for (uint32_t i = 0; i < s->widgetCount; i++) {
        const NativeUiWidget *from = &s->widgets[i];
        NativeUiWidget *to = &copy[i];
        *to = *from;
#define REBASE(p) do { if (from->p) to->p = copy + (from->p - s->widgets); } while (0)
        REBASE(parent);
        REBASE(next);
        REBASE(child);
        REBASE(extra);
        for (int k = 0; k < 4; k++) REBASE(link[k]);
#undef REBASE
    }
    if (count) *count = s->widgetCount;
    return copy;
}

void native_ui_widgets_free(NativeUiWidget *widgets) { free(widgets); }

static void put_u16(uint8_t *p, uint16_t v) { memcpy(p, &v, sizeof v); }
static void put_u32(uint8_t *p, uint32_t v) { memcpy(p, &v, sizeof v); }

bool native_ui_screen_emit(const NativeUiArchive *a, uint32_t screen, uint8_t *dst, size_t bytes, uint32_t guestBase,
                         NativeUiResolveRef resolve, void *context)
{
    const NativeUiScreen *s;
    if (!a || !dst || screen >= a->screenCount) return false;
    s = &a->screens[screen];
    if (!s->widgets || bytes != (size_t)s->size || (uint64_t)guestBase + bytes > 0x100000000ull) return false;
    memset(dst, 0, bytes);
    for (uint32_t i = 0; i < s->widgetCount; i++) {
        const NativeUiWidget *w = &s->widgets[i];
        uint8_t *r = dst + w->offset;
        uint32_t name = 0;
        if (w->parent) name = guestBase + w->parent->offset;
        /* a widget with no stored parent in the first screen has always named the page start there */
        else if (w->type != 2 && s->offset == a->screens[0].offset) name = guestBase;
        put_u32(r, name);
        put_u32(r + 4, w->next ? guestBase + w->next->offset : 0);
        put_u32(r + 8, w->child ? guestBase + w->child->offset : 0);
        put_u16(r + 12, w->id);
        put_u16(r + 14, w->type);
        r[16] = w->alpha;
        r[17] = w->alpha2;
        put_u16(r + 18, (uint16_t)(w->flags | (w->type == 2 ? 0x800 : 0)));
        for (int k = 0; k < 6; k++) put_u16(r + 20 + 2 * k, (uint16_t)w->rect[k]);
        {
            uint32_t bits;
            memcpy(&bits, &w->scaleX, sizeof bits);
            put_u32(r + 32, bits);
            memcpy(&bits, &w->scaleY, sizeof bits);
            put_u32(r + 36, bits);
        }
        put_u32(r + 40, w->word28);
        if (w->type == 4) {
            /* six bytes, one halfword, one word, and the cached text pointer word cleared */
            memcpy(r + NATIVE_UI_WIDGET_HEADER_BYTES, w->tailRaw, 6);
            put_u16(r + NATIVE_UI_WIDGET_HEADER_BYTES + 6, be16(w->tailRaw + 6));
            put_u32(r + NATIVE_UI_WIDGET_HEADER_BYTES + 8, be32(w->tailRaw + 8));
        } else {
            for (uint32_t k = 0; k < w->tailWords; k++) put_u32(r + NATIVE_UI_WIDGET_HEADER_BYTES + 4 * k, w->tail[k]);
        }
        if (w->flags & NATIVE_UI_WIDGET_FLAG_LINKS) {
            for (int k = 0; k < 4; k++) {
                put_u32(r + NATIVE_UI_WIDGET_HEADER_BYTES + 4 * k, w->link[k] ? guestBase + w->link[k]->offset : 0);
            }
        }
        if (w->type == 2) put_u32(r + NATIVE_UI_WIDGET_HEADER_BYTES + 24, w->extra ? guestBase + w->extra->offset : 0);
        if (w->type == 8) {
            for (int k = 0; k < 3; k++) {
                uint32_t value = 0;
                if ((w->ref[k].screen || w->ref[k].offset) && resolve) {
                    value = resolve(context, w->ref[k].screen, w->ref[k].offset);
                }
                put_u32(r + NATIVE_UI_WIDGET_HEADER_BYTES + 4 * k, value);
            }
        }
    }
    return true;
}

size_t native_ui_archive_bytes(const NativeUiArchive *a)
{
    size_t bytes;
    if (!a) return 0;
    bytes = sizeof *a + a->textureCount * sizeof *a->textures + a->fontCount * sizeof *a->fonts +
            a->languageCount * sizeof *a->languages + a->screenCount * sizeof *a->screens;
    for (uint32_t i = 0; i < a->fontCount; i++) {
        bytes += (size_t)a->fonts[i].bitmapCount * (size_t)a->fonts[i].clutStride;
    }
    for (uint32_t i = 0; i < a->languageCount; i++) {
        bytes += (size_t)a->languages[i].textLen + (size_t)a->languages[i].count * sizeof(char *);
    }
    for (uint32_t i = 0; i < a->screenCount; i++) bytes += a->screens[i].widgetCount * sizeof(NativeUiWidget);
    return bytes;
}

const char *native_ui_string(const NativeUiArchive *a, uint32_t language, int32_t index)
{
    if (!a || language >= a->languageCount || index < 0 || index >= a->languages[language].count) return NULL;
    return a->languages[language].strings[index];
}
