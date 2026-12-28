#include "PORT/PLAYER_COMMAND.H"
#include "PORT/PLAYER_EYE.H"
#include <stdio.h>
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "PORT/HUMAN_SEAT.H"
#include <stdlib.h>
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "ui/screens/pause_ids.h"
#include "PORT/GAME_AUDIO.H"
#include <math.h>
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "PORT/DEATH_STAGE.H"
#include "PORT/FLYOVER.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/LEVEL_PADS.H"
#include "PORT/LEVEL_TOUR.H"
#include "ui/hud.h"
#include "CAMERA/CAMERA_VIEW.H"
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
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/HUD_VIEW.H"
#include "PORT/SPLIT_TEXT_SCALE.H"
#include "PORT/TRIAL_FALLS.H"
#include "COMMON/MATH_HELPERS.H"
#include "stddef.h"
#include "COMMON/HOST_LIBC.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "RENDER/PLAYER_SPAWN_PLACEMENT.H"
#include "TYPES.H"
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
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MOTION_STEP.H"
#include "CAMERA/COLLISION_SWEEP_VIEWS.H"
#include "include_asm.h"
#include "WEAPONS/WEAPON_RACK.H"
extern f32 g_playerGroundMovementSpeedLimits[];
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/LOADOUT.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/ENTRYRECATE.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "COMMON/PLAYERPROFILES.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "AI/PLAYER_DRAWTINTEDPLAYER.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "PORT/HUD_ANCHOR.H"
#include "input/in_look.h"
#include "input/in_look_host.h"
#include "PORT/MOUSE_LOOK.H"

extern s32 Player_TryEnterHitReactionState(void *, void *);
extern s32 Player_TryThrowSelectedActor(void *, void *, s32 *);

#include "COMMON/RESOURCELOADSTATE.H"

/* 8021CD70_7.CPP */
/* Draws a player's HUD for one frame unless the game state is 8 or 11: ticks the HUD animations,
   draws the health counter and its hurt flash (four corner sprites in an environment colour that
   fades with the flash), the lives or trial counter, the score counter with its animated icon and
   the ticker of fading player names, the second counter (count rule) or the squad score, the
   power-up icon and status sprite, the zoom gauge, the ammo pips for weapon 12, and finally the
   team and squad overlays. */

extern int use_hd_weapon_models(int player_weapon_class_mode);
extern int use_hd_actor_weapon_models(int computer, int player_weapon_class_mode);
void TeamSelect_DrawWeaponWheelSprites(void *, void *, void *);
void TeamSelect_DrawTeamWheelSprites(void *, void *, void *);
void Playerai_DrawAnimatedSprite(Shared_Effect *, void *);
void Playerai_DrawAimHud(SharedPlayer *, GameplayCamera *);
void Playerai_DrawAmmoCounters(SharedPlayer *, GameplayCamera *);
void Playerai_DrawHudSprite1FC(SharedPlayer *, GameplayCamera *);
void Playerai_DrawHudSprite201(SharedPlayer *, GameplayCamera *);
s32 Particle_CountOwnerListOneEffects(void *, SharedPlayer *);
void *Scene_StartWorldEffect(void *, s32, s32, s32);
void ItemMenu_DrawEntries(void *, SharedPlayer *);
void OnScreen_UpdateMoverScript(void *);
void Player_DrawFragTagAssignmentIcon(const void *);

f32 Menu_MeasureLine(char *, f32, f32);
static inline CGameStatus *hudRules(void) {
    return &g_gameSettings.counters;
}
static void draw_flash(GameplayCamera *view, u32 tint) {
    int k;
    const char *seat_cvar = hud_corners_cvar(Camera_PlayerOf(view));
    if (seat_cvar == 0) {
        G_Fatal("the seat of a HUD view has no r_hudCorners cvar");
    }
    const int corners = hud_corners_on(G_OptionInt("r_hudCorners"), G_OptionInt(seat_cvar));
    for (k = 0; k < 4; ++k) {
        const float dx = g_hudFlashCornerOffsets[0][k];
        const HudCorner corner = hud_flash_corner(((GameplayCamera *)view)->viewLeft, ((GameplayCamera *)view)->viewTop, ((GameplayCamera *)view)->viewWidth, ((GameplayCamera *)view)->viewHeight,
                                                  g_hudReferenceViewportWidth, g_hudReferenceViewportHeight,
                                                  dx, g_hudFlashCornerOffsets[1][k], corners);
        HUD_ANCHOR_BEGIN(HUD_ANCHOR_FLASH_FROM_CENTRE(dx),
                         HUD_ANCHOR_FLASH_ROW(g_hudFlashCornerOffsets[1][k], corners));
        OnScreen_DrawFlashCorner(k, &corner, tint);
        HUD_ANCHOR_END();
    }
}

void Player_DrawHeadsUpDisplay(SharedPlayer *player, GameplayCamera *view) {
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
    s32 score;
    s32 frames;
    s16 **res;
    s32 indent;
    f32 left;
    f32 top;
    f32 w;
    f32 width;
    s32 level;
    f32 across;
    HudScorePlace place;
    const HudCounterView area = Hud_ViewOf(view);
    if ((g_gameSession.simFrozen != 0 || g_gameSession.matchPaused != 0) && !PauseShowsHud(UI_ScreenTop(UI_LAYER_MENU))) {
        return;
    }
    if (G_DeathStageOn()) {
        return;
    }
    /* The monkey assignment icon the round update queued for this view (see PLAYER_UPDATEFRAGTAGSELECTION.c). */
    Player_DrawFragTagAssignmentIcon(view);
    if (g_gameSettings.state != 11 && g_gameSettings.state != 8) {
        OnScreen_UpdateMoverScript(&((SharedPlayer *)player)->hudMovers[0]);
        OnScreen_UpdateMoverScript(&((SharedPlayer *)player)->hudMovers[1]);
        OnScreen_UpdateMoverScript(&((SharedPlayer *)player)->hudMovers[2]);
        OnScreen_UpdateMoverScript(&((SharedPlayer *)player)->hudMovers[3]);
        OnScreen_UpdateMoverScript(&((SharedPlayer *)player)->hudMovers[4].active);
        OnScreen_UpdateMoverScript(&((SharedPlayer *)player)->hudMovers[5]);
        OnScreen_UpdateMoverScript(&((SharedPlayer *)player)->hudMovers[9].active);
        OnScreen_UpdateMoverScript(&((SharedPlayer *)player)->hudMovers[10].active);
        OnScreen_UpdateMoverScript(&((SharedPlayer *)player)->hudMovers[11].active);
        Playerai_DrawAimHud(player, view);
        if (((GameplayCamera *)view)->bobSuppressed == 0) {
            Playerai_DrawAnimatedSprite(&((SharedPlayer *)player)->effect, view);
        }
        if (!((g_gameSession.simFrozen != 0 || g_gameSession.matchPaused != 0) && UI_ScreenTop(UI_LAYER_MENU) >= 0)) {
        TeamSelect_DrawWeaponWheelSprites(&((SharedPlayer *)player)->weaponWheel, view, player);
        TeamSelect_DrawTeamWheelSprites(&((SharedPlayer *)player)->teamWheel, view, player);
        }
        ItemMenu_DrawEntries(&((SharedPlayer *)player)->toggleMenu, player);
        sx = ((GameplayCamera *)view)->viewWidth / (f32) g_hudReferenceViewportWidth;
        sy = ((GameplayCamera *)view)->viewHeight / (f32) g_hudReferenceViewportHeight;
        sx = sy = SplitText_Uniform(sx, sy);
        scaleX = scaleY = sy * (f32)g_hudReferenceViewportHeight / 240.0f;
        if (hudRules()->state == 0) {
            Playerai_DrawAmmoCounters(player, view);
        }
        n = (((SharedPlayer *)player)->health + 0xFF) >> 8;
        x = Hud_CounterLeft(area.left, ((SharedPlayer *)player)->hudMovers[3].x - 3.0f, scaleX, area.square);
        y = ((SharedPlayer *)player)->hudMovers[3].y * scaleY + ((GameplayCamera *)view)->viewTop + ((GameplayCamera *)view)->viewHeight;
        if (hudRules()->state == 0) { HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT, HUD_ANCHOR_BOTTOM);
            OnScreen_DrawSpriteNumber(n, x, y - scaleY * 4.0f,scaleX, scaleY, 1, 0, 0, (0xffffff00u | (u8)(g_gameSettings.hudFade))); HUD_ANCHOR_END();
        }
        n = ((SharedPlayer *)player)->health;
        if (n != ((SharedPlayer *)player)->hudMovers[12].handle) {
            if (n < ((SharedPlayer *)player)->hudMovers[12].handle) {
                ((SharedPlayer *)player)->hudMovers[12].fade += ((((SharedPlayer *)player)->hudMovers[12].handle - n) >> 8) * 5;
                if (n == 0) {
                    ((SharedPlayer *)player)->hudMovers[12].fade = 255.0f;
                }
                if (((SharedPlayer *)player)->hudMovers[12].fade < 50.0f) {
                    ((SharedPlayer *)player)->hudMovers[12].fade = 50.0f;
                }
                if (((SharedPlayer *)player)->hudMovers[12].fade > 255.0f) {
                    ((SharedPlayer *)player)->hudMovers[12].fade = 255.0f;
                }
                ((SharedPlayer *)player)->hudMovers[12].state = 2;
            }
            ((SharedPlayer *)player)->hudMovers[12].handle = n;
        }
        if (((SharedPlayer *)player)->jumpCooldown > 0.0f) {
            fade = ((SharedPlayer *)player)->hudMovers[12].fade;
            if (Game_AuthoredFrameDue()) {
                flashFade = fade - 12.0f;
                fade = (flashFade < 0.0f) ? 0.0f : flashFade;
                ((SharedPlayer *)player)->hudMovers[12].fade = fade;
            }
            draw_flash(view, hud_hurt_tint(((SharedPlayer *)player)->fxFlags & 0x4000, fade));
            ((SharedPlayer *)player)->hudMovers[12].state = 0;
        }
        if (((SharedPlayer *)player)->hudMovers[12].state == 2) {
            fade2 = ((SharedPlayer *)player)->hudMovers[12].fade;
            if (Game_AuthoredFrameDue()) {
                flashFade2 = fade2 - 12.0f;
                fade2 = (flashFade2 < 0.0f) ? 0.0f : flashFade2;
                ((SharedPlayer *)player)->hudMovers[12].fade = fade2;
            }
            if (fade2 > 0.0f) {
                draw_flash(view, hud_damage_tint(fade2));
            } else {
                ((SharedPlayer *)player)->hudMovers[12].state = 0;
            }
        }
        scaleX = scaleY = Hud_CounterScale(&area);
        /* Every sprite keeps square pixels, so each offset across takes the same factor as the sprite it places. */
        across = scaleX * area.square;
        if (g_gameSettings.local == 0) {
            n = ((SharedPlayer *)player)->runType;
            if (((SharedPlayer *)player)->hudMovers[4].handle != n) {
                OnScreen_StartMoverScript(&((SharedPlayer *)player)->hudMovers[4].active, &g_hudLivesMoverScript);
                ((SharedPlayer *)player)->hudMovers[4].handle = n;
            }
            if (((SharedPlayer *)player)->hudMovers[4].active != 0 && ((SharedPlayer *)player)->hudMovers[4].state != 0) {
                x = Hud_CounterLeft(area.left, ((SharedPlayer *)player)->hudMovers[4].x, sx, area.square);
                y = ((SharedPlayer *)player)->hudMovers[4].y * sy + ((GameplayCamera *)view)->viewTop; HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT, HUD_ANCHOR_TOP);
                OnScreen_DrawSpriteResource(300, 0, Hud_CounterLeft(x, 18.0f, sx, area.square), y + sy * 28.0f, sx, sy, 1, (0xffffff00u | (u8)(g_gameSettings.hudFade)));
                OnScreen_DrawSpriteResource(502, 0, x, y, sx, sy, 1, (0xffffff00u | (u8)(g_gameSettings.hudFade)));
                OnScreen_DrawSpriteNumber(((SharedPlayer *)player)->runType, Hud_CounterLeft(x, 30.0f, sx, area.square), y + sy * 24.0f, sx, sy, 1, 0, 0, (0xffffff00u | (u8)(g_gameSettings.hudFade))); HUD_ANCHOR_END();
            }
        } else if (Trial_CountsFalls() && Player_IsHumanSeat((SharedPlayer *)player)) {
            n = ((SharedPlayer *)player)->laps - 1;
            if (n < 0) {
                n = 0;
            }
            x = Hud_CounterLeft(area.left, ((SharedPlayer *)player)->hudMovers[4].x, scaleX, area.square);
            y = ((SharedPlayer *)player)->hudMovers[4].y * scaleY + ((GameplayCamera *)view)->viewTop; HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT, HUD_ANCHOR_TOP);
            OnScreen_DrawSpriteNumber(n, x, y + scaleY * 22.0f, scaleX, scaleY, 1, 0, 0, (0xffffff00u | (u8)(((SharedPlayer *)player)->hudMovers[9].fade)));
            OnScreen_DrawSpriteResource(502, 0, x + across * 20.0f, y + scaleY * 16.0f, scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)(((SharedPlayer *)player)->hudMovers[9].fade)));
            if (g_gameSettings.counters.enabled != 0) {
                OnScreen_DrawSpriteResource(515, 0, x + across * 40.0f, y + scaleY * 11.0f, scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)(((SharedPlayer *)player)->hudMovers[9].fade)));
            } HUD_ANCHOR_END();
        }
        if (hudRules()->state == 0 && g_gameSettings.local != 0) {
            if (hudRules()->teams != 0) {
                if (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->rank < sizeof hudRules()->scores / sizeof hudRules()->scores[0]) {
#line 261
                    score = hudRules()->scores[((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->rank];
#line 262
                } else if (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->rank != 0xFF) {
                    /* A mode has more teams than the table has rows, and gives each player the score of its team. */
                    score = ((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->score;
                } else {
                    score = 0;
                }
            } else {
                score = ((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->score;
#line 267
            }
            if (score < -99) {
                score = -99;
            }
            if (((SharedPlayer *)player)->hudMovers[9].handle != score) {
                OnScreen_StartMoverScript(&((SharedPlayer *)player)->hudMovers[9].active, &g_hudScoreMoverScript);
                ((SharedPlayer *)player)->hudMovers[9].handle = score;
                ((SharedPlayer *)player)->scoreFrame = 0;
            }
            if (((SharedPlayer *)player)->hudMovers[9].state == 0) {
                ((SharedPlayer *)player)->hudMovers[9].state = 1;
            }
            ((SharedPlayer *)player)->hudMovers[9].active = 1;
            ((SharedPlayer *)player)->hudMovers[9].fade = 255.0f;
            if (((SharedPlayer *)player)->hudMovers[9].active != 0 && ((SharedPlayer *)player)->hudMovers[9].state != 0) {
                frames = 1;
                if (g_gameSettings.counters.teams != 0) {
                    res = ((void *)(Scene_StartWorldEffect(&g_world, 516, 0, 1)));
                } else {
                    res = ((void *)(Scene_StartWorldEffect(&g_world, 506, 0, 1)));
                }
                if (res != NULL) {
                    s16 *resData = ((s16 *)(*(void **)res));
                    frames = (resData != NULL && *resData > 0) ? *resData : 1;
                    Cache_UnlockResource(0, res);
                }
                place = Hud_ScorePlace(&area, ((SharedPlayer *)player)->hudMovers[9].x, ((SharedPlayer *)player)->hudMovers[9].y);
                x = place.x;
                y = place.y; HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT, HUD_ANCHOR_TOP);
                OnScreen_DrawSpriteNumber(((SharedPlayer *)player)->hudMovers[9].handle, x + across * 48.0f, y + scaleY * 22.0f, scaleX, scaleY, 1, 0, 0, (0xffffff00u | (u8)(((SharedPlayer *)player)->hudMovers[9].fade)));
                if (((SharedPlayer *)player)->hudMovers[9].state < 2) {
                    if (hudRules()->enabled != 0) {
                        OnScreen_DrawSpriteResource(514, 0, x, y + scaleY * 11.0f, scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)(((SharedPlayer *)player)->hudMovers[9].fade)));
                    }
                    if (hudRules()->teams != 0) {
                        OnScreen_DrawSpriteResource(516, 0, x + across * 8.0f, y + scaleY * 16.0f, scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)(((SharedPlayer *)player)->hudMovers[9].fade)));
                    } else {
                        OnScreen_DrawSpriteResource(506, 0, x + across * 8.0f, y + scaleY * 16.0f, scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)(((SharedPlayer *)player)->hudMovers[9].fade)));
                    }
                    ((SharedPlayer *)player)->killHistoryIndex = 0;
                    ((SharedPlayer *)player)->killHistoryTail = 0;
                    for (i = 0; i < 8; i++) {
                        ((((SharedPlayer *)player)->killHistory[i]) = (void *)(0));
#line 312
                        ((SharedPlayer *)player)->killHistoryTimers[i] = 0xFF;
                    }
                } else {
                    if (Game_AuthoredFrameDue() && ++((SharedPlayer *)player)->scoreFrame >= frames * 4) {
                        ((SharedPlayer *)player)->scoreFrame = 0;
                        ((SharedPlayer *)player)->hudMovers[9].state = 1;
                        ((SharedPlayer *)player)->killHistoryIndex = 0;
                        ((SharedPlayer *)player)->killHistoryTail = 0;
                        for (i = 0; i < 8; i++) {
                            ((((SharedPlayer *)player)->killHistory[i]) = (void *)(0));
#line 322
                            ((SharedPlayer *)player)->killHistoryTimers[i] = 0xFF;
                        }
                    }
                    if (hudRules()->enabled != 0) {
                        OnScreen_DrawSpriteResource(514, 0, x, y + scaleY * 11.0f, scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)(((SharedPlayer *)player)->hudMovers[9].fade)));
                    }
                    if (hudRules()->teams != 0) {
                        OnScreen_DrawSpriteResource(516, ((SharedPlayer *)player)->scoreFrame % frames, x + across * 8.0f, y + scaleY * 16.0f,
                                      scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)(((SharedPlayer *)player)->hudMovers[9].fade)));
                    } else {
                        OnScreen_DrawSpriteResource(506, ((SharedPlayer *)player)->scoreFrame % frames, x + across * 8.0f, y + scaleY * 16.0f,
                                      scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)(((SharedPlayer *)player)->hudMovers[9].fade)));
                    }
                    OnScreen_SetupTextRendering();
                    OnScreen_SetTextScale(1.0f, 1.0f);
                    if (g_gameSettings.counters.enabled == 0) {
                        /* Names scroll right to left, each fading out from 0xFF in steps of 6. */
                        const s32 historyHead = ((SharedPlayer *)player)->killHistoryIndex;
                        const PlayerKillHistorySpan historySpan = {historyHead, ((SharedPlayer *)player)->killHistoryTail};
                        const u32 historyCount = Player_KillHistoryCount(historySpan);
                        f32 priorWidth = 0.0f;
                        const char *victimNames[KILL_HISTORY_CAPACITY];
                        for (u32 slot = 0U; slot < KILL_HISTORY_CAPACITY; slot++) {
                            const SharedPlayer *victim = (const SharedPlayer *)((SharedPlayer *)player)->killHistory[slot];
                            victimNames[slot] = victim != NULL ? Fighter_Label((Shared_PlayerSettingsRecord *)(victim->record)) : NULL;
                        }
                        for (u32 historyStep = 0U; historyStep < historyCount; historyStep++) {
                            i = (s32)Player_KillHistorySlot(historyHead, historyStep);
                            if (Player_KillNameShownNewer(victimNames, historyHead, historyStep)) {
                                ((SharedPlayer *)player)->killHistory[i] = NULL;
                            }
                            if (((void *)(((SharedPlayer *)player)->killHistory[i])) != NULL) {
                                if (g_frontendCurrentVideoModeIndex == 0 && g_gameSession.players->active.count == 1) {
                                    nameZoom = 0.75f;
                                    indent = 15;
                                } else {
                                    nameZoom = 1.0f;
                                    indent = 0;
                                }
                                scaleX *= nameZoom;
                                snprintf(text, sizeof text, s_hudPlayerNameFormat, Fighter_Label((Shared_PlayerSettingsRecord *)(((SharedPlayer *)(((SharedPlayer *)player)->killHistory[i]))->record)));
                                Player_CollapseKillSpaces(text);
                                OnScreen_SetTextColors(0, 0, 0, 1, 1, 1);
                                textScale = g_tutorialStatusBars.width * 0.5f * scaleX * OnScreen_GetGlyphWidth();
                                scaleY *= nameZoom;
                                w = Menu_MeasureLine(text, textScale, textScale);
                                ((SharedPlayer *)player)->nameWidths[i] = w;
                                width = w + priorWidth;
                                priorWidth += w + 8.0f;
                                left = Hud_KillNameLeft(x, width, indent, area.square);
                                top = y + 4.0f;
                                Onscrn_DrawTextF(text, left + 2.0f * area.square, (top + 2) + scaleY * 16.0f,
                                              ((SharedPlayer *)player)->killHistoryTimers[i], 0, 0, scaleX * 0.5f, scaleY);
                                if (((SharedPlayer *)(((SharedPlayer *)player)->killHistory[i])) == player) {
                                    OnScreen_SetTextColors(0xFF, 0, 0, 1, 1, 1);
                                } else {
                                    OnScreen_SetTextColors(0xFF, 0xFF, 0xFF, 1, 1, 1);
                                }
                                Onscrn_DrawTextF(text, left, top + scaleY * 16.0f, ((SharedPlayer *)player)->killHistoryTimers[i], 0, 0,
                                              scaleX * 0.5f, scaleY);
                                if (Game_AuthoredFrameDue()) {
                                    ((SharedPlayer *)player)->killHistoryTimers[i] -= 6;
                                }
                                if (((SharedPlayer *)player)->killHistoryTimers[i] < 0) {
                                    ((SharedPlayer *)player)->killHistoryTimers[i] = 0;
                                    ((SharedPlayer *)player)->killHistory[i] = NULL;
                                }
                                scaleX /= nameZoom;
                                scaleY /= nameZoom;
                            }
                        }
                        for (u32 adv = 0U; adv < historyCount; adv++) {
                            const s32 tailSlot = ((SharedPlayer *)player)->killHistoryTail;
                            if (((SharedPlayer *)player)->killHistory[tailSlot] != NULL)
                                break;
                            ((SharedPlayer *)player)->killHistoryTail = Player_KillHistoryNext(tailSlot);
                        }
                    }
                } HUD_ANCHOR_END();
            }
            if (hudRules()->m_bFragTagOn != 0) {
                n = ((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->resultScore;
#line 384
                if (((SharedPlayer *)player)->hudMovers[10].handle != n) {
                    OnScreen_StartMoverScript(&((SharedPlayer *)player)->hudMovers[10].active, &g_hudCountMoverScript);
                    if (((SharedPlayer *)player)->hudMovers[10].handle == -1) {
                        ((SharedPlayer *)player)->hudMovers[10].state = 1;
                    }
                    ((SharedPlayer *)player)->hudMovers[10].handle = n;
                }
                if (((SharedPlayer *)player)->hudMovers[10].state == 0) {
                    ((SharedPlayer *)player)->hudMovers[10].state = 1;
                }
                ((SharedPlayer *)player)->hudMovers[10].active = 1;
                if (((SharedPlayer *)player)->hudMovers[10].state != 0) {
                    n = 1;
                    res = ((void *)(Scene_StartWorldEffect(&g_world, 509, 0, 1)));
                    if (res != NULL) {
                        s16 *resData = ((s16 *)(*(void **)res));
                        if (resData != NULL && *resData > 0) {
                            n = *resData;
                        }
                        Cache_UnlockResource(0, res);
                    }
                    place = Hud_ScorePlace(&area, ((SharedPlayer *)player)->hudMovers[10].x, ((SharedPlayer *)player)->hudMovers[10].y);
                    x = place.x;
                    y = place.y; HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT, HUD_ANCHOR_TOP);
                    OnScreen_DrawSpriteNumber(((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->resultScore, x + across * 48.0f, y + scaleY * 20.0f, scaleX, scaleY, 1,
#line 411
                                  0, 0, (0xffffff00u | (u8)(((SharedPlayer *)player)->hudMovers[9].fade)));
                    if (((SharedPlayer *)player)->hudMovers[10].state < 2) {
                        OnScreen_DrawSpriteResource(509, 0, x + across * 8.0f, y + scaleY * 16.0f, scaleX, scaleY, 1, (0xffffff00u | (u8)(((SharedPlayer *)player)->hudMovers[9].fade)));
                    } else {
                        if (Game_AuthoredFrameDue() && ++((SharedPlayer *)player)->countFrame >= n * 4) {
                            ((SharedPlayer *)player)->countFrame = 0;
                            ((SharedPlayer *)player)->hudMovers[10].state = 1;
                        }
                        OnScreen_DrawSpriteResource(509, ((SharedPlayer *)player)->countFrame % n, x + across * 8.0f, y + scaleY * 16.0f, scaleX,
                                      scaleY, 1, (0xffffff00u | (u8)(((SharedPlayer *)player)->hudMovers[9].fade)));
                    } HUD_ANCHOR_END();
                }
            } else if (hudRules()->m_bCTFOn != 0) {
                if (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->rank < sizeof hudRules()->counts / sizeof hudRules()->counts[0]) {
#line 425
                    score = hudRules()->counts[((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->rank];
#line 426
                } else {
                    score = 0;
                }
                if (((SharedPlayer *)player)->hudMovers[11].handle != score) {
                    OnScreen_StartMoverScript(&((SharedPlayer *)player)->hudMovers[11].active, &g_hudSquadMoverScript);
                    if (((SharedPlayer *)player)->hudMovers[11].handle == -1) {
                        ((SharedPlayer *)player)->hudMovers[11].state = 1;
                    }
                    ((SharedPlayer *)player)->hudMovers[11].handle = score;
                }
                if (((SharedPlayer *)player)->hudMovers[11].state == 0) {
                    ((SharedPlayer *)player)->hudMovers[11].state = 1;
                }
                ((SharedPlayer *)player)->hudMovers[11].active = 1;
                if (((SharedPlayer *)player)->hudMovers[11].state != 0) {
                    frames = 1;
                    res = ((void *)(Scene_StartWorldEffect(&g_world, 513, 0, 1)));
                    if (res != NULL) {
                        s16 *resData = ((s16 *)(*(void **)res));
                        if (resData != NULL && *resData > 0) {
                            frames = *resData;
                        }
                        Cache_UnlockResource(0, res);
                    }
                    place = Hud_ScorePlace(&area, ((SharedPlayer *)player)->hudMovers[11].x, ((SharedPlayer *)player)->hudMovers[11].y);
                    x = place.x;
                    y = place.y; HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT, HUD_ANCHOR_TOP);
                    OnScreen_DrawSpriteNumber(score, x + across * 48.0f, y + scaleY * 20.0f, scaleX, scaleY, 1, 0, 0, (0xffffff00u | (u8)(((SharedPlayer *)player)->hudMovers[9].fade)));
                    if (((SharedPlayer *)player)->hudMovers[11].state < 2) {
                        OnScreen_DrawSpriteResource(513, 0, x + across * 8.0f, y + scaleY * 16.0f, scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)(((SharedPlayer *)player)->hudMovers[9].fade)));
                    } else {
                        if (Game_AuthoredFrameDue() && ++((SharedPlayer *)player)->squadFrame >= frames * 4) {
                            ((SharedPlayer *)player)->squadFrame = 0;
                            ((SharedPlayer *)player)->hudMovers[11].state = 1;
                        }
                        OnScreen_DrawSpriteResource(513, ((SharedPlayer *)player)->squadFrame % frames, x + across * 8.0f, y + scaleY * 16.0f,
                                      scaleX, scaleY * 1.5f, 1, (0xffffff00u | (u8)(((SharedPlayer *)player)->hudMovers[9].fade)));
                    } HUD_ANCHOR_END();
                }
            }
        }
        if (((SharedPlayer *)player)->fxFlags & 0x10000) {
            level = ((SharedPlayer *)player)->fxTime;
            if (level != ((SharedPlayer *)player)->hudMovers[13].handle) {
                ((SharedPlayer *)player)->hudMovers[13].state = 2;
                ((SharedPlayer *)player)->hudMovers[13].handle = level;
            }
            if (((SharedPlayer *)player)->hudMovers[13].state == 2) {
                iconFade = ((SharedPlayer *)player)->fxTime * 5.0f;
                icon = (iconFade > 255.0f) ? 255.0f : iconFade;
                ((SharedPlayer *)player)->hudMovers[13].fade = icon;
                if (icon > 0.0f) {
                    x = ((GameplayCamera *)view)->viewLeft + ((GameplayCamera *)view)->viewWidth * 0.5f;
                    y = ((GameplayCamera *)view)->viewTop + ((GameplayCamera *)view)->viewHeight * 0.5f;
                    OnScreen_DrawSpriteResource(521, 0, x - across * 31.0f, y - scaleY * 32.0f, scaleX, scaleY, 1, (0xffffff00u | (u8)(icon)));
                } else {
                    ((SharedPlayer *)player)->hudMovers[13].state = 0;
                }
            }
        }
        if ((((SharedPlayer *)player)->fxFlags != 0 && ((SharedPlayer *)player)->fxFlags < PLAYER_FX_SLOWMO) || ((SharedPlayer *)player)->pendingTime > 0.0f) {
            level = ((SharedPlayer *)player)->fxTime;
            if (level != ((SharedPlayer *)player)->hudMovers[14].handle || ((SharedPlayer *)player)->pendingTime > 0.0f) {
                ((SharedPlayer *)player)->hudMovers[14].state = 2;
                ((SharedPlayer *)player)->hudMovers[14].handle = level;
            }
            if (((SharedPlayer *)player)->hudMovers[14].state == 2) {
                if (((SharedPlayer *)player)->fxFlags & 0x20) {
                    if (((SharedPlayer *)player)->fxStage == 2) {
                        status = 255.0f - ((SharedPlayer *)player)->fxTime * 1.7f;
                        if (status < 0.0f) {
                            status = 0.0f;
                        }
                        ((SharedPlayer *)player)->hudMovers[14].fade = status;
                    } else if (((SharedPlayer *)player)->fxStage == 3) {
                        ((SharedPlayer *)player)->hudMovers[14].fade = 0.0f;
                    } else {
                        ((SharedPlayer *)player)->hudMovers[14].fade = 255.0f;
                    }
                } else if (((SharedPlayer *)player)->fxTime > 0.0f) {
                    ((SharedPlayer *)player)->hudMovers[14].fade = (((SharedPlayer *)player)->fxTime * 5.0f > 255.0f) ? 255.0f : ((SharedPlayer *)player)->fxTime * 5.0f;
                } else if (((SharedPlayer *)player)->pendingTime > 0.0f) {
                    ((SharedPlayer *)player)->hudMovers[14].fade = 255.0f;
                }
                if (((SharedPlayer *)player)->hudMovers[14].fade > 0.0f) {
                    x = ((GameplayCamera *)view)->viewLeft + ((GameplayCamera *)view)->viewWidth;
                    y = ((GameplayCamera *)view)->viewTop + ((GameplayCamera *)view)->viewHeight; HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT, HUD_ANCHOR_BOTTOM);
                    level = 0;
                    if (((SharedPlayer *)player)->pendingTime > 0.0f) {
                        level = 1;
                    }
                    OnScreen_DrawSpriteResource(524, level, x - across * 70.0f, y - scaleY * 140.0f, scaleX, scaleY, 1, (0xffffff00u | (u8)(((SharedPlayer *)player)->hudMovers[14].fade))); HUD_ANCHOR_END();
                } else {
                    /* Clears the icon state, not the status state. */
                    ((SharedPlayer *)player)->hudMovers[13].state = 0;
                }
            }
        }
        zoom = ((SharedPlayer *)player)->reserve;
        if (zoom < 1.0f) {
            step = (1.0f - g_playerReserveBounds_de[1]) * 0.25f;
            y = ((GameplayCamera *)view)->viewTop + ((GameplayCamera *)view)->viewHeight;
            x = ((GameplayCamera *)view)->viewLeft; HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT, HUD_ANCHOR_BOTTOM);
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
            OnScreen_DrawSpriteResource(523, level, x + across * 10.0f, y - scaleY * 140.0f, scaleX, scaleY, 1, 0xffffffffu); HUD_ANCHOR_END();
        } else if (zoom > 1.0f) {
            stepOut = (g_playerReserveBounds_de[0] - 1.0f) * 0.25f;
            y = ((GameplayCamera *)view)->viewTop + ((GameplayCamera *)view)->viewHeight;
            x = ((GameplayCamera *)view)->viewLeft; HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT, HUD_ANCHOR_BOTTOM);
            if (g_playerReserveBounds_de[0] - stepOut < zoom) {
                level = 3;
            } else if (g_playerReserveBounds_de[0] - (stepOut + stepOut) < zoom) {
                level = 2;
            } else if (g_playerReserveBounds_de[0] - (stepOut + stepOut + stepOut) < zoom) {
                level = 1;
            } else {
                level = 0;
            }
            OnScreen_DrawSpriteResource(522, level, x + across * 10.0f, y - scaleY * 140.0f, scaleX, scaleY, 1, 0xffffffffu); HUD_ANCHOR_END();
        }
        if (((SharedPlayer *)player)->selectedWeapon == 12 && ((LevelActor *)player)->type != g_fragTagModelId) {
            ammo = 3 - Particle_CountOwnerListOneEffects(&g_world.batchSlotPool, player);
            if (((SharedPlayer *)player)->ammo[2] < ammo) {
                ammo = ((SharedPlayer *)player)->ammo[2];
            }
            x = ((GameplayCamera *)view)->viewLeft + ((GameplayCamera *)view)->viewWidth * 0.5f;
            y = ((GameplayCamera *)view)->viewTop + ((GameplayCamera *)view)->viewHeight * 0.5f;
            for (i = 0; i < 3; i++, ammo--) {
                OnScreen_DrawSpriteResource(756, 0, x + g_hudPlayerMarkerHorizontalOffsets[i] * across, y + scaleY * 64.0f, scaleX, scaleY, 1, (0xffffff00u | (u8)(ammo > 0 ? 0xFF : 64)));
            }
        }
        if (hudRules()->state == 0) {
            if (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->fragTagEnabled == 1 && hudRules()->m_bFragTagOn != 0) {
#line 575
                HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT, HUD_ANCHOR_BOTTOM); Playerai_DrawHudSprite1FC(player, view); HUD_ANCHOR_END();
            }
            if (hudRules()->state == 0 && hudRules()->m_bCTFOn != 0 && ((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->fragTagEnabled != 0) {
#line 578
                HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT, HUD_ANCHOR_BOTTOM); Playerai_DrawHudSprite201(player, view); HUD_ANCHOR_END();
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
extern void Playerai_UpdateAimAndLockMarker(SharedPlayer *);

void Player_UpdatePlayerCamera(SharedPlayer *player, LevelActor *body) {
    void *view;
    f32 angle;
    f32 x;
    SharedPlayer *actor = (SharedPlayer *)player;
    LevelActor *model = body;
    Shared_Quad rotation;
    __builtin_memcpy(&rotation, &model->rotation, sizeof rotation);
    view = actor->view;
#line 598
    if (view != 0) {
        if (actor->controlKind == 1) {
            Gsky_SetPlayerViewInputs(view, 0, model->yaw, actor->pitch + actor->sway[0] - actor->viewPitch,
                          actor->kickPitch + actor->sway[1], actor->strideRoll + actor->sway[2],
                          body->position0.x + actor->weaponOffset.x, body->position0.y, body->position0.z + actor->weaponOffset.z,
                          Player_EyeHeight(actor, actor->swim), rotation, model->model, actor->zoomed,
                          3.0f);
        } else if (actor->controlKind == 2) {
            if (actor->inputFlags & 0x200) {
                g_playerDebugThrowHeadingOffset += 0.06981318f;
            } else if (actor->inputFlags & 0x100) {
                g_playerDebugThrowHeadingOffset -= 0.06981318f;
            } else if (actor->inputFlags & 0x800) {
                g_playerDebugThrowDistance -= 4.096f;
            } else if (actor->inputFlags & 0x400) {
                g_playerDebugThrowDistance += 4.096f;
            }
            angle = model->yaw + g_playerDebugThrowHeadingOffset;
            x = body->position0.x + g_playerDebugThrowDistance * sinf(angle);
            Gsky_SetPlayerViewInputs(view, 1, angle, 0.0f, 0.0f, 0.0f, x, body->position0.y + 81.92f,
                          body->position0.z + g_playerDebugThrowDistance * cosf(angle), 0.0f, rotation, model->model,
                          0.0f, 3.0f);
        }
        Camera_UpdateViewProjectionAndEffects(view);
    }
    Playerai_UpdateAimAndLockMarker(player);
}
/* Regenerates a player's health at 0x5E4 toward the cap from Player_GetMaxHealth_Player: under flag 4 at 0x122C it adds frameStep times gFastRegen's rate and mirrors the result to 0x174 and 0x45C, otherwise, while the flag byte at g_gameSettings.local is set, the speed at 0x18's 0x24 meets g_movementHealthRegenerationSpeedThreshold's threshold, the health is nonzero and the word 0x60F past that flag byte does not hold it back, it adds the speed scaled by g_movementHealthRegenerationSpeedScale, frameStep and g_movementHealthRegenerationTuning's rate. */
extern s32 Player_GetMaxHealth(SharedPlayer *p);
void Player_UpdateHealthRegeneration(SharedPlayer *p, f32 frameStep) {
    f32 f0;
    f32 f20;
    f32 cur;
    s32 cap;
    s32 val;
    if ((p->fxFlags & 4) && p->health > 0) {
        cap = Player_GetMaxHealth(p);
        f20 = p->health + frameStep * g_fastHealthRegenerationTuning.second;
        f0 = cap;
        if (!(f0 <= f20)) {
            f0 = f20;
        }
        val = f0;
        p->health = val; p->actor.behavior.health = val; p->weapon.behavior.health = p->health;
        return;
    }
    f20 = ((struct Body *)(p->actor.definition))->speed;
#line 645
    if (g_gameSettings.local == 0) return;
    if (f20 < g_movementHealthRegenerationSpeedThreshold) return;
    cur = p->health;
    if (cur == 0.0f) return;
    if (((Shared_PlayerSettingsRecord *)(p->record))->fragTagEnabled != 0 && g_gameSettings.counters.m_bFragTagOn != 0) return;
#line 650
    f20 = cur + (s32)(f20 * g_movementHealthRegenerationSpeedScale) * (frameStep * g_movementHealthRegenerationTuning.first);
    p->health = RW_MIN_LT(f20, Player_GetMaxHealth(p));
}

/* 8021CD70_8.CPP */


extern void Portal_UpdateActorCurrentNode(void *, void *, f32);
extern void Actor_ApplySupportingPlatformMotion(void *, void *, f32);
extern void TeamSelect_UpdateDraftPanel(void *, void *, int);
extern void Cteamselect_UpdateTeamWheel(void *, void *, void *);
extern void Player_UpdatePlayerEffectLights(void *);
extern void Player_UpdateMovementSpeedFactor(void *actorView, void *bodyActor, PlayerGroundContactView *ground);
extern void Playerai_UpdateReactionReserve(void *, f32);
extern void Playerai_UpdateDelayedDamage(void *, f32);
extern void Playerai_SetInheritedMotionFlags(void *, void *, int, f32);
extern void Playerai_UpdateModelBlend(void *, void *);
extern s32 Playerai_TryEnterMotionFlagState(void *, void *);
extern s32 Playerai_TryEnterBodyFlagState(void *, void *);
struct CCollisionInfo2_t;
extern s32 Unicol_SweepActorMotion(void *, CVector3, CVector3, struct CCollisionInfo2_t *, f32, f32, f32, f32);
extern void GameObject_ApplyMaterialCurrents(void *, void *, void *, s32, f32);
extern void Gobjinst_ReadActorMotionIndex(void *);
extern s32 Gobjinst_ChooseAnimationVariant(void *, s32, s32);
extern void Gobjinst_UpdateActorRootDisplacement(void *, f32);
extern void Gobjinst_UpdateActorGroundRotation(void *, f32);
extern s32 Gobjinst_RequestAnimationKind(void *, s32, s32);

extern f32 InstHdr_GetActorReach(void *);
extern s32 InstHdr_GetActorMotionState(void *);
extern void *InstHdr_FindActorModelEntry(void *);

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
extern void ContPad_PlaceController(void *input, CVector3 position);
extern s32 Cinema_HasSequenceResource(void);
extern s32 Cinema_GetSequenceRequest(void);

/* The states of a player's own movement are the ones below MOVING_STATES. A flyover ends the walk and the jumps. */
enum { STATE_STANDS = 2, STATE_WALKS = 3, STATE_JUMPS = 5, STATE_LEAPS = 8, MOVING_STATES = 16 };
/* The tracks that open the arenas, one for each level. */
enum { ARENA_TRACK_FIRST = 601, ARENA_TRACKS = 36 };

bool Player_FlyoverFlies(void) {
    return Cinema_IsSequenceActive() != 0 || G_LevelTourFlies(nullptr);
}

bool Player_FlyoverHoldsIdle(void) {
    const bool flyover = Player_FlyoverFlies() || Cinema_HasSequenceResource() != 0;
    return flyover && !G_OptionToggle("g_flyoverRun");
}

bool Player_FlyoverRunsInPlace(const SharedPlayer *player) {
    const bool walks = player->zoomed != 2 && player->liftInput != 0.0f;
    const bool asks = walks || player->strafe != 0.0f;
    return asks && Player_FlyoverFlies() && G_OptionToggle("g_flyoverRun");
}

/* Stops a player caught on the move by the flyover. A jump ends where it lands. */
static void settle_for_flyover(SharedPlayer *player, LevelActor *body) {
    const s32 state = (u16)player->actionState;
    if (state >= MOVING_STATES) {
        return;
    }
    player->movementSpeed = player->sideSpeed = 0.0f;
    player->forwardBoostSpeed = player->boostStrength = 0.0f;
    const bool landed = state >= STATE_JUMPS && state <= STATE_LEAPS && InstHdr_GetActorMotionState(body) != 0;
    if (state == STATE_WALKS || landed) {
        Player_SetPlayerState(player, body, STATE_STANDS);
    }
}

/* Stops a player while a flyover holds everyone idle, and tells whether it does. */
static bool hold_for_flyover(SharedPlayer *player, LevelActor *body) {
    const bool holds = Player_FlyoverHoldsIdle();
    if (holds) {
        settle_for_flyover(player, body);
    }
    return holds;
}

/* The still pose of each moving and turning animation. The tag model has one animation in water and one on a wall. */
static const struct {
    s32 moves, stands;
    bool tag_keeps; /* the tag model keeps the moving one */
} k_still[] = {
    {2010, 1, false}, {2011, 1, false}, {2015, 1, false}, {2050, 1, false}, {2060, 1, false}, /* the walks */
    {2900, 1, false}, {2910, 1, false}, /* the turns */
    {2610, 2600, false}, {2615, 2600, false}, /* the walks under a low ceiling */
    {2661, 2660, false}, {2662, 2660, false}, {2663, 2660, false}, {2664, 2660, false}, /* the crouched walks */
    {2210, 20, true}, {2215, 20, true}, /* the strokes */
    {2630, 2620, true}, /* the climbs */
    {24104, 24103, false},
    {24101, 24100, false}, {24102, 24100, false}, {24105, 24100, false}, /* the turns and walks with the weapon of slot 0 */
    {24106, 24100, false}, {24107, 24100, false}, {24108, 24100, false},
};

/* The animation a player shows: its own, or the still pose of it while a flyover holds everyone idle. */
static s32 shown_animation(const SharedPlayer *player) {
    const s32 animation = player->animationId;
    if (!Player_FlyoverHoldsIdle()) {
        return animation;
    }
    const bool tagged = player->actor.type == g_fragTagModelId;
    for (size_t i = 0; i < sizeof k_still / sizeof k_still[0]; i++) {
        if (k_still[i].moves == animation) {
            return tagged && k_still[i].tag_keeps ? animation : k_still[i].stands;
        }
    }
    return animation;
}

/* Tells whether the state of a player takes its step. The window of a track stops all but the falls and deaths. The option
 * lets the moving states of an arena intro go on, or no one would be seen to run in place. */
static bool state_steps(const SharedPlayer *player, bool holdsIdle) {
    const u32 state = (u16)player->actionState;
    if (state < MOVING_STATES && holdsIdle) {
        return false;
    }
    if (Cinema_IsSequenceInWindow() == 0 || state - 22U < 12U) {
        return true;
    }
    const bool intro = (u32)Cinema_GetSequenceRequest() - ARENA_TRACK_FIRST < ARENA_TRACKS;
    return state < MOVING_STATES && intro && G_OptionToggle("g_flyoverRun");
}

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
  LevelActor *entry;
  struct Shared_PickupDef *def;
  CCollisionInfo2_t *collisionInfo;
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
  PlayerStateUpdate *update;
  s32 cur;
  s32 held;
  f32 goal;
  f32 change;
  WeaponRecord *slotInfo;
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
  /* A stun, a power or a death in the middle of the step takes effect in the next one. */
  const f32 frameStep = Player_FrameStep(player, g_frameElapsedTime);
  human = ((SharedPlayer *)player)->controlKind == 2;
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
  Portal_UpdateActorCurrentNode(&g_navigationGraph, player, frameStep);
  if (((SharedPlayer *)player)->computerControlled != 0)
  {
    Nav_UpdateComputerPlayerStatus(((SharedPlayer *)player)->aiController);
#line 833
  }
  if (game->local != 0)
  {
    Cache_SetResourceActivityState(8);
  }
  enable = 0;
  ((player->actor.behavior.animation) = (player));
#line 821
  ((player->weapon.behavior.animation) = (player));
#line 822
  if ((((LevelActor *)player)->motionState & 0x1000) && (game->local == 0))
  {
    enable = (game - 1)->flags == 0;
  }
  if (g_gameSettings.local == 0)
  {
    if ((!((g_playerAlternateActionModifierEnabled != 0) && ((*(Shared_Input *)((SharedPlayer *)player)->tuning).held & 0x20))) && ((*(Shared_Input *)((SharedPlayer *)player)->tuning).pressed & 0x800))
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
    if ((((g_gameSettings.local == 0) && (!((((SharedPlayer *)player)->weaponWheel.m_QuickSelect != 0) && (((SharedPlayer *)player)->weaponWheel.m_Mode != 0)))) && (!((g_playerAlternateActionModifierEnabled != 0) && ((*(Shared_Input *)((SharedPlayer *)player)->tuning).held & 0x20)))) && ((*(Shared_Input *)((SharedPlayer *)player)->tuning).pressed & 0x200))
    {
      slotInfo = Weapon_Info(((SharedPlayer *)player), ((SharedPlayer *)player)->requestedWeapon);
      next770 = slotInfo->fields.alternate;
      next770u = slotInfo->fields.alternate;
      if (next770 != (-1))
      {
        if (player->slots[next770].kind != 0)
        {
          ((SharedPlayer *)player)->requestedWeapon = next770u;
        }
      }
    }
  }
  Player_UpdateHealthRegeneration(player, frameStep);
  Playerai_UpdateDamageTimers(player, frameStep);
  Playerai_UpdateReactionReserve(player, frameStep);
  Playerai_UpdateDelayedDamage(player, frameStep);
  actor->actor.flags &= ~0x20000;
  if (human && (player->jumpCooldown <= 0.0f))
  {
    Gobjinst_UpdateActorRootDisplacement(actor, frameStep);
  }
  if (((u16) ((SharedPlayer *)player)->actionState) >= 2)
  {
    Actor_ApplySupportingPlatformMotion(actor, &actor->actor.behavior.flags, frameStep);
  }
  net = &g_gameSettings.counters;
  if (((net->m_bFragTagOn != 0) && (net->m_FragTagFlipTimer == 0)) && (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->fragTagEnabled == 1))
#line 869
  {
    linkFlags |= 0x2000;
    soundFlags |= 0x400000;
  }
  if ((g_gameSettings.counters.m_bCTFOn != 0) && (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->fragTagEnabled == 1))
#line 874
  {
    linkFlags |= 0x2000;
  }
  if (player->lift > 0.0f)
  {
    f32 left = player->lift - frameStep;
    if (left < 0.0f)
    {
      left = 0.0f;
    }
    player->lift = left;
  }
  if (((SharedPlayer *)player)->shield > 0.0f)
  {
    f32 left = ((SharedPlayer *)player)->shield - frameStep;
    if (left < 0.0f)
    {
      left = 0.0f;
    }
    ((SharedPlayer *)player)->shield = left;
  }
  saved = (*(Shared_Input *)((SharedPlayer *)player)->tuning);
  for (remaining = frameStep; remaining > 0.0f;)
  {
    remaining = 0.0f;
    const bool holdsIdle = hold_for_flyover(player, &actor->actor);
    ((SharedPlayer *)player)->savedActionState = (u16) ((SharedPlayer *)player)->actionState;
    ((SharedPlayer *)player)->savedStateTimer = ((SharedPlayer *)player)->stateTimer;
    model = ((struct Shared_Model *)(actor->actor.model));
#line 902
    Player_UpdateMovementSpeedFactor(player, actor, ((void *)(InstHdr_FindActorModelEntry(actor))));
    if (g_gameSettings.local == 0)
    {
      pos = &player->actor.position0;
      if (((model != 0) && (pos != 0)) && (model->flags & 0x40))
      {
        amount = (f32) ((s32) (Graphu64_GetTrianglePlaneHeight(model, pos->x, pos->z) - Region_GetPolygonHeight(model, pos->x, pos->z)));
        if (amount < 1024.0f)
        {
          G_EffectMix(1.0f - (amount * 0.0009765625f));
          goto rumbled;
        }
      }
      G_EffectMix(0.0f);
      rumbled:
      ;

      ;
      ;
    }
    ((SharedPlayer *)player)->movementTimeScale = frameStep * ((SharedPlayer *)player)->movementRate;
    Playerai_UpdateModelBlend(player, actor);
    ((SharedPlayer *)player)->verticalSpeed = sqrtf((((SharedPlayer *)player)->movementSpeed * ((SharedPlayer *)player)->movementSpeed) + (((SharedPlayer *)player)->sideSpeed * ((SharedPlayer *)player)->sideSpeed));
    ((SharedPlayer *)player)->bobSpeed += ((SharedPlayer *)player)->verticalSpeed * (0.021000001579523087f * Game_StepScale(g_frameElapsedTime));
    ((SharedPlayer *)player)->bobStrength += ((SharedPlayer *)player)->verticalSpeed * (0.00010000000474974513f * Game_StepScale(g_frameElapsedTime));
    ((SharedPlayer *)player)->movementPosition = actor->actor.position0;
    ((SharedPlayer *)player)->stateTime += frameStep;
    ground = InstHdr_GetActorMotionState(actor);
    if (((ground != 0) && (((SharedPlayer *)player)->onGround == 0)) && (((SharedPlayer *)player)->lastVerticalSpeed < (-51.19999694824219f)))
    {
      Gobjinst_ReadActorMotionIndex(actor);
    }
    ((SharedPlayer *)player)->onGround = ground;
    ((SharedPlayer *)player)->lastVerticalSpeed = ((LevelActor *)actor)->position1.y;
    if (((ground == 0) && (((SharedPlayer *)player)->actionState != 15)) && (!(((LevelActor *)actor)->motionState & 0x2000)))
    {
      ((SharedPlayer *)player)->jumpDelay += frameStep;
    }
    else
    {
      ((SharedPlayer *)player)->jumpDelay = 0.0f;
    }
    if ((((u16) ((SharedPlayer *)player)->actionState) >= 2) && (((SharedPlayer *)player)->health != 0))
    {
      f32 target;
      Player_TryEnterHitReactionState(player, actor);
      Playerai_TryEnterMotionFlagState(player, actor);
      if (((Playerai_TryEnterBodyFlagState(player, actor) == 0) && (((SharedPlayer *)player)->kickPitch != 0.0f)) && (!(((LevelActor *)actor)->motionState & 0x100)))
      {
        if (((f32) abs((s32) ((SharedPlayer *)player)->kickPitch)) < 0.7853982448577881f)
        {
          ((LevelActor *)actor)->yaw += ((SharedPlayer *)player)->kickPitch;
        }
        ((SharedPlayer *)player)->kickPitch = 0.0f;
      }
      target = 0.0f;
      if (((Weapon_Info(((SharedPlayer *)player), ((SharedPlayer *)player)->selectedWeapon)->fields.capacity <= 0) || (((SharedPlayer *)player)->zoomed == 0)) || ((g_gameSettings.counters.m_bFragTagOn != 0) && (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->fragTagEnabled != 0)))
#line 959
      {
        effect = &player->effect;
        ((SharedPlayer *)player)->zoomed = 0;
        cur = effect->state;
        if ((cur != 0) && (cur != 3))
        {
          effect->state = 3;
        }
      }
      if ((((SharedPlayer *)player)->health != 0) && (((SharedPlayer *)player)->zoomed != 0))
      {
        target = 0.7f;
        ((SharedPlayer *)player)->zoomed = 1;
      }
      player->targetZoom = target;
      Graphu64_EaseValueToward(&player->smoothedZoom, target, 0.5f, frameStep);
      if ((target == 0.0f) && (player->smoothedZoom < 0.01f))
      {
        player->smoothedZoom = 0.0f;
      }
    }
    if (state_steps(player, holdsIdle))
    {
      update = ((struct ActionState *)((SharedPlayer *)player)->character)[((SharedPlayer *)player)->actionState].update;
#line 984
      if (update != 0)
      {
        update(player, actor, frameStep);
      }
    }
    material = ((void *)(InstHdr_FindActorModelEntry(actor)));
    if (material != 0)
    {
      GameObject_ApplyMaterialCurrents(actor, material, &((SharedPlayer *)player)->movementPosition, 1, frameStep);
      if ((material->flags & 0x4000) && (((SharedPlayer *)player)->health > 0))
      {
        Player_SetPlayerState(player, player, 32);
        Barrel_FillDamagePacket(&scratch.damage, 0, 0x3E700, 25.599998f, 128, 0);
        Playerai_ApplyDamagePacket(player, &player->actor.behavior.flags, &scratch.damage);
      }
      if (material->flags & 0x80000)
      {
        player->effectCountdown -= frameStep;
        if (player->effectCountdown <= 0.0f)
        {
          if (((SharedPlayer *)player)->health > 0)
          {
            Barrel_FillDamagePacket(&scratch.damage, 0, material->sound << 8, 25.599998f, 128, 0);
            Playerai_ApplyDamagePacket(player, &player->actor.behavior.flags, &scratch.damage);
          }
          player->effectCountdown = material->timer;
        }

      }
    }
    held = ((LevelActor *)actor)->motionState & 0xC0000;
    flag = held != 0;
    collisionInfo = ((struct ActionState *)((SharedPlayer *)player)->character)[((SharedPlayer *)player)->actionState].collisionInfo;
#line 1017
    if (((SharedPlayer *)player)->forceCrouch != 0)
#line 1018
    {
      flag = 1;
      if (((SharedPlayer *)player)->actionState != 4)
      {
        Player_SetPlayerState(player, actor, 4);
      }
    }
    goal = 0.0f;
    if (flag)
    {
      goal = 40.96f;
    }
    depth = ((SharedPlayer *)player)->crouch;
    Graphu64_EaseValueToward(&depth, goal, 0.25f, frameStep);
    do
    {
      change = depth - ((SharedPlayer *)player)->crouch;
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
      moved = ((SharedPlayer *)player)->crouch + change;
      change = 40.96f - moved;
      lo = -10.24f;
    }
    while (0);
    ((SharedPlayer *)player)->crouch = moved;
    if ((lo <= change) && (change <= 10.24f))
    {
      collisionInfo->dwFlags |= 0x80;
    }
    else
    {
      collisionInfo->dwFlags &= ~0x80;
    }
    {
      f32 target = 0.0f;
      f32 step;
      if (((u32) (((u16) ((SharedPlayer *)player)->actionState) - 9)) < 4)
      {
        target = 66.56f;
      }
      swim = ((SharedPlayer *)player)->swim;
      Graphu64_EaseValueToward(&swim, target, 0.25f, frameStep);
      step = swim - ((SharedPlayer *)player)->swim;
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
      ((SharedPlayer *)player)->swim += step;
    }
    rise = (((((struct Shared_Body *)(((LevelActor *)player)->definition))->ceiling - ((SharedPlayer *)player)->cameraHeightOffset) - ((SharedPlayer *)player)->crouch) - ((SharedPlayer *)player)->swim) - ((SharedPlayer *)player)->heightDelta;
#line 1090
    if (rise > 0.0f)
    {
      f22 = InstHdr_GetActorReach(actor);
      f21 = Gobjinst_GetActorRadius(actor);
      f20 = Gobjinst_GetActorHeight(actor);
      f0 = InstHdr_GetActorBaseOffset(actor);
      scratch.to.x = actor->actor.position0.x;
      scratch.to.y = actor->actor.position0.y + rise;
      scratch.to.z = actor->actor.position0.z;
      if (Unicol_SweepActorMotion(actor, actor->actor.position0, scratch.to, &g_playerCollisionProbe, f22, f21, f20, f0) != 0)
      {
        floor = ((CollisionResult *)(g_collisionCurrentActor))->point.y - actor->actor.position0.y;
        ((SharedPlayer *)player)->movementPosition.y -= rise - floor;
        rise = floor;
      }
    }
    ((SharedPlayer *)player)->heightDelta += rise;
    Playerai_SetInheritedMotionFlags(player, actor, material != NULL, frameStep);
    if (((SharedPlayer *)player)->powerupCountdown > 0.0f)
    {
      ((SharedPlayer *)player)->powerupCountdown -= frameStep;
      if (((SharedPlayer *)player)->powerupCountdown < 0.0f)
      {
        ((SharedPlayer *)player)->powerupCountdown = 0.0f;
      }
    }
    Player_UpdatePlayerEffectLights(player);
    oldModel = ((struct Shared_Model *)(actor->actor.model));
#line 1118
    prev = actor->actor.position0;
    before = ((void *)(InstHdr_FindActorModelEntry(actor)));
    if (player->runType != 0)
    {
      actor->actor.flags |= 0x10000;
      if (player->jumpCooldown > 0.0f)
      {
        ((SharedPlayer *)player)->movementPosition = player->actor.position0;
      }
      const bool stood = InstHdr_GetActorMotionState(actor) != 0;
      hit = Unicol_MoveActorWithCollision(&actor->actor, player->movementPosition, (u32 *)collisionInfo, frameStep);
      Player_EyeStep(player, actor->actor.position0.y - prev.y, stood, InstHdr_GetActorMotionState(actor) != 0, frameStep);
      actor->actor.flags &= ~0x10000;
    }
    else
    {
      hit = 0;
      Player_EyeStep(player, 0.0f, true, true, frameStep); /* out of lives it stays where it is, and its body settles */
    }
    newModel = ((struct Shared_Model *)(actor->actor.model));
#line 1135
    after = ((void *)(InstHdr_FindActorModelEntry(actor)));
    if (before != after)
    {
      Link_DispatchObjectLinks(oldModel, linkFlags | 2, actor);
      Link_DispatchObjectLinks(newModel, linkFlags | 1, actor);
      if ((after != 0) && (after->flags & 0x80000))
      {
        player->effectCountdown = after->timer;
      }
    }
    Scene_UpdateMovementTriggers(&g_world, actor, &prev, &actor->actor.position0);
    if (hit != 0)
    {
      if ((((u8 *)(g_currentActorInstance.actor)) != 0) && ((*((u8 *)(g_currentActorInstance.actor))) == 1))
      {
        Link_DispatchActorLinks(((u8 *)(g_currentActorInstance.actor)), soundFlags | 2, actor);
      }
      if (((StateFlags *)(g_currentActorInstance.materialHit)) != 0)
      {
        Link_DispatchObjectLinks(((StateFlags *)(g_currentActorInstance.materialHit)), linkFlags | 4, actor);
      }
      Player_TryThrowSelectedActor(player, actor, (s32 *)collisionInfo);
      if ((g_currentActorInstance.kind == 2) && (((u32) (((u16) ((SharedPlayer *)player)->actionState) - 5)) < 2))
      {
        if (((LevelActor *)actor)->position1.y > 0.0f)
        {
          ((LevelActor *)actor)->position1.y = 0.0f;
        }
        ((SharedPlayer *)player)->actionState = 6;
        ((SharedPlayer *)player)->sideSpeed *= 0.001f;
        ((SharedPlayer *)player)->movementSpeed *= 0.001f;
      }
    }
    if ((((u8 *)(g_currentActorInstance.actor)) != 0) && ((*((u8 *)(g_currentActorInstance.actor))) == 3) && !G_DeathStageOn())
    {
      Pickup_TryCollectActor(player, ((u8 *)(g_currentActorInstance.actor)));
    }
    if ((before != 0) && (after != 0))
    {
      if (after->flags & 0x4000000)
      {
        if (after->item != ((SharedPlayer *)player)->currentItem)
        {
          ((SharedPlayer *)player)->currentItem = after->item;
        }
      }
      if (after->flags & 0x8000000)
      {
        ((SharedPlayer *)player)->currentItem = after->item;
        ((SharedPlayer *)player)->pendingItem = after->item;
        g_world.selectionValues[3] = after->item;
      }
    }
    world = &g_world;
    for (i = 0; i < world->count; i++)
    {
      entry = ((LevelActor *)(world->objects[i]));
#line 1193
      if (entry != 0)
      {
        if ((!(((struct Shared_PickupDef *)(entry->definition))->flags & 4)) && ((def = ((struct Shared_PickupDef *)(entry->definition))) != 0))
#line 1196
        {
          diff.x = player->actor.position0.x - entry->position0.x;
          diff.y = player->actor.position0.y - entry->position0.y;
          diff.z = player->actor.position0.z - entry->position0.z;
          if (((f32) ((s32) sqrtf(((diff.x * diff.x) + (diff.y * diff.y)) + (diff.z * diff.z)))) < def->radius)
          {
            if (Scene_FindPlacedObjectsByKey(&g_world, -1, def->item, &found, 1) != 0)
            {
              world->offset.x = player->actor.position0.x - found.pos.x;
              world->offset.y = player->actor.position0.y - found.pos.y;
              world->offset.z = player->actor.position0.z - found.pos.z;
            }
            else
            {
              world->offset = diff;
            }
            G_SoundAt(560, player->actor.position0, -1);
            Player_PlacePlayerAtSpawnPoint(player, def->item, 0, 0);
            break;
          }
        }
      }
    }
    G_LevelPadsTouch(player, &prev);

    (*(Shared_Input *)((SharedPlayer *)player)->tuning).pressed = 0;
    (*(Shared_Input *)((SharedPlayer *)player)->tuning).reservedWord = 0;
    (*(Shared_Input *)((SharedPlayer *)player)->tuning).reservedWord1 = 0;
    (*(Shared_Input *)((SharedPlayer *)player)->tuning).reservedWord2 = 0;
  }

  (*(Shared_Input *)((SharedPlayer *)player)->tuning) = saved;
  player->timeScale = Player_DecayStun(player->timeScale, g_frameElapsedTime);
  under = ((void *)(InstHdr_FindActorModelEntry(actor)));
  if ((under != 0) && (under->flags & 0x4000))
  {
    ((LevelActor *)actor)->position1.y = 0.0f;
  }
  else
    if (actor->actor.position0.y < (g_world.resources.minimumCollisionY - 5120.0f))
  {
    Player_PlacePlayerAtSpawnPoint(player, ((SharedPlayer *)player)->currentItem, 0, 0);
  }
  if (InstHdr_GetActorMotionState(actor) != 0)
  {
    player->previousTargetPosition = actor->actor.position0;
  }
  if (human)
  {
    sound = 102;
    if (g_gameSettings.local != 0)
    {
      if ((g_gameSettings.counters.m_bFragTagOn != 0) && (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->fragTagEnabled != 0))
#line 1268
      {
        sound = g_fragTagModelId;
      }
      else
      {
        sound = g_characterModelIds[((struct Shared_Body *)(((LevelActor *)player)->definition))->kind];
#line 1274
        player->actor.renderPass = ((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->variant;
#line 1275
      }
    }
    player->animationId = shown_animation(player);
    Scene_ChangeInstanceModel(&g_world, player, sound, player->animationId);
    if (player->previousAnimationId != player->animationId)
    {
      if ((Gobjinst_RequestAnimationKind(actor, player->animationId, 0) == 0) && (Cinema_IsSequenceInWindow() != 0))
      {
        Gobjinst_RequestAnimationKind(actor, 7000, 0);
      }
    }
    first = Gobjinst_ChooseAnimationVariant(actor, player->animationId, -1);
    second = Gobjinst_ChooseAnimationVariant(actor, player->animationId, first);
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
    if (actor->actor.currentTrack.blending != 0)
    {
      if (actor->actor.currentTrack.current == low)
      {
        if (Game_AuthoredFrameDue() && Graphu64_RandomFloat(100.0f) < 0.4f)
        {
          Gobjinst_RequestAnimationIndex(actor, flag, 0);
          actor->actor.currentTrack.blending = 0;
        }
      }
      else
      {
        Gobjinst_RequestAnimationIndex(actor, low, 0);
        actor->actor.currentTrack.blending = 0;
      }
    }
  }
  if (!human)
  {
    Gobjinst_UpdateActorGroundRotation(actor, g_frameElapsedTime);
  }
  LevelActor *weaponBody = &((SharedPlayer *)player)->weapon;
  LevelActor *playerBody = (LevelActor *)player;
  weaponBody->position0 = playerBody->position0;
  weaponBody->model = playerBody->model;
  weaponBody->floorHeight = playerBody->floorHeight;
  weaponBody->yaw = playerBody->yaw;
  weaponBody->rotation = playerBody->rotation;
  ((SharedPlayer *)player)->requestedPosition = player->actor.position0;
  if ((g_gameSettings.flags & 8) || ((g_gameSettings.counters.enabled != 0) && (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->controlMode != 0)))
#line 1325
  {
    ((SharedPlayer *)player)->ammo[0] = Player_GetAmmoCapacity(player, 0);
    ((SharedPlayer *)player)->ammo[1] = Player_GetAmmoCapacity(player, 1);
    ((SharedPlayer *)player)->ammo[2] = Player_GetAmmoCapacity(player, 2);
  }
  if (g_gameSettings.flags & 4)
  {
    for (slot = 21; slot >= 0; slot--)
    {
      ((SharedPlayer *)player)->slots[slot].kind = 1;
    }

  }
  if (((uintptr_t)(((SharedPlayer *)player)->view))!= 0)
#line 1339
  {
    ((GameplayCamera *)((SharedPlayer *)player)->view)->monochrome = ((SharedPlayer *)player)->score;
#line 1341
    ((GameplayCamera *)((SharedPlayer *)player)->view)->effectArg = ((SharedPlayer *)player)->forceMarkerCounter;
#line 1342
  }
  if (Game_AuthoredFrameDue() && ((SharedPlayer *)player)->forceMarkerCounter != 0)
  {
    count = ((SharedPlayer *)player)->forceMarkerCounter;
    drain = (count * 2) / 3;
    if (drain < 5)
    {
      drain = 5;
    }
    if (count < drain)
    {
      ((SharedPlayer *)player)->forceMarkerCounter = 0;
    }
    else
    {
      ((SharedPlayer *)player)->forceMarkerCounter = count - drain;
    }
  }
  TeamSelect_UpdateDraftPanel(&((SharedPlayer *)player)->weaponWheel, player, 0);
  Cteamselect_UpdateTeamWheel(&((SharedPlayer *)player)->teamWheel, player, &((SharedPlayer *)player)->weapon.behavior);
  if (((SharedPlayer *)player)->selectedWeapon == 0)
  {
    ((((SharedPlayer *)player)->character) = (g_playerSpecialAnimationTable));
#line 1365
  }
  else
  {
    ((((SharedPlayer *)player)->character) = (g_playerActionStateHandlers));
#line 1369
  }
  ItemMenu_UpdateToggleMenu(&player->toggleMenu, player);
  if (player->jumpCooldown > 0.0f)
  {
    player->jumpCooldown -= g_frameElapsedTime;
    if (player->jumpCooldown <= 0.0f)
    {
      ((LevelActor *)player)->flags |= 0x1000000;
    }
  }
  if (player->timeScaleCountdown > 0.0f)
  {
    player->timeScaleCountdown -= g_frameElapsedTime;
    if (player->timeScaleCountdown <= 0.0f)
    {
      player->timeScaleCountdown = 0.0f;
      player->fxFlags &= ~PLAYER_FX_SLOWMO;
    }
  }
  if (player->glowDuration > 0.0f)
  {
    f32 left = player->glowDuration - g_frameElapsedTime;
    if (!(left >= 0.0f))
    {
      left = 0.0f;
    }
    player->glowDuration = left;
  }
  ContPad_PlaceController(player->tuning, player->actor.position0);
#line 1398
  /* A watched bot is seen from its own view, so it holds the weapon model of a view. */
  if (!Player_IsHumanSeat((SharedPlayer *)player) && (g_gameSettings.counters.transitionActive == 0) &&
      (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->watched == 0))
  {
    offset = use_hd_actor_weapon_models(1, g_gameSession.players->active.count) ? 0 : 23;
  }
  else
  {
    offset = use_hd_weapon_models(g_gameSession.players->active.count) ? 0 : 23;
  }
  {
    SharedPlayer *view = (SharedPlayer *)player;
    WeaponRecord *weapon = Weapon_Info(view, view->selectedWeapon);
    const uintptr_t *states = weapon->states;
    Scene_ChangeInstanceModel(&g_world, &view->weapon,
                                                                weapon->fields.model + offset, (s32)states[4]);
  }
#line 1411
  if (!(((LevelActor *)player)->flags & 0x400))
  {
    player->previousAnimationId = player->animationId;
  }
  if (player->fxFlags & 0x4000)
  {
    if (player->jumpCooldown <= 0.0f)
    {
      player->fxFlags &= ~0x4000;
    }
  }
  if (player->fxFlags & PLAYER_FX_SLOWMO)
  {
    if (player->timeScaleCountdown <= 0.0f)
    {
      player->fxFlags &= ~PLAYER_FX_SLOWMO;
    }
  }
  if ((!(player->fxFlags & 0x10020)) && (player->fxFlags != 0))
  {
    player->fxTime -= g_frameElapsedTime;
    if (player->fxTime <= 0.0f)
    {
      player->fxLevel = 0.0f;
      player->fxStage = -1;
      player->fxTime = 0.0f;
      player->fxSpeed = 0.0f;
      player->fxFlags &= 0xFFFF6000;
    }
    else
    {

      f32 right;
      f32 prior;
      f32 left;
      prior = player->fxLevel;
      right = player->rightAxisValue * Game_StepScale(g_frameElapsedTime);
      left = prior - right;
      if (left < 0.0f)
      {
        left = 0.0f;
      }

      if (((SharedPlayer *)player)->powerupCountdown)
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
    if (player->fxFlags & 0x10000)
  {
    if (Game_AuthoredFrameDue())
    {
      player->fxTime -= 1.0f;
      if (player->fxTime < 0.0f)
      {
        player->fxTime = 0.0f;
      }
      ((SharedPlayer *)player)->ammo[1] -= 1;
      if (((SharedPlayer *)player)->ammo[1] < 0)
      {
        ((SharedPlayer *)player)->ammo[1] = 0;
      }
      if ((((SharedPlayer *)player)->ammo[1] == 0) || (player->fxTime == 0.0f))
      {
        player->fxTime = 0.0f;
        player->fxFlags &= ~0x18400;
      }
    }
  }
  else
    if (player->fxFlags & 0x20)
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
      player->fxTime += player->fxSpeed * Game_StepScale(g_frameElapsedTime);
      if (player->fxTime > 600.0f)
      {
        player->fxStage = -1;
        player->fxTime = 0.0f;
        player->fxFlags &= ~0x20;
      }
    }
  }
}

/* Player_SetPlayerState_PlayerUpdateplayercamera.CPP */
/* Switches a player to a new state unless option g_gameSettings.local is on, Playerai_IsRoundEndState refuses and the
   state is not 0x13 to 0x15: keeps the previous state and timer, clears flag 0x800000, runs the new
   state's entry handler from the player's state table at 0x13B4, loads the state's timer and its
   nonzero parameter at 0x86C, and returns 1 with the counter at 0x658 cleared when the handler left
   the state in place, otherwise 0. */

extern s32 Playerai_IsRoundEndState(void *player);

s32 Player_SetPlayerState(SharedPlayer *player, void *stateContext, s32 state) {
    PlayerStateCallback *enter;
    s32 parameter;

    /* No one starts to walk under a flyover that holds the players idle. Who leaves the water or a jump stands. */
    if (state == STATE_WALKS && Player_FlyoverHoldsIdle()) {
        if (player->actionState == STATE_STANDS) {
            return 0;
        }
        player->movementSpeed = player->sideSpeed = 0.0f;
        state = STATE_STANDS;
    }
    if (g_gameSettings.local != 0 && Playerai_IsRoundEndState(player) != 0 && state != 21 && state != 19 && state != 20) {
        return 0;
    }
    ((SharedPlayer *)player)->previousActionState = ((SharedPlayer *)player)->actionState;
    ((SharedPlayer *)player)->previousTimer = ((SharedPlayer *)player)->stateTimer;
    ((SharedPlayer *)player)->actionState = state;
    player->actor.flags &= ~0x800000;
    enter = ((struct ActionState *)((SharedPlayer *)player)->character)[state].enter;
#line 1554
    if (enter != 0) {
        enter(player, stateContext);
    }
    ((SharedPlayer *)player)->stateTimer = ((struct ActionState *)((SharedPlayer *)player)->character)[((SharedPlayer *)player)->actionState].timing[0];
#line 1558
    parameter = ((struct ActionState *)((SharedPlayer *)player)->character)[((SharedPlayer *)player)->actionState].timing[1];
#line 1559
    if (parameter != 0) {
        player->animationId = parameter;
    }
    if (((SharedPlayer *)player)->actionState == state) {
        ((SharedPlayer *)player)->stateTime = 0;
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

    if ((u16)((SharedPlayer *)actorView)->actionState < 2) {
        ((SharedPlayer *)actorView)->movementRate = g_playerBaseAndEasyMovementFactors[0];
        return;
    }
    ((SharedPlayer *)actorView)->movementRate = (((MovementDescriptor *)((((LevelActor *)bodyActor)->definition))))->speed;
#line 1585
    if (!Player_IsHumanSeat((SharedPlayer *)actorView)) {
        switch (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)actorView)->record))->team) {
#line 1587
        default:
            ((Shared_PlayerSettingsRecord *)(((SharedPlayer *)actorView)->record))->team = 0;
#line 1589
        case 0:
            ((SharedPlayer *)actorView)->movementRate *= g_playerBaseAndEasyMovementFactors[1];
            break;
        case 1:
            ((SharedPlayer *)actorView)->movementRate *= g_playerMediumAndHardMovementFactors[0];
            break;
        case 2:
            break;
        }
        if (((SharedPlayer *)actorView)->computerControlled != 0) {
            switch (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)actorView)->record))->team) {
#line 1600
            default:
                ((Shared_PlayerSettingsRecord *)(((SharedPlayer *)actorView)->record))->team = 0;
#line 1602
            case 0:
                ((SharedPlayer *)actorView)->movementRate *= g_playerMediumAndHardMovementFactors[1];
                break;
            case 1:
                ((SharedPlayer *)actorView)->movementRate *= g_playerGroundMovementSpeedLimits[0];
                break;
            case 2:
                break;
            }
        }
    }
    options = (u8 *)&g_gameSettings;
    if (options[29] != 0) {
        ((SharedPlayer *)actorView)->movementRate *= ((Shared_Game *)options)->speedFactor;
    }
    if (!(((LevelActor *)bodyActor)->motionState & 3) && ground != 0
        && (InstHdr_GetActorMotionState(bodyActor) != 0 || (ground->flags & 0x800))) {
        ((SharedPlayer *)actorView)->movementRate *= ground->speedFactor;
    }
}


/* Check the ammo required by the selected primary or alternate weapon mode. */
s32 Player_HasAmmoForMode(void *object, s32 weaponNumber)
{
    SharedPlayer *player = object;
    s32 weapon = weaponNumber;
    s32 slot;
    WeaponRecord *definition;
    s16 *condition;

    definition = Weapon_Info(player, weapon);
    if (definition == NULL) {
        return 0;
    }
    if (definition->operations != NULL) {
        return definition->operations->armed(player, definition, player->weapon.behavior.fireMode);
    }
    if (((SharedPlayer *)player)->weapon.behavior.fireMode == 1) {
        condition = ((s16 *)(definition->classes.weaponClass));
#line 1636
    } else {
        condition = ((s16 *)(definition->classes.alternateClass));
#line 1638
    }
    slot = condition != 0 ? condition[0] : -1;
    if (slot != -1) {
        if (((SharedPlayer *)player)->weapon.behavior.fireMode == 2) {
            switch (weapon) {
            default: {
                s16 *alternate = ((s16 *)(definition->classes.alternateClass));
#line 1645
                if (alternate != 0) {
                    return ((SharedPlayer *)player)->ammo[slot] >= alternate[3];
                }
                return -1;
            }
            case 4:
                return ((SharedPlayer *)player)->ammo[slot] >= 48;
            case 3:
                return ((SharedPlayer *)player)->ammo[slot] >= 25;
            }
        }
        if (((SharedPlayer *)player)->weapon.behavior.fireMode == 1) {
            switch (weapon) {
            default: {
                s16 *primary = ((s16 *)(definition->classes.weaponClass));
#line 1660
                if (primary != 0) {
                    return ((SharedPlayer *)player)->ammo[slot] >= primary[3];
                }
                return -1;
            }
            case 4:
                return ((SharedPlayer *)player)->ammo[slot] >= 5;
            case 3:
                return ((SharedPlayer *)player)->ammo[slot] >= 3;
            }
        }
    }
    return -1;
}


/* 8021CD70_10.CPP */
/* Adds ammunition of one class to a player, up to Player_GetAmmoCapacity. When the class was empty, bullets, energy and
   explosives select weapon 1, 5 or 4. Returns whether the class had room, which is never for class -1. */

#include "COMMON/PICKUP_DEFINITIONS.H"
#include "WEAPONS/WEAPON_POOLS.H"

s32 Player_AddAmmo(void *player, s32 slot, s32 amount) {
    s16 *count;
    s32 cap;
    s32 room;
    s32 total;
    s32 have;

    if (slot == -1) {
        return 0;
    }
    count = &((SharedPlayer *)(player))->ammo[slot];
    cap = Player_GetAmmoCapacity(player, slot);
    have = *count;
    room = have < cap;
    if (room) {
        if (have == 0 && amount > 0) {
            switch (slot) {
            case 0:
                ((SharedPlayer *)(player))->weaponWheel.m_DisplaySlot = 1;
                break;
            case 1:
                ((SharedPlayer *)(player))->weaponWheel.m_DisplaySlot = 5;
                break;
            case 2:
                ((SharedPlayer *)(player))->weaponWheel.m_DisplaySlot = 4;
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

/* Returns whether a player holds less ammunition of a pickup's class than Player_GetAmmoCapacity, or has room in a pool of a pack
   that the class fills. A pickup that is no ammunition returns 0. */

s32 Player_IsAmmoPickupBelowCapacity(void *context, s32 pickupType) {
    const PickupWeaponRow *pickup = Pickup_FindWeapon(pickupType);

    if (pickup == 0 || pickup->ammoSlot == -1) {
        return 0;
    }
    return ((SharedPlayer *)context)->ammo[pickup->ammoSlot] < Player_GetAmmoCapacity(context, pickup->ammoSlot) ||
           Weapon_PoolsWant(context, pickup->ammoSlot);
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
        state = ((SharedPlayer *)(player))->actionState;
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
                                ((SharedPlayer *)(player))->actor.motionState |= 0x1000;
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
    state = ((SharedPlayer *)(player))->actionState;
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
    state = ((SharedPlayer *)(player))->actionState;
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
    SharedPlayer *player = playerObject;
    SharedPlayer *position = positionObject;
    LevelActor *actor, *selected;
    s32 kind;
    f32 offset, scale, xSpeed, angle;
    { void *object = ((u8 *)(g_currentActorInstance.actor)); actor = object; }
    if (!(player->stateTimer & 0x8000)) goto invalid;
    if (!actor) return 0;
    selected = ((LevelActor *)(player->mount));
#line 1859
    if (actor == selected) goto invalid;
    if (actor->kind != 1) return 0;
    kind = ((struct ActorDefinitionFlagsView *)(actor->definition))->kind;
#line 1862
    if (kind != 1 || !selected) return 0;
    if (actor->behavior.health) {
        angle = position->actor.yaw;
        offset = g_playerThrowHeightOffset;
        xSpeed = player->movementSpeed * sinf(angle + offset);
        scale = g_playerThrowForwardScale;
        actor->position1.x = xSpeed * scale;
        actor->position1.y = player->movementSpeed * g_playerThrowVerticalSpeedScale;
        actor->position1.z = player->movementSpeed * cosf(position->actor.yaw + offset) * scale;
        if (((uintptr_t)(player->view)))
#line 1872
            Gsky_StartScaledShake(player->view, g_playerHeavyThrowShakeStrength, 100.0f, g_playerHeavyThrowShakeStrength, g_playerHeavyThrowShakeDuration, kind, position->actor.position0);
#line 1873
        if (selected->behavior.state == 46) actor->behavior.flags |= 0x200;
        actor->behavior.old_state = -1;
        Actor_RequestActorState(actor, &actor->behavior, 52);
    } else if (((uintptr_t)(player->view)))
#line 1877
        Gsky_StartScaledShake(player->view, g_playerLightThrowShakeStrength, 60.0f, g_playerLightThrowShakeStrength, g_playerLightThrowShakeDuration, kind, position->actor.position0);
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
/* The turn the standing state's animation switch sees: the heading change of the tick as it is. The raw look has no
   smoothing, capped rate or hysteresis between the mouse and the view. */
f32 Player_TurnForAnimation(SharedPlayer *player, f32 heading) {
    (void)player;
    return heading;
}

/* Says how far the tick turned the view of a person or of a watched bot, for the pictures on the way to it. The seat is the one
   the camera gives to Camera_WorldViewSet, which a bot has without a pad. Only the view through the eyes of the player turns
   with these angles. */
static void Player_StepView(const SharedPlayer *player, NativeMouseLook step) {
    if (player->view != nullptr && player->controlKind == 1) {
        IN_LookViewStepSet(Camera_PlayerOf(player->view), step);
    }
}

/* Says whether a look turns the heading of a player: a tuning with no yaw and some bodies hold it. */
static bool Player_ViewYawTurns(LevelActor *body, const ViewTuning *tuning) {
    const struct Shared_Surface *surface = (void *)InstHdr_FindActorModelEntry(body);
    return tuning->yawScale != 0.0f && (surface == 0 || (surface->flags52 & 0x6000) != 0x2000);
}

/* Turns the view by the raw look of the tick, the radians to the right and up that a mouse and a stick staged. */
static void Player_TakeRawLook(SharedPlayer *player, LevelActor *body, const ViewTuning *tuning, double turn, double rise) {
    const bool turns = Player_ViewYawTurns(body, tuning);
    if (turn != 0.0 && turns)
        body->yaw = (f32)(body->yaw + turn);
    /* Convert the arena's full-stick limits to radians. The device
       rates are angular deltas and do not use the legacy view gains. */
    const f32 full_pitch = NATIVE_LOOK_STICK_FULL * IN_LOOK_LEGACY_DEGREES_PER_STICK_UNIT * IN_LOOK_RAD_PER_DEGREE_F;
    const f32 low = full_pitch * tuning->downScale;
    const f32 high = full_pitch * tuning->upScale;
    const int port = Port_LocalControllerPort((const struct ControllerProfile *)player->controller);
    const NativeMouseLook stick = IN_LookStagedStick(port);
    /* The range of the view, not a limit on the mouse: the angle of the counts is added whole. */
    const double want = (double)player->pitch + rise;
    /* Where the mouse alone would leave the view. The last pictures stood there, and the stick turns it on from there. */
    const double moused = fmax((double)low, fmin((double)high, want - stick.y));
    if (want < (double)low)
        player->pitch = low;
    else
        player->pitch = (f32)(want > (double)high ? (double)high : want);
    const f32 limit = player->pitch < 0.0f ? -low : high;
    player->pitchInput = limit > 0.0f ? -player->pitch / limit : 0.0f;
    Player_StepView(player, (NativeMouseLook){turns ? stick.x : 0.0, (double)player->pitch - moused});
    /* The pictures until the next built frame turn on from here, and only as far as the view itself can from any place on
       the way of the stick. */
    if (port >= 0) {
        IN_LookViewTurned(port, (IN_LookRoom){.yaw = turns,
                                              .down = fmin((double)player->pitch, moused) - (double)low,
                                              .up = (double)high - fmax((double)player->pitch, moused)});
    }
}

void Player_UpdateViewAngles(SharedPlayer *player, LevelActor *body, ViewTuning *tuning, f32 frameStep) {
    f32 sens, decay, damp, yawSens, yawValue, yawRate, pitchSens, pitchValue, pitchRate, value, yawDelta;
    f32 input;
    Shared_PlayerSettingsRecord *profile;
    if (player->locked != 0 || 0.0f < player->jumpCooldown) return;
    decay = player->smoothedZoom * 0.99f;
    profile = ((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record));
#line 1950
    double turn = 0.0;
    double rise = 0.0;
    if (Player_CommandTakeLook(player, &turn, &rise)) {
        Player_TakeRawLook(player, body, tuning, turn, rise);
        return;
    }
    const f32 fromYaw = body->yaw;
    const f32 fromPitch = player->pitch;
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
    if (profile->profileMode != 0) {
        if (profile->profileMode == 1) pitchRate = 0.5f;
    } else if (profile->pitchMode == 0) pitchRate = 0.8f;
    if (Player_ViewYawTurns(body, tuning)) {
        yawDelta = player->stick;
        yawDelta *= 80.0f;
        yawDelta = yawDelta * tuning->yawScale;
        yawDelta = yawDelta * 0.017453294f;
        Graphu64_EaseValueToward(&body->yaw, body->yaw + yawDelta, yawRate, frameStep);
    }
    input = -player->pitchInput * 80.0f;
    if (input < 0.0f) value = input * -0.71619713f * tuning->downScale;
    else value = input * 0.71619713f * tuning->upScale;
    value = value * 0.017453294f;
    Graphu64_EaseValueToward(&player->pitch, value, pitchRate, frameStep);
    Player_StepView(player, (NativeMouseLook){(double)body->yaw - (double)fromYaw, (double)player->pitch - (double)fromPitch});
}

/* 8021CD70_11.CPP */
/* Updates player forward, strafe and impulse velocities, accumulates movement and plays the impulse sound. */


extern void Graphu64_AddVec3(CVector3 *,CVector3 *,CVector3 *),Graphu64_ScaleVector(CVector3 *,CVector3 *,f32);

void Player_UpdateGroundThrustAndBoost(SharedPlayer *player, LevelActor *body, Tuning *movementProfile, f32 frameStep) {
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

    if (!Player_FlyoverFlies()) {
        boostApplied = 0;
        if (player->frozen == 0) {
            boostCooldown = ((SharedPlayer *)player)->boostCooldown;
            boostReady = 1;
            if (!(boostCooldown <= 0.0f)) {
                boostReady = 0;
                ((SharedPlayer *)player)->boostCooldown = (f32) (boostCooldown - frameStep);
            }
            forwardSpeed=((SharedPlayer *)player)->movementSpeed; forwardSpeedLimit=movementProfile->speedLimit;
            if (forwardSpeed < 0.0f ? forwardSpeedLimit < -forwardSpeed : forwardSpeedLimit < forwardSpeed) {
                ((SharedPlayer *)player)->movementSpeed=Graphu64_DecayToZero(((SharedPlayer *)player)->movementSpeed,movementProfile->speedDecay*0.5f, frameStep);
            } else if(((SharedPlayer *)player)->liftInput != 0.0f && ((SharedPlayer *)player)->zoomed != 2) {
                ((SharedPlayer *)player)->movementSpeed=Graphu64_IntegrateBoundedValue(((SharedPlayer *)player)->movementSpeed,((SharedPlayer *)player)->liftInput*movementProfile->acceleration,(((SharedPlayer *)player)->liftInput<0.0f?-((SharedPlayer *)player)->liftInput:((SharedPlayer *)player)->liftInput)*movementProfile->speedLimit, frameStep);
            } else {
                ((SharedPlayer *)player)->movementSpeed=Graphu64_DecayToZero(((SharedPlayer *)player)->movementSpeed,movementProfile->speedDecay, frameStep);
            }
            forwardMotionX = ((SharedPlayer *)player)->movementSpeed * sinf(body->yaw + 3.1415927f);
            motion.y = 0;
            motion.x = forwardMotionX;
            motion.z = ((SharedPlayer *)player)->movementSpeed * cosf(body->yaw + 3.1415927f);
            strafeSpeed=((SharedPlayer *)player)->sideSpeed; strafeSpeedLimit=movementProfile->strafeLimitOrBoostDecay;
            if (strafeSpeed < 0.0f ? strafeSpeedLimit < -strafeSpeed : strafeSpeedLimit < strafeSpeed) {
                ((SharedPlayer *)player)->sideSpeed=Graphu64_DecayToZero(((SharedPlayer *)player)->sideSpeed,movementProfile->strafeDecayOrLiftAcceleration*0.5f, frameStep);
            } else if(((SharedPlayer *)player)->strafe != 0.0f) {
                ((SharedPlayer *)player)->sideSpeed=Graphu64_IntegrateBoundedValue(((SharedPlayer *)player)->sideSpeed,((SharedPlayer *)player)->strafe*movementProfile->strafeAccelerationOrBoostSpeed,(((SharedPlayer *)player)->strafe<0.0f?-((SharedPlayer *)player)->strafe:((SharedPlayer *)player)->strafe)*movementProfile->strafeLimitOrBoostDecay, frameStep);
            } else {
                ((SharedPlayer *)player)->sideSpeed=Graphu64_DecayToZero(((SharedPlayer *)player)->sideSpeed,movementProfile->strafeDecayOrLiftAcceleration, frameStep);
            }
            motion.x += ((SharedPlayer *)player)->sideSpeed * sinf(body->yaw - 1.5707964f);
            motion.z += ((SharedPlayer *)player)->sideSpeed * cosf(body->yaw - 1.5707964f);
            strafeSpeedMagnitude = ((SharedPlayer *)player)->sideSpeed;
            if (strafeSpeedMagnitude < 0.0f) {
                strafeSpeedMagnitude = -strafeSpeedMagnitude;
            }
            updatedForwardSpeed = ((SharedPlayer *)player)->movementSpeed;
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
                boostButtons = player->actionFlags;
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
                forwardBoostSpeed = Graphu64_DecayToZero(((SharedPlayer *)player)->forwardBoostSpeed, movementProfile->boostDecayOrLiftImpulse, frameStep);
            }
            ((SharedPlayer *)player)->forwardBoostSpeed = forwardBoostSpeed;
            motion.x += ((SharedPlayer *)player)->forwardBoostSpeed * sinf(body->yaw + 3.1415927f);
            motion.z += ((SharedPlayer *)player)->forwardBoostSpeed * cosf(body->yaw + 3.1415927f);
            if (boostReady && (player->heldInput & 1)) {
                ((SharedPlayer *)player)->boostStrength = movementProfile->boostSpeedOrLiftLimit;
                ((SharedPlayer *)player)->boostStrength *= 0.75f;
                boostApplied=1;
            } else if (boostReady && (player->heldInput & 2)) {
                ((SharedPlayer *)player)->boostStrength = -movementProfile->boostSpeedOrLiftLimit*0.75f;
                boostApplied=1;
            } else {
                ((SharedPlayer *)player)->boostStrength=Graphu64_DecayToZero(((SharedPlayer *)player)->boostStrength,movementProfile->boostDecayOrLiftImpulse*0.75f, frameStep);
            }
            motion.x += ((SharedPlayer *)player)->boostStrength * sinf(body->yaw - 1.5707964f);
            motion.z += ((SharedPlayer *)player)->boostStrength * cosf(body->yaw - 1.5707964f);
            Graphu64_ScaleVector(&motion, &motion, ((SharedPlayer *)player)->movementTimeScale);
            movementOutput = &((SharedPlayer *)player)->movementPosition.x;
            Graphu64_AddVec3(movementOutput, movementOutput, &motion);
            if (boostApplied != 0) {
                ((SharedPlayer *)player)->boostCooldown = (f32) (((SharedPlayer *)player)->boostCooldown + 7.5f);
                G_SoundAt(movementProfile->strokeSound, body->position0, -1);
            }
        }
    }
}

/* 8021CD70_12.CPP */
/* Updates flying-player thrust and impulses, transforms movement into world space and applies descent and roll. */


extern CQuatern Gobjinst_BuildActorAimQuaternion(LevelActor *);
extern void Graphu64_AddVec3(CVector3 *,CVector3 *,CVector3 *),Graphu64_EaseValueToward(f32 *,f32,f32, f32);
void Player_UpdateFlyingThrustAndBoost(SharedPlayer *player, LevelActor *body, Tuning *movementProfile, f32 frameStep) {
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

    if (Player_FlyoverFlies()) {
        return;
    }
    boostApplied = 0;
    boostCooldown = ((SharedPlayer *)player)->boostCooldown;
    boostReady = 1;
    if (!(boostCooldown <= 0.0f)) {
        boostReady = 0;
        ((SharedPlayer *)player)->boostCooldown = (f32) (boostCooldown - frameStep);
    }
    forwardSpeed=((SharedPlayer *)player)->movementSpeed; forwardSpeedLimit=movementProfile->speedLimit;
    if (forwardSpeed<0.0f ? forwardSpeedLimit < -forwardSpeed : forwardSpeedLimit < forwardSpeed) {
        ((SharedPlayer *)player)->movementSpeed=Graphu64_DecayToZero(((SharedPlayer *)player)->movementSpeed,movementProfile->speedDecay*0.5f, frameStep);
    } else if(((SharedPlayer *)player)->liftInput != 0.0f) {
        ((SharedPlayer *)player)->movementSpeed=Graphu64_IntegrateBoundedValue(((SharedPlayer *)player)->movementSpeed,((SharedPlayer *)player)->liftInput*movementProfile->acceleration,(((SharedPlayer *)player)->liftInput<0.0f?-((SharedPlayer *)player)->liftInput:((SharedPlayer *)player)->liftInput)*movementProfile->speedLimit, frameStep);
    } else {
        ((SharedPlayer *)player)->movementSpeed=Graphu64_DecayToZero(((SharedPlayer *)player)->movementSpeed,movementProfile->speedDecay, frameStep);
    }
    strafeSpeed=((SharedPlayer *)player)->sideSpeed; strafeSpeedLimit=movementProfile->speedLimit;
    if (strafeSpeed<0.0f ? strafeSpeedLimit < -strafeSpeed : strafeSpeedLimit < strafeSpeed) {
        ((SharedPlayer *)player)->sideSpeed=Graphu64_DecayToZero(((SharedPlayer *)player)->sideSpeed,movementProfile->speedDecay*0.5f, frameStep);
    } else if(((SharedPlayer *)player)->strafe != 0.0f) {
        ((SharedPlayer *)player)->sideSpeed=Graphu64_IntegrateBoundedValue(((SharedPlayer *)player)->sideSpeed,((SharedPlayer *)player)->strafe*movementProfile->acceleration,(((SharedPlayer *)player)->strafe<0.0f?-((SharedPlayer *)player)->strafe:((SharedPlayer *)player)->strafe)*movementProfile->speedLimit*0.75f, frameStep);
    } else {
        ((SharedPlayer *)player)->sideSpeed=Graphu64_DecayToZero(((SharedPlayer *)player)->sideSpeed,movementProfile->speedDecay, frameStep);
    }
    if (boostReady != 0) {
        boostButtons = player->actionFlags;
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
        forwardBoostSpeed = Graphu64_DecayToZero(((SharedPlayer *)player)->forwardBoostSpeed, movementProfile->strafeLimitOrBoostDecay, frameStep);
    }
    ((SharedPlayer *)player)->forwardBoostSpeed = forwardBoostSpeed;
    if (boostReady && (player->heldInput & 1)) {
        ((SharedPlayer *)player)->boostStrength=movementProfile->strafeAccelerationOrBoostSpeed;
        ((SharedPlayer *)player)->boostStrength*=0.75f;
        boostApplied=1;
    } else if (boostReady && (player->heldInput & 2)) {
        ((SharedPlayer *)player)->boostStrength=-movementProfile->strafeAccelerationOrBoostSpeed*0.75f;
        boostApplied=1;
    } else {
        ((SharedPlayer *)player)->boostStrength=Graphu64_DecayToZero(((SharedPlayer *)player)->boostStrength,movementProfile->strafeLimitOrBoostDecay*0.75f, frameStep);
    }
    if ((boostReady != 0) && (player->actionFlags & 0x10)) {
        boostApplied = 1;
        body->position1.y = (f32) (body->position1.y + movementProfile->boostDecayOrLiftImpulse);
    }
    if (((SharedPlayer *)player)->inputFlags & 0x10) {
        verticalSpeed = body->position1.y;
        upwardSpeedLimit = movementProfile->boostSpeedOrLiftLimit;
        if (verticalSpeed < upwardSpeedLimit) {
            body->position1.y = Graphu64_IntegrateBoundedValue(verticalSpeed, movementProfile->strafeDecayOrLiftAcceleration, upwardSpeedLimit, frameStep);
        }
    }
    v18.x = 0.0f;
    v18.y = 0;
    v18.z = ((SharedPlayer *)player)->movementSpeed + ((SharedPlayer *)player)->forwardBoostSpeed;
    v28.x = ((SharedPlayer *)player)->sideSpeed + ((SharedPlayer *)player)->boostStrength;
    v28.y = 0;
    v28.z = 0;
    bodyRotation = Gobjinst_BuildActorAimQuaternion(body);
    MatrixFromQuaternion(&bodyRotation, &rotationMatrix);
    Graphu64_TransformPoint(&rotationMatrix, &v18, &v38);
    Graphu64_TransformPoint(&rotationMatrix, &v28, &v48);
    ((SharedPlayer *)player)->movementPosition.x = (f32) (((SharedPlayer *)player)->movementPosition.x + ((v38.x + v48.x) * ((SharedPlayer *)player)->movementTimeScale));
    ((SharedPlayer *)player)->movementPosition.y = (f32) (((SharedPlayer *)player)->movementPosition.y + ((v38.y + v48.y) * ((SharedPlayer *)player)->movementTimeScale));
    player->movementPosition.z = (f32) (player->movementPosition.z + ((v38.z + v48.z) * ((SharedPlayer *)player)->movementTimeScale));
    if (body->position1.y < 0.0f) {
        Graphu64_AddVec3(&v58, &v38, &v48);
        body->position1.y = (f32) (body->position1.y - (((struct ActionState *)((SharedPlayer *)player)->character)[((SharedPlayer *)player)->actionState].collisionInfo->GravityAcceleration * (sqrtf((v58.x * v58.x) + (v58.y * v58.y) + (v58.z * v58.z)) / (movementProfile->speedLimit * 4.0f)) * ((SharedPlayer *)player)->movementTimeScale));
    }
    Graphu64_EaseValueToward(&((SharedPlayer *)player)->strideRoll, ((((SharedPlayer *)player)->sideSpeed * 1.8f) + (player->stick * 16.0f)) * 0.01745329424738884f, 0.04f, frameStep);
    if (boostApplied != 0) {
        ((SharedPlayer *)player)->boostCooldown = (f32) (((SharedPlayer *)player)->boostCooldown + 7.5f);
        G_SoundAt(movementProfile->strokeSound, body->position0, -1);
    }
}

/* 8021CD70_13.CPP */
/* Settles a player's weapon sway and applies its walking bob unless the player is recoiling at 0x11D8:
   eases the kick angles at 0x72C and 0x728 and the three sway angles at 0x730 to 0x738 back to rest,
   caps the bob speed at 0x75C and bob strength at 0x758 and decays both, clearing them once the
   strength falls below 0.06, then advances the bob phase from the stride at 0x658 and eases the
   weapon height at 0x740 (from the model's height at 0xF4 or a default) and its side and forward
   offsets at 0x73C and 0x744 along the camera's heading. */

void Player_UpdateWeaponSwayAndBob(SharedPlayer *player, LevelActor *camera, f32 frameStep) {
    f32 step;
    f32 phase;
    f32 height;
    f32 rate;
    f32 amount;

    if (!(player->jumpCooldown > 0.0f)) {
        Graphu64_EaseValueToward(&((SharedPlayer *)player)->strideRoll, 0.0f, 0.25f, frameStep);
        Graphu64_EaseValueToward(&((SharedPlayer *)player)->kickPitch, 0.0f, 0.5f, frameStep);
        step = 0.08726647496f;
        ((SharedPlayer *)player)->sway[0] = Graphu64_DecayToZero(((SharedPlayer *)player)->sway[0], step, frameStep);
        ((SharedPlayer *)player)->sway[1] = Graphu64_DecayToZero(((SharedPlayer *)player)->sway[1], step, frameStep);
        ((SharedPlayer *)player)->sway[2] = Graphu64_DecayToZero(((SharedPlayer *)player)->sway[2], step, frameStep);
        if (21.0f < ((SharedPlayer *)player)->bobSpeed) {
            ((SharedPlayer *)player)->bobSpeed = 21.0f;
        }
        if (0.1f < ((SharedPlayer *)player)->bobStrength) {
            ((SharedPlayer *)player)->bobStrength = 0.1f;
        }
        ((SharedPlayer *)player)->bobSpeed = Graphu64_DecayToZero(((SharedPlayer *)player)->bobSpeed, 0.11666667f, frameStep);
        ((SharedPlayer *)player)->bobStrength = Graphu64_DecayToZero(((SharedPlayer *)player)->bobStrength, 0.00055555557f, frameStep);
        if (((SharedPlayer *)player)->bobStrength < 0.06f) {
            ((SharedPlayer *)player)->bobSpeed = ((SharedPlayer *)player)->bobStrength = 0.0f;
        }
        phase = ((SharedPlayer *)player)->stateTime * ((SharedPlayer *)player)->bobSpeed * 0.017453294f;
        if (((uintptr_t)(player->actor.definition))!= 0) {
#line 2275
            height = ((struct Model *)(player->actor.definition))->height * 0.9f;
#line 2276
        } else {
            height = 82.94399261f;
        }
        rate = 0.5f;
        Graphu64_EaseValueToward(&((SharedPlayer *)player)->weaponOffset.y, height + ((SharedPlayer *)player)->bobStrength * (sinf(phase) * 10.24f), rate, frameStep);
        amount = ((SharedPlayer *)player)->bobStrength * (cosf(phase) * 8.192f);
        Graphu64_EaseValueToward(&((SharedPlayer *)player)->weaponOffset, -sinf(camera->yaw + 3.1415927f) * amount, rate, frameStep);
        Graphu64_EaseValueToward(&((SharedPlayer *)player)->weaponOffset.z, -cosf(camera->yaw + 3.1415927f) * amount, rate, frameStep);
    }
}

/* 8021CD70_14.CPP */
/* Starts the effect at offset 0x740 of an object through Graphu64_EaseValueToward at half intensity, with a
   level taken from the owner at offset 0x18 scaled by g_playerOwnerHeightEffectTuning[0], or g_playerOwnerHeightEffectTuning[1] without an
   owner. */

void Player_EaseOwnerHeightEffect(SharedPlayer *player, f32 frameStep) {
    f32 level;

    if (((uintptr_t)(player->actor.definition))!= 0) {
#line 2296
        level = ((struct ModelBlend *)(player->actor.definition))->height * g_playerOwnerHeightEffectTuning[0];
#line 2297
    } else {
        level = g_playerOwnerHeightEffectTuning[1];
    }
    Graphu64_EaseValueToward(&player->weaponOffset.y, level, 0.5f, frameStep);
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
