#include "PORT/STORAGE_VIEW.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800D7028 */
extern void * g_screenMessageSubstitutionReplacement;
#define g_screenMessageSubstitutionReplacement STORAGE_VIEW(g_screenMessageSubstitutionReplacement, char [])
extern char s_menuTimesTextFragmentUsRev1[];
void *g_skyPostscaledscreenmessageDataAddressWords[3] = {
    { 0u }, { 0x800D7028u }, { 0x800D3660u },
};
#endif
