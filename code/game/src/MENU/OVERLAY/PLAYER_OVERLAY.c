/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The overlay over the view of a player who fell. See PORT/PLAYER_OVERLAY.H.
 */
#include <stddef.h>

#include "TYPES.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/KILL_LINE.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "ENGINE/CONTROL/CONTROL.H"
#include "MENU/PLAYER_STATUS_TEXT.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/HUMAN_SEAT.H"
#include "PORT/NET_SEAM.H"
#include "PORT/PLAYER_OVERLAY.H"
#include "ui/screens/match_overlay.h"

extern s32 Playerai_IsPlayerInactive(void *player);
extern void Player_PlacePlayerForRound(SharedPlayer *player);
extern void Match_ResetMatchControllerState(void *match);

/** The share an overlay comes in or goes out by in a thirtieth of a second. */
static constexpr f32 FADE_STEP = 0.4f;
/** The thirtieths of a second a person who touches nothing stays down. */
enum { IDLE_FRAMES = 76 };
/** The lines of one kind the cartridge picks from. */
enum { LINE_VARIANTS = 7 };

/** Lets the buttons of a pad go, so a press that opened or ended an overlay is not read again. */
static void release_buttons(struct ControllerProfile *pad) {
    pad->buttons = 0;
    pad->pressedButtons = 0;
    pad->history[1] = 0;
}

void PlayerOverlay_Open(GameplayCamera *camera, PlayerOverlayKind kind, SharedPlayer *player) {
    if (kind == PLAYER_OVERLAY_NONE || player == NULL || player->controller == NULL) {
        /* invariant: every player gets a controller when it enters a match, and Playerai_ResetPlayerAfterDeath names the overlay */
        G_Fatal("overlay %d of view %d opens over no player", (int)kind, (int)camera->index);
    }
    camera->overlay = (PlayerOverlay){.kind = kind, .player = player, .pad = player->controller};
    release_buttons(player->controller);
    if (kind == PLAYER_OVERLAY_KILLED) {
        player->roundResetWordA = 1;
    }
}

void PlayerOverlay_Clear(GameplayCamera *camera) {
    if (PlayerOverlay_Up(&camera->overlay)) {
        release_buttons(camera->overlay.pad);
    }
    camera->overlay = (PlayerOverlay){0};
}

static bool round_over(const CGameStatus *state) {
    return state->round || state->elapsed || state->state;
}

/** True once a person has pressed any button on an overlay that stands. */
static bool pressed_to_respawn(const PlayerOverlay *overlay) {
    const bool pressed = ((u32)overlay->pad->pressedButtons & 0xFFFFu) != 0;
    return overlay->phase == PLAYER_OVERLAY_STANDS && pressed && Player_IsHumanSeat(overlay->player);
}

/** Counts the wait of a person who touches nothing. Returns true once it is over. */
static bool idle_wait_over(SharedPlayer *player) {
    if (!Player_IsHumanSeat(player) || Playerai_IsPlayerInactive(player) == 0) {
        return false;
    }
    player->lapTimer += Game_TimerStep(&player->idleSeconds, (float)g_tickSeconds, Game_StepSeconds(GAME_AUTHORED_STEP)) ? 1 : 0;
    return player->lapTimer >= IDLE_FRAMES;
}

/** Brings a person back who asks for it or waited long enough. Returns true when the player is back or the round is over. */
static bool death_is_over(const PlayerOverlay *overlay) {
    SharedPlayer *const player = overlay->player;
    const bool over = round_over(&g_gameSettings.counters);
    if (Net_SeamShadow()) {
        /* The host brings the fighter back, and the overlay goes when it has. */
        return player->health != 0 || over;
    }
    if (idle_wait_over(player) || pressed_to_respawn(overlay)) {
        Player_PlacePlayerForRound(player);
        return true;
    }
    /* A bot comes back by its own timer. */
    const bool bot_is_back = !Player_IsHumanSeat(player) && player->health != 0;
    return over || bot_is_back;
}

/** Counts the timer of a lost game down and ends the match once it is out. Returns true from then on. */
static bool game_is_over(void) {
    CGameStatus *const state = &g_gameSettings.counters;
    const bool out = state->m_GameOverTimer <= 0.0f;
    if (out) {
        Match_ResetMatchControllerState(&g_gameSession);
    }
    const f32 left = state->m_GameOverTimer - g_frameElapsedTime;
    state->m_GameOverTimer = left < 0.0f ? 0.0f : left;
    return out;
}

/** Moves the overlay on its way by one step, thirty a second. Returns true once its last frame is over. */
static bool step_phase(PlayerOverlay *overlay) {
    switch (overlay->phase) {
    case PLAYER_OVERLAY_WAITS:
        overlay->phase = PLAYER_OVERLAY_ENTERS;
        return false;
    case PLAYER_OVERLAY_ENTERS:
        overlay->share += FADE_STEP;
        if (overlay->share >= 1.0f) {
            overlay->share = 1.0f;
            overlay->phase = PLAYER_OVERLAY_STANDS;
        }
        return false;
    case PLAYER_OVERLAY_FADES:
        overlay->share -= FADE_STEP;
        if (overlay->share <= 0.0f) {
            overlay->share = 0.0f;
            overlay->phase = PLAYER_OVERLAY_ENDS;
        }
        return false;
    case PLAYER_OVERLAY_ENDS:
        return true;
    case PLAYER_OVERLAY_STANDS:
    default:
        return false;
    }
}

/** Reads the answer of a player who is asked to go on. YES brings the player back. NO ends its part in the match. */
static void read_answer(PlayerOverlay *overlay) {
    SharedPlayer *const player = overlay->player;
    /* With two answers the cursor goes to the other one either way. */
    if (Control_IsNavUp(overlay->pad) != 0 || Control_IsNavDown(overlay->pad) != 0) {
        overlay->no = !overlay->no;
    }
    if (overlay->phase != PLAYER_OVERLAY_STANDS || Control_IsAButtonPressed(overlay->pad) == 0) {
        return;
    }
    if (!overlay->no) {
        Player_PlacePlayerForRound(player);
    } else if (g_sessionOptionResetMode == 1) {
        Match_ResetMatchControllerState(&g_gameSession);
    } else {
        player->controlKind = 0;
    }
    overlay->phase = PLAYER_OVERLAY_FADES;
}

/** Tells whether the overlay has nothing left to wait for. One that asks waits for its answer. */
static bool is_over(const PlayerOverlay *overlay) {
    if (overlay->kind == PLAYER_OVERLAY_KILLED) {
        return death_is_over(overlay);
    }
    return overlay->kind == PLAYER_OVERLAY_GAME_OVER && game_is_over();
}

void PlayerOverlay_Update(GameplayCamera *camera) {
    PlayerOverlay *const overlay = &camera->overlay;
    if (!PlayerOverlay_Up(overlay)) {
        return;
    }
    const bool over = overlay->phase < PLAYER_OVERLAY_FADES && is_over(overlay);
    if (Game_TimerStep(&overlay->player->overlaySeconds, (float)g_tickSeconds, Game_StepSeconds(GAME_AUTHORED_STEP)) && step_phase(overlay)) {
        PlayerOverlay_Clear(camera);
        return;
    }
    if (overlay->phase >= PLAYER_OVERLAY_FADES) {
        return;
    }
    if (over) {
        overlay->phase = PLAYER_OVERLAY_ENDS;
    } else if (overlay->kind == PLAYER_OVERLAY_CONTINUE) {
        read_answer(overlay);
    }
}

/** Writes how a player died: one line for a player who fragged itself, else one of seven by the variant drawn at the death, with
 * the name of the killer or, for a death by the arena, with none. */
static void write_line(char line[MATCH_OVERLAY_LINE], const SharedPlayer *player) {
    const SharedPlayer *const killer = player->lastKiller;
    if (killer == player) {
        Player_FormatKillStatus(line, MATCH_OVERLAY_LINE, playerStatusText0(), NULL);
        return;
    }
    const char *const byKiller[LINE_VARIANTS] = {playerStatusText1(), playerStatusText2(), playerStatusText3(),
                                                 playerStatusText4(), playerStatusText5(), playerStatusText6(),
                                                 playerStatusText7()};
    const char *const byArena[LINE_VARIANTS] = {playerStatusText8(),  playerStatusText9(),  playerStatusText10(),
                                                playerStatusText11(), playerStatusText12(), playerStatusText13(),
                                                playerStatusText14()};
    const u32 variant = (u32)player->deathReactionVariant % LINE_VARIANTS;
    if (killer != NULL) {
        Player_FormatKillStatus(line, MATCH_OVERLAY_LINE, byKiller[variant], Fighter_Label(killer->record));
    } else {
        Player_FormatKillStatus(line, MATCH_OVERLAY_LINE, byArena[variant], NULL);
    }
}

void PlayerOverlay_Show(const GameplayCamera *camera) {
    static const MatchOverlayKind shown[] = {[PLAYER_OVERLAY_KILLED] = MATCH_OVERLAY_KILLED,
                                             [PLAYER_OVERLAY_CONTINUE] = MATCH_OVERLAY_CONTINUE,
                                             [PLAYER_OVERLAY_GAME_OVER] = MATCH_OVERLAY_GAME_OVER};
    const PlayerOverlay *const overlay = &camera->overlay;
    if (!PlayerOverlay_Up(overlay)) {
        return;
    }
    char line[MATCH_OVERLAY_LINE] = "";
    if (overlay->kind == PLAYER_OVERLAY_KILLED) {
        write_line(line, overlay->player);
    }
    uint32_t width = 0;
    uint32_t height = 0;
    Hud_TargetSize(&width, &height);
    const MatchOverlay picture = {.kind = shown[overlay->kind],
                                  .line = line,
                                  .prompt = Player_IsHumanSeat(overlay->player) != 0,
                                  .no = overlay->no,
                                  .share = overlay->share};
    const MatchOverlayView view = {.view = camera->index,
                                   .box = {Hud_TargetX(camera->viewLeft), Hud_TargetY(camera->viewTop),
                                           Hud_TargetX(camera->viewLeft + camera->viewWidth),
                                           Hud_TargetY(camera->viewTop + camera->viewHeight)},
                                   .target_w = (float)width,
                                   .target_h = (float)height};
    if (!MatchOverlay_Show(&picture, &view)) {
        /* invariant: a camera has a number below COM_SEAT_MAX and a view with an area, and every line of a death has words */
        G_Fatal("the overlay %d of view %d has no picture", (int)overlay->kind, (int)camera->index);
    }
}
