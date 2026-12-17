#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LISTNODE.H"
#include "AUDIO/AUDIO_INSERTCHANNELLINK.H"

void Audio_InsertChannelLink(void **listHead, Field_void_4 *channelLink) {
#if __SIZEOF_POINTER__ > 4
    *(N64cGuestPtr *)channelLink = *(N64cGuestPtr *)listHead;
    GUEST_SET(channelLink->value, listHead);
    GUEST_SET(GUEST_GET(*(N64cGuestPtr *)listHead, Field_void_4 *)->value, channelLink);
    GUEST_SET(*(N64cGuestPtr *)listHead, channelLink);
#else
#line 6
    *(void **)channelLink = *listHead;
    channelLink->value = listHead;
    ((Field_void_4 *)((*listHead)))->value = channelLink;
    *listHead = channelLink;
#endif
}
