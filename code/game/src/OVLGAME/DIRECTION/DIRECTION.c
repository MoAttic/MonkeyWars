#include "include_asm.h"

#include "TYPES.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "COMMON/RENDER_DIRECTION.H"
#include "OVLGAME/DIRECTION.H"


extern const f32 g_defaultEffectDirectionX;
extern const f32 g_defaultEffectDirectionZ;




void Ovlgame_InitializeRenderDirection(RenderSettings *state) {
    state->direction.x = g_defaultEffectDirectionX;
    state->direction.y = g_defaultEffectDirectionY;
    state->direction.z = g_defaultEffectDirectionZ;
    Graphu64_NormalizeVec3(&state->direction.x);
    state->ready = 1;
}

