#ifndef RENDER_NATIVE_EFFECT_H
#define RENDER_NATIVE_EFFECT_H

#include "renderer/r_queue.h"
#include <stdlib.h>

void Textload_BindEffectFrame(void *resource, unsigned int frame, unsigned int scaleS, unsigned int scaleT, unsigned int wrap);
void R_CaptureMaterialCombine(unsigned int mode);
void R_CaptureMaterialRender(unsigned int first, unsigned int second);
void R_CaptureViewModelview(const void *matrix);
void R_CaptureMaterialPrim(unsigned int, unsigned int, unsigned int, unsigned int);
void R_CaptureMaterialEnv(unsigned int, unsigned int, unsigned int, unsigned int);
void R_CaptureMaterialScale(unsigned int, unsigned int);
void R_CaptureMaterialUntextured(void);
uint64_t R_CaptureModelSubmitVertices(const void *, uint32_t, const uint16_t *, uint32_t);
uint64_t R_CaptureRibbon(const void *first, const void *second, const void *m0, const void *m1,
                         uint32_t count, bool closed);

static inline void SubmitEffect(const void *at, uint64_t draw) {
    if (!draw)
        abort();
    R_QueueDraw(at, draw);
}

static inline void SubmitParticleQuad(const void *at, const void *vertices) {
    static const uint16_t indices[] = {0, 1, 2, 2, 3, 0};
    SubmitEffect(at, R_CaptureModelSubmitVertices(vertices, 4, indices, 6));
}
#endif
