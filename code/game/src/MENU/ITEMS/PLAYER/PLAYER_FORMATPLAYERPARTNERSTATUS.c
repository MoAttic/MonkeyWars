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
#if RAGE_NATIVE_SETTINGS
#include "COMMON/KILL_LINE.H"
#endif

/* Formats a player's status line into a menu field's text through Libc_FormatString (sprintf): one message when the player is its own partner, otherwise a message chosen by the player's mode at 0x12F0 (0 to 6), naming the partner's character from 0x84 of its record at 0x5D8 when there is a partner. */
#if __SIZEOF_POINTER__ > 4
typedef struct StatusPlayer {
    char pad0[0x5D8];
    N64cGuestPtr record;
    char pad5DC[0x12EC - 0x5DC];
    N64cGuestPtr partner;
    unsigned int mode;
} StatusPlayer;
#else
#line 108
typedef struct StatusPlayer {
    char pad0[0x5D8];
    char *record;
    char pad5DC[0x12EC - 0x5DC];
    struct StatusPlayer *partner;
    unsigned int mode;
} StatusPlayer;
#endif

#if __SIZEOF_POINTER__ > 4
typedef struct {
    char pad0[0x10];
    N64cGuestPtr text;
} Field;
#else
#line 116
typedef struct {
    char pad0[0x10];
    char **text;
} Field;
#endif

#if __SIZEOF_POINTER__ > 4
typedef struct {
    char pad0[0x18];
    N64cGuestPtr field;
} Item;
#else
#line 121
typedef struct {
    char pad0[0x18];
    Field *field;
} Item;
#endif

#if __SIZEOF_POINTER__ > 4
typedef struct {
    char pad0[0x1C];
    N64cGuestPtr player;
} Owner;
#else
#line 126
typedef struct {
    char pad0[0x1C];
    StatusPlayer *player;
} Owner;
#endif


s32 Player_FormatPlayerPartnerStatus(Item *item, Owner *owner) {
#if __SIZEOF_POINTER__ > 4
    StatusPlayer *player = GUEST_GET(owner->player, StatusPlayer *);
#else
#line 133
    StatusPlayer *player = owner->player;
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
    char *text = GUEST_GET(GUEST_GET(GUEST_GET(item->field, Field *)->text, N64cGuestPtr *)[g_languageIndex], char *);
#else
    char *text = item->field->text[g_languageIndex];
#endif
#else
#if __SIZEOF_POINTER__ > 4
    char *text = GUEST_GET(*(N64cGuestPtr *)GUEST_GET(GUEST_GET(item->field, Field *)->text, void *), char *);
#else
#line 137
    char *text = *item->field->text;
#endif
#endif
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(player->partner, struct StatusPlayer *) == player) {
#else
#line 139
    if (player->partner == player) {
#endif
        Libc_FormatString(text, playerStatusText0());
#if RAGE_NATIVE_SETTINGS
        Player_CollapseKillSpaces(text);
#endif
#if __SIZEOF_POINTER__ > 4
    } else if (GUEST_GET(player->partner, struct StatusPlayer *) != 0) {
#else
#line 141
    } else if (player->partner != 0) {
#endif
#if RAGE_NATIVE_SETTINGS
        char partnerName[16];
        const char *format = NULL;
#if __SIZEOF_POINTER__ > 4
        const char *rawName = (const char *)&((Shared_PlayerSettingsRecord *)GUEST_GET(GUEST_GET(player->partner, struct StatusPlayer *)->record, char *))->name;
#else
        const char *rawName = (const char *)&((Shared_PlayerSettingsRecord *)player->partner->record)->name;
#endif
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
            Libc_FormatString(text, format, partnerName);
            Player_CollapseKillSpaces(text);
        }
#else
        switch (player->mode) {
#if __SIZEOF_POINTER__ > 4
        case 0: Libc_FormatString(text, playerStatusText1(), &((Shared_PlayerSettingsRecord *)GUEST_GET(GUEST_GET(player->partner, struct StatusPlayer *)->record, char *))->name); break;
#else
#line 143
        case 0: Libc_FormatString(text, playerStatusText1(), &((Shared_PlayerSettingsRecord *)player->partner->record)->name); break;
#endif
#if __SIZEOF_POINTER__ > 4
        case 1: Libc_FormatString(text, playerStatusText2(), &((Shared_PlayerSettingsRecord *)GUEST_GET(GUEST_GET(player->partner, struct StatusPlayer *)->record, char *))->name); break;
#else
#line 144
        case 1: Libc_FormatString(text, playerStatusText2(), &((Shared_PlayerSettingsRecord *)player->partner->record)->name); break;
#endif
#if __SIZEOF_POINTER__ > 4
        case 2: Libc_FormatString(text, playerStatusText3(), &((Shared_PlayerSettingsRecord *)GUEST_GET(GUEST_GET(player->partner, struct StatusPlayer *)->record, char *))->name); break;
#else
#line 145
        case 2: Libc_FormatString(text, playerStatusText3(), &((Shared_PlayerSettingsRecord *)player->partner->record)->name); break;
#endif
#if __SIZEOF_POINTER__ > 4
        case 3: Libc_FormatString(text, playerStatusText4(), &((Shared_PlayerSettingsRecord *)GUEST_GET(GUEST_GET(player->partner, struct StatusPlayer *)->record, char *))->name); break;
#else
#line 146
        case 3: Libc_FormatString(text, playerStatusText4(), &((Shared_PlayerSettingsRecord *)player->partner->record)->name); break;
#endif
#if __SIZEOF_POINTER__ > 4
        case 4: Libc_FormatString(text, playerStatusText5(), &((Shared_PlayerSettingsRecord *)GUEST_GET(GUEST_GET(player->partner, struct StatusPlayer *)->record, char *))->name); break;
#else
#line 147
        case 4: Libc_FormatString(text, playerStatusText5(), &((Shared_PlayerSettingsRecord *)player->partner->record)->name); break;
#endif
#if __SIZEOF_POINTER__ > 4
        case 5: Libc_FormatString(text, playerStatusText6(), &((Shared_PlayerSettingsRecord *)GUEST_GET(GUEST_GET(player->partner, struct StatusPlayer *)->record, char *))->name); break;
#else
#line 148
        case 5: Libc_FormatString(text, playerStatusText6(), &((Shared_PlayerSettingsRecord *)player->partner->record)->name); break;
#endif
#if __SIZEOF_POINTER__ > 4
        case 6: Libc_FormatString(text, playerStatusText7(), &((Shared_PlayerSettingsRecord *)GUEST_GET(GUEST_GET(player->partner, struct StatusPlayer *)->record, char *))->name); break;
#else
#line 149
        case 6: Libc_FormatString(text, playerStatusText7(), &((Shared_PlayerSettingsRecord *)player->partner->record)->name); break;
#endif
        }
#endif
    } else {
        switch (player->mode) {
        case 0: Libc_FormatString(text, playerStatusText8()); break;
        case 1: Libc_FormatString(text, playerStatusText9()); break;
        case 2: Libc_FormatString(text, playerStatusText10()); break;
        case 3: Libc_FormatString(text, playerStatusText11()); break;
        case 4: Libc_FormatString(text, playerStatusText12()); break;
        case 5: Libc_FormatString(text, playerStatusText13()); break;
        case 6: Libc_FormatString(text, playerStatusText14()); break;
        }
#if RAGE_NATIVE_SETTINGS
        Player_CollapseKillSpaces(text);
#endif
    }
    return 0;
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../include/PORT/GUEST_CHECKS/SRC_MENU_ITEMS_PLAYER_PLAYER_FORMATPLAYERPARTNERSTATUS_C.H")
#include "../../../../include/PORT/GUEST_CHECKS/SRC_MENU_ITEMS_PLAYER_PLAYER_FORMATPLAYERPARTNERSTATUS_C.H"
#endif
#endif
/* end of guest layout checks */
