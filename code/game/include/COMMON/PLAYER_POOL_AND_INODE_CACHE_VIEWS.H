#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_PLAYER_POOL_AND_INODE_CACHE_VIEWS_H
#define COMMON_PLAYER_POOL_AND_INODE_CACHE_VIEWS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"


typedef struct CPlayerPool_t CPlayerPool;
/* Player_ResetMenuPool_GameSession clears0x44 and initializes lists+C,+20. */
struct CPlayerPool_t {
    void *m_pmePlayers;
#line 19
    void *m_Players;
#line 20
    s32 count;
    IntrusiveList m_FreeList;
    IntrusiveList m_ActiveList;
    s32 m_bEnteredAdonSaveLocation, m_bAdonSaveLocationMenuEnabled, m_TeamTriangleTimer, m_TriangleSpin;
};


struct Body;
struct Character;
struct Model;
struct Profile;
struct Shared_Body;
struct Shared_Model;
struct StateInfo;
struct TeamInfo;

extern u16 Pfs_SumBytes(u8 *bytes, s32 count);

struct Body;
struct Character;
struct Model;
struct Profile;
struct Shared_Body;
struct Shared_Model;
struct StateInfo;
struct TeamInfo;



struct CPlayerPool_t;


struct IntPair;

struct PlayerSpawnActivationActor;




struct MenuPlayerPoolRecord;

extern short g_playerStateDialogGroups[];

s32 Control_IsSnapshotActive(void);

extern s32 Pfs_ComputeIdChecksums(u16 *ptr, u16 *csum, u16 *icsum);
#if defined(__has_include)
#endif
#endif
