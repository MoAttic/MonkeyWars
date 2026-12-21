/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Native UI archive, decoder side: the menu resource archive (the t_res_header file, ROM 0x200000 in the Original
 * US ROM) decoded once, at the loader boundary, into host order descriptors on the native heap. The input is the
 * archive exactly as the ROM holds it (big endian). Every section, record, count, offset and link is checked against
 * the enclosing buffer before a descriptor field is written. Any malformed input returns NULL with every partial
 * allocation freed. Nothing here touches guest RDRAM.
 *
 * Pixel and glyph bitmap payloads (the texture and char data sections) are not copied: the descriptors carry their
 * offsets, already checked against the section lengths, and the texture loaders stream them as before. Fonts keep
 * their small palette block, strings keep one owned text buffer per language, and every screen keeps its widget tree
 * as one array of records whose links are real host pointers inside that array. */
#ifndef NATIVE_UI_ARCHIVE_H
#define NATIVE_UI_ARCHIVE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    NATIVE_UI_HEADER_BYTES = 0x54,       /* 21 big endian words */
    NATIVE_UI_TEXTURE_BYTES = 28,
    NATIVE_UI_FONT_BYTES = 32,
    NATIVE_UI_LANGUAGE_BYTES = 8,
    NATIVE_UI_SCREEN_BYTES = 12,
    NATIVE_UI_GLYPHS = 96,               /* glyph records per font, 8 bytes each */
    NATIVE_UI_WIDGET_HEADER_BYTES = 0x2C,
    NATIVE_UI_WIDGET_TAIL_WORDS = 8,
    NATIVE_UI_WIDGET_FLAG_LINKS = 0x10   /* tail words 0..3 are links to widgets of the same screen */
};

/* The resource file header, host order. */
typedef struct {
    int32_t textureTable, textureTableLen;
    int32_t fontTable, fontTableLen;
    int32_t fontClutTable, fontClutTableLen;
    int32_t fontData, fontDataLen;
    int32_t languageTable, languageTableLen;
    int32_t stringTable, stringTableLen;
    int32_t screenTable, screenTableLen;
    int32_t screenData, screenDataLen;
    int32_t textureData, textureDataLen;
    int32_t charData, charDataLen;
    int32_t firstScreen;
} NativeUiHeader;

/* One texture record (_sm_texture_element, 28 bytes). imageOffset and clutOffset index the texture data section. */
typedef struct {
    int16_t bitsPerPixel, width, height, clutColors;
    uint16_t flags;
    int32_t imageOffset, clutOffset;
} NativeUiTexture;

typedef struct {
    uint32_t bitmap;                   /* offset of the glyph bitmap in the char data section */
    int8_t width, height, offsetX, offsetY;
} NativeUiGlyph;

/* One font. clutColors is the record's halfword at 8, which the loader uses as the palette entry count. */
typedef struct {
    int16_t clutColors, verticalOffset, lineHeight, letterSpacing;
    int16_t bitmapCount;               /* palettes of the font, each clutStride bytes in clut */
    int32_t clutStride;
    uint8_t *clut;                     /* bitmapCount * clutStride bytes as the archive holds them, NULL when no bitmap */
    NativeUiGlyph glyphs[NATIVE_UI_GLYPHS];
} NativeUiFont;

/* One language: count strings, each NUL terminated inside text. */
typedef struct {
    int32_t count;
    char *text;                        /* owned copy of the language's section */
    int32_t textLen;
    const char **strings;              /* count starts inside text */
} NativeUiStringTable;

typedef struct NativeUiWidget NativeUiWidget;
struct NativeUiWidget {
    NativeUiWidget *parent, *next, *child;   /* NULL = none */
    uint32_t offset;                       /* record offset inside the screen page */
    uint16_t id, type, flags;
    uint8_t alpha, alpha2;                 /* bytes at 0x10 and 0x11 */
    int16_t rect[6];                       /* halfwords at 0x14..0x1E */
    float scaleX, scaleY;
    uint32_t word28;
    uint32_t tailWords;                    /* words that follow the 0x2C byte header, by type */
    uint32_t tail[NATIVE_UI_WIDGET_TAIL_WORDS]; /* host order; link words are kept raw here and resolved in link */
    uint8_t tailRaw[4 * NATIVE_UI_WIDGET_TAIL_WORDS]; /* the tail bytes as the archive holds them (type 4 packs bytes) */
    NativeUiWidget *link[4];                 /* tail words 0..3 as widgets when flags & 0x10 */
    NativeUiWidget *extra;                   /* type 2: the widget its tail word 6 names */
    struct { uint16_t screen, offset; } ref[3]; /* type 8: tail words as (screen, byte offset in that screen) */
};

typedef struct {
    int32_t offset, size;              /* the page inside the screen data section */
    NativeUiWidget *widgets;             /* widgetCount records, widgets[0] is the root, NULL when the page has none */
    uint32_t widgetCount;
} NativeUiScreen;

typedef struct {
    NativeUiHeader header;
    uint32_t textureCount, fontCount, languageCount, screenCount;
    NativeUiTexture *textures;
    NativeUiFont *fonts;
    NativeUiStringTable *languages;
    NativeUiScreen *screens;
} NativeUiArchive;

/* Decodes the archive that starts at data (the t_res_header) and spans size bytes. Returns NULL, with nothing
 * allocated, when any section, record, offset, string or widget link is malformed. */
NativeUiArchive *native_ui_archive_decode(const uint8_t *data, size_t size);
void native_ui_archive_free(NativeUiArchive *archive);
/* The reason the last refused decode gave, for the loader's log. Valid until the next decode. */
const char *native_ui_archive_refusal(void);

/* A fresh copy of one screen's widget tree (the tree a menu mutates while it is open): links point into the copy.
 * Returns NULL when the index is out of range, the screen has no widgets or the allocation fails. *count is the
 * number of records. Free with native_ui_widgets_free. */
NativeUiWidget *native_ui_screen_clone(const NativeUiArchive *archive, uint32_t screen, uint32_t *count);
void native_ui_widgets_free(NativeUiWidget *widgets);

/* Native heap bytes the descriptor holds, for the boot telemetry. */
size_t native_ui_archive_bytes(const NativeUiArchive *archive);

/* The address a type 8 widget's (screen, byte offset) reference resolves to in the caller's memory, or 0. */
typedef uint32_t (*NativeUiResolveRef)(void *context, uint32_t screen, uint32_t offset);

/* Writes screen's widget page, in the 32 bit guest word layout the menu code reads, into dst (bytes long, exactly
 * the screen's size): every record as the archive holds it with the loader's fixes applied, and every link as
 * guestBase plus the target's offset. Type 8 references go through resolve (NULL leaves them 0). Returns false and
 * writes nothing when the screen index or the size is wrong. */
bool native_ui_screen_emit(const NativeUiArchive *archive, uint32_t screen, uint8_t *dst, size_t bytes, uint32_t guestBase,
                         NativeUiResolveRef resolve, void *context);

/* The string index of language, or NULL when index or language is out of range. */
const char *native_ui_string(const NativeUiArchive *archive, uint32_t language, int32_t index);
#endif
