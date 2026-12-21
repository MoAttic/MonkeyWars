#include "COMMON/HOST_LIBC.H"
#include "include_asm.h"
#include "TYPES.H"
#include "RENDER/SETN64_GETPACKSECTION.H"

extern s32 g_texturePaletteOverrideEnabled;

extern s32 Ppdecom_UnpackResource(void *, s32);
extern s32 SetN64_GetSizedPackSection(s32 packAddress, s32 sectionIndex, s32 *sectionSizeOut);
extern s32 SetN64_GetPackSectionSize(s32 *table, s32 index);
extern s32 **Cache_AllocResourceBlock(s32, void *, s32);
extern void Cache_ReplaceResourceBlock(s32, void *, s32 **);


#if __SIZEOF_POINTER__ > 4
typedef struct {
    N64cGuestPtr handle;
    s32 reservedWord;
    u32 flags;
} Resource;
#else
#line 15
typedef struct {
    s32 **handle;
    s32 reservedWord;
    u32 flags;
} Resource;
#endif

/* Recolours the RGBA5551 frames of a resource by the global or per-resource colour mode, then rebuilds it as a three-part block holding the header, one selected entry of list 1 and one of list 2. */
void Textload_PrepareTextureVariation(s32 textureResource, Resource *handle) {
    u32 size;
    s32 rem1;
    s32 rem2;
    s32 *obj;
    s32 *list2;
    s32 *list1;
    s32 count;
    s32 mode;
    s32 i;
    s32 j;
    s32 n;
    s32 kind;
    s32 len0;
    s32 len1;
    s32 len2;
    s32 off1;
    s32 off2;
    s32 total;
    s32 **res;
    s32 *hdr;
    s32 *entry;

    if (Ppdecom_UnpackResource(handle, textureResource >= 0) == 0) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    obj = GUEST_GET(*(N64cGuestPtr *)GUEST_GET(handle->handle, void *), s32 *);
#else
#line 57
    obj = *handle->handle;
#endif
    if (*obj == 0) {
        return;
    }
    list2 = SetN64_GetPackSection(obj, 2);
    count = *list2;
    if (count != 0) {
        rem2 = textureResource % count;
    } else {
        rem2 = 0;
    }
    list1 = SetN64_GetPackSection(obj, 1);
    rem1 = textureResource % *list1;
    if (g_texturePaletteOverrideEnabled != 0) {
        mode = 4;
    } else {
        mode = handle->flags >> 30;
    }
    if (mode != 0) {
        kind = *(u8 *)SetN64_GetPackSection(obj, 0);
        if (kind < 2) if (kind >= 0) {
            for (i = 0; i < count; i++) {
#if __SIZEOF_POINTER__ > 4
                u16 *data = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, list2), i, &size), u16 *);
#else
#line 70
                u16 *data = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(int, list2), i, &size), void *);
#endif
#line 71
                n = size >> 1;
                for (j = 0; j < n; j++) {
                    u32 r = (data[j] >> 8) & 0xF8;
                    u32 g = (data[j] >> 3) & 0xF8;
                    u32 b = (data[j] << 2) & 0xF8;
                    u32 a = data[j] & 1;
                    switch (mode) {
                    case 1:
                        data[j] = (g << 8) | (r << 3) | (b >> 2) | a;
                        break;
                    case 2:
                        data[j] = (r << 8) | (r << 3) | (b >> 2) | a;
                        break;
                    case 3:
                        data[j] = (g << 8) | (g << 3) | (b >> 2) | a;
                        break;
                    case 4:
                        data[j] = (r + b + g) / 12 | a;
                        break;
                    }
                }
            }
        }
    }
    if (textureResource < 0) {
        return;
    }
    len0 = SetN64_GetPackSectionSize(obj, 0);
    len1 = SetN64_GetPackSectionSize(list1, rem1) + 16;
    if (count != 0) {
        len2 = SetN64_GetPackSectionSize(list2, rem2) + 16;
    } else {
        len2 = 8;
    }
    total = ((len0 + 7) & ~7) + 24;
    off1 = total;
    total += (len1 + 7) & ~7;
    off2 = total;
    total += (len2 + 7) & ~7;
    res = Cache_AllocResourceBlock(0, handle, total);
    if (res != 0) {
#if __SIZEOF_POINTER__ > 4
        hdr = GUEST_GET(*(N64cGuestPtr *)res, s32 *);
#else
#line 112
        hdr = *res;
#endif
        hdr[0] = 3;
        hdr[1] = 24;
        hdr[2] = off1;
        hdr[3] = off2;
        Libc_CopyBytes(SetN64_GetPackSection(hdr, 0), SetN64_GetPackSection(obj, 0), SetN64_GetPackSectionSize(obj, 0));
        entry = SetN64_GetPackSection(hdr, 1);
        entry[0] = 1;
        entry[1] = 16;
        Libc_CopyBytes(SetN64_GetPackSection(entry, 0), SetN64_GetPackSection(list1, rem1), SetN64_GetPackSectionSize(list1, rem1));
        entry = SetN64_GetPackSection(hdr, 2);
        if (count != 0) {
            entry[0] = 1;
            entry[1] = 16;
            Libc_CopyBytes(SetN64_GetPackSection(entry, 0), SetN64_GetPackSection(list2, rem2), SetN64_GetPackSectionSize(list2, rem2));
        } else {
            entry[0] = 0;
        }
    }
    Cache_ReplaceResourceBlock(0, handle, res);
}

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_TEXTLOAD_TEXTLOAD_LOADTEXTUREFRAME_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_TEXTLOAD_TEXTLOAD_LOADTEXTUREFRAME_C.H"
#endif
#endif
/* end of guest layout checks */
