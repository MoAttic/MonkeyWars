/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Unit test of the native UI archive decoder. The decoder source is included so every allocation it makes is
 * counted: each failing input must leave nothing allocated, and an allocation that fails at any point must leave
 * nothing behind. N64C_UI_ARCHIVE_ROM names a user ROM: the Original archive at ROM 0x200000 then decodes too. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static long g_live, g_calls, g_failAt;
static void *test_calloc(size_t n, size_t each)
{
    if (g_failAt && ++g_calls == g_failAt) return NULL;
    void *p = calloc(n, each);
    if (p) g_live++;
    return p;
}
static void *test_malloc(size_t n)
{
    if (g_failAt && ++g_calls == g_failAt) return NULL;
    void *p = malloc(n);
    if (p) g_live++;
    return p;
}
static void test_free(void *p)
{
    if (p) g_live--;
    free(p);
}
#define calloc test_calloc
#define malloc test_malloc
#define free test_free
#include "../../code/assets/ui_archive.c"
#undef calloc
#undef malloc
#undef free

#define CHECK(condition) do { \
    if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } \
} while (0)

enum {
    TEXTURES = 0x54, FONTS = 0x8C, CLUTS = 0xAC, GLYPHS = 0xB0, LANGS = 0x3B0, STRINGS = 0x3B8, SCREENS = 0x3C0,
    PAGES = 0x3D8, PAGE0 = 0x98, PAGE1 = 0x38, TEXDATA = 0x4A8, CHARS = 0x4E8, TOTAL = 0x508
};

static void put32(uint8_t *b, size_t at, uint32_t v)
{
    b[at] = (uint8_t)(v >> 24); b[at + 1] = (uint8_t)(v >> 16); b[at + 2] = (uint8_t)(v >> 8); b[at + 3] = (uint8_t)v;
}
static void put16(uint8_t *b, size_t at, unsigned v) { b[at] = (uint8_t)(v >> 8); b[at + 1] = (uint8_t)v; }

static void put_widget(uint8_t *page, uint32_t at, uint32_t parent, uint32_t next, uint32_t child, unsigned id,
                       unsigned type)
{
    put32(page, at, parent);
    put32(page, at + 4, next);
    put32(page, at + 8, child);
    put16(page, at + 12, id);
    put16(page, at + 14, type);
    put32(page, at + 32, 0x3F800000);
    put32(page, at + 36, 0x3F800000);
}

/* A small archive with the Original's layout: two textures, one font, one language of three strings, two screens.
 * Screen 0 is a container (offset 0) whose child is a text widget (0x2C) followed by an image widget (0x68). */
static void build(uint8_t *a)
{
    uint8_t *page0 = a + PAGES, *page1 = a + PAGES + PAGE0;
    memset(a, 0, TOTAL);
    {
        const uint32_t hdr[21] = {TEXTURES, 56, FONTS, 32, CLUTS, 4, GLYPHS, 768, LANGS, 8, STRINGS, 8, SCREENS, 24,
                                  PAGES, PAGE0 + PAGE1, TEXDATA, 64, CHARS, 32, 0xFFFFFFFFu};
        for (int i = 0; i < 21; i++) put32(a, 4 * (size_t)i, hdr[i]);
    }
    /* texture 0: 8 bit 4x4 with 4 colours, texture 1: 4 bit 8x4 with 2 colours */
    put16(a, TEXTURES + 8, 8); put16(a, TEXTURES + 10, 4); put16(a, TEXTURES + 12, 4); put16(a, TEXTURES + 14, 4);
    put32(a, TEXTURES + 20, 0); put32(a, TEXTURES + 24, 16);
    put16(a, TEXTURES + 28 + 8, 4); put16(a, TEXTURES + 28 + 10, 8); put16(a, TEXTURES + 28 + 12, 4);
    put16(a, TEXTURES + 28 + 14, 2); put32(a, TEXTURES + 28 + 20, 24); put32(a, TEXTURES + 28 + 24, 40);
    /* font: 4 colours, one bitmap, glyph table at 0 */
    put16(a, FONTS + 8, 4); put16(a, FONTS + 10, 1); put16(a, FONTS + 12, 12); put16(a, FONTS + 14, 1);
    put16(a, FONTS + 16, 2); put32(a, FONTS + 20, 0);
    put32(a, CLUTS, 8);
    for (int i = 0; i < 8; i++) a[CHARS + 8 + i] = (uint8_t)(0xA0 + i);
    put32(a, GLYPHS, 16); a[GLYPHS + 4] = 5; a[GLYPHS + 5] = 7; a[GLYPHS + 6] = (uint8_t)-1; a[GLYPHS + 7] = 2;
    /* strings "AB" "CD" "E" */
    put32(a, LANGS, 0); put32(a, LANGS + 4, 3);
    memcpy(a + STRINGS, "AB\0CD\0E\0", 8);
    put32(a, SCREENS, 0); put32(a, SCREENS + 4, PAGE0);
    put32(a, SCREENS + 12, PAGE0); put32(a, SCREENS + 16, PAGE1);
    put_widget(page0, 0, 0, 0, 0x2C, 1, 1);
    put_widget(page0, 0x2C, 0, 0x68, 0, 2, 4);
    put32(page0, 0x2C + 0x2C, 0x00010203); put32(page0, 0x2C + 0x30, 7);
    put_widget(page0, 0x68, 0, 0, 0, 3, 3);
    put32(page0, 0x68 + 0x2C, 1); /* texture 1 */
    /* screen 1: one button (type 8) naming byte 0x10 of screen 0, byte 4 of itself and nothing */
    put_widget(page1, 0, 0, 0, 0, 4, 8);
    put32(page1, 0x2C, 0x00000010);
    put32(page1, 0x30, 0x00010004);
}

static uint32_t resolve_reference(void *context, uint32_t screen, uint32_t offset)
{
    ++*(int *)context;
    return 0x1000u + screen * 0x100u + offset;
}

static NativeUiArchive *decode_exact(const uint8_t *a, size_t n)
{
    uint8_t *copy = malloc(n ? n : 1); /* exact size, so a read past n is an ASan report */
    NativeUiArchive *r;
    memcpy(copy, a, n);
    r = native_ui_archive_decode(copy, n);
    free(copy);
    return r;
}

static int check_valid(void)
{
    uint8_t a[TOTAL];
    NativeUiArchive *d;
    NativeUiWidget *copy;
    uint32_t count = 0;
    build(a);
    d = decode_exact(a, TOTAL);
    CHECK(d && g_live > 0);
    CHECK(d->textureCount == 2 && d->textures[0].width == 4 && d->textures[0].clutOffset == 16);
    CHECK(d->textures[1].bitsPerPixel == 4 && d->textures[1].imageOffset == 24);
    CHECK(d->fontCount == 1 && d->fonts[0].clutStride == 8 && d->fonts[0].bitmapCount == 1);
    CHECK(d->fonts[0].lineHeight == 12 && d->fonts[0].letterSpacing == 2 && d->fonts[0].clut[0] == 0xA0);
    CHECK(d->fonts[0].glyphs[0].bitmap == 16 && d->fonts[0].glyphs[0].width == 5 &&
          d->fonts[0].glyphs[0].offsetX == -1 && d->fonts[0].glyphs[0].offsetY == 2);
    CHECK(d->languageCount == 1 && !strcmp(native_ui_string(d, 0, 1), "CD") && !strcmp(native_ui_string(d, 0, 2), "E"));
    CHECK(!native_ui_string(d, 0, 3) && !native_ui_string(d, 1, 0) && !native_ui_string(d, 0, -1));
    CHECK(d->screenCount == 2 && d->screens[0].widgetCount == 3 && d->screens[1].widgetCount == 1);
    {
        const NativeUiWidget *w = d->screens[0].widgets;
        CHECK(w[0].type == 1 && w[0].child == &w[1] && w[0].next == NULL);
        CHECK(w[1].type == 4 && w[1].next == &w[2] && w[1].tail[0] == 0x00010203 && w[1].tail[3] == 0);
        CHECK(w[2].type == 3 && w[2].tail[0] == 1 && w[1].scaleX == 1.0f);
    }
    copy = native_ui_screen_clone(d, 0, &count);
    CHECK(copy && count == 3 && copy[0].child == &copy[1] && copy[1].next == &copy[2]);
    copy[1].id = 99;
    CHECK(d->screens[0].widgets[1].id == 2);
    native_ui_widgets_free(copy);
    CHECK(!native_ui_screen_clone(d, 2, &count));
    {
        /* the guest page: host order words, links as guest addresses, the type 4 text cache word cleared */
        uint8_t page[PAGE0];
        uint32_t word;
        CHECK(native_ui_screen_emit(d, 0, page, sizeof page, 0x80100000u, NULL, NULL));
        memcpy(&word, page + 8, 4);
        CHECK(word == 0x80100000u + 0x2C);
        memcpy(&word, page + 0x2C + 4, 4);
        CHECK(word == 0x80100000u + 0x68);
        memcpy(&word, page, 4);
        CHECK(word == 0x80100000u); /* a widget of the first screen with no stored parent names the page start */
        CHECK(page[0x2C + 0x2C + 2] == 2 && page[0x2C + 0x2C + 3] == 3);
        memcpy(&word, page + 0x2C + 0x2C + 8, 4);
        CHECK(word == 0);
        memcpy(&word, page + 0x68 + 0x2C, 4);
        CHECK(word == 1);
        uint8_t button[PAGE1];
        int calls = 0;
        CHECK(native_ui_screen_emit(d, 1, button, sizeof button, 0x80200000u, resolve_reference, &calls));
        CHECK(calls == 2);
        memcpy(&word, button + 0x2C, 4);
        CHECK(word == 0x1010u);
        memcpy(&word, button + 0x30, 4);
        CHECK(word == 0x1104u);
        memcpy(&word, button + 0x34, 4);
        CHECK(word == 0);
        CHECK(native_ui_screen_emit(d, 1, button, sizeof button, 0x80200000u, NULL, NULL)); /* unresolved: zero */
        memcpy(&word, button + 0x2C, 4);
        CHECK(word == 0);
        CHECK(!native_ui_screen_emit(d, 0, page, sizeof page - 1, 0x80100000u, NULL, NULL));
        CHECK(!native_ui_screen_emit(d, 2, page, sizeof page, 0x80100000u, NULL, NULL));
        CHECK(!native_ui_screen_emit(d, 0, page, sizeof page, 0xFFFFFFF0u, NULL, NULL));
    }
    native_ui_archive_free(d);
    CHECK(g_live == 0);
    return 0;
}

static int expect_fail(const uint8_t *a, size_t n, int line)
{
    NativeUiArchive *d = decode_exact(a, n);
    if (d || g_live) {
        fprintf(stderr, "line %d: malformed archive decoded or leaked %ld\n", line, g_live);
        return 1;
    }
    return 0;
}
#define FAILS(a, n) do { if (expect_fail((a), (n), __LINE__)) return 1; } while (0)

static int check_corrupt(void)
{
    uint8_t a[TOTAL];
    build(a);
    /* a corrupt offset: a section, a record offset and a widget link each leave the buffer */
    put32(a, 8, TOTAL + 4);
    FAILS(a, TOTAL);
    build(a); put32(a, SCREENS + 12, PAGE0 + 4);          /* page runs past the screen data */
    FAILS(a, TOTAL);
    build(a); put32(a, FONTS + 20, 0x500);                 /* glyph table past the font data */
    FAILS(a, TOTAL);
    build(a); put32(a, CLUTS, 100);                        /* palette block past the char data */
    FAILS(a, TOTAL);
    build(a); put32(a, TEXTURES + 20, 60);                 /* pixels past the texture data */
    FAILS(a, TOTAL);
    /* 4 bit 8x4 holds 4 rows of 8 padded bytes, 32 bytes: at 40 it ends at 72 of 64 where 16 packed bytes would not */
    build(a); put32(a, TEXTURES + 28 + 20, 40);
    FAILS(a, TOTAL);
    build(a); put32(a, TEXTURES + 28 + 20, 32);            /* ends at 64 exactly */
    {
        NativeUiArchive *fits = decode_exact(a, TOTAL);
        CHECK(fits != NULL);
        native_ui_archive_free(fits);
    }
    build(a); put32(a, PAGES + 8, 0x1000);                 /* child link past the page */
    FAILS(a, TOTAL);
    build(a); put32(a, PAGES + 8, 0x2E);                   /* child link misaligned */
    FAILS(a, TOTAL);
    build(a); put32(a, PAGES + 8, 0x30);                   /* child link into the middle of a record */
    FAILS(a, TOTAL);
    build(a); put32(a, PAGES + 0x2C + 0x2C + 4, 0x33);     /* link word names no record */
    a[PAGES + 0x2C + 19] = 0x10;                           /* flags 0x10: tail words are links */
    FAILS(a, TOTAL);
    build(a); put16(a, PAGES + 14, 5);                     /* a widget type the archive does not hold */
    FAILS(a, TOTAL);
    build(a); put32(a, PAGES + PAGE0 + 0x2C, 0x200);       /* a button names a byte past screen 0 */
    FAILS(a, TOTAL);
    build(a); put32(a, PAGES + PAGE0 + 0x30, 0x00090004);  /* a button names a screen that is not there */
    FAILS(a, TOTAL);
    build(a); put16(a, TEXTURES + 8, 3);                   /* bits per pixel */
    FAILS(a, TOTAL);
    build(a); put32(a, LANGS + 4, 99);                     /* more strings than bytes */
    FAILS(a, TOTAL);
    build(a); put32(a, 12, 55);                            /* font table not a whole number of records */
    FAILS(a, TOTAL);
    /* a truncated table: every shorter buffer fails, with no read past its end */
    build(a);
    for (size_t n = 0; n < TOTAL; n++) FAILS(a, n);
    /* a missing NUL: the last string runs to the end of the section */
    build(a); put32(a, 44, 7);                             /* string table 7 bytes: "AB\0CD\0E" */
    FAILS(a, TOTAL);
    build(a); a[STRINGS + 5] = 'X';                        /* only two terminators for three strings */
    FAILS(a, TOTAL);
    /* a cyclic widget tree: a record that links back, links to itself, or is its own child */
    build(a); put32(a, PAGES + 0x68 + 4, 0x2C);
    FAILS(a, TOTAL);
    build(a); put32(a, PAGES + 0x68 + 4, 0x68);
    FAILS(a, TOTAL);
    build(a); put32(a, PAGES + 0x68 + 8, 0x2C);
    FAILS(a, TOTAL);
    build(a); put32(a, PAGES + 0x2C + 8, 0x68);            /* two parents share the record at 0x68 */
    FAILS(a, TOTAL);
    return 0;
}

/* What the Original archive holds that the loader has always read as none: an image widget naming a texture past
 * the table is texture 0. (A type 2 extra word that names no record is no link: screen 35 of the ROM.) */
static int check_legacy(void)
{
    uint8_t a[TOTAL];
    NativeUiArchive *d;
    build(a);
    put32(a, PAGES + 0x68 + 0x2C, 2);
    d = decode_exact(a, TOTAL);
    CHECK(d && d->screens[0].widgets[2].tail[0] == 0);
    native_ui_archive_free(d);
    build(a);
    put32(a, PAGES + 0x68 + 0x2C, 0x80000000u);
    d = decode_exact(a, TOTAL);
    CHECK(d && d->screens[0].widgets[2].tail[0] == 0);
    native_ui_archive_free(d);
    CHECK(g_live == 0);
    return 0;
}

/* Every single byte of the archive replaced: the decoder returns a descriptor or NULL, and frees all of it. */
static int check_fuzz(void)
{
    static const uint8_t values[] = {0x00, 0x01, 0x7F, 0x80, 0xFF};
    uint8_t a[TOTAL];
    build(a);
    for (size_t at = 0; at < TOTAL; at++) {
        uint8_t keep = a[at];
        for (size_t v = 0; v < sizeof values; v++) {
            NativeUiArchive *d;
            a[at] = values[v];
            d = decode_exact(a, TOTAL);
            native_ui_archive_free(d);
            CHECK(g_live == 0);
        }
        a[at] = keep;
    }
    return 0;
}

/* The nth allocation fails, for every n: the result is NULL and nothing stays allocated, until n passes the last. */
static int check_oom(void)
{
    uint8_t a[TOTAL];
    build(a);
    for (long n = 1;; n++) {
        NativeUiArchive *d;
        g_calls = 0;
        g_failAt = n;
        d = decode_exact(a, TOTAL);
        g_failAt = 0;
        if (d) {
            native_ui_archive_free(d);
            CHECK(g_live == 0 && n > 10);
            return 0;
        }
        CHECK(g_live == 0);
        CHECK(n < 1000);
    }
}

static int check_rom(const char *path)
{
    FILE *f = fopen(path, "rb");
    uint8_t *rom;
    long size;
    NativeUiArchive *d;
    uint32_t widgets = 0;
    if (!f) { fprintf(stderr, "cannot open %s\n", path); return 1; }
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    CHECK(size > 0x300000);
    rom = malloc((size_t)size);
    CHECK(rom && fread(rom, 1, (size_t)size, f) == (size_t)size);
    fclose(f);
    d = native_ui_archive_decode(rom + 0x200000, (size_t)size - 0x200000);
    CHECK(d);
    CHECK(d->textureCount == 201 && d->fontCount == 3 && d->languageCount == 1 && d->screenCount == 36);
    CHECK(d->languages[0].count == 0x34C);
    for (uint32_t i = 0; i < d->screenCount; i++) widgets += d->screens[i].widgetCount;
    CHECK(widgets == 4260);
    native_ui_archive_free(d);
    free(rom);
    CHECK(g_live == 0);
    printf("Original archive: %u textures, %u fonts, %d strings, %u screens, %u widgets\n", 201u, 3u, 0x34C, 36u, widgets);
    return 0;
}

int main(void)
{
    const char *rom = getenv("N64C_UI_ARCHIVE_ROM");
    CHECK(check_valid() == 0);
    CHECK(check_corrupt() == 0);
    CHECK(check_legacy() == 0);
    CHECK(check_fuzz() == 0);
    CHECK(check_oom() == 0);
    if (rom && *rom) CHECK(check_rom(rom) == 0);
    else printf("N64C_UI_ARCHIVE_ROM not set: the Original ROM case is skipped\n");
    return 0;
}
