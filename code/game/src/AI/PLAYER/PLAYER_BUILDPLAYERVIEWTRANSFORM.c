#include <string.h>
#include "PORT/MENU_SEAM.H"
#include <math.h>
extern void ContPad_BuildControllerState(void *, void *);
#include "COMMON/BRAIN.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "include_asm.h"
#include "COMMON/OBJ.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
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
    int playerSize = count * sizeof(SharedPlayer);
    int stateSize = count * sizeof(Brain);
    char *states;
    void **handle;
    int i;

    handle = Cache_AllocateResource(0, playerSize + stateSize, 35, s_playersText);
    ((list->handle) = (handle));
#line 36
    list->count = count;
    ((list->players) = (((void *)(*(void **)handle))));
#line 38
    states = ((char *)(list->players)) + playerSize;
#line 39
    memset(((void *)(list->players)), 0, playerSize);
#line 40
    memset(states, 0, stateSize);
    for (i = 0; i < count; i++) {
        ((SharedPlayer *)list->players)[i].aiController = states + i * sizeof(Brain);
#line 43
    }
}

/* Updates every player in a world for one frame unless the game state g_gameplayRoundState is 8 or 11: turns
   the world's spin at 0x40 by 5 degrees, then for each player in the list from 0x20 runs its body
   through ContPad_BuildControllerState (restoring the frame time g_frameElapsedTime it may change), its team logic through
   Playerai_BuildEyeMarkerTransform when either team rule is set, its controls through Player_UpdateBodyMovementAndActions unless input is
   frozen by g_simpleObjectPauseState, and its camera through Player_UpdatePlayerCamera_PlayerBuildplayerviewtransform; a second pass opens the pause menu
   through Cinema_RequestSequenceFade for a paused player or one whose controller at 0x698 asks while a menu is
   possible, or otherwise starts the in-game menu for a live player with a view not already showing
   one (unless the match forbids it), before the match end check Playerai_UpdateRoundLimits and the world updates
   Player_UpdateFragTagSelection and Player_ReleaseWaitingPlayer run and the frame time is restored. */

extern float g_frameElapsedTime;
extern void Playerai_BuildEyeMarkerTransform(SharedPlayer *);
extern void Player_UpdateBodyMovementAndActions(SharedPlayer *);
extern void Player_UpdatePlayerCamera(SharedPlayer *, SharedPlayer *);

extern s32 Control_IsStartPressed(struct ControllerProfile *);

extern s32 Menu_CountLiveNodes(void *head);
extern void TeamSelect_EmptyWeaponWheelHook(void);

extern void Playerai_UpdateRoundLimits(WorldWeaponsUpdateWorldPlayers *);
extern void Player_UpdateFragTagSelection(WorldWeaponsUpdateWorldPlayers *);
extern void Player_ReleaseWaitingPlayer(WorldWeaponsUpdateWorldPlayers *);

void Player_UpdateWorldPlayers(WorldWeaponsUpdateWorldPlayers *world) {
    f32 frameTime;
    SharedPlayer *player;
    Rules *rules;

    if (g_gameSettings.state != 11 && g_gameSettings.state != 8) {
        frameTime = g_frameElapsedTime;
        world->spin += 5;
        if (world->spin >= 360) {
            world->spin = 0;
        }
        rules = &g_gameSettings.counters;
        for (player = ((SharedPlayer *)(((CPlayerPool *)world)->m_ActiveList.head)); player != 0; player = ((SharedPlayer *)(((SharedPlayer *)player)->next))) {
#line 86
            ContPad_BuildControllerState((struct ControllerInput *)((SharedPlayer *)player)->tuning, (Player *)player);
            g_frameElapsedTime = frameTime;
            if (rules->teams != 0 || rules->teamRule != 0) {
                Playerai_BuildEyeMarkerTransform(player);
            }
            if (g_gameSession.clockPaused == 0) {
                Player_UpdateBodyMovementAndActions(player);
            }
            Player_UpdatePlayerCamera(player, player);
        }
        for (player = ((SharedPlayer *)(((CPlayerPool *)world)->m_ActiveList.head)); player != 0; player = ((SharedPlayer *)(((SharedPlayer *)player)->next))) {
#line 97
            if (Cinema_IsSequenceActive() != 0 && (player->actionFlags & 0x8000)) {
                Cinema_RequestSequenceFade();
            } else if (Control_IsStartPressed(((struct ControllerProfile *)(((SharedPlayer *)player)->controller))) != 0) {
#line 100
                if (Cinema_IsSequenceActive() != 0 || Cinema_HasSequenceResource() != 0) {
                    Cinema_RequestSequenceFade();
                } else if (!G_FrontendActive() && Menu_CountLiveNodes(&g_gameSession.match.messages) == 0 && ((SharedPlayer *)player)->health != 0
                           && ((uintptr_t)(((SharedPlayer *)player)->view))!= 0 && ((struct GameplayCamera *)(((SharedPlayer *)player)->view))->sceneEffects.entries == 0
#line 104
                           && (g_gameSettings.counters.state == 0 || g_gameSettings.local == 0)) {
                    g_gameSettings.gameplayMenuOpen = 1;
                    TeamSelect_EmptyWeaponWheelHook();
                    player->selection = -1;
                    player->choice = -1;
                    Frontend_OpenGameplayFrontend();
                }
            }
        }
        Playerai_UpdateRoundLimits(world);
        Player_UpdateFragTagSelection(world);
        Player_ReleaseWaitingPlayer(world);
        g_frameElapsedTime = frameTime;
    }
}

extern void MultiplyQuaternions(CQuatern *out, CQuatern *a, CQuatern *b);

void Player_BuildPlayerOrientation(Player *player, CQuatern *output)
{
    CQuatern pitchRotation;
    CQuatern yawRotation;
    CQuatern rollRotation;
    CQuatern orientation;
    CQuatern pitchYaw;
    CQuatern oriented;
    f32 pitch, yaw, roll, scale, heading;
    f32 rollAngle, pitchAngle, yawAngle;
    pitch = ((SharedPlayer *)player)->pitch + ((SharedPlayer *)player)->sway[0] - ((SharedPlayer *)player)->viewPitch;
    yaw = ((SharedPlayer *)player)->kickPitch + ((SharedPlayer *)player)->sway[1];
    roll = ((SharedPlayer *)player)->strideRoll + ((SharedPlayer *)player)->sway[2];
    heading = ((LevelActor *)player)->yaw;
    scale = 0.5f;
    rollAngle = roll * scale;
    orientation = ((LevelActor *)player)->rotation;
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
/* Builds a player view matrix: the eye height (base height plus camera offset less the crouch depth,
   at least 40.96) and the view pitch, yaw and roll (each with its kick and sway, the pitch less the
   head bob) become one half-angle quaternion per axis, combined roll * (pitch * yaw), then the
   matrix is rotation * eye-height lift * body orientation * translation to the player position plus
   its side and forward weapon offsets. */
void Player_BuildPlayerViewTransform(Player *player, f32 out[4][4])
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
    f32 eyeHeight, height, pitch, yaw, roll, x, y, z, scale, heading;
    f32 rollAngle, pitchAngle, yawAngle;
    eyeHeight = ((SharedPlayer *)player)->weaponOffset.y + ((SharedPlayer *)player)->cameraHeightOffset - ((SharedPlayer *)player)->crouch;
    pitch = ((SharedPlayer *)player)->pitch + ((SharedPlayer *)player)->sway[0] - ((SharedPlayer *)player)->viewPitch;
    yaw = ((SharedPlayer *)player)->kickPitch + ((SharedPlayer *)player)->sway[1];
    roll = ((SharedPlayer *)player)->strideRoll + ((SharedPlayer *)player)->sway[2];
    x = player->pos.x + ((SharedPlayer *)player)->weaponOffset.x;
    z = player->pos.z + ((SharedPlayer *)player)->weaponOffset.z;
    heading = ((LevelActor *)player)->yaw;
    y = player->pos.y;
    height = (eyeHeight < 40.96f) ? 40.96f : eyeHeight;
    scale = 0.5f;
    rollAngle = roll * scale;
    orientation = ((LevelActor *)player)->rotation;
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
    MatrixFromQuaternion(&rotation, viewRotation);
    Graphu64_BuildTranslationMatrix(lift, 0.0f, height, 0.0f);
    MatrixFromQuaternion(&orientation, bodyRotation);
    Graphu64_MultiplyAffineMatrices(lifted, viewRotation, lift);
    Graphu64_MultiplyAffineMatrices(oriented, lifted, bodyRotation);
    Graphu64_BuildTranslationMatrix(placement, x, y, z);
    Graphu64_MultiplyAffineMatrices(out, oriented, placement);
}
