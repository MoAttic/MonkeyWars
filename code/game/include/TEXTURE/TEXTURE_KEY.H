#ifndef TEXTURE_TEXTURE_KEY_H
#define TEXTURE_TEXTURE_KEY_H
/**
 * @module World texture keys: the 64 bit FNV-1a keys that name images/world/<frame>_<palette>.png in the pack.
 *
 * The formulas match packaging/native/inst_world.h byte for byte, so the importer and the game agree on every name.
 * A frame key covers the format, the two log2 sizes and the bytes the texels take. A palette key covers the first 16
 * colours of the palette. A texture whose format reads no palette uses the palette key 0.
 */
#include <stddef.h>
#include <stdint.h>

/** FNV-1a offset basis shared by every texture key. */
#define TEXTURE_KEY_SEED 0xcbf29ce484222325ull

/**
 * Folds bytes into a running FNV-1a key.
 * @param key Running key, TEXTURE_KEY_SEED to start.
 * @param bytes Bytes to fold.
 * @param size Number of bytes.
 * @return The new running key.
 */
static inline uint64_t Texture_KeyFold(uint64_t key, const uint8_t *bytes, size_t size) {
    for (size_t i = 0; i < size; ++i)
        key = (key ^ bytes[i]) * 0x100000001b3ull;
    return key;
}

/**
 * Gives the bytes a frame's texels take at the size the texture is sampled at.
 * @param info The four info bytes of a texture: format, a byte, log2 width, log2 height.
 * @return Byte count, 0 for a format past 5.
 */
static inline size_t Texture_FrameBytes(const uint8_t info[4]) {
    static const uint8_t bits[6] = {8, 4, 32, 4, 16, 4};
    if (info[0] > 5)
        return 0;
    const unsigned log2_w = info[0] == 4 ? 5u : info[0] == 5 ? 6u : info[2] < 9 ? info[2] : 9u;
    const unsigned log2_h = info[0] == 4 ? 5u : info[0] == 5 ? 6u : info[3] < 9 ? info[3] : 9u;
    return ((size_t)bits[info[0]] * ((size_t)1 << log2_w) + 7) / 8 * ((size_t)1 << log2_h);
}

/**
 * Tells whether every texel of a frame has one value, so it holds no picture.
 * @param info The four info bytes of the texture.
 * @param frame The frame's bytes.
 * @param size Readable bytes at frame. A last section of unknown end passes a large size.
 * @return 1 for a frame of one value and for one with no bytes, otherwise 0.
 */
static inline int Texture_FrameUniform(const uint8_t info[4], const uint8_t *frame, size_t size) {
    static const uint8_t texel_bytes[6] = {1, 1, 4, 1, 2, 1}; /* two texels a byte in the formats of four bits */
    const size_t wanted = Texture_FrameBytes(info);
    const size_t read = size < wanted ? size : wanted;
    if (read == 0)
        return 1;
    const unsigned format = info[0], pair = frame[0];
    if ((format & 1u) != 0 && pair >> 4u != (pair & 15u))
        return 0;
    for (size_t i = texel_bytes[info[0]]; i < read; ++i)
        if (frame[i] != frame[i - texel_bytes[info[0]]])
            return 0;
    return 1;
}

/**
 * Computes the key of one texture frame.
 * @param info The four info bytes of the texture.
 * @param frame The frame's bytes.
 * @param size Readable bytes at frame. A last section of unknown end passes a large size.
 * @return The frame key.
 */
static inline uint64_t Texture_FrameKey(const uint8_t info[4], const uint8_t *frame, size_t size) {
    const uint8_t head[3] = {info[0], info[2], info[3]};
    const size_t read = Texture_FrameBytes(info);
    return Texture_KeyFold(Texture_KeyFold(TEXTURE_KEY_SEED, head, sizeof head), frame, size < read ? size : read);
}

/**
 * Computes the key of one palette from its first 16 colours.
 * @param palette The palette's bytes.
 * @param size Readable bytes at palette. A last section of unknown end passes a large size.
 * @return The palette key.
 */
static inline uint64_t Texture_PaletteKey(const uint8_t *palette, size_t size) {
    return Texture_KeyFold(TEXTURE_KEY_SEED, palette, size < 32u ? size : 32u);
}

/**
 * Tells whether a texture format reads its texels through a palette.
 * @param format The format byte of the texture info.
 * @return 1 for the paletted formats 0, 1 and 3, otherwise 0.
 */
static inline int Texture_FormatPaletted(unsigned format) { return format == 0 || format == 1 || format == 3; }

#endif
