#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "RENDER/PLAYER_CONTROLLER_RESET_VIEWS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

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
#include "renderer/r_lights.h"
#include "renderer/r_model.h"
#include "renderer/r_particle_lights.h"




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
        Player_DrawRedMarkerPrism(player);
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

    if (((u32)((SharedPlayer *)player)->selectedWeapon < (u32)WEAPON_COUNT) &&
        (((SharedPlayer *)player)->runType != 0)) {
        Geometry_InvalidateMaterialKeys();

        entry = g_weaponInfoByType[((SharedPlayer *)player)->selectedWeapon];
        x = camera->viewWidth;
        y = camera->viewHeight;
        left = entry->bounds.scopeBounds[0] * x + camera->viewLeft;
        right = entry->bounds.scopeBounds[2] * x + camera->viewLeft;
        top = entry->bounds.scopeBounds[1] * y + camera->viewTop;
        bottom = entry->bounds.scopeBounds[3] * y + camera->viewTop;
        ClearDepthRect(&g_gameSession, (s32)left, (s32)right, (s32)top,
                      (s32)bottom, camera->monochrome);

        R_ModelWeaponSet(true);
        Geometry_BeginModelBatch();
        Gobjinst_DrawVisibleCachedActor(&((SharedPlayer *)player)->weapon, camera);
        Geometry_FlushModelBatch();
        R_ModelWeaponSet(false);
        {
            /* The held weapon's light at the weapon's grip height. It lights the first person viewmodel alone
             * (R_LIGHT_VIEWMODEL), never the character holding it. */
            const SharedPlayer *av = (const SharedPlayer *)player;
            const R_HeldWeaponLight *held = R_HeldWeaponLightFor((int)av->selectedWeapon);
            const R_ParticleLight *wl = R_HeldWeaponLightProfile(held, (int)av->weapon.motionState);
            if (wl != 0) {
                const LevelActor *la = (const LevelActor *)player;
                R_LightsAddEx(la->position0.x, la->position0.y + la->eyeHeight * held->grip_eye_fraction,
                                   la->position0.z, wl->radius, wl->tint[0], wl->tint[1], wl->tint[2], wl->intensity,
                                   wl->falloff, wl->wrap, wl->spec_scale, wl->flags);
            }
        }
    }
}
