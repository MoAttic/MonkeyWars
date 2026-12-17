#include "COMMON/RESIDENTSTATE.H"
#include "TYPES.H"
#include "RENDER/SETN64_GETPACKSECTION.H"





void Textload_ReadTextureAnimationInfo(s32 **textureResource, Shared_AnimInfo *animInfo) {
    s32 *texturePack;
    s32 *tmp;

#if __SIZEOF_POINTER__ > 4
    texturePack = GUEST_GET(*(N64cGuestPtr *)textureResource, s32 *);
#else
#line 13
    texturePack = *textureResource;
#endif
    if (*texturePack != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(animInfo->frame, SetN64_GetPackSection(texturePack, 0));
#else
#line 15
        animInfo->frame = SetN64_GetPackSection(texturePack, 0);
#endif
#line 16
        tmp = SetN64_GetPackSection(texturePack, 1);
        animInfo->count = *tmp;
        tmp = SetN64_GetPackSection(texturePack, 2);
        animInfo->variationCount = *tmp;
        return;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(animInfo->frame, 0);
#else
#line 22
    animInfo->frame = 0;
#endif
#line 23
    animInfo->count = 0;
    animInfo->variationCount = 0;
}
