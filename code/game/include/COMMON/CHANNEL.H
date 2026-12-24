#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_CHANNEL_H
#define COMMON_CHANNEL_H
struct Channel;
#ifndef COMMON_CHANNEL_INNER_H
#define COMMON_CHANNEL_INNER_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
struct ScreenMessageOwner;
extern void Gsky_ReleaseScreenMessageRendering(struct ScreenMessageOwner *owner);


extern float k_screenMessageChannelLevelScale;



extern float k_screenMessageWaveLevelScale;

extern float k_floorSurfaceLowerDistance;

extern void Gsky_SetShakeChannel(struct Channel *channel, float inputLevel, int waveMode);




struct GameplayCamera;
extern void Gsky_StartFadeModeOne(struct GameplayCamera *object);


struct Channel;
struct Channel {
    s32 mode;
    f32 level;
    s32 state[3]; /* 0x08..0x10 */
};





extern float k_screenMessageInitialNearestDistance;


extern float k_screenMessageWaveDefault;

extern int Gsky_StartFadeModeTwo(struct GameplayCamera *outputStorage);



extern void Gsky_ActivateMessagePool(struct ScreenMessageOwner *owner, struct GameplayCamera *pool);

extern void Gsky_ReleaseMessageBuffer(void *bufferOwner);









extern float k_floorSurfaceDistanceScale;

extern double k_screenMessageScaleDivisorStep;




extern void Gsky_FloorSurfaceNoOp(struct GameplayCamera *camera);


extern void Gsky_InitializeShakeChannel(void *channelStorage);


extern float k_screenMessageWavePhaseScale;


struct NodeGskyActivateMessagePool;

extern float k_floorShakeTargetHorizontal;

extern void Gsky_AllocateMessageBuffer(void *messageBuffer, s32 count);





extern void Gsky_AllocateScreenMessageStorage(void *screenMessageOwner, int count);

extern float k_floorSurfaceUpperDistance;

extern void Gsky_UpdateFloorSurface(void *gameplayCamera);

extern void Gsky_ViewportUpdateNoOp(void);






/* Allocation buffer used by message storage constructors. */
#include "COMMON/GAMEPLAY_CAMERA.H"
typedef struct MessageBuffer {
    void *allocation;
#line 140
    void *first;
    s32 count;
} MessageBuffer;

struct ScreenMessageOwner {
    void **allocation;
    GameplayCamera *actors;
    s32 count;
    IntrusiveList active, available;
    s32 word34, word38, word3C;
    GameplayCamera rendering;
    MessageBuffer storage;
    IntrusiveList activeMessages;
    CShake entries[8];
    IntrusiveList entryList, spareList;
    s32 state, reservedWord;
};
struct CCameraText_t;
extern CCameraText *Camera_PostScreenMessage(struct ScreenMessageOwner *owner, GameplayCamera *pool, u8 *text);

#endif
#if defined(__has_include)
#endif
#endif
