#include "COMMON/OUTPUT.H"
#include "COMMON/CHANNEL.H"

int Gsky_StartFadeModeTwo(struct CCollisionResults *output) {
    output->contactValue = 0;
    output->typeFC = 2;
    return 2;
}
