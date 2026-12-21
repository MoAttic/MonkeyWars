#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "include_asm.h"
#include "MENU/OBJECT1C8.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SOUNDINFO.H"
#include "COMMON/ACTORRECAT5E0.H"
#include "SYSTEM/SOUND_CONTEXT_MUSIC_AND_VOICE_CONTROL.H"
#include "COMMON/HOST_LIBC.H"

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Player_PartnerStatusZeroHookOne(void) {
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Player_PartnerStatusZeroHookTwo(void) {
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Player_PartnerStatusZeroHookThree(void) {
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Player_PartnerStatusZeroHookFour(void) {
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Player_PartnerStatusZeroHookFive(void) {
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Player_PartnerStatusZeroHookSix(void) {
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Player_PartnerStatusZeroHookSeven(void) {
    return 0;
}

/* Calls SoundElement_DisableMusicGainOverride and passes what SoundVoicePool_GetGlobalState returns to SoundVoicePool_Resume; then, when g_controllerReturnPending
   is set, calls Menu_TryCreateMenu with the three arguments, otherwise Control_RestoreControllerSetup_FrontendDestroypausemenu. Returns one. */
extern s32 *SoundVoicePool_GetGlobalState(void);
struct SoundVoicePool;
extern void SoundVoicePool_Resume(struct SoundVoicePool *);
extern void Menu_TryCreateMenu(void *, void *, void *);

s32 Player_RestoreControlsOrCreateMenu(void *first, void *second, void *third) {
    SoundElement_DisableMusicGainOverride();
    SoundVoicePool_Resume((struct SoundVoicePool *)SoundVoicePool_GetGlobalState());
    if (g_controllerReturnPending == 0) {
        Control_RestoreControllerSetup();
        return 1;
    }
    Menu_TryCreateMenu(first, second, third);
    return 1;
}

#include "MENU/PLAYER_STATUS_TEXT.H"
#include "TYPES.H"
#include "COMMON/KILL_LINE.H"

/* Formats a player's status line into a menu field's text through native_sprintf (sprintf): one message when the player is its own partner, otherwise a message chosen by the player's mode at 0x12F0 (0 to 6), naming the partner's character from 0x84 of its record at 0x5D8 when there is a partner. */
typedef struct StatusPlayer {
    char pad0[0x5D8];
    void *record;
    char pad5DC[0x12EC - 0x5DC];
    void *partner;
    unsigned int mode;
} StatusPlayer;

typedef struct {
    char pad0[0x10];
    void *text;
} Field;

typedef struct {
    char pad0[0x18];
    void *field;
} Item;

typedef struct {
    char pad0[0x1C];
    void *player;
} Owner;


s32 Player_FormatPlayerPartnerStatus(Item *item, Owner *owner) {
    StatusPlayer *player = ((StatusPlayer *)(owner->player));
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    char *text = ((char *)(((void **)(((Field *)(item->field))->text))[g_languageIndex]));
#else
    char *text = ((char *)(*(void **)((void *)(((Field *)(item->field))->text))));
#endif
    if (((struct StatusPlayer *)(player->partner)) == player) {
        native_sprintf(text, playerStatusText0());
        Player_CollapseKillSpaces(text);
    } else if (((struct StatusPlayer *)(player->partner)) != 0) {
        char partnerName[16];
        const char *format = NULL;
        const char *rawName = (const char *)&((Shared_PlayerSettingsRecord *)((char *)(((struct StatusPlayer *)(player->partner))->record)))->name;
        switch (player->mode) {
        case 0: format = playerStatusText1(); break;
        case 1: format = playerStatusText2(); break;
        case 2: format = playerStatusText3(); break;
        case 3: format = playerStatusText4(); break;
        case 4: format = playerStatusText5(); break;
        case 5: format = playerStatusText6(); break;
        case 6: format = playerStatusText7(); break;
        default: break;
        }
        if (format != NULL) {
            Player_CopyTrimmedName(partnerName, sizeof partnerName, rawName);
            native_sprintf(text, format, partnerName);
            Player_CollapseKillSpaces(text);
        }
    } else {
        switch (player->mode) {
        case 0: native_sprintf(text, playerStatusText8()); break;
        case 1: native_sprintf(text, playerStatusText9()); break;
        case 2: native_sprintf(text, playerStatusText10()); break;
        case 3: native_sprintf(text, playerStatusText11()); break;
        case 4: native_sprintf(text, playerStatusText12()); break;
        case 5: native_sprintf(text, playerStatusText13()); break;
        case 6: native_sprintf(text, playerStatusText14()); break;
        }
        Player_CollapseKillSpaces(text);
    }
    return 0;
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
