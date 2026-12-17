#include "COMMON/VECTOR3.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CDA3C_unclaimed_CE6E0 */
unsigned int g_GActorradialdirectionsEncodedWords[4] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
};

CVector3 g_actorRadialDirections[8] = {
    {0.0f, 0.0f, 1.0f},
    {0.70710677f, 0.0f, 0.70710677f},
    {1.0f, 0.0f, 0.0f},
    {0.70710677f, 0.0f, -0.70710677f},
    {0.0f, 0.0f, -1.0f},
    {-0.70710677f, 0.0f, -0.70710677f},
    {-1.0f, 0.0f, 0.0f},
    {-0.70710677f, 0.0f, 0.70710677f},
};
#endif
