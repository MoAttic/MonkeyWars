#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef FRONTEND_ARCHIVEDATA_H
#define FRONTEND_ARCHIVEDATA_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "FRONTEND/LAYOUT.H"
/* Records of the menu resource archive as they sit in memory after the archive header is read. */
/* One entry of the resource map (g_frontendResourceScreens, 12 bytes): the entry's offset in the archive data
   and size, and the buffer it was loaded into (0 while not loaded). */
typedef struct ArchiveMapEntry {
    s32 offset;
    s32 size;
#if __SIZEOF_POINTER__ > 4
    u32 data;
#else
#line 12
    void *data;
#endif
#line 13
} ArchiveMapEntry;
/* One entry of the text index (the section table of the string archive, 8 bytes): where the
   section of NUL-separated strings starts, relative to the archive base, and how many strings it holds. */
typedef struct ArchiveTextIndexEntry {
    s32 start;
    s32 count;
} ArchiveTextIndexEntry;
/* One font record of the archive (32 bytes, read at ROM header word 2; three fonts): the glyph cell
   width, the count of bitmaps, and where the font's 0x60 glyph records and the bitmap sizes sit. The
   halfwords at 0xA, 0xC and 0x10 (spacing, line height) are read by Node_GetFontMetricAtA, Node_GetFontMetricAtC and
   Node_GetFontLetterSpacing; bytes 0..7, 0x12 and the word at 0x1C have no reader. */
typedef struct ArchiveFontRecord {
    u8 unused0[8];
    s16 glyphWidth;
    s16 verticalOffset;
    s16 lineHeight;
    s16 bitmapCount;
    s16 letterSpacing;
    s16 unused12;
    s32 glyphTableOffset;
    s32 bitmapSizesOffset;
    s32 unused1C;
} ArchiveFontRecord;
/* Records of the menu resource file (original names from the debug type catalog). */
/* One texture of the resource's texture table (28 bytes). */
typedef struct _sm_texture_element {
#if __SIZEOF_POINTER__ > 4
    u32 VramAddr;
#else
#line 39
    struct OwnedImage *VramAddr;
#endif
#line 40
    u32 SMFlags;
    s16 BitsPerPixel;
    s16 Width;
    s16 Height;
    s16 NClutColors;
    u16 Flags;
    s16 TPage;
    s32 ImageOffset;
    s32 ClutOffset;
} _sm_texture_element;
_Static_assert(sizeof(ArchiveMapEntry) == 12, "archive screen record size");
_Static_assert(sizeof(_sm_texture_element) == 28, "archive texture record size");
#line 50

/* One glyph of a font (8 bytes). */

/* One cached glyph image (44 bytes). */
typedef struct t_char {
    s32 unusedGlyphWord;
    s32 CharTimer;
    u16 SMFlags;
    struct OwnedImage Vram;
} t_char;

/* One open font (0x49C bytes): its 96 glyphs, their cached images per clut and its font table entry. */
typedef struct _sm_font {
    s32 Active;
    sm_font_char CharInfo[96];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr CharBits[96];
#else
#line 65
    u8 *CharBits[96];
#endif
#line 66
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr Char;
#else
#line 66
    t_char **Char;
#endif
#line 67
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr Clut;
#else
#line 67
    u8 **Clut;
#endif
#line 68
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr TableEntry;
#else
#line 68
    ArchiveFontRecord *TableEntry;
#endif
#line 69
    u8 NumInUse;
    struct FrontendTextureTimerEntry FontTimer;
} _sm_font;

/* The resource file header (0x54 bytes): where each table sits in the file and how long it is. */
typedef struct t_res_header {
    s32 TextureTable;
    s32 TextureTableLen;
    s32 FontTable;
    s32 FontTableLen;
    s32 FontClutTable;
    s32 FontClutTableLen;
    s32 FontData;
    s32 FontDataLen;
    s32 LanguageTable;
    s32 LanguageTableLen;
    s32 StringTable;
    s32 StringTableLen;
    s32 ScreenTable;
    s32 ScreenTableLen;
    s32 ScreenData;
    s32 ScreenDataLen;
    s32 TextureData;
    s32 TextureDataLen;
    s32 CharData;
    s32 CharDataLen;
    s32 FirstScreen;
} t_res_header;

/* The open menu resource (g_frontendResourceState, 0x2A8 bytes). */
typedef struct t_resource {
    s32 In;
    char Name[512];
    s32 Init;
    t_res_header Header;
    s16 NTextures;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr Texture;
#else
#line 105
    _sm_texture_element *Texture;
#endif
#line 106
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr ChromaKey;
#else
#line 106
    u32 *ChromaKey;
#endif
#line 107
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr TexTimer;
#else
#line 107
    struct FrontendTextureTimerEntry *TexTimer;
#endif
#line 108
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr VramPool;
#else
#line 108
    struct OwnedImage *VramPool;
#endif
#line 109
    s16 NFonts;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr FontTable;
#else
#line 110
    ArchiveFontRecord *FontTable;
#endif
#line 111
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr Font;
#else
#line 111
    _sm_font *Font;
#endif
#line 112
    s16 NLanguages;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr LangTable;
#else
#line 113
    ArchiveTextIndexEntry *LangTable;
#endif
#line 114
    s32 CurrentLanguage;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr StringBuffer;
#else
#line 115
    char *StringBuffer;
#endif
#line 116
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr StringTable;
#else
#line 116
    char **StringTable;
#endif
#line 117
    s16 NScreens;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr Screen;
#else
#line 118
    ArchiveMapEntry *Screen;
#endif
#line 119
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr ScreenOriginal; /* kept for the record layout, always 0 here: pages are built from the native descriptors */
#else
#line 119
    ArchiveMapEntry *ScreenOriginal;
#endif
#line 120
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr ScreenFlags;
#else
#line 120
    s16 *ScreenFlags;
#endif
#line 121
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr RefCount;
#else
#line 121
    s16 *RefCount;
#endif
#line 122
    s32 NeverFreeResources;
} t_resource;

extern struct t_resource g_frontendResourceState;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_FRONTEND_ARCHIVEDATA_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_FRONTEND_ARCHIVEDATA_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
