#include "FRONTEND/ARCHIVEDATA.H"
#include "PORT/STORAGE_VIEW.H"
#include "MENU/GFX/IMAGE.H"
#include "MATH/CORE_ENG.H"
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
            ((struct TimerFrontendUpdateImageReleaseTimers *)(g_frontendResourceTextureCount.timers))[i].delay = 0;
#line 28
            ((struct TimerFrontendUpdateImageReleaseTimers *)(g_frontendResourceTextureCount.timers))[i].owner = 0;
#line 29
        }
        if (((struct TimerFrontendUpdateImageReleaseTimers *)(g_frontendResourceTextureCount.timers))[i].owner != -1) {
#line 31
            if (((struct TimerFrontendUpdateImageReleaseTimers *)(g_frontendResourceTextureCount.timers))[i].delay > 0) {
#line 32
                ((struct TimerFrontendUpdateImageReleaseTimers *)(g_frontendResourceTextureCount.timers))[i].delay--;
#line 33
            } else {
                if (((struct ResourceFrontendUpdateImageReleaseTimers *)(g_frontendResourceTextureCount.resources))[i].flags & 1) {
#line 35
                    Image_ReleaseImage(((struct OwnedImage *)(((struct ResourceFrontendUpdateImageReleaseTimers *)(g_frontendResourceTextureCount.resources))[i].data)));
#line 36
                    ((struct ResourceFrontendUpdateImageReleaseTimers *)(g_frontendResourceTextureCount.resources))[i].flags &= ~1;
#line 37
                }
                ((struct TimerFrontendUpdateImageReleaseTimers *)(g_frontendResourceTextureCount.timers))[i].owner = 0;
#line 39
            }
        }
    }
}

typedef OwnedImage Texture;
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
typedef struct {
    s32 loaded;
    Tile tiles[96];
    void *offsets[96];
    void *slotsByPass;
    void *listsByPass;
    void *image;
    u8 loads;
    char pad491[3];
    s32 stamp;
    s16 held;
    char pad49A[2];
} Bank;
extern char s_frontendResourceOpenMode;
#define s_frontendResourceOpenMode STORAGE_VIEW(s_frontendResourceOpenMode, s32)
extern void *Cache_AllocateMemory(s32 size);
extern void XStdio_CloseStream(void);
extern void Frontend_ClearOwnedImage(void *value);
extern void Frontend_ReleaseOwnedImageBuffers(Texture *texture);
extern void Frontend_ConfigureOwnedImage(Texture *texture, unsigned char kind, short fmt, short siz, short wid, short siz2, s32 zero,
                          s32 bytes, void *offset, s32 zero2, s32 pitch, void *list, short depth);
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

    slots = ((TextureSlot *)(((void **)(((Bank *)(g_frontendResourceState.Font))[group].slotsByPass))[pass]));
    index = which;
    {
    if (slots[index].flags & 1) {
        Bank *cachedBank;
        stamp = ENG_GetFrameCounter() + 10;
        slots[index].stamp = stamp;
        cachedBank = &((Bank *)(g_frontendResourceState.Font))[group];
        if (cachedBank->held == 0 && cachedBank->stamp != -1) {
            cachedBank->stamp = stamp;
        }
        return &slots[which].texture;
    }
    }
    kind = 0;
    Frontend_GetTimeSeconds();
    image = ((Image *)(((Bank *)(g_frontendResourceState.Font))[group].image));
    tile = &((Bank *)(g_frontendResourceState.Font))[group].tiles[index];
    slot = &slots[index];
    code = 0;
    if (tile->fmt == 0 || tile->siz == 0) {
        return 0;
    }
    texture = &slot->texture;
    Frontend_ClearOwnedImage(texture);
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
    if (((Bank *)(g_frontendResourceState.Font))[group].loaded == 0) {


        bank = &((Bank *)(g_frontendResourceState.Font))[group];
        g_frontendResourceState.In = XStdio_OpenStream(g_frontendResourceState.Name, &s_frontendResourceOpenMode);
        size = ((Image *)(bank->image))->size;
        i = 0;
        ((bank->offsets[0]) = (Cache_AllocateMemory(size)));
        XStdio_SeekStream(g_frontendResourceState.In, g_frontendResourceState.Header.CharData + ((Image *)(bank->image))->base, 0);
        XStdio_ReadStream(((u8 *)(((Bank *)(g_frontendResourceState.Font))[group].offsets[0])), size, 1, g_frontendResourceState.In);
        do {
            sizes[i] = bank->tiles[i].wid * bank->tiles[i].siz;
            sizes[i] = sizes[i] * code / 8;
            ((bank->offsets[i]) = (((u8 *)(bank->offsets[0])) + (bank->tiles[i].offset - ((Image *)(bank->image))->base)));
            i += 1;
        } while (i < 96);
        threshold = 0x1000;
        if (image->depth > 0) {
            threshold = 0x800;
        }
        i = 0;
        do {
            if (threshold < sizes[i]) {
                Tile *big = &((Bank *)(g_frontendResourceState.Font))[group].tiles[i];

                Frontend_ClearOwnedImage(&scratch);
#line 195
                Frontend_ConfigureOwnedImage(&scratch, kind, big->fmt, big->siz, big->wid, big->siz, 0, sizes[i],
                              ((void *)(((u8 *)(((Bank *)(g_frontendResourceState.Font))[group].offsets[i])))), 0, image->depth * 2,
                              ((void *)(((s32 *)(((void **)(((Bank *)(g_frontendResourceState.Font))[group].listsByPass))[pass])))), image->depth);
                Image_SwizzleImage(&scratch);
                Frontend_ReleaseOwnedImageBuffers(&scratch);
            }
            i += 1;
        } while (i < 96);
        XStdio_CloseStream();
        g_frontendResourceState.In = 0;
        bank->loaded = 1;
    }
    bytes = tile->wid * tile->siz * code >> 3;
    Frontend_ConfigureOwnedImage(texture, kind, tile->fmt, tile->siz, tile->wid, tile->siz, 0,
                  bytes, ((void *)(((u8 *)(((Bank *)(g_frontendResourceState.Font))[group].offsets[which])))), 0,
                  image->depth * 2, ((void *)(((s32 *)(((void **)(((Bank *)(g_frontendResourceState.Font))[group].listsByPass))[pass])))), image->depth);
    Smp_SetImageStateWord(0);
    Smp_CopyAndSwizzleImage(into, texture);
    Smp_SetImageStateWord(1);
    Frontend_GetTimeSeconds();
    slot->stamp = ENG_GetFrameCounter() + 10;
    ((Bank *)(g_frontendResourceState.Font))[group].loads += 1;
    slot->flags |= 1;
    return &slot->texture;
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
