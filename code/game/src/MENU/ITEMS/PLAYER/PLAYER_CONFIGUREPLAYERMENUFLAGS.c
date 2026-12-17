extern int Menu_CountLineChars(void *);
#include "COMMON/ACTORRECAT260.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PLAYER_GETPLAYERINDEX.H"
#include "TYPES.H"
#include "COMMON/CONTROLLER_MENU_OPERATIONS.H"
#include "SYSTEM/DEFS.H"

/* Sets bit 24 of the flag word at offset 0x120 of the object at offset 0xC of a record when
   g_resultExitPending is set, and clears it otherwise. */






/* Marks the attached actor visible, clears its subpart visibility bits, and applies the paused-state flag. */





s32 Player_FormatPlayerFirstHalfword(Shared_DebugWidget *field, Shared_MenuHandle *holder) {
#if __SIZEOF_POINTER__ > 4
    s32 player = Player_GetPlayerIndex(&g_playerViewRenderContext, GUEST_GET(holder->owner, void *));
#else
#line 24
    s32 player = Player_GetPlayerIndex(&g_playerViewRenderContext, holder->owner);
#endif
#line 25
    /* g_playerSettings_Achieve is the hub's SlotSelectionPlayerConfig array (0x96-byte records); index player*150 then reads the record's first halfword */
    s32 value = *(s16 *) &g_playerSettings[player];
    char *text;

#if defined(VERSION_EU) || defined(VERSION_EU_X)
    text = field->inner->text[g_playerViewRenderContext.object.language];
    Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 4), g_playerMenuValueFormat, value);
#else
#if __SIZEOF_POINTER__ > 4
    text = GUEST_GET(*GUEST_GET(GUEST_GET(field->inner, struct PlayerRankInner *)->text, N64cGuestPtr *), char *);
#else
#line 33
    text = *field->inner->text;
#endif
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
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(record->target, struct TargetPakSelectPromptKindEight *)->flags |= 0x01000000;
#else
#line 45
        record->target->flags |= 0x01000000;
#endif
#line 46
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(record->target, struct TargetPakSelectPromptKindEight *)->flags &= ~0x01000000;
#else
#line 47
        record->target->flags &= ~0x01000000;
#endif
#line 48
    }
}

void Player_ConfigurePlayerMenuFlags(PlayerMenuFlagContext *object) {
#if __SIZEOF_POINTER__ > 4
 if(GUEST_GET_WORD(object->parent)) GUEST_GET(object->parent, PlayerStateDirtyOwnerView *)->playerStateDirty=1;
#else
#line 52
 if(object->parent) object->parent->playerStateDirty=1;
#endif
#line 53
#if __SIZEOF_POINTER__ > 4
 GUEST_GET(object->actor, ControllerPakMenuActorView *)->flags1c0 |= 0x01800000;
#else
#line 53
 object->actor->flags1c0 |= 0x01800000;
#endif
#line 54
#if __SIZEOF_POINTER__ > 4
 GUEST_GET(object->actor, ControllerPakMenuActorView *)->flags1c0 &= 0xFEFFFFFF;
#else
#line 54
 object->actor->flags1c0 &= 0xFEFFFFFF;
#endif
#line 55
#if __SIZEOF_POINTER__ > 4
 GUEST_GET(object->actor, ControllerPakMenuActorView *)->flags58 |= 0x01800000;
#else
#line 55
 object->actor->flags58 |= 0x01800000;
#endif
#line 56
#if __SIZEOF_POINTER__ > 4
 GUEST_GET(object->actor, ControllerPakMenuActorView *)->flags210 &= 0xFE7FFFFF;
#else
#line 56
 object->actor->flags210 &= 0xFE7FFFFF;
#endif
#line 57
#if __SIZEOF_POINTER__ > 4
 GUEST_GET(object->actor, ControllerPakMenuActorView *)->flags238 &= 0xFE7FFFFF;
#else
#line 57
 object->actor->flags238 &= 0xFE7FFFFF;
#endif
#line 58
#if __SIZEOF_POINTER__ > 4
 GUEST_GET(object->actor, ControllerPakMenuActorView *)->flags260 &= 0xFE7FFFFF;
#else
#line 58
 object->actor->flags260 &= 0xFE7FFFFF;
#endif
#line 59
#if __SIZEOF_POINTER__ > 4
 if(g_gameSettings.counters.m_bFragTagOn) {GUEST_GET(object->actor, ControllerPakMenuActorView *)->flags120 |= 0x01000000; return;}
#else
#line 59
 if(g_gameSettings.counters.m_bFragTagOn) {object->actor->flags120 |= 0x01000000; return;}
#endif
#line 60
#if __SIZEOF_POINTER__ > 4
 GUEST_GET(object->actor, ControllerPakMenuActorView *)->flags120 &= 0xFEFFFFFF;
#else
#line 60
 object->actor->flags120 &= 0xFEFFFFFF;
#endif
#line 61
}
