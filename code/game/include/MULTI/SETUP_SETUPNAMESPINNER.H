#include "PORT/PTR_OPS.H"
#line 1
#ifndef MULTI_SETUP_SETUPNAMESPINNER_H
#define MULTI_SETUP_SETUPNAMESPINNER_H
#include "COMMON/MENURECAT20V1.H"
#include "COMMON/AIPROFILE.H"
/* Name-slot model a spinner menu points at: four 0x28-byte part records from +0x30, each with
   display flags at +0 (0x1800000 marks the highlighted slot). */
typedef struct NameSlotPart {
    u32 flags;
    char pad4[0x24];
} NameSlotPart;
/* One part of a name spinner model (menu model pack section): 4 + 36 = 40 bytes. */
_Static_assert(sizeof(NameSlotPart) == 40, "name slot part record");
typedef struct NameSlotModel {
    char pad0[0x30];
    NameSlotPart part[4];
} NameSlotModel;
/* The name spinner model record (menu model pack section): 48 + 4 * 40 = 208 bytes. */
_Static_assert(sizeof(NameSlotModel) == 208, "name slot model record");
struct NameSpinnerMenu {
    s16 state;
    char pad2[0xA];
    NameSlotModel *model;
#line 19
    char pad10[0xC];
    void *id;
    void *input;
};
struct PlayerOptionsEntry {
    s16 state;
    char pad2[0xA];
    void *actor;
#line 27
};
struct PlayerNameTextEntry {
    s32 length;
    s32 cursor;
    s32 count;
    char text[12];
};
extern void Setup_SetupNameSpinner(NameSpinnerMenu *menu);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
