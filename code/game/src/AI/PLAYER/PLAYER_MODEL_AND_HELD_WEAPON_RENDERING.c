#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "RENDER/PLAYER_CONTROLLER_RESET_VIEWS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "gbi.h"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/WORLD.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "TYPES.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "ENGINE/SCENE_DRAWOPAQUEACTORS.H"
#if RAGE_NATIVE_SETTINGS
#include "gfx/n64c_lights.h"
#include "gfx/n64c_particle_lights.h"
#endif




extern f32 Gobjinst_GetActorHeight(void *actor);

extern void Scene_SampleWorldLighting(void *world, void *position, void *lighting);

extern void Gobjinst_DrawVisibleCachedActor(void *actor, void *view);

extern void Player_DrawRedMarkerPrism(void *player);


#include "COMMON/GAME_SESSION.H"

extern void SetN64_ClearDepthRect(void *unused, s32 left, s32 right, s32 top,
                          s32 bottom, s32 interlaced);

void Player_DrawPlayerModel(void *player, void *camera) {
    CVector3 pos;
    s32 value;
    Gfx *cmd;

    pos = ((LevelActor *)player)->position0;
    pos.y += ((LevelActor *)player)->eyeHeight;
    pos.y += Gobjinst_GetActorHeight(player) * g_playerHeightScalePair_us[1];
    Scene_SampleWorldLighting(&g_world, &pos,
                  &((LevelActor *)player)->lighting[g_lightingBufferIndex]);

    value = 102;
    if (g_gameSettings.local != 0) {
        if ((g_resultExitPending != 0) &&
#if __SIZEOF_POINTER__ > 4
            (GUEST_GET(((Shared_ActorView *)player)->controls, struct Shared_ControlView *)->transientFlag != 0)) {
#else
#line 51
            (((Shared_ActorView *)player)->controls->transientFlag != 0)) {
#endif
#line 52
            value = g_fragTagModelId;
        } else {
#if __SIZEOF_POINTER__ > 4
            value = g_characterModelIds[(GUEST_GET(((LevelActor *)player)->definition, MovementDescriptor *))->body.header.character];
#else
#line 54
            value = g_characterModelIds[((MovementDescriptor *)((LevelActor *)player)->definition)->body.header.character];
#endif
#line 55
            ((LevelActor *)player)->renderPass =
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(((Shared_ActorView *)player)->controls, struct Shared_ControlView *)->playerId;
#else
#line 56
                ((Shared_ActorView *)player)->controls->playerId;
#endif
#line 57
        }
    }
    ((void (*)(void *, void *, s32, s32))Scene_ChangeInstanceModel)(&g_world, player, value,
                  ((Shared_ActorView *)player)->effectId);

#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 62
    cmd = g_displayListCursor++;
#endif
    gDPPipeSync(cmd);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 64
    cmd = g_displayListCursor++;
#endif
    gDPSetCycleType(cmd, G_CYC_2CYCLE);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 66
    cmd = g_displayListCursor++;
#endif
    gSPGeometryMode(cmd, 0, G_FOG);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 68
    cmd = g_displayListCursor++;
#endif
    gSPMoveWord(cmd, G_MW_CLIP, 4, 2);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 70
    cmd = g_displayListCursor++;
#endif
    gSPMoveWord(cmd, G_MW_CLIP, 12, 2);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 72
    cmd = g_displayListCursor++;
#endif
    gSPMoveWord(cmd, G_MW_CLIP, 20, 0xFFFE);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 74
    cmd = g_displayListCursor++;
#endif
    gSPMoveWord(cmd, G_MW_CLIP, 28, 0xFFFE);

    Gobjinst_DrawVisibleCachedActor(player, camera);
    if (((Shared_ActorView *)player)->targeting != 0) {
        Player_DrawRedMarkerPrism(player);
    }
}

void Player_DrawHeldWeapon(void *player, WeaponMenuView *camera) {
    WeaponInfo *entry;
    f32 *rect;
    f32 x;
    f32 y;
    f32 left;
    f32 right;
    f32 top;
    f32 bottom;

    if ((((Shared_ActorView *)player)->selectedAction != -1) &&
        (((Shared_ActorView *)player)->lives != 0)) {
#if __SIZEOF_POINTER__ > 4
        gDPSetTextureFilter(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TF_BILERP);
#else
#line 95
        gDPSetTextureFilter(g_displayListCursor++, G_TF_BILERP);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetTexturePersp(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TP_PERSP);
#else
#line 96
        gDPSetTexturePersp(g_displayListCursor++, G_TP_PERSP);
#endif
        Geometry_InvalidateMaterialKeys();

#if __SIZEOF_POINTER__ > 4
        entry = GUEST_GET(g_weaponInfoByType[((Shared_ActorView *)player)->selectedAction], void *);
#else
#line 99
        entry = g_weaponInfoByType[((Shared_ActorView *)player)->selectedAction];
#endif
        rect = camera->viewport;
        x = rect[0];
        y = rect[1];
        left = entry->scopeBounds[0] * x + rect[2];
        right = entry->scopeBounds[2] * x + rect[2];
        top = entry->scopeBounds[1] * y + rect[3];
        bottom = entry->scopeBounds[3] * y + rect[3];
        SetN64_ClearDepthRect(&g_gameSession, (s32)left, (s32)right, (s32)top,
                      (s32)bottom, camera->clipMode);

#if __SIZEOF_POINTER__ > 4
        gSPGeometryMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, G_FOG);
#else
#line 110
        gSPGeometryMode(g_displayListCursor++, 0, G_FOG);
#endif
#if __SIZEOF_POINTER__ > 4
        gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, 4, 1);
#else
#line 111
        gSPMoveWord(g_displayListCursor++, G_MW_CLIP, 4, 1);
#endif
#if __SIZEOF_POINTER__ > 4
        gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, 12, 1);
#else
#line 112
        gSPMoveWord(g_displayListCursor++, G_MW_CLIP, 12, 1);
#endif
#if __SIZEOF_POINTER__ > 4
        gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, 20, 0xFFFF);
#else
#line 113
        gSPMoveWord(g_displayListCursor++, G_MW_CLIP, 20, 0xFFFF);
#endif
#if __SIZEOF_POINTER__ > 4
        gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, 28, 0xFFFF);
#else
#line 114
        gSPMoveWord(g_displayListCursor++, G_MW_CLIP, 28, 0xFFFF);
#endif
        Geometry_BeginModelBatch();
        Gobjinst_DrawVisibleCachedActor(&((Shared_ActorView *)player)->weapon, camera);
        Geometry_FlushModelBatch();
#if RAGE_NATIVE_SETTINGS
        {
            /* The held weapon's light at the weapon's grip height. It lights the first person viewmodel alone
             * (N64C_LIGHT_VIEWMODEL), never the character holding it. */
            const Shared_ActorView *av = (const Shared_ActorView *)player;
            const N64cHeldWeaponLight *held = n64c_held_weapon_light((int)av->selectedAction);
            const N64cParticleLight *wl = n64c_held_weapon_light_profile(held, (int)av->weapon.motionState);
            if (wl != 0) {
                const LevelActor *la = (const LevelActor *)player;
                n64c_lights_add_ex(la->position0.x, la->position0.y + la->eyeHeight * held->grip_eye_fraction,
                                   la->position0.z, wl->radius, wl->tint[0], wl->tint[1], wl->tint[2], wl->intensity,
                                   wl->falloff, wl->wrap, wl->spec_scale, wl->flags);
            }
        }
#endif
    }
}
