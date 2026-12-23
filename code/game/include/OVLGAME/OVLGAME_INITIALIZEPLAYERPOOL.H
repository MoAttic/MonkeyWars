#include "PORT/PTR_OPS.H"
#line 1
#ifndef OVLGAME_OVLGAME_INITIALIZEPLAYERPOOL_H
#define OVLGAME_OVLGAME_INITIALIZEPLAYERPOOL_H
#include "TYPES.H"
/* A 0x44-byte record: three leading words, two lists of 0x16DC/0x16E0-linked nodes, four trailing words. */
struct MenuPlayerPoolRecord {
    s32 m_pmePlayers;
    s32 m_Players;
    s32 word8;
    IntrusiveList m_FreeList;
    IntrusiveList m_ActiveList;
    s32 m_bEnteredAdonSaveLocation;
    s32 m_bAdonSaveLocationMenuEnabled;
    s32 m_TeamTriangleTimer;
    s32 m_TriangleSpin;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
