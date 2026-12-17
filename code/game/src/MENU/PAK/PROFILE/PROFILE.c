#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RECORDRECATCV1.H"
#include "COMMON/LONE/g_pakProfileActionDialogResource.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "MENU/PAK_LOAD.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/MENURECAT24.H"
#include "MENU/ITEMRECAT24.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "MENU/PAK/PROFILE.H"
#include "SYSTEM/DEFS.H"
#include "COMMON/NODERECAT2A8.H"
#include "include_asm.h"
#include "COMMON/TRIPLE.H"
#include "COMMON/EFFECTRENDER.H"

extern s32 g_controllerPakPromptKind;

/* Formats the score into the last four characters of the item's text and returns zero.
   PAL items select their text using the current language. */

#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern char g_pakFourDigitValueFormat[];
#else
#endif

extern s32 Menu_CountLineChars(LayeredText *);


/* Draws an item's label at its position into the text layer g_matchEndingTeamWheelClose through Menu_OpenDialog, using
   the fixed label g_profileDialogFixedLabel instead of the item's own when g_pakProfileLoaded is set; returns 1. */


#undef g_matchEndingTeamWheelClose
extern GUEST_PTR_FIELD(void *) g_matchEndingTeamWheelClose;
#define g_matchEndingTeamWheelClose STORAGE_VIEW(g_matchEndingTeamWheelClose, char [])


extern void Menu_OpenDialog(char *, char *, int, int, int);

/* Clears the word held in g_controllerPakPromptKind. */


/* Sets the state word g_controllerPakPromptKind to 1; this is one of a run of functions that each store one
   state number there, and Pak_SelectPromptKindZero clears it. */


/* Sets the state word g_controllerPakPromptKind to 2; this is one of a run of functions that each store one
   state number there, and Pak_SelectPromptKindZero clears it. */


/* Sets the state word g_controllerPakPromptKind to 3; this is one of a run of functions that each store one
   state number there, and Pak_SelectPromptKindZero clears it. */


/* Sets the state word g_controllerPakPromptKind to 4; this is one of a run of functions that each store one
   state number there, and Pak_SelectPromptKindZero clears it. */


/* Sets the state word g_controllerPakPromptKind to 5; this is one of a run of functions that each store one
   state number there, and Pak_SelectPromptKindZero clears it. */


/* Sets the state word g_controllerPakPromptKind to 6; this is one of a run of functions that each store one
   state number there, and Pak_SelectPromptKindZero clears it. */


/* Sets the state word g_controllerPakPromptKind to 7; this is one of a run of functions that each store one
   state number there, and Pak_SelectPromptKindZero clears it. */


/* Clears bit 26 and sets bit 3 of the flag word at offset 0x120 of the object at offset 0xC of a
   record, stores 8 in the state word g_controllerPakPromptKind between the two, and calls Control_ClearMenuControlFlag. */






/* Stores 9 in g_controllerPakPromptKind and 0 in g_pakPromptKindNinePending. */


/* Stores 9 in the state word g_controllerPakPromptKind and one in g_pakPromptKindNinePending; Pak_SelectPromptKindNine stores 9 and zero. */


/* Sets the state word g_controllerPakPromptKind to 0xA; this is one of a run of functions that each store one
   state number there, and Pak_SelectPromptKindZero clears it. */


/* Sets the state word g_controllerPakPromptKind to 0xB; this is one of a run of functions that each store one
   state number there, and Pak_SelectPromptKindZero clears it. */


/* Sets the state word g_controllerPakPromptKind to 0xC; this is one of a run of functions that each store one
   state number there, and Pak_SelectPromptKindZero clears it. */


/* Sets the state word g_controllerPakPromptKind to 0xD; this is one of a run of functions that each store one
   state number there, and Pak_SelectPromptKindZero clears it. */


/* Sets the state word g_controllerPakPromptKind to 0xE; this is one of a run of functions that each store one
   state number there, and Pak_SelectPromptKindZero clears it. */


/* Sets the state word g_controllerPakPromptKind to 0xF; this is one of a run of functions that each store one
   state number there, and Pak_SelectPromptKindZero clears it. */


/* Points a field's text at the label for the state word g_controllerPakPromptKind: the second string through the jump table
   k_selectPromptActionHeadingJumpTable for states 0 to 15, and g_SelectPromptActionHeadingStateOtherText for any other state. Returns zero. An earlier attempt misjudged this switch as a dispatch head whose
   cases lay outside the interval; its case bodies are inside it. */




/* Points a field's text at the label for the state word g_controllerPakPromptKind: one of 15 strings through the jump table
   k_selectPromptTextGroupOneJumpTable for states 0 to 15, and g_SelectPromptTextGroupOneStateOtherText for any other state. Returns zero. */




/* Points a field's text at the label for the state word g_controllerPakPromptKind: one of 15 strings through the jump table
   k_selectPromptTextGroupTwoJumpTable for states 0 to 15, and g_SelectPromptTextGroupTwoStateOtherText for any other state. Returns zero. */




/* Points a field's text at the label for the state word g_controllerPakPromptKind: one of 15 strings through the jump table
   k_selectPromptTextGroupThreeJumpTable for states 0 to 15, and g_SelectPromptTextGroupThreeStateOtherText for any other state. Returns zero. */




/* Points a field's text at the label for the state word g_controllerPakPromptKind: one of 15 strings through the jump table
   k_selectPromptTextGroupFourJumpTable for states 0 to 15, and g_SelectPromptTextGroupFourStateOtherText for any other state. Returns zero. */




/* Points a field's text at the label for the state word g_controllerPakPromptKind: one of 15 strings through the jump table
   k_selectPromptTextGroupFiveJumpTable for states 0 to 15, and g_SelectPromptTextGroupFiveStateOtherText for any other state. Returns zero. */




/* Points a field's text at the label for the state word g_controllerPakPromptKind: the second string through the jump table
   k_selectModalPromptLabelJumpTable for states 0 to 15, and g_SelectModalPromptLabelStateOtherText for any other state. Returns zero. An earlier attempt misjudged this switch as a dispatch head whose
   cases lay outside the interval; its case bodies are inside it. */




/* Latches g_pakNamePromptAccepted to one when the record's team value is not -1 and both Control_PeekPakChange_Pak and Snapshot_CheckStatusPrompt accept it, then returns g_pakNamePromptAccepted. Adapted from Timer_CheckMenuPakChange with the latch g_pakMenuPromptAccepted changed to g_pakNamePromptAccepted. */





extern s32 g_pakUseScannedChannel;

extern s32 Snapshot_CheckStatusPrompt(struct Shared_PakMenu *, s32, s32);

static inline s32 Pak_GetMenuChannel(struct Shared_PakMenu *record) {
    if (g_pakUseScannedChannel != 0) {
        return g_introSelectedItem;
    }
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(record->owner, PakMenuSlot *)->controllerPort;
#else
#line 168
    return record->owner->controllerPort;
#endif
#line 169
}

s32 Pak_FormatPreviewFourDigitValue(LayeredText *field) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    s32 value = g_pakProfileRankScore;
    char *text = (char *)field->text[g_languageIndex];

    Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 4), g_pakFourDigitValueFormat, value);
#else
    s32 value = g_pakLoadedProfile.values[2];
#if __SIZEOF_POINTER__ > 4
    char *text = GUEST_GET(*GUEST_GET(field->text, N64cGuestPtr *), char *);
#else
#line 179
    char *text = (char *)*field->text;
#endif
#line 180

    Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 4), g_pakFormatInt04, value);
#endif
    return 0;
}

/* Points a field's text at g_pakAlternateActionLabel when g_pakProfileLoaded is set, at g_pakDefaultPreviewActionLabel when g_pakUseDefaultPreviewLabels is set instead, and at
   g_pakActionLabel otherwise. Returns zero. */



s32 Pak_UpdateProfileActionLabel(struct PakActionLabelView *field) {
    if (g_pakProfileLoaded != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, g_pakAlternateActionLabel);
#else
#line 193
        field->text = g_pakAlternateActionLabel;
#endif
#line 194
    } else if (g_pakUseDefaultPreviewLabels != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, g_pakDefaultPreviewActionLabel);
#else
#line 195
        field->text = g_pakDefaultPreviewActionLabel;
#endif
#line 196
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, g_pakActionLabel);
#else
#line 197
        field->text = g_pakActionLabel;
#endif
#line 198
    }
    return 0;
}

int Pak_OpenProfileActionPrompt(int unused, PakActionPromptItemView *item) {
    if (g_pakProfileLoaded != 0) {
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakProfileActionDialogResource, item->x, item->y, 0);
    } else {
#if __SIZEOF_POINTER__ > 4
        Menu_OpenDialog(g_matchEndingTeamWheelClose, GUEST_GET(item->label, char *), item->x, item->y, 0);
#else
#line 206
        Menu_OpenDialog(g_matchEndingTeamWheelClose, item->label, item->x, item->y, 0);
#endif
#line 207
    }
    return 1;
}

void Pak_SelectPromptKindZero(void) {
    g_controllerPakPromptKind = 0;
}

void Pak_SelectPromptKindOne(void) {
    g_controllerPakPromptKind = 1;
}

void Pak_SelectPromptKindTwo(void) {
    g_controllerPakPromptKind = 2;
}

void Pak_SelectPromptKindThree(void) {
    g_controllerPakPromptKind = 3;
}

void Pak_SelectPromptKindFour(void) {
    g_controllerPakPromptKind = 4;
}

void Pak_SelectPromptKindFive(void) {
    g_controllerPakPromptKind = 5;
}

void Pak_SelectPromptKindSix(void) {
    g_controllerPakPromptKind = 6;
}

void Pak_SelectPromptKindSeven(void) {
    g_controllerPakPromptKind = 7;
}

void Pak_SelectPromptKindEight(struct MenuPromptKindView *record) {
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(record->target, struct TargetPakSelectPromptKindEight *)->flags &= ~0x04000000;
#else
#line 244
    record->target->flags &= ~0x04000000;
#endif
#line 245
    g_controllerPakPromptKind = 8;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(record->target, struct TargetPakSelectPromptKindEight *)->flags |= 8;
#else
#line 246
    record->target->flags |= 8;
#endif
#line 247
    Control_ClearMenuControlFlag();
}

void Pak_SelectPromptKindNine(void) {
    g_controllerPakPromptKind = 9;
    g_pakPromptKindNinePending = 0;
}

void Pak_SelectPromptKindNinePending(void) {
    g_controllerPakPromptKind = 9;
    g_pakPromptKindNinePending = 1;
}

void Pak_SelectPromptKindTen(void) {
    g_controllerPakPromptKind = 10;
}

void Pak_SelectPromptKindEleven(void) {
    g_controllerPakPromptKind = 11;
}

void Pak_SelectPromptKindTwelve(void) {
    g_controllerPakPromptKind = 12;
}

void Pak_SelectPromptKindThirteen(void) {
    g_controllerPakPromptKind = 13;
}

void Pak_SelectPromptKindFourteen(void) {
    g_controllerPakPromptKind = 14;
}

void Pak_SelectPromptKindFifteen(void) {
    g_controllerPakPromptKind = 15;
}

s32 Pak_SelectPromptActionHeading(struct PakActionLabelView *field) {
    u32 state = g_controllerPakPromptKind;

    if (state >= 16) {
        goto state_other;
    }
    switch (state) {
        case 0: goto state_other;
        case 1: goto state_other;
        case 2: goto state_other;
        case 3: goto state_other;
        case 4: goto state_other;
        case 5: goto case_1;
        case 6: goto case_1;
        case 7: goto state_other;
        case 8: goto state_other;
        case 9: goto case_1;
        case 10: goto case_1;
        case 11: goto state_other;
        case 12: goto case_1;
        case 13: goto state_other;
        case 14: goto state_other;
        case 15: goto case_1;
        }
state_other:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptActionHeadingStateOtherText);
#else
#line 309
    field->text = g_SelectPromptActionHeadingStateOtherText;
#endif
#line 310
    goto done;
case_1:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptActionHeadingCase1Text);
#else
#line 312
    field->text = g_SelectPromptActionHeadingCase1Text;
#endif
#line 313
done:
    return 0;
}

s32 Pak_SelectPromptTextGroupOne(struct PakActionLabelView *field) {
    u32 state = g_controllerPakPromptKind;

    if (state >= 16) {
        goto state_other;
    }
    switch (state) {
        case 0: goto state_other;
        case 1: goto case_1;
        case 2: goto case_2;
        case 3: goto case_3;
        case 4: goto case_4;
        case 5: goto case_5;
        case 6: goto case_6;
        case 7: goto case_7;
        case 8: goto case_8;
        case 9: goto case_9;
        case 10: goto case_10;
        case 11: goto case_11;
        case 12: goto case_12;
        case 13: goto case_13;
        case 14: goto case_14;
        case 15: goto case_15;
        }
state_other:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupOneStateOtherText);
#else
#line 342
    field->text = g_SelectPromptTextGroupOneStateOtherText;
#endif
#line 343
    goto done;
case_1:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupOneCase1Text);
#else
#line 345
    field->text = g_SelectPromptTextGroupOneCase1Text;
#endif
#line 346
    goto done;
case_2:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupOneCase2Text);
#else
#line 348
    field->text = g_SelectPromptTextGroupOneCase2Text;
#endif
#line 349
    goto done;
case_3:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupOneCase3Text);
#else
#line 351
    field->text = g_SelectPromptTextGroupOneCase3Text;
#endif
#line 352
    goto done;
case_4:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupOneCase4Text);
#else
#line 354
    field->text = g_SelectPromptTextGroupOneCase4Text;
#endif
#line 355
    goto done;
case_5:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupOneCase5Text);
#else
#line 357
    field->text = g_SelectPromptTextGroupOneCase5Text;
#endif
#line 358
    goto done;
case_6:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupOneCase6Text);
#else
#line 360
    field->text = g_SelectPromptTextGroupOneCase6Text;
#endif
#line 361
    goto done;
case_7:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupOneCase7Text);
#else
#line 363
    field->text = g_SelectPromptTextGroupOneCase7Text;
#endif
#line 364
    goto done;
case_8:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupOneCase8Text);
#else
#line 366
    field->text = g_SelectPromptTextGroupOneCase8Text;
#endif
#line 367
    goto done;
case_9:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupOneCase9Text);
#else
#line 369
    field->text = g_SelectPromptTextGroupOneCase9Text;
#endif
#line 370
    goto done;
case_10:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupOneCase10Text);
#else
#line 372
    field->text = g_SelectPromptTextGroupOneCase10Text;
#endif
#line 373
    goto done;
case_11:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupOneCase11Text);
#else
#line 375
    field->text = g_SelectPromptTextGroupOneCase11Text;
#endif
#line 376
    goto done;
case_12:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupOneCase12Text);
#else
#line 378
    field->text = g_SelectPromptTextGroupOneCase12Text;
#endif
#line 379
    goto done;
case_13:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupOneCase13Text);
#else
#line 381
    field->text = g_SelectPromptTextGroupOneCase13Text;
#endif
#line 382
    goto done;
case_14:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupOneCase14Text);
#else
#line 384
    field->text = g_SelectPromptTextGroupOneCase14Text;
#endif
#line 385
    goto done;
case_15:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupOneCase15Text);
#else
#line 387
    field->text = g_SelectPromptTextGroupOneCase15Text;
#endif
#line 388
done:
    return 0;
}

s32 Pak_SelectPromptTextGroupTwo(struct PakActionLabelView *field) {
    u32 state = g_controllerPakPromptKind;

    if (state >= 16) {
        goto state_other;
    }
    switch (state) {
        case 0: goto state_other;
        case 1: goto case_1;
        case 2: goto case_2;
        case 3: goto case_3;
        case 4: goto case_4;
        case 5: goto case_5;
        case 6: goto case_6;
        case 7: goto case_7;
        case 8: goto case_8;
        case 9: goto case_9;
        case 10: goto case_10;
        case 11: goto case_11;
        case 12: goto case_12;
        case 13: goto case_13;
        case 14: goto case_14;
        case 15: goto case_15;
        }
state_other:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupTwoStateOtherText);
#else
#line 417
    field->text = g_SelectPromptTextGroupTwoStateOtherText;
#endif
#line 418
    goto done;
case_1:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupTwoCase1Text);
#else
#line 420
    field->text = g_SelectPromptTextGroupTwoCase1Text;
#endif
#line 421
    goto done;
case_2:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupTwoCase2Text);
#else
#line 423
    field->text = g_SelectPromptTextGroupTwoCase2Text;
#endif
#line 424
    goto done;
case_3:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupTwoCase3Text);
#else
#line 426
    field->text = g_SelectPromptTextGroupTwoCase3Text;
#endif
#line 427
    goto done;
case_4:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupTwoCase4Text);
#else
#line 429
    field->text = g_SelectPromptTextGroupTwoCase4Text;
#endif
#line 430
    goto done;
case_5:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupTwoCase5Text);
#else
#line 432
    field->text = g_SelectPromptTextGroupTwoCase5Text;
#endif
#line 433
    goto done;
case_6:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupTwoCase6Text);
#else
#line 435
    field->text = g_SelectPromptTextGroupTwoCase6Text;
#endif
#line 436
    goto done;
case_7:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupTwoCase7Text);
#else
#line 438
    field->text = g_SelectPromptTextGroupTwoCase7Text;
#endif
#line 439
    goto done;
case_8:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupTwoCase8Text);
#else
#line 441
    field->text = g_SelectPromptTextGroupTwoCase8Text;
#endif
#line 442
    goto done;
case_9:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupTwoCase9Text);
#else
#line 444
    field->text = g_SelectPromptTextGroupTwoCase9Text;
#endif
#line 445
    goto done;
case_10:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupTwoCase10Text);
#else
#line 447
    field->text = g_SelectPromptTextGroupTwoCase10Text;
#endif
#line 448
    goto done;
case_11:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupTwoCase11Text);
#else
#line 450
    field->text = g_SelectPromptTextGroupTwoCase11Text;
#endif
#line 451
    goto done;
case_12:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupTwoCase12Text);
#else
#line 453
    field->text = g_SelectPromptTextGroupTwoCase12Text;
#endif
#line 454
    goto done;
case_13:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupTwoCase13Text);
#else
#line 456
    field->text = g_SelectPromptTextGroupTwoCase13Text;
#endif
#line 457
    goto done;
case_14:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupTwoCase14Text);
#else
#line 459
    field->text = g_SelectPromptTextGroupTwoCase14Text;
#endif
#line 460
    goto done;
case_15:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupTwoCase15Text);
#else
#line 462
    field->text = g_SelectPromptTextGroupTwoCase15Text;
#endif
#line 463
done:
    return 0;
}

s32 Pak_SelectPromptTextGroupThree(struct PakActionLabelView *field) {
    u32 state = g_controllerPakPromptKind;

    if (state >= 16) {
        goto state_other;
    }
    switch (state) {
        case 0: goto state_other;
        case 1: goto case_1;
        case 2: goto case_2;
        case 3: goto case_3;
        case 4: goto case_4;
        case 5: goto case_5;
        case 6: goto case_6;
        case 7: goto case_7;
        case 8: goto case_8;
        case 9: goto case_9;
        case 10: goto case_10;
        case 11: goto case_11;
        case 12: goto case_12;
        case 13: goto case_13;
        case 14: goto case_14;
        case 15: goto case_15;
        }
state_other:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupThreeStateOtherText);
#else
#line 492
    field->text = g_SelectPromptTextGroupThreeStateOtherText;
#endif
#line 493
    goto done;
case_1:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupThreeCase1Text);
#else
#line 495
    field->text = g_SelectPromptTextGroupThreeCase1Text;
#endif
#line 496
    goto done;
case_2:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupThreeCase2Text);
#else
#line 498
    field->text = g_SelectPromptTextGroupThreeCase2Text;
#endif
#line 499
    goto done;
case_3:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupThreeCase3Text);
#else
#line 501
    field->text = g_SelectPromptTextGroupThreeCase3Text;
#endif
#line 502
    goto done;
case_4:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupThreeCase4Text);
#else
#line 504
    field->text = g_SelectPromptTextGroupThreeCase4Text;
#endif
#line 505
    goto done;
case_5:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupThreeCase5Text);
#else
#line 507
    field->text = g_SelectPromptTextGroupThreeCase5Text;
#endif
#line 508
    goto done;
case_6:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupThreeCase6Text);
#else
#line 510
    field->text = g_SelectPromptTextGroupThreeCase6Text;
#endif
#line 511
    goto done;
case_7:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupThreeCase7Text);
#else
#line 513
    field->text = g_SelectPromptTextGroupThreeCase7Text;
#endif
#line 514
    goto done;
case_8:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupThreeCase8Text);
#else
#line 516
    field->text = g_SelectPromptTextGroupThreeCase8Text;
#endif
#line 517
    goto done;
case_9:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupThreeCase9Text);
#else
#line 519
    field->text = g_SelectPromptTextGroupThreeCase9Text;
#endif
#line 520
    goto done;
case_10:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupThreeCase10Text);
#else
#line 522
    field->text = g_SelectPromptTextGroupThreeCase10Text;
#endif
#line 523
    goto done;
case_11:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupThreeCase11Text);
#else
#line 525
    field->text = g_SelectPromptTextGroupThreeCase11Text;
#endif
#line 526
    goto done;
case_12:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupThreeCase12Text);
#else
#line 528
    field->text = g_SelectPromptTextGroupThreeCase12Text;
#endif
#line 529
    goto done;
case_13:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupThreeCase13Text);
#else
#line 531
    field->text = g_SelectPromptTextGroupThreeCase13Text;
#endif
#line 532
    goto done;
case_14:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupThreeCase14Text);
#else
#line 534
    field->text = g_SelectPromptTextGroupThreeCase14Text;
#endif
#line 535
    goto done;
case_15:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupThreeCase15Text);
#else
#line 537
    field->text = g_SelectPromptTextGroupThreeCase15Text;
#endif
#line 538
done:
    return 0;
}

s32 Pak_SelectPromptTextGroupFour(struct PakActionLabelView *field) {
    u32 state = g_controllerPakPromptKind;

    if (state >= 16) {
        goto state_other;
    }
    switch (state) {
        case 0: goto state_other;
        case 1: goto case_1;
        case 2: goto case_2;
        case 3: goto case_3;
        case 4: goto case_4;
        case 5: goto case_5;
        case 6: goto case_6;
        case 7: goto case_7;
        case 8: goto case_8;
        case 9: goto case_9;
        case 10: goto case_10;
        case 11: goto case_11;
        case 12: goto case_12;
        case 13: goto case_13;
        case 14: goto case_14;
        case 15: goto case_15;
        }
state_other:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFourStateOtherText);
#else
#line 567
    field->text = g_SelectPromptTextGroupFourStateOtherText;
#endif
#line 568
    goto done;
case_1:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFourCase1Text);
#else
#line 570
    field->text = g_SelectPromptTextGroupFourCase1Text;
#endif
#line 571
    goto done;
case_2:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFourCase2Text);
#else
#line 573
    field->text = g_SelectPromptTextGroupFourCase2Text;
#endif
#line 574
    goto done;
case_3:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFourCase3Text);
#else
#line 576
    field->text = g_SelectPromptTextGroupFourCase3Text;
#endif
#line 577
    goto done;
case_4:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFourCase4Text);
#else
#line 579
    field->text = g_SelectPromptTextGroupFourCase4Text;
#endif
#line 580
    goto done;
case_5:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFourCase5Text);
#else
#line 582
    field->text = g_SelectPromptTextGroupFourCase5Text;
#endif
#line 583
    goto done;
case_6:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFourCase6Text);
#else
#line 585
    field->text = g_SelectPromptTextGroupFourCase6Text;
#endif
#line 586
    goto done;
case_7:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFourCase7Text);
#else
#line 588
    field->text = g_SelectPromptTextGroupFourCase7Text;
#endif
#line 589
    goto done;
case_8:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFourCase8Text);
#else
#line 591
    field->text = g_SelectPromptTextGroupFourCase8Text;
#endif
#line 592
    goto done;
case_9:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFourCase9Text);
#else
#line 594
    field->text = g_SelectPromptTextGroupFourCase9Text;
#endif
#line 595
    goto done;
case_10:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFourCase10Text);
#else
#line 597
    field->text = g_SelectPromptTextGroupFourCase10Text;
#endif
#line 598
    goto done;
case_11:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFourCase11Text);
#else
#line 600
    field->text = g_SelectPromptTextGroupFourCase11Text;
#endif
#line 601
    goto done;
case_12:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFourCase12Text);
#else
#line 603
    field->text = g_SelectPromptTextGroupFourCase12Text;
#endif
#line 604
    goto done;
case_13:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFourCase13Text);
#else
#line 606
    field->text = g_SelectPromptTextGroupFourCase13Text;
#endif
#line 607
    goto done;
case_14:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFourCase14Text);
#else
#line 609
    field->text = g_SelectPromptTextGroupFourCase14Text;
#endif
#line 610
    goto done;
case_15:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFourCase15Text);
#else
#line 612
    field->text = g_SelectPromptTextGroupFourCase15Text;
#endif
#line 613
done:
    return 0;
}

s32 Pak_SelectPromptTextGroupFive(struct PakActionLabelView *field) {
    u32 state = g_controllerPakPromptKind;

    if (state >= 16) {
        goto state_other;
    }
    switch (state) {
        case 0: goto state_other;
        case 1: goto case_1;
        case 2: goto case_2;
        case 3: goto case_3;
        case 4: goto case_4;
        case 5: goto case_5;
        case 6: goto case_6;
        case 7: goto case_7;
        case 8: goto case_8;
        case 9: goto case_9;
        case 10: goto case_10;
        case 11: goto case_11;
        case 12: goto case_12;
        case 13: goto case_13;
        case 14: goto case_14;
        case 15: goto case_15;
        }
state_other:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFiveStateOtherText);
#else
#line 642
    field->text = g_SelectPromptTextGroupFiveStateOtherText;
#endif
#line 643
    goto done;
case_1:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFiveCase1Text);
#else
#line 645
    field->text = g_SelectPromptTextGroupFiveCase1Text;
#endif
#line 646
    goto done;
case_2:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFiveCase2Text);
#else
#line 648
    field->text = g_SelectPromptTextGroupFiveCase2Text;
#endif
#line 649
    goto done;
case_3:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFiveCase3Text);
#else
#line 651
    field->text = g_SelectPromptTextGroupFiveCase3Text;
#endif
#line 652
    goto done;
case_4:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFiveCase4Text);
#else
#line 654
    field->text = g_SelectPromptTextGroupFiveCase4Text;
#endif
#line 655
    goto done;
case_5:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFiveCase5Text);
#else
#line 657
    field->text = g_SelectPromptTextGroupFiveCase5Text;
#endif
#line 658
    goto done;
case_6:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFiveCase6Text);
#else
#line 660
    field->text = g_SelectPromptTextGroupFiveCase6Text;
#endif
#line 661
    goto done;
case_7:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFiveCase7Text);
#else
#line 663
    field->text = g_SelectPromptTextGroupFiveCase7Text;
#endif
#line 664
    goto done;
case_8:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFiveCase8Text);
#else
#line 666
    field->text = g_SelectPromptTextGroupFiveCase8Text;
#endif
#line 667
    goto done;
case_9:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFiveCase9Text);
#else
#line 669
    field->text = g_SelectPromptTextGroupFiveCase9Text;
#endif
#line 670
    goto done;
case_10:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFiveCase10Text);
#else
#line 672
    field->text = g_SelectPromptTextGroupFiveCase10Text;
#endif
#line 673
    goto done;
case_11:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFiveCase11Text);
#else
#line 675
    field->text = g_SelectPromptTextGroupFiveCase11Text;
#endif
#line 676
    goto done;
case_12:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFiveCase12Text);
#else
#line 678
    field->text = g_SelectPromptTextGroupFiveCase12Text;
#endif
#line 679
    goto done;
case_13:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFiveCase13Text);
#else
#line 681
    field->text = g_SelectPromptTextGroupFiveCase13Text;
#endif
#line 682
    goto done;
case_14:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFiveCase14Text);
#else
#line 684
    field->text = g_SelectPromptTextGroupFiveCase14Text;
#endif
#line 685
    goto done;
case_15:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectPromptTextGroupFiveCase15Text);
#else
#line 687
    field->text = g_SelectPromptTextGroupFiveCase15Text;
#endif
#line 688
done:
    return 0;
}

s32 Pak_SelectModalPromptLabel(struct PakActionLabelView *field) {
    u32 state = g_controllerPakPromptKind;

    if (state >= 16) {
        goto state_other;
    }
    switch (state) {
        case 0: goto state_other;
        case 1: goto state_other;
        case 2: goto state_other;
        case 3: goto state_other;
        case 4: goto state_other;
        case 5: goto state_other;
        case 6: goto state_other;
        case 7: goto state_other;
        case 8: goto case_1;
        case 9: goto state_other;
        case 10: goto state_other;
        case 11: goto state_other;
        case 12: goto state_other;
        case 13: goto state_other;
        case 14: goto state_other;
        case 15: goto state_other;
        }
state_other:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectModalPromptLabelStateOtherText);
#else
#line 717
    field->text = g_SelectModalPromptLabelStateOtherText;
#endif
#line 718
    goto done;
case_1:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_SelectModalPromptLabelCase1Text);
#else
#line 720
    field->text = g_SelectModalPromptLabelCase1Text;
#endif
#line 721
done:
    return 0;
}

s32 Pak_CheckOperationPakChange(struct Shared_PakMenu *record) {
    if (g_pakNamePromptAccepted == 0) {
        if (Pak_GetMenuChannel(record) != -1) {
            if (Control_PeekPakChange(Pak_GetMenuChannel(record)) != 0) {
                if (Snapshot_CheckStatusPrompt(record, Pak_GetMenuChannel(record), 0) != 0) {
                    g_pakNamePromptAccepted = 1;
                }
            }
        }
    }
    return g_pakNamePromptAccepted;
}

/* Stores 0 in g_pakNamePromptAccepted and 1 in g_pakAlternateNameSelected. */

void Pak_EnableOperationHeading(void) {
    g_pakNamePromptAccepted = 0;
    g_pakAlternateNameSelected = 1;
}

/* Stores 0 in g_pakNamePromptAccepted and 0 in g_pakAlternateNameSelected. */

void Pak_DisableOperationHeading(void) {
    g_pakNamePromptAccepted = 0;
    g_pakAlternateNameSelected = 0;
}

/* Points a field's text at g_pakAlternateOperationHeadingLabel when the option g_pakAlternateNameSelected is set and at g_pakOperationHeadingLabel otherwise, and returns
   zero: the label an option menu shows for that option. */



s32 Pak_SelectOperationHeading(struct PakActionLabelView *field) {
    if (g_pakAlternateNameSelected != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, g_pakAlternateOperationHeadingLabel);
#else
#line 759
        field->text = g_pakAlternateOperationHeadingLabel;
#endif
#line 760
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, g_pakOperationHeadingLabel);
#else
#line 761
        field->text = g_pakOperationHeadingLabel;
#endif
#line 762
    }
    return 0;
}

/* Points a field's text at g_pakAlternateOperationDescriptionLabel when the option g_pakAlternateNameSelected is set and at g_pakOperationDescriptionLabel otherwise, and returns
   zero: the label an option menu shows for that option. */



s32 Pak_SelectOperationDescription(struct PakActionLabelView *field) {
    if (g_pakAlternateNameSelected != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, g_pakAlternateOperationDescriptionLabel);
#else
#line 773
        field->text = g_pakAlternateOperationDescriptionLabel;
#endif
#line 774
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, g_pakOperationDescriptionLabel);
#else
#line 775
        field->text = g_pakOperationDescriptionLabel;
#endif
#line 776
    }
    return 0;
}


#if defined(VERSION_EU) || defined(VERSION_EU_X)
#include "COMMON/PAK_MENU.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "SYSTEM/DEFS.H"
#if defined(VERSION_US)
INCLUDE_RODATA("game_data", k_statusUpdateStatusTextJumpTableTrailingZeroWord);
#endif
extern char g_pakTwoDigitValueFormat[];
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakAlternateChannelLabelTexts[];
#else
#line 1365
extern char *g_pakAlternateChannelLabelTexts[];
#endif

s32 Pak_FormatOperationChannelLabel(struct Field *field, Shared_PakMenu *pThis) {
    char *text;
    char **strings;
    s32 value;
    if (g_pakUseScannedChannel != 0) {
        value = g_introSelectedItem;
    } else {
        value = pThis->owner->controllerPort;
    }
    if (g_pakAlternateNameSelected != 0) {
        field->text = g_pakAlternateChannelLabelTexts;
    } else {
        strings = g_pakChannelLabelTexts_eu;
        field->text = strings;
        text = strings[g_gameSettings.language];
        Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 2), g_pakTwoDigitValueFormat, value + 1);
    }
    return 0;
}
#endif

#if !(defined(VERSION_EU) || defined(VERSION_EU_X))
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#else
#endif
/* Takes g_introSelectedItem when g_pakUseScannedChannel is set and otherwise the signed byte at offset 4 of the second argument's record at 0x20, then shows g_pakAlternateChannelLabelTexts in a field when g_pakAlternateNameSelected is set and otherwise points the field at g_pakChannelLabelTexts and formats one more than that value into it with g_digitDotFormat_Profile two bytes before the length Menu_CountLineChars reports, returning zero.
   Adapted from Timer_UpdateOwnerChannelLabel with the value source chosen by g_pakUseScannedChannel, the text chosen by g_pakAlternateNameSelected, the offset two bytes, and the texts and format changed. */


#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakAlternateChannelLabelTexts[];
#else
#line 1396
extern u8 *g_pakAlternateChannelLabelTexts[];
#endif

extern char g_digitDotFormat[];

#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
s32 Pak_FormatOperationChannelLabel(LayeredText *field, struct Shared_PakMenu *holder) {
    char *text;
    s32 value;

#if defined(VERSION_EU) || defined(VERSION_EU_X)
    u8 **table;

#else
#endif
    if (g_pakUseScannedChannel != 0) {
        value = g_introSelectedItem;
    } else {
#if __SIZEOF_POINTER__ > 4
        value = GUEST_GET(holder->owner, PakMenuSlot *)->controllerPort;
#else
#line 837
        value = holder->owner->controllerPort;
#endif
#line 838
    }
    if (g_pakAlternateNameSelected != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, g_pakAlternateChannelLabelTexts);
#else
#line 840
        field->text = g_pakAlternateChannelLabelTexts;
#endif
#line 841
    } else {

#if defined(VERSION_EU) || defined(VERSION_EU_X)
        table = ((u8 **)(void *)g_pakChannelLabelTexts_eu);
        field->text = table;
        text = (char *)table[g_languageIndex];
#else
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, ((u8 **)(void *)&g_pakChannelLabelTexts));
#else
#line 848
        field->text = ((u8 **)(void *)&g_pakChannelLabelTexts);
#endif
#if __SIZEOF_POINTER__ > 4
        text = GUEST_PTR((u32)g_pakChannelLabelTexts, char *);
#else
#line 849
        text = ((char **)(void *)&g_pakChannelLabelTexts)[0];
#endif
#endif

#if defined(VERSION_EU) || defined(VERSION_EU_X)
        Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 2), g_pakTwoDigitValueFormat, value + 1);
#else
        Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 2), g_digitDotFormat, value + 1);
#endif
    }
    return 0;
}

#endif
#endif
