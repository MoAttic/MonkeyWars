#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_CHARACTERSELECTIONROOT_H
#define COMMON_CHARACTERSELECTIONROOT_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/LABEL.H"





extern void Menu_RefreshCharacterUnlocks(void);



struct RosterSlot;
typedef struct RosterSlot RosterSlot;








struct MatchMenuApplySlotValueGfx;
typedef struct MatchMenuApplySlotValueGfx MatchMenuApplySlotValueGfx;

struct StateFlags;

extern void Menu_RandomizeCharacterPreview(s32 player);

struct StateFlags;

struct CharacterData_t;
typedef struct CharacterData_t s_CharacterData;



struct CharacterData_t;
struct CharacterData_t {
    s32 id;
    s32 value; /* +0x4: second word of the slot, Key_GetCharacterPreviewModel */
    char pad8[4];
    f32 scale[4];
    f32 m_fRotY[4];
    CVector3 m_vPos[4];
    s32 flags[4];
    char pad6C[4];
};


struct CharacterScreenCell;
struct CharacterScreenCell {
    u16 id;
    u16 pad;
};



struct StateMenuCancelCharacterConfirmation;
typedef struct StateMenuCancelCharacterConfirmation StateMenuCancelCharacterConfirmation;




extern s32 Key_GetCharacterPreviewModel(s32 key);

struct CharacterScreenCell;
typedef struct CharacterScreenCell CharacterScreenCell;

struct RosterSlot;
struct RosterSlot {
    char pad00[0x78];
    unsigned char active;
    char pad79[6];
    unsigned char player;
    unsigned char kind;
    unsigned char variant;
    char pad82[0xF];
    unsigned char m_IsBot;
    char pad92[4];
};



struct MatchMenuApplySlotValueGfx;

struct StateMenuCancelCharacterConfirmation;
struct StateMenuCancelCharacterConfirmation {
    s32 a;
    s32 reservedWordSecond;
    char p0[8];
    s32 reservedWordFifth;
    s32 confirmationState;
    char p1[4896];
    s32 reservedWord;
    s32 reservedWord1;
    char p2[20];
    s32 reservedWord2;
};


extern s32 Menu_CountPendingCharacterSelections(void);

extern void Menu_RefreshPlayerCharacterVariants(s32);
#if defined(__has_include)
#endif
#endif
