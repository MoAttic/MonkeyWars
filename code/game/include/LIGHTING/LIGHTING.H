#ifndef LIGHTING_LIGHTING_H
#define LIGHTING_LIGHTING_H
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
extern s32 Lighting_EvaluateLightVolume(SceneLightVolume *lightVolume, CVector3 worldPoint, CVector3 surfaceNormal, f32 *lightTransform, CVector3 *lightContribution, f32 *contributionWeight);
#endif
