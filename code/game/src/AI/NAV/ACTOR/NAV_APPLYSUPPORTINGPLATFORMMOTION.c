#include "PORT/STORAGE_VIEW.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "AI/SOURCE.H"
#include "TYPES.H"
#include "GAME/BUILDDIRECTIONMATRIX.H"

typedef struct CollisionInfo CollisionInfo;

extern unsigned char g_supportingPlatformCollisionQuery[];
#define g_supportingPlatformCollisionQuery STORAGE_VIEW(g_supportingPlatformCollisionQuery, CollisionInfo)

extern u8 *InstHdr_GetEnabledItemValue(Source *item);
extern void InstHdr_GetActorTargetOffset(u8 *player, CVector3 *vector);
extern void Graphu64_AddVec3(CVector3 *result, CVector3 *left, CVector3 *right);
extern void Graphu64_SubtractVectors(CVector3 *result, CVector3 *left, CVector3 *right);
extern void Graphu64_TransformPoints(MatrixF *matrix, CVector3 *points, CVector3 *out, s32 count);
extern int Unicol_MoveActorWithCollision(Source *actor, CVector3 pos, CollisionInfo *motionSettings);
extern void Triggered_PathMotionNoOp(void);




void Actor_ApplySupportingPlatformMotion(Source *player, void *unused1) {
    CVector3 saved_velocity;
    CVector3 position;
    CVector3 transformed;
    MatrixF matrix;
    u8 *object;
    f32 amount;

    object = InstHdr_GetEnabledItemValue(player);
#if __SIZEOF_POINTER__ > 4
    if ((object != 0) && (GUEST_GET(((Source *)object)->definition, struct ActorDefinitionFlagsView *)->kind == 2)) {
#else
#line 31
    if ((object != 0) && (((Source *)object)->definition->kind == 2)) {
#endif
#line 32
        position = player->position;
        InstHdr_GetActorTargetOffset(object, &saved_velocity);
        if (!(player->flags38 & 0x1000) || (saved_velocity.y > 0.0f)) {
            Graphu64_AddVec3(&position, &position, &saved_velocity);
        }
        saved_velocity = player->velocity;
        player->velocity.x = 0.0f;
        player->velocity.y = 0.0f;
        player->velocity.z = 0.0f;
        Graphu64_SubtractVectors(&transformed, &position, &((Source *)object)->position);
        amount = InstHdr_GetActorTargetHeight(object);
        BuildYawMatrix(&matrix, amount);
        Graphu64_TransformPoints(&matrix, &transformed, &transformed, 1);
        Graphu64_AddVec3(&transformed, &transformed, &((Source *)object)->position);
        Graphu64_SubtractVectors(&transformed, &transformed, &position);
        player->height += amount;
        Graphu64_AddVec3(&position, &position, &transformed);
        Unicol_MoveActorWithCollision(player, position, &g_supportingPlatformCollisionQuery);
        player->velocity = saved_velocity;
#if __SIZEOF_POINTER__ > 4
        if ((object[0] == 1) && (GUEST_GET(((Source *)object)->definition, struct ActorDefinitionFlagsView *)->kind == 2)) {
#else
#line 51
        if ((object[0] == 1) && (((Source *)object)->definition->kind == 2)) {
#endif
#line 52
            Triggered_PathMotionNoOp();
        }
    }
}
