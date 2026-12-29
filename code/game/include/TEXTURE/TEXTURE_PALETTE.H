#ifndef TEXTURE_TEXTURE_PALETTE_H
#define TEXTURE_TEXTURE_PALETTE_H
/**
 * @module The palettes a world texture is asked for in, and the cache key of a texture in one of them.
 *
 * The cache keeps a texture once for each palette, since its decoder recolours the bytes in place. A key with a palette
 * has its top bit set, which no resource address has (CACHE_SECTIONS.c maps below 0x7FFFFFF0), so it names no other
 * resource. A palette is part of the key alone: the address a texture is read from never carries it.
 */
#include "PORT/GAME_FAIL.H"
#include "TYPES.H"

/** The palettes of an effect texture, by the colour modes of Textload_PrepareTextureVariation. */
enum {
    TEXTURE_PALETTE_STORED = 0,
    TEXTURE_PALETTE_GREEN = 1,  /* red and green swapped */
    TEXTURE_PALETTE_YELLOW = 2, /* red for green */
    TEXTURE_PALETTES = 3
};

/**
 * Gives the cache key of a texture in a palette.
 * @param key Key of the texture in its stored palette.
 * @param palette A TEXTURE_PALETTE value.
 * @return The key. A palette or an address with no place in a key stops the game.
 */
static inline u32 Texture_PaletteCacheKey(u32 key, s32 palette) {
    if (palette == TEXTURE_PALETTE_STORED) {
        return key;
    }
    if (palette < 0 || palette >= TEXTURE_PALETTES || (key >> 30U) != 0U) {
        G_Fatal("texture %#x has no cache key in palette %d", (unsigned)key, (int)palette);
    }
    return 0x80000000U | ((u32)(palette - 1) << 30U) | key;
}

/**
 * Gives the palette a cache key asks for.
 * @param key Key of a load request.
 * @return A TEXTURE_PALETTE value.
 */
static inline s32 Texture_PaletteOfCacheKey(u32 key) {
    return (key >> 31U) != 0U ? (s32)((key >> 30U) & 1U) + 1 : TEXTURE_PALETTE_STORED;
}
#endif
