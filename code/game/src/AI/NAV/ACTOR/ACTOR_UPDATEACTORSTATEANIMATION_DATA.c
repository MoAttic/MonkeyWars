#include "include_asm.h"

/* ROM-grounded data: src/Actor_UpdateActorStateAnimationConstantWords.c
   The cartridge's 8 bytes 41 F0 00 00 00 00 00 00 are the double 2^32 (g_actorAnimationUnsignedConversionBias, added
   to a negative s32 converted to double). Written as two unsigned int words the little-endian port read the double
   as 5e-315, so Actor_UpdateActorStateAnimation counted a state as ended when counter < threshold where the oracle
   did not (Barrel_UpdateActorController, pp-1p-match poll 9846: one extra animation-variant draw). */
const double g_Actor_UpdateActorStateAnimationConstantWords[1] = {
    4294967296.0,
};
