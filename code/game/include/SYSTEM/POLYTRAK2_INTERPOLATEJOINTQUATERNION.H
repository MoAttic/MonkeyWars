#ifndef SYSTEM_POLYTRAK2_INTERPOLATEJOINTQUATERNION_H
#define SYSTEM_POLYTRAK2_INTERPOLATEJOINTQUATERNION_H
#include "COMMON/STREAM.H"
extern void *Polytrak2_BitAddressToByteAddress(uintptr_t value);
extern float Polytrak2_UnpackUnitValue(float value, int bits);
extern f32 Polytrak2_ScaleToRange(f32 value, f32 lower, f32 upper);
extern void Polytrak2_WriteBitsAtAddress(uintptr_t bitAddress, u32 bitCount, u32 fieldValue);
extern void *Polytrak2_BitAddressToWordAddress(uintptr_t bitAddress);
extern Polytrak2QuantizationRange Polytrak2_ComputeQuantizationRange(f32 minimumValue, f32 maximumValue, f32 maximumError);
extern void Polytrak2_WriteBitsAndAdvance(uintptr_t *bitCursor, u32 bitCount, u32 fieldValue);
extern void * Polytrak2_GetResidentResource(void *object);
extern uintptr_t Polytrak2_ByteAddressToBitAddress(const void *byteAddress);
extern u32 Polytrak2_ReadBitsAndAdvance(uintptr_t *stream, u32 width);
extern int Polytrak2_ReadBitsAtAddress(uintptr_t bitAddress, unsigned int width);
#endif
