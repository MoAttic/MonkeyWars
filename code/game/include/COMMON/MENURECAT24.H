#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_MENURECAT24_H
#define COMMON_MENURECAT24_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
extern s32 g_pakScanActive;

extern char g_pakNoteDeleteSucceededDialogResource[];

extern int g_pakScoreAtLeast9999Title;


struct PakPromptContext;
typedef struct PakPromptContext PakPromptContext;


extern s32 g_pakProfileLoadActive;


struct Messages;
struct Messages {
    char pad0[0x554];
    char text[1];
};
struct Messages;
struct PlayerMessageMenuView;
struct PlayerMessageMenuView {
    char pad0[0x5DC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr messages;
#else
#line 28
    struct Messages *messages;
#endif
#line 29
    char pad5E0[0xC];
    s32 menu;
};

extern s32 g_pakMenuPromptAccepted;

extern s32 g_pakSaveMenuActiveDe;

extern int g_pakScoreBelow150Title;

extern s32 g_pakRequestLatched;

extern int g_pakScoreBelow300Title;

struct PakPromptContext;
struct PlayerMessageMenuView;

struct PakPromptContext;

struct PakNoteTextEntry;
typedef struct PakNoteTextEntry PakNoteTextEntry;

struct PakNoteBrowserContext;

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakSnapshotGameNameFixed;
#else
#line 61
extern char *g_pakSnapshotGameNameFixed;
#endif

struct PakPromptContext;

struct PakPromptContext;


extern int g_pakScoreBelow500Title;

extern int g_pakScoreBelow50Title;

extern int g_pakScoreBelow800Title;

extern int g_pakScoreBelow1300Title;

extern int g_pakScoreBelow3000Title;

extern s32 g_pakProfileLoadMode_de;

struct PakNoteBrowserContext;
typedef struct PakNoteBrowserContext PakNoteBrowserContext;


extern int g_pakAlternatePromptEnabled;

extern int g_pakScoreBelow6500Title;

struct PlayerMessageMenuView;
typedef struct PlayerMessageMenuView PlayerMessageMenuView;

extern s32 g_pakUsable;

extern s32 g_pakNoteSelectProbesNote;

extern int g_controllerPakOverwriteNoteIndex;

extern char g_pakNoteDeleteFailedDialogResource[];

extern int g_pakScoreBelow2000Title;


extern s32 g_introSelectedItem;

struct PlayerPakTimerView;
typedef struct PlayerPakTimerView PlayerPakTimerView;


struct PlayerPakTimerView;


extern s32 g_pakNoteTitleSelector;



extern int g_pakScoreBelow9999Title;

struct PakNoteTextEntry;

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakProfileGameNameFixed;
#else
#line 119
extern char *g_pakProfileGameNameFixed;
#endif

extern int g_pakScoreBelow4500Title;

extern s32 g_pakProbeRequested;



struct PlayerSavedProfileOwner;

struct PakStatusPakSaveMenu;
struct PakNotesMenu;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_MENURECAT24_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_MENURECAT24_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
