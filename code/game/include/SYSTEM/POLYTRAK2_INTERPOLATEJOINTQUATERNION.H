#ifndef SYSTEM_POLYTRAK2_INTERPOLATEJOINTQUATERNION_H
#define SYSTEM_POLYTRAK2_INTERPOLATEJOINTQUATERNION_H
#include "COMMON/STREAM.H"
extern void *Polytrak2_BitAddressToByteAddress(uint64_t value);
extern float Polytrak2_UnpackUnitValue(float value, int bits);
extern f32 Polytrak2_ScaleToRange(f32 value, f32 lower, f32 upper);
extern void Polytrak2_WriteBitsAtAddress(uint64_t bitAddress, u32 bitCount, u32 fieldValue);
extern void *Polytrak2_BitAddressToWordAddress(uint64_t bitAddress);
extern Polytrak2QuantizationRange Polytrak2_ComputeQuantizationRange(f32 minimumValue, f32 maximumValue, f32 maximumError);
extern void Polytrak2_WriteBitsAndAdvance(uint64_t *bitCursor, u32 bitCount, u32 fieldValue);
extern void * Polytrak2_GetResidentResource(void *object);
extern uint64_t Polytrak2_ByteAddressToBitAddress(const void *byteAddress);
extern u32 Polytrak2_ReadBitsAndAdvance(uint64_t *stream, u32 width);
extern int Polytrak2_ReadBitsAtAddress(uint64_t bitAddress, unsigned int width);

#include "TYPES.H"
void Polytrak2_InterpolateJointQuaternion(void *animationLinks, s32 jointIndex, void *cQuatern);
void Polytrak2_InterpolateJointTranslation(void *animationLinks, s32 jointIndex, void *translationOut);
#endif
