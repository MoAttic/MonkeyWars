/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the units of razor_wind_hits call for the looks and sounds of an effect. No throw of the test has a matrix, a sound,
 * a light or a tint to check, so these do nothing. The calls no throw may reach fail the test. */
#include "COMMON/CCOLLISIONINFO2_T.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/GRAPHICS_MATRIX_AND_VECTOR_MATH.H"
#include "ENGINE/GDYNLIGHT/GDYNLIGHT.H"
#include "ENGINE/GRAPHU64/BUILDDIRECTIONMATRIX.H"
#include "ENGINE/GRAPHU64/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "ENGINE/GRAPHU64/GRAPHU64_PACKFIXEDMATRIX.H"
#include "ENGINE/GRAPHU64_MATH.H"
#include "ENGINE/GREGION/GREGION_SHIFTCOLORHUE.H"
#include "ENGINE/INSTANCE/GOBJINST/GOBJINST_BUILDTARGETAIMORIENTATION.H"
#include "FX/FX_DRAWCOLOREDRIBBON.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_FAIL.H"
#include "RENDER/WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA.H"
#include "particle/PARTICLE_BUILDMATRIX.H"
#include "test_check.h"

#include <stdlib.h>

struct CCollisionInfo2_t g_effectRenderDefaults;

void Graphu64_BuildTranslationMatrix(void *matrix, f32 x, f32 y, f32 z) { (void)matrix; (void)x; (void)y; (void)z; }
void Graphu64_BuildScaleMatrix(void *matrix, f32 x, f32 y, f32 z) { (void)matrix; (void)x; (void)y; (void)z; }
void BuildDirectionMatrix(Mtx *m, CVector3 *direction) { (void)m; (void)direction; }
void ScaleMatrixLocal(void *matrix, f32 sx, f32 sy, f32 sz) { (void)matrix; (void)sx; (void)sy; (void)sz; }
void TranslateMatrix(char *object, float x, float y, float z) { (void)object; (void)x; (void)y; (void)z; }
void Graphu64_IdentityMatrix(void *matrixStorage) { (void)matrixStorage; }
void Graphu64_TransformDirection(void *matrix, void *inputDirection, void *transformedDirection) {
    (void)matrix; (void)inputDirection; (void)transformedDirection;
}
void Graphu64_ConvertMatrixToFloat(f32 *dst, PackedMatrixWords *src) { (void)dst; (void)src; }
void Graphu64_InvertAffineMatrix(f32 *out, f32 *m) { (void)out; (void)m; }
void Particle_BuildMatrix(struct Shared_Particle *particle, struct PackedMatrixWords *out, struct GameplayCamera *camera, f32 depth) {
    (void)particle; (void)out; (void)camera; (void)depth;
}
CQuatern Gobjinst_BuildTargetAimOrientation(char *actor, CVector3 point) {
    (void)actor; (void)point;
    return (CQuatern){0.0f, 0.0f, 0.0f, 1.0f};
}
void Gregion_ShiftColorHue(u8 hue, u8 red_arg, u8 green_arg, u8 blue_arg, void *red_out, void *green_out, void *blue_out) {
    (void)hue; (void)red_arg; (void)green_arg; (void)blue_arg; (void)red_out; (void)green_out; (void)blue_out;
}
void Gregion_DarkenColor(unsigned char percent, unsigned char r, unsigned char g, unsigned char b, unsigned char *outR,
                         unsigned char *outG, unsigned char *outB) {
    (void)percent; (void)r; (void)g; (void)b; (void)outR; (void)outG; (void)outB;
}
void Gregion_DesaturateColor(u8 amount, u8 r, u8 g, u8 b, u8 *outR, u8 *outG, u8 *outB) {
    (void)amount; (void)r; (void)g; (void)b; (void)outR; (void)outG; (void)outB;
}
uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) { (void)cue; (void)position; (void)owner; return 0; }
uint32_t G_SoundShot(uint32_t cue, CVector3 position, intptr_t owner, const void *shooter) {
    (void)cue; (void)position; (void)owner; (void)shooter;
    return 0;
}
void G_SoundStop(uint32_t voice) { (void)voice; }
bool G_SoundVoicePlays(uint32_t voice, uint32_t cue) { (void)voice; (void)cue; return false; }
void *Gdynlight_AllocateWorldLight(void *intrusiveList, s32 index) {
    (void)intrusiveList; (void)index;
    Test_Check(false, "the Razor Wind of the fake pack has no light");
    return NULL;
}
void Fx_AttachActorRibbon(RibbonWorld *world, Shared_Particle *actor, s32 resourceId) {
    (void)world; (void)actor; (void)resourceId;
    Test_Check(false, "the Razor Wind of the fake pack has no ribbon");
}
void Playerai_StartTransitionState(void *player, s32 transitionParameter) {
    (void)player; (void)transitionParameter;
    Test_Check(false, "a throw of the test does not move its owner");
}
_Noreturn void G_Fatal(const char *format, ...) {
    Test_Check(false, format);
    abort();
}
