#include "include_asm.h"

#if defined(VERSION_US_REV1)
/* bytes live in the preceding array */
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: data/unresolved/800E10E4 */
extern char g_Level_GetScreenEventTableAddress[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_overlaysNineConstantsConstantWords[3] = {
    { 0x0043C6E4u }, { 0x0043C6D4u }, { 0x0043C704u },
};
#else
#line 10
void *g_overlaysNineConstantsConstantWords[3] = {
    (void *)(g_Level_GetScreenEventTableAddress + 484), (void *)(g_Level_GetScreenEventTableAddress + 468), (void *)(g_Level_GetScreenEventTableAddress + 516),
};
#endif
#endif
