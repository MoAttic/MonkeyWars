#include "COMMON/GAMEPLAY_CAMERA.H"
#include "ui/hud.h"
#include "PORT/STORAGE_VIEW.H"
#include "COMMON/SCENE_FRAME_AND_EFFECT_UPDATES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "TYPES.H"
#include "COMMON/KILL_LINE.H"
#include "PORT/SPLIT_TEXT_SCALE.H"
extern int UI_MenuSuppressTeamWheels(int clock_paused);
#include "COMMON/MATH_HELPERS.H"
#include "stddef.h"
#include "COMMON/HOST_LIBC.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "RENDER/PLAYER_SPAWN_PLACEMENT.H"
#include "GFX/TEXT/PLAYER_CAMERA_CALLBACK.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/PLAYER_ACTION_AND_POSE_VIEWS.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "ENGINE/SCENE_DRAWOPAQUEACTORS.H"
#include "AI/NAV/NAV_UPDATECOMPUTERPLAYERSTATUS.H"
#include "COMMON/LEVEL_TRACK.H"
#include "include_asm.h"
extern f32 g_playerGroundMovementSpeedLimits[];
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/LOADOUT.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/ENTRYRECATE.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "COMMON/PLAYERPROFILES.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "AI/PLAYER_DRAWTINTEDPLAYER.H"
#include "ENGINE/AUDIO/T2SOUNDELEMENT/SOUND_CONTEXT_CONTROL.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "PORT/HUD_ANCHOR.H"
#include "input/in_look.h"
#include "input/in_look_host.h"
#include "PORT/MOUSE_LOOK.H"

extern s32 Player_TryEnterHitReactionState(void *, void *);
extern s32 Player_TryThrowSelectedActor(void *, void *, s32 *);

extern void *g_weaponInfoByType[];

/* 8021CD70_7.CPP */
/* Draws a player's HUD for one frame unless the game state is 8 or 11: ticks the HUD animations,
   draws the health counter and its hurt flash (four corner sprites in an environment colour that
   fades with the flash), the lives or trial counter, the score counter with its animated icon and
   the ticker of fading player names, the second counter (count rule) or the squad score, the
   power-up icon and status sprite, the zoom gauge, the ammo pips for weapon 12, and finally the
   team and squad overlays. */

extern unsigned char g_actorParticleEffectSystem[];
#define g_actorParticleEffectSystem STORAGE_VIEW(g_actorParticleEffectSystem, char)
#undef g_playerWeaponClassMode
extern unsigned char g_playerWeaponClassMode[];
#define g_playerWeaponClassMode STORAGE_VIEW(g_playerWeaponClassMode, s32)
extern int use_hd_weapon_models(int player_weapon_class_mode);
extern int use_hd_actor_weapon_models(int computer, int player_weapon_class_mode);
void TeamSelect_DrawWeaponWheelSprites(void *, void *, void *);
void TeamSelect_DrawTeamWheelSprites(void *, void *, void *);
void Playerai_DrawAnimatedSprite(void *, Shared_HudView *);
void Playerai_DrawAimHud(Shared_HudPlayer *, Shared_HudView *);
void Playerai_DrawAmmoCounters(Shared_HudPlayer *, Shared_HudView *);
void Playerai_DrawHudSprite1FC(Shared_HudPlayer *, Shared_HudView *);
void Playerai_DrawHudSprite201(Shared_HudPlayer *, Shared_HudView *);
s32 Particle_CountOwnerListOneEffects(void *, Shared_HudPlayer *);
void *Scene_StartWorldEffect(void *, s32, s32, s32);
void ItemMenu_DrawEntries(void *, Shared_HudPlayer *);
void OnScreen_UpdateMoverScript(void *);
void Player_DrawFragTagAssignmentIcon(const void *);

f32 Menu_MeasureLine(char *, f32, f32);
static inline CGameStatus *hudRules(void) {
    return &g_gameSettings.counters;
}
static void draw_flash(Shared_HudView *view, u32 tint) {
    int k;
    for (k = 0; k < 4; ++k) {
        const float dx = g_hudSpriteVerticalOffsets[k + 4];
        const HudCorner corner = hud_flash_corner(((GameplayCamera *)view)->viewLeft, ((GameplayCamera *)view)->viewTop, ((GameplayCamera *)view)->viewWidth, ((GameplayCamera *)view)->viewHeight,
                                                  g_hudReferenceViewportWidth, g_hudReferenceViewportHeight,
                                                  dx, g_hudSpriteHorizontalOffsets[k + 4]);
        HUD_ANCHOR_BEGIN(HUD_ANCHOR_FLASH_FROM_CENTRE(dx));
        OnScreen_DrawFlashCorner(k, &corner, tint);
        HUD_ANCHOR_END();
    }
}

void Player_DrawHeadsUpDisplay(Shared_HudPlayer *player, Shared_HudView *view) {
    char text[16];
    f32 sx;
    f32 sy;
    f32 scaleX;
    f32 scaleY;
    f32 x;
    f32 y;
    f32 flashFade;
    f32 fade;
    f32 flashFade2;
    f32 fade2;
    f32 textScale;
    f32 nameZoom;
    f32 iconFade;
    f32 icon;
    f32 status;
    f32 zoom;
    f32 step;
    f32 stepOut;
    f32 limit;
    s32 n;
    s32 i;
    s32 ammo;
    s32 j;
    s32 score;
    s32 frames;
    s16 **res;
    s32 indent;
    f32 left;
    f32 top;
    f32 w;
    f32 width;
    s32 level;
    /* The monkey assignment icon the round update queued for this view (see PLAYER_UPDATEFRAGTAGSELECTION.c). */
    Player_DrawFragTagAssignmentIcon(view);
    if (g_gameSettings.state != 11 && g_gameSettings.state != 8) {
        OnScreen_UpdateMoverScript(&((Shared_ActorView *)player)->hudMovers[0]);
        OnScreen_UpdateMoverScript(&((Shared_ActorView *)player)->hudMovers[1]);
        OnScreen_UpdateMoverScript(&((Shared_ActorView *)player)->hudMovers[2]);
        OnScreen_UpdateMoverScript(&((Shared_ActorView *)player)->hudMovers[3]);
        OnScreen_UpdateMoverScript(&((Shared_ActorView *)player)->hudMovers[4].active);
        OnScreen_UpdateMoverScript(&((Shared_ActorView *)player)->hudMovers[5]);
        OnScreen_UpdateMoverScript(&((Shared_ActorView *)player)->hudMovers[9].active);
        OnScreen_UpdateMoverScript(&((Shared_ActorView *)player)->hudMovers[10].active);
        OnScreen_UpdateMoverScript(&((Shared_ActorView *)player)->hudMovers[11].active);
        Playerai_DrawAimHud(player, view);
        if (((GameplayCamera *)view)->bobSuppressed == 0) {
            Playerai_DrawAnimatedSprite(((Shared_ActorView *)player)->hudEffect, view);
        }
        if (!UI_MenuSuppressTeamWheels(g_gameSession.clockPaused)) {
        TeamSelect_DrawWeaponWheelSprites(((Shared_ActorView *)player)->strokes.records, view, player);
        TeamSelect_DrawTeamWheelSprites(((Shared_ActorView *)player)->strokes.records + 916, view, player);
        }
        ItemMenu_DrawEntries(&((Shared_ActorView *)player)->record, player);
        sx = ((GameplayCamera *)view)->viewWidth / (f32) g_hudReferenceViewportWidth;
        sy = ((GameplayCamera *)view)->viewHeight / (f32) g_hudReferenceViewportHeight;
        sx = sy = SplitText_Uniform(sx, sy);
        scaleX = scaleY = sy * (f32)g_hudReferenceViewportHeight / 240.0f;
        if (hudRules()->state == 0) {
            Playerai_DrawAmmoCounters(player, view);
        }
        n = (((Shared_ActorView *)player)->health + 0xFF) >> 8;
        x = ((Shared_ActorView *)player)->hudMovers[3].x * scaleX + ((GameplayCamera *)view)->viewLeft;
        y = ((Shared_ActorView *)player)->hudMovers[3].y * scaleY + ((GameplayCamera *)view)->viewTop + ((GameplayCamera *)view)->viewHeight;
        if (hudRules()->state == 0) { HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT);
            OnScreen_DrawSpriteNumber(n, x - scaleX * 3.0f, y - scaleY * 4.0f, scaleX, scaleY, 1, 0, 0, (0xffffff00u | (u8)(g_gameSettings.hudFade))); HUD_ANCHOR_END();
        }
        n = ((Shared_ActorView *)player)->health;
        if (n != ((Shared_ActorView *)player)->hudMovers[12].handle) {
            if (n < ((Shared_ActorView *)player)->hudMovers[12].handle) {
                (*(f32 *)((Shared_ActorView *)player)->hudMovers[12].pad34) += ((((Shared_ActorView *)player)->hudMovers[12].handle - n) >> 8) * 5;
                if (n == 0) {
                    (*(f32 *)((Shared_ActorView *)player)->hudMovers[12].pad34) = 255.0f;
                }
                if ((*(f32 *)((Shared_ActorView *)player)->hudMovers[12].pad34) < 50.0f) {
                    (*(f32 *)((Shared_ActorView *)player)->hudMovers[12].pad34) = 50.0f;
                }
                if ((*(f32 *)((Shared_ActorView *)player)->hudMovers[12].pad34) > 255.0f) {
                    (*(f32 *)((Shared_ActorView *)player)->hudMovers[12].pad34) = 255.0f;
                }
                ((Shared_ActorView *)player)->hudMovers[12].state = 2;
            }
            ((Shared_ActorView *)player)->hudMovers[12].handle = n;
        }
        if (((Shared_ActorView *)player)->stun > 0.0f) {
            flashFade = (*(f32 *)((Shared_ActorView *)player)->hudMovers[12].pad34) - 12.0f;
            fade = (flashFade < 0.0f) ? 0.0f : flashFade;
            (*(f32 *)((Shared_ActorView *)player)->hudMovers[12].pad34) = fade;
            draw_flash(view, hud_hurt_tint(((Shared_ActorView *)player)->impulseFlags & 0x4000, fade));
            ((Shared_ActorView *)player)->hudMovers[12].state = 0;
        }
        if (((Shared_ActorView *)player)->hudMovers[12].state == 2) {
            flashFade2 = (*(f32 *)((Shared_ActorView *)player)->hudMovers[12].pad34) - 12.0f;
            fade2 = (flashFade2 < 0.0f) ? 0.0f : flashFade2;
            (*(f32 *)((Shared_ActorView *)player)->hudMovers[12].pad34) = fade2;
            if (fade2 > 0.0f) {
                draw_flash(view, hud_damage_tint(fade2));
            } else {
                ((Shared_ActorView *)player)->hudMovers[12].state = 0;
            }
        }
        scaleX = scaleY = sy * (f32)g_hudReferenceViewportHeight / 360.0f;
        if (g_gameSettings.local == 0) {
            n = ((Shared_ActorView *)player)->lives;
            if (((Shared_ActorView *)player)->hudMovers[4].handle != n) {
                OnScreen_StartMoverScript(&((Shared_ActorView *)player)->hudMovers[4].active, &g_hudLivesMoverScript);
                ((Shared_ActorView *)player)->hudMovers[4].handle = n;
            }
            if (((Shared_ActorView *)player)->hudMovers[4].active != 0 && ((Shared_ActorView *)player)->hudMovers[4].state != 0) {
                x = ((Shared_ActorView *)player)->hudMovers[4].x * sx + ((GameplayCamera *)view)->viewLeft;
                y = ((Shared_ActorView *)player)->hudMovers[4].y * sy + ((GameplayCamera *)view)->viewTop; HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT);
                OnScreen_DrawSpriteResource(300, 0, x + sx * 18.0f, y + sy * 28.0f, sx, sy, 1, (0xffffff00u | (u8)(g_gameSettings.hudFade)));
                OnScreen_DrawSpriteResource(502, 0, x, y, sx, sy, 1, (0xffffff00u | (u8)(g_gameSettings.hudFade)));
                OnScreen_DrawSpriteNumber(((Shared_ActorView *)player)->lives, x + sx * 30.0f, y + sy * 24.0f, sx, sy, 1, 0, 0, (0xffffff00u | (u8)(g_gameSettings.hudFade))); HUD_ANCHOR_END();
            }
        } else if ((g_gameSettings.controllerMode == 1 || g_gameSettings.controllerMode == 4) && ((Shared_ActorView *)player)->remote == 0) {
            n = ((Shared_ActorView *)player)->reserved133C - 1;
            if (n < 0) {
                n = 0;
            }
            x = ((Shared_ActorView *)player)->hudMovers[4].x * scaleX + ((GameplayCamera *)view)->viewLeft;
            y = ((Shared_ActorView *)player)->hudMovers[4].y * scaleY + ((GameplayCamera *)view)->viewTop; HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT);
            OnScreen_DrawSpriteNumber(n, x, y + scaleY * 22.0f, scaleX, scaleY, 1, 0, 0, (0xffffff00u | (u8)((*(f32 *)((Shared_ActorView *)player)->hudMovers[9].pad34))));
            OnScreen_DrawSpriteResource(502, 0, x + scaleX * 20.0f, y + scaleY * 16.0f, scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)((*(f32 *)((Shared_ActorView *)player)->hudMovers[9].pad34))));
            if (g_gameSettings.counters.enabled != 0) {
                OnScreen_DrawSpriteResource(515, 0, x + scaleX * 40.0f, y + scaleY * 11.0f, scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)((*(f32 *)((Shared_ActorView *)player)->hudMovers[9].pad34))));
            } HUD_ANCHOR_END();
        }
        if (hudRules()->state == 0 && g_gameSettings.local != 0) {
            if (hudRules()->teams != 0) {
                if (((struct Shared_HudOwner *)(((Shared_ActorView *)player)->controls))->team != 0xFF) {
#line 261
                    score = hudRules()->scores[((struct Shared_HudOwner *)(((Shared_ActorView *)player)->controls))->team];
#line 262
                } else {
                    score = 0;
                }
            } else {
                score = ((struct Shared_HudOwner *)(((Shared_ActorView *)player)->controls))->score;
#line 267
            }
            if (score < -99) {
                score = -99;
            }
            if (((Shared_ActorView *)player)->hudMovers[9].handle != score) {
                OnScreen_StartMoverScript(&((Shared_ActorView *)player)->hudMovers[9].active, &g_hudScoreMoverScript);
                ((Shared_ActorView *)player)->hudMovers[9].handle = score;
                ((Shared_ActorView *)player)->reservedWord11CC = 0;
            }
            if (((Shared_ActorView *)player)->hudMovers[9].state == 0) {
                ((Shared_ActorView *)player)->hudMovers[9].state = 1;
            }
            ((Shared_ActorView *)player)->hudMovers[9].active = 1;
            (*(f32 *)((Shared_ActorView *)player)->hudMovers[9].pad34) = 255.0f;
            if (((Shared_ActorView *)player)->hudMovers[9].active != 0 && ((Shared_ActorView *)player)->hudMovers[9].state != 0) {
                frames = 1;
                if (g_gameSettings.counters.teams != 0) {
                    res = ((void *)(Scene_StartWorldEffect(&g_world, 516, 0, 1)));
                } else {
                    res = ((void *)(Scene_StartWorldEffect(&g_world, 506, 0, 1)));
                }
                if (res != NULL) {
                    s16 *resData = ((s16 *)(*(void **)res));
                    frames = (resData != NULL) ? *resData : 1;
                    Cache_UnlockResource(0, res);
                }
                x = ((Shared_ActorView *)player)->hudMovers[9].x * scaleX + ((GameplayCamera *)view)->viewLeft + ((GameplayCamera *)view)->viewWidth;
                y = ((Shared_ActorView *)player)->hudMovers[9].y * scaleY + ((GameplayCamera *)view)->viewTop; HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT);
                if (x > 200.0f) {
                    x -= 12.0f;
                }
                OnScreen_DrawSpriteNumber(((Shared_ActorView *)player)->hudMovers[9].handle, x + scaleX * 48.0f, y + scaleY * 22.0f, scaleX, scaleY, 1, 0, 0, (0xffffff00u | (u8)((*(f32 *)((Shared_ActorView *)player)->hudMovers[9].pad34))));
                if (((Shared_ActorView *)player)->hudMovers[9].state < 2) {
                    if (hudRules()->enabled != 0) {
                        OnScreen_DrawSpriteResource(514, 0, x, y + scaleY * 11.0f, scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)((*(f32 *)((Shared_ActorView *)player)->hudMovers[9].pad34))));
                    }
                    if (hudRules()->teams != 0) {
                        OnScreen_DrawSpriteResource(516, 0, x + scaleX * 8.0f, y + scaleY * 16.0f, scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)((*(f32 *)((Shared_ActorView *)player)->hudMovers[9].pad34))));
                    } else {
                        OnScreen_DrawSpriteResource(506, 0, x + scaleX * 8.0f, y + scaleY * 16.0f, scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)((*(f32 *)((Shared_ActorView *)player)->hudMovers[9].pad34))));
                    }
                    ((Shared_ActorView *)player)->reservedWord1338 = 0;
                    ((Shared_ActorView *)player)->reservedWord1334 = 0;
                    for (i = 0; i < 8; i++) {
                        ((((Shared_ActorView *)player)->reset12CC[i]) = (void *)(0));
#line 312
                        ((Shared_ActorView *)player)->reset12F4[i] = 0xFF;
                    }
                } else {
                    if (++((Shared_ActorView *)player)->reservedWord11CC >= frames * 4) {
                        ((Shared_ActorView *)player)->reservedWord11CC = 0;
                        ((Shared_ActorView *)player)->hudMovers[9].state = 1;
                        ((Shared_ActorView *)player)->reservedWord1338 = 0;
                        ((Shared_ActorView *)player)->reservedWord1334 = 0;
                        for (i = 0; i < 8; i++) {
                            ((((Shared_ActorView *)player)->reset12CC[i]) = (void *)(0));
#line 322
                            ((Shared_ActorView *)player)->reset12F4[i] = 0xFF;
                        }
                    }
                    if (hudRules()->enabled != 0) {
                        OnScreen_DrawSpriteResource(514, 0, x, y + scaleY * 11.0f, scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)((*(f32 *)((Shared_ActorView *)player)->hudMovers[9].pad34))));
                    }
                    if (hudRules()->teams != 0) {
                        OnScreen_DrawSpriteResource(516, ((Shared_ActorView *)player)->reservedWord11CC % frames, x + scaleX * 8.0f, y + scaleY * 16.0f,
                                      scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)((*(f32 *)((Shared_ActorView *)player)->hudMovers[9].pad34))));
                    } else {
                        OnScreen_DrawSpriteResource(506, ((Shared_ActorView *)player)->reservedWord11CC % frames, x + scaleX * 8.0f, y + scaleY * 16.0f,
                                      scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)((*(f32 *)((Shared_ActorView *)player)->hudMovers[9].pad34))));
                    }
                    OnScreen_SetupTextRendering();
                    OnScreen_SetTextScale(1.0f, 1.0f);
                    if (g_gameSettings.counters.enabled == 0) {
                        /* Names scroll right to left, each fading out from 0xFF in steps of 6. */
                        for (i = ((Shared_ActorView *)player)->reservedWord1338; i >= ((Shared_ActorView *)player)->reservedWord1334; i--) {
                            if (((void *)(((Shared_ActorView *)player)->reset12CC[i]))!= NULL) {
#line 341
                                if (g_frontendCurrentVideoModeIndex == 0 && g_playerWeaponClassMode == 1) {
                                    nameZoom = 0.75f;
                                    indent = 15;
                                } else {
                                    nameZoom = 1.0f;
                                    indent = 0;
                                }
                                scaleX *= nameZoom;
                                native_sprintf(text, s_hudPlayerNameFormat, ((struct Shared_HudOwner *)(((Shared_ActorView *)(((Shared_ActorView *)player)->reset12CC[i]))->controls))->name);
                                Player_CollapseKillSpaces(text);
#line 350
                                OnScreen_SetTextColors(0, 0, 0, 1, 1, 1);
                                textScale = g_tutorialStatusBars.width * 0.5f * scaleX * OnScreen_GetGlyphWidth();
                                scaleY *= nameZoom;
                                w = Menu_MeasureLine(text, textScale, textScale);
                                ((Shared_ActorView *)player)->nameWidths[i] = w;
                                width = w;
                                for (j = ((Shared_ActorView *)player)->reservedWord1338; i < j; j--) {
                                    width += ((Shared_ActorView *)player)->nameWidths[j] + 8;
                                }
                                left = (x - 12.0f) + indent;
                                top = y + 4.0f;
                                Onscrn_DrawTextF(text, left - width + 2, (top + 2) + scaleY * 16.0f,
                                              ((Shared_ActorView *)player)->reset12F4[i], 0, 0, scaleX * 0.5f, scaleY);
                                if (((Shared_HudPlayer *)(((Shared_ActorView *)player)->reset12CC[i]))== player) {
#line 364
                                    OnScreen_SetTextColors(0xFF, 0, 0, 1, 1, 1);
                                } else {
                                    OnScreen_SetTextColors(0xFF, 0xFF, 0xFF, 1, 1, 1);
                                }
                                Onscrn_DrawTextF(text, left - width, top + scaleY * 16.0f, ((Shared_ActorView *)player)->reset12F4[i], 0, 0,
                                              scaleX * 0.5f, scaleY);
                                ((Shared_ActorView *)player)->reset12F4[i] -= 6;
                                if (((Shared_ActorView *)player)->reset12F4[i] < 0) {
                                    ((Shared_ActorView *)player)->reset12F4[i] = 0;
                                    ((Shared_ActorView *)player)->reservedWord1334 = (((Shared_ActorView *)player)->reservedWord1334 + 1) % 8;
                                }
                                scaleX /= nameZoom;
                                scaleY /= nameZoom;
                            }
                        }
                    }
                } HUD_ANCHOR_END();
            }
            if (hudRules()->m_bFragTagOn != 0) {
                n = ((struct Shared_HudOwner *)(((Shared_ActorView *)player)->controls))->count;
#line 384
                if (((Shared_ActorView *)player)->hudMovers[10].handle != n) {
                    OnScreen_StartMoverScript(&((Shared_ActorView *)player)->hudMovers[10].active, &g_hudCountMoverScript);
                    if (((Shared_ActorView *)player)->hudMovers[10].handle == -1) {
                        ((Shared_ActorView *)player)->hudMovers[10].state = 1;
                    }
                    ((Shared_ActorView *)player)->hudMovers[10].handle = n;
                }
                if (((Shared_ActorView *)player)->hudMovers[10].state == 0) {
                    ((Shared_ActorView *)player)->hudMovers[10].state = 1;
                }
                ((Shared_ActorView *)player)->hudMovers[10].active = 1;
                if (((Shared_ActorView *)player)->hudMovers[10].state != 0) {
                    n = 1;
                    res = ((void *)(Scene_StartWorldEffect(&g_world, 509, 0, 1)));
                    if (res != NULL) {
                        s16 *resData = ((s16 *)(*(void **)res));
                        if (resData != NULL) {
                            n = *resData;
                        }
                        Cache_UnlockResource(0, res);
                    }
                    x = ((Shared_ActorView *)player)->hudMovers[10].x * scaleX + ((GameplayCamera *)view)->viewLeft + ((GameplayCamera *)view)->viewWidth;
                    y = ((Shared_ActorView *)player)->hudMovers[10].y * scaleY + ((GameplayCamera *)view)->viewTop; HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT);
                    if (x > 200.0f) {
                        x -= 12.0f;
                    }
                    OnScreen_DrawSpriteNumber(((struct Shared_HudOwner *)(((Shared_ActorView *)player)->controls))->count, x + scaleX * 48.0f, y + scaleY * 20.0f, scaleX, scaleY, 1,
#line 411
                                  0, 0, (0xffffff00u | (u8)((*(f32 *)((Shared_ActorView *)player)->hudMovers[9].pad34))));
                    if (((Shared_ActorView *)player)->hudMovers[10].state < 2) {
                        OnScreen_DrawSpriteResource(509, 0, x + scaleX * 8.0f, y + scaleY * 16.0f, scaleX, scaleY, 1, (0xffffff00u | (u8)((*(f32 *)((Shared_ActorView *)player)->hudMovers[9].pad34))));
                    } else {
                        if (++((Shared_ActorView *)player)->countFrame >= n * 4) {
                            ((Shared_ActorView *)player)->countFrame = 0;
                            ((Shared_ActorView *)player)->hudMovers[10].state = 1;
                        }
                        OnScreen_DrawSpriteResource(509, ((Shared_ActorView *)player)->countFrame % n, x + scaleX * 8.0f, y + scaleY * 16.0f, scaleX,
                                      scaleY, 1, (0xffffff00u | (u8)((*(f32 *)((Shared_ActorView *)player)->hudMovers[9].pad34))));
                    } HUD_ANCHOR_END();
                }
            } else if (hudRules()->m_bCTFOn != 0) {
                if (((struct Shared_HudOwner *)(((Shared_ActorView *)player)->controls))->team != 0xFF) {
#line 425
                    score = hudRules()->counts[((struct Shared_HudOwner *)(((Shared_ActorView *)player)->controls))->team];
#line 426
                } else {
                    score = 0;
                }
                if (((Shared_ActorView *)player)->hudMovers[11].handle != score) {
                    OnScreen_StartMoverScript(&((Shared_ActorView *)player)->hudMovers[11].active, &g_hudSquadMoverScript);
                    if (((Shared_ActorView *)player)->hudMovers[11].handle == -1) {
                        ((Shared_ActorView *)player)->hudMovers[11].state = 1;
                    }
                    ((Shared_ActorView *)player)->hudMovers[11].handle = score;
                }
                if (((Shared_ActorView *)player)->hudMovers[11].state == 0) {
                    ((Shared_ActorView *)player)->hudMovers[11].state = 1;
                }
                ((Shared_ActorView *)player)->hudMovers[11].active = 1;
                if (((Shared_ActorView *)player)->hudMovers[11].state != 0) {
                    frames = 1;
                    res = ((void *)(Scene_StartWorldEffect(&g_world, 513, 0, 1)));
                    if (res != NULL) {
                        s16 *resData = ((s16 *)(*(void **)res));
                        if (resData != NULL) {
                            frames = *resData;
                        }
                        Cache_UnlockResource(0, res);
                    }
                    x = ((Shared_ActorView *)player)->hudMovers[11].x * scaleX + ((GameplayCamera *)view)->viewLeft + ((GameplayCamera *)view)->viewWidth;
                    y = ((Shared_ActorView *)player)->hudMovers[11].y * scaleY + ((GameplayCamera *)view)->viewTop; HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT);
                    if (x > 200.0f) {
                        x -= 12.0f;
                    }
                    OnScreen_DrawSpriteNumber(score, x + scaleX * 48.0f, y + scaleY * 20.0f, scaleX, scaleY, 1, 0, 0, (0xffffff00u | (u8)((*(f32 *)((Shared_ActorView *)player)->hudMovers[9].pad34))));
                    if (((Shared_ActorView *)player)->hudMovers[11].state < 2) {
                        OnScreen_DrawSpriteResource(513, 0, x + scaleX * 8.0f, y + scaleY * 16.0f, scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)((*(f32 *)((Shared_ActorView *)player)->hudMovers[9].pad34))));
                    } else {
                        if (++((Shared_ActorView *)player)->squadFrame >= frames * 4) {
                            ((Shared_ActorView *)player)->squadFrame = 0;
                            ((Shared_ActorView *)player)->hudMovers[11].state = 1;
                        }
                        OnScreen_DrawSpriteResource(513, ((Shared_ActorView *)player)->squadFrame % frames, x + scaleX * 8.0f, y + scaleY * 16.0f,
                                      scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)((*(f32 *)((Shared_ActorView *)player)->hudMovers[9].pad34))));
                    } HUD_ANCHOR_END();
                }
            }
        }
        if (((Shared_ActorView *)player)->impulseFlags & 0x10000) {
            level = ((Shared_ActorView *)player)->reservedWord1230;
            if (level != ((Shared_ActorView *)player)->hudMovers[13].handle) {
                ((Shared_ActorView *)player)->hudMovers[13].state = 2;
                ((Shared_ActorView *)player)->hudMovers[13].handle = level;
            }
            if (((Shared_ActorView *)player)->hudMovers[13].state == 2) {
                iconFade = ((Shared_ActorView *)player)->reservedWord1230 * 5.0f;
                icon = (iconFade > 255.0f) ? 255.0f : iconFade;
                (*(f32 *)((Shared_ActorView *)player)->hudMovers[13].pad34) = icon;
                if (icon > 0.0f) {
                    x = ((GameplayCamera *)view)->viewLeft + ((GameplayCamera *)view)->viewWidth * 0.5f;
                    y = ((GameplayCamera *)view)->viewTop + ((GameplayCamera *)view)->viewHeight * 0.5f;
                    OnScreen_DrawSpriteResource(521, 0, x - scaleX * 31.0f, y - scaleY * 32.0f, scaleX, scaleY, 1, (0xffffff00u | (u8)(icon)));
                } else {
                    ((Shared_ActorView *)player)->hudMovers[13].state = 0;
                }
            }
        }
        if ((((Shared_ActorView *)player)->impulseFlags != 0 && ((Shared_ActorView *)player)->impulseFlags < 0x2000) || ((Shared_ActorView *)player)->pending > 0.0f) {
            level = ((Shared_ActorView *)player)->reservedWord1230;
            if (level != ((Shared_ActorView *)player)->hudMovers[14].handle || ((Shared_ActorView *)player)->pending > 0.0f) {
                ((Shared_ActorView *)player)->hudMovers[14].state = 2;
                ((Shared_ActorView *)player)->hudMovers[14].handle = level;
            }
            if (((Shared_ActorView *)player)->hudMovers[14].state == 2) {
                if (((Shared_ActorView *)player)->impulseFlags & 0x20) {
                    if (((Shared_ActorView *)player)->reservedWord1238 == 2) {
                        status = 255.0f - ((Shared_ActorView *)player)->reservedWord1230 * 1.7f;
                        if (status < 0.0f) {
                            status = 0.0f;
                        }
                        (*(f32 *)((Shared_ActorView *)player)->hudMovers[14].pad34) = status;
                    } else if (((Shared_ActorView *)player)->reservedWord1238 == 3) {
                        (*(f32 *)((Shared_ActorView *)player)->hudMovers[14].pad34) = 0.0f;
                    } else {
                        (*(f32 *)((Shared_ActorView *)player)->hudMovers[14].pad34) = 255.0f;
                    }
                } else if (((Shared_ActorView *)player)->reservedWord1230 > 0.0f) {
                    (*(f32 *)((Shared_ActorView *)player)->hudMovers[14].pad34) = (((Shared_ActorView *)player)->reservedWord1230 * 5.0f > 255.0f) ? 255.0f : ((Shared_ActorView *)player)->reservedWord1230 * 5.0f;
                } else if (((Shared_ActorView *)player)->pending > 0.0f) {
                    (*(f32 *)((Shared_ActorView *)player)->hudMovers[14].pad34) = 255.0f;
                }
                if ((*(f32 *)((Shared_ActorView *)player)->hudMovers[14].pad34) > 0.0f) {
                    x = ((GameplayCamera *)view)->viewLeft + ((GameplayCamera *)view)->viewWidth;
                    y = ((GameplayCamera *)view)->viewTop + ((GameplayCamera *)view)->viewHeight; HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT);
                    level = 0;
                    if (((Shared_ActorView *)player)->pending > 0.0f) {
                        level = 1;
                    }
                    OnScreen_DrawSpriteResource(524, level, x - scaleX * 70.0f, y - scaleY * 140.0f, scaleX, scaleY, 1, (0xffffff00u | (u8)((*(f32 *)((Shared_ActorView *)player)->hudMovers[14].pad34)))); HUD_ANCHOR_END();
                } else {
                    /* Clears the icon state, not the status state. */
                    ((Shared_ActorView *)player)->hudMovers[13].state = 0;
                }
            }
        }
        zoom = ((Shared_ActorView *)player)->reserve;
        if (zoom < 1.0f) {
            step = (1.0f - g_playerReserveBounds_de[1]) * 0.25f;
            y = ((GameplayCamera *)view)->viewTop + ((GameplayCamera *)view)->viewHeight;
            x = ((GameplayCamera *)view)->viewLeft; HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT);
            limit = g_playerReserveBounds_de[1] + step;
            if (zoom < limit) {
                level = 3;
            } else if (zoom < (limit += step)) {
                level = 2;
            } else if (zoom < limit + step) {
                level = 1;
            } else {
                level = 0;
            }
            OnScreen_DrawSpriteResource(523, level, x + scaleX * 10.0f, y - scaleY * 140.0f, scaleX, scaleY, 1, 0xffffffffu); HUD_ANCHOR_END();
        } else if (zoom > 1.0f) {
            stepOut = (g_playerReserveBounds_de[0] - 1.0f) * 0.25f;
            y = ((GameplayCamera *)view)->viewTop + ((GameplayCamera *)view)->viewHeight;
            x = ((GameplayCamera *)view)->viewLeft; HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT);
            if (g_playerReserveBounds_de[0] - stepOut < zoom) {
                level = 3;
            } else if (g_playerReserveBounds_de[0] - (stepOut + stepOut) < zoom) {
                level = 2;
            } else if (g_playerReserveBounds_de[0] - (stepOut + stepOut + stepOut) < zoom) {
                level = 1;
            } else {
                level = 0;
            }
            OnScreen_DrawSpriteResource(522, level, x + scaleX * 10.0f, y - scaleY * 140.0f, scaleX, scaleY, 1, 0xffffffffu); HUD_ANCHOR_END();
        }
        if (((Shared_ActorView *)player)->selectedAction == 12 && ((LevelActor *)player)->type != g_fragTagModelId) {
            ammo = 3 - Particle_CountOwnerListOneEffects(&g_actorParticleEffectSystem, player);
            if (((Shared_ActorView *)player)->ammo[2] < ammo) {
                ammo = ((Shared_ActorView *)player)->ammo[2];
            }
            x = ((GameplayCamera *)view)->viewLeft + ((GameplayCamera *)view)->viewWidth * 0.5f;
            y = ((GameplayCamera *)view)->viewTop + ((GameplayCamera *)view)->viewHeight * 0.5f;
            for (i = 0; i < 3; i++, ammo--) {
                OnScreen_DrawSpriteResource(756, 0, x + g_hudPlayerMarkerHorizontalOffsets[i] * scaleX, y + scaleY * 64.0f, scaleX, scaleY, 1, (0xffffff00u | (u8)(ammo > 0 ? 0xFF : 64)));
            }
        }
        if (hudRules()->state == 0) {
            if (((struct Shared_HudOwner *)(((Shared_ActorView *)player)->controls))->active == 1 && hudRules()->m_bFragTagOn != 0) {
#line 575
                HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT); Playerai_DrawHudSprite1FC(player, view); HUD_ANCHOR_END();
            }
            if (hudRules()->state == 0 && hudRules()->m_bCTFOn != 0 && ((struct Shared_HudOwner *)(((Shared_ActorView *)player)->controls))->active != 0) {
#line 578
                HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT); Playerai_DrawHudSprite201(player, view); HUD_ANCHOR_END();
            }
        }
#line 581
    }
}
/* Aims a player's view camera and updates the player: with a view at 0x5DC, camera mode 1 at 0x5D0
   looks from the player's eye (the body position plus the eye offset at 0x73C, raised at least 40.96)
   along the body heading with the player's angles and sway and the aim zoom at 0x7EC, and mode 2 orbits the player at the angle
   g_playerDebugThrowHeadingOffset and distance g_playerDebugThrowDistance, which input bits 0x200 and 0x100 turn and 0x800 and 0x400 pull
   in and push out; the camera is set through Gsky_SetPlayerViewInputs and the view refreshed through
   Camera_UpdateViewProjectionAndEffects before the player is updated through Playerai_UpdateAimAndLockMarker. */
extern void Gsky_SetPlayerViewInputs(void *, s32, f32, f32, f32, f32, f32, f32, f32, f32, Shared_Quad, void *, f32, f32);
extern void Camera_UpdateViewProjectionAndEffects(void *);
extern void Playerai_UpdateAimAndLockMarker(PlayerWeaponsUpdatePlayerCamera *);

void Player_UpdatePlayerCamera(PlayerWeaponsUpdatePlayerCamera *player, BodyWeaponsUpdatePlayerCamera *body) {
    void *view;
    f32 angle;
    f32 x;
    Shared_ActorView *actor = (Shared_ActorView *)player;
    LevelActor *model = (LevelActor *)body;
    Shared_Quad rotation;
    __builtin_memcpy(&rotation, &model->rotation, sizeof rotation);
    view = actor->message;
#line 598
    if (view != 0) {
        if (actor->actorState == 1) {
            Gsky_SetPlayerViewInputs(view, 0, model->yaw, actor->pitchOffset + actor->sway[0] - actor->viewPitchCorrection,
                          actor->kickYaw + actor->sway[1], actor->unk_0x072C + actor->sway[2],
                          body->x + actor->sideOffset, body->y, body->z + actor->forwardOffset,
                          ((actor->baseHeight + actor->modelBlend - actor->speed - actor->transitionBlend) < (40.96f) ? (40.96f) : (actor->baseHeight + actor->modelBlend - actor->speed - actor->transitionBlend)), rotation, model->model, actor->zoom,
                          3.0f);
        } else if (actor->actorState == 2) {
            if (actor->actionFlags & 0x200) {
                g_playerDebugThrowHeadingOffset += 0.06981318f;
            } else if (actor->actionFlags & 0x100) {
                g_playerDebugThrowHeadingOffset -= 0.06981318f;
            } else if (actor->actionFlags & 0x800) {
                g_playerDebugThrowDistance -= 4.096f;
            } else if (actor->actionFlags & 0x400) {
                g_playerDebugThrowDistance += 4.096f;
            }
            angle = model->yaw + g_playerDebugThrowHeadingOffset;
            x = body->x + g_playerDebugThrowDistance * R_Sinf(angle);
            Gsky_SetPlayerViewInputs(view, 1, angle, 0.0f, 0.0f, 0.0f, x, body->y + 81.92f,
                          body->z + g_playerDebugThrowDistance * R_Cosf(angle), 0.0f, rotation, model->model,
                          0.0f, 3.0f);
        }
        Camera_UpdateViewProjectionAndEffects(view);
    }
    Playerai_UpdateAimAndLockMarker(player);
}
/* Regenerates a player's health at 0x5E4 toward the cap from Player_GetMaxHealth_Player: under flag 4 at 0x122C it adds g_frameElapsedTime times gFastRegen's rate and mirrors the result to 0x174 and 0x45C, otherwise, while the flag byte at g_frontendScreenStatus.settings.local is set, the speed at 0x18's 0x24 meets g_movementHealthRegenerationSpeedThreshold's threshold, the health is nonzero and the word 0x60F past that flag byte does not hold it back, it adds the speed scaled by g_movementHealthRegenerationSpeedScale, g_frameElapsedTime and g_movementHealthRegenerationTuning's rate. */
extern s32 Player_GetMaxHealth(SharedPlayer *p);
void Player_UpdateHealthRegeneration(SharedPlayer *p) {
    f32 f0;
    f32 f20;
    f32 cur;
    s32 cap;
    s32 val;
    if ((p->views122C.view122C_1.flags & 4) && p->views5E4.view5E4_2.health > 0) {
        cap = Player_GetMaxHealth(p);
        f20 = p->views5E4.view5E4_2.health + g_frameElapsedTime * g_fastHealthRegenerationTuning.second;
        f0 = cap;
        if (!(f0 <= f20)) {
            f0 = f20;
        }
        val = f0;
        p->views5E4.view5E4_2.health = val; p->views1C.view174_17.bodyHealth = val; p->views1C.view45C_31.mirroredHealth = p->views5E4.view5E4_2.health;
        return;
    }
    f20 = ((struct Body *)(p->views18.view18_3.body))->speed;
#line 645
    if (g_frontendScreenStatus.settings.local == 0) return;
    if (f20 < g_movementHealthRegenerationSpeedThreshold) return;
    cur = p->views5E4.view5E4_2.health;
    if (cur == 0.0f) return;
    if (((struct Ctrl *)(p->views5D8.view5D8_4.ctrl))->flag != 0 && g_frontendScreenStatus.modes.tag != 0) return;
#line 650
    f20 = cur + (s32)(f20 * g_movementHealthRegenerationSpeedScale) * (g_frameElapsedTime * g_movementHealthRegenerationTuning.first);
    p->views5E4.view5E4_2.health = RW_MIN_LT(f20, Player_GetMaxHealth(p));
}

/* 8021CD70_8.CPP */
extern struct CNavData_t g_navigationGraph;
#define g_navigationGraph STORAGE_VIEW(g_navigationGraph, char)

extern void *g_currentActorInstance;

extern void *g_collisionCurrentActor;

extern void Portal_UpdateActorCurrentNode(void *, void *);
extern void Actor_ApplySupportingPlatformMotion(void *, void *);
extern void Barrel_FillDamagePacket(void *, void *, s32, f32, s32, void *);
extern void TeamSelect_UpdateDraftPanel(void *, void *, int);
extern void Cteamselect_UpdateTeamWheel(void *, void *, void *);
extern void Playerai_EmptyWeaponEffectHook(void *, void *);
extern void Playerai_ApplyDamagePacket(void *, void *, void *);
extern void Player_UpdatePlayerEffectLights(void *);
extern void Player_UpdateMovementSpeedFactor(void *actorView, void *bodyActor, PlayerGroundContactView *ground);
extern s32 Player_GetAmmoCapacity(void *, s32);
extern void Playerai_UpdateReactionReserve(void *);
extern void Playerai_UpdateDelayedDamage(void *);
extern void Playerai_SetInheritedMotionFlags(void *, void *, int);
extern void Playerai_UpdateModelBlend(void *, void *);
extern s32 Playerai_TryEnterMotionFlagState(void *, void *);
extern s32 Playerai_TryEnterBodyFlagState(void *, void *);
extern s32 Unicol_MoveActorWithCollision(void *, CVector3, s32 *);
struct CCollisionInfo2_t;
extern s32 Unicol_SweepActorMotion(void *, CVector3, CVector3, struct CCollisionInfo2_t *, f32, f32, f32, f32);
extern void GameObject_ApplyMaterialCurrents(void *, void *, void *, s32);
extern void Gobjinst_ReadActorMotionIndex(void *);
extern s32 Gobjinst_ChooseAnimationVariant(void *, s32, s32);
extern void Gobjinst_UpdateActorRootDisplacement(void *);
extern void Gobjinst_UpdateActorGroundRotation(void *);
extern s32 Gobjinst_RequestAnimationKind(void *, s32, s32);

extern f32 InstHdr_GetActorReach(void *);
extern s32 InstHdr_GetActorMotionState(void *);
extern void *InstHdr_FindActorModelEntry(void *);
extern s32 SoundElement_PlaySoundAtPosition(s16, CVector3, void *trackedPosition, s32);

extern f32 Graphu64_GetTrianglePlaneHeight(struct Shared_Model *, f32, f32);
extern f32 Region_GetPolygonHeight(struct Shared_Model *, f32, f32);
extern void Link_DispatchActorLinks(void *, s32, void *);
extern void Link_DispatchObjectLinks(void *, s32, void *);

extern void ItemMenu_UpdateToggleMenu(void *, void *);
extern void Pickup_TryCollectActor(void *, void *);
#if !(defined(VERSION_US_REV1))
const float g_playerHealthRegenerationConstants[4] = {
    68.26667f, 0.1f, 256.0f, 0.06666667f,
};
#endif
#if !(defined(VERSION_US_REV1))
const float g_playerBodyMovementConstants[2] = {
    0.25f, 1.3333334f,
};
#endif
#if defined(VERSION_US_REV1)
const float g_playerHealthRegenerationConstantsUsRev1[4] = {
    68.26667f, 0.1f, 256.0f, 0.06666667f,
};
#endif
#if defined(VERSION_US_REV1)
const float g_playerBodyMovementConstantsUsRev1[2] = {
    0.25f, 1.3333334f,
};
#endif
void Player_UpdateBodyMovementAndActions(SharedPlayer *player)
{
  CVector3 prev;
  struct Shared_Input saved;
  CVector3 diff;
  struct Shared_Placed found;
  struct Shared_Scratch scratch;
  f32 depth;
  f32 swim;
  SharedPlayer *actor;
  s32 linkFlags;
  s32 soundFlags;
  s32 human;
  f32 scale;
  f32 remaining;
  f32 moved;
  f32 rise;
  f32 floor;
  f32 amount;
  f32 f22;
  f32 f21;
  f32 f20;
  f32 f0;
  struct Shared_Model *model;
  CVector3 *pos;
  struct Shared_Surface *material;
  struct Shared_Surface *before;
  struct Shared_Surface *after;
  struct Shared_Model *oldModel;
  struct Shared_Model *newModel;
  struct Shared_Pickup *entry;
  struct Shared_PickupDef *def;
  s32 *stateFlags;
  s32 ground;
  s32 flag;
  s32 hit;
  s32 sound;
  s32 first;
  s32 second;
  s32 low;
  s32 i;
  s32 enable;
  s32 offset;
  s32 count;
  s32 drain;
  s32 flags;
  void (*update)(void *, void *);
  s32 cur;
  s32 held;
  f32 goal;
  f32 change;
  struct Shared_CharInfo *slotInfo;
  struct Shared_Effect *effect;
  f32 lo;
  struct Shared_Surface *under;
  s32 slot;
  struct Shared_Game *game;
  CGameStatus *net;
  struct Shared_World *world;
  s16 next770;
  u16 next770u;
  linkFlags = 0;
  soundFlags = 0;
  scale = g_frameElapsedTime;
  if (player->views122C.view122C_4.fxFlags & 0x2000)
  {
    g_frameElapsedTime = scale * g_playerMovementTimeScale;
  }
  else
    if (player->views122C.view122C_4.fxFlags & 0x80)
  {
    g_frameElapsedTime = scale * g_playerAlternateMovementTimeScale;
  }
  else
    if (player->views5E8.view11E0_186.timeScale > 0.0f)
  {
    g_frameElapsedTime = scale * player->views5E8.view11E0_186.timeScale;
  }
  human = ((Shared_ActorView *)player)->actorState == 2;
  actor = player;
  if (Cinema_IsSequenceInWindow() != 0)
  {
    human = 1;
  }
  game = &g_gameSettings;
  if (game->local != 0)
  {
    human = 1;
  }
  Portal_UpdateActorCurrentNode(&g_navigationGraph, player);
  if (((Shared_ActorView *)player)->remote != 0)
  {
    Nav_UpdateComputerPlayerStatus(((struct Brain *)(((Shared_ActorView *)player)->owner)));
#line 833
  }
  if (game->local != 0)
  {
    Cache_SetResourceActivityState(8);
  }
  enable = 0;
  ((player->views1C.view1D8_32.self) = (player));
#line 821
  ((player->views1C.view4C0_47.self) = (player));
#line 822
  if ((((LevelActor *)player)->motionState & 0x1000) && (game->local == 0))
  {
    enable = (game - 1)->flags == 0;
  }
  SoundElement_SetMusicGainScalingEnabled(enable);
  if (g_frontendScreenStatus.settings.local == 0)
  {
    if ((!((g_playerAlternateActionModifierEnabled != 0) && ((*(Shared_Input *)((Shared_ActorView *)player)->profile).held & 0x20))) && ((*(Shared_Input *)((Shared_ActorView *)player)->profile).pressed & 0x800))
    {
      if (player->toggleState != 0)
      {
        player->toggleState = 0;
      }
      else
      {
        player->toggleState = 1;
      }
    }
    if ((((g_frontendScreenStatus.settings.local == 0) && (!((*(s32 *)(((Shared_ActorView *)player)->strokes.records + 896) != 0) && (*(s32 *)((Shared_ActorView *)player)->strokes.records != 0)))) && (!((g_playerAlternateActionModifierEnabled != 0) && ((*(Shared_Input *)((Shared_ActorView *)player)->profile).held & 0x20)))) && ((*(Shared_Input *)((Shared_ActorView *)player)->profile).pressed & 0x200))
    {
      slotInfo = ((void *)(g_weaponInfoByType[((Shared_ActorView *)player)->nextWeapon]));
      next770 = slotInfo->viewsC.viewC_0.next_s;
      next770u = slotInfo->viewsC.viewC_1.next_u;
      if (next770 != (-1))
      {
        if (player->views5E8.view602_14.slots[next770].owned != 0)
        {
          ((Shared_ActorView *)player)->nextWeapon = next770u;
        }
      }
    }
  }
  Player_UpdateHealthRegeneration(player);
  Playerai_UpdateDamageTimers(player);
  Playerai_UpdateReactionReserve(player);
  Playerai_UpdateDelayedDamage(player);
  actor->views1C.view100_8.flags &= ~0x20000;
  if (human && (player->views5E8.view11D8_147.jumpCooldown <= 0.0f))
  {
    Gobjinst_UpdateActorRootDisplacement(actor);
  }
  if (((u16) ((Shared_ActorView *)player)->action) >= 2)
  {
    Actor_ApplySupportingPlatformMotion(actor, &actor->views1C.view170_23.actorBody);
  }
  net = &g_gameSettings.counters;
  if (((net->m_bFragTagOn != 0) && (net->m_FragTagFlipTimer == 0)) && (((struct Shared_Profile *)(((Shared_ActorView *)player)->controls))->remote == 1))
#line 869
  {
    linkFlags |= 0x2000;
    soundFlags |= 0x400000;
  }
  if ((g_gameSettings.counters.m_bCTFOn != 0) && (((struct Shared_Profile *)(((Shared_ActorView *)player)->controls))->remote == 1))
#line 874
  {
    linkFlags |= 0x2000;
  }
  if (player->views5E8.view704_67.lift > 0.0f)
  {
    f32 left = player->views5E8.view704_67.lift - g_frameElapsedTime;
    if (left < 0.0f)
    {
      left = 0.0f;
    }
    player->views5E8.view704_67.lift = left;
  }
  if (((Shared_ActorView *)player)->shieldTime > 0.0f)
  {
    f32 left = ((Shared_ActorView *)player)->shieldTime - g_frameElapsedTime;
    if (left < 0.0f)
    {
      left = 0.0f;
    }
    ((Shared_ActorView *)player)->shieldTime = left;
  }
  saved = (*(Shared_Input *)((Shared_ActorView *)player)->profile);
  for (remaining = g_frameElapsedTime; remaining > 0.0f;)
  {
    remaining = 0.0f;
    ((Shared_ActorView *)player)->priorState = (u16) ((Shared_ActorView *)player)->action;
    ((Shared_ActorView *)player)->savedTimer = ((Shared_ActorView *)player)->unk_0x0664;
    model = ((struct Shared_Model *)(actor->views0.view14_6.model));
#line 902
    Player_UpdateMovementSpeedFactor(player, actor, ((void *)(InstHdr_FindActorModelEntry(actor))));
    if (g_frontendScreenStatus.settings.local == 0)
    {
      pos = &player->views0.view8_3.pos;
      if (((model != 0) && (pos != 0)) && (model->flags & 0x40))
      {
        amount = (f32) ((s32) (Graphu64_GetTrianglePlaneHeight(model, pos->x, pos->z) - Region_GetPolygonHeight(model, pos->x, pos->z)));
        if (amount < 1024.0f)
        {
          SoundElement_SetClampedAudioLevel(1.0f - (amount * 0.0009765625f));
          goto rumbled;
        }
      }
      SoundElement_SetClampedAudioLevel(0.0f);
      rumbled:
      ;

      ;
      ;
    }
    ((Shared_ActorView *)player)->movementTimeScale = g_frameElapsedTime * ((Shared_ActorView *)player)->speedFactor;
    Playerai_UpdateModelBlend(player, actor);
    ((Shared_ActorView *)player)->moveSpeed = R_Sqrtf((((Shared_ActorView *)player)->forwardSpeed * ((Shared_ActorView *)player)->forwardSpeed) + (((Shared_ActorView *)player)->lateralSpeed * ((Shared_ActorView *)player)->lateralSpeed));
    ((Shared_ActorView *)player)->bobSpeed += ((Shared_ActorView *)player)->moveSpeed * 0.021000001579523087f;
    ((Shared_ActorView *)player)->bobStrength += ((Shared_ActorView *)player)->moveSpeed * 0.00010000000474974513f;
    ((Shared_ActorView *)player)->movementPosition = actor->views0.view8_3.pos;
    ((Shared_ActorView *)player)->actionTimer += g_frameElapsedTime;
    ground = InstHdr_GetActorMotionState(actor);
    if (((ground != 0) && (((Shared_ActorView *)player)->onGround == 0)) && (((Shared_ActorView *)player)->lastVelY < (-51.19999694824219f)))
    {
      Gobjinst_ReadActorMotionIndex(actor);
    }
    ((Shared_ActorView *)player)->onGround = ground;
    ((Shared_ActorView *)player)->lastVelY = ((LevelActor *)actor)->position1.y;
    if (((ground == 0) && (((Shared_ActorView *)player)->action != 15)) && (!(((LevelActor *)actor)->motionState & 0x2000)))
    {
      ((Shared_ActorView *)player)->unk_0x06E4 += g_frameElapsedTime;
    }
    else
    {
      ((Shared_ActorView *)player)->unk_0x06E4 = 0.0f;
    }
    if ((((u16) ((Shared_ActorView *)player)->action) >= 2) && (((Shared_ActorView *)player)->health != 0))
    {
      f32 target;
      Player_TryEnterHitReactionState(player, actor);
      Playerai_TryEnterMotionFlagState(player, actor);
      if (((Playerai_TryEnterBodyFlagState(player, actor) == 0) && (((Shared_ActorView *)player)->kickYaw != 0.0f)) && (!(((LevelActor *)actor)->motionState & 0x100)))
      {
        if (((f32) XMath_AbsoluteInteger((s32) ((Shared_ActorView *)player)->kickYaw)) < 0.7853982448577881f)
        {
          ((LevelActor *)actor)->yaw += ((Shared_ActorView *)player)->kickYaw;
        }
        ((Shared_ActorView *)player)->kickYaw = 0.0f;
      }
      target = 0.0f;
      if (((((WeaponInfo *)g_weaponInfoByType[((Shared_ActorView *)player)->selectedAction])->capacity <= 0) || (((Shared_ActorView *)player)->unk_0x07E8 == 0)) || ((g_gameSettings.counters.m_bFragTagOn != 0) && (((struct Shared_Profile *)(((Shared_ActorView *)player)->controls))->remote != 0)))
#line 959
      {
        effect = &player->views5E8.view878_158.effect;
        ((Shared_ActorView *)player)->unk_0x07E8 = 0;
        cur = effect->state;
        if ((cur != 0) && (cur != 3))
        {
          effect->state = 3;
        }
      }
      if ((((Shared_ActorView *)player)->health != 0) && (((Shared_ActorView *)player)->unk_0x07E8 != 0))
      {
        target = 0.7f;
        ((Shared_ActorView *)player)->unk_0x07E8 = 1;
      }
      player->views5E8.view7F0_133.targetZoom = target;
      Playerai_EmptyWeaponEffectHook(&player->views5E8.view878_158.effect, player);
      Graphu64_EaseValueToward(&((Shared_ActorView *)player)->zoom, target, 0.5f);
      if ((target == 0.0f) && (((Shared_ActorView *)player)->zoom < 0.01f))
      {
        ((Shared_ActorView *)player)->zoom = 0.0f;
      }
    }
    if ((Cinema_IsSequenceInWindow() == 0) || (((u32) (((u16) ((Shared_ActorView *)player)->action) - 22)) < 12))
    {
      update = ((void (*)(void *, void *))(((struct ActionState *)((Shared_ActorView *)player)->animationStateTable)[((Shared_ActorView *)player)->action].update));
#line 984
      if (update != 0)
      {
        update(player, actor);
      }
    }
    material = ((void *)(InstHdr_FindActorModelEntry(actor)));
    if (material != 0)
    {
      GameObject_ApplyMaterialCurrents(actor, material, &((Shared_ActorView *)player)->movementPosition, 1);
      if ((material->flags & 0x4000) && (((Shared_ActorView *)player)->health > 0))
      {
        Player_SetPlayerState(player, player, 32);
        Barrel_FillDamagePacket(scratch.views0.view0_0.damage, 0, 0x3E700, 25.599998f, 128, 0);
        Playerai_ApplyDamagePacket(player, &player->views1C.view170_23.actorBody, scratch.views0.view0_0.damage);
      }
      if (material->flags & 0x80000)
      {
        player->views5E8.view854_147.effectCountdown -= g_frameElapsedTime;
        if (player->views5E8.view854_147.effectCountdown <= 0.0f)
        {
          if (((Shared_ActorView *)player)->health > 0)
          {
            Barrel_FillDamagePacket(scratch.views0.view0_0.damage, 0, material->sound << 8, 25.599998f, 128, 0);
            Playerai_ApplyDamagePacket(player, &player->views1C.view170_23.actorBody, scratch.views0.view0_0.damage);
          }
          player->views5E8.view854_147.effectCountdown = material->timer;
        }
        player->reservedWord12EC = 0;
      }
    }
    held = ((LevelActor *)actor)->motionState & 0xC0000;
    flag = held != 0;
    stateFlags = ((s32 *)(((struct ActionState *)((Shared_ActorView *)player)->animationStateTable)[((Shared_ActorView *)player)->action].flags));
#line 1017
    if (((Shared_ActorView *)player)->forceCrouch != 0)
#line 1018
    {
      flag = 1;
      if (((Shared_ActorView *)player)->action != 4)
      {
        Player_SetPlayerState(player, actor, 4);
      }
    }
    goal = 0.0f;
    if (flag)
    {
      goal = 40.96f;
    }
    depth = ((Shared_ActorView *)player)->speed;
    Graphu64_EaseValueToward(&depth, goal, 0.25f);
    do
    {
      change = depth - ((Shared_ActorView *)player)->speed;
      if (change < 0.0f)
      {
        if ((-change) < 0.001f)
        {
          goto still;
        }
      }
      else
        if (change < 0.001f)
      {
        still:
        change = 0.0f;

      }
      moved = ((Shared_ActorView *)player)->speed + change;
      change = 40.96f - moved;
      lo = -10.24f;
    }
    while (0);
    ((Shared_ActorView *)player)->speed = moved;
    if ((lo <= change) && (change <= 10.24f))
    {
      *stateFlags |= 0x80;
    }
    else
    {
      *stateFlags &= ~0x80;
    }
    {
      f32 target = 0.0f;
      f32 step;
      if (((u32) (((u16) ((Shared_ActorView *)player)->action) - 9)) < 4)
      {
        target = 66.56f;
      }
      swim = ((Shared_ActorView *)player)->transitionBlend;
      Graphu64_EaseValueToward(&swim, target, 0.25f);
      step = swim - ((Shared_ActorView *)player)->transitionBlend;
      if (step < 0.0f)
      {
        if ((-step) < 0.001f)
        {
          goto calm;
        }
      }
      else
        if (step < 0.001f)
      {
        calm:
        step = 0.0f;

      }
      ((Shared_ActorView *)player)->transitionBlend += step;
    }
    rise = (((((struct Shared_Body *)(((LevelActor *)player)->definition))->ceiling - ((Shared_ActorView *)player)->modelBlend) - ((Shared_ActorView *)player)->speed) - ((Shared_ActorView *)player)->transitionBlend) - ((Shared_ActorView *)player)->heightDelta;
#line 1090
    if (rise > 0.0f)
    {
      f22 = InstHdr_GetActorReach(actor);
      f21 = Gobjinst_GetActorRadius(actor);
      f20 = Gobjinst_GetActorHeight(actor);
      f0 = InstHdr_GetActorBaseOffset(actor);
      scratch.views0.view0_1.to.x = actor->views0.view8_3.pos.x;
      scratch.views0.view0_1.to.y = actor->views0.view8_3.pos.y + rise;
      scratch.views0.view0_1.to.z = actor->views0.view8_3.pos.z;
      if (Unicol_SweepActorMotion(actor, actor->views0.view8_3.pos, scratch.views0.view0_1.to, &g_playerCollisionProbe, f22, f21, f20, f0) != 0)
      {
        floor = ((struct Shared_Floor *)(g_collisionCurrentActor))->y - actor->views0.view8_3.pos.y;
        ((Shared_ActorView *)player)->movementPosition.y -= rise - floor;
        rise = floor;
      }
    }
    ((Shared_ActorView *)player)->heightDelta += rise;
    Playerai_SetInheritedMotionFlags(player, actor, ((int)(material)));
    if (((Shared_ActorView *)player)->rangeTimer > 0.0f)
    {
      ((Shared_ActorView *)player)->rangeTimer -= g_frameElapsedTime;
      if (((Shared_ActorView *)player)->rangeTimer < 0.0f)
      {
        ((Shared_ActorView *)player)->rangeTimer = 0.0f;
      }
    }
    Player_UpdatePlayerEffectLights(player);
    oldModel = ((struct Shared_Model *)(actor->views0.view14_6.model));
#line 1118
    prev = actor->views0.view8_3.pos;
    before = ((void *)(InstHdr_FindActorModelEntry(actor)));
    if (player->views5E8.view5EA_2.moveEnabled != 0)
    {
      actor->views1C.view100_8.flags |= 0x10000;
      if (player->views5E8.view11D8_147.jumpCooldown > 0.0f)
      {
        ((Shared_ActorView *)player)->movementPosition = player->views0.view8_3.pos;
      }
      hit = Unicol_MoveActorWithCollision(actor, ((Shared_ActorView *)player)->movementPosition, stateFlags);
      actor->views1C.view100_8.flags &= ~0x10000;
    }
    else
    {
      hit = 0;
    }
    newModel = ((struct Shared_Model *)(actor->views0.view14_6.model));
#line 1135
    after = ((void *)(InstHdr_FindActorModelEntry(actor)));
    if (before != after)
    {
      Link_DispatchObjectLinks(oldModel, linkFlags | 2, actor);
      Link_DispatchObjectLinks(newModel, linkFlags | 1, actor);
      if ((after != 0) && (after->flags & 0x80000))
      {
        player->views5E8.view854_147.effectCountdown = after->timer;
      }
    }
    Scene_UpdateMovementTriggers(&g_world, actor, &prev, &actor->views0.view8_3.pos);
    if (hit != 0)
    {
      if ((((u8 *)(g_currentActorInstance)) != 0) && ((*((u8 *)(g_currentActorInstance))) == 1))
      {
        Link_DispatchActorLinks(((u8 *)(g_currentActorInstance)), soundFlags | 2, actor);
      }
      if (((StateFlags *)(g_collisionProbeActorOne)) != 0)
      {
        Link_DispatchObjectLinks(((StateFlags *)(g_collisionProbeActorOne)), linkFlags | 4, actor);
      }
      Player_TryThrowSelectedActor(player, actor, stateFlags);
      Player_ReturnZeroStub(player, actor, stateFlags);
      if ((g_playerMovementRuleMode == 2) && (((u32) (((u16) ((Shared_ActorView *)player)->action) - 5)) < 2))
      {
        if (((LevelActor *)actor)->position1.y > 0.0f)
        {
          ((LevelActor *)actor)->position1.y = 0.0f;
        }
        ((Shared_ActorView *)player)->action = 6;
        ((Shared_ActorView *)player)->lateralSpeed *= 0.001f;
        ((Shared_ActorView *)player)->forwardSpeed *= 0.001f;
      }
    }
    if ((((u8 *)(g_currentActorInstance)) != 0) && ((*((u8 *)(g_currentActorInstance))) == 3))
    {
      Pickup_TryCollectActor(player, ((u8 *)(g_currentActorInstance)));
    }
    if ((before != 0) && (after != 0))
    {
      if (after->flags & 0x4000000)
      {
        if (after->item != ((Shared_ActorView *)player)->spawn)
        {
          ((Shared_ActorView *)player)->spawn = after->item;
        }
      }
      if (after->flags & 0x8000000)
      {
        ((Shared_ActorView *)player)->spawn = after->item;
        ((Shared_ActorView *)player)->reservedWord5F0 = after->item;
        g_world.selectionValues[3] = after->item;
      }
    }
    world = &g_world;
    for (i = 0; i < world->count; i++)
    {
      entry = ((struct Shared_Pickup *)(world->objects[i]));
#line 1193
      if (entry != 0)
      {
        if ((!(((struct Shared_PickupDef *)(entry->def))->flags & 4)) && ((def = ((struct Shared_PickupDef *)(entry->def))) != 0))
#line 1196
        {
          diff.x = player->views0.view8_3.pos.x - entry->pos.x;
          diff.y = player->views0.view8_3.pos.y - entry->pos.y;
          diff.z = player->views0.view8_3.pos.z - entry->pos.z;
          if (((f32) ((s32) R_Sqrtf(((diff.x * diff.x) + (diff.y * diff.y)) + (diff.z * diff.z)))) < def->radius)
          {
            if (Scene_FindPlacedObjectsByKey(&g_world, -1, def->item, &found, 1) != 0)
            {
              world->offset.x = player->views0.view8_3.pos.x - found.pos.x;
              world->offset.y = player->views0.view8_3.pos.y - found.pos.y;
              world->offset.z = player->views0.view8_3.pos.z - found.pos.z;
            }
            else
            {
              world->offset = diff;
            }
            SoundElement_PlaySoundAtPosition(560, player->views0.view8_3.pos, 0, -1);
            Player_PlacePlayerAtSpawnPoint(player, def->item, 0, 0);
            break;
          }
        }
      }
    }

    (*(Shared_Input *)((Shared_ActorView *)player)->profile).pressed = 0;
    (*(Shared_Input *)((Shared_ActorView *)player)->profile).reservedWord = 0;
    (*(Shared_Input *)((Shared_ActorView *)player)->profile).reservedWord1 = 0;
    (*(Shared_Input *)((Shared_ActorView *)player)->profile).reservedWord2 = 0;
  }

  (*(Shared_Input *)((Shared_ActorView *)player)->profile) = saved;
  {
    f32 fade = player->views5E8.view11E0_186.timeScale;
    g_frameElapsedTime = scale;
    if (fade != 0.0f)
    {
      f32 left = fade - (scale * 0.042857144f);
      if (left < 0.0f)
      {
        left = 0.0f;
      }
      if (((Shared_ActorView *)player)->rangeTimer)
      {
        fade = left;
      }
      else
      {
        fade = left;
      }
      player->views5E8.view11E0_186.timeScale = fade;
    }
  }
  under = ((void *)(InstHdr_FindActorModelEntry(actor)));
  if ((under != 0) && (under->flags & 0x4000))
  {
    ((LevelActor *)actor)->position1.y = 0.0f;
  }
  else
    if (actor->views0.view8_3.pos.y < (g_sceneMinimumActorHeight - 5120.0f))
  {
    Player_PlacePlayerAtSpawnPoint(player, ((Shared_ActorView *)player)->spawn, 0, 0);
  }
  if (InstHdr_GetActorMotionState(actor) != 0)
  {
    player->views5E8.view6F8_84.previousTargetPosition = actor->views0.view8_3.pos;
  }
  if (human)
  {
    sound = 102;
    if (g_frontendScreenStatus.settings.local != 0)
    {
      if ((g_gameSettings.counters.m_bFragTagOn != 0) && (((struct Shared_Profile *)(((Shared_ActorView *)player)->controls))->remote != 0))
#line 1268
      {
        sound = g_fragTagModelId;
      }
      else
      {
        sound = g_characterModelIds[((struct Shared_Body *)(((LevelActor *)player)->definition))->kind];
#line 1274
        player->views0.view3_2.team = ((struct Shared_Profile *)(((Shared_ActorView *)player)->controls))->team;
#line 1275
      }
    }
    ((void (*)(void *, void *, s32, s32))Scene_ChangeInstanceModel)(&g_world, player, sound, player->views5E8.view86C_125.animationId);
    if (player->views5E8.view870_157.previousAnimationId != player->views5E8.view86C_125.animationId)
    {
      if ((Gobjinst_RequestAnimationKind(actor, player->views5E8.view86C_125.animationId, 0) == 0) && (Cinema_IsSequenceInWindow() != 0))
      {
        Gobjinst_RequestAnimationKind(actor, 7000, 0);
      }
    }
    first = Gobjinst_ChooseAnimationVariant(actor, player->views5E8.view86C_125.animationId, -1);
    second = Gobjinst_ChooseAnimationVariant(actor, player->views5E8.view86C_125.animationId, first);
    low = second;
    if (second > first)
    {
      low = first;
    }
    flag = second;
    if (flag < first)
    {
      flag = first;
    }
    if (actor->views1C.view10E_20.animPending != 0)
    {
      if (actor->views1C.view108_16.anim == low)
      {
        if (Graphu64_RandomFloat(100.0f) < 0.4f)
        {
          Gobjinst_RequestAnimationIndex(actor, flag, 0);
          actor->views1C.view10E_20.animPending = 0;
        }
      }
      else
      {
        Gobjinst_RequestAnimationIndex(actor, low, 0);
        actor->views1C.view10E_20.animPending = 0;
      }
    }
  }
  if (!human)
  {
    Gobjinst_UpdateActorGroundRotation(actor);
  }
  LevelActor *weaponBody = &((Shared_ActorView *)player)->weapon;
  LevelActor *playerBody = (LevelActor *)player;
  weaponBody->position0 = playerBody->position0;
  weaponBody->model = playerBody->model;
  weaponBody->floorHeight = playerBody->floorHeight;
  weaponBody->yaw = playerBody->yaw;
  weaponBody->rotation = playerBody->rotation;
  ((Shared_ActorView *)player)->requestedPosition = player->views0.view8_3.pos;
  if ((g_gameSettings.flags & 8) || ((g_gameSettings.counters.enabled != 0) && (((struct Shared_Profile *)(((Shared_ActorView *)player)->controls))->counts != 0)))
#line 1325
  {
    ((Shared_ActorView *)player)->ammo[0] = Player_GetAmmoCapacity(player, 0);
    ((Shared_ActorView *)player)->ammo[1] = Player_GetAmmoCapacity(player, 1);
    ((Shared_ActorView *)player)->ammo[2] = Player_GetAmmoCapacity(player, 2);
  }
  if (g_gameSettings.flags & 4)
  {
    for (slot = 21; slot >= 0; slot--)
    {
      ((Shared_ActorView *)player)->actions[slot].kind = 1;
    }

  }
  if (((uintptr_t)(((Shared_ActorView *)player)->message))!= 0)
#line 1339
  {
    ((GameplayCamera *)((Shared_ActorView *)player)->message)->monochrome = ((Shared_ActorView *)player)->pickupEffectToggle;
#line 1341
    ((GameplayCamera *)((Shared_ActorView *)player)->message)->reservedHalf = ((Shared_ActorView *)player)->reservedHalf16D8;
#line 1342
  }
  if (((Shared_ActorView *)player)->reservedHalf16D8 != 0)
  {
    count = ((Shared_ActorView *)player)->reservedHalf16D8;
    drain = (count * 2) / 3;
    if (drain < 5)
    {
      drain = 5;
    }
    if (count < drain)
    {
      ((Shared_ActorView *)player)->reservedHalf16D8 = 0;
    }
    else
    {
      ((Shared_ActorView *)player)->reservedHalf16D8 = count - drain;
    }
  }
  TeamSelect_UpdateDraftPanel(((Shared_ActorView *)player)->strokes.records, player, 0);
  Cteamselect_UpdateTeamWheel(((Shared_ActorView *)player)->strokes.records + 916, player, &((Shared_ActorView *)player)->weapon.behavior);
  if (((Shared_ActorView *)player)->selectedAction == 0)
  {
    ((((Shared_ActorView *)player)->animationStateTable) = (g_playerSpecialAnimationTable));
#line 1365
  }
  else
  {
    ((((Shared_ActorView *)player)->animationStateTable) = (g_playerActionStateHandlers));
#line 1369
  }
  ItemMenu_UpdateToggleMenu(&player->views5E8.viewD40_165.toggleMenu, player);
  if (player->views5E8.view11D8_147.jumpCooldown > 0.0f)
  {
    player->views5E8.view11D8_147.jumpCooldown -= g_frameElapsedTime;
    if (player->views5E8.view11D8_147.jumpCooldown <= 0.0f)
    {
      ((LevelActor *)player)->flags |= 0x1000000;
    }
  }
  if (player->views5E8.view11DC_185.timeScaleCountdown > 0.0f)
  {
    player->views5E8.view11DC_185.timeScaleCountdown -= scale;
    if (player->views5E8.view11DC_185.timeScaleCountdown <= 0.0f)
    {
      player->views5E8.view11DC_185.timeScaleCountdown = 0.0f;
      player->views122C.view122C_4.fxFlags &= ~0x2000;
    }
  }
  if (player->views5E8.view11EC_189.glowDuration > 0.0f)
  {
    f32 left = player->views5E8.view11EC_189.glowDuration - g_frameElapsedTime;
    if (!(left >= 0.0f))
    {
      left = 0.0f;
    }
    player->views5E8.view11EC_189.glowDuration = left;
  }
  ((struct Shared_Shadow *)((*(Shared_Input *)((Shared_ActorView *)player)->profile).shadow))->pos = player->views0.view8_3.pos;
#line 1398
  if ((((Shared_ActorView *)player)->remote != 0) && (g_gameSettings.counters.transitionActive == 0))
  {
    offset = use_hd_actor_weapon_models(1, g_playerWeaponClassMode) ? 0 : 23;
  }
  else
  {
    offset = use_hd_weapon_models(g_playerWeaponClassMode) ? 0 : 23;
  }
  {
    Shared_ActorView *view = (Shared_ActorView *)player;
    WeaponInfo *weapon = g_weaponInfoByType[view->selectedAction];
    const uintptr_t *states = weapon->animation;
    ((void (*)(void *, void *, s32, s32))Scene_ChangeInstanceModel)(&g_world, &view->weapon,
                                                                weapon->model + offset, (s32)states[4]);
  }
#line 1411
  if (!(((LevelActor *)player)->flags & 0x400))
  {
    player->views5E8.view870_157.previousAnimationId = player->views5E8.view86C_125.animationId;
  }
  if (player->views122C.view122C_4.fxFlags & 0x4000)
  {
    if (player->views5E8.view11D8_147.jumpCooldown <= 0.0f)
    {
      player->views122C.view122C_4.fxFlags &= ~0x4000;
    }
  }
  if (player->views122C.view122C_4.fxFlags & 0x2000)
  {
    if (player->views5E8.view11DC_185.timeScaleCountdown <= 0.0f)
    {
      player->views122C.view122C_4.fxFlags &= ~0x2000;
    }
  }
  if ((!(player->views122C.view122C_4.fxFlags & 0x10020)) && (player->views122C.view122C_4.fxFlags != 0))
  {
    player->fxTime -= g_frameElapsedTime;
    if (player->fxTime <= 0.0f)
    {
      player->fxLevel = 0.0f;
      player->fxStage = -1;
      player->fxTime = 0.0f;
      player->fxSpeed = 0.0f;
      player->views122C.view122C_4.fxFlags &= 0xFFFF6000;
    }
    else
    {

      f32 right;
      f32 prior;
      f32 left;
      prior = player->fxLevel;
      right = player->rightAxisValue;
      left = prior - right;
      if (left < 0.0f)
      {
        left = 0.0f;
      }

      if (((Shared_ActorView *)player)->rangeTimer)
      {
        right = left;
      }
      else
      {
        right = left;
      }
      player->fxLevel = right;
    }
  }
  else
    if (player->views122C.view122C_4.fxFlags & 0x10000)
  {
    player->fxTime -= 1.0f;
    if (player->fxTime < 0.0f)
    {
      player->fxTime = 0.0f;
    }
    ((Shared_ActorView *)player)->ammo[1] -= 1;
    if (((Shared_ActorView *)player)->ammo[1] < 0)
    {
      ((Shared_ActorView *)player)->ammo[1] = 0;
    }
    if ((((Shared_ActorView *)player)->ammo[1] == 0) || (player->fxTime == 0.0f))
    {
      player->fxTime = 0.0f;
      player->views122C.view122C_4.fxFlags &= ~0x18400;
    }
  }
  else
    if (player->views122C.view122C_4.fxFlags & 0x20)
  {
    if (player->fxStage == (-1))
    {
      player->fxTime = 0.0f;
      player->fxStage = 0;
      player->fxSpeed = 75.0f;
    }
    if (player->fxStage == 0)
    {
      player->fxTime += g_frameElapsedTime;
      if ((player->fxTime > 15.0f) || (player->fxTime < 0.0f))
      {
        player->fxSpeed = -player->fxSpeed;
      }
      if (player->fxTime > 30.0f)
      {
        player->fxTime = 0.0f;
        player->fxStage = 1;
        player->fxSpeed = 20.0f;
      }
    }
    else
      if (player->fxStage == 1)
    {
      player->fxTime += g_frameElapsedTime;
      if (player->fxTime > 75.0f)
      {
        player->fxStage = 2;
        player->fxTime = 0.0f;
      }
    }
    else
      if (player->fxStage == 2)
    {
      player->fxTime += g_frameElapsedTime;
      if (player->fxTime >= 150.0f)
      {
        player->fxStage = 3;
        player->fxTime = 0.0f;
      }
    }
    else
      if (player->fxStage == 3)
    {
      player->fxTime += player->fxSpeed;
      if (player->fxTime > 600.0f)
      {
        player->fxStage = -1;
        player->fxTime = 0.0f;
        player->views122C.view122C_4.fxFlags &= ~0x20;
      }
    }
  }
}

/* Player_SetPlayerState_PlayerUpdateplayercamera.CPP */
/* Switches a player to a new state unless option g_motionVisibilitySettings is on, Playerai_IsRoundEndState refuses and the
   state is not 0x13 to 0x15: keeps the previous state and timer, clears flag 0x800000, runs the new
   state's entry handler from the player's state table at 0x13B4, loads the state's timer and its
   nonzero parameter at 0x86C, and returns 1 with the counter at 0x658 cleared when the handler left
   the state in place, otherwise 0. */

extern s32 Playerai_IsRoundEndState(void *player);

extern s32 Cinema_IsSequenceActive(void);
extern int UI_Options_FlyoverRun(void);

/* Reports whether the arena intro flyover (Cinema_IsSequenceActive) holds the players idle. The legacy froze only their
   movement while the camera flew, so a held stick or a bot's walk still ran the walk animation in place. The option
   g_flyoverRun (UI_Options_FlyoverRun) brings that back; by default the players stand. */
s32 Player_FlyoverHoldsIdle(void) {
    return Cinema_IsSequenceActive() != 0 && UI_Options_FlyoverRun() == 0;
}

s32 Player_SetPlayerState(SharedPlayer *player, void *stateContext, s32 state) {
    void (*enter)(void *, void *);
    s32 parameter;

    if (state == 3 && Player_FlyoverHoldsIdle() != 0) {
        return 0;
    }
    if (g_gameSettings.local != 0 && Playerai_IsRoundEndState(player) != 0 && state != 21 && state != 19 && state != 20) {
        return 0;
    }
    ((Shared_ActorView *)player)->previousAction = ((Shared_ActorView *)player)->action;
    ((Shared_ActorView *)player)->previousTimer = ((Shared_ActorView *)player)->unk_0x0664;
    ((Shared_ActorView *)player)->action = state;
    player->views1C.view100_9.flags &= ~0x800000;
    enter = ((void (*)(void *, void *))(((struct ActionState *)((Shared_ActorView *)player)->animationStateTable)[state].enter));
#line 1554
    if (enter != 0) {
        enter(player, stateContext);
    }
    ((Shared_ActorView *)player)->unk_0x0664 = ((struct ActionState *)((Shared_ActorView *)player)->animationStateTable)[((Shared_ActorView *)player)->action].timing[0];
#line 1558
    parameter = ((struct ActionState *)((Shared_ActorView *)player)->animationStateTable)[((Shared_ActorView *)player)->action].timing[1];
#line 1559
    if (parameter != 0) {
        player->views5E8.view86C_126.parameter = parameter;
    }
    if (((Shared_ActorView *)player)->action == state) {
        ((Shared_ActorView *)player)->actionTimer = 0;
        return 1;
    }
    return 0;
}

/* Sets a player's movement speed factor at 0x784: g_playerBaseAndEasyMovementFactors[0] in states 0 and 1, otherwise the
   character's speed at 0x1C of its descriptor, which for a computer player (0x1450) is scaled twice by
   its skill byte at 0x93 (g_playerBaseAndEasyMovementFactors[1] then g_playerMediumAndHardMovementFactors[1] for skill 0, g_playerMediumAndHardMovementFactors[0] then g_playerGroundMovementSpeedLimits
   for skill 1, unchanged for skill 2, other values reset to 0), then by the game option factor at 0x20
   of g_gameSettings when enabled at 0x1D, and by the ground's factor at 0x30 when state bits 3 at 0x38 are
   clear, there is ground, and InstHdr_GetActorMotionState reports true or the ground is flagged 0x800. */


void Player_UpdateMovementSpeedFactor(void *actorView, void *bodyActor, PlayerGroundContactView *ground) {
    u8 *options;

    if ((u16)((Shared_ActorView *)actorView)->action < 2) {
        ((Shared_ActorView *)actorView)->speedFactor = g_playerBaseAndEasyMovementFactors[0];
        return;
    }
    ((Shared_ActorView *)actorView)->speedFactor = (((MovementDescriptor *)((((LevelActor *)bodyActor)->definition))))->speed;
#line 1585
    if (((Shared_ActorView *)actorView)->remote != 0) {
        switch (((struct Shared_ControlView *)(((Shared_ActorView *)actorView)->controls))->difficulty) {
#line 1587
        default:
            ((struct Shared_ControlView *)(((Shared_ActorView *)actorView)->controls))->difficulty = 0;
#line 1589
        case 0:
            ((Shared_ActorView *)actorView)->speedFactor *= g_playerBaseAndEasyMovementFactors[1];
            break;
        case 1:
            ((Shared_ActorView *)actorView)->speedFactor *= g_playerMediumAndHardMovementFactors[0];
            break;
        case 2:
            break;
        }
        if (((Shared_ActorView *)actorView)->remote != 0) {
            switch (((struct Shared_ControlView *)(((Shared_ActorView *)actorView)->controls))->difficulty) {
#line 1600
            default:
                ((struct Shared_ControlView *)(((Shared_ActorView *)actorView)->controls))->difficulty = 0;
#line 1602
            case 0:
                ((Shared_ActorView *)actorView)->speedFactor *= g_playerMediumAndHardMovementFactors[1];
                break;
            case 1:
                ((Shared_ActorView *)actorView)->speedFactor *= g_playerGroundMovementSpeedLimits[0];
                break;
            case 2:
                break;
            }
        }
    }
    options = (u8 *)&g_gameSettings;
    if (options[29] != 0) {
        ((Shared_ActorView *)actorView)->speedFactor *= ((Shared_Game *)options)->speedFactor;
    }
    if (!(((LevelActor *)bodyActor)->motionState & 3) && ground != 0
        && (InstHdr_GetActorMotionState(bodyActor) != 0 || (ground->flags & 0x800))) {
        ((Shared_ActorView *)actorView)->speedFactor *= ground->speedFactor;
    }
}


/* Check the ammo required by the selected primary or alternate weapon mode. */
s32 Player_HasAmmoForMode(void *object, s32 weaponNumber)
{
    Player *player = object;
    s32 weapon = weaponNumber;
    s32 slot;
    WeaponInfo *definition;
    s16 *condition;

    definition = ((void *)(g_weaponInfoByType[weapon]));
    if (((Shared_ActorView *)player)->weapon.gear == 1) {
        condition = ((s16 *)(definition->weaponClass));
#line 1636
    } else {
        condition = ((s16 *)(definition->alternateClass));
#line 1638
    }
    slot = condition != 0 ? condition[0] : -1;
    if (slot != -1) {
        if (((Shared_ActorView *)player)->weapon.gear == 2) {
            switch (weapon) {
            default: {
                s16 *alternate = ((s16 *)(((WeaponInfo *)((void *)(g_weaponInfoByType[weapon])))->alternateClass));
#line 1645
                if (alternate != 0) {
                    return ((Shared_ActorView *)player)->ammo[slot] >= alternate[3];
                }
                return -1;
            }
            case 4:
                return ((Shared_ActorView *)player)->ammo[slot] >= 48;
            case 3:
                return ((Shared_ActorView *)player)->ammo[slot] >= 25;
            }
        }
        if (((Shared_ActorView *)player)->weapon.gear == 1) {
            switch (weapon) {
            default: {
                s16 *primary = ((s16 *)(((WeaponInfo *)((void *)(g_weaponInfoByType[weapon])))->weaponClass));
#line 1660
                if (primary != 0) {
                    return ((Shared_ActorView *)player)->ammo[slot] >= primary[3];
                }
                return -1;
            }
            case 4:
                return ((Shared_ActorView *)player)->ammo[slot] >= 5;
            case 3:
                return ((Shared_ActorView *)player)->ammo[slot] >= 3;
            }
        }
    }
    return -1;
}


/* 8021CD70_10.CPP */
/* Adds ammunition to a player's weapon slot: computes the slot's cap as Player_IsAmmoPickupBelowCapacity does (zero for
   no slot, the character's cap unless option g_gameControllerMode is 1, otherwise g_baseAmmoCapacities's cap plus the
   profile bonus from g_localPlayerProfiles unless the flag at 0x1450 is set), and when the slot has room it
   selects weapon 1, 5 or 4 at 0xCC0 for slots 0, 1 and 2 if the slot was empty and ammunition is
   added, then adds the amount clamped to the cap. Returns whether the slot had room. Adapted from
   Player_IsAmmoPickupBelowCapacity with the count read once into an int and the weapon selection as a switch. */

extern void *Pickup_FindAmmoEntry(s32);

s32 Player_AddAmmo(void *player, s32 slot, s32 amount) {
    s16 *count;
    s32 cap;
    s32 room;
    s32 total;
    s32 have;

    count = (&((Shared_ActorView *)(player))->ammo[0] + slot);
    if (slot == -1) {
        cap = 0;
    } else if (g_gameSettings.controllerMode != 1) {
        cap = (((Desc *)(((Shared_ActorView *)(player))->model)))->caps[slot];
#line 1698
    } else {
        cap = g_baseAmmoCapacities[slot];
        if (((Shared_ActorView *)(player))->remote == 0) {
            if (slot == 0) {
                cap += g_localPlayerProfiles[((Shared_ActorView *)(player))->mode].bonus0;
            } else if (slot == 1) {
                cap += g_localPlayerProfiles[((Shared_ActorView *)(player))->mode].bonus1;
            } else if (slot == 2) {
                cap += g_localPlayerProfiles[((Shared_ActorView *)(player))->mode].bonus2;
            }
        }
    }
    have = *count;
    room = have < cap;
    if (room) {
        if (have == 0 && amount > 0) {
            switch (slot) {
            case 0:
                ((Shared_ActorView *)(player))->strokes.word.unk_0x0CC0 = 1;
                break;
            case 1:
                ((Shared_ActorView *)(player))->strokes.word.unk_0x0CC0 = 5;
                break;
            case 2:
                ((Shared_ActorView *)(player))->strokes.word.unk_0x0CC0 = 4;
                break;
            }
        }
        total = (s16) (*count += amount);
        if (total > cap) {
            total = cap;
        }
        *count = total;
    }
    return room;
}

/* Returns whether a player can take more ammunition for a pickup: looks up the pickup's weapon slot
   through Pickup_FindAmmoEntry, takes the cap as zero for no slot, the character's cap at 0x108 when option
   g_gameControllerMode is not 1, or otherwise g_baseAmmoCapacities's cap raised, unless the flag at 0x1450 is set, by the
   player profile's bonus byte for slots 0, 1 and 2 in g_localPlayerProfiles, and compares the slot's count at
   0x5F4 against it. */

s32 Player_IsAmmoPickupBelowCapacity(void *context, s32 pickupType) {
    void *pickup;
    s32 slot;
    s16 *count;
    s32 cap;
    s32 base;

    pickup = Pickup_FindAmmoEntry(pickupType);
    if (pickup == 0) {
        return 0;
    }
    slot = ((AmmoPickupDefinition *)(pickup))->slot;
    count = (&((Shared_ActorView *)(context))->ammo[0] + slot);
    if (slot == -1) {
        cap = 0;
    } else {
        if (g_gameSettings.controllerMode != 1) {
            base = (((Desc *)(((Shared_ActorView *)(context))->model)))->caps[slot];
#line 1759
        } else {
            base = g_baseAmmoCapacities[slot];
            if (((Shared_ActorView *)(context))->remote == 0) {
                if (slot == 0) {
                    base += g_localPlayerProfiles[((Shared_ActorView *)(context))->mode].bonus0;
                } else if (slot == 1) {
                    base += g_localPlayerProfiles[((Shared_ActorView *)(context))->mode].bonus1;
                } else if (slot == 2) {
                    base += g_localPlayerProfiles[((Shared_ActorView *)(context))->mode].bonus2;
                }
            }
        }
        cap = base;
    }
    return *count < cap;
}

/* Starts a player's ducking states from input: with button 0x1000 held and the player not already
   down (states 9 to 0xC or 0x26) it enters state 0xC, or while being hit (states 0x13 to 0x15) keeps
   the button latched at 0x38 instead; otherwise, when not being hit, holding direction bits 0x2000
   without 0x3, on the ground or descending no faster than g_playerGroundMovementSpeedLimits[1] and not already down, it
   enters state 0xA. Returns whether a state was entered. */


s32 Player_TryEnterHitReactionState(void *player, void *bodyActor) {
    s16 state;
    s32 hit;

    if (((LevelActor *)bodyActor)->motionState & 0x1000) {
        state = ((Shared_ActorView *)(player))->action;
        if (state != 11) {
            if (state != 12) {
                if (state != 9) {
                    if (state != 10) {
                        if (state != 38) {
                            if (state == 21 || state == 19 || state == 20) {
                                hit = 1;
                            } else {
                                hit = 0;
                            }
                            if (hit) {
                                ((Shared_ActorView *)(player))->unk_0x0038 |= 0x1000;
                                return 0;
                            }
                            Player_SetPlayerState(player, bodyActor, 12);
                            return 1;
                        }
                    }
                }
            }
        }
    }
    state = ((Shared_ActorView *)(player))->action;
    if (state == 21 || state == 19 || state == 20) {
        hit = 1;
    } else {
        hit = 0;
    }
    if (hit) {
        return 0;
    }
    if ((((LevelActor *)bodyActor)->motionState & 0x2003) != 0x2000) {
        return 0;
    }
    if (!(((LevelActor *)bodyActor)->position1.y <= 0.0f)) {
        return 0;
    }
    if (!(g_playerGroundMovementSpeedLimits[1] < ((LevelActor *)bodyActor)->position1.y)) {
        return 0;
    }
    state = ((Shared_ActorView *)(player))->action;
    if (state == 11) {
        return 0;
    }
    if (state == 12) {
        return 0;
    }
    if (state == 9) {
        return 0;
    }
    if (state == 10) {
        return 0;
    }
    if (state == 38) {
        return 0;
    }
    Player_SetPlayerState(player, bodyActor, 10);
    return 1;
}

s32 Player_TryThrowSelectedActor(void *playerObject, void *positionObject, s32 *unused) {
    ThrowPlayer *player = playerObject;
    ThrowPosition *position = positionObject;
    ThrowActor *actor, *selected;
    s32 kind;
    f32 offset, scale, xSpeed, angle;
    { void *object = ((u8 *)(g_currentActorInstance)); actor = object; }
    if (!(player->flags & 0x8000)) goto invalid;
    if (!actor) return 0;
    selected = ((ThrowActor *)(player->selected));
#line 1859
    if (actor == selected) goto invalid;
    if (actor->category != 1) return 0;
    kind = ((struct ActorDefinitionFlagsView *)(actor->definition))->kind;
#line 1862
    if (kind != 1 || !selected) return 0;
    if (actor->state.active) {
        angle = position->angle;
        offset = g_playerThrowHeightOffset;
        xSpeed = player->speed * R_Sinf(angle + offset);
        scale = g_playerThrowForwardScale;
        actor->vx = xSpeed * scale;
        actor->vy = player->speed * g_playerThrowVerticalSpeedScale;
        actor->vz = player->speed * R_Cosf(position->angle + offset) * scale;
        if (((uintptr_t)(player->effect)))
#line 1872
            Gsky_StartScaledShake(((char *)(player->effect)), g_playerHeavyThrowShakeStrength, 100.0f, g_playerHeavyThrowShakeStrength, g_playerHeavyThrowShakeDuration, kind, position->pos);
#line 1873
        if (selected->state.kind == 46) actor->state.flags |= 0x200;
        actor->state.timer = -1;
        Actor_RequestActorState(actor, &actor->state, 52);
    } else if (((uintptr_t)(player->effect)))
#line 1877
        Gsky_StartScaledShake(((char *)(player->effect)), g_playerLightThrowShakeStrength, 60.0f, g_playerLightThrowShakeStrength, g_playerLightThrowShakeDuration, kind, position->pos);
#line 1878
    return 1;
invalid:
    return 0;
}

/* A turn-rate table (g_playerAirViewAngleParameters and its siblings): yawScale gates and scales stick yaw, yawRate and
   pitchRate are the base smoothing rates, pitchScale scales pitchRate, downScale/upScale scale the
   look-down and look-up stick. */
typedef struct ViewTuning {
    f32 yawScale;
    f32 yawRate;
    f32 pitchRate;
    f32 pitchScale;
    f32 downScale;
    f32 upScale;
} ViewTuning;
/* The ground region record (CROMRegionSet_t): m_wFlags2 bits 0x6000 == 0x2000 mark ground that stops the view
   turning. The cartridge loads the big-endian word at 0x50 (m_DeathHitPoints, m_wFlags2) and masks 0x6000, which
   is m_wFlags2 alone. */
typedef struct SurfaceView {
    u8 pad0[0x52];
    u16 flags2; /* 0x52 m_wFlags2 */
} SurfaceView;
/* Smooths a player's view: the turn and look rates are the tuning table's rates damped by the state
   at 0x7EC and scaled by the profile's yaw and pitch sensitivities (128 = centre); control mode 1
   locks the look rate at 0.5 and mode 0 without the pitch option at 0.8. Unless the body stands on
   a surface that stops turning, the heading eases toward the stick yaw, then the pitch offset eases
   toward the stick pitch (degrees to radians). */
#if !(defined(VERSION_US_REV1))
const float g_playerMovementSpeedConstants[5] = {
    1.0f, 0.833f, 0.917f, 0.833f,
    0.917f,
};
#endif
#if !(defined(VERSION_US_REV1))
const float g_playerHitReactionConstants[1] = {
    -20.48f,
};
#endif
#if !(defined(VERSION_US_REV1))
const float g_playerThrowConstants[7] = {
    3.1415927f, 2e+01f, 3e+01f, 1.0f,
    5e+01f, 1.0f, 3e+01f,
};
#endif
#if defined(VERSION_US_REV1)
const float g_playerMovementSpeedConstantsUsRev1[5] = {
    1.0f, 0.833f, 0.917f, 0.833f,
    0.917f,
};
#endif
#if defined(VERSION_US_REV1)
const float g_playerHitReactionConstantsUsRev1[1] = {
    -20.48f,
};
#endif
#if defined(VERSION_US_REV1)
const float g_playerThrowConstantsUsRev1[7] = {
    3.1415927f, 2e+01f, 3e+01f, 1.0f,
    5e+01f, 1.0f, 3e+01f,
};
#endif
/* The turn the standing state's animation switch sees. A PC mouse player's heading steps once a tick by as much as the hand
   moved, so the raw change crosses the one degree threshold and back on jitter and restarts the turn animation, and the weapon
   rides it. A smoothed, capped rate with hysteresis answers 1, 0 or -1 instead. Every other player keeps the raw change. */
f32 Player_TurnForAnimation(SharedPlayer *player, f32 heading) {
    const struct ControllerProfile *controller = ((const struct ControllerProfile *)(((Shared_ActorView *)player)->controller));
    const int port = Port_LocalControllerPort(controller);
    if (port < 0 || IN_LookCurrentScheme(port) != 2) return heading;
    return (f32)IN_TurnTrackUpdate(IN_TurnTracker(port), heading);
}

void Player_UpdateViewAngles(Player *player, Player *body, ViewTuning *tuning) {
    f32 sens, decay, damp, yawSens, yawValue, yawRate, pitchSens, pitchValue, pitchRate, value, yawDelta;
    f32 input;
    AiProfile *profile;
    SurfaceView *surface;
    if (player->locked != 0 || 0.0f < player->cooldown) return;
    decay = player->state7EC * 0.99f;
    profile = ((AiProfile *)(((Shared_ActorView *)player)->controls));
#line 1950
    if (profile->controlMode == 2) {
        const struct ControllerProfile *controller = ((const struct ControllerProfile *)(((SharedPlayer *)player)->views5E8.view698_36.controller));
        const int port = Port_LocalControllerPort(controller);
        if (port >= 0) {
            const NativeMouseLook angles = IN_LookTakeStep(port);
            if (angles.x != 0.0 && tuning->yawScale != 0.0f) {
                surface = ((SurfaceView *)(InstHdr_FindActorModelEntry(body)));
                if (surface == 0 || (surface->flags2 & 0x6000) != 0x2000)
                    body->heading = (f32)(body->heading + angles.x);
            }
            /* Convert the arena's full-stick limits to radians. The device
               rates are angular deltas and do not use the legacy view gains. */
            const f32 full_pitch = NATIVE_LOOK_STICK_FULL * IN_LOOK_LEGACY_DEGREES_PER_STICK_UNIT * IN_LOOK_RAD_PER_DEGREE_F;
            const f32 low = full_pitch * tuning->downScale;
            const f32 high = full_pitch * tuning->upScale;
            player->pitchOffset = IN_PitchClamp(player->pitchOffset, angles.y, low, high);
            const f32 limit = player->pitchOffset < 0.0f ? -low : high;
            player->pitch = limit > 0.0f ? -player->pitchOffset / limit : 0.0f;
            return;
        }
    }
    sens = (f32)profile->yawSensitivity * 0.0078125f - 1.0f;
    yawSens = sens * 0.5f;
    damp = 1.0f - decay;
    yawValue = damp * tuning->yawRate;
    yawRate = yawSens + 0.875f;
    yawRate *= yawValue;
    sens = (f32)profile->sensitivity * 0.0078125f - 1.0f;
    pitchSens = sens * 0.4f;
    pitchValue = damp * tuning->pitchRate * tuning->pitchScale;
    pitchRate = pitchSens + 0.6f;
    pitchRate *= pitchValue;
    if (profile->controlMode != 0) {
        if (profile->controlMode == 1) pitchRate = 0.5f;
    } else if (profile->pitchMode == 0) pitchRate = 0.8f;
    surface = ((void *)(InstHdr_FindActorModelEntry(body)));
    if (surface == 0 || (surface->flags2 & 0x6000) != 0x2000) {
        if (tuning->yawScale != 0.0f) {
            yawDelta = player->steer;
            yawDelta *= 80.0f;
            yawDelta = yawDelta * tuning->yawScale;
            yawDelta = yawDelta * 0.017453294f;
            Graphu64_EaseValueToward(&body->heading, body->heading + yawDelta, yawRate);
        }
    }
    input = -player->pitch * 80.0f;
    if (input < 0.0f) value = input * -0.71619713f * tuning->downScale;
    else value = input * 0.71619713f * tuning->upScale;
    value = value * 0.017453294f;
    Graphu64_EaseValueToward(&player->pitchOffset, value, pitchRate);
}

/* 8021CD70_11.CPP */
/* Updates player forward, strafe and impulse velocities, accumulates movement and plays the impulse sound. */


extern void Graphu64_AddVec3(CVector3 *,CVector3 *,CVector3 *),Graphu64_ScaleVector(CVector3 *,CVector3 *,f32);

void Player_UpdateGroundThrustAndBoost(SharedPlayer *player, PlayerBodyPositionYawView *body, SharedMovement *movementProfile) {
    CVector3 motion;
    f32 forwardSpeed;
    f32 updatedForwardSpeed;
    f32 boostCooldown;
    f32 forwardSpeedLimit;
    f32 unusedBoostFloat1;
    f32 forwardMotionX;
    f32 strafeSpeed;
    f32 unusedFloat;
    f32 unusedBoostFloat2;
    f32 strafeSpeedLimit;
    f32 unusedBoostFloat3;
    f32 unusedFloat1;
    f32 unusedBoostFloat4;
    f32 unusedBoostFloat5;
    f32 forwardBoostSpeed;
    f32 unusedBoostFloat6;
    f32 unusedBoostFloat7;
    f32 unusedBoostFloat8;
    f32 strafeSpeedMagnitude;
    s32 boostButtons;
    s32 unusedBoostStatus;
    s32 boostApplied;
    s32 boostReady;
    CVector3 *movementOutput;

    if (Cinema_IsSequenceActive() == 0) {
        boostApplied = 0;
        if (player->views5E8.view11B8_137.frozen == 0) {
            boostCooldown = ((Shared_ActorView *)player)->boostCooldown;
            boostReady = 1;
            if (!(boostCooldown <= 0.0f)) {
                boostReady = 0;
                ((Shared_ActorView *)player)->boostCooldown = (f32) (boostCooldown - (&g_frameElapsedTime)[0]);
            }
            forwardSpeed=((Shared_ActorView *)player)->forwardSpeed; forwardSpeedLimit=movementProfile->speedLimit;
            if (forwardSpeed < 0.0f ? forwardSpeedLimit < -forwardSpeed : forwardSpeedLimit < forwardSpeed) {
                ((Shared_ActorView *)player)->forwardSpeed=Graphu64_DecayToZero(((Shared_ActorView *)player)->forwardSpeed,movementProfile->speedDecay*0.5f);
            } else if(((Shared_ActorView *)player)->forwardInput != 0.0f && ((Shared_ActorView *)player)->unk_0x07E8 != 2) {
                ((Shared_ActorView *)player)->forwardSpeed=Graphu64_IntegrateBoundedValue(((Shared_ActorView *)player)->forwardSpeed,((Shared_ActorView *)player)->forwardInput*movementProfile->acceleration,(((Shared_ActorView *)player)->forwardInput<0.0f?-((Shared_ActorView *)player)->forwardInput:((Shared_ActorView *)player)->forwardInput)*movementProfile->speedLimit);
            } else {
                ((Shared_ActorView *)player)->forwardSpeed=Graphu64_DecayToZero(((Shared_ActorView *)player)->forwardSpeed,movementProfile->speedDecay);
            }
            forwardMotionX = ((Shared_ActorView *)player)->forwardSpeed * R_Sinf(body->yaw + 3.1415927f);
            motion.y = 0;
            motion.x = forwardMotionX;
            motion.z = ((Shared_ActorView *)player)->forwardSpeed * R_Cosf(body->yaw + 3.1415927f);
            strafeSpeed=((Shared_ActorView *)player)->lateralSpeed; strafeSpeedLimit=movementProfile->strafeLimitOrBoostDecay;
            if (strafeSpeed < 0.0f ? strafeSpeedLimit < -strafeSpeed : strafeSpeedLimit < strafeSpeed) {
                ((Shared_ActorView *)player)->lateralSpeed=Graphu64_DecayToZero(((Shared_ActorView *)player)->lateralSpeed,movementProfile->strafeDecayOrLiftAcceleration*0.5f);
            } else if(((Shared_ActorView *)player)->lateralInput != 0.0f) {
                ((Shared_ActorView *)player)->lateralSpeed=Graphu64_IntegrateBoundedValue(((Shared_ActorView *)player)->lateralSpeed,((Shared_ActorView *)player)->lateralInput*movementProfile->strafeAccelerationOrBoostSpeed,(((Shared_ActorView *)player)->lateralInput<0.0f?-((Shared_ActorView *)player)->lateralInput:((Shared_ActorView *)player)->lateralInput)*movementProfile->strafeLimitOrBoostDecay);
            } else {
                ((Shared_ActorView *)player)->lateralSpeed=Graphu64_DecayToZero(((Shared_ActorView *)player)->lateralSpeed,movementProfile->strafeDecayOrLiftAcceleration);
            }
            motion.x += ((Shared_ActorView *)player)->lateralSpeed * R_Sinf(body->yaw - 1.5707964f);
            motion.z += ((Shared_ActorView *)player)->lateralSpeed * R_Cosf(body->yaw - 1.5707964f);
            strafeSpeedMagnitude = ((Shared_ActorView *)player)->lateralSpeed;
            if (strafeSpeedMagnitude < 0.0f) {
                strafeSpeedMagnitude = -strafeSpeedMagnitude;
            }
            updatedForwardSpeed = ((Shared_ActorView *)player)->forwardSpeed;
            if (updatedForwardSpeed < 0.0f) {
                if (-updatedForwardSpeed < strafeSpeedMagnitude) {
                    goto block_35;
                }
                goto block_36;
            }
            if (updatedForwardSpeed < strafeSpeedMagnitude) {
block_35:
                Graphu64_ClampMotionLength(&motion,movementProfile->strafeLimitOrBoostDecay);
            } else {
block_36:
                Graphu64_ClampMotionLength(&motion,movementProfile->speedLimit);
            }
            if (boostReady != 0) {
                boostButtons = player->views5E8.view6B0_46.actionFlags;
                if (boostButtons & 8) {
                    forwardBoostSpeed = movementProfile->boostSpeedOrLiftLimit;
                    boostApplied = 1;
                } else if (boostButtons & 4) {
                    forwardBoostSpeed = -movementProfile->boostSpeedOrLiftLimit * 0.5f;
                    boostApplied = 1;
                } else {
                    goto block_42;
                }
            } else {
block_42:
                forwardBoostSpeed = Graphu64_DecayToZero(((Shared_ActorView *)player)->forwardBoostSpeed, movementProfile->boostDecayOrLiftImpulse);
            }
            ((Shared_ActorView *)player)->forwardBoostSpeed = forwardBoostSpeed;
            motion.x += ((Shared_ActorView *)player)->forwardBoostSpeed * R_Sinf(body->yaw + 3.1415927f);
            motion.z += ((Shared_ActorView *)player)->forwardBoostSpeed * R_Cosf(body->yaw + 3.1415927f);
            if (boostReady && (player->views5E8.view6B8_49.input & 1)) {
                ((Shared_ActorView *)player)->boostStrength = movementProfile->boostSpeedOrLiftLimit;
                ((Shared_ActorView *)player)->boostStrength *= 0.75f;
                boostApplied=1;
            } else if (boostReady && (player->views5E8.view6B8_49.input & 2)) {
                ((Shared_ActorView *)player)->boostStrength = -movementProfile->boostSpeedOrLiftLimit*0.75f;
                boostApplied=1;
            } else {
                ((Shared_ActorView *)player)->boostStrength=Graphu64_DecayToZero(((Shared_ActorView *)player)->boostStrength,movementProfile->boostDecayOrLiftImpulse*0.75f);
            }
            motion.x += ((Shared_ActorView *)player)->boostStrength * R_Sinf(body->yaw - 1.5707964f);
            motion.z += ((Shared_ActorView *)player)->boostStrength * R_Cosf(body->yaw - 1.5707964f);
            Graphu64_ScaleVector(&motion, &motion, ((Shared_ActorView *)player)->movementTimeScale);
            movementOutput = &((Shared_ActorView *)player)->movementPosition.x;
            Graphu64_AddVec3(movementOutput, movementOutput, &motion);
            if (boostApplied != 0) {
                ((Shared_ActorView *)player)->boostCooldown = (f32) (((Shared_ActorView *)player)->boostCooldown + 7.5f);
                SoundElement_PlaySoundAtPosition(movementProfile->boostSoundId, body->position, 0, -1);
            }
        }
    }
}

/* 8021CD70_12.CPP */
/* Updates flying-player thrust and impulses, transforms movement into world space and applies descent and roll. */


extern CQuatern Gobjinst_BuildActorAimQuaternion(PlayerBodyMotionView *);
extern void Graphu64_AddVec3(CVector3 *,CVector3 *,CVector3 *),Graphu64_EaseValueToward(f32 *,f32,f32);
void Player_UpdateFlyingThrustAndBoost(SharedPlayer *player, PlayerBodyMotionView *body, SharedMovement *movementProfile) {
    CVector3 v18,v28,v38,v48,v58;
    MatrixF rotationMatrix;
    CQuatern bodyRotation;
    f32 forwardSpeed;
    f32 upwardSpeedLimit;
    f32 verticalSpeed;
    f32 boostCooldown;
    f32 forwardSpeedLimit;
    f32 unusedBoostFloat1;
    f32 strafeSpeed;
    f32 unusedFloat2;
    f32 unusedBoostFloat2;
    f32 strafeSpeedLimit;
    f32 unusedBoostFloat3;
    f32 unusedBoostFloat4;
    f32 unusedBoostFloat5;
    f32 forwardBoostSpeed;
    f32 unusedBoostFloat6;
    f32 unusedBoostFloat7;
    f32 unusedBoostFloat8;
    f32 unusedFloat3;
    s32 boostButtons;
    s32 unusedBoostStatus;
    s32 boostReady;
    s32 boostApplied;

    boostApplied = 0;
    boostCooldown = ((Shared_ActorView *)player)->boostCooldown;
    boostReady = 1;
    if (!(boostCooldown <= 0.0f)) {
        boostReady = 0;
        ((Shared_ActorView *)player)->boostCooldown = (f32) (boostCooldown - (&g_frameElapsedTime)[0]);
    }
    forwardSpeed=((Shared_ActorView *)player)->forwardSpeed; forwardSpeedLimit=movementProfile->speedLimit;
    if (forwardSpeed<0.0f ? forwardSpeedLimit < -forwardSpeed : forwardSpeedLimit < forwardSpeed) {
        ((Shared_ActorView *)player)->forwardSpeed=Graphu64_DecayToZero(((Shared_ActorView *)player)->forwardSpeed,movementProfile->speedDecay*0.5f);
    } else if(((Shared_ActorView *)player)->forwardInput != 0.0f) {
        ((Shared_ActorView *)player)->forwardSpeed=Graphu64_IntegrateBoundedValue(((Shared_ActorView *)player)->forwardSpeed,((Shared_ActorView *)player)->forwardInput*movementProfile->acceleration,(((Shared_ActorView *)player)->forwardInput<0.0f?-((Shared_ActorView *)player)->forwardInput:((Shared_ActorView *)player)->forwardInput)*movementProfile->speedLimit);
    } else {
        ((Shared_ActorView *)player)->forwardSpeed=Graphu64_DecayToZero(((Shared_ActorView *)player)->forwardSpeed,movementProfile->speedDecay);
    }
    strafeSpeed=((Shared_ActorView *)player)->lateralSpeed; strafeSpeedLimit=movementProfile->speedLimit;
    if (strafeSpeed<0.0f ? strafeSpeedLimit < -strafeSpeed : strafeSpeedLimit < strafeSpeed) {
        ((Shared_ActorView *)player)->lateralSpeed=Graphu64_DecayToZero(((Shared_ActorView *)player)->lateralSpeed,movementProfile->speedDecay*0.5f);
    } else if(((Shared_ActorView *)player)->lateralInput != 0.0f) {
        ((Shared_ActorView *)player)->lateralSpeed=Graphu64_IntegrateBoundedValue(((Shared_ActorView *)player)->lateralSpeed,((Shared_ActorView *)player)->lateralInput*movementProfile->acceleration,(((Shared_ActorView *)player)->lateralInput<0.0f?-((Shared_ActorView *)player)->lateralInput:((Shared_ActorView *)player)->lateralInput)*movementProfile->speedLimit*0.75f);
    } else {
        ((Shared_ActorView *)player)->lateralSpeed=Graphu64_DecayToZero(((Shared_ActorView *)player)->lateralSpeed,movementProfile->speedDecay);
    }
    if (boostReady != 0) {
        boostButtons = player->views5E8.view6B0_46.actionFlags;
        if (boostButtons & 8) {
            forwardBoostSpeed = movementProfile->strafeAccelerationOrBoostSpeed;
            boostApplied = 1;
        } else if (boostButtons & 4) {
            forwardBoostSpeed = -movementProfile->strafeAccelerationOrBoostSpeed * 0.5f;
            boostApplied = 1;
        } else {
            goto block_31;
        }
    } else {
block_31:
        forwardBoostSpeed = Graphu64_DecayToZero(((Shared_ActorView *)player)->forwardBoostSpeed, movementProfile->strafeLimitOrBoostDecay);
    }
    ((Shared_ActorView *)player)->forwardBoostSpeed = forwardBoostSpeed;
    if (boostReady && (player->views5E8.view6B8_49.input & 1)) {
        ((Shared_ActorView *)player)->boostStrength=movementProfile->strafeAccelerationOrBoostSpeed;
        ((Shared_ActorView *)player)->boostStrength*=0.75f;
        boostApplied=1;
    } else if (boostReady && (player->views5E8.view6B8_49.input & 2)) {
        ((Shared_ActorView *)player)->boostStrength=-movementProfile->strafeAccelerationOrBoostSpeed*0.75f;
        boostApplied=1;
    } else {
        ((Shared_ActorView *)player)->boostStrength=Graphu64_DecayToZero(((Shared_ActorView *)player)->boostStrength,movementProfile->strafeLimitOrBoostDecay*0.75f);
    }
    if ((boostReady != 0) && (player->views5E8.view6B0_46.actionFlags & 0x10)) {
        boostApplied = 1;
        body->verticalSpeed = (f32) (body->verticalSpeed + movementProfile->boostDecayOrLiftImpulse);
    }
    if (((Shared_ActorView *)player)->actionFlags & 0x10) {
        verticalSpeed = body->verticalSpeed;
        upwardSpeedLimit = movementProfile->boostSpeedOrLiftLimit;
        if (verticalSpeed < upwardSpeedLimit) {
            body->verticalSpeed = Graphu64_IntegrateBoundedValue(verticalSpeed, movementProfile->strafeDecayOrLiftAcceleration, upwardSpeedLimit);
        }
    }
    v18.x = 0.0f;
    v18.y = 0;
    v18.z = ((Shared_ActorView *)player)->forwardSpeed + ((Shared_ActorView *)player)->forwardBoostSpeed;
    v28.x = ((Shared_ActorView *)player)->lateralSpeed + ((Shared_ActorView *)player)->boostStrength;
    v28.y = 0;
    v28.z = 0;
    bodyRotation = Gobjinst_BuildActorAimQuaternion(body);
    MatrixFromQuaternion(&bodyRotation, &rotationMatrix);
    Graphu64_TransformPoint(&rotationMatrix, &v18, &v38);
    Graphu64_TransformPoint(&rotationMatrix, &v28, &v48);
    ((Shared_ActorView *)player)->movementPosition.x = (f32) (((Shared_ActorView *)player)->movementPosition.x + ((v38.x + v48.x) * ((Shared_ActorView *)player)->movementTimeScale));
    ((Shared_ActorView *)player)->movementPosition.y = (f32) (((Shared_ActorView *)player)->movementPosition.y + ((v38.y + v48.y) * ((Shared_ActorView *)player)->movementTimeScale));
    player->views5E8.view6F0_66.movementZ = (f32) (player->views5E8.view6F0_66.movementZ + ((v38.z + v48.z) * ((Shared_ActorView *)player)->movementTimeScale));
    if (body->verticalSpeed < 0.0f) {
        Graphu64_AddVec3(&v58, &v38, &v48);
        body->verticalSpeed = (f32) (body->verticalSpeed - (((RibbonClockNode *)(((struct ActionState *)((Shared_ActorView *)player)->animationStateTable)[((Shared_ActorView *)player)->action].flags))->time * (R_Sqrtf((v58.x * v58.x) + (v58.y * v58.y) + (v58.z * v58.z)) / (movementProfile->speedLimit * 4.0f)) * ((Shared_ActorView *)player)->movementTimeScale));
#line 2232
    }
    Graphu64_EaseValueToward(&((Shared_ActorView *)player)->unk_0x072C, ((((Shared_ActorView *)player)->lateralSpeed * 1.8f) + (player->views5E8.view69C_39.stick * 16.0f)) * 0.01745329424738884f, 0.04f);
    if (boostApplied != 0) {
        ((Shared_ActorView *)player)->boostCooldown = (f32) (((Shared_ActorView *)player)->boostCooldown + 7.5f);
        SoundElement_PlaySoundAtPosition(movementProfile->boostSoundId, body->position, 0, -1);
    }
}

/* 8021CD70_13.CPP */
/* Settles a player's weapon sway and applies its walking bob unless the player is recoiling at 0x11D8:
   eases the kick angles at 0x72C and 0x728 and the three sway angles at 0x730 to 0x738 back to rest,
   caps the bob speed at 0x75C and bob strength at 0x758 and decays both, clearing them once the
   strength falls below 0.06, then advances the bob phase from the stride at 0x658 and eases the
   weapon height at 0x740 (from the model's height at 0xF4 or a default) and its side and forward
   offsets at 0x73C and 0x744 along the camera's heading. */

void Player_UpdateWeaponSwayAndBob(SharedPlayer *player, ActorYawView *camera) {
    f32 step;
    f32 phase;
    f32 height;
    f32 rate;
    f32 amount;

    if (!(player->views5E8.view11D8_148.recoil > 0.0f)) {
        Graphu64_EaseValueToward(&((Shared_ActorView *)player)->unk_0x072C, 0.0f, 0.25f);
        Graphu64_EaseValueToward(&((Shared_ActorView *)player)->kickYaw, 0.0f, 0.5f);
        step = 0.08726647496f;
        ((Shared_ActorView *)player)->sway[0] = Graphu64_DecayToZero(((Shared_ActorView *)player)->sway[0], step);
        ((Shared_ActorView *)player)->sway[1] = Graphu64_DecayToZero(((Shared_ActorView *)player)->sway[1], step);
        ((Shared_ActorView *)player)->sway[2] = Graphu64_DecayToZero(((Shared_ActorView *)player)->sway[2], step);
        if (21.0f < ((Shared_ActorView *)player)->bobSpeed) {
            ((Shared_ActorView *)player)->bobSpeed = 21.0f;
        }
        if (0.1f < ((Shared_ActorView *)player)->bobStrength) {
            ((Shared_ActorView *)player)->bobStrength = 0.1f;
        }
        ((Shared_ActorView *)player)->bobSpeed = Graphu64_DecayToZero(((Shared_ActorView *)player)->bobSpeed, 0.11666667f);
        ((Shared_ActorView *)player)->bobStrength = Graphu64_DecayToZero(((Shared_ActorView *)player)->bobStrength, 0.00055555557f);
        if (((Shared_ActorView *)player)->bobStrength < 0.06f) {
            ((Shared_ActorView *)player)->bobSpeed = ((Shared_ActorView *)player)->bobStrength = 0.0f;
        }
        phase = ((Shared_ActorView *)player)->actionTimer * ((Shared_ActorView *)player)->bobSpeed * 0.017453294f;
        if (((uintptr_t)(player->views18.view18_2.model))!= 0) {
#line 2275
            height = ((struct Model *)(player->views18.view18_2.model))->height * 0.9f;
#line 2276
        } else {
            height = 82.94399261f;
        }
        rate = 0.5f;
        Graphu64_EaseValueToward(&((Shared_ActorView *)player)->baseHeight, height + ((Shared_ActorView *)player)->bobStrength * (R_Sinf(phase) * 10.24f), rate);
        amount = ((Shared_ActorView *)player)->bobStrength * (R_Cosf(phase) * 8.192f);
        Graphu64_EaseValueToward(&((Shared_ActorView *)player)->sideOffset, -R_Sinf(camera->yaw + 3.1415927f) * amount, rate);
        Graphu64_EaseValueToward(&((Shared_ActorView *)player)->forwardOffset, -R_Cosf(camera->yaw + 3.1415927f) * amount, rate);
    }
}

/* 8021CD70_14.CPP */
/* Starts the effect at offset 0x740 of an object through Graphu64_EaseValueToward at half intensity, with a
   level taken from the owner at offset 0x18 scaled by g_playerOwnerHeightEffectTuning[0], or g_playerOwnerHeightEffectTuning[1] without an
   owner. */

void Player_EaseOwnerHeightEffect(struct EffectOwnerObject *object) {
    f32 level;

    if (((uintptr_t)(object->owner))!= 0) {
#line 2296
        level = ((struct ModelBlend *)(object->owner))->height * g_playerOwnerHeightEffectTuning[0];
#line 2297
    } else {
        level = g_playerOwnerHeightEffectTuning[1];
    }
    Graphu64_EaseValueToward(&object->effect740, level, 0.5f);
}

/* 800C78B4.CPP */


/* 800C78C4.CPP */

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/playerBodyMovementPoolUsRev1.c */
#endif

/* 800C7938.CPP */


/* 800C794C.CPP */

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/playerHitReactionPoolUsRev1.c */
#endif

/* 800C7950.CPP */


/* 800C7A38.CPP */
#if !(defined(VERSION_US_REV1))
const float g_playerOwnerHeightEffectConstants[2] = {
    0.9f, 82.94399f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/playerOwnerHeightEffectPoolUsRev1.c */
const float g_playerOwnerHeightEffectConstantsUsRev1[2] = {
    0.9f, 82.94399f,
};
#endif
#if defined(__has_include)
#endif
/* end of guest layout checks */
