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
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_AUDIO_CHANNEL_LOOKUPPANVALUE_LOOKUPPANVALUE_C.H")
#include "../../../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_AUDIO_CHANNEL_LOOKUPPANVALUE_LOOKUPPANVALUE_C.H"
#endif
#endif
/* end of guest layout checks */
