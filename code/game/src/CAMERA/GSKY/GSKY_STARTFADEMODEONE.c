#include "COMMON/OUTPUT.H"
#include "COMMON/CHANNEL.H"

/** Reset the word at 0x100 and enable the word at 0xFC. */
void Gsky_StartFadeModeOne(struct CCollisionResults *output) {
    output->contactValue = 0;
    output->typeFC = 1;
}
