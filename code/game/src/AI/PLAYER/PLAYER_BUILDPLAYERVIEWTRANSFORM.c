#include "PORT/STORAGE_VIEW.H"
extern void ContPad_BuildControllerState(void *, void *);
#include "COMMON/BRAIN.H"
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
#include "ENGINE/AUDIO/T2SOUNDELEMENT/SOUND_CONTEXT_CONTROL.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/S2.H"
#include "COMMON/PLAYER_ACTION_AND_POSE_VIEWS.H"

/* 800C7C6C.CPP */

/* 80225D10_3.CPP */
/** Allocate and clear the player array and its per-player state blocks, linking each player to its block. */
extern void **Cache_AllocateResource(int, int, int, char *);

void Player_AllocPlayerList(PlayerList *list, int count) {
    int playerSize = count * sizeof(Players);
    int stateSize = count * sizeof(Brain);
    char *states;
    void **handle;
    int i;

    handle = Cache_AllocateResource(0, playerSize + stateSize, 35, s_playersText);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(list->handle, handle);
#else
#line 35
    list->handle = handle;
#endif
#line 36
    list->count = count;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(list->players, GUEST_GET(*(N64cGuestPtr *)handle, void *));
#else
#line 37
    list->players = *handle;
#endif
#line 38
#if __SIZEOF_POINTER__ > 4
    states = GUEST_GET(list->players, char *) + playerSize;
#else
#line 38
    states = (char *)list->players + playerSize;
#endif
#line 39
#if __SIZEOF_POINTER__ > 4
    XPlus_FillMemory(GUEST_GET(list->players, void *), 0, playerSize);
#else
#line 39
    XPlus_FillMemory(list->players, 0, playerSize);
#endif
#line 40
    XPlus_FillMemory(states, 0, stateSize);
    for (i = 0; i < count; i++) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(list->players, Players *)[i].state, states + i * sizeof(Brain));
#else
#line 42
        list->players[i].state = states + i * sizeof(Brain);
#endif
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
#undef g_matchEndingTeamWheelClose
extern GUEST_PTR_FIELD(void *) g_matchEndingTeamWheelClose;
#define g_matchEndingTeamWheelClose STORAGE_VIEW(g_matchEndingTeamWheelClose, MenuWeaponsUpdateWorldPlayers)
extern unsigned char g_gameplayRoundState[];
#define g_gameplayRoundState STORAGE_VIEW(g_gameplayRoundState, Game)
extern void Playerai_BuildEyeMarkerTransform(SharedPlayer *);
extern void Player_UpdateBodyMovementAndActions(SharedPlayer *);
extern void Player_UpdatePlayerCamera(SharedPlayer *, SharedPlayer *);

extern s32 Control_IsStartPressed(Shared_Effect *);

extern s32 Tsmos_IsFrontendActive(void);
extern s32 Menu_CountLiveNodes(MenuWeaponsUpdateWorldPlayers *);
extern void TeamSelect_EmptyWeaponWheelHook(void);

extern void Playerai_UpdateRoundLimits(WorldWeaponsUpdateWorldPlayers *);
extern void Player_UpdateFragTagSelection(WorldWeaponsUpdateWorldPlayers *);
extern void Player_ReleaseWaitingPlayer(WorldWeaponsUpdateWorldPlayers *);

void Player_UpdateWorldPlayers(WorldWeaponsUpdateWorldPlayers *world) {
    f32 frameTime;
    SharedPlayer *player;
    Rules *rules;

    if (g_gameplayRoundState.state != 11 && g_gameplayRoundState.state != 8) {
        frameTime = g_frameElapsedTime;
        world->spin += 5;
        if (world->spin >= 360) {
            world->spin = 0;
        }
        rules = &g_gameplayRoundState.rules;
#if __SIZEOF_POINTER__ > 4
        for (player = GUEST_GET(world->players, SharedPlayer *); player != 0; player = GUEST_GET(player->views16E0.view16E0_2.next, SharedPlayer *)) {
#else
#line 85
        for (player = world->players; player != 0; player = player->views16E0.view16E0_2.next) {
#endif
#line 86
            ContPad_BuildControllerState((struct ControllerInput *)player->views5E8.view688_33.body, (Player *)player);
            g_frameElapsedTime = frameTime;
            if (rules->teams != 0 || rules->teamRule != 0) {
                Playerai_BuildEyeMarkerTransform(player);
            }
            if (g_gameSession.clockPaused == 0) {
                Player_UpdateBodyMovementAndActions(player);
            }
            Player_UpdatePlayerCamera(player, player);
        }
#if __SIZEOF_POINTER__ > 4
        for (player = GUEST_GET(world->players, SharedPlayer *); player != 0; player = GUEST_GET(player->views16E0.view16E0_2.next, SharedPlayer *)) {
#else
#line 96
        for (player = world->players; player != 0; player = player->views16E0.view16E0_2.next) {
#endif
#line 97
            if (Cinema_IsSequenceActive() != 0 && (player->views5E8.view6B0_48.state & 0x8000)) {
                Cinema_RequestSequenceFade();
#if __SIZEOF_POINTER__ > 4
            } else if (Control_IsStartPressed(GUEST_GET(player->views5E8.view698_36.controller, Shared_Effect *)) != 0) {
#else
#line 99
            } else if (Control_IsStartPressed(player->views5E8.view698_36.controller) != 0) {
#endif
#line 100
                if (Cinema_IsSequenceActive() != 0 || Cinema_HasSequenceResource() != 0) {
                    Cinema_RequestSequenceFade();
                } else if (Tsmos_IsFrontendActive() == 0 && Menu_CountLiveNodes(&g_matchEndingTeamWheelClose) == 0 && player->views5E4.view5E4_3.alive != 0
#if __SIZEOF_POINTER__ > 4
                           && GUEST_GET_WORD(player->views5DC.view5DC_2.view)!= 0 && GUEST_GET(player->views5DC.view5DC_2.view, struct View *)->shieldActive == 0
#else
#line 103
                           && player->views5DC.view5DC_2.view != 0 && player->views5DC.view5DC_2.view->shieldActive == 0
#endif
#line 104
                           && ((&g_matchEndingTeamWheelClose.rules)->locked == 0 || g_matchEndingTeamWheelClose.allowed == 0)) {
                    g_matchEndingTeamWheelClose.open = 1;
                    SoundElement_EnableMusicGainOverride();
                    SoundElement_DisablePeriodicSound();
                    TeamSelect_EmptyWeaponWheelHook();
                    player->views5E8.viewF54_132.selection = -1;
                    player->views5E8.viewF90_134.choice = -1;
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
    pitch = player->pitchOffset + player->sway[0] - player->state708;
    yaw = player->kickYaw + player->sway[1];
    roll = player->lean + player->sway[2];
    heading = player->heading;
    scale = 0.5f;
    rollAngle = roll * scale;
    orientation = player->orientation;
    g_turretAimSine = Gu_Sinf(rollAngle);
    rollRotation.x = 0.0f;
    rollRotation.y = 0.0f;
    rollRotation.z = g_turretAimSine;
    rollRotation.w = Math_Cosf(rollAngle);
    pitchAngle = pitch * scale;
    g_turretAimSine = Gu_Sinf(pitchAngle);
    pitchRotation.x = g_turretAimSine;
    pitchRotation.y = 0.0f;
    pitchRotation.z = 0.0f;
    pitchRotation.w = Math_Cosf(pitchAngle);
    yawAngle = (heading + yaw) * scale;
    g_turretAimSine = Gu_Sinf(yawAngle);
    yawRotation.x = 0.0f;
    yawRotation.y = g_turretAimSine;
    yawRotation.z = 0.0f;
    yawRotation.w = Math_Cosf(yawAngle);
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
    eyeHeight = player->baseHeight + player->cameraOffset - player->crouchDepth;
    pitch = player->pitchOffset + player->sway[0] - player->state708;
    yaw = player->kickYaw + player->sway[1];
    roll = player->lean + player->sway[2];
    x = player->pos.x + player->sideOffset;
    z = player->pos.z + player->forwardOffset;
    heading = player->heading;
    y = player->pos.y;
    height = (eyeHeight < 40.96f) ? 40.96f : eyeHeight;
    scale = 0.5f;
    rollAngle = roll * scale;
    orientation = player->orientation;
    g_turretAimSine = Gu_Sinf(rollAngle);
    rollRotation.x = 0.0f;
    rollRotation.y = 0.0f;
    rollRotation.z = g_turretAimSine;
    rollRotation.w = Math_Cosf(rollAngle);
    pitchAngle = pitch * scale;
    g_turretAimSine = Gu_Sinf(pitchAngle);
    pitchRotation.x = g_turretAimSine;
    pitchRotation.y = 0.0f;
    pitchRotation.z = 0.0f;
    pitchRotation.w = Math_Cosf(pitchAngle);
    yawAngle = (heading + yaw) * scale;
    g_turretAimSine = Gu_Sinf(yawAngle);
    yawRotation.x = 0.0f;
    yawRotation.y = g_turretAimSine;
    yawRotation.z = 0.0f;
    yawRotation.w = Math_Cosf(yawAngle);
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
