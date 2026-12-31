#include <string.h>
#include "ui/screens/pause_ids.h"
#include "ui/menu_transition.h"
#include "PORT/DEATH_STAGE.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/NET_SEAM.H"
#include "PORT/PLAYER_COMMAND.H"
#include "PORT/PLAYER_EYE.H"
#include "PORT/TRIAL_PARTNER.H"
#include "PORT/MOUSE_LOOK.H"
#include "input/in_look.h"
#include "input/in_plugin.h"
#include "COMMON/FIXED_STEP.H"
#include <math.h>
#include "AI/PLAYER/PLAYER_BUILDPLAYERVIEWTRANSFORM.H"
extern void ContPad_BuildControllerState(void *, void *);
#include "COMMON/BRAIN.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "include_asm.h"
#include "COMMON/OBJ.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/GROUP.H"
#include "COMMON/RESERVED_SHARED_DECLARATIONS.H"
#include "TYPES.H"
#include "COMMON/VIEWFLAGS.H"
#include "FRONTEND/FRONTEND_OPENGAMEPLAYFRONTEND.H"
#include "RESMGR/X_PLUS.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/S2.H"
#include "COMMON/PLAYER_ACTION_AND_POSE_VIEWS.H"
#include "COMMON/SHARED_GAMESLOT.H"

/* 800C7C6C.CPP */

/* 80225D10_3.CPP */
/** Allocate and clear the player array and its per-player state blocks, linking each player to its block. */
extern void **Cache_AllocateResource(int, int, int, char *);

void Player_AllocPlayerList(PlayerList *list, int count) {
    const int playerSize = count * (int)sizeof(SharedPlayer);
    const int stateSize = count * (int)sizeof(AiController);
    char *states;
    void **handle;
    int i;

    Player_CommandReset(); /* a new player list is a new match */
    handle = Cache_AllocateResource(0, playerSize + stateSize, 35, s_playersText);
    list->handle = (void *)handle;
#line 36
    if (handle == 0) {
        list->players = 0;
        list->count = 0;
        return;
    }
    list->count = count;
    ((list->players) = (((void *)(*(void **)handle))));
#line 38
    states = ((char *)(list->players)) + playerSize;
#line 39
    memset(((void *)(list->players)), 0, (size_t)playerSize);
#line 40
    memset(states, 0, (size_t)stateSize);
    for (i = 0; i < count; i++) {
        ((SharedPlayer *)list->players)[i].aiController = (struct AiController *)(void *)(states + (size_t)i * sizeof(AiController));
#line 43
    }
}

/* Updates every player in a world for one frame unless the game state g_gameplayRoundState is 8 or 11: turns
   the world's spin at 0x40 by 5 degrees, then for each player in the list from 0x20 runs its body
   through ContPad_BuildControllerState, its team logic through
   Playerai_BuildEyeMarkerTransform when either team rule is set or it counts together with others in a run, its controls through Player_UpdateBodyMovementAndActions unless input is
   frozen by g_gameSession.simFrozen, and its camera through Player_UpdatePlayerCamera_PlayerBuildplayerviewtransform; a second pass opens the pause menu
   through Cinema_RequestSequenceFade for a paused player or one whose controller at 0x698 asks while a menu is
   possible, or otherwise starts the in-game menu for a live player with a view not already showing
   one (unless the match forbids it), before the match end check Playerai_UpdateRoundLimits and the world updates
   Player_UpdateFragTagSelection and Player_ReleaseWaitingPlayer run. */

extern void Playerai_BuildEyeMarkerTransform(SharedPlayer *);
extern void Player_UpdateBodyMovementAndActions(SharedPlayer *);
extern void Player_UpdatePlayerCamera(SharedPlayer *, SharedPlayer *);

extern s32 Control_IsStartPressed(struct ControllerProfile *);

extern s32 Menu_CountLiveNodes(void *head);

extern void Playerai_UpdateRoundLimits(CPlayerPool *);
extern void Player_UpdateFragTagSelection(CPlayerPool *);
extern void Player_ReleaseWaitingPlayer(CPlayerPool *);

/**
 * Tells whether bots alone play the match, however it was set up. Whoever holds a pad then watches it. A demo is no such match: a
 * press ends it.
 * @param world The player pool.
 * @return true when they do.
 */
static bool watched_match(const CPlayerPool *world) {
    if (g_gameSettings.counters.transitionActive != 0) {
        return false;
    }
    for (const SharedPlayer *player = (const SharedPlayer *)world->m_ActiveList.head; player;
         player = (const SharedPlayer *)player->next) {
        if (!player->computerControlled) {
            return false;
        }
    }
    return true;
}

/**
 * Tells whether Start was pressed on a pad that moves nobody in the match: the pad of an idle port, or one no player holds.
 * @param world The player pool.
 * @return true for such a press. A demo and a network match take none.
 */
static bool spare_start(const CPlayerPool *world) {
    const bool unheld = IN_ConsumeSpareStart(); /* taken every tick, so that no old press pauses a later match */
    if (g_gameSettings.counters.transitionActive != 0 || g_netSeam != NULL) {
        return false;
    }
    if (unheld) {
        return true;
    }
    for (int port = 0; port < IN_PLAYERS; port++) {
        const struct ControllerProfile *const pad = &g_controllerProfiles[port];
        bool moves = false;
        for (const SharedPlayer *player = (const SharedPlayer *)world->m_ActiveList.head; player;
             player = (const SharedPlayer *)player->next) {
            if ((const struct ControllerProfile *)player->controller == pad && !player->computerControlled) {
                moves = true;
            }
        }
        if (!moves && Control_IsStartPressed(&g_controllerProfiles[port]) != 0) {
            return true;
        }
    }
    return false;
}

/**
 * Tells whether the pause bay may open for a player: the match runs, nothing covers it and the player lives. Nobody waits for a
 * watched bot to come back, so the death dialog over its view holds no pause up.
 * @param player The player whose bay it is.
 * @param watched Whether bots alone play.
 * @return true when it may.
 */
static bool may_pause(const SharedPlayer *player, bool watched) {
    const struct GameplayCamera *const camera = (const struct GameplayCamera *)player->view;
    const bool held = g_netSeam != NULL /* no one stops a network match */ || G_FrontendActive();
    const bool written = menu_sweep_stage(MENU_COVER_RESULTS) != MENU_SWEEP_IDLE ||
                         Menu_CountLiveNodes(&g_gameSession.match.messages) != 0;
    const bool runs = g_gameSettings.counters.state == 0 || g_gameSettings.local == 0;
    const bool covered = !watched && camera != NULL && camera->messageList.list.count != 0;
    const bool shown = camera != NULL && !covered;
    const bool lives = watched || player->health != 0;
    if (held || written) {
        return false;
    }
    return runs && shown && lives;
}

/* Hands the turn of a mouse, a gyro or a modern stick to the command of its player. */
static void hand_look(SharedPlayer *player) {
    const int port = Port_LocalControllerPort((const struct ControllerProfile *)player->controller);
    if (((const Shared_PlayerSettingsRecord *)player->record)->profileMode == 2 && port >= 0) {
        const NativeMouseLook turn = IN_LookTakeStep(port);
        Player_CommandLook(player, turn.x, turn.y);
    }
}

/* Turns the spin of the world by five degrees each authored frame. */
static void turn_world_spin(CPlayerPool *world) {
    if (!Game_AuthoredFrameDue()) {
        return;
    }
    world->m_TriangleSpin += 5;
    if (world->m_TriangleSpin >= 360) {
        world->m_TriangleSpin = 0;
    }
}

/* Takes the command of a player from the death stage, the network or its pad. */
static void command_player(SharedPlayer *player, bool staged) {
    bool commanded = staged;
    if (!staged && g_netSeam != NULL) {
        commanded = g_netSeam->command(player);
    }
    if (commanded) {
        return;
    }
    ContPad_BuildControllerState((struct ControllerInput *)player->tuning, player);
    if (player->computerControlled == 0) {
        hand_look(player);
        Player_CommandPass(player); /* a bot passes its own after it thinks */
    }
}

static void run_player(SharedPlayer *player, bool staged) {
    const CGameStatus *const rules = &g_gameSettings.counters;
    command_player(player, staged);
    if (rules->teams != 0 || G_CaptureRuns() || Seat_CountsTogether(player->record)) {
        Playerai_BuildEyeMarkerTransform(player);
    }
    if (g_gameSession.simFrozen == 0) {
        Player_UpdateBodyMovementAndActions(player);
    }
    Player_UpdatePlayerCamera(player, player);
}

/* Skips a sequence or opens the pause bay for the player that asks for it. */
static void answer_start(SharedPlayer *player, bool watched, bool spare) {
    /* A pad that moves nobody speaks for the people, and for the bots with a view where there are none. */
    const bool own = Control_IsStartPressed((struct ControllerProfile *)(player->controller)) != 0;
    const bool speaks = watched || !player->computerControlled;
    const bool spoken = spare && player->view && speaks;
    if (Cinema_IsSequenceActive() != 0 && ((u32)player->actionFlags & 0x8000u)) {
        Cinema_RequestSequenceFade();
        return;
    }
    if (!own && !spoken) {
        return;
    }
    if (Cinema_IsSequenceActive() != 0 || Cinema_HasSequenceResource() != 0) {
        Cinema_RequestSequenceFade();
    } else if (may_pause(player, watched)) {
        player->selection = -1;
        player->choice = -1;
        Frontend_OpenGameplayFrontend(player->record);
    }
}

void Player_UpdateWorldPlayers(CPlayerPool *world) {
    if (g_gameSettings.state == 11 || g_gameSettings.state == 8) {
        return;
    }
    turn_world_spin(world);
    const bool staged = G_DeathStageStep();
    for (SharedPlayer *player = world->m_ActiveList.head; player != 0; player = (SharedPlayer *)player->next) {
        run_player(player, staged);
    }
    if (g_netSeam != NULL) {
        g_netSeam->follow();
        /* No camera track holds a network match, as if someone pressed the button that skips it. */
        Cinema_RequestSequenceFade();
    }
    const bool watched = watched_match(world), spare = spare_start(world);
    for (SharedPlayer *player = world->m_ActiveList.head; player != 0; player = (SharedPlayer *)player->next) {
        answer_start(player, watched, spare);
    }
    if (!Net_SeamShadow()) { /* the host decides the round */
        Playerai_UpdateRoundLimits(world);
        Player_UpdateFragTagSelection(world);
        Player_ReleaseWaitingPlayer(world);
    }
}

extern void MultiplyQuaternions(CQuatern *out, CQuatern *a, CQuatern *b);

void Player_BuildPlayerOrientation(SharedPlayer *player, CQuatern *output)
{
    CQuatern pitchRotation;
    CQuatern yawRotation;
    CQuatern rollRotation;
    CQuatern orientation;
    CQuatern pitchYaw;
    CQuatern oriented;
    f32 pitch, yaw, roll, scale, heading;
    f32 rollAngle, pitchAngle, yawAngle;
    pitch = player->pitch + player->sway[0] - player->viewPitch;
    yaw = player->kickPitch + player->sway[1];
    roll = player->strideRoll + player->sway[2];
    heading = player->actor.yaw;
    scale = 0.5f;
    rollAngle = roll * scale;
    orientation = player->actor.rotation;
    g_turretAimSine = sinf(rollAngle);
    rollRotation.x = 0.0f;
    rollRotation.y = 0.0f;
    rollRotation.z = g_turretAimSine;
    rollRotation.w = cosf(rollAngle);
    pitchAngle = pitch * scale;
    g_turretAimSine = sinf(pitchAngle);
    pitchRotation.x = g_turretAimSine;
    pitchRotation.y = 0.0f;
    pitchRotation.z = 0.0f;
    pitchRotation.w = cosf(pitchAngle);
    yawAngle = (heading + yaw) * scale;
    g_turretAimSine = sinf(yawAngle);
    yawRotation.x = 0.0f;
    yawRotation.y = g_turretAimSine;
    yawRotation.z = 0.0f;
    yawRotation.w = cosf(yawAngle);
    MultiplyQuaternions(&pitchYaw, &pitchRotation, &yawRotation);
    MultiplyQuaternions(&oriented, &pitchYaw, &orientation);
    MultiplyQuaternions(output, &rollRotation, &oriented);
}

extern void MatrixFromQuaternion(f32 *, f32 *);
extern void Graphu64_BuildTranslationMatrix(f32 matrix[4][4], f32 x, f32 y, f32 z);
extern void Graphu64_MultiplyAffineMatrices(f32 out[4][4], f32 a[4][4], f32 b[4][4]);
/* Builds a player view matrix: the eye height (Player_EyeHeight) and the view pitch, yaw and roll (each with its kick and sway, the pitch less the
   head bob) become one half-angle quaternion per axis, combined roll * (pitch * yaw), then the
   matrix is rotation * eye-height lift * body orientation * translation to the player position plus
   its side and forward weapon offsets. */
void Player_BuildPlayerViewTransform(SharedPlayer *player, f32 out[4][4])
{
    CQuatern pitchRotation;
    CQuatern yawRotation;
    CQuatern rollRotation;
    CQuatern orientation;
    CQuatern pitchYaw;
    CQuatern rotation;
    f32 viewRotation[4][4];
    f32 lift[4][4];
    f32 bodyRotation[4][4];
    f32 placement[4][4];
    f32 lifted[4][4];
    f32 oriented[4][4];
    f32 height, pitch, yaw, roll, x, y, z, scale, heading;
    f32 rollAngle, pitchAngle, yawAngle;
    pitch = player->pitch + player->sway[0] - player->viewPitch;
    yaw = player->kickPitch + player->sway[1];
    roll = player->strideRoll + player->sway[2];
    x = player->actor.position0.x + player->weaponOffset.x;
    z = player->actor.position0.z + player->weaponOffset.z;
    heading = player->actor.yaw;
    y = player->actor.position0.y;
    height = Player_EyeHeight(player, 0.0f);
    scale = 0.5f;
    rollAngle = roll * scale;
    orientation = player->actor.rotation;
    g_turretAimSine = sinf(rollAngle);
    rollRotation.x = 0.0f;
    rollRotation.y = 0.0f;
    rollRotation.z = g_turretAimSine;
    rollRotation.w = cosf(rollAngle);
    pitchAngle = pitch * scale;
    g_turretAimSine = sinf(pitchAngle);
    pitchRotation.x = g_turretAimSine;
    pitchRotation.y = 0.0f;
    pitchRotation.z = 0.0f;
    pitchRotation.w = cosf(pitchAngle);
    yawAngle = (heading + yaw) * scale;
    g_turretAimSine = sinf(yawAngle);
    yawRotation.x = 0.0f;
    yawRotation.y = g_turretAimSine;
    yawRotation.z = 0.0f;
    yawRotation.w = cosf(yawAngle);
    MultiplyQuaternions(&pitchYaw, &pitchRotation, &yawRotation);
    MultiplyQuaternions(&rotation, &rollRotation, &pitchYaw);
    MatrixFromQuaternion(&rotation.x, (f32 *)viewRotation);
    Graphu64_BuildTranslationMatrix(lift, 0.0f, height, 0.0f);
    MatrixFromQuaternion(&orientation.x, (f32 *)bodyRotation);
    Graphu64_MultiplyAffineMatrices(lifted, viewRotation, lift);
    Graphu64_MultiplyAffineMatrices(oriented, lifted, bodyRotation);
    Graphu64_BuildTranslationMatrix(placement, x, y, z);
    Graphu64_MultiplyAffineMatrices(out, oriented, placement);
}
