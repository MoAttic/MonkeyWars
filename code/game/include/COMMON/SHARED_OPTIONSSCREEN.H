#include "PORT/STORAGE_VIEW.H"
#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_SHARED_OPTIONSSCREEN_H
#define COMMON_SHARED_OPTIONSSCREEN_H
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/SHARED_GAMESLOT.H"

#include "COMMON/ITEMRECAT20V1.H"
#include "TYPES.H"
#include "MENU/OPTIONS_TYPES.H"

typedef struct Shared_MenuReply Shared_MenuReply;
struct Shared_MenuReply {
    s32 value;
    s32 ready;
};
typedef struct Shared_MenuObject Shared_MenuObject;
struct Shared_MenuObject {
    u8 reservedBeforePlayerSettings[0x1310];
    Shared_PlayerSettingsRecord playerSettings[8];
    u8 reservedWord;
    u8 language;
    u8 reservedTail[0x2E];
};
typedef struct Shared_MenuData Shared_MenuData;
struct Shared_MenuData {
    union {
        struct {
            u8 reservedBeforeTransientPlayers[0x20];
#if __SIZEOF_POINTER__ > 4
            N64cGuestPtr transientPlayers;
#else
#line 28
            void *transientPlayers;
#endif
#line 29
            u8 reservedBeforeResetMode[0xC];
            s32 sessionOptionResetMode;
            u8 reservedAfterResetMode[0x14];
            Shared_MenuObject object;
            s32 stage;
            u32 reservedBeforePause[6];
            s32 pause;
        };
        struct {
            u8 reserved0000[0x5DC];
            struct MenuCreationOwnerView dialogOwner; /* g_matchEndingTeamWheelClose */
            u8 reserved05F2[0x1288 - 0x5DC - sizeof(struct MenuCreationOwnerView)];
            Shared_Game game; /* g_gameSettings; language at root + 0x1809 */
        };
    };
};

#include "COMMON/SHAREDPLAYER.H"
typedef void (*Shared_ContextCallback)(void *);
typedef void (*Shared_MenuVoidCallback)(void);
struct SharedTrackObject;
#include "COMMON/KEYRECAT1C.H"
typedef struct Shared_MenuContext Shared_MenuContext;
struct Shared_MenuContext {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr owner;
#else
#line 53
    void *owner;
#endif
#line 54
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resource;
#else
#line 54
    void *resource;
#endif
#line 55
    u32 unknown08;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr onClose;
#else
#line 56
    Shared_MenuVoidCallback onClose;
#endif
#line 57
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr callback10;
#else
#line 57
    Shared_MenuVoidCallback callback10;
#endif
#line 58
    u32 reservedWord1;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr target;
#else
#line 59
    struct SharedTrackObject *target;
#endif
#line 60
    f32 time;
    f32 time20;
    f32 time24;
    f32 clipStart;
    f32 clipEnd;
    f32 start;
    f32 end;
    s32 active;
    s32 state3C;
    u32 sequenceStarted;
    s32 initialized44;
    s32 closed;
    s32 pendingStartFlag;
    s32 sequenceAdvanceRequested;
    s32 pending;
    s32 pendingTrackId;
    u32 noPendingTrackRequests;
    u32 fadeRequested;
    f32 fade;
    TrackResourceEntry spec; /* 0x68..0xB3 */
    s32 sequenceEndRequested;
    s32 mode; /* 0xB8 */
    u32 reservedElements[7];
    s32 targetD8;
    s32 resourceDC;
    s32 requestE0;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr callbackE4;
#else
#line 86
    Shared_ContextCallback callbackE4;
#endif
#line 87
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr callbackE8;
#else
#line 87
    Shared_MenuVoidCallback callbackE8;
#endif
#line 88
    u32 reservedWord2;
    CVector3 position;
    f32 yaw;
    f32 response; /* 0x100 */
    s32 loopBounds[5];
    char messages[5][0x28];
    s32 messageCount;
};
/* The context the camera and menu code works on. */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_cinemaSequenceState;
#else
#line 147
extern GUEST_PTR_FIELD(void *) g_cinemaSequenceState;
#define g_cinemaSequenceState STORAGE_VIEW(g_cinemaSequenceState, Shared_MenuContext *)
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_SHARED_OPTIONSSCREEN_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_SHARED_OPTIONSSCREEN_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
