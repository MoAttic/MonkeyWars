#include "TYPES.H"
#include "RENDER/NATIVE_MODEL.H"

extern void Cache_MarkResourceInUse(s32 heap, void **resource);
extern void R_CaptureMaterialTexture(const void *pack, unsigned int frame, unsigned int palette,
                                     unsigned int wrap_s, unsigned int wrap_t);

void Textload_BindMaterialFrame(void *resource, u32 frame, u32 palette, u32 scaleS, u32 scaleT, u32 wrapS, u32 wrapT) {
    Cache_MarkResourceInUse(0, resource);
    const void *pack = GUEST_GET(*(GUEST_PTR_FIELD(void *) *)resource, const void *);
    if (!pack)
        abort();
    R_CaptureMaterialTexture(pack, frame, palette, wrapS, wrapT);
    R_CaptureMaterialScale(scaleS, scaleT);
}

void Textload_BindEffectFrame(void *resource, u32 frame, u32 scaleS, u32 scaleT, u32 wrap) {
    Textload_BindMaterialFrame(resource, frame, 0, scaleS, scaleT, wrap, wrap);
}
