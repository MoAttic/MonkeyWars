#include "PORT/STORAGE_VIEW.H"
#include "MENU/GFX/IMAGE.H"
#include "MATH/N64_ENG.H"
#include "RESMGR/resmgr_stream_callbacks.H"
#include "include_asm.h"
#include "COMMON/SLOTRECATCV1.H"
#include "TYPES.H"
#include "RESMGR/resmgr_stream_io.H"

/* Advances the deferred-release timers: for each of the g_frontendResourceTextureCount slots (all reset first when mode
   is 1) whose owner is not -1, counts the delay down, and once it has run out releases the slot's
   loaded resource data through Image_ReleaseImage, clearing its loaded flag, and clears the owner. */







extern unsigned char g_frontendResourceTextureCount[];
#define g_frontendResourceTextureCount STORAGE_VIEW(g_frontendResourceTextureCount, ArchiveImageReleasePool)


void Node_UpdateImageReleaseTimers(s32 mode) {
    s32 i;

    for (i = 0; i < g_frontendResourceTextureCount.count; i++) {
        if (mode == 1) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_frontendResourceTextureCount.timers, struct TimerFrontendUpdateImageReleaseTimers *)[i].delay = 0;
#else
#line 27
            g_frontendResourceTextureCount.timers[i].delay = 0;
#endif
#line 28
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_frontendResourceTextureCount.timers, struct TimerFrontendUpdateImageReleaseTimers *)[i].owner = 0;
#else
#line 28
            g_frontendResourceTextureCount.timers[i].owner = 0;
#endif
#line 29
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_frontendResourceTextureCount.timers, struct TimerFrontendUpdateImageReleaseTimers *)[i].owner != -1) {
#else
#line 30
        if (g_frontendResourceTextureCount.timers[i].owner != -1) {
#endif
#line 31
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_frontendResourceTextureCount.timers, struct TimerFrontendUpdateImageReleaseTimers *)[i].delay > 0) {
#else
#line 31
            if (g_frontendResourceTextureCount.timers[i].delay > 0) {
#endif
#line 32
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_frontendResourceTextureCount.timers, struct TimerFrontendUpdateImageReleaseTimers *)[i].delay--;
#else
#line 32
                g_frontendResourceTextureCount.timers[i].delay--;
#endif
#line 33
            } else {
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(g_frontendResourceTextureCount.resources, struct ResourceFrontendUpdateImageReleaseTimers *)[i].flags & 1) {
#else
#line 34
                if (g_frontendResourceTextureCount.resources[i].flags & 1) {
#endif
#line 35
#if __SIZEOF_POINTER__ > 4
                    Image_ReleaseImage(GUEST_GET(GUEST_GET(g_frontendResourceTextureCount.resources, struct ResourceFrontendUpdateImageReleaseTimers *)[i].data, struct OwnedImage *));
#else
#line 35
                    Image_ReleaseImage((struct OwnedImage *)g_frontendResourceTextureCount.resources[i].data);
#endif
#line 36
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_frontendResourceTextureCount.resources, struct ResourceFrontendUpdateImageReleaseTimers *)[i].flags &= ~1;
#else
#line 36
                    g_frontendResourceTextureCount.resources[i].flags &= ~1;
#endif
#line 37
                }
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_frontendResourceTextureCount.timers, struct TimerFrontendUpdateImageReleaseTimers *)[i].owner = 0;
#else
#line 38
                g_frontendResourceTextureCount.timers[i].owner = 0;
#endif
#line 39
            }
        }
    }
}

typedef struct {
    char pad0[0x20];
} Texture;
typedef struct {
    char pad0[4];
    s32 stamp;
    u16 flags;
    char pad0A[2];
    Texture texture;
} TextureSlot;
typedef struct {
    s32 offset;
    s8 fmt;
    s8 siz;
    s8 wid;
    char pad7[1];
} Tile;
typedef struct {
    char pad0[8];
    s16 depth;
    char pad0A[0x0E];
    s32 base;
    s32 size;
} Image;
#if __SIZEOF_POINTER__ > 4
typedef struct {
    s32 loaded;
    Tile tiles[96];
    N64cGuestPtr offsets[96];
    N64cGuestPtr slotsByPass;
    N64cGuestPtr listsByPass;
    N64cGuestPtr image;
    u8 loads;
    char pad491[3];
    s32 stamp;
    s16 held;
    char pad49A[2];
} Bank;
#else
#line 68
typedef struct {
    s32 loaded;
    Tile tiles[96];
    u8 *offsets[96];
    TextureSlot **slotsByPass;
    s32 **listsByPass;
    Image *image;
    u8 loads;
    char pad491[3];
    s32 stamp;
    s16 held;
    char pad49A[2];
} Bank;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct {
    char pad0[0x30];
    s32 base;
    char pad34[0x24];
    N64cGuestPtr banks;
} Tables;
#else
#line 81
typedef struct {
    char pad0[0x30];
    s32 base;
    char pad34[0x24];
    Bank *banks;
} Tables;
#endif
typedef struct {
    s32 handle;
    s32 name;
    char pad8[0x218];
    Tables tables;
} File;
extern struct t_resource g_frontendResourceState;
#define g_frontendResourceState STORAGE_VIEW(g_frontendResourceState, File)
extern char s_frontendResourceOpenMode;
#define s_frontendResourceOpenMode STORAGE_VIEW(s_frontendResourceOpenMode, s32)
extern void *Cache_AllocateMemory(s32 size);
extern void XStdio_CloseStream(void);
extern void Frontend_ClearOwnedImage(int value);
extern void Frontend_ReleaseOwnedImageBuffers(Texture *texture);
extern void Frontend_ConfigureOwnedImage(Texture *texture, unsigned char kind, short fmt, short siz, short wid, short siz2, s32 zero,
                          s32 bytes, int offset, s32 zero2, s32 pitch, int list, short depth);
extern void Image_SwizzleImage(Texture *texture);
extern void Smp_CopyAndSwizzleImage(Texture *into, Texture *from);
extern void Smp_SetImageStateWord(s32 flag);

void *Node_GetBankTileTexture(u8 which, s32 group, s32 pass) {
    s32 sizes[96];
    Texture scratch;
    Texture *texture;
    Texture *into;
    Image *image;
    s32 kind;
    Tile *tile;
    TextureSlot *slot;
    s32 threshold;
    Bank *bank;
    TextureSlot *slots;
    s32 index;
    s32 code;
    s32 stamp;
    s32 size;
    s32 bytes;
    s32 i;

#if __SIZEOF_POINTER__ > 4
    slots = GUEST_GET(GUEST_GET(GUEST_GET(g_frontendResourceState.tables.banks, Bank *)[group].slotsByPass, N64cGuestPtr *)[pass], TextureSlot *);
#else
#line 124
    slots = g_frontendResourceState.tables.banks[group].slotsByPass[pass];
#endif
    index = which;
    {
    if (slots[index].flags & 1) {
        Bank *cachedBank;
        stamp = N64Eng_GetFrameCounter() + 10;
        slots[index].stamp = stamp;
#if __SIZEOF_POINTER__ > 4
        cachedBank = &GUEST_GET(g_frontendResourceState.tables.banks, Bank *)[group];
#else
#line 131
        cachedBank = &g_frontendResourceState.tables.banks[group];
#endif
        if (cachedBank->held == 0 && cachedBank->stamp != -1) {
            cachedBank->stamp = stamp;
        }
        return &slots[which].texture;
    }
    }
    kind = 0;
    N64Eng_GetTimeSeconds();
#if __SIZEOF_POINTER__ > 4
    image = GUEST_GET(GUEST_GET(g_frontendResourceState.tables.banks, Bank *)[group].image, Image *);
#else
#line 140
    image = g_frontendResourceState.tables.banks[group].image;
#endif
#if __SIZEOF_POINTER__ > 4
    tile = &GUEST_GET(g_frontendResourceState.tables.banks, Bank *)[group].tiles[index];
#else
#line 141
    tile = &g_frontendResourceState.tables.banks[group].tiles[index];
#endif
    slot = &slots[index];
    code = 0;
    if (tile->fmt == 0 || tile->siz == 0) {
        return 0;
    }
    texture = &slot->texture;
#if __SIZEOF_POINTER__ > 4
    Frontend_ClearOwnedImage(GUEST_WORD(s32, texture));
#else
#line 148
    Frontend_ClearOwnedImage((s32)texture);
#endif
#line 149
    into = texture;
    if (image->depth == 0) {
        code = 32;
    } else if (image->depth < 17) {
        code = 4;
    } else if (image->depth < 257) {
        code = 8;
    }
    if (image->depth > 0) {
        kind = 20;
        if (code == 8) {
            kind = 30;
        }
    } else if (code == 16) {
        kind = 28;
    } else if (code == 24) {
        kind = 8;
    } else if (code == 32) {
        kind = 12;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_frontendResourceState.tables.banks, Bank *)[group].loaded == 0) {
#else
#line 169
    if (g_frontendResourceState.tables.banks[group].loaded == 0) {
#endif
        Tables *tables = &g_frontendResourceState.tables;

#if __SIZEOF_POINTER__ > 4
        bank = &GUEST_GET(tables->banks, Bank *)[group];
#else
#line 172
        bank = &tables->banks[group];
#endif
        g_frontendResourceState.handle = XStdio_OpenStream(&g_frontendResourceState.name, &s_frontendResourceOpenMode);
#if __SIZEOF_POINTER__ > 4
        size = GUEST_GET(bank->image, Image *)->size;
#else
#line 174
        size = bank->image->size;
#endif
        i = 0;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(bank->offsets[0], Cache_AllocateMemory(size));
#else
#line 176
        bank->offsets[0] = Cache_AllocateMemory(size);
#endif
#if __SIZEOF_POINTER__ > 4
        XStdio_SeekStream(g_frontendResourceState.handle, g_frontendResourceState.tables.base + GUEST_GET(bank->image, Image *)->base, 0);
#else
#line 177
        XStdio_SeekStream(g_frontendResourceState.handle, g_frontendResourceState.tables.base + bank->image->base, 0);
#endif
#if __SIZEOF_POINTER__ > 4
        XStdio_ReadStream(GUEST_GET(GUEST_GET(g_frontendResourceState.tables.banks, Bank *)[group].offsets[0], u8 *), size, 1, g_frontendResourceState.handle);
#else
#line 178
        XStdio_ReadStream(g_frontendResourceState.tables.banks[group].offsets[0], size, 1, g_frontendResourceState.handle);
#endif
        do {
            sizes[i] = bank->tiles[i].wid * bank->tiles[i].siz;
            sizes[i] = sizes[i] * code / 8;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(bank->offsets[i], GUEST_GET(bank->offsets[0], u8 *) + (bank->tiles[i].offset - GUEST_GET(bank->image, Image *)->base));
#else
#line 182
            bank->offsets[i] = bank->offsets[0] + (bank->tiles[i].offset - bank->image->base);
#endif
            i += 1;
        } while (i < 96);
        threshold = 0x1000;
        if (image->depth > 0) {
            threshold = 0x800;
        }
        i = 0;
        do {
            if (threshold < sizes[i]) {
#if __SIZEOF_POINTER__ > 4
                Tile *big = &GUEST_GET(g_frontendResourceState.tables.banks, Bank *)[group].tiles[i];
#else
#line 192
                Tile *big = &g_frontendResourceState.tables.banks[group].tiles[i];
#endif

#if __SIZEOF_POINTER__ > 4
                Frontend_ClearOwnedImage(GUEST_WORD(s32, &scratch));
#else
#line 194
                Frontend_ClearOwnedImage((s32)&scratch);
#endif
#line 195
                Frontend_ConfigureOwnedImage(&scratch, kind, big->fmt, big->siz, big->wid, big->siz, 0, sizes[i],
#if __SIZEOF_POINTER__ > 4
                              GUEST_WORD(int, GUEST_GET(GUEST_GET(g_frontendResourceState.tables.banks, Bank *)[group].offsets[i], u8 *)), 0, image->depth * 2,
#else
#line 196
                              GUEST_WORD(int, g_frontendResourceState.tables.banks[group].offsets[i]), 0, image->depth * 2,
#endif
#if __SIZEOF_POINTER__ > 4
                              GUEST_WORD(int, GUEST_GET(GUEST_GET(GUEST_GET(g_frontendResourceState.tables.banks, Bank *)[group].listsByPass, N64cGuestPtr *)[pass], s32 *)), image->depth);
#else
#line 197
                              GUEST_WORD(int, g_frontendResourceState.tables.banks[group].listsByPass[pass]), image->depth);
#endif
                Image_SwizzleImage(&scratch);
                Frontend_ReleaseOwnedImageBuffers(&scratch);
            }
            i += 1;
        } while (i < 96);
        XStdio_CloseStream();
        g_frontendResourceState.handle = 0;
        bank->loaded = 1;
    }
    bytes = tile->wid * tile->siz * code >> 3;
    Frontend_ConfigureOwnedImage(texture, kind, tile->fmt, tile->siz, tile->wid, tile->siz, 0,
#if __SIZEOF_POINTER__ > 4
                  bytes, GUEST_WORD(int, GUEST_GET(GUEST_GET(g_frontendResourceState.tables.banks, Bank *)[group].offsets[which], u8 *)), 0,
#else
#line 209
                  bytes, GUEST_WORD(int, g_frontendResourceState.tables.banks[group].offsets[which]), 0,
#endif
#if __SIZEOF_POINTER__ > 4
                  image->depth * 2, GUEST_WORD(int, GUEST_GET(GUEST_GET(GUEST_GET(g_frontendResourceState.tables.banks, Bank *)[group].listsByPass, N64cGuestPtr *)[pass], s32 *)), image->depth);
#else
#line 210
                  image->depth * 2, GUEST_WORD(int, g_frontendResourceState.tables.banks[group].listsByPass[pass]), image->depth);
#endif
    Smp_SetImageStateWord(0);
    Smp_CopyAndSwizzleImage(into, texture);
    Smp_SetImageStateWord(1);
    N64Eng_GetTimeSeconds();
    slot->stamp = N64Eng_GetFrameCounter() + 10;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_frontendResourceState.tables.banks, Bank *)[group].loads += 1;
#else
#line 216
    g_frontendResourceState.tables.banks[group].loads += 1;
#endif
    slot->flags |= 1;
    return &slot->texture;
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_FRONTEND_NODE_NODE_GETBANKTILETEXTURE_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_FRONTEND_NODE_NODE_GETBANKTILETEXTURE_C.H"
#endif
#endif
/* end of guest layout checks */
