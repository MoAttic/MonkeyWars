#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_PROPGEOMETRY_H
#define COMMON_PROPGEOMETRY_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/MANAGER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PROBE.H"
struct StaticObject;





extern float g_simpleObjectScaleTransitionTiming[2];


extern float g_simpleObjectAlternateScaleTransitionTarget;





struct ActorSimpleInstanceSpawnModelEffect;
typedef struct ActorSimpleInstanceSpawnModelEffect ActorSimpleInstanceSpawnModelEffect;


struct PropGeometry;
typedef struct PropGeometry PropGeometry;



struct PackedPlacedPropDefinition;
struct PackedPlacedPropDefinition {
    s32 value;
    f32 scale;
    u16 id;
    u16 segment;
    u16 flags;
    u16 model;
    s16 height;
    s8 extents[6];
    u8 placement;
    u8 cellX;
    u8 cellZ;
};

struct ModelOwner;
typedef struct ModelOwner ModelOwner;


struct PlacedPropRecord;
struct PlacedPropRecord {
    s32 value;
    CVector3 position;
    CVector3 scale;
    u16 extents[6];
    u16 id;
    u16 segment;
    u16 model;
    u8 flags;
    s8 rotation[4];
};

struct PropGeometry;
struct PropGeometry {
    s32 kind;
    char pad4[4];
    f32 radius;
    char padC[2];
    s8 variant;
    char padF[3];
    u8 material;
    char pad13[0xD];
    f32 speed;
    u32 radiusSquared;
};
/* The geometry record of a placed prop (prop pack section): 40 bytes. */
_Static_assert(sizeof(struct PropGeometry) == 40, "prop geometry record");

struct PlacedProp;
struct PropGeometry;
struct PlacedProp {
    u8 state;
    s8 variant;
    char pad2[2];
    u16 id;
    char pad6[2];
    CVector3 position;
    void *segment;
#line 90
    void *model;
#line 91
    s32 owner;
    void *resource;
    char pad24[4];
    char transform[64];
    char matrix[64];
    s32 index, selected, size;
    void *loadedResource;
    CVector3 min;
    CVector3 max;
    s32 key;
    s32 surfaceType;
    u16 flags;
    u8 colorFrame;
    char padDB;
    s32 animationTimer;
    u8 fade;
    char padE1[0xE8 - 0xE1];
};

struct PlacedProp;
typedef struct PlacedProp PlacedProp;

struct StaticModelAnimationDescriptor;
typedef struct StaticModelAnimationDescriptor StaticModelAnimationDescriptor;


struct StaticModelAnimationDescriptor;
struct StaticModelAnimationDescriptor {
    char pad0[0xE];
    s8 key;
    s8 key2;
    char pad10[2];
    s8 argument;
    char pad13[0x24 - 0x13];
    s32 period;
};
/* The animation descriptor of a static model (prop pack section): 40 bytes. */
_Static_assert(sizeof(struct StaticModelAnimationDescriptor) == 40, "static model animation descriptor record");

struct StaticModelAnimationDescriptor;
struct OwnerStaticInstanceDrawDistanceFadedModel;




extern float g_simpleObjectViewEffectScale;







struct StaticObject;

struct ModelOwner;


struct StaticObject;
typedef struct StaticObject StaticObject;

extern f32 g_staticObjectSharedAngle;

struct ActorSimpleInstanceSpawnModelEffect;

struct PlacedPropRecord;
typedef struct PlacedPropRecord PlacedPropRecord;

extern float g_simpleObjectAlternateScaleTransitionFactor;




struct PackedPlacedPropDefinition;
typedef struct PackedPlacedPropDefinition PackedPlacedPropDefinition;

extern float g_simpleObjectAlternateScaleTransitionTiming[2];


struct OwnerStaticInstanceDrawDistanceFadedModel;
typedef struct OwnerStaticInstanceDrawDistanceFadedModel OwnerStaticInstanceDrawDistanceFadedModel;





extern void Simpinst_BuildLitGeometryResource(void *wanted, s32 **resourcePair);
extern char g_simpObjectIndexText[];
extern char s_litVerticesText;


#line 192
extern char s_statModelsIndexText[];
extern char s_statModelText[];
extern void Geometry_ExpandBasicModel(uintptr_t unused, void *modelResource);

extern char s_staticObjectResourceTag[];

extern s32 Geometry_GetViewEffect(void);
#if defined(__has_include)
#endif
#endif
