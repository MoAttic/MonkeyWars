#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OBJECTRECAT28_H
#define COMMON_OBJECTRECAT28_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"

struct StateFrontendInitModelPreviewTransform;
typedef struct StateFrontendInitModelPreviewTransform StateFrontendInitModelPreviewTransform;

struct Triple;

struct Triple;

struct Triple;

struct Pulse;
struct Pulse {
    union { void *light; void *widget; };
#line 32
    s32 phase;
};

struct MenuModelItem;
struct MenuModelItem {
    s32 unused;
    CVector3 scale;
    CVector3 position;
    CVector3 rotation;
    CVector3 speed;
    s32 model;
    char matrices[128];
    s32 flags;
};

struct StateFrontendInitModelPreviewTransform;
struct StateFrontendInitModelPreviewTransform {
    s32 unused;
    Triple first;
    Triple second;
    s32 rotationXBits;
    s32 rotationYBits;
    s32 rotationZBits;
    s32 rotationSpeedXBits;
    s32 rotationSpeedYBits;
    s32 rotationSpeedZBits;
    s32 modelId;
};

struct Pulse;
typedef struct Pulse Pulse;

struct MenuModelItem;
typedef struct MenuModelItem MenuModelItem;

struct Shared_Body;
typedef struct Shared_Body Shared_Body;

typedef s32 (*MenuEventHandler)(void *, s32, s32, s32, s32);
#if defined(__has_include)
#endif
#endif
