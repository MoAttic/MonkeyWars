/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Link level fakes for the units TURRET_TRACKTARGET.c, TURRETAI.c and BARREL_GETSIGNEDANGLETOPOINT.c. This file takes no
 * game header on purpose: each definition states its own prototype, so a fake never conflicts with the declaration the
 * unit under test uses. Every fake that runs after a struct returning call also checks the stack alignment, which is what
 * the ret 4 imbalance of a struct return called through a void function pointer breaks on i386. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>

int g_stub_misaligned;
int g_stub_matrix_calls;
float g_stub_matrix_quat[4];
int g_stub_turn_calls;
float g_stub_turn_error;
void (*g_stub_target_info_hook)(void *result);

#if __SIZEOF_POINTER__ > 4
#define STUB_FRAME_MOD 0
#else
#define STUB_FRAME_MOD 8
#endif
/* The frame address of a function with a frame pointer is 16 byte aligned on x86_64 and 8 mod 16 on i386 when the
 * caller kept the stack 16 byte aligned at the call. */
#define STUB_CHECK_STACK() \
    do { if (((uintptr_t)__builtin_frame_address(0) & 15u) != STUB_FRAME_MOD) g_stub_misaligned++; } while (0)

#if __SIZEOF_POINTER__ > 4
/* A guest word names a slot of this table, and the word 0 names nothing. */
static const void *guest_slots[64];
static unsigned guest_slot_count;
unsigned int n64c_guest_word(const void *host) {
    unsigned i;
    if (host == NULL) return 0;
    for (i = 0; i < guest_slot_count; i++) {
        if (guest_slots[i] == host) return 0x1000u + i * 16u;
    }
    if (guest_slot_count == 64) return 0;
    guest_slots[guest_slot_count] = host;
    return 0x1000u + guest_slot_count++ * 16u;
}
void *n64c_guest_pointer(unsigned int word) {
    if (word < 0x1000u || ((word - 0x1000u) % 16u) != 0 || (word - 0x1000u) / 16u >= guest_slot_count) return NULL;
    return (void *)guest_slots[(word - 0x1000u) / 16u];
}
void (*n64c_callback_resolve(unsigned int token))(void) { (void)token; return NULL; }
unsigned int n64c_callback_register(void (*fn)(void)) { return n64c_guest_word((const void *)(uintptr_t)fn); }
#endif

float k_turretAimHeightScale = 1.0f;
float k_turretInitialRange = 0.0f;
float k_turretInitialSpeeds[2] = {0.0f, 0.0f};
float k_turretMaximumTurnScale = 1.0f;
float k_turretNegativeAimTolerance = 0.01f;
float k_turretPositiveAimTolerance = 0.01f;
float k_turretStateTimeout = 0.0f;
float k_turretTurnLimitThreshold = 100.0f;
float k_turretHeadingCosineScale = 0.5f;
float k_turretHeadingSineScale = 0.5f;
float k_turretIdentityQuaternionW = 1.0f;
float k_turretInvertedAimAngle = 3.1415927f;
float k_turretQuaternionAngleScale = 0.5f;
float k_turretTurnAngleScale = 0.5f;
struct { float x, y, z; } k_turretUpDirection = {0.0f, 1.0f, 0.0f};
float k_turretVerticalAimLowerLimit = -0.99f;
float k_turretVerticalAimUpperLimit = 0.99f;
float g_turretAimSine;
float g_frameElapsedTime;
char g_turretDispatchTable[64];
char g_world[256];

void AI_DynTurretGetTargetInfo(void *player, void *rider, void *result) {
    (void)player; (void)rider;
    if (g_stub_target_info_hook) g_stub_target_info_hook(result);
}
void Actor_RequestActorState(void) {}
void Rumble_TestActorStateBit(void) {}
void Turret_AdvanceRomEntry(void) {}
void Turret_CalcOrientMtxRomEntry(void) {}
void Turret_DecreaseHealthRomEntry(void) {}
void Turret_SpecialEffectsRomEntry(void) {}
void Barrel_SetLoopingSound(void *a, void *b, int c) { (void)a; (void)b; (void)c; STUB_CHECK_STACK(); }
void Barrel_StopActorLoopingSound(void *a, void *b) { (void)a; (void)b; STUB_CHECK_STACK(); }
void Barrel_UpdateTrackGoals(void) {}
void Turret_Move(void *a, void *b, int c, void *d) { (void)a; (void)b; (void)c; (void)d; STUB_CHECK_STACK(); }
void Barrel_ApplyClampedTurn(void *actor, void *rider, float rate, float turn) {
    (void)actor; (void)rider; (void)rate;
    STUB_CHECK_STACK();
    g_stub_turn_calls++;
    g_stub_turn_error = turn;
}
float Gobjinst_GetActorHeight(void *actor) { (void)actor; return 0.0f; }
void Graphu64_AddVec3(float *out, const float *a, const float *b) {
    out[0] = a[0] + b[0]; out[1] = a[1] + b[1]; out[2] = a[2] + b[2];
}
void Graphu64_SubtractVectors(float *out, const float *a, const float *b) {
    out[0] = a[0] - b[0]; out[1] = a[1] - b[1]; out[2] = a[2] - b[2];
}
void Graphu64_CrossVectors(float *out, const float *a, const float *b) {
    float x = a[1] * b[2] - a[2] * b[1];
    float y = a[2] * b[0] - a[0] * b[2];
    float z = a[0] * b[1] - a[1] * b[0];
    out[0] = x; out[1] = y; out[2] = z;
}
void Graphu64_NormalizeVec3(float *v) {
    float length = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    STUB_CHECK_STACK();
    if (length > 0.0f) { v[0] /= length; v[1] /= length; v[2] /= length; }
}
void Graphu64_TransformDirectionTranspose(void *matrix, const float *in, float *out) {
    (void)matrix;
    out[0] = in[0]; out[1] = in[1]; out[2] = in[2];
}
float Graphu64_ApproachValue(float current, float target, float rate) { (void)current; (void)rate; return target; }
float Graphu64_GetVerticalAngle(const float *v) { (void)v; return 0.0f; }
void Graphu64_WrapPeriodicValue(float *v) { (void)v; }
float Graphu64_ArcCos(float v) { STUB_CHECK_STACK(); return acosf(v); }
float Gu_Sinf(float v) { STUB_CHECK_STACK(); return sinf(v); }
float Math_Cosf(float v) { STUB_CHECK_STACK(); return cosf(v); }
float Gu_Sqrtf(float v) { STUB_CHECK_STACK(); return sqrtf(v); }
void MatrixFromQuaternion(const float *q, float *matrix) {
    (void)matrix;
    STUB_CHECK_STACK();
    g_stub_matrix_calls++;
    g_stub_matrix_quat[0] = q[0]; g_stub_matrix_quat[1] = q[1]; g_stub_matrix_quat[2] = q[2]; g_stub_matrix_quat[3] = q[3];
}
void Graphu64_LimitVectorLength(void) {}
void Graphu64_MultiplyAffineMatrices(void) {}
void MultiplyQuaternions(void) {}
void ScaleMatrixLocal(void) {}
void SwapMatrixUpForward(void) {}
void TranslateMatrix(void) {}
