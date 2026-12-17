/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Regression slice for D1: the archive texture loader's palette test and the pixel
 * format hooks, compiled from the original units (NODE_GETIMAGETEXTURE.c, FRONTEND_READSOURCEPIXELCOLOR.c) with
 * the game's flags, against stubbed stream and cache calls.
 *
 * The two palettes are the cartridge-order TLUT bytes of the w3b record's poll-5429 oracle dump: 0x8067d730 (128
 * entries, every alpha bit set: the oracle's texture record 0x8069c8b0 has format 32) and 0x8067d860 (entry 0 =
 * 0x07c0, alpha clear: record 0x8069c7f0 has format 30, chroma key 0x07c0). The port read them as host halfwords and
 * gave 30 and a swapped key for the first, so the menu combiner ran mode 1 where the cartridge ran mode 2. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef unsigned char u8;

/* The unit's view of the archive (include/COMMON/SLOTRECATCV1.H). */
struct ArchiveTextureEntry {
    s32 imageHandle;
    s32 flags;
    s16 bitsPerPixel;
    s16 width;
    s16 height;
    s16 paletteCount;
    s32 reservedWord;
    s32 pixelOffset;
    s32 paletteOffset;
};
struct FileHeader {
    char pad0[0x25C];
#if __SIZEOF_POINTER__ > 4
    u32 textureEntries;
#else
    struct ArchiveTextureEntry *textureEntries;
#endif
};
struct FileState {
    s32 streamHandle;
    char pad4[0x244];
    s32 textureDataOffset;
    char pad24C[0x10];
    s16 count;
#if __SIZEOF_POINTER__ > 4
    u32 entries;
    char pad264[4];
    u32 resources;
    char pad26C[4];
    s16 chunkCount;
    char pad272[6];
    u32 chunks;
#else
    void *entries;
    char pad264[4];
    void *resources;
    char pad26C[4];
    s16 chunkCount;
    char pad272[6];
    void *chunks;
#endif
    char pad27C[0x28];
    s32 locked;
};
struct FrontendTextureTimerEntry { s32 id; s32 retained; };

/* g_frontendResourceState sits 4 bytes before g_frontendResourceFilename in the original layout and the unit
 * writes the handle through that address, so the test lays both out in one block. */
union { struct { s32 lead; struct FileHeader header; } named; struct FileState state; } test_frontend_archive;
extern struct FileHeader g_frontendResourceFilename;
extern struct FileState g_frontendResourceState;
__asm__(".globl g_frontendResourceFilename\n.set g_frontendResourceFilename, test_frontend_archive+4\n"
        ".globl g_frontendResourceState\n.set g_frontendResourceState, test_frontend_archive");

static struct {
    struct ArchiveTextureEntry entries[2];
    struct FrontendTextureTimerEntry timers[2];
    s32 chroma_keys[2];
    u8 heap[4096];
    u8 pixels[8];
} arena;
#define entries (arena.entries)
#define timers (arena.timers)
#define chroma_keys (arena.chroma_keys)
#define heap (arena.heap)
#define test_pixels (arena.pixels)

#if __SIZEOF_POINTER__ > 4
u32 n64c_guest_word(const void *host)
{
    uintptr_t a = (uintptr_t)host, b = (uintptr_t)&arena;
    if (!host) return 0;
    if (a >= b && a < b + sizeof(arena)) return 0x80100000u + (u32)(a - b);
    return (u32)a;
}
void *n64c_guest_pointer(u32 word)
{
    if (!word) return NULL;
    if (word >= 0x80100000u && word < 0x80100000u + (u32)sizeof(arena))
        return (void *)((uintptr_t)&arena + (word - 0x80100000u));
    return (void *)(uintptr_t)word;
}
/* Stands in for the decoded native UI descriptors: serves the static half of the unit's own entries. */
int n64c_ui_texture(u32 texture, s16 *bitsPerPixel, s16 *width, s16 *height, s16 *clutColors, s32 *imageOffset,
                    s32 *clutOffset)
{
    if (texture >= 2) return 0;
    *bitsPerPixel = entries[texture].bitsPerPixel;
    *width = entries[texture].width;
    *height = entries[texture].height;
    *clutColors = entries[texture].paletteCount;
    *imageOffset = entries[texture].pixelOffset;
    *clutOffset = entries[texture].paletteOffset;
    return 1;
}
u32 g_frontendResourceTextures;
u32 g_frontendResourceTextureTimers;
u32 g_frontendResourceChromaKeys;
#else
struct ArchiveTextureEntry *g_frontendResourceTextures = entries;
struct FrontendTextureTimerEntry *g_frontendResourceTextureTimers = timers;
s32 *g_frontendResourceChromaKeys = chroma_keys;
#endif
char s_frontendResourceOpenMode[4] = "rb";

static const u8 *stream_bytes;
static s32 stream_at;
static s32 heap_used;
static s32 configured_format = -2;

s32 XStdio_OpenStream(void *name, void *mode) { (void)name; (void)mode; return 1; }
void XStdio_CloseStream(s32 file) { (void)file; }
s32 XStdio_SeekStream(s32 file, s32 offset, s32 whence) { (void)file; (void)whence; stream_at = offset; return 0; }
s32 XStdio_ReadStream(void *into, s32 size, s32 count, s32 file)
{
    (void)file;
    memcpy(into, stream_bytes + stream_at, (size_t)(size * count));
    stream_at += size * count;
    return count;
}
void *Cache_AllocateMemory(s32 size)
{
    void *at = heap + heap_used;
    heap_used += (size + 7) & ~7;
    return at;
}
void Frontend_ClearOwnedImage(s32 id) { (void)id; }
void Frontend_ConfigureOwnedImage(s32 id, s32 format, s16 width, s16 height, s32 stride, s32 rows, s32 a6, s32 size,
                                  void *pixels, s32 a9, s32 paletteBytes, void *palette, s32 colors)
{
    (void)id; (void)width; (void)height; (void)stride; (void)rows; (void)a6; (void)size; (void)pixels; (void)a9;
    (void)paletteBytes; (void)palette; (void)colors;
    configured_format = format;
}
void Smp_CopyAndSwizzleImage(s32 texture, s32 id) { (void)texture; (void)id; }
float N64Eng_GetTimeSeconds(void) { return 0.0f; }
s32 N64Eng_GetFrameCounter(void) { return 0; }

s32 Frontend_CopyOwnedImage(void *dst, void *src) { (void)dst; (void)src; return 0; }
/* The game units are built with -finstrument-functions (every build: wave 4 T1); the slice charges nothing. */
__attribute__((no_instrument_function)) void __cyg_profile_func_enter(void *fn, void *site) { (void)fn, (void)site; }
__attribute__((no_instrument_function)) void __cyg_profile_func_exit(void *fn, void *site) { (void)fn, (void)site; }

extern s32 Node_GetImageTexture(s32 index, s32 mode);
extern void Node_LoadTextureIntoOutput(s32 index, s32 output);

/* Pixel format hooks (FRONTEND_READSOURCEPIXELCOLOR.c): the colour buffers hold cartridge-order bytes. */
#if __SIZEOF_POINTER__ > 4
u32 g_sourceColorBuffer, g_destinationColorBuffer;
#else
void *g_sourceColorBuffer, *g_destinationColorBuffer;
#endif
s32 g_sourceColorIndex, g_destinationColorIndex;
u32 g_sourceEncodedColor, g_destinationEncodedColor;
extern void Frontend_ReadSourceHalfwordPixel(void);
extern void Frontend_ReadSourceWordPixel(void);
extern void Frontend_WriteDestinationHalfwordPixel(void);
extern void Frontend_WriteDestinationWordPixel(void);
extern void Frontend_WriteDestinationThreeBytePixel(void);

static int fails;

static void check(const char *name, int ok)
{
    printf("%s: %s\n", name, ok ? "passed" : "FAILED");
    fails += !ok;
}

/* The first 128 entries of each poll-5429 TLUT (oracle dump), as big-endian halfword values. */
static const u16 opaque_tlut[128] = {
    0x0843, 0x520b, 0x72cf, 0x298b, 0x4189, 0x8b51, 0x624d, 0x2107, 0x420b, 0xa3d5, 0x39cb, 0x528f,
    0x62cf, 0x2149, 0x7353, 0x4a4d, 0x3989, 0x520f, 0x4a0b, 0x10c7, 0x214b, 0x8bd5, 0x62d3, 0x7311,
    0x31cf, 0x41cd, 0x298d, 0xa457, 0x624f, 0x8351, 0x5291, 0x1909, 0x7b0f, 0x5a0f, 0x6acf, 0x4a0f,
    0x8b93, 0x31cd, 0x5a0b, 0x3147, 0x420f, 0x294b, 0x6a8f, 0x5a91, 0x39cd, 0x18c5, 0x3189, 0x5251,
    0x418b, 0x6ad1, 0x8353, 0x4251, 0x2109, 0x6291, 0x0885, 0x398b, 0x318d, 0x7b13, 0x9391, 0xbc97,
    0x6ad3, 0x524f, 0x3a0d, 0x9bd3, 0x7b55, 0x4a0d, 0x318b, 0x49cd, 0x18c7, 0x520d, 0x7313, 0x72d1,
    0x6b11, 0x5ad3, 0x39cf, 0x2907, 0x49cb, 0x4211, 0xac13, 0x41cf, 0x314b, 0x8311, 0x8395, 0x2947,
    0x628f, 0x5a8d, 0x524d, 0x6b15, 0x6a8d, 0x5a4d, 0x424f, 0x294d, 0x3149, 0x8b53, 0x4a11, 0x398d,
    0x4a4f, 0x214d, 0x2909, 0x8b95, 0x2949, 0x318f, 0x5a51, 0x1085, 0x93d5, 0x7b53, 0xb4dd, 0x62d1,
    0x41cb, 0x420d, 0xac55, 0x210b, 0x5a8f, 0x6b13, 0x4a51, 0x9393, 0x190b, 0x5a4f, 0x20c5, 0x7315,
    0x20c7, 0x7b11, 0x9bd5, 0x7acd, 0x5293, 0x3a11, 0x6311, 0x8393,
};
static const u16 keyed_tlut[128] = {
    0x07c0, 0x0003, 0x420b, 0x2149, 0x6a8d, 0xac55, 0x3949, 0x830f, 0x5a0d, 0x18c5, 0x39c9, 0x3189,
    0x1907, 0x520b, 0x9bd3, 0x6b11, 0x5a8d, 0x41c9, 0x3147, 0x2905, 0x3a0f, 0x520f, 0x5a91, 0x49c9,
    0x298d, 0x0885, 0x72cd, 0x394b, 0x8393, 0x214b, 0x20c5, 0x1909, 0x7b0f, 0x4a0b, 0x5a4f, 0x628d,
    0x41cd, 0x0001, 0x10c7, 0xa413, 0x6acd, 0x298b, 0x524b, 0x2109, 0x4a0f, 0x4a0d, 0x39cd, 0x418b,
    0x624d, 0x18c7, 0x314b, 0x2947, 0x318b, 0x7b53, 0x1083, 0x9391, 0x294b, 0x8b51, 0x4189, 0x7313,
    0x628f, 0xbc95, 0x398d, 0x41cb, 0x5a4b, 0x4a4d, 0x2949, 0x62d1, 0x528f, 0x0001, 0x3149, 0x318d,
    0x2909, 0x520d, 0x72cf, 0x1885, 0x49cd, 0x31cb, 0x6ad1, 0x18c9, 0x398b, 0x93d5, 0x8351, 0x39cf,
    0x210b, 0x2105, 0x3987, 0x5a4d, 0x1087, 0x49cb, 0x7b11, 0x72d1, 0x8395, 0x0843, 0x62cf, 0x730f,
    0x4a4f, 0x5a8f, 0x31cd, 0x5251, 0x41cf, 0x2107, 0x1085, 0x3107, 0x3a0d, 0x6a8f, 0x190b, 0xa415,
    0x8353, 0x51cb, 0x420f, 0x524d, 0x294d, 0x524f, 0x7acf, 0x3989, 0x7311, 0x2907, 0x62d3, 0x420d,
    0x20c7, 0x528d, 0x624f, 0x5acf, 0x6acf, 0x8b93, 0x10c9, 0x39cb,
};

static int load(const u16 *tlut, s32 count, s32 *format, s32 *key)
{
    static u8 bytes[16 + 512];
    s32 i;
    memset(bytes, 0, sizeof bytes);
    for (i = 0; i < count; i++) { /* the archive's bytes: big-endian halfwords */
        bytes[16 + 2 * i] = (u8)(tlut[i] >> 8);
        bytes[16 + 2 * i + 1] = (u8)tlut[i];
    }
    stream_bytes = bytes;
    heap_used = 0;
    entries[0].imageHandle = 0x1000;
    entries[0].flags = 0;
    entries[0].bitsPerPixel = 8;
    entries[0].width = 8;
    entries[0].height = 2;
    entries[0].paletteCount = (s16)count;
    entries[0].pixelOffset = 0;
    entries[0].paletteOffset = 16;
#if __SIZEOF_POINTER__ > 4
    g_frontendResourceFilename.textureEntries = n64c_guest_word(entries);
    g_frontendResourceState.textureDataOffset = 0;
    chroma_keys[0] = 0;
    configured_format = -2;
    Node_GetImageTexture(0, 1);
    *format = configured_format;
    *key = chroma_keys[0];
#else
    g_frontendResourceFilename.textureEntries = entries;
    g_frontendResourceState.textureDataOffset = 0;
    g_frontendResourceChromaKeys[0] = 0;
    configured_format = -2;
    Node_GetImageTexture(0, 1);
    *format = configured_format;
    *key = g_frontendResourceChromaKeys[0];
#endif
    return 0;
}

/* Node_LoadTextureIntoOutput scans 32-bit palette words (alpha in the cartridge's high byte, the lw the original
 * reads) over paletteCount entries while it reads paletteCount * 2 bytes, as the cartridge does: the words past the
 * read come from the allocation, filled with 0xff here. */
static void load_words(const u32 *words, s32 count, s32 *format, s32 *key)
{
    static u8 bytes[16 + 64];
    s32 i;
    memset(bytes, 0, sizeof bytes);
    for (i = 0; i < count / 2; i++) { /* the archive's bytes: big-endian words */
        bytes[16 + 4 * i] = (u8)(words[i] >> 24);
        bytes[16 + 4 * i + 1] = (u8)(words[i] >> 16);
        bytes[16 + 4 * i + 2] = (u8)(words[i] >> 8);
        bytes[16 + 4 * i + 3] = (u8)words[i];
    }
    stream_bytes = bytes;
    heap_used = 0;
    memset(heap, 0xff, sizeof heap);
    entries[0].flags = 0;
    entries[0].bitsPerPixel = 8;
    entries[0].width = 8;
    entries[0].height = 2;
    entries[0].paletteCount = (s16)count;
    entries[0].pixelOffset = 0;
    entries[0].paletteOffset = 16;
#if __SIZEOF_POINTER__ > 4
    g_frontendResourceFilename.textureEntries = n64c_guest_word(entries);
    chroma_keys[0] = 0;
    configured_format = -2;
    Node_LoadTextureIntoOutput(0, 0x2000);
    *format = configured_format;
    *key = chroma_keys[0];
#else
    g_frontendResourceFilename.textureEntries = entries;
    g_frontendResourceChromaKeys[0] = 0;
    configured_format = -2;
    Node_LoadTextureIntoOutput(0, 0x2000);
    *format = configured_format;
    *key = g_frontendResourceChromaKeys[0];
#endif
}

int main(void)
{
    static const u32 keyed_words[2] = {0xff102030, 0x00405060};
    static const u32 opaque_words[2] = {0xff102030, 0x80405060};
    s32 format, key;
    u8 *pixels = test_pixels;

#if __SIZEOF_POINTER__ > 4
    g_frontendResourceTextures = n64c_guest_word(entries);
    g_frontendResourceTextureTimers = n64c_guest_word(timers);
    g_frontendResourceChromaKeys = n64c_guest_word(chroma_keys);
#endif

    load(opaque_tlut, 128, &format, &key);
    check("opaque_tlut_format_32", format == 32);
    check("opaque_tlut_key_none", (u32)key == 0xFF000000u);
    load(keyed_tlut, 128, &format, &key);
    check("keyed_tlut_format_30", format == 30);
    check("keyed_tlut_key_07c0", key == 0x07c0);

    load_words(keyed_words, 4, &format, &key);
    check("word_palette_keyed_format_30", format == 30);
    check("word_palette_key_00405060", (u32)key == 0x00405060u);
    load_words(opaque_words, 4, &format, &key);
    check("word_palette_opaque_format_32", format == 32);

    /* The hooks read and write the cartridge's byte order. */
    pixels[0] = 0x12; pixels[1] = 0x34; pixels[2] = 0x56; pixels[3] = 0x78;
#if __SIZEOF_POINTER__ > 4
    g_sourceColorBuffer = n64c_guest_word(pixels);
#else
    g_sourceColorBuffer = pixels;
#endif
    g_sourceColorIndex = 0;
    Frontend_ReadSourceHalfwordPixel();
    check("read_halfword_big_endian", g_sourceEncodedColor == 0x1234);
    Frontend_ReadSourceWordPixel();
    check("read_word_big_endian", g_sourceEncodedColor == 0x12345678);
    memset(pixels, 0, sizeof test_pixels);
#if __SIZEOF_POINTER__ > 4
    g_destinationColorBuffer = n64c_guest_word(pixels);
#else
    g_destinationColorBuffer = pixels;
#endif
    g_destinationColorIndex = 1;
    g_destinationEncodedColor = 0xabcd;
    Frontend_WriteDestinationHalfwordPixel();
    check("write_halfword_big_endian", pixels[2] == 0xab && pixels[3] == 0xcd);
    g_destinationColorIndex = 0;
    g_destinationEncodedColor = 0x11223344;
    Frontend_WriteDestinationWordPixel();
    check("write_word_big_endian", pixels[0] == 0x11 && pixels[1] == 0x22 && pixels[2] == 0x33 && pixels[3] == 0x44);
    memset(pixels, 0, sizeof test_pixels);
    g_destinationEncodedColor = 0x00a1b2c3;
    Frontend_WriteDestinationThreeBytePixel();
    check("write_three_bytes_rgb", pixels[0] == 0xa1 && pixels[1] == 0xb2 && pixels[2] == 0xc3);
    return fails != 0;
}
