#include "TYPES.H"
#include "RENDER/EFFECT_MATERIAL.H"
#include "RENDER/NATIVE_EFFECT.H"
#include "RENDER/GETPACKSECTION.H"
#include "SCENE/MATCH_TEXTURES.H"
#include "TEXTURE/TEXTURE_KEY.H"
#include "PORT/GAME_FAIL.H"

extern void Cache_MarkResourceInUse(s32 heap, void **resource);
void *GetSizedPackSection(void *packAddress, s32 sectionIndex, s32 *sectionSizeOut);

/** Size handed to the key functions for a last section of unknown end: they read only the bytes the key covers. */
#define TEXTLOAD_OPEN_SECTION_BYTES ((size_t)1 << 20U)

/**
 * Finds the bytes of one section of a pack and its readable size. A last section has no closing offset, so it is
 * given the open size and the key functions read only what they cover.
 * @param pack Pack holding the sections.
 * @param index Section index.
 * @param size Receives the readable size in bytes.
 * @return Pointer to the section bytes.
 */
static const uint8_t *section_bytes(void *pack, s32 index, size_t *size) {
    s32 bytes = 0;
    const uint8_t *data = GetSizedPackSection(pack, index, &bytes);
    const s32 count = *(const s32 *)pack;
    *size = (index + 1 >= count || bytes <= 0) ? TEXTLOAD_OPEN_SECTION_BYTES : (size_t)bytes;
    return data;
}

/** The two keys that name the pack file of a texture frame. */
typedef struct FrameKeys {
    uint64_t frame, palette;
} FrameKeys;

/**
 * Computes the keys of one frame in one palette of a texture resource.
 * @param pack The texture resource.
 * @param frame Frame index.
 * @param palette Palette index.
 * @return The keys, with palette 0 for a texture without a palette.
 */
static FrameKeys frame_keys(void *pack, u32 frame, u32 palette) {
    size_t info_size = 0, frames_size = 0, frame_size = 0;
    const uint8_t *info = section_bytes(pack, 0, &info_size);
    if (info_size < 4)
        G_Fatal("Textload: texture info is %zu bytes", info_size);
    void *frames = (void *)section_bytes(pack, 1, &frames_size);
    const uint8_t *frame_data = section_bytes(frames, (s32)frame, &frame_size);
    FrameKeys keys = {.frame = Texture_FrameKey(info, frame_data, frame_size)};
    if (Texture_FormatPaletted(info[0])) {
        size_t palettes_size = 0, palette_size = 0;
        void *palettes = (void *)section_bytes(pack, 2, &palettes_size);
        const uint8_t *colours = section_bytes(palettes, (s32)palette, &palette_size);
        keys.palette = Texture_PaletteKey(colours, palette_size);
    }
    return keys;
}

uint32_t Textload_FrameTexture(void *resource, uint32_t frame) {
    void *pack = *(void **)resource;
    if (!pack)
        G_Fatal("Textload_FrameTexture: texture resource %p has no pack", resource);
    const FrameKeys keys = frame_keys(pack, frame, 0);
    return Effect_TextureRegister(keys.frame, keys.palette);
}

void Textload_PlayEffectFrames(void *resource, const R_ImagePlay *play) {
    R_ImagePlay textures = *play;
    for (int i = 0; i < 3; ++i)
        textures.images[i] = Textload_FrameTexture(resource, play->images[i]);
    Effect_SetPlay(&textures);
}

bool Textload_FrameBlank(void *resource, unsigned int frame) {
    void *pack = *(void **)resource;
    if (!pack)
        G_Fatal("Textload_FrameBlank: texture resource %p has no pack", resource);
    size_t info_size = 0, frames_size = 0, frame_size = 0;
    const uint8_t *info = section_bytes(pack, 0, &info_size);
    void *frames = (void *)section_bytes(pack, 1, &frames_size);
    const uint8_t *texels = section_bytes(frames, (s32)frame, &frame_size);
    return Texture_FrameUniform(info, texels, frame_size) != 0;
}

void Textload_RegisterFrames(void *resource) {
    void *pack = *(void **)resource;
    if (!pack)
        G_Fatal("Textload_RegisterFrames: texture resource %p has no pack", resource);
    if (*(const s32 *)pack == 0)
        return; /* a texture with no sections has no frame to draw */
    const s32 count = *(const s32 *)GetPackSection(pack, 1);
    for (s32 frame = 0; frame < count; ++frame)
        (void)Textload_FrameTexture(resource, (uint32_t)frame);
}

/**
 * Binds one frame and palette of a texture resource as the effect texture by the keys of its pack file.
 * @param resource Cache handle of the texture resource.
 * @param frame Frame index.
 * @param palette Palette index.
 * @param scaleS The gSPTexture scale of s, u0.16 with 65536 as one.
 * @param scaleT The gSPTexture scale of t.
 * @param wrapS Wrap bits of s.
 * @param wrapT Wrap bits of t.
 */
void Textload_BindMaterialFrame(void *resource, u32 frame, u32 palette, u32 scaleS, u32 scaleT, u32 wrapS, u32 wrapT) {
    Cache_MarkResourceInUse(0, (void **)resource);
    void *pack = *(void **)resource;
    if (!pack)
        G_Fatal("Textload_BindMaterialFrame: texture resource %p has no pack", resource);
    const FrameKeys keys = frame_keys(pack, frame, palette);
    Effect_SetTextureKeys(keys.frame, keys.palette, wrapS, wrapT, scaleS, scaleT);
}

/**
 * Binds one frame of a texture resource without a palette choice as the effect texture.
 * @param resource Cache handle of the texture resource.
 * @param frame Frame index.
 * @param scaleS The gSPTexture scale of s, u0.16 with 65536 as one.
 * @param scaleT The gSPTexture scale of t.
 * @param wrap Wrap bits for both axes.
 */
void Textload_BindEffectFrame(void *resource, u32 frame, u32 scaleS, u32 scaleT, u32 wrap) {
    Textload_BindMaterialFrame(resource, frame, 0, scaleS, scaleT, wrap, wrap);
}
