#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_AIPROFILE_H
#define COMMON_AIPROFILE_H
#include "TYPES.H"
struct GameplayCamera;
#include "COMMON/MODEL_INSTANCE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"





struct ScreenMessageTextView;
struct ScreenMessageTextView {
    void *text;
#line 202
};




struct CollisionQuery;
typedef struct CollisionQuery CollisionQuery;


struct MenuActorInputView;
typedef struct MenuActorInputView MenuActorInputView;

struct MenuActorInputView;
struct MenuActorInputView {
    void *parent, *next, *child;
    s16 input;
};


struct CCameraText_t;
struct CCameraText_t {
    void *prev;
#line 232
    void *next;
#line 233
    f32 m_Time; /* 0x08 */
    f32 m_DisplayTime;
    f32 alpha;
    s32 kind;
    s32 m_nAlpha;
    intptr_t target;
    s32 pad20;
    void *text;
#line 241
    f32 m_ModeTime;
    s32 pad2C;
    f32 x;
    f32 y;
    f32 m_XScale;
    f32 m_YScale;
};

struct CCameraText_t;



struct Body;
struct Character;
struct Mode;
struct Model;
struct Profile;
struct Settings;
struct Shared_Body;
struct Shared_Model;
struct StateInfo;
struct TeamInfo;

extern int g_fragTagModelId;


struct CCameraText_t;
typedef struct CCameraText_t CCameraText;


struct CCameraText_t;







struct ScreenMessageTextView;
typedef struct ScreenMessageTextView ScreenMessageTextView;

struct ModelBlend;
struct ModelBlend {
    s32 kind; /* 0x00 */
    char pad4[0x28];
    f32 blend; /* 0x2C: model-specific player interpolation target */
    u8 pad30[4];
    CVector3 effectOffset; /* 0x34 */
    f32 travelArcHeight; /* 0x40 */
    s32 collisionFlags; /* 0x44: model collision eligibility */
    char pad48[4];
    u32 collisionOptions; /* 0x4C */
    char pad50[2];
    u16 materialFlags; /* 0x52 */
    char pad54[4];
    u8 byte58; /* model byte queried by Region_GetModelBlendByte58 */
    u8 byte59; /* model byte queried by Region_GetModelBlendByte59 */
    char pad5A[4];
    u8 travelDuration; /* 0x5E */
    char pad5F[0x95];
    f32 height;
};
_Static_assert(sizeof(struct ModelBlend) == 248, "pack record");

struct CCameraText_t;

struct ModelBlend;
typedef struct ModelBlend ModelBlend;

struct ActorModelIndexView;
struct ActorModelIndexView {
    char pad0[0x28];
    s16 modelIndex;
};
_Static_assert(sizeof(struct ActorModelIndexView) == 42, "pack record");


/* The definition of a Frag Tag monkey is a character of its own, the last one. */
enum { FRAG_TAG_CHARACTER = 19, CHARACTER_BODIES = FRAG_TAG_CHARACTER + 1 };

/* The model of each character, by the character index of its definition. */
extern int g_characterModelIds[CHARACTER_BODIES];

/**
 * Gives the model of a character. Every reader of a definition asks here, so no index of a pack leaves the table.
 * @param character The character index of a definition.
 * @return Its model, or the body the fighters share for an index that names no character.
 */
static inline s32 Character_ModelId(s32 character) {
    return g_characterModelIds[character >= 0 && character < CHARACTER_BODIES ? character : 0];
}

struct CollisionQuery;
struct CollisionQuery {
    s32 w[7];
};
/* inst_cart_layouts.c REC "4 4 4 4 4 4 4": seven 4 byte words = 28 bytes. */
_Static_assert(sizeof(struct CollisionQuery) == 28, "collision query record");


#if defined(__has_include)
#endif
#endif
