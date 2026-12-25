#include "PORT/PTR_OPS.H"
#line 1
#ifndef RENDER_PLAYER_CONTROLLER_RESET_VIEWS_H
#define RENDER_PLAYER_CONTROLLER_RESET_VIEWS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/ITEMRECAT20V1.H"

extern float g_playerInitialAimScale;

struct RouteCursorState;
typedef struct RouteCursorState RouteCursorState;

extern float g_playerHeightScalePair_us[2];

extern float g_playerAnimatedSpriteScaleYZ;

struct Cursor;
struct Cursor {
    s8 state;
    u8 clip;
    s16 frame;
    s16 previous;
};

extern float g_playerInitialMotionScale;

struct Cursor;
typedef struct Cursor Cursor;

struct RouteCursorState;
#include "COMMON/ROUTE_CURSOR.H"

struct EffectSystem;
void Particle_RetireOwnedActors(struct EffectSystem *world, void *owner);
void Player_ApplyPlayerDamage(void *player, void *attacker, s32 amount, s32 damageFlags, s32 kind);

s32 Playerai_SelectCharacterSound(SharedPlayer *, s32);
void Playerai_ResetDamageTimers(void *);
extern struct LevelActor *g_fragTagObjectiveActor;

extern void Geometry_SetPrimitiveAlphaOverride(s32 enabled, s32 alpha);
extern void YawMatrix(void *matrix, f32 yawAngle);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
