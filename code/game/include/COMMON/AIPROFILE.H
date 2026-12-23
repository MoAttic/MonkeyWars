#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_AIPROFILE_H
#define COMMON_AIPROFILE_H
#include "TYPES.H"
struct GameplayCamera;
#include "COMMON/MODEL_INSTANCE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
struct RangeNode;
typedef struct AiProfile {
    u8 pad0[0x79];
    u8 yawSensitivity; /* 0x79: Player_UpdateViewAngles */
    u8 sensitivity; /* 0x7A: ContPad_BuildControllerState */
    s8 controlMode; /* 0x7B */
    u8 remap; /* 0x7C */
    u8 pitchMode; /* 0x7D */
    u8 pad7E[2];
    s8 character; /* 0x80 */
    s8 variant; /* 0x81: Geometry_DrawCharacterEffectParts */
    u8 pad82[0xD];
    u8 bonus; /* 0x8F: Geometry_DrawCharacterEffectParts, Player_UpdateRunEndPlayer */
    s8 state90; /* 0x90 */
    u8 pad91[1];
    u8 team; /* 0x92: Target_UpdateTargetSelection (team play) */
    u8 difficulty; /* 0x93 */
    u8 enabled; /* 0x94: Geometry_DrawCharacterEffectParts */
} AiProfile;





struct ActionTargetPlayerView;
typedef struct ActionTargetPlayerView ActionTargetPlayerView;

struct MenuValueStepView;

struct ScreenMessageTextView;
struct ScreenMessageTextView {
    void *text;
#line 202
};




struct Course;
struct Course {
    char pad0[0x28];
    u8 laps;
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
struct Controller;
struct Controls;
struct Ctrl;
struct Mode;
struct Model;
struct Mount;
struct Profile;
struct Record;
struct Rider;
struct Settings;
struct Shared_Body;
struct Shared_Hud;
struct Shared_Model;
struct Shared_Profile;
struct Shared_StateInfo;
struct Shared_Voice;
struct StateInfo;
struct TeamInfo;

struct ActorDefinitionPointerView;
struct ActorDefinitionPointerView {
    char pad0[0x18];
    void *definition;
#line 280
};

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
    u8 pad40[4];
    s32 collisionFlags; /* 0x44: model collision eligibility */
    char pad48[4];
    u32 collisionOptions; /* 0x4C */
    char pad50[2];
    u16 materialFlags; /* 0x52 */
    char pad54[4];
    u8 byte58; /* model byte queried by Region_GetModelBlendByte58 */
    u8 byte59; /* model byte queried by Region_GetModelBlendByte59 */
    char pad5A[0x9A];
    f32 height;
};
_Static_assert(sizeof(struct ModelBlend) == 248, "pack record");

struct GamePlayerListView;
struct GamePlayerListView {
    char pad0[0x20];
    void *players;
#line 333
};






struct CCameraText_t;

struct ActorFlagsWordView;
struct ActorFlagsWordView {
    char pad0[0x38];
    s32 flags;
};

struct ActorFlagsWordView;
typedef struct ActorFlagsWordView ActorFlagsWordView;




struct ModelBlend;
typedef struct ModelBlend ModelBlend;

struct Course;
typedef struct Course Course;



struct ActorModelIndexView;
struct ActorModelIndexView {
    char pad0[0x28];
    s16 modelIndex;
};
_Static_assert(sizeof(struct ActorModelIndexView) == 42, "pack record");


struct ActionTargetPlayerView;
struct ActionTargetPlayerView {
    char pad0[0x1D8];
    void *player;
#line 380
};

struct ResourceKeyView;
struct ResourceKeyView {
    char pad0[0x4];
    s32 key;
};




struct WorldPlayerHeadView;
struct WorldPlayerHeadView {
    char pad0[0x20];
    void *players;
#line 395
};

struct GamePlayerListView;
typedef struct GamePlayerListView GamePlayerListView;



extern int g_characterModelIds[];

struct MenuValueStepView;
typedef struct MenuValueStepView MenuValueStepView;

struct PlayerProfileStatusView;
typedef struct PlayerProfileStatusView PlayerProfileStatusView;


struct ActorDefinitionPointerView;
typedef struct ActorDefinitionPointerView ActorDefinitionPointerView;

struct CollisionQuery;
struct CollisionQuery {
    s32 w[7];
};
/* inst_cart_layouts.c REC "4 4 4 4 4 4 4": seven 4 byte words = 28 bytes. */
_Static_assert(sizeof(struct CollisionQuery) == 28, "collision query record");


struct ResourceKeyView;
typedef struct ResourceKeyView ResourceKeyView;

struct WorldPlayerHeadView;
typedef struct WorldPlayerHeadView WorldPlayerHeadView;

#if defined(__has_include)
#endif
#endif
