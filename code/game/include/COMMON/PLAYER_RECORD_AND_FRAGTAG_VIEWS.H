#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_PLAYER_RECORD_AND_FRAGTAG_VIEWS_H
#define COMMON_PLAYER_RECORD_AND_FRAGTAG_VIEWS_H
struct GameplayCamera;
#ifndef PLAYERAI_RECORD_AND_HUD_DECLARATIONS_H
#define PLAYERAI_RECORD_AND_HUD_DECLARATIONS_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJRECV5.H"
extern void *Playerai_ResetProfileState(void *actorObject);


extern float g_playerHudSprite1FBCenterScale;

struct SharedPlayer;
extern int Playerai_SelectedWeaponUsesAmmo(struct SharedPlayer *actor);

struct FragTagMatchRulesView;
typedef struct FragTagMatchRulesView FragTagMatchRulesView;



extern float g_playerHudSprite1FBOffset;





extern void *Playerai_GetEligiblePlayerByIndex(void *playerWorld, u32 eligiblePlayerIndex);

extern void Playerai_UpdateCountdown(void *player);

extern void Playerai_DrawHudSprite1FB(void *unusedPlayer, struct GameplayCamera *viewport);


struct FragTagMatchRulesView;
struct FragTagMatchRulesView {
    char pad0[0xD];
    unsigned char mode;
    char padE[0x1D - 0xE];
    unsigned char started;
};







extern float g_playerJumpInputDelayLimit;

extern int Player_IsClockPaused(void);

extern float g_playerModelBlendRate;




extern float g_playerHudSprite201Offset;







extern float g_playerHudSprite201HeightScale;





extern void Playerai_UpdateHeldWeaponModel(struct SharedPlayer *actor);



extern void Playerai_InitializeLivesAndRespawn(SharedPlayer *player);



extern float g_playerHudSprite1FCOffset;


extern void Player_InitRecordDefaults(void * record);

typedef struct PlayerRecordDefaultsView {
    int firstKey;
    int secondKey;
    int resetState;
    char padC[0x90 - 0xC];
    float initialVectorX;
    float initialVectorY;
    float initialVectorZ;
    int vectorState;
    float scalarValue;
    int scalarState;
    int reservedState;
    float defaultFirstFloat;
    float defaultSecondFloat;
    int reservedStateOne;
    int reservedStateTwo;
} PlayerRecordDefaultsView;

struct SharedPlayer;
extern void Playerai_ApplyDamageOverTime(struct SharedPlayer *player, void *source);

extern s32 Playerai_IsRoundEndState(void *);

extern int g_playerEyeMarkerAngle;

#endif
#if defined(__has_include)
#endif
#endif
