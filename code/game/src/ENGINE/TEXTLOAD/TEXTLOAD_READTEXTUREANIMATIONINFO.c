#include "COMMON/RESIDENTSTATE.H"
#include "TYPES.H"
#include "RENDER/GETPACKSECTION.H"





void Textload_ReadTextureAnimationInfo(void *textureResource, Shared_AnimInfo *animInfo) {
    s32 *texturePack;
    s32 *tmp;

    texturePack = ((s32 *)(*(void **)textureResource));
    if (*texturePack != 0) {
        ((animInfo->frame) = (GetPackSection(texturePack, 0)));
#line 16
        tmp = GetPackSection(texturePack, 1);
        animInfo->count = *tmp;
        tmp = GetPackSection(texturePack, 2);
        animInfo->variationCount = *tmp;
        return;
    }
    ((animInfo->frame) = (void *)(0));
#line 23
    animInfo->count = 0;
    animInfo->variationCount = 0;
}
