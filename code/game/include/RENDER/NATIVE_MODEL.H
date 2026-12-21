#ifndef RENDER_NATIVE_MODEL_H
#define RENDER_NATIVE_MODEL_H

#include "RENDER/NATIVE_EFFECT.H"
void R_CaptureDrawPart(const void *at, const void *record, const void *bones, uint32_t bone_count,
                       bool lit, const void *vertex_base);
void R_CaptureMaterialLights(const void *ambient, const void *directional);
void R_CaptureMaterialIntensity(const void *pixels, unsigned int width, unsigned int height);
void Textload_BindMaterialFrame(void *resource, unsigned int frame, unsigned int palette,
                                unsigned int scaleS, unsigned int scaleT, unsigned int wrapS, unsigned int wrapT);
#endif
