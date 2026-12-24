#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_GAMEPLAY_REACTIONS_H
#define COMMON_GAMEPLAY_REACTIONS_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"

/* Actor, interaction and score views used to select reactions and record statistics. */

typedef struct Shared_ReactionFlags Shared_ReactionFlags;
typedef struct Shared_ReactionInteraction Shared_ReactionInteraction;

typedef struct CDamageInfo_t {
    void *target;
#line 24
    s32 m_Hits;
    f32 m_Radius;
    s32 flags;
    void *m_pNode;
#line 28
} CDamageInfo;

struct Shared_ReactionFlags {
    char pad0[0x20];
    f32 height; /* 0x20 */
    char pad24[0x44 - 0x24];
    u32 flags; /* 0x44 */
    char pad48[0x52 - 0x48];
    u16 flags52;
    char pad54[2];
    u16 mask; /* 0x56: effect objects enabled for this record */
};
/* The surface record of the level pack with its reaction flags (surface pack section): 88 bytes. */
_Static_assert(sizeof(struct Shared_ReactionFlags) == 88, "reaction flags record");










extern f32 gReactionReserveMaximum;
struct SharedPlayer;
/* Fills a damage packet. The packet holds two pointers, so its storage is always a whole CDamageInfo. */
extern void Barrel_FillDamagePacket(CDamageInfo *packet, void *damageSource, s32 damage, f32 radius,
                                    s32 damageFlags, void *shield);
extern void Playerai_ApplyDamagePacket(struct LevelActor *levelActor,
                                       struct Dest *behavior,
                                       struct CDamageInfo_t *damageInfo);
extern void Player_PostKillMessages(struct SharedPlayer *, struct SharedPlayer *, Shared_ReactionInteraction *);
#if defined(__has_include)
#endif
#endif
