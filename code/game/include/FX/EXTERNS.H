#ifndef FX_EXTERNS_H
#define FX_EXTERNS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
struct ControllerInput;
struct SharedPlayer;
extern void ContPad_BuildControllerState(struct ControllerInput *input, struct SharedPlayer *player);


extern f32 g_attachmentParticleEmissionThresholdDe;
extern f32 g_attachmentParticleLifetimeBaseDe;
extern f32 g_attachmentParticleLifetimeScaleDe;
extern f32 Gobjinst_GetModelParticleScale(void *);
#endif
