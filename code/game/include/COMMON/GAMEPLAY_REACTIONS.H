#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_GAMEPLAY_REACTIONS_H
#define COMMON_GAMEPLAY_REACTIONS_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"

/* Actor, interaction and score views used to select reactions and record statistics. */

typedef struct Shared_ReactionFlags Shared_ReactionFlags;
typedef struct Shared_ReactionInteraction Shared_ReactionInteraction;
typedef struct Shared_ReactionObjectKind Shared_ReactionObjectKind;
typedef struct Shared_ReactionSource Shared_ReactionSource;
typedef struct Shared_ReactionAttribution Shared_ReactionAttribution;
typedef struct Shared_ReactionMatchState Shared_ReactionMatchState;
typedef struct Shared_ReactionStatistics Shared_ReactionStatistics;
typedef struct Shared_ReactionObjectStatistics Shared_ReactionObjectStatistics;
typedef struct Shared_ReactionPlayerRecord Shared_ReactionPlayerRecord;


typedef struct CDamageInfo_t {
    void *target;
#line 24
    s32 m_Hits;
    f32 m_Radius;
    s32 flags;
    void *m_pNode;
#line 28
} CDamageInfo;

struct Shared_ReactionObjectKind {
    u8 category;
    char pad0[0x3];
    u16 type;
};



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









struct Shared_ReactionStatistics {
    u16 deaths_self;
    u16 deaths_other;
    u16 score;
    u16 special_kills;
    u16 pad8;
    u16 special_hits;
    u16 kills_special[8];
    u16 deaths_special[8];
    u16 kills_normal[8];
    u16 deaths_normal[8];
    char pad4C[0x38];
    char name[9]; /* 0x84: player name, terminated before counted */
    u8 counted;
    char pad8E[0x1];
    u8 isHuman;
    char pad90[0x2];
    u8 team;
};


struct Shared_ReactionPlayerRecord {
    char pad0[0x4];
    s32 searchNodeKey;
    char pad8[0x31C];
    s32 attackerMemoryTicks;
    void *lastAttacker;
#line 169
};
extern f32 gReactionReserveMaximum;
struct SharedPlayer;
extern void Playerai_ApplyDamagePacket(struct SharedPlayer *, void *, Shared_ReactionInteraction *);
extern void Player_PostKillMessages(struct SharedPlayer *, struct SharedPlayer *, Shared_ReactionInteraction *);
#if defined(__has_include)
#endif
#endif
