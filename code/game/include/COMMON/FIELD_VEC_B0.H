#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_FIELD_VEC_B0_H
#define COMMON_FIELD_VEC_B0_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"






struct s_CTargetInfo;
typedef struct s_CTargetInfo CTargetInfo;




extern float k_barrelPrimarySoundRandomMaximum;




struct s_CTargetInfo;
struct s_CTargetInfo {
    s32 kind;
    void *target;
#line 48
    f32 m_DeltaAngle;
    CVector3 m_vTargetPos;
    CVector3 m_vDeltaTargetPos;
    f32 m_DistFrom;
    CVector3 m_vXZTargetPos;
    CVector3 m_vXZDeltaTargetPos;
    f32 m_XZDistFrom;
};







struct CAIMovementInfo;
struct CAIMovementInfo {
    CVector3 first;
    CVector3 first_normalized;
    f32 first_length;
    CVector3 flat;
    CVector3 flat_normalized;
    f32 flat_length;
    f32 height;
};

struct BarrelWordPair;
typedef struct BarrelWordPair BarrelWordPair;



struct CTeamSelectTeam_t;
struct CTeamSelectTeam_t {
    s32 reservedWord0;
    s32 reservedWord4;
    f32 x;
    f32 y;
    f32 z;
};



extern float g_barrelClearAimClearance;




struct BarrelWordPair;
struct BarrelWordPair {
    int words[2];
};




struct Location;
struct Location {
    CVector3 pos;
    void *room;
    f32 heading; /* 0x10 */
    u16 flags; /* 0x14 */
};





extern void Barrel_IgnoreEffectCallback(void *unused0, void *unused1, BarrelWordPair unused2);


extern float g_barrelFlaggedAimProbeScale;



struct BarrelSequenceCursor;
typedef struct BarrelSequenceCursor BarrelSequenceCursor;

struct BarrelSequenceCursor;
struct BarrelSequenceCursor {
    void *base;
#line 164
    void *cur;
#line 165
};

extern s16 Barrel_ReadLoopingSequenceValue(BarrelSequenceCursor *cursor);



extern float k_barrelSecondarySoundRandomMaximum;

struct Location;
typedef struct Location Location;

struct LevelActor;




struct CTeamSelectTeam_t;
typedef struct CTeamSelectTeam_t CTeamSelectTeam;




struct CAIMovementInfo;
typedef struct CAIMovementInfo CAIMovementInfo;



#if defined(__has_include)
#endif
#endif
