#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_PARTICLE_ATTACHMENT_AND_OWNER_VIEWS_H
#define COMMON_PARTICLE_ATTACHMENT_AND_OWNER_VIEWS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
struct ObjParticleInitializeAttachmentsAndSound;
struct ObjParticleInitializeAttachmentsAndSound {
    char pad0[4];
    u16 modelId;
    char pad6[2];
    s32 positionX;
    s32 positionY;
    s32 positionZ;
    char pad14[8];
    CVector3 rotation; /* 0x1C */
    char pad28[0x34];
    u32 flags;
    char pad60[0xB8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr effectFlags;
#else
#line 18
    s32 *effectFlags; /* 0x118 */
#endif
#line 19
    char pad11C[0x10];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr effectResource;
#else
#line 20
    void *effectResource; /* 0x12C */
#endif
#line 21
    s32 effectIndex; /* 0x130 */
    s32 effectCount; /* 0x134 */
    s32 soundHandle;
    char pad13C[0x1D9 - 0x13C];
    u8 active1D9;
};



struct ParticleContactStateLayout;
struct ParticleContactStateLayout {
    Triple first;
    char pad[0xD0 - 0xC];
    Triple second;
};

struct ParticleContactStateLayout;
typedef struct ParticleContactStateLayout ParticleContactStateLayout;

struct ParticleObjectLinkView;
struct ParticleObjectLinkView {
    s8 kind;
    unsigned char padding_1[23];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr actorDefinition;
#else
#line 44
    s32 *actorDefinition;
#endif
#line 45
    unsigned char padding_1C[64];
    s32 flags;
    unsigned char padding_60[380];
    s32 reservedWord1DC;
    unsigned char padding_1E0[4];
    s32 reservedWord1E4;
};

struct TrailActor;
typedef struct TrailActor TrailActor;




struct ParamsParticleInitializeAttachmentsAndSound;
struct ParamsParticleInitializeAttachmentsAndSound {
    char pad0[6];
    s8 resourceId;
    s8 attachmentIndex;
    char pad8[4];
    s16 soundId;
};



struct ParticleKindFlagsView;
struct ParticleKindFlagsView {
    unsigned char padding_0[4];
    u16 modelId;
    unsigned char padding_6[86];
    s32 flags;
};

struct ObjParticleInitializeAttachmentsAndSound;
typedef struct ObjParticleInitializeAttachmentsAndSound ObjParticleInitializeAttachmentsAndSound;









struct ParticleObjectLinkView;
typedef struct ParticleObjectLinkView ParticleObjectLinkView;





struct ParamsParticleInitializeAttachmentsAndSound;
typedef struct ParamsParticleInitializeAttachmentsAndSound ParamsParticleInitializeAttachmentsAndSound;

struct TrailState;
struct TrailState {
    char pad0[0xC];
    s8 count;
};
struct TrailNode;
struct TrailState;
struct TrailNode {
    char pad0[0x38];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr state;
#else
#line 108
    struct TrailState *state;
#endif
#line 109
};
struct TrailActor;
struct TrailNode;
struct TrailActor {
    char pad0[4];
    u16 model;
    char pad6[2];
    Triple origin;
    char pad14[8];
    Triple position;
    char pad28[0x118 - 0x28];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr node;
#else
#line 120
    struct TrailNode *node;
#endif
#line 121
    char pad11C[0x12C - 0x11C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr owner;
#else
#line 122
    void *owner;
#endif
#line 123
    s32 property;
    s32 type;
    char pad138[0x168 - 0x138];
    Triple end;
};

extern float g_particleAveragePositionConstants[2];


struct ParticleResourceHandleEntry;
struct ParticleResourceHandleEntry {
    int state;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr handle;
#else
#line 135
    void *handle;
#endif
#line 136
    char pad8[0xC];
};








struct ParticleResourceHandleEntry;
typedef struct ParticleResourceHandleEntry ParticleResourceHandleEntry;





struct ParticleKindFlagsView;
typedef struct ParticleKindFlagsView ParticleKindFlagsView;


/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_PARTICLE_ATTACHMENT_AND_OWNER_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_PARTICLE_ATTACHMENT_AND_OWNER_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
