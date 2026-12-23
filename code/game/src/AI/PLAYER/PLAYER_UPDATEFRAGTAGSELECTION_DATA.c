#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/PLAYER_RECORD_AND_FRAGTAG_VIEWS.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "GFX/PLAYER_UPDATEFRAGTAGSELECTION_DATA.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/ENTRYRECAT8V4.H"
#include "TYPES.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "GAME/BUILDDIRECTIONMATRIX.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"

extern void Playerai_ApplyPeriodicDamage(void *player, s32 period, s32 kind);

extern void *InstHdr_FindActorModelEntry(void *);

extern float g_frameElapsedTime;

/** Set up a player's starting lives from the game mode and character, then reset its respawn state. */









#include "COMMON/LONE/g_currentStagePreset.H"


extern int Player_GetLevelProgress(char *, int);

extern u8 g_playerHudSpriteMode;

extern s32 g_hudReferenceViewportWidth;



extern const struct ScalarPair g_playerEyeMarkerYawAndHeight;



extern void Player_BuildPlayerViewTransform(SharedPlayer *, Matrix *);

extern void Graphu64_GetMatrixTranslation(void *, void *);

extern void Graphu64_IdentityMatrix(Matrix *);

extern void TranslateMatrix(void *, f32, f32, f32);

extern void Graphu64_ConvertMatrixToFixed(void *, void *);

static inline void getEye(SharedPlayer *player, CVector3 *pos) {
    Matrix frame;

    if (((uintptr_t)(player->view))!= 0) {
#line 64
        *pos = ((GameplayCamera *)(player->view))->position;
#line 65
    } else {
        Player_BuildPlayerViewTransform(player, &frame);
        Graphu64_GetMatrixTranslation(&frame, pos);
    }
}

static inline float getYaw(void) {
    return g_playerEyeMarkerAngle * g_playerEyeMarkerYawAndHeight.first;
}

extern void Playerai_InitializePlayerHealth(void *player);

void Playerai_ApplyPeriodicHazardDamage(void *player, void *unused) {
    Playerai_ApplyPeriodicDamage(player, 5, 27);
}

void Playerai_UpdateModelBlend(void *actorView, void *bodyActor) {
    void *result;
    f32 t0;
    f32 t1;

    result = ((void *)(InstHdr_FindActorModelEntry(bodyActor)));
#line 87
    if (result != 0) {
        t0 = ((ModelBlend *)result)->blend;
        t1 = ((SharedPlayer *)actorView)->cameraHeightOffset;
        t0 = t0 - t1;
        t0 = t0 * g_playerModelBlendRate;
        t1 = t1 + t0;
        ((SharedPlayer *)actorView)->cameraHeightOffset = t1;
    }
}

void Playerai_UpdateCountdown(void *player) {
    f32 remainingTime;
    f32 previousTime;
    previousTime = (((SharedPlayer *) player)->powerupCountdown);
    if (previousTime > 0.0f) {
        remainingTime = previousTime - g_frameElapsedTime;
        (((SharedPlayer *) player)->powerupCountdown) = remainingTime;
        if (remainingTime < 0.0f) {
            (((SharedPlayer *) player)->powerupCountdown) = 0.0f;
        }
    }
}

void Playerai_InitializeLivesAndRespawn(SharedPlayer *player) {
    short state;

    if (g_gameSettings.local != 0) {
        if (g_gameSettings.controllerMode == 1 && player->computerControlled == 0) {
            player->laps = (unsigned char)Player_GetLevelProgress((char *)&g_localPlayerProfiles[player->playerIndex], ((Shared_PlayerSettingsRecord *)(player->record))->character) / 2 + 1;
#line 116
        }
        if (g_gameSettings.controllerMode == 4 && player->computerControlled == 0 && ((Course *)(g_currentStagePreset)) != 0) {
            player->laps = ((Course *)(g_currentStagePreset))->laps;
        }
        state = 1;
    } else {
        state = 3;
    }
    player->runType = state;
    player->roundResetWordB = 0;
}

void Playerai_DrawHudSprite1FC(char *player, char *view) {
    f32 x, y;
    f32 sx, sy;
    f32 bx, by;
    f32 t1, t2;
    f32 w;
    f32 screenX, screenY;


    x = ((GameplayCamera *)view)->viewWidth;
    sx = x / (f32) g_hudReferenceViewportWidth;
    bx = sx * g_playerHudSprite1FCOffset;

    y = ((GameplayCamera *)view)->viewHeight;
    sy = y / (f32) g_hudReferenceViewportHeight;
    by = sy * g_playerHudSprite1FCOffset;

    t1 = ((GameplayCamera *)view)->viewLeft + x;
    t2 = ((GameplayCamera *)view)->viewTop + y;
    w = ((SharedPlayer *)player)->targetTimer;

    screenX = t1 + bx;
    screenY = t2 + by;

    OnScreen_DrawSpriteResource(508, (s32) w, screenX, screenY, sx, sy, 1, (0xffffff00u | (u8)(g_playerHudSpriteMode)));
}

void Playerai_DrawHudSprite1FB(void *unusedPlayer, GameplayCamera *viewport)
{
  f32 x;
  f32 y;
  f32 ax;
  f32 ay;
  f32 sx;
  f32 sy;
  f32 bx;
  f32 by;
  f32 screenX;
  f32 screenY;
  x = viewport->viewWidth;
  ax = x * g_playerHudSprite1FBCenterScale;
  y = viewport->viewHeight;
  ay = y * g_playerHudSprite1FBCenterScale;
  sx = x / ((f32) g_hudReferenceViewportWidth);
  bx = sx * g_playerHudSprite1FBOffset;
  sy = y / ((f32) g_hudReferenceViewportHeight);
  by = sy * g_playerHudSprite1FBOffset;
  screenX = ((viewport->viewLeft) + ax) - bx;
  screenY = ((viewport->viewTop) + ay) - by;
  OnScreen_DrawSpriteResource(507, 0, viewport->viewLeft + ax - bx, screenY, sx, sy, 1, (0xffffff00u | (u8)(g_playerHudSpriteMode)));
}

void Playerai_DrawHudSprite201(char *player, char *view) {
    f32 x, y;
    f32 sx, sy;
    f32 bx, by, cz;
    f32 t1, t2;
    f32 w;
    f32 screenX, screenY;


    x = ((GameplayCamera *)view)->viewWidth;
    sx = x / (f32) g_hudReferenceViewportWidth;
    bx = sx * g_playerHudSprite201Offset;

    y = ((GameplayCamera *)view)->viewHeight;
    sy = y / (f32) g_hudReferenceViewportHeight;
    by = sy * g_playerHudSprite201Offset;

    cz = sy * g_playerHudSprite201HeightScale;

    t1 = ((GameplayCamera *)view)->viewLeft + x;
    t2 = ((GameplayCamera *)view)->viewTop + y;
    w = ((SharedPlayer *)player)->targetTimer;

    screenX = t1 + bx;
    screenY = t2 + by;

    OnScreen_DrawSpriteResource(513, (s32) w, screenX, screenY, sx, cz, 1, (0xffffff00u | (u8)(g_playerHudSpriteMode)));
}

void *Playerai_ResetProfileState(void *actorObject) {
    SharedPlayer *player = actorObject;
    Shared_PlayerSettingsRecord *p = ((Shared_PlayerSettingsRecord *)(player->record));
#line 215
    p->assigned = 0;
    return p;
}

s32 Playerai_IsRoundEndState(void *actorObject) {
    SharedPlayer *player = actorObject;
    s16 action;
    action = player->actionState;
    if ((action == 21) || (action == 19) || (action == 20)) {
        return 1;
    }
    return 0;
}

void Playerai_BuildEyeMarkerTransform(SharedPlayer *player) {
    Matrix mtx;
    CVector3 pos;

    getEye(player, &pos);
    Graphu64_IdentityMatrix(&mtx);
    BuildYawMatrix(&mtx, getYaw());
    TranslateMatrix(&mtx, pos.x, pos.y + g_playerEyeMarkerYawAndHeight.second, pos.z);
    Graphu64_ConvertMatrixToFixed(&mtx, &player->aimMarkerViews[g_lightingBufferIndex]);
}

void *Playerai_GetEligiblePlayerByIndex(void *playerWorld, u32 eligiblePlayerIndex) {
    CPlayerPool *world = playerWorld;
    SharedPlayer *actor;
    s32 eligibleOrdinal;

    actor = 0;
    eligibleOrdinal = 0;
    if (eligiblePlayerIndex < 8U) {
        actor = (SharedPlayer *)(world->m_ActiveList.head);
        if (actor != 0) {
            do {
                if ((u8)((Shared_PlayerSettingsRecord *)(actor->record))->assigned == 0) {
                    if (eligibleOrdinal == (s32) eligiblePlayerIndex) {
                        return actor;
                    }
                    eligibleOrdinal += 1;
                }
                actor = ((SharedPlayer *)(actor->next));
            } while (actor != 0);
        }
    }
    return actor;
}

void Playerai_ClearPlayerResetFlags(char *object) {
    CPlayerPool *world = (CPlayerPool *)object;
    SharedPlayer *record = (SharedPlayer *)(world->m_ActiveList.head);
    while (record != 0) {
        Shared_PlayerSettingsRecord *nested = ((Shared_PlayerSettingsRecord *)(record->record));
        if ((u8)nested->assigned == 1) {
            nested->assigned = 0;
        }
        record = ((SharedPlayer *)(record->next));
    }
}

void Playerai_ResetAllPlayerHealth(void *object) {
    CPlayerPool *world = (CPlayerPool *)object;
    SharedPlayer *record = (SharedPlayer *)(world->m_ActiveList.head);
    if (record != 0) {
        do {
            ((Shared_PlayerSettingsRecord *)(record->record))->fragTagEnabled = 0;
            Playerai_InitializePlayerHealth(record);
            record = ((SharedPlayer *)(record->next));
        } while (record != 0);
    }
}

s32 Playerai_CountEligiblePlayers(char *object) {
    CPlayerPool *world = (CPlayerPool *)object;
    SharedPlayer *record = (SharedPlayer *)(world->m_ActiveList.head);
    s32 count = 0;
    while (record != 0) {
        Shared_PlayerSettingsRecord *nested = ((Shared_PlayerSettingsRecord *)(record->record));
        if ((u8)nested->assigned == 0) {
            count += 1;
        }
        record = ((SharedPlayer *)(record->next));
    }
    return count;
}

s32 Playerai_CountActivePlayers(char *object) {
    CPlayerPool *world = (CPlayerPool *)object;
    SharedPlayer *record = (SharedPlayer *)(world->m_ActiveList.head);
    s32 count = 0;
    while (record != 0) {
        if (record->controlKind != 0) {
            count += 1;
        }
        record = ((SharedPlayer *)(record->next));
    }
    return count;
}
