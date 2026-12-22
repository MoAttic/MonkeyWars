#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_PARTICLE_ATTACHMENT_AND_OWNER_VIEWS_H
#define COMMON_PARTICLE_ATTACHMENT_AND_OWNER_VIEWS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"





struct ParticleObjectLinkView;
struct ParticleObjectLinkView {
    s8 kind;
    unsigned char padding_1[23];
    void *actorDefinition;
#line 45
    unsigned char padding_1C[64];
    s32 flags;
    unsigned char padding_60[380];
    s32 reservedWord1DC;
    unsigned char padding_1E0[4];
    s32 reservedWord1E4;
};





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
    void *state;
#line 109
};
struct TrailNode;

extern float g_particleAveragePositionConstants[2];


struct ParticleResourceHandleEntry;
struct ParticleResourceHandleEntry {
    int state;
    void *handle;
#line 136
    char pad8[0xC];
};








struct ParticleResourceHandleEntry;
typedef struct ParticleResourceHandleEntry ParticleResourceHandleEntry;





struct ParticleKindFlagsView;
typedef struct ParticleKindFlagsView ParticleKindFlagsView;


#if defined(__has_include)
#endif
#endif
