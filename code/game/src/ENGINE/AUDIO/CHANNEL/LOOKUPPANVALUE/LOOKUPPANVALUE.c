#include "TYPES.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800D0964_unclaimed_D162C */
unsigned int g_LookuppanvalueEncodedWords[1] = {
    0x3FA8AFC2,
};

typedef struct VoiceScaleEntry { f32 soundId, scale; } VoiceScaleEntry;

VoiceScaleEntry g_soundVolumeScales[31] = {
    {1.0f, 0.85f}, {1.0f, 0.85f}, {1.0f, 0.85f}, {1.0f, 0.9f},
    {1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 1.0f},
    {1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 1.0f},
    {1.0f, 1.0f}, {1.0f, 0.9f}, {1.0f, 1.0f}, {1.0f, 1.0f},
    {1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 1.0f},
    {1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 1.0f},
    {1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 1.0f},
    {1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 1.0f},
};
#endif
#if defined(__has_include)
#endif
/* end of guest layout checks */
