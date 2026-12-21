#ifndef COMMON_LIBSN_AND_RESIDENT_CALLBACKS_H
#define COMMON_LIBSN_AND_RESIDENT_CALLBACKS_H
#include "TYPES.H"

extern void Libsn_WritePortByte(s32 address, s32 value);

extern void Turret_Advance();
extern void Turret_DecreaseHealth();
extern void Turret_CalcOrientMtx();
extern void Turret_SpecialEffects();

extern void PitchMatrix(void *matrixStorage, f32 pitchAngle);
#endif
