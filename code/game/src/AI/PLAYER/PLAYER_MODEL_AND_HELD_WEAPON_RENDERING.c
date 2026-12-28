#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "RENDER/PLAYER_CONTROLLER_RESET_VIEWS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "WEAPONS/WEAPON_RACK.H"

#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/WORLD.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "TYPES.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "PORT/QUICKMATCH.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "ENGINE/SCENE_DRAWOPAQUEACTORS.H"
#include "ENGINE/GRAPHU64_MATH.H"
#include "renderer/r_interp.h"
#include "renderer/r_model.h"




extern f32 Gobjinst_GetActorHeight(void *actor);

extern void Scene_SampleWorldLighting(void *world, void *position, void *lighting);

extern void Gobjinst_DrawVisibleCachedActor(void *actor, void *view);

extern void Player_DrawRedMarkerPrism(void *player);


#include "COMMON/GAME_SESSION.H"

extern void ClearDepthRect(void *unused, s32 left, s32 right, s32 top,
                          s32 bottom, s32 interlaced);

void Player_DrawPlayerModel(void *player, void *camera) {
    CVector3 pos;
    s32 value;

    pos = ((LevelActor *)player)->position0;
    pos.y += ((LevelActor *)player)->eyeHeight;
    pos.y += Gobjinst_GetActorHeight(player) * g_playerHeightScalePair_us[1];
    Scene_SampleWorldLighting(&g_world, &pos,
                  &((LevelActor *)player)->lighting[g_lightingBufferIndex]);

    value = 102;
    if (g_gameSettings.local != 0) {
        if ((g_gameSettings.counters.m_bFragTagOn != 0) &&
            (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->fragTagEnabled != 0)) {
#line 52
            value = g_fragTagModelId;
        } else {
            value = g_characterModelIds[(((MovementDescriptor *)(((LevelActor *)player)->definition)))->body.header.character];
#line 55
            ((LevelActor *)player)->renderPass =
                (s8)((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->variant;
#line 57
        }
    }
    Scene_ChangeInstanceModel(&g_world, player, value,
                  ((SharedPlayer *)player)->animationId);


    Gobjinst_DrawVisibleCachedActor(player, camera);
    if (((SharedPlayer *)player)->marker != 0) {
        Gobjinst_StepBegin((const LevelActor *)player);
        Player_DrawRedMarkerPrism(player);
        Geometry_StepSet(NULL);
    }
}

void Player_DrawHeldWeapon(void *player, GameplayCamera *camera) {
    WeaponRecord *entry;
    f32 x;
    f32 y;
    f32 left;
    f32 right;
    f32 top;
    f32 bottom;

    if ((Weapon_Info(player, ((SharedPlayer *)player)->selectedWeapon) != NULL) &&
        (((SharedPlayer *)player)->runType != 0)) {
        Geometry_InvalidateMaterialKeys();

        entry = Weapon_Info(((SharedPlayer *)player), ((SharedPlayer *)player)->selectedWeapon);
        x = camera->viewWidth;
        y = camera->viewHeight;
        left = entry->bounds.scopeBounds[0] * x + camera->viewLeft;
        right = entry->bounds.scopeBounds[2] * x + camera->viewLeft;
        top = entry->bounds.scopeBounds[1] * y + camera->viewTop;
        bottom = entry->bounds.scopeBounds[3] * y + camera->viewTop;
        ClearDepthRect(&g_gameSession, (s32)left, (s32)right, (s32)top,
                      (s32)bottom, camera->monochrome);

        /* The weapon glides as this eye sees it. A view that was cut or passed on starts its poses afresh. */
        R_InterpSample view;
        if (R_InterpGlobalLookupOwner((uint64_t)(uintptr_t)camera, R_INTERP_CAMERA_PROJ, 0, &view) && view.snapped)
            R_InterpGlobalCutOwner((uint64_t)(uintptr_t)&((SharedPlayer *)player)->weapon);
        f32 eye[16];
        Graphu64_InvertAffineMatrix(eye, camera->worldToView);
        Geometry_HeldEye(eye, ((uint64_t)(uintptr_t)camera << 8) ^ (uint32_t)((SharedPlayer *)player)->selectedWeapon);

        R_ModelWeaponSet(true);
        Geometry_BeginModelBatch();
        Gobjinst_DrawVisibleCachedActor(&((SharedPlayer *)player)->weapon, camera);
        Geometry_FlushModelBatch();
        R_ModelWeaponSet(false);
        Geometry_HeldEye(NULL, 0);
    }
}
