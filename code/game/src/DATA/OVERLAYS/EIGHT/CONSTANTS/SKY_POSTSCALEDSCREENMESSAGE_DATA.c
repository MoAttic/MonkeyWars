#include "PORT/STORAGE_VIEW.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800D7028 */
extern GUEST_PTR_FIELD(void *) g_screenMessageSubstitutionReplacement;
#define g_screenMessageSubstitutionReplacement STORAGE_VIEW(g_screenMessageSubstitutionReplacement, char [])
extern char s_menuTimesTextFragmentUsRev1[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_skyPostscaledscreenmessageDataAddressWords[3] = {
    { 0u }, { 0x800D7028u }, { 0x800D3660u },
};
#else
#line 6
void *g_skyPostscaledscreenmessageDataAddressWords[3] = {
    0, g_screenMessageSubstitutionReplacement, (void *)(s_menuTimesTextFragmentUsRev1 + 12),
};
#endif
#endif
