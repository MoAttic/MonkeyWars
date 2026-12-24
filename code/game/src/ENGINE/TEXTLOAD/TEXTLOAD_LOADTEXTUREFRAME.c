#include <string.h>
#include "COMMON/HOST_LIBC.H"
#include "include_asm.h"
#include "TYPES.H"
#include "RENDER/GETPACKSECTION.H"

extern s32 g_texturePaletteOverrideEnabled;

extern s32 Ppdecom_UnpackResource(void *, s32);
extern void *GetSizedPackSection(void * packAddress, s32 sectionIndex, s32 *sectionSizeOut);
extern s32 GetPackSectionSize(s32 *table, s32 index);
extern s32 **Cache_AllocResourceBlock(s32, void *, s32);
extern void Cache_ReplaceResourceBlock(s32, void *, s32 **);


typedef struct {
    void *handle;
    s32 reservedWord;
    u32 flags;
} Resource;

/* Recolours the RGBA5551 frames of a resource by the global or per-resource colour mode, then rebuilds it as a three-part block holding the header, one selected entry of list 1 and one of list 2. */
void Textload_PrepareTextureVariation(uintptr_t argument, struct ResourceLoadRequest *loadRequest) {
    s32 textureResource = (s32)argument;
    Resource *handle = (Resource *)loadRequest;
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
    obj = ((s32 *)(*(void **)((void *)(handle->handle))));
    if (*obj == 0) {
        return;
    }
    list2 = GetPackSection(obj, 2);
    count = *list2;
    if (count != 0) {
        rem2 = textureResource % count;
    } else {
        rem2 = 0;
    }
    list1 = GetPackSection(obj, 1);
    rem1 = textureResource % *list1;
    if (g_texturePaletteOverrideEnabled != 0) {
        mode = 4;
    } else {
        mode = handle->flags >> 30;
    }
    if (mode != 0) {
        kind = *(u8 *)GetPackSection(obj, 0);
        if (kind < 2) if (kind >= 0) {
            for (i = 0; i < count; i++) {
                /* The palette entries are big endian RGBA5551 pixels, the bytes the installer wrote and keyed its PNGs by. */
                u8 *data = ((u8 *)(GetSizedPackSection(list2, i, &size)));
                n = size >> 1;
                for (j = 0; j < n; j++) {
                    u32 pixel = ((u32)data[j * 2] << 8) | data[j * 2 + 1];
                    u32 r = (pixel >> 8) & 0xF8;
                    u32 g = (pixel >> 3) & 0xF8;
                    u32 b = (pixel << 2) & 0xF8;
                    u32 a = pixel & 1;
                    switch (mode) {
                    case 1:
                        pixel = (g << 8) | (r << 3) | (b >> 2) | a;
                        break;
                    case 2:
                        pixel = (r << 8) | (r << 3) | (b >> 2) | a;
                        break;
                    case 3:
                        pixel = (g << 8) | (g << 3) | (b >> 2) | a;
                        break;
                    case 4:
                        pixel = (r + b + g) / 12 | a;
                        break;
                    default:
                        continue;
                    }
                    data[j * 2] = (u8)(pixel >> 8);
                    data[j * 2 + 1] = (u8)pixel;
                }
            }
        }
    }
    if (textureResource < 0) {
        return;
    }
    len0 = GetPackSectionSize(obj, 0);
    len1 = GetPackSectionSize(list1, rem1) + 16;
    if (count != 0) {
        len2 = GetPackSectionSize(list2, rem2) + 16;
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
        hdr = ((s32 *)(*(void **)res));
        hdr[0] = 3;
        hdr[1] = 24;
        hdr[2] = off1;
        hdr[3] = off2;
        hdr[4] = total;
        memcpy(GetPackSection(hdr, 0), GetPackSection(obj, 0), GetPackSectionSize(obj, 0));
        entry = GetPackSection(hdr, 1);
        entry[0] = 1;
        entry[1] = 16;
        entry[2] = len1;
        memcpy(GetPackSection(entry, 0), GetPackSection(list1, rem1), GetPackSectionSize(list1, rem1));
        entry = GetPackSection(hdr, 2);
        if (count != 0) {
            entry[0] = 1;
            entry[1] = 16;
            entry[2] = len2;
            memcpy(GetPackSection(entry, 0), GetPackSection(list2, rem2), GetPackSectionSize(list2, rem2));
        } else {
            entry[0] = 0;
            entry[1] = len2;
        }
    }
    Cache_ReplaceResourceBlock(0, handle, res);
}

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#endif
/* end of guest layout checks */
