#include "PORT/PLAYER_COMMAND.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/PLAYER_EYE.H"
#include "PORT/PLAYER_SIGHT.H"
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
#include "PORT/LEVEL_TOUR.H"
#include "qcommon/com_seat.h"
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
#include "PORT/TRIAL_PARTNER.H"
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
#include "ONSCRN/ONSCREEN_DRAWSPRITETURN.H"
#include "AI/PLAYER_UPDATEPLAYERCAMERA/PLAYER_UPDATEPLAYERCAMERA.H"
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
    char seat_cvar[32];
    if (Com_SeatCvarName("r_hudCorners", Camera_PlayerOf(view), seat_cvar, sizeof seat_cvar) != COM_SEAT_OK) {
        G_Fatal("the seat of a HUD view has no r_hudCorners cvar");
    }
    const int corners = hud_corners_on(G_OptionInt("r_hudCorners"), G_OptionInt(seat_cvar));
    for (k = 0; k < 4; ++k) {
        const float dx = g_hudFlashCornerOffsets[0][k];
        const HudCorner corner = hud_flash_corner(((GameplayCamera *)view)->viewLeft, ((GameplayCamera *)view)->viewTop, ((GameplayCamera *)view)->viewWidth, ((GameplayCamera *)view)->viewHeight,
                                                  (f32)g_hudReferenceViewportWidth, (f32)g_hudReferenceViewportHeight,
                                                  dx, g_hudFlashCornerOffsets[1][k], corners);
        HUD_ANCHOR_BEGIN(HUD_ANCHOR_FLASH_FROM_CENTRE(dx),
                         HUD_ANCHOR_FLASH_ROW(g_hudFlashCornerOffsets[1][k], corners));
        OnScreen_DrawFlashCorner(k, &corner, tint);
        HUD_ANCHOR_END();
    }
}

/* A counter under the kills whose picture turns once when its number changes: the Frag Tag time and the captured flags. */
typedef struct {
    s32 mover;        /* its mover */
    s32 picture;      /* its picture */
    f32 high;         /* how high the picture stands, in its own height */
    s32 *turned;      /* the frames it has turned */
    s32 *moves;       /* the script its mover starts with a new number */
} HudTurningCounter;

/* The images of a picture that turns, one at least. */
static s32 picture_images(s32 picture) {
    struct CacheResourceNode *const res = (void *)Scene_StartWorldEffect(&g_world, picture, 0, 1);
    if (res == NULL) {
        return 1;
    }
    const s16 *const images = *(s16 *const *)(void *)res;
    const s32 count = images != NULL && *images > 0 ? *images : 1;
    Cache_UnlockResource(0, res);
    return count;
}

/* Steps a turning counter to its number and draws it. */
static void draw_turning_counter(SharedPlayer *player, const HudCounterView *area, const HudTurningCounter *counter, s32 number) {
    COverlay *const mover = &player->hudMovers[counter->mover];
    if (mover->handle != number) {
        OnScreen_StartMoverScript(&mover->active, counter->moves);
        if (mover->handle == -1) {
            mover->state = 1;
        }
        mover->handle = number;
    }
    if (mover->state == 0) {
        mover->state = 1;
    }
    mover->active = 1;
    const s32 images = picture_images(counter->picture);
    const u32 tint = 0xffffff00u | (u8)player->hudMovers[9].fade;
    const HudScorePlace place = Hud_ScorePlace(area, mover->x, mover->y);
    const HudSpritePlace picture = {place.x + place.across * 8.0f, place.y + place.scale * 16.0f, place.scale,
                                    place.scale * counter->high};
    HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT, HUD_ANCHOR_TOP);
    OnScreen_DrawSpriteNumber(number, place.x + place.across * 48.0f, place.y + place.scale * 20.0f, place.scale, place.scale, 1, 0, 0, tint);
    if (mover->state < 2) {
        OnScreen_DrawSpriteResource(counter->picture, 0, picture.x, picture.y, picture.scaleX, picture.scaleY, 1, tint);
    } else {
        if (mover->stepped && ++*counter->turned >= images * HUD_TURN_ROUNDS) {
            *counter->turned = 0;
            mover->state = 1;
        }
        OnScreen_DrawSpriteTurn(counter->picture, *counter->turned, images, mover, picture, tint);
    }
    HUD_ANCHOR_END();
}

/* What the parts of one player's HUD draw with. */
typedef struct {
    SharedPlayer *player;
    GameplayCamera *view;
    HudCounterView area;
    f32 sx, sy;         /* the uniform scale of the view */
    f32 scaleX, scaleY; /* the scale of the counters */
    f32 across;         /* an offset across, which takes the factor of the sprite it places */
} HudPass;

static u32 hud_tint(u8 alpha) {
    return 0xffffff00u | alpha;
}

static bool match_holds_still(void) {
    return g_gameSession.simFrozen != 0 || g_gameSession.matchPaused != 0;
}

static bool hud_hidden(void) {
    if (match_holds_still() && !PauseShowsHud(UI_ScreenTop(UI_LAYER_MENU))) {
        return true;
    }
    return G_DeathStageOn();
}

static void step_hud_movers(SharedPlayer *player) {
    static const u8 movers[] = {0, 1, 2, 3, 4, 5, 9, 10, 11};
    for (size_t i = 0; i < sizeof movers / sizeof movers[0]; i++) {
        OnScreen_UpdateMoverScript(&player->hudMovers[movers[i]].active);
    }
}

static void draw_health_number(const HudPass *hud, f32 scaleX, f32 scaleY) {
    const SharedPlayer *const player = hud->player;
    if (hudRules()->state != 0) {
        return;
    }
    const s32 number = (s32)((u32)(player->health + 0xFF) >> 8U);
    const f32 x = Hud_CounterLeft(hud->area.left, player->hudMovers[3].x - 3.0f, scaleX, hud->area.square);
    const f32 y = player->hudMovers[3].y * scaleY + hud->view->viewTop + hud->view->viewHeight;
    HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT, HUD_ANCHOR_BOTTOM);
    OnScreen_DrawSpriteNumber(number, x, y - scaleY * 4.0f, scaleX, scaleY, 1, 0, 0, hud_tint((u8)g_gameSettings.hudFade));
    HUD_ANCHOR_END();
}

/* Starts the damage flash when the health fell since the last picture. */
static void note_damage(SharedPlayer *player) {
    COverlay *const flash = &player->hudMovers[12];
    const s32 health = player->health;
    if (health == flash->handle) {
        return;
    }
    if (health < flash->handle) {
        flash->fade += (f32)((s32)((u32)(flash->handle - health) >> 8U) * 5);
        if (health == 0) {
            flash->fade = 255.0f;
        }
        if (flash->fade < 50.0f) {
            flash->fade = 50.0f;
        }
        if (flash->fade > 255.0f) {
            flash->fade = 255.0f;
        }
        flash->state = 2;
    }
    flash->handle = health;
}

/* Takes the time of the tick off the flash and answers what is left of it. It loses 180 a second. */
static f32 age_flash(COverlay *flash) {
    const f32 faded = flash->fade - 12.0f * Game_StepScale(Game_StepUnits(g_tickSeconds));
    flash->fade = (faded < 0.0f) ? 0.0f : faded;
    return flash->fade;
}

static void draw_damage_flash(const HudPass *hud) {
    SharedPlayer *const player = hud->player;
    COverlay *const flash = &player->hudMovers[12];
    note_damage(player);
    if (player->jumpCooldown > 0.0f) {
        const f32 fade = age_flash(flash);
        draw_flash(hud->view, hud_hurt_tint((s32)(player->fxFlags & 0x4000U), fade));
        flash->state = 0;
    }
    if (flash->state != 2) {
        return;
    }
    const f32 fade = age_flash(flash);
    if (fade > 0.0f) {
        draw_flash(hud->view, hud_damage_tint(fade));
    } else {
        flash->state = 0;
    }
}

static void draw_lives(const HudPass *hud) {
    SharedPlayer *const player = hud->player;
    COverlay *const mover = &player->hudMovers[4];
    const s32 lives = player->runType;
    if (mover->handle != lives) {
        OnScreen_StartMoverScript(&mover->active, g_hudLivesMoverScript);
        mover->handle = lives;
    }
    if (mover->active == 0 || mover->state == 0) {
        return;
    }
    const f32 sx = hud->sx, sy = hud->sy;
    const f32 x = Hud_CounterLeft(hud->area.left, mover->x, sx, hud->area.square);
    const f32 y = mover->y * sy + hud->view->viewTop;
    const u32 tint = hud_tint((u8)g_gameSettings.hudFade);
    HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT, HUD_ANCHOR_TOP);
    OnScreen_DrawSpriteResource(300, 0, Hud_CounterLeft(x, 18.0f, sx, hud->area.square), y + sy * 28.0f, sx, sy, 1, tint);
    OnScreen_DrawSpriteResource(502, 0, x, y, sx, sy, 1, tint);
    OnScreen_DrawSpriteNumber(player->runType, Hud_CounterLeft(x, 30.0f, sx, hud->area.square), y + sy * 24.0f, sx, sy, 1, 0, 0, tint);
    HUD_ANCHOR_END();
}

static void draw_trial_falls(const HudPass *hud, const SharedPlayer *holder) {
    const SharedPlayer *const player = hud->player;
    s32 falls = holder->laps - 1;
    if (falls < 0) {
        falls = 0;
    }
    const f32 scaleX = hud->scaleX, scaleY = hud->scaleY;
    const f32 x = Hud_CounterLeft(hud->area.left, player->hudMovers[4].x, scaleX, hud->area.square);
    const f32 y = player->hudMovers[4].y * scaleY + hud->view->viewTop;
    const u32 tint = hud_tint((u8)player->hudMovers[9].fade);
    HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT, HUD_ANCHOR_TOP);
    OnScreen_DrawSpriteNumber(falls, x, y + scaleY * 22.0f, scaleX, scaleY, 1, 0, 0, tint);
    OnScreen_DrawSpriteResource(502, 0, x + hud->across * 20.0f, y + scaleY * 16.0f, scaleX, scaleY * 1.5f, 1, tint);
    if (g_gameSettings.counters.enabled != 0) {
        OnScreen_DrawSpriteResource(515, 0, x + hud->across * 40.0f, y + scaleY * 11.0f, scaleX, scaleY * 1.5f, 1, tint);
    }
    HUD_ANCHOR_END();
}

/* The score a player is shown in a shared match, no lower than the counter can print. */
static s32 shown_score(const SharedPlayer *player) {
    const Shared_PlayerSettingsRecord *const record = (const void *)player->record;
    s32 score = 0;
    if (hudRules()->teams == 0) {
        score = Seat_SideFrags(player->record);
    } else if (record->rank < sizeof hudRules()->scores / sizeof hudRules()->scores[0]) {
        score = hudRules()->scores[record->rank];
    } else if (record->rank != 0xFF) {
        /* A mode has more teams than the table has rows, and gives each player the score of its team. */
        score = record->score;
    }
    return score < -99 ? -99 : score;
}

static void clear_kill_history(SharedPlayer *player) {
    player->killHistoryIndex = 0;
    player->killHistoryTail = 0;
    for (s32 i = 0; i < 8; i++) {
        player->killHistory[i] = 0;
        player->killHistoryTimers[i] = 0xFF;
    }
}

/* Draws the name of one victim in the ticker, left of the names before it, and fades it. */
static void draw_kill_name(const HudPass *hud, s32 slot, f32 x, f32 y, f32 *priorWidth) {
    SharedPlayer *const player = hud->player;
    char text[sizeof "LORD OF THE DEAD"]; /* the longest name of the cartridge */
    f32 nameZoom = 1.0f;
    s32 indent = 0;
    if (g_frontendCurrentVideoModeIndex == 0 && g_gameSession.players->active.count == 1) {
        nameZoom = 0.75f;
        indent = 15;
    }
    const f32 scaleX = hud->scaleX * nameZoom;
    const f32 scaleY = hud->scaleY * nameZoom;
    if (snprintf(text, sizeof text, "%s", Fighter_Label((Shared_PlayerSettingsRecord *)(player->killHistory[slot]->record))) < 0) {
        text[0] = '\0';
    }
    Player_CollapseKillSpaces(text);
    OnScreen_SetTextColors(0, 0, 0, 1, 1, 1);
    const f32 textScale = g_tutorialStatusBars.width * 0.5f * scaleX * OnScreen_GetGlyphWidth();
    const f32 width = Menu_MeasureLine(text, textScale, textScale);
    player->nameWidths[slot] = width;
    const f32 newer = *priorWidth;
    const f32 reach = width + newer;
    *priorWidth += width + 8.0f;
    const f32 left = Hud_KillNameLeft(x, reach, (f32)indent, hud->area.square);
    const f32 top = y + 4.0f;
    if (Hud_KillNameShown(left, hud->area.left, newer)) {
        Onscrn_DrawTextF(text, left + 2.0f * hud->area.square, (top + 2) + scaleY * 16.0f, player->killHistoryTimers[slot], 0, 0,
                         scaleX * 0.5f, scaleY);
        if (player->killHistory[slot] == player) {
            OnScreen_SetTextColors(0xFF, 0, 0, 1, 1, 1);
        } else {
            OnScreen_SetTextColors(0xFF, 0xFF, 0xFF, 1, 1, 1);
        }
        Onscrn_DrawTextF(text, left, top + scaleY * 16.0f, player->killHistoryTimers[slot], 0, 0, scaleX * 0.5f, scaleY);
    }
    if (player->hudMovers[9].stepped) {
        player->killHistoryTimers[slot] -= 6;
    }
    if (player->killHistoryTimers[slot] < 0) {
        player->killHistoryTimers[slot] = 0;
        player->killHistory[slot] = NULL;
    }
}

/* Names scroll right to left, each fading out from 0xFF in steps of 6. */
static void draw_kill_ticker(const HudPass *hud, f32 x, f32 y) {
    SharedPlayer *const player = hud->player;
    const s32 head = player->killHistoryIndex;
    const PlayerKillHistorySpan span = {head, player->killHistoryTail};
    const u32 count = Player_KillHistoryCount(span);
    f32 priorWidth = 0.0f;
    const char *victimNames[KILL_HISTORY_CAPACITY];
    for (u32 slot = 0U; slot < KILL_HISTORY_CAPACITY; slot++) {
        const SharedPlayer *const victim = player->killHistory[slot];
        victimNames[slot] = victim != NULL ? Fighter_Label((Shared_PlayerSettingsRecord *)(victim->record)) : NULL;
    }
    for (u32 step = 0U; step < count; step++) {
        const s32 slot = (s32)Player_KillHistorySlot(head, step);
        if (Player_KillNameShownNewer(victimNames, head, step)) {
            player->killHistory[slot] = NULL;
        }
        if (player->killHistory[slot] != NULL) {
            draw_kill_name(hud, slot, x, y, &priorWidth);
        }
    }
    for (u32 advanced = 0U; advanced < count; advanced++) {
        const s32 tail = player->killHistoryTail;
        if (player->killHistory[tail] != NULL) {
            break;
        }
        player->killHistoryTail = Player_KillHistoryNext(tail);
    }
}

/* The score picture at rest. */
static void draw_still_score(const HudPass *hud, f32 x, f32 y, u32 tint) {
    const f32 scaleX = hud->scaleX, scaleY = hud->scaleY;
    if (hudRules()->enabled != 0) {
        OnScreen_DrawSpriteResource(514, 0, x, y + scaleY * 11.0f, scaleX, scaleY * 1.5f, 1, tint);
    }
    const s32 picture = hudRules()->teams != 0 ? 516 : 506;
    OnScreen_DrawSpriteResource(picture, 0, x + hud->across * 8.0f, y + scaleY * 16.0f, scaleX, scaleY * 1.5f, 1, tint);
    clear_kill_history(hud->player);
}

/* The score picture while it turns for a new number, with the ticker of the fallen under it. */
static void draw_turning_score(const HudPass *hud, f32 x, f32 y, u32 tint, s32 frames) {
    SharedPlayer *const player = hud->player;
    const f32 scaleX = hud->scaleX, scaleY = hud->scaleY;
    if (player->hudMovers[9].stepped && ++player->scoreFrame >= frames * HUD_TURN_ROUNDS) {
        player->scoreFrame = 0;
        player->hudMovers[9].state = 1;
        clear_kill_history(player);
    }
    if (hudRules()->enabled != 0) {
        OnScreen_DrawSpriteResource(514, 0, x, y + scaleY * 11.0f, scaleX, scaleY * 1.5f, 1, tint);
    }
    const s32 picture = hudRules()->teams != 0 ? 516 : 506;
    OnScreen_DrawSpriteTurn(picture, player->scoreFrame, frames, &player->hudMovers[9],
                            (HudSpritePlace){x + hud->across * 8.0f, y + scaleY * 16.0f, scaleX, scaleY * 1.5f}, tint);
    OnScreen_SetupTextRendering();
    OnScreen_SetTextScale(1.0f, 1.0f);
    if (g_gameSettings.counters.enabled == 0) {
        draw_kill_ticker(hud, x, y);
    }
}

static void draw_score(const HudPass *hud) {
    SharedPlayer *const player = hud->player;
    COverlay *const mover = &player->hudMovers[9];
    const s32 score = shown_score(player);
    if (mover->handle != score) {
        OnScreen_StartMoverScript(&mover->active, g_hudScoreMoverScript);
        mover->handle = score;
        player->scoreFrame = 0;
    }
    if (mover->state == 0) {
        mover->state = 1;
    }
    mover->active = 1;
    mover->fade = 255.0f;
    const s32 frames = picture_images(g_gameSettings.counters.teams != 0 ? 516 : 506);
    const HudScorePlace place = Hud_ScorePlace(&hud->area, mover->x, mover->y);
    const u32 tint = hud_tint((u8)mover->fade);
    HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT, HUD_ANCHOR_TOP);
    OnScreen_DrawSpriteNumber(mover->handle, place.x + hud->across * 48.0f, place.y + hud->scaleY * 22.0f, hud->scaleX,
                              hud->scaleY, 1, 0, 0, tint);
    if (mover->state < 2) {
        draw_still_score(hud, place.x, place.y, tint);
    } else {
        draw_turning_score(hud, place.x, place.y, tint, frames);
    }
    HUD_ANCHOR_END();
}

/* The second counter of a shared match: the Frag Tag time or the captured flags. */
static void draw_second_counter(const HudPass *hud) {
    SharedPlayer *const player = hud->player;
    if (G_FragTagRuns()) {
        draw_turning_counter(player, &hud->area,
                             &(HudTurningCounter){10, 509, 1.0f, &player->countFrame, g_hudCountMoverScript},
                             Seat_SideTags(player->record));
    } else if (G_CaptureRuns()) {
        const Shared_PlayerSettingsRecord *const record = (const void *)player->record;
        s32 score = 0;
        if (record->rank < sizeof hudRules()->counts / sizeof hudRules()->counts[0]) {
            score = hudRules()->counts[record->rank];
        }
        draw_turning_counter(player, &hud->area,
                             &(HudTurningCounter){11, 513, 1.5f, &player->squadFrame, g_hudSquadMoverScript}, score);
    }
}

static void draw_counters(const HudPass *hud) {
    const SharedPlayer *const holder = Trial_FallsHolder(&g_gameSession.menu[0], hud->player);
    if (g_gameSettings.local == 0) {
        draw_lives(hud);
    } else if (holder != nullptr) {
        draw_trial_falls(hud, holder);
    }
    if (hudRules()->state == 0 && g_gameSettings.local != 0) {
        draw_score(hud);
        draw_second_counter(hud);
    }
}

static void draw_power_icon(const HudPass *hud) {
    SharedPlayer *const player = hud->player;
    if ((player->fxFlags & 0x10000U) == 0U) {
        return;
    }
    COverlay *const mover = &player->hudMovers[13];
    const s32 level = (s32)player->fxTime;
    if (level != mover->handle) {
        mover->state = 2;
        mover->handle = level;
    }
    if (mover->state != 2) {
        return;
    }
    const f32 raw = player->fxTime * 5.0f;
    const f32 fade = (raw > 255.0f) ? 255.0f : raw;
    mover->fade = fade;
    if (!(fade > 0.0f)) {
        mover->state = 0;
        return;
    }
    const f32 x = hud->view->viewLeft + hud->view->viewWidth * 0.5f;
    const f32 y = hud->view->viewTop + hud->view->viewHeight * 0.5f;
    OnScreen_DrawSpriteResource(521, 0, x - hud->across * 31.0f, y - hud->scaleY * 32.0f, hud->scaleX, hud->scaleY, 1,
                                hud_tint((u8)fade));
}

/* How strongly the status icon shows for the effect on the player. */
static void fade_status(SharedPlayer *player, COverlay *mover) {
    if ((player->fxFlags & 0x20U) != 0U) {
        if (player->fxStage == 2) {
            const f32 status = 255.0f - player->fxTime * 1.7f;
            mover->fade = status < 0.0f ? 0.0f : status;
        } else if (player->fxStage == 3) {
            mover->fade = 0.0f;
        } else {
            mover->fade = 255.0f;
        }
    } else if (player->fxTime > 0.0f) {
        mover->fade = (player->fxTime * 5.0f > 255.0f) ? 255.0f : player->fxTime * 5.0f;
    } else if (player->pendingTime > 0.0f) {
        mover->fade = 255.0f;
    }
}

static bool status_shows(const SharedPlayer *player) {
    const bool effect = player->fxFlags != 0U && player->fxFlags < PLAYER_FX_SLOWMO;
    return effect || player->pendingTime > 0.0f;
}

static void draw_status_icon(const HudPass *hud) {
    SharedPlayer *const player = hud->player;
    if (!status_shows(player)) {
        return;
    }
    COverlay *const mover = &player->hudMovers[14];
    const s32 level = (s32)player->fxTime;
    if (level != mover->handle || player->pendingTime > 0.0f) {
        mover->state = 2;
        mover->handle = level;
    }
    if (mover->state != 2) {
        return;
    }
    fade_status(player, mover);
    if (!(mover->fade > 0.0f)) {
        /* Clears the icon state, not the status state. */
        player->hudMovers[13].state = 0;
        return;
    }
    const f32 x = hud->view->viewLeft + hud->view->viewWidth;
    const f32 y = hud->view->viewTop + hud->view->viewHeight;
    HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT, HUD_ANCHOR_BOTTOM);
    OnScreen_DrawSpriteResource(524, player->pendingTime > 0.0f ? 1 : 0, x - hud->across * 70.0f, y - hud->scaleY * 140.0f,
                                hud->scaleX, hud->scaleY, 1, hud_tint((u8)mover->fade));
    HUD_ANCHOR_END();
}

/* The picture of a reserve below one, the emptier the higher. */
static s32 drained_level(f32 reserve) {
    const f32 step = (1.0f - g_playerReserveBounds_de[1]) * 0.25f;
    f32 limit = g_playerReserveBounds_de[1] + step;
    if (reserve < limit) {
        return 3;
    }
    limit += step;
    if (reserve < limit) {
        return 2;
    }
    return reserve < limit + step ? 1 : 0;
}

/* The picture of a reserve above one, the fuller the higher. */
static s32 charged_level(f32 reserve) {
    const f32 step = (g_playerReserveBounds_de[0] - 1.0f) * 0.25f;
    if (g_playerReserveBounds_de[0] - step < reserve) {
        return 3;
    }
    if (g_playerReserveBounds_de[0] - (step + step) < reserve) {
        return 2;
    }
    return g_playerReserveBounds_de[0] - (step + step + step) < reserve ? 1 : 0;
}

static void draw_reserve_gauge(const HudPass *hud) {
    const f32 reserve = hud->player->reserve;
    s32 picture;
    s32 level;
    if (reserve < 1.0f) {
        picture = 523;
        level = drained_level(reserve);
    } else if (reserve > 1.0f) {
        picture = 522;
        level = charged_level(reserve);
    } else {
        return;
    }
    const f32 y = hud->view->viewTop + hud->view->viewHeight;
    const f32 x = hud->view->viewLeft;
    HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT, HUD_ANCHOR_BOTTOM);
    OnScreen_DrawSpriteResource(picture, level, x + hud->across * 10.0f, y - hud->scaleY * 140.0f, hud->scaleX, hud->scaleY, 1,
                                0xffffffffu);
    HUD_ANCHOR_END();
}

static void draw_ammo_pips(const HudPass *hud) {
    SharedPlayer *const player = hud->player;
    if (player->selectedWeapon != 12 || ((LevelActor *)player)->type == g_fragTagModelId) {
        return;
    }
    s32 ammo = 3 - Particle_CountOwnerListOneEffects(&g_world.batchSlotPool, player);
    if (player->ammo[2] < ammo) {
        ammo = player->ammo[2];
    }
    const f32 x = hud->view->viewLeft + hud->view->viewWidth * 0.5f;
    const f32 y = hud->view->viewTop + hud->view->viewHeight * 0.5f;
    for (s32 i = 0; i < 3; i++, ammo--) {
        OnScreen_DrawSpriteResource(756, 0, x + g_hudPlayerMarkerHorizontalOffsets[i] * hud->across, y + hud->scaleY * 64.0f,
                                    hud->scaleX, hud->scaleY, 1, hud_tint((u8)(ammo > 0 ? 0xFF : 64)));
    }
}

static void draw_role_sprites(const HudPass *hud) {
    if (hudRules()->state != 0) {
        return;
    }
    if (G_IsMonkey(hud->player->record)) {
        HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT, HUD_ANCHOR_BOTTOM);
        Playerai_DrawHudSprite1FC(hud->player, hud->view);
        HUD_ANCHOR_END();
    }
    if (G_HasFlag(hud->player->record)) {
        HUD_ANCHOR_BEGIN(HUD_ANCHOR_RIGHT, HUD_ANCHOR_BOTTOM);
        Playerai_DrawHudSprite201(hud->player, hud->view);
        HUD_ANCHOR_END();
    }
}

static void draw_hud_overlays(SharedPlayer *player, GameplayCamera *view) {
    Playerai_DrawAimHud(player, view);
    if (view->bobSuppressed == 0) {
        Playerai_DrawAnimatedSprite(&player->effect, view);
    }
    if (!(match_holds_still() && UI_ScreenTop(UI_LAYER_MENU) >= 0)) {
        TeamSelect_DrawWeaponWheelSprites(&player->weaponWheel, view, player);
    }
    ItemMenu_DrawEntries(&player->toggleMenu, player);
}

/* Draws a player's HUD for one frame unless the game state is 8 or 11. */
void Player_DrawHeadsUpDisplay(SharedPlayer *player, GameplayCamera *view) {
    if (hud_hidden()) {
        return;
    }
    /* The monkey assignment icon the round update queued for this view (see PLAYER_UPDATEFRAGTAGSELECTION.c). */
    Player_DrawFragTagAssignmentIcon(view);
    if (g_gameSettings.state == 11 || g_gameSettings.state == 8) {
        return;
    }
    step_hud_movers(player);
    draw_hud_overlays(player, view);
    HudPass hud = {.player = player, .view = view, .area = Hud_ViewOf(view)};
    f32 sx = view->viewWidth / (f32)g_hudReferenceViewportWidth;
    const f32 sy = view->viewHeight / (f32)g_hudReferenceViewportHeight;
    sx = SplitText_Uniform(sx, sy);
    hud.sx = hud.sy = sx;
    const f32 full = hud.sy * (f32)g_hudReferenceViewportHeight / 240.0f;
    if (hudRules()->state == 0) {
        Playerai_DrawAmmoCounters(player, view);
    }
    draw_health_number(&hud, full, full);
    draw_damage_flash(&hud);
    hud.scaleX = hud.scaleY = Hud_CounterScale(&hud.area);
    /* Every sprite keeps square pixels, so each offset across takes the same factor as the sprite it places. */
    hud.across = hud.scaleX * hud.area.square;
    draw_counters(&hud);
    draw_power_icon(&hud);
    draw_status_icon(&hud);
    draw_reserve_gauge(&hud);
    draw_ammo_pips(&hud);
    draw_role_sprites(&hud);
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
                          Player_EyeHeight(actor, actor->swim), rotation, model->model, actor->smoothedZoom,
                          3.0f);
        } else if (actor->controlKind == 2) {
            if ((u32)actor->inputFlags & 0x200u) {
                g_playerDebugThrowHeadingOffset += 0.06981318f;
            } else if ((u32)actor->inputFlags & 0x100u) {
                g_playerDebugThrowHeadingOffset -= 0.06981318f;
            } else if ((u32)actor->inputFlags & 0x800u) {
                g_playerDebugThrowDistance -= 4.096f;
            } else if ((u32)actor->inputFlags & 0x400u) {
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
static void Player_UpdateHealthRegeneration(SharedPlayer *p, f32 frameStep) {
    f32 f0;
    f32 f20;
    f32 cur;
    s32 cap;
    s32 val;
    if (((u32)p->fxFlags & 4u) && p->health > 0) {
        cap = Player_GetMaxHealth(p);
        f20 = (f32)p->health + frameStep * g_fastHealthRegenerationTuning.second;
        f0 = (f32)cap;
        if (!(f0 <= f20)) {
            f0 = f20;
        }
        val = (s32)f0;
        p->health = val; p->actor.behavior.health = val; p->weapon.behavior.health = p->health;
        return;
    }
    f20 = ((struct Body *)(p->actor.definition))->speed;
#line 645
    if (g_gameSettings.local == 0) return;
    if (f20 < g_movementHealthRegenerationSpeedThreshold) return;
    cur = (f32)p->health;
    if (cur == 0.0f) return;
    if (G_IsMonkey(p->record)) return;
#line 650
    f20 = cur + (f32)(s32)(f20 * g_movementHealthRegenerationSpeedScale) * (frameStep * g_movementHealthRegenerationTuning.first);
    p->health = (s32)RW_MIN_LT(f20, (f32)(Player_GetMaxHealth(p)));
}

/* 8021CD70_8.CPP */


extern void Portal_UpdateActorCurrentNode(void *, void *, f32);
extern void Actor_ApplySupportingPlatformMotion(void *, void *, f32);
extern void TeamSelect_UpdateDraftPanel(void *, void *, int);
extern void Player_UpdatePlayerEffectLights(void *);
extern void Player_UpdateMovementSpeedFactor(void *actorView, void *bodyActor, PlayerGroundContactView *ground);
extern void Playerai_UpdateReactionReserve(void *, f32);
extern void Playerai_UpdateDelayedDamage(void *, f32);
extern void Playerai_SetInheritedMotionFlags(void *, void *, int, f32);
extern void Playerai_UpdateModelBlend(void *, void *, f32);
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

/* What the parts of one player's frame share. */
typedef struct {
    SharedPlayer *player;
    f32 frameStep;  /* of the body of the player */
    f32 worldStep;
    bool human;     /* the player is seen, so its model and weapon move for a view */
    s32 linkFlags;  /* what the floor and wall links of a role take */
    s32 soundFlags;
} BodyFrame;

static Shared_Input *input_of(SharedPlayer *player) {
    return (Shared_Input *)(void *)player->tuning;
}

static bool is_human(const SharedPlayer *player) {
    if (player->controlKind == 2 || Cinema_IsSequenceInWindow() != 0) {
        return true;
    }
    return g_gameSettings.local != 0;
}

/* Whether the button that changes the meaning of others is held. */
static bool alternate_held(SharedPlayer *player) {
    return g_playerAlternateActionModifierEnabled != 0 && ((u32)input_of(player)->held & 0x20U) != 0U;
}

static bool cycles_alternate(SharedPlayer *player) {
    const bool picking = player->weaponWheel.m_QuickSelect != 0 && player->weaponWheel.m_Mode != 0;
    if (picking || alternate_held(player)) {
        return false;
    }
    return ((u32)input_of(player)->pressed & 0x200U) != 0U;
}

/* The buttons of a solo game that change the weapon mode and ask for the alternate weapon. */
static void take_solo_buttons(SharedPlayer *player) {
    if (g_gameSettings.local != 0) {
        return;
    }
    if (!alternate_held(player) && ((u32)input_of(player)->pressed & 0x800U) != 0U) {
        player->toggleState = player->toggleState != 0 ? 0 : 1;
    }
    if (!cycles_alternate(player)) {
        return;
    }
    const WeaponRecord *const record = Weapon_Info(player, player->requestedWeapon);
    const s16 next = record->fields.alternate;
    if (next != -1 && player->slots[next].kind != 0) {
        player->requestedWeapon = next;
    }
}

/* Counts a time down to zero. */
static void tick_down(f32 *time, f32 step) {
    if (*time > 0.0f) {
        const f32 left = *time - step;
        *time = left < 0.0f ? 0.0f : left;
    }
}

static void note_roles(BodyFrame *frame) {
    const SharedPlayer *const player = frame->player;
    if (g_gameSettings.counters.m_FragTagFlipTimer == 0 && G_IsMonkey(player->record)) {
        frame->linkFlags = (s32)((u32)frame->linkFlags | 0x2000U);
        frame->soundFlags = (s32)((u32)frame->soundFlags | 0x400000U);
    }
    if (G_HasFlag(player->record)) {
        frame->linkFlags = (s32)((u32)frame->linkFlags | 0x2000U);
    }
}

/* Runs the clocks of the player that do not depend on its state. */
static void run_clocks(BodyFrame *frame) {
    SharedPlayer *const player = frame->player;
    const f32 step = frame->frameStep;
    Player_UpdateHealthRegeneration(player, step);
    Playerai_UpdateDamageTimers(player, step);
    Playerai_UpdateReactionReserve(player, step);
    Playerai_UpdateDelayedDamage(player, step);
    player->actor.flags = (s32)((u32)player->actor.flags & ~0x20000U);
    if (frame->human && player->jumpCooldown <= 0.0f) {
        Gobjinst_UpdateActorRootDisplacement(player, step);
    }
    if ((u16)player->actionState >= 2) {
        Actor_ApplySupportingPlatformMotion(player, &player->actor.behavior.flags, step);
    }
    note_roles(frame);
    tick_down(&player->lift, step);
    tick_down(&player->shield, step);
}

/* Fades the world's sound near water in a solo game. */
static void mix_water_sound(const SharedPlayer *player, struct Shared_Model *model) {
    if (g_gameSettings.local != 0) {
        return;
    }
    const CVector3 *const pos = &player->actor.position0;
    if (model != 0 && ((u32)model->flags & 0x40u) != 0) {
        const f32 amount = (f32)((s32)(Graphu64_GetTrianglePlaneHeight(model, pos->x, pos->z) -
                                       Region_GetPolygonHeight(model, pos->x, pos->z)));
        if (amount < 1024.0f) {
            G_EffectMix(1.0f - (amount * 0.0009765625f));
            return;
        }
    }
    G_EffectMix(0.0f);
}

/* Keeps the speeds, the bob and the footing of the frame. */
static void note_motion(BodyFrame *frame) {
    SharedPlayer *const player = frame->player;
    LevelActor *const actor = &player->actor;
    player->movementTimeScale = frame->frameStep * player->movementRate;
    Playerai_UpdateModelBlend(player, player, frame->frameStep);
    player->verticalSpeed = sqrtf((player->movementSpeed * player->movementSpeed) + (player->sideSpeed * player->sideSpeed));
    player->bobSpeed += player->verticalSpeed * (0.021000001579523087f * Game_StepScale(frame->frameStep));
    player->bobStrength += player->verticalSpeed * (0.00010000000474974513f * Game_StepScale(frame->frameStep));
    player->movementPosition = actor->position0;
    player->stateTime += frame->frameStep;
    const s32 ground = InstHdr_GetActorMotionState(player);
    if (ground != 0 && player->onGround == 0 && player->lastVerticalSpeed < (-51.19999694824219f)) {
        Gobjinst_ReadActorMotionIndex(player);
    }
    player->onGround = ground;
    player->lastVerticalSpeed = actor->position1.y;
    const bool airborne = ground == 0 && player->actionState != 15 && ((u32)actor->motionState & 0x2000U) == 0U;
    if (airborne) {
        player->jumpDelay += frame->frameStep;
    } else {
        player->jumpDelay = 0.0f;
    }
}

/* Turns the body to where a kick left it looking. */
static void settle_kick(SharedPlayer *player) {
    if (player->kickPitch == 0.0f || ((u32)player->actor.motionState & 0x100U) != 0U) {
        return;
    }
    if ((f32)(abs((s32)player->kickPitch)) < 0.7853982448577881f) {
        player->actor.yaw += player->kickPitch;
    }
    player->kickPitch = 0.0f;
}

/* Whether the weapon in hand has no sight to look through. */
static bool cannot_zoom(SharedPlayer *player) {
    if (Weapon_Info(player, player->selectedWeapon)->fields.capacity <= 0 || player->zoomed == 0) {
        return true;
    }
    return G_IsMonkey(player->record);
}

/* What a sight covers of the way to its target in a thirtieth of a second, and where it stands when it is fully up. */
static constexpr f32 ZOOM_SHARE = 0.25f;
static constexpr f32 ZOOM_FULL = 0.7f;

/* Moves the sight on toward a blend, as far in a time at any tick rate. */
static void ease_zoom(SharedPlayer *player, f32 target, f32 frameStep) {
    player->targetZoom = target;
    player->smoothedZoom += (target - player->smoothedZoom) * Game_StepBlend(ZOOM_SHARE, frameStep);
    if (target == 0.0f && player->smoothedZoom < 0.01f) {
        player->smoothedZoom = 0.0f;
    }
}

static void update_zoom(SharedPlayer *player, f32 frameStep) {
    if (cannot_zoom(player)) {
        player->zoomed = 0;
        const s32 state = player->effect.state;
        if (state != 0 && state != 3) {
            player->effect.state = 3;
        }
    }
    if (player->zoomed != 0) {
        player->zoomed = 1;
    }
    ease_zoom(player, player->zoomed != 0 ? ZOOM_FULL : 0.0f, frameStep);
}

/* What a living player does before its state moves it. The sight of a dead one comes down. */
static void react_and_zoom(BodyFrame *frame) {
    SharedPlayer *const player = frame->player;
    if (player->health == 0) {
        player->zoomed = 0;
        ease_zoom(player, 0.0f, frame->frameStep);
        return;
    }
    if ((u16)player->actionState < 2) {
        return;
    }
    Player_TryEnterHitReactionState(player, player);
    Playerai_TryEnterMotionFlagState(player, player);
    if (Playerai_TryEnterBodyFlagState(player, player) == 0) {
        settle_kick(player);
    }
    update_zoom(player, frame->frameStep);
}

static void run_state(BodyFrame *frame, bool holdsIdle) {
    SharedPlayer *const player = frame->player;
    if (!state_steps(player, holdsIdle)) {
        return;
    }
    PlayerStateUpdate *const update = ((struct ActionState *)player->character)[player->actionState].update;
    if (update != 0) {
        update(player, (struct LevelActor *)player, frame->frameStep);
    }
}

static void hurt_player(SharedPlayer *player, s32 damage) {
    struct Shared_Scratch scratch;
    Barrel_FillDamagePacket(&scratch.damage, 0, damage, 25.599998f, 128, 0);
    Playerai_ApplyDamagePacket((struct LevelActor *)player, (struct Dest *)(void *)&player->actor.behavior.flags, &scratch.damage);
}

/* Lets the floor carry, kill or burn the player. Returns the floor, or NULL over none. */
static struct Shared_Surface *apply_material(BodyFrame *frame) {
    SharedPlayer *const player = frame->player;
    struct Shared_Surface *const material = (void *)InstHdr_FindActorModelEntry(player);
    if (material == 0) {
        return material;
    }
    GameObject_ApplyMaterialCurrents(player, material, &player->movementPosition, 1, frame->frameStep);
    if (((u32)material->flags & 0x4000U) != 0U && player->health > 0) {
        Player_SetPlayerState(player, player, 32);
        hurt_player(player, 0x3E700);
    }
    if (((u32)material->flags & 0x80000U) == 0U) {
        return material;
    }
    player->effectCountdown -= frame->frameStep;
    if (player->effectCountdown <= 0.0f) {
        if (player->health > 0) {
            hurt_player(player, (s32)((u32)material->sound << 8U));
        }
        player->effectCountdown = material->timer;
    }
    return material;
}

/* A step smaller than a thousandth is none. */
static f32 settled_change(f32 change) {
    return fabsf(change) < 0.001f ? 0.0f : change;
}

/* Lowers or raises the body into its crouch, and tells the collision whether it is near the low height. */
static void ease_crouch(BodyFrame *frame, CCollisionInfo2_t *collisionInfo) {
    SharedPlayer *const player = frame->player;
    bool low = ((u32)player->actor.motionState & 0xC0000U) != 0U;
    if (player->forceCrouch != 0) {
        low = true;
        if (player->actionState != 4) {
            Player_SetPlayerState(player, player, 4);
        }
    }
    f32 depth = player->crouch;
    Graphu64_EaseValueToward(&depth, low ? 40.96f : 0.0f, 0.25f, frame->frameStep);
    const f32 moved = player->crouch + settled_change(depth - player->crouch);
    const f32 change = 40.96f - moved;
    player->crouch = moved;
    if (-10.24f <= change && change <= 10.24f) {
        collisionInfo->dwFlags |= 0x80U;
    } else {
        collisionInfo->dwFlags &= ~0x80U;
    }
}

static void ease_swim(BodyFrame *frame) {
    SharedPlayer *const player = frame->player;
    const f32 target = (u32)((u16)player->actionState - 9) < 4U ? 66.56f : 0.0f;
    f32 swim = player->swim;
    Graphu64_EaseValueToward(&swim, target, 0.25f, frame->frameStep);
    player->swim += settled_change(swim - player->swim);
}

/* Lifts the body to the height its posture asks for, as far as the ceiling lets it. */
static void raise_body(BodyFrame *frame) {
    SharedPlayer *const player = frame->player;
    LevelActor *const actor = &player->actor;
    const struct Shared_Body *const body = (const void *)actor->definition;
    f32 rise = (((body->ceiling - player->cameraHeightOffset) - player->crouch) - player->swim) - player->heightDelta;
    if (rise > 0.0f) {
        const f32 reach = InstHdr_GetActorReach(player);
        const f32 radius = Gobjinst_GetActorRadius(actor);
        const f32 height = Gobjinst_GetActorHeight(player);
        const f32 base = InstHdr_GetActorBaseOffset(player);
        const CVector3 to = {.x = actor->position0.x, .y = actor->position0.y + rise, .z = actor->position0.z};
        if (Unicol_SweepActorMotion(player, actor->position0, to, &g_playerCollisionProbe, reach, radius, height, base) != 0) {
            const f32 floor = ((CollisionResult *)(g_collisionCurrentActor))->point.y - actor->position0.y;
            player->movementPosition.y -= rise - floor;
            rise = floor;
        }
    }
    player->heightDelta += rise;
}

/* The links, triggers and reactions of whatever the body ran into. */
static void touch_world(BodyFrame *frame, CCollisionInfo2_t *collisionInfo) {
    SharedPlayer *const player = frame->player;
    u8 *const met = (u8 *)(g_currentActorInstance.actor);
    if (met != 0 && *met == 1) {
        Link_DispatchActorLinks(met, (s32)((u32)frame->soundFlags | 2U), player);
    }
    if ((StateFlags *)(g_currentActorInstance.materialHit) != 0) {
        Link_DispatchObjectLinks((StateFlags *)(g_currentActorInstance.materialHit), (s32)((u32)frame->linkFlags | 4U), player);
    }
    Player_TryThrowSelectedActor(player, player, (s32 *)collisionInfo);
    if (g_currentActorInstance.kind == 2 && (u32)((u16)player->actionState - 5) < 2U) {
        if (player->actor.position1.y > 0.0f) {
            player->actor.position1.y = 0.0f;
        }
        player->actionState = 6;
        player->sideSpeed *= 0.001f;
        player->movementSpeed *= 0.001f;
    }
}

/* Moves the body against the level. Returns whether it ran into something. */
static s32 collide_body(BodyFrame *frame, CCollisionInfo2_t *collisionInfo, f32 startHeight) {
    SharedPlayer *const player = frame->player;
    if (player->runType == 0) {
        /* out of lives it stays where it is, and its body settles */
        Player_EyeStep(player, 0.0f, true, true, frame->frameStep);
        return 0;
    }
    player->actor.flags = (s32)((u32)player->actor.flags | 0x10000U);
    if (player->jumpCooldown > 0.0f) {
        player->movementPosition = player->actor.position0;
    }
    const bool stood = InstHdr_GetActorMotionState(player) != 0;
    const s32 hit = Unicol_MoveActorWithCollision(&player->actor, player->movementPosition, (u32 *)collisionInfo, frame->frameStep);
    Player_EyeStep(player, player->actor.position0.y - startHeight, stood, InstHdr_GetActorMotionState(player) != 0,
                   frame->frameStep);
    player->actor.flags = (s32)((u32)player->actor.flags & ~0x10000U);
    return hit;
}

/* Takes the item of the floor the player crossed. */
static void take_floor_item(SharedPlayer *player, const struct Shared_Surface *after) {
    if (((u32)after->flags & 0x4000000U) != 0U && after->item != player->currentItem) {
        player->currentItem = after->item;
    }
    if (((u32)after->flags & 0x8000000U) != 0U) {
        player->currentItem = after->item;
        player->pendingItem = after->item;
        g_world.selectionValues[3] = after->item;
    }
}

static void move_body(BodyFrame *frame, CCollisionInfo2_t *collisionInfo) {
    SharedPlayer *const player = frame->player;
    struct Shared_Model *const oldModel = (struct Shared_Model *)(player->actor.model);
    CVector3 prev = player->actor.position0;
    struct Shared_Surface *const before = (void *)InstHdr_FindActorModelEntry(player);
    const s32 hit = collide_body(frame, collisionInfo, prev.y);
    struct Shared_Model *const newModel = (struct Shared_Model *)(player->actor.model);
    struct Shared_Surface *const after = (void *)InstHdr_FindActorModelEntry(player);
    if (before != after) {
        Link_DispatchObjectLinks(oldModel, (s32)((u32)frame->linkFlags | 2U), player);
        Link_DispatchObjectLinks(newModel, (s32)((u32)frame->linkFlags | 1U), player);
        if (after != 0 && ((u32)after->flags & 0x80000U) != 0U) {
            player->effectCountdown = after->timer;
        }
    }
    Scene_UpdateMovementTriggers(&g_world, (struct LevelActor *)player, &prev, &player->actor.position0);
    if (hit != 0) {
        touch_world(frame, collisionInfo);
    }
    u8 *const met = (u8 *)(g_currentActorInstance.actor);
    if (met != 0 && *met == 3 && !G_DeathStageOn()) {
        Pickup_TryCollectActor(player, met);
    }
    if (before != 0 && after != 0) {
        take_floor_item(player, after);
    }
}

/* The way from an object to the player. */
static CVector3 offset_from(const SharedPlayer *player, const LevelActor *entry) {
    const CVector3 offset = {.x = player->actor.position0.x - entry->position0.x,
                             .y = player->actor.position0.y - entry->position0.y,
                             .z = player->actor.position0.z - entry->position0.z};
    return offset;
}

/* Carries the player off when it stands in a teleporter. */
static void try_teleport(SharedPlayer *player, const LevelActor *entry) {
    const struct Shared_PickupDef *const def = (const void *)entry->definition;
    struct Shared_Placed found;
    if (Scene_FindPlacedObjectsByKey(&g_world, -1, def->item, &found, 1) != 0) {
        g_world.offset.x = player->actor.position0.x - found.pos.x;
        g_world.offset.y = player->actor.position0.y - found.pos.y;
        g_world.offset.z = player->actor.position0.z - found.pos.z;
    } else {
        g_world.offset = offset_from(player, entry);
    }
    G_SoundAt(560, player->actor.position0, -1);
    Player_PlacePlayerAtSpawnPoint(player, def->item, 0, 0);
}

static bool in_teleporter(const SharedPlayer *player, const LevelActor *entry) {
    if (entry == 0) {
        return false;
    }
    const struct Shared_PickupDef *const def = (const void *)entry->definition;
    if (def == 0 || ((u32)def->flags & 4U) != 0U) {
        return false;
    }
    const CVector3 way = offset_from(player, entry);
    return (f32)((s32)(sqrtf(((way.x * way.x) + (way.y * way.y)) + (way.z * way.z)))) < def->radius;
}

static void check_teleporters(SharedPlayer *player) {
    for (s32 i = 0; i < g_world.count; i++) {
        const LevelActor *const entry = (const LevelActor *)(g_world.objects[i]);
        if (in_teleporter(player, entry)) {
            try_teleport(player, entry);
            return;
        }
    }
}

/* Forgets the presses that the step has answered. */
static void clear_presses(SharedPlayer *player) {
    Shared_Input *const input = input_of(player);
    input->pressed = 0;
    input->reservedWord = 0;
    input->reservedWord1 = 0;
    input->reservedWord2 = 0;
}

/* One step of the state of a player: its motion, its posture and what its body meets. */
static void run_step(BodyFrame *frame) {
    SharedPlayer *const player = frame->player;
    const bool holdsIdle = hold_for_flyover(player, &player->actor);
    player->savedActionState = (s16)(u16)player->actionState;
    player->savedStateTimer = player->stateTimer;
    struct Shared_Model *const model = (void *)player->actor.model;
    Player_UpdateMovementSpeedFactor(player, player, (void *)InstHdr_FindActorModelEntry(player));
    mix_water_sound(player, model);
    note_motion(frame);
    react_and_zoom(frame);
    run_state(frame, holdsIdle);
    struct Shared_Surface *const material = apply_material(frame);
    CCollisionInfo2_t *const collisionInfo = ((struct ActionState *)player->character)[player->actionState].collisionInfo;
    ease_crouch(frame, collisionInfo);
    ease_swim(frame);
    raise_body(frame);
    Playerai_SetInheritedMotionFlags(player, player, material != NULL, frame->frameStep);
    tick_down(&player->powerupCountdown, frame->frameStep);
    Player_UpdatePlayerEffectLights(player);
    move_body(frame, collisionInfo);
    check_teleporters(player);
    clear_presses(player);
}

/* Lands the player on killing floors and catches the one that fell out of the level. */
static void check_footing(SharedPlayer *player) {
    const struct Shared_Surface *const under = (const void *)InstHdr_FindActorModelEntry(player);
    if (under != 0 && ((u32)under->flags & 0x4000U) != 0U) {
        player->actor.position1.y = 0.0f;
    } else if (player->actor.position0.y < (g_world.resources.minimumCollisionY - 5120.0f)) {
        Player_PlacePlayerAtSpawnPoint(player, player->currentItem, 0, 0);
    }
    if (InstHdr_GetActorMotionState(player) != 0) {
        player->previousTargetPosition = player->actor.position0;
    }
}

/* The model a seen player wears. */
static s32 player_model(SharedPlayer *player) {
    if (g_gameSettings.local == 0) {
        return 102;
    }
    if (G_IsMonkey(player->record)) {
        return g_fragTagModelId;
    }
    const s32 model = Character_ModelId(((const struct Shared_Body *)(const void *)player->actor.definition)->kind);
    player->actor.renderPass = (s8)((Shared_PlayerSettingsRecord *)(player->record))->variant;
    return model;
}

/* Changes between the animations of one kind now and then. */
static void vary_animation(SharedPlayer *player, f32 frameStep) {
    const s32 first = Gobjinst_ChooseAnimationVariant(player, player->animationId, -1);
    const s32 second = Gobjinst_ChooseAnimationVariant(player, player->animationId, first);
    const s32 low = second > first ? first : second;
    const s32 high = second < first ? first : second;
    if (player->actor.currentTrack.blending == 0) {
        return;
    }
    if (player->actor.currentTrack.current != low) {
        Gobjinst_RequestAnimationIndex(player, low, 0);
        player->actor.currentTrack.blending = 0;
    } else if (Game_TimerStep(&player->varySeconds, Game_StepSeconds(frameStep), Game_StepSeconds(GAME_AUTHORED_STEP)) && Graphu64_RandomFloat(100.0f) < 0.4f) {
        Gobjinst_RequestAnimationIndex(player, high, 0);
        player->actor.currentTrack.blending = 0;
    }
}

static void animate_model(SharedPlayer *player, f32 frameStep) {
    const s32 model = player_model(player);
    player->animationId = shown_animation(player);
    Scene_ChangeInstanceModel(&g_world, player, model, player->animationId);
    if (player->previousAnimationId != player->animationId) {
        if (Gobjinst_RequestAnimationKind(player, player->animationId, 0) == 0 && Cinema_IsSequenceInWindow() != 0) {
            Gobjinst_RequestAnimationKind(player, 7000, 0);
        }
    }
    vary_animation(player, frameStep);
}

/* The weapon stands where its holder does. */
static void carry_weapon(SharedPlayer *player) {
    LevelActor *const weaponBody = &player->weapon;
    const LevelActor *const playerBody = (const LevelActor *)player;
    weaponBody->position0 = playerBody->position0;
    weaponBody->model = playerBody->model;
    weaponBody->floorHeight = playerBody->floorHeight;
    weaponBody->yaw = playerBody->yaw;
    weaponBody->rotation = playerBody->rotation;
    player->requestedPosition = player->actor.position0;
}

static bool ammo_stays_full(const SharedPlayer *player) {
    if (((u32)g_gameSettings.flags & 8U) != 0U) {
        return true;
    }
    return g_gameSettings.counters.enabled != 0 && ((const Shared_PlayerSettingsRecord *)(player->record))->controlMode != 0;
}

/* The cheats that fill ammo and hand out every weapon. */
static void apply_cheats(SharedPlayer *player) {
    if (ammo_stays_full(player)) {
        for (s32 kind = 0; kind < 3; kind++) {
            player->ammo[kind] = (s16)Player_GetAmmoCapacity(player, kind);
        }
    }
    if (((u32)g_gameSettings.flags & 4U) != 0U) {
        for (s32 slot = 21; slot >= 0; slot--) {
            player->slots[slot].kind = 1;
        }
    }
}

/* Wears off the force marker, a third of it at a time and at least five. */
static void wear_marker(SharedPlayer *player) {
    if (!Game_TimerStep(&player->markerSeconds, (float)g_tickSeconds, Game_StepSeconds(GAME_AUTHORED_STEP)) || player->forceMarkerCounter == 0) {
        return;
    }
    const s32 count = player->forceMarkerCounter;
    s32 drain = (count * 2) / 3;
    if (drain < 5) {
        drain = 5;
    }
    player->forceMarkerCounter = count < drain ? 0 : (u16)(count - drain);
}

static void update_view_effects(SharedPlayer *player) {
    if (player->view != 0) {
        GameplayCamera *const view = (GameplayCamera *)player->view;
        view->monochrome = player->score;
        view->effectArg = player->forceMarkerCounter;
    }
    wear_marker(player);
}

/* Counts down the freeze, the slow motion and the glow. How long an effect lasts on a player is time of the world, so slow
 * motion puts off neither its own end nor that of a freeze. */
static void run_effect_clocks(SharedPlayer *player, f32 worldStep) {
    if (player->jumpCooldown > 0.0f) {
        player->jumpCooldown -= worldStep;
        if (player->jumpCooldown <= 0.0f) {
            player->actor.flags = (s32)((u32)player->actor.flags | 0x1000000U);
        }
    }
    if (player->timeScaleCountdown > 0.0f) {
        player->timeScaleCountdown -= worldStep;
        if (player->timeScaleCountdown <= 0.0f) {
            player->timeScaleCountdown = 0.0f;
            player->fxFlags &= ~PLAYER_FX_SLOWMO;
        }
    }
    if (player->glowDuration > 0.0f) {
        const f32 left = player->glowDuration - worldStep;
        player->glowDuration = !(left >= 0.0f) ? 0.0f : left;
    }
}

/* Whether the player holds the weapon model of a view. A watched bot is seen from its own view. */
static bool holds_view_model(SharedPlayer *player) {
    if (Player_IsHumanSeat(player) || g_gameSettings.counters.transitionActive != 0) {
        return true;
    }
    return ((const Shared_PlayerSettingsRecord *)(player->record))->watched != 0;
}

static void change_weapon_model(SharedPlayer *player) {
    const int seats = g_gameSession.players->active.count;
    const bool hd = holds_view_model(player) ? use_hd_weapon_models(seats) != 0 : use_hd_actor_weapon_models(1, seats) != 0;
    const s32 offset = hd ? 0 : 23;
    const WeaponRecord *const weapon = Weapon_Info(player, player->selectedWeapon);
    Scene_ChangeInstanceModel(&g_world, &player->weapon, weapon->fields.model + offset, 0);
}

static void expire_effect_flags(SharedPlayer *player) {
    if ((player->fxFlags & 0x4000U) != 0U && player->jumpCooldown <= 0.0f) {
        player->fxFlags &= ~0x4000U;
    }
    if ((player->fxFlags & PLAYER_FX_SLOWMO) != 0U && player->timeScaleCountdown <= 0.0f) {
        player->fxFlags &= ~PLAYER_FX_SLOWMO;
    }
}

/* Runs a timed effect down and clears it when its time is up. */
static void run_timed_effect(SharedPlayer *player, f32 worldStep) {
    player->fxTime -= worldStep;
    if (player->fxTime <= 0.0f) {
        player->fxLevel = 0.0f;
        player->fxStage = -1;
        player->fxTime = 0.0f;
        player->fxSpeed = 0.0f;
        player->fxFlags &= 0xFFFF6000U;
        return;
    }
    const f32 left = player->fxLevel - player->rightAxisValue * Game_StepScale(worldStep);
    player->fxLevel = left < 0.0f ? 0.0f : left;
}

/* The effect that burns ammo of the second class each frame. */
static void run_fuelled_effect(SharedPlayer *player) {
    if (!Game_TimerStep(&player->fuelSeconds, (float)g_tickSeconds, Game_StepSeconds(GAME_AUTHORED_STEP))) {
        return;
    }
    player->fxTime -= 1.0f;
    if (player->fxTime < 0.0f) {
        player->fxTime = 0.0f;
    }
    player->ammo[1] -= 1;
    if (player->ammo[1] < 0) {
        player->ammo[1] = 0;
    }
    if (player->ammo[1] == 0 || player->fxTime == 0.0f) {
        player->fxTime = 0.0f;
        player->fxFlags &= ~0x18400U;
    }
}

/* The first stage of the staged effect pulses up and down. */
static void pulse_stage(SharedPlayer *player, f32 worldStep) {
    player->fxTime += worldStep;
    if (player->fxTime > 15.0f || player->fxTime < 0.0f) {
        player->fxSpeed = -player->fxSpeed;
    }
    if (player->fxTime > 30.0f) {
        player->fxTime = 0.0f;
        player->fxStage = 1;
        player->fxSpeed = 20.0f;
    }
}

static void fade_stage(SharedPlayer *player, f32 worldStep) {
    player->fxTime += player->fxSpeed * Game_StepScale(worldStep);
    if (player->fxTime > 600.0f) {
        player->fxStage = -1;
        player->fxTime = 0.0f;
        player->fxFlags &= ~0x20U;
    }
}

static void run_staged_effect(SharedPlayer *player, f32 worldStep) {
    if (player->fxStage == -1) {
        player->fxTime = 0.0f;
        player->fxStage = 0;
        player->fxSpeed = 75.0f;
    }
    switch (player->fxStage) {
    case 0:
        pulse_stage(player, worldStep);
        break;
    case 1:
        player->fxTime += worldStep;
        if (player->fxTime > 75.0f) {
            player->fxStage = 2;
            player->fxTime = 0.0f;
        }
        break;
    case 2:
        player->fxTime += worldStep;
        if (player->fxTime >= 150.0f) {
            player->fxStage = 3;
            player->fxTime = 0.0f;
        }
        break;
    case 3:
        fade_stage(player, worldStep);
        break;
    default:
        break;
    }
}

static void run_effect(SharedPlayer *player, f32 worldStep) {
    if ((player->fxFlags & 0x10020U) == 0U && player->fxFlags != 0U) {
        run_timed_effect(player, worldStep);
    } else if ((player->fxFlags & 0x10000U) != 0U) {
        run_fuelled_effect(player);
    } else if ((player->fxFlags & 0x20U) != 0U) {
        run_staged_effect(player, worldStep);
    }
}

/* What a player does at the start of its frame, before its clocks run. */
static void start_frame(SharedPlayer *player, f32 frameStep) {
    Portal_UpdateActorCurrentNode(&g_navigationGraph, player, frameStep);
    if (player->computerControlled != 0) {
        Nav_UpdateComputerPlayerStatus(player->aiController);
    }
    if (g_gameSettings.local != 0) {
        Cache_SetResourceActivityState(8);
    }
    player->actor.behavior.animation = player;
    player->weapon.behavior.animation = player;
    take_solo_buttons(player);
}

/* Settles the body, the model, the ammo and the effects after the step. */
static void finish_frame(BodyFrame *frame) {
    SharedPlayer *const player = frame->player;
    check_footing(player);
    if (frame->human) {
        animate_model(player, frame->frameStep);
    } else {
        Gobjinst_UpdateActorGroundRotation(player, frame->frameStep);
    }
    carry_weapon(player);
    apply_cheats(player);
    update_view_effects(player);
    TeamSelect_UpdateDraftPanel(&player->weaponWheel, player, 0);
    player->character = player->selectedWeapon == 0 ? (void *)g_playerSpecialAnimationTable : (void *)g_playerActionStateHandlers;
    ItemMenu_UpdateToggleMenu(&player->toggleMenu, player);
    run_effect_clocks(player, frame->worldStep);
    ContPad_PlaceController(player->tuning, player->actor.position0);
    change_weapon_model(player);
    if (((u32)player->actor.flags & 0x400U) == 0U) {
        player->previousAnimationId = player->animationId;
    }
    expire_effect_flags(player);
    run_effect(player, frame->worldStep);
}

void Player_UpdateBodyMovementAndActions(SharedPlayer *player) {
    /* A stun, a power or a death in the middle of the step takes effect in the next one. */
    const f32 worldStep = g_frameElapsedTime;
    BodyFrame frame = {.player = player,
                       .frameStep = Player_FrameStep(player, worldStep),
                       .worldStep = worldStep,
                       .human = is_human(player)};
    start_frame(player, frame.frameStep);
    run_clocks(&frame);
    const Shared_Input saved = *input_of(player);
    if (frame.frameStep > 0.0f) {
        run_step(&frame);
    }
    *input_of(player) = saved;
    player->timeScale = Player_DecayStun(player->timeScale, worldStep);
    finish_frame(&frame);
}

/* Player_SetPlayerState_PlayerUpdateplayercamera.CPP */
/* Switches a player to a new state unless option g_gameSettings.local is on, Playerai_IsRoundEndState refuses and the
   state is not 0x13 to 0x15: keeps the previous state and timer, clears flag 0x800000, runs the new
   state's entry handler from the player's state table at 0x13B4, loads the state's timer and its
   nonzero parameter at 0x86C, and returns 1 with the counter at 0x658 cleared when the handler left
   the state in place, otherwise 0. */

extern s32 Playerai_IsRoundEndState(void *player);

/* A finished round takes no new state but the deaths. */
static bool round_refuses_state(SharedPlayer *player, s32 state) {
    if (g_gameSettings.local == 0 || Playerai_IsRoundEndState(player) == 0) {
        return false;
    }
    switch (state) {
    case 19:
    case 20:
    case 21:
        return false;
    default:
        return true;
    }
}

s32 Player_SetPlayerState(SharedPlayer *player, void *stateContext, s32 state) {
    /* No one starts to walk under a flyover that holds the players idle. Who leaves the water or a jump stands. */
    if (state == STATE_WALKS && Player_FlyoverHoldsIdle()) {
        if (player->actionState == STATE_STANDS) {
            return 0;
        }
        player->movementSpeed = player->sideSpeed = 0.0f;
        state = STATE_STANDS;
    }
    if (round_refuses_state(player, state)) {
        return 0;
    }
    player->previousActionState = player->actionState;
    player->previousTimer = player->stateTimer;
    player->actionState = (s16)state;
    player->actor.flags = (s32)((u32)player->actor.flags & ~0x800000U);
    PlayerStateCallback *const enter = ((struct ActionState *)player->character)[state].enter;
    if (enter != 0) {
        enter(player, stateContext);
    }
    player->stateTimer = ((struct ActionState *)player->character)[player->actionState].timing[0];
    const s32 parameter = ((struct ActionState *)player->character)[player->actionState].timing[1];
    if (parameter != 0) {
        player->animationId = parameter;
    }
    if (player->actionState == state) {
        player->stateTime = 0;
        return 1;
    }
    return 0;
}

/* The character's skill, an unknown one reset to the easiest. */
static s32 skill_of(SharedPlayer *player) {
    Shared_PlayerSettingsRecord *const record = (Shared_PlayerSettingsRecord *)(player->record);
    if (record->team > 2) {
        record->team = 0U;
    }
    return record->team;
}

/* Slows the bots by their skill. */
static void apply_skill(SharedPlayer *player) {
    if (Player_IsHumanSeat(player)) {
        return;
    }
    const s32 skill = skill_of(player);
    if (skill == 0) {
        player->movementRate *= g_playerBaseAndEasyMovementFactors[1];
    } else if (skill == 1) {
        player->movementRate *= g_playerMediumAndHardMovementFactors[0];
    }
    if (player->computerControlled == 0) {
        return;
    }
    const s32 pace = skill_of(player);
    if (pace == 0) {
        player->movementRate *= g_playerMediumAndHardMovementFactors[1];
    } else if (pace == 1) {
        player->movementRate *= g_playerGroundMovementSpeedLimits[0];
    }
}

static bool ground_drags(void *bodyActor, const PlayerGroundContactView *ground) {
    if (((u32)((LevelActor *)bodyActor)->motionState & 3U) != 0U || ground == 0) {
        return false;
    }
    return InstHdr_GetActorMotionState(bodyActor) != 0 || ((u32)ground->flags & 0x800U) != 0U;
}

void Player_UpdateMovementSpeedFactor(void *actorView, void *bodyActor, PlayerGroundContactView *ground) {
    SharedPlayer *const player = actorView;
    if ((u16)player->actionState < 2) {
        player->movementRate = g_playerBaseAndEasyMovementFactors[0];
        return;
    }
    player->movementRate = (((MovementDescriptor *)((((LevelActor *)bodyActor)->definition))))->speed;
    apply_skill(player);
    const u8 *const options = (const u8 *)&g_gameSettings;
    if (options[29] != 0) {
        player->movementRate *= ((const Shared_Game *)(const void *)options)->speedFactor;
    }
    if (ground_drags(bodyActor, ground)) {
        player->movementRate *= ground->speedFactor;
    }
}

/* Whether the class holds enough for one shot. A weapon with a fixed price asks that instead of its record's. */
static s32 enough_ammo(const SharedPlayer *player, const s16 *shot, s32 slot, s32 price) {
    if (price != 0) {
        return player->ammo[slot] >= price;
    }
    if (shot != 0) {
        return player->ammo[slot] >= shot[3];
    }
    return -1;
}

static s32 fixed_price(s32 weapon, s32 threes, s32 fours) {
    if (weapon == 3) {
        return threes;
    }
    return weapon == 4 ? fours : 0;
}

/* Check the ammo required by the selected primary or alternate weapon mode. */
s32 Player_HasAmmoForMode(void *object, s32 weaponNumber)
{
    SharedPlayer *const player = object;
    const WeaponRecord *const definition = Weapon_Info(player, weaponNumber);
    if (definition == NULL) {
        return 0;
    }
    if (definition->operations != NULL) {
        return definition->operations->armed(player, definition, player->weapon.behavior.fireMode);
    }
    const bool primary = player->weapon.behavior.fireMode == 1;
    const s16 *const shot = (const s16 *)(primary ? definition->classes.weaponClass : definition->classes.alternateClass);
    const s32 slot = shot != 0 ? shot[0] : -1;
    if (slot == -1) {
        return -1;
    }
    if (player->weapon.behavior.fireMode == 2) {
        return enough_ammo(player, shot, slot, fixed_price(weaponNumber, 25, 48));
    }
    if (primary) {
        return enough_ammo(player, shot, slot, fixed_price(weaponNumber, 3, 5));
    }
    return -1;
}


/* 8021CD70_10.CPP */
/* Adds ammunition of one class to a player, up to Player_GetAmmoCapacity. When the class was empty, bullets, energy and
   explosives select weapon 1, 5 or 4. Returns whether the class had room, which is never for class -1. */

#include "COMMON/PICKUP_DEFINITIONS.H"
#include "WEAPONS/WEAPON_POOLS.H"

/* Shows the weapon of a class that was empty. */
static void show_first_ammo(SharedPlayer *player, s32 slot) {
    switch (slot) {
    case 0:
        player->weaponWheel.m_DisplaySlot = 1;
        break;
    case 1:
        player->weaponWheel.m_DisplaySlot = 5;
        break;
    case 2:
        player->weaponWheel.m_DisplaySlot = 4;
        break;
    default:
        break;
    }
}

s32 Player_AddAmmo(void *player, s32 slot, s32 amount) {
    if (slot == -1) {
        return 0;
    }
    s16 *const count = &((SharedPlayer *)(player))->ammo[slot];
    const s32 cap = Player_GetAmmoCapacity(player, slot);
    const s32 have = *count;
    const s32 room = have < cap;
    if (room) {
        if (have == 0 && amount > 0) {
            show_first_ammo(player, slot);
        }
        *count = (s16)(*count + amount);
        s32 total = *count;
        if (total > cap) {
            total = cap;
        }
        *count = (s16)total;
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

static bool is_reeling(s32 state) {
    switch (state) {
    case 19:
    case 20:
    case 21:
        return true;
    default:
        return false;
    }
}

static bool is_down(s32 state) {
    switch (state) {
    case 9:
    case 10:
    case 11:
    case 12:
    case 38:
        return true;
    default:
        return false;
    }
}

/* Whether a ducking body is on the ground, or falls slowly enough to duck. */
static bool may_crouch(const LevelActor *body) {
    if (((u32)body->motionState & 0x2003U) != 0x2000U) {
        return false;
    }
    return body->position1.y <= 0.0f && g_playerGroundMovementSpeedLimits[1] < body->position1.y;
}

/* Starts a player's ducking states from input: with button 0x1000 held and the player not already
   down (states 9 to 0xC or 0x26) it enters state 0xC, or while being hit (states 0x13 to 0x15) keeps
   the button latched at 0x38 instead; otherwise, when not being hit, holding direction bits 0x2000
   without 0x3, on the ground or descending no faster than g_playerGroundMovementSpeedLimits[1] and not already down, it
   enters state 0xA. Returns whether a state was entered. */
s32 Player_TryEnterHitReactionState(void *player, void *bodyActor) {
    SharedPlayer *const object = player;
    const LevelActor *const body = bodyActor;
    if (((u32)body->motionState & 0x1000U) != 0U && !is_down(object->actionState)) {
        if (is_reeling(object->actionState)) {
            object->actor.motionState = (s32)((u32)object->actor.motionState | 0x1000U);
            return 0;
        }
        Player_SetPlayerState(player, bodyActor, 12);
        return 1;
    }
    if (is_reeling(object->actionState) || !may_crouch(body) || is_down(object->actionState)) {
        return 0;
    }
    Player_SetPlayerState(player, bodyActor, 10);
    return 1;
}

/* Flings a living victim of the throw ahead of the thrower. */
static void fling(SharedPlayer *player, const SharedPlayer *position, LevelActor *actor, const LevelActor *selected, s32 kind) {
    const f32 angle = position->actor.yaw;
    const f32 offset = g_playerThrowHeightOffset;
    const f32 xSpeed = player->movementSpeed * sinf(angle + offset);
    const f32 scale = g_playerThrowForwardScale;
    actor->position1.x = xSpeed * scale;
    actor->position1.y = player->movementSpeed * g_playerThrowVerticalSpeedScale;
    actor->position1.z = player->movementSpeed * cosf(position->actor.yaw + offset) * scale;
    if (player->view != 0) {
        Gsky_StartScaledShake(player->view, g_playerHeavyThrowShakeStrength, 100.0f, g_playerHeavyThrowShakeStrength,
                              g_playerHeavyThrowShakeDuration, kind, position->actor.position0);
    }
    if (selected->behavior.state == 46) {
        actor->behavior.flags |= 0x200U;
    }
    actor->behavior.old_state = -1;
    Actor_RequestActorState(actor, &actor->behavior, 52);
}

/* The actor the player ran into that a throw can reach, or NULL. */
static LevelActor *throw_victim(const SharedPlayer *player) {
    LevelActor *const actor = (LevelActor *)(void *)(g_currentActorInstance.actor);
    if (((u32)player->stateTimer & 0x8000U) == 0U || actor == 0) {
        return 0;
    }
    if (actor == (LevelActor *)(player->mount) || actor->kind != 1) {
        return 0;
    }
    return actor;
}

s32 Player_TryThrowSelectedActor(void *playerObject, void *positionObject, s32 *unused) {
    (void)unused;
    SharedPlayer *const player = playerObject;
    const SharedPlayer *const position = positionObject;
    LevelActor *const actor = throw_victim(player);
    if (actor == 0) {
        return 0;
    }
    const LevelActor *const selected = (const LevelActor *)(player->mount);
    const s32 kind = ((struct ActorDefinitionFlagsView *)(actor->definition))->kind;
    if (kind != 1 || !selected) {
        return 0;
    }
    if (actor->behavior.health) {
        fling(player, position, actor, selected, kind);
    } else if (player->view != 0) {
        Gsky_StartScaledShake(player->view, g_playerLightThrowShakeStrength, 60.0f, g_playerLightThrowShakeStrength,
                              g_playerLightThrowShakeDuration, kind, position->actor.position0);
    }
    return 1;
}

/* A turn-rate table (g_playerAirViewAngleParameters and its siblings): yawScale gates and scales stick yaw, yawRate and
   pitchRate are the base smoothing rates, pitchScale scales pitchRate, downScale/upScale scale the
   look-down and look-up stick. */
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
    const bool held = surface != 0 && ((u32)surface->flags52 & 0x6000u) == 0x2000u;
    return tuning->yawScale != 0.0f && !held;
}

/* Turns the view by the raw look of the tick, the radians to the right and up that a mouse and a stick staged. */
static void Player_TakeRawLook(SharedPlayer *player, LevelActor *body, const ViewTuning *tuning, double turn, double rise) {
    const bool turns = Player_ViewYawTurns(body, tuning);
    if (turn != 0.0 && turns)
        body->yaw = (f32)((double)body->yaw + turn);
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
                                              .share = (double)Player_LookShare(player),
                                              .down = fmin((double)player->pitch, moused) - (double)low,
                                              .up = (double)high - fmax((double)player->pitch, moused)});
    }
}

void Player_UpdateViewAngles(SharedPlayer *player, LevelActor *body, ViewTuning *tuning, f32 frameStep) {
    f32 sens, yawSens, yawValue, yawRate, pitchSens, pitchValue, pitchRate, value, yawDelta;
    f32 input;
    Shared_PlayerSettingsRecord *profile;
    if (player->locked != 0 || 0.0f < player->jumpCooldown) return;
    const f32 damp = Player_LookShare(player);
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

/* How a player speeds up and slows down along one direction. */
typedef struct {
    f32 acceleration, limit, decay;
    f32 share; /* the part of the limit a full stick reaches */
} ThrustAxis;

/* The next speed along a direction: too much speed falls at half the rate, a held stick speeds up and a free one slows down. */
static f32 thrust_step(f32 speed, f32 stick, bool held, ThrustAxis axis, f32 frameStep) {
    if (axis.limit < fabsf(speed)) {
        return Graphu64_DecayToZero(speed, axis.decay * 0.5f, frameStep);
    }
    if (held) {
        return Graphu64_IntegrateBoundedValue(speed, stick * axis.acceleration, fabsf(stick) * axis.limit * axis.share, frameStep);
    }
    return Graphu64_DecayToZero(speed, axis.decay, frameStep);
}

/* Counts the wait between two boosts down. Answers 1 when the player may boost. */
static s32 boost_ready(SharedPlayer *player, f32 frameStep) {
    if (player->boostCooldown <= 0.0f) {
        return 1;
    }
    player->boostCooldown -= frameStep;
    return 0;
}

/* What the two boosts of a player reach and how fast they die away. */
typedef struct {
    f32 speed, decay;
} Boost;

/* The boost ahead and back. Answers whether it started one. */
static bool boost_ahead(SharedPlayer *player, Boost boost, bool ready, f32 frameStep) {
    if (ready && ((u32)player->actionFlags & 8U) != 0U) {
        player->forwardBoostSpeed = boost.speed;
        return true;
    }
    if (ready && ((u32)player->actionFlags & 4U) != 0U) {
        player->forwardBoostSpeed = -boost.speed * 0.5f;
        return true;
    }
    player->forwardBoostSpeed = Graphu64_DecayToZero(player->forwardBoostSpeed, boost.decay, frameStep);
    return false;
}

/* The boost to either side. Answers whether it started one. */
static bool boost_aside(SharedPlayer *player, Boost boost, bool ready, f32 frameStep) {
    if (ready && ((u32)player->heldInput & 1U) != 0U) {
        player->boostStrength = boost.speed;
        player->boostStrength *= 0.75f;
        return true;
    }
    if (ready && ((u32)player->heldInput & 2U) != 0U) {
        player->boostStrength = -boost.speed * 0.75f;
        return true;
    }
    player->boostStrength = Graphu64_DecayToZero(player->boostStrength, boost.decay * 0.75f, frameStep);
    return false;
}

static void sound_boost(SharedPlayer *player, const Tuning *movementProfile, const LevelActor *body) {
    player->boostCooldown = (f32)(player->boostCooldown + 7.5f);
    G_SoundAt((uint32_t)movementProfile->strokeSound, body->position0, -1);
}

/* The walk and the strafe of the frame as one motion over the ground, no longer than the faster of the two may be. */
static CVector3 walk_motion(SharedPlayer *player, const LevelActor *body, const Tuning *profile, f32 frameStep) {
    CVector3 motion;
    player->movementSpeed = thrust_step(player->movementSpeed, player->liftInput, player->liftInput != 0.0f && player->zoomed != 2,
                                        (ThrustAxis){profile->acceleration, profile->speedLimit, profile->speedDecay, 1.0f},
                                        frameStep);
    motion.x = player->movementSpeed * sinf(body->yaw + 3.1415927f);
    motion.y = 0;
    motion.z = player->movementSpeed * cosf(body->yaw + 3.1415927f);
    player->sideSpeed = thrust_step(player->sideSpeed, player->strafe, player->strafe != 0.0f,
                                    (ThrustAxis){profile->strafeAccelerationOrBoostSpeed, profile->strafeLimitOrBoostDecay,
                                                 profile->strafeDecayOrLiftAcceleration, 1.0f},
                                    frameStep);
    motion.x += player->sideSpeed * sinf(body->yaw - 1.5707964f);
    motion.z += player->sideSpeed * cosf(body->yaw - 1.5707964f);
    const bool strafes = fabsf(player->movementSpeed) < fabsf(player->sideSpeed);
    Graphu64_ClampMotionLength(&motion, strafes ? profile->strafeLimitOrBoostDecay : profile->speedLimit);
    return motion;
}

void Player_UpdateGroundThrustAndBoost(SharedPlayer *player, LevelActor *body, Tuning *movementProfile, f32 frameStep) {
    if (Player_FlyoverFlies() || player->frozen != 0) {
        return;
    }
    const bool ready = boost_ready(player, frameStep) != 0;
    CVector3 motion = walk_motion(player, body, movementProfile, frameStep);
    const Boost boost = {movementProfile->boostSpeedOrLiftLimit, movementProfile->boostDecayOrLiftImpulse};
    bool applied = boost_ahead(player, boost, ready, frameStep);
    motion.x += player->forwardBoostSpeed * sinf(body->yaw + 3.1415927f);
    motion.z += player->forwardBoostSpeed * cosf(body->yaw + 3.1415927f);
    applied = boost_aside(player, boost, ready, frameStep) || applied;
    motion.x += player->boostStrength * sinf(body->yaw - 1.5707964f);
    motion.z += player->boostStrength * cosf(body->yaw - 1.5707964f);
    Graphu64_ScaleVector(&motion, &motion, player->movementTimeScale);
    Graphu64_AddVec3(&player->movementPosition, &player->movementPosition, &motion);
    if (applied) {
        sound_boost(player, movementProfile, body);
    }
}

/* 8021CD70_12.CPP */
/* Updates flying-player thrust and impulses, transforms movement into world space and applies descent and roll. */

extern CQuatern Gobjinst_BuildActorAimQuaternion(LevelActor *);
extern void Graphu64_EaseValueToward(f32 *, f32, f32, f32);

/* Lifts a flying body by its impulse and by the held button. Answers whether an impulse started. */
static bool climb(const SharedPlayer *player, LevelActor *body, const Tuning *profile, bool ready, f32 frameStep) {
    const bool impulse = ready && ((u32)player->actionFlags & 0x10U) != 0U;
    if (impulse) {
        body->position1.y = (f32)(body->position1.y + profile->boostDecayOrLiftImpulse);
    }
    if (((u32)player->inputFlags & 0x10U) != 0U) {
        const f32 speed = body->position1.y;
        const f32 limit = profile->boostSpeedOrLiftLimit;
        if (speed < limit) {
            body->position1.y = Graphu64_IntegrateBoundedValue(speed, profile->strafeDecayOrLiftAcceleration, limit, frameStep);
        }
    }
    return impulse;
}

/* Moves a flying player along the way its body faces. A sinking body is pulled down less the faster it flies. */
static void fly_along(SharedPlayer *player, LevelActor *body, const Tuning *profile) {
    CVector3 ahead = {.x = 0.0f, .y = 0, .z = player->movementSpeed + player->forwardBoostSpeed};
    CVector3 aside = {.x = player->sideSpeed + player->boostStrength, .y = 0, .z = 0};
    CVector3 forward, sideways, both;
    MatrixF rotationMatrix;
    CQuatern bodyRotation = Gobjinst_BuildActorAimQuaternion(body);
    MatrixFromQuaternion(&bodyRotation.x, (f32 *)&rotationMatrix);
    Graphu64_TransformPoint(&rotationMatrix, &ahead, &forward);
    Graphu64_TransformPoint(&rotationMatrix, &aside, &sideways);
    player->movementPosition.x = (f32)(player->movementPosition.x + ((forward.x + sideways.x) * player->movementTimeScale));
    player->movementPosition.y = (f32)(player->movementPosition.y + ((forward.y + sideways.y) * player->movementTimeScale));
    player->movementPosition.z = (f32)(player->movementPosition.z + ((forward.z + sideways.z) * player->movementTimeScale));
    if (body->position1.y < 0.0f) {
        Graphu64_AddVec3(&both, &forward, &sideways);
        const f32 speed = sqrtf((both.x * both.x) + (both.y * both.y) + (both.z * both.z));
        const f32 gravity = ((struct ActionState *)player->character)[player->actionState].collisionInfo->GravityAcceleration;
        body->position1.y =
            (f32)(body->position1.y - (gravity * (speed / (profile->speedLimit * 4.0f)) * player->movementTimeScale));
    }
}

void Player_UpdateFlyingThrustAndBoost(SharedPlayer *player, LevelActor *body, Tuning *movementProfile, f32 frameStep) {
    if (Player_FlyoverFlies()) {
        return;
    }
    const bool ready = boost_ready(player, frameStep) != 0;
    ThrustAxis axis = {movementProfile->acceleration, movementProfile->speedLimit, movementProfile->speedDecay, 1.0f};
    player->movementSpeed = thrust_step(player->movementSpeed, player->liftInput, player->liftInput != 0.0f, axis, frameStep);
    axis.share = 0.75f;
    player->sideSpeed = thrust_step(player->sideSpeed, player->strafe, player->strafe != 0.0f, axis, frameStep);
    const Boost boost = {movementProfile->strafeAccelerationOrBoostSpeed, movementProfile->strafeLimitOrBoostDecay};
    bool applied = boost_ahead(player, boost, ready, frameStep);
    applied = boost_aside(player, boost, ready, frameStep) || applied;
    applied = climb(player, body, movementProfile, ready, frameStep) || applied;
    fly_along(player, body, movementProfile);
    Graphu64_EaseValueToward(&player->strideRoll, ((player->sideSpeed * 1.8f) + (player->stick * 16.0f)) * 0.01745329424738884f,
                             0.04f, frameStep);
    if (applied) {
        sound_boost(player, movementProfile, body);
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
        Graphu64_EaseValueToward((f32 *)&((SharedPlayer *)player)->weaponOffset, -sinf(camera->yaw + 3.1415927f) * amount, rate, frameStep);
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
