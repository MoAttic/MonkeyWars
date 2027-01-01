#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_GAMEPLAY_MOVEMENT_H
#define COMMON_GAMEPLAY_MOVEMENT_H
#include <stddef.h>
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
/* Records shared by player body movement. */

typedef struct Shared_Model Shared_Model;
struct Shared_Model {
    u16 reservedWord; /* +0x0: src/Player_UpdateBodyMovementAndActions_GameplayMovement.c */
    u16 flags; /* +0x2: src/Player_UpdateBodyMovementAndActions_GameplayMovement.c */
};


#include "COMMON/LEVEL_PLACEMENT.H"


#include "COMMON/SHARED_SCRATCH.H"




typedef struct Shared_Surface Shared_Surface;
struct Shared_Surface {
    char pad0[0x20];
    f32 height; /* +0x20 */
    char pad24[4];
    f32 timer; /* +0x28: src/Player_UpdateBodyMovementAndActions_GameplayMovement.c */
    char pad2C[0x18];
    s32 flags; /* +0x44: src/Player_UpdateBodyMovementAndActions_GameplayMovement.c */
    char pad48[0x4];
    u16 item; /* +0x4C: src/Player_UpdateBodyMovementAndActions_GameplayMovement.c */
    u16 pad4E; /* +0x4E: src/Player_UpdateBodyMovementAndActions_GameplayMovement.c */
    u16 sound; /* +0x50: src/Player_UpdateBodyMovementAndActions_GameplayMovement.c */
    u16 flags52; /* 0x52 */
};
/* The floor surface record of the level pack (surface pack section): 84 bytes. */
_Static_assert(sizeof(struct Shared_Surface) == 84, "surface record");
_Static_assert(offsetof(struct Shared_Surface, height) == 0x20, "surface record");
_Static_assert(offsetof(struct Shared_Surface, timer) == 0x28, "surface record");
_Static_assert(offsetof(struct Shared_Surface, flags52) == 0x52, "surface record");


typedef struct Shared_PickupDef Shared_PickupDef;
struct Shared_PickupDef {
    s32 pad0; /* +0x0: src/Player_UpdateBodyMovementAndActions_GameplayMovement.c */
    s32 flags; /* +0x4: src/Player_UpdateBodyMovementAndActions_GameplayMovement.c */
    char pad8[0x10];
    f32 radius; /* +0x18: src/Player_UpdateBodyMovementAndActions_GameplayMovement.c */
    s32 pad1C; /* +0x1C: src/Player_UpdateBodyMovementAndActions_GameplayMovement.c */
    s32 item; /* +0x20: src/Player_UpdateBodyMovementAndActions_GameplayMovement.c */
};
/* The pickup definition of the level pack (pickup pack section): 36 bytes. */
_Static_assert(sizeof(struct Shared_PickupDef) == 36, "pickup definition record");




/* The per-character stride sound halfword has distinct auto symbols in each ROM. */
#if defined(VERSION_DE)
extern s16 g_strideSoundHalfwords_de[];
#elif defined(VERSION_EU)
extern s16 g_strideSoundHalfwords_eu[];
#elif defined(VERSION_EU_X)
extern s16 g_strideSoundHalfwords_eu_x[];
#elif defined(VERSION_US)
extern s16 g_strideSoundHalfwords_us[];
#else
extern s16 g_strideSoundHalfwords_us_rev1[];
#endif
/* An entry is a word of the cartridge whose low half is the sound, so the sounds are the even halfwords. The table has
 * an entry for each of the first fifteen characters. The cartridge reads unrelated data for a later one, which here has
 * no sound, the value the table itself holds for a silent entry. */
enum { STRIDE_SOUND_ENTRIES = 15, STRIDE_SOUND_NONE = -1 };
static inline s32 strideSound(s32 index) {
    if ((u32)index >= STRIDE_SOUND_ENTRIES) {
        return STRIDE_SOUND_NONE;
    }
#if defined(VERSION_DE)
    return g_strideSoundHalfwords_de[(size_t)index * 2];
#elif defined(VERSION_EU)
    return g_strideSoundHalfwords_eu[(size_t)index * 2];
#elif defined(VERSION_EU_X)
    return g_strideSoundHalfwords_eu_x[(size_t)index * 2];
#elif defined(VERSION_US)
    return g_strideSoundHalfwords_us[(size_t)index * 2];
#else
    return g_strideSoundHalfwords_us_rev1[(size_t)index * 2];
#endif
}

#include "COMMON/SCENE_FRAME_AND_EFFECT_UPDATES.H"
#if defined(__has_include)
#endif
#endif
