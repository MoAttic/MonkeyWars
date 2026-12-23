#include "COMMON/LEVEL_ACTOR.H"
extern int Menu_CountLineChars(void *);
#include "COMMON/ACTORRECAT260.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PLAYER_GETPLAYERINDEX.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "TYPES.H"
#include "COMMON/CONTROLLER_MENU_OPERATIONS.H"
#include "SYSTEM/DEFS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/RUNTIME_GLOBALS.H"

/* Sets bit 24 of the flag word at offset 0x120 of the object at offset 0xC of a record when
   g_resultExitPending is set, and clears it otherwise. */






/* Marks the attached actor visible, clears its subpart visibility bits, and applies the paused-state flag. */





/** Format of a four digit zero padded number, written over the last four characters of a score field. */
char g_fmtDec4Pad[] = "%04d";

s32 Player_FormatPlayerFirstHalfword(MenuBuildEntry *field, Shared_MenuHandle *holder) {
    s32 player = Player_GetPlayerIndex(&g_gameSession.menu[0], ((void *)(holder->owner)));
#line 25
    /* g_playerSettings_Achieve is the hub's player settings array (0x96-byte records); index player*150 then reads the record's first halfword */
    s32 value = *(s16 *)&g_gameSettings.playerSettings[player];

    char *text;

#if defined(VERSION_EU) || defined(VERSION_EU_X)
    text = ((struct PlayerRankInner *)(field->definition))->text[g_gameSettings.language];
    Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 4), g_playerMenuValueFormat, value);
#else
    text = ((char *)(*((void **)(((struct PlayerRankInner *)(field->definition))->text))));
#line 34
    Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 4), g_fmtDec4Pad, value);
#endif
    return 0;
}

/* Does nothing. Nothing in the cartridge image calls it or stores its address as a word. */
void Player_MenuFlagsNoOp(void) {
}

void Player_SetFragTagItemFlag(struct MenuPromptKindView *record) {
    if (g_gameSettings.counters.m_bFragTagOn != 0) {
        ((struct TargetPakSelectPromptKindEight *)(record->target))->flags |= 0x01000000;
#line 46
    } else {
        ((struct TargetPakSelectPromptKindEight *)(record->target))->flags &= ~0x01000000;
#line 48
    }
}

void Player_ConfigurePlayerMenuFlags(MenuBuildState *menu) {
    MenuBuildEntry *entries = (MenuBuildEntry *)menu->entries;
    if (menu->value1C != 0) {
        ((SharedPlayer *)(uintptr_t)menu->value1C)->roundResetWordA = 1;
    }
    entries[11].flags |= 0x01800000;
    entries[11].flags &= 0xFEFFFFFF;
    entries[2].flags |= 0x01800000;
    entries[13].flags &= 0xFE7FFFFF;
    entries[14].flags &= 0xFE7FFFFF;
    entries[15].flags &= 0xFE7FFFFF;
    if (g_gameSettings.counters.m_bFragTagOn) {
        entries[7].flags |= 0x01000000;
        return;
    }
    entries[7].flags &= 0xFEFFFFFF;
}
