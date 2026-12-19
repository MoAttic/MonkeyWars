#include "PORT/STORAGE_VIEW.H"
#include "RSP/RANDOM_DIRECTION_AND_AFFINE_MATH.H"
#include "include_asm.h"
#include "COMMON/VIDEO_DIMENSIONS.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "gbi.h"
#include "COMMON/GFX.H"
#include "TYPES.H"
#include "FRONTEND/WIDGET_FINDWIDGETATPOINT.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"



extern unsigned int g_menuPlayerScissorRects[16];
#define g_menuPlayerScissorRects STORAGE_VIEW(g_menuPlayerScissorRects, struct CacheResourceBlockView [])

extern s32 g_hudReferenceViewportWidth;


#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 23
extern Gfx *g_displayListCursor;
#endif

extern void Preview_DrawModelPreview(void *);
extern u8 g_profileCharacterUnlockCounts[][0x190];
extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, HudStatusShared_Settings [])

/* Enables character choices unlocked by active players and highlights the selected profile's unlocked characters. */
#if defined(VERSION_DE)
enum { UNLOCK_MARK = 129 };
#elif defined(VERSION_EU_X)
enum { UNLOCK_MARK = 135 };
#else
enum { UNLOCK_MARK = 131 };
#endif

extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles (*(char (*)[][0x190])(void *)&g_localPlayerProfiles)

extern signed char g_profileSlotIndices[];

extern u8 g_profileUnlockedTrialBits[];

extern unsigned char g_frontendKeyUnlockEntries[];
#define g_frontendKeyUnlockEntries STORAGE_VIEW(g_frontendKeyUnlockEntries, s32 [][28])


extern s32 Player_TestAchievementFlag7(void *profile, s32 character);
extern int n64c_enable_all_unlocks(void);

extern s32 Defs_TestBit(void *bitArray, s32 index);

extern void Defs_SetBitValue(u8 *bits, s32 index, s32 value);

extern void Widget_SetWidgetFlag100(MenuWidget *record, int enable);

/* Cycles player p's choice on the screen g_characterSelectionMenu: dims the item for the current choice at 0x18
   of p's 0x4C8-byte entry (from p's 36-byte layout row g_characterSelectionMenuEntries, cells from 0xC) to alpha 0x50
   through Widget_SetWidgetFlag40_EquipActivateequipmentpanel(0), advances the choice modulo the count byte (at least one) found at
   0x57 plus the index Key_GetCharacterPreviewModel gives for the entry's word at 0x10 in p's 400-byte record of
   g_localPlayerProfiles, highlights the new choice's item with alpha 0x96 and stores it. Written from the
   assembly with the entries as an array member of the screen. */














/* Activates player p's panel on the screen g_characterSelectionMenu: passes p and the frame item id from p's
   36-byte layout row g_characterSelectionMenuEntries to SmpOverlay_ShowSlotById_CharacterUnlocks, takes the row's cursor item into the word at 0x8
   of p's 0x4C8-byte entry, places it two units up and left of the frame item, shows it, sets the
   entry's state at 0x14 to one, redraws through Menu_RefreshPlayerCharacterVariants and hides the row's prompt item. */













/* Resets player p's choice on the screen g_characterSelectionMenu: calls Widget_SetWidgetFlag08_EquipActivateequipmentpanel(1) on the three items in
   option cells from 0x18 of p's 36-byte layout row g_characterSelectionMenuEntries, dims the item of the current choice at 0x18 of
   p's 0x4C8-byte entry to alpha 0x50 through Widget_SetWidgetFlag40_EquipActivateequipmentpanel(0) and resets the choice to 0; unless
   the entry's kind at 0x10 is -1 it then calls Widget_SetWidgetFlag08_EquipActivateequipmentpanel(0) on as many of those cells as the
   count byte (at least one) at 0x57 plus the index Key_GetCharacterPreviewModel gives for the kind in p's
   400-byte record of g_localPlayerProfiles, and highlights the item of the choice with alpha 0x96. Adapted
   from Menu_CyclePlayerCharacterVariant. */













/* Confirms a player's character choice and, once no player is still choosing, fills the match roster and starts the game; scheduler lever: the block-scoped match pointer inside the roster loop places the hoisted match address after the loop constants, as the cartridge does. */










extern CharacterScreenCell g_characterSelectionMenuOptionCells[][9];

extern unsigned char g_profileCharacterSelections[];

extern void SmpOverlay_SetSlotValue(void *, int, int);

extern void Preview_SetPreviewTransformUpdate(void *, int);

extern void SmXlate_SwitchScreen(int);

/* Chooses a different enabled random character, updates its preview and selects an available costume. */











extern s_CharacterData g_frontendKeyEntries[];


extern s32 Widget_ListHasFlag100(void *widget);


/* Counts how many of the four 0x4C8-byte entries g_characterSelectionMenu points to are in state 1 or 2. */




extern s32 Menu_IsDispatchingTopScreen(void);

/* Draw callback of the four-player screen g_characterSelectionMenu:on draw event 1 in state 3 it clips the display list to each joined or ready player's viewport in g_menuPlayerScissorRects and draws that panel through Preview_DrawModelPreview, in the flash fill (mode 3) while the panel's flash counter runs down and in opaque white otherwise, then restores the full-screen clip and the white fill; returns zero. */
s32 Menu_RenderPlayerCharacterPreviews(void *unusedObject, void *unusedContext, s32 event)
{
    s32 i;
#if __SIZEOF_POINTER__ > 4
    if (event == 1 && Menu_IsDispatchingTopScreen() && GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->phase == 3) {
#else
#line 160
    if (event == 1 && Menu_IsDispatchingTopScreen() && g_characterSelectionMenu->phase == 3) {
#endif
        g_menuModelFillEnabled = 0;
        g_menuModelFillColor[0] = 255.0f;
        g_menuModelFillColor[1] = 255.0f;
        g_menuModelFillColor[2] = 255.0f;
        g_menuModelFillColor[3] = 255.0f;
        for (i = 0; i < 4; i++) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].selectionState == 1 || GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].selectionState == 3) {
#else
#line 167
            if (g_characterSelectionMenu->players[i].selectionState == 1 || g_characterSelectionMenu->players[i].selectionState == 3) {
#endif
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind != -1) {
#else
#line 168
                if (g_characterSelectionMenu->players[i].kind != -1) {
#endif
#if __SIZEOF_POINTER__ > 4
                    gDPSetScissor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_SC_NON_INTERLACE, g_menuPlayerScissorRects[i].first, g_menuPlayerScissorRects[i].second, g_menuPlayerScissorRects[i].third, g_menuPlayerScissorRects[i].fourth);
#else
#line 169
                    gDPSetScissor(g_displayListCursor++, G_SC_NON_INTERLACE, g_menuPlayerScissorRects[i].first, g_menuPlayerScissorRects[i].second, g_menuPlayerScissorRects[i].third, g_menuPlayerScissorRects[i].fourth);
#endif
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].tintFramesLeft > 0) {
#else
#line 170
                    if (g_characterSelectionMenu->players[i].tintFramesLeft > 0) {
#endif
                        g_menuModelFillColor[0] = 150.0f;
                        g_menuModelFillColor[1] = 0.0f;
                        g_menuModelFillColor[2] = 0.0f;
                        g_menuModelFillColor[3] = 100.0f;
                        g_menuModelFillColor[4] = 100.0f;
                        g_menuModelFillEnabled = 3;
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].tintFramesLeft--;
#else
#line 177
                        g_characterSelectionMenu->players[i].tintFramesLeft--;
#endif
                    } else {
                        g_menuModelFillEnabled = 0;
                        g_menuModelFillColor[0] = 255.0f;
                        g_menuModelFillColor[1] = 255.0f;
                        g_menuModelFillColor[2] = 255.0f;
                        g_menuModelFillColor[3] = 255.0f;
                    }
#if __SIZEOF_POINTER__ > 4
                    Preview_DrawModelPreview(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].model);
#else
#line 185
                    Preview_DrawModelPreview(g_characterSelectionMenu->players[i].model);
#endif
                }
            }
        }
        g_menuModelFillEnabled = 0;
#if __SIZEOF_POINTER__ > 4
        gDPSetScissor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_SC_NON_INTERLACE, 0, 0, SCREEN_WD - 1, SCREEN_HT - 1);
#else
#line 190
        gDPSetScissor(g_displayListCursor++, G_SC_NON_INTERLACE, 0, 0, SCREEN_WD - 1, SCREEN_HT - 1);
#endif
        g_menuModelFillColor[0] = 255.0f;
        g_menuModelFillColor[1] = 255.0f;
        g_menuModelFillColor[2] = 255.0f;
        g_menuModelFillColor[3] = 255.0f;
    }
    return 0;
}

void Menu_RefreshCharacterUnlocks(void) {
    u8 bits[4];
    s32 i;
    s32 j;
    s32 found;
    MenuWidget *widget;
    MenuWidget *mark;

    for (i = 0; i < 17; i++) {
        found = 0;
        for (j = 0; j < 4 && !found; j++) {
            if (g_profileSlotIndices[j * 400] >= 0) {
                found = found || Player_TestAchievementFlag7(g_localPlayerProfiles[j], g_frontendKeyUnlockEntries[i][0]);
            }
        }
        if (g_gameSettings->trialKind == 0 || g_gameSettings->trialKind == 2) {
            if (g_gameSettings->flags & 0x8000000) {
                found = 1;
            }
        }
        if (n64c_enable_all_unlocks()) {
            found = 1;
        }
        Defs_SetBitValue(bits, i, found);
    }
    if (g_gameSettings->trialKind == 1) {
        Defs_SetBitValue(bits, 11, 0);
        Defs_SetBitValue(bits, 12, 0);
        Defs_SetBitValue(bits, 13, 0);
        Defs_SetBitValue(bits, 14, 0);
    }
    if (g_gameSettings->trialKind == 0 || g_gameSettings->trialKind == 2) {
        Defs_SetBitValue(bits, 1, 1);
    }
    for (i = 0; i < 17; i++) {
#if __SIZEOF_POINTER__ > 4
        widget = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, void *), (u16)g_frontendKeyEntries[i].id);
#else
#line 231
        widget = Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, (u16)g_frontendKeyEntries[i].id);
#endif
#line 232
        Widget_SetWidgetFlag100(widget, 0);
        if (!Defs_TestBit(bits, i)) {
            if (widget) {
                Widget_SetWidgetFlag100(widget, 1);
                Widget_SetWidgetFlag08(widget, 0);
            }
        } else if (g_gameSettings->trialKind == 1 && Defs_TestBit(g_profileUnlockedTrialBits, g_frontendKeyUnlockEntries[i][0]) == 1) {
            mark = Node_FindWidgetByResourceId(widget, UNLOCK_MARK);
            Widget_SetWidgetFlag08(mark, 1);
            mark->alpha = 50;
        }
    }
}

void Menu_CyclePlayerCharacterVariant(s32 player) {
    MenuWidget *item;
    s32 choice;
    s32 count;

#if __SIZEOF_POINTER__ > 4
    choice = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].choice;
#else
#line 251
    choice = g_characterSelectionMenu->players[player].choice;
#endif
#if __SIZEOF_POINTER__ > 4
    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, void *), g_characterSelectionMenuEntries[player].cells[choice].id);
#else
#line 252
    item = Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[player].cells[choice].id);
#endif
#line 253
    Widget_SetWidgetFlag40(item, 0);
    item->alpha = 80;
#if __SIZEOF_POINTER__ > 4
    count = g_profileCharacterUnlockCounts[player][Key_GetCharacterPreviewModel(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].kind)];
#else
#line 255
    count = g_profileCharacterUnlockCounts[player][Key_GetCharacterPreviewModel(g_characterSelectionMenu->players[player].kind)];
#endif
    if (count <= 0) {
        count = 1;
    }
    choice = (choice + 1) % count;
#if __SIZEOF_POINTER__ > 4
    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, void *), g_characterSelectionMenuEntries[player].cells[choice].id);
#else
#line 260
    item = Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[player].cells[choice].id);
#endif
#line 261
    Widget_SetWidgetFlag40(item, 1);
    item->alpha = 150;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].choice = choice;
#else
#line 263
    g_characterSelectionMenu->players[player].choice = choice;
#endif
}
/* Puts player p's variant cursor on the given variant in one step, as the pointer asks. It leaves the current variant
   and shows the target the way Menu_CyclePlayerCharacterVariant does for one step. */
void Menu_SelectPlayerCharacterVariant(s32 player, s32 choice) {
#if __SIZEOF_POINTER__ > 4
    SelectionScreenState *state = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *);
    void *screen = GUEST_GET(state->screen, void *);
#else
    SelectionScreenState *state = g_characterSelectionMenu;
    void *screen = state->screen;
#endif
    MenuWidget *item = Node_FindWidgetByResourceId(screen, g_characterSelectionMenuEntries[player].cells[state->players[player].choice].id);
    Widget_SetWidgetFlag40(item, 0);
    item->alpha = 80;
    item = Node_FindWidgetByResourceId(screen, g_characterSelectionMenuEntries[player].cells[choice].id);
    Widget_SetWidgetFlag40(item, 1);
    item->alpha = 150;
    state->players[player].choice = choice;
}
#line 265

void Menu_ShowPlayerCharacterSelection(s32 player) {
    MenuWidget *frame;

#if __SIZEOF_POINTER__ > 4
    SmpOverlay_ShowSlotById(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, MenuMultiUserOwnerView *), player, (s16)g_characterSelectionMenuEntries[player].kind);
#else
#line 269
    SmpOverlay_ShowSlotById(g_characterSelectionMenu->screen, player, (s16)g_characterSelectionMenuEntries[player].kind);
#endif
#line 270
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].highlight, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, void *), g_characterSelectionMenuEntries[player].cursor));
#else
#line 270
    g_characterSelectionMenu->players[player].highlight = Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[player].cursor);
#endif
#line 271
#if __SIZEOF_POINTER__ > 4
    frame = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, void *), (u16)g_characterSelectionMenuEntries[player].kind);
#else
#line 271
    frame = Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, (u16)g_characterSelectionMenuEntries[player].kind);
#endif
#line 272
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].highlight, SlotSelectionWidget *)->x = frame->x - 2;
#else
#line 272
    g_characterSelectionMenu->players[player].highlight->x = frame->x - 2;
#endif
#line 273
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].highlight, SlotSelectionWidget *)->y = frame->y - 2;
#else
#line 273
    g_characterSelectionMenu->players[player].highlight->y = frame->y - 2;
#endif
#line 274
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].highlight, SlotSelectionWidget *), 1);
#else
#line 274
    Widget_SetWidgetFlag08(g_characterSelectionMenu->players[player].highlight, 1);
#endif
#line 275
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].selectionState = 1;
#else
#line 275
    g_characterSelectionMenu->players[player].selectionState = 1;
#endif
    Menu_RefreshPlayerCharacterVariants(player);
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, void *), g_characterSelectionMenuEntries[player].title), 0);
#else
#line 277
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[player].title), 0);
#endif
#line 278
}

void Menu_RefreshPlayerCharacterVariants(s32 player) {
    MenuWidget *item;
    s32 count;
    s32 i;

    for (i = 0; i < 3; i++) {
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, void *), g_characterSelectionMenuEntries[player].options[i].id), 1);
#else
#line 286
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[player].options[i].id), 1);
#endif
#line 287
    }
#if __SIZEOF_POINTER__ > 4
    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, void *),
#else
#line 288
    item = Node_FindWidgetByResourceId(g_characterSelectionMenu->screen,
#endif
#line 289
#if __SIZEOF_POINTER__ > 4
                         g_characterSelectionMenuEntries[player].cells[GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].choice].id);
#else
#line 289
                         g_characterSelectionMenuEntries[player].cells[g_characterSelectionMenu->players[player].choice].id);
#endif
    Widget_SetWidgetFlag40(item, 0);
    item->alpha = 80;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].choice = 0;
#else
#line 292
    g_characterSelectionMenu->players[player].choice = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].kind == -1) {
#else
#line 293
    if (g_characterSelectionMenu->players[player].kind == -1) {
#endif
        return;
    }
#if __SIZEOF_POINTER__ > 4
    count = g_profileCharacterUnlockCounts[player][Key_GetCharacterPreviewModel(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].kind)];
#else
#line 296
    count = g_profileCharacterUnlockCounts[player][Key_GetCharacterPreviewModel(g_characterSelectionMenu->players[player].kind)];
#endif
    if (count <= 0) {
        count = 1;
    }
    for (i = 0; i < count; i++) {
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, void *), g_characterSelectionMenuEntries[player].options[i].id), 0);
#else
#line 301
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[player].options[i].id), 0);
#endif
#line 302
    }
#if __SIZEOF_POINTER__ > 4
    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, void *),
#else
#line 303
    item = Node_FindWidgetByResourceId(g_characterSelectionMenu->screen,
#endif
#line 304
#if __SIZEOF_POINTER__ > 4
                         g_characterSelectionMenuEntries[player].cells[GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].choice].id);
#else
#line 304
                         g_characterSelectionMenuEntries[player].cells[g_characterSelectionMenu->players[player].choice].id);
#endif
    Widget_SetWidgetFlag40(item, 1);
    item->alpha = 150;
}

/* The roster loop below walks all eight roster slots, but the selection screen keeps only four player rows: the
 * original reads rows 4 to 7 as the guest memory after them (row 4's state is the screen's footerStep; rows 5 to 7
 * lie past its 4952-byte block, in whatever the heap holds there). The recomp oracle reads the same bytes, so the
 * port keeps those reads, addressed in guest RAM from the screen's base rather than through its four-row array. */
static SelectionScreenPlayer *selection_row(SelectionScreenState *menu, s32 i) {
    return (SelectionScreenPlayer *)((char *)menu->players + i * (s32)sizeof(SelectionScreenPlayer));
}

void Menu_ApplySlotValueGfx(int player, int choice) {
    int i;
    int j;
    int count;
    ListScreenRecord *slot;
    int kind;

#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].selectionState = 3;
#else
#line 324
    g_characterSelectionMenu->players[player].selectionState = 3;
#endif
#if __SIZEOF_POINTER__ > 4
    SmpOverlay_SetSlotValue(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->slotOverlay, void *), player, 1);
#else
#line 325
    SmpOverlay_SetSlotValue(g_characterSelectionMenu->slotOverlay, player, 1);
#endif
#line 326
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].tintFramesLeft = 1;
#else
#line 326
    g_characterSelectionMenu->players[player].tintFramesLeft = 1;
#endif
    for (i = 0; i < 3; i++) {
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, void *), g_characterSelectionMenuOptionCells[player][i].id), 1);
#else
#line 328
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuOptionCells[player][i].id), 1);
#endif
#line 329
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].kind = choice;
#else
#line 330
    g_characterSelectionMenu->players[player].kind = choice;
#endif
    Key_FindCharacterPreviewRow(choice);
#if __SIZEOF_POINTER__ > 4
    Preview_SetPreviewTransformUpdate(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].model, 0);
#else
#line 332
    Preview_SetPreviewTransformUpdate(g_characterSelectionMenu->players[player].model, 0);
#endif

    count = 0;
    for (j = 0; j < 4; j++) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[j].selectionState == 1 || GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[j].selectionState == 2) {
#else
#line 336
        if (g_characterSelectionMenu->players[j].selectionState == 1 || g_characterSelectionMenu->players[j].selectionState == 2) {
#endif
            count++;
        }
    }
    if (count != 0) {
        return;
    }

    slot = g_gameSettings->roster;
    for (i = 0; i < 8; i++) {
        slot[i].active = 0;
#if __SIZEOF_POINTER__ > 4
        if (selection_row(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *), i)->selectionState == 3) {
#else
#line 347
        if (selection_row(g_characterSelectionMenu, i)->selectionState == 3) {
#endif
            slot[i].m_IsBot = 0;
            slot[i].active = 1;
            slot[i].m_nController = i;
#if __SIZEOF_POINTER__ > 4
            kind = Key_GetCharacterPreviewModel(selection_row(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *), i)->kind);
#else
#line 351
            kind = Key_GetCharacterPreviewModel(selection_row(g_characterSelectionMenu, i)->kind);
#endif
            slot[i].m_nCharacter = kind;
            if (g_gameSettings->trialKind == 1) {
                g_profileCharacterSelections[i * 400] = kind;
            }
#if __SIZEOF_POINTER__ > 4
            slot[i].variant = (u8)selection_row(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *), i)->choice;
#else
#line 356
            slot[i].variant = (u8)selection_row(g_characterSelectionMenu, i)->choice;
#endif
        }
    }
    SmXlate_SwitchScreen(g_gameSettings->trialKind == 1 ? 10 : 8);
}

void Menu_RandomizeCharacterPreview(s32 player) {
    s32 tries;
    s32 done;
    s32 id;
    s32 kind;
    s32 index;
    s32 costumes;

    tries = 0;
    done = 0;
    do {
        id = g_frontendKeyEntries[Graphu64_NextRandom() % 17].id;
#if __SIZEOF_POINTER__ > 4
        if (Widget_ListHasFlag100(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, void *), (u16)id)) == 0 && GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].kind != id) {
#else
#line 374
        if (Widget_ListHasFlag100(Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, (u16)id)) == 0 && g_characterSelectionMenu->players[player].kind != id) {
#endif
#line 375
            done = 1;
        } else if (++tries > 5000) {
#if defined(VERSION_DE)
            id = 144;
#elif defined(VERSION_EU_X)
            id = 150;
#else
            id = 146;
#endif
            done = 1;
        }
    } while (!done);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].kind = id;
#else
#line 387
    g_characterSelectionMenu->players[player].kind = id;
#endif
    kind = Key_GetCharacterPreviewModel(id);
#if __SIZEOF_POINTER__ > 4
    index = Key_FindCharacterPreviewRow(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].kind);
#else
#line 389
    index = Key_FindCharacterPreviewRow(g_characterSelectionMenu->players[player].kind);
#endif
    {
        CVector3 scale;
        scale.x = g_frontendKeyEntries[index].scale[player];
        scale.y = g_frontendKeyEntries[index].scale[player];
        scale.z = g_frontendKeyEntries[index].scale[player];
#if __SIZEOF_POINTER__ > 4
        Preview_InitModelPreview(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].model, 9, kind + 911, 75, 24000, scale,
                      g_frontendKeyEntries[index].m_vPos[player], g_frontendKeyEntries[index].m_fRotY[player],
                      g_frontendKeyEntries[index].flags[player]);
#else
#line 395
        Preview_InitModelPreview(g_characterSelectionMenu->players[player].model, 9, kind + 911, 75, 24000, scale,
                      g_frontendKeyEntries[index].m_vPos[player], g_frontendKeyEntries[index].m_fRotY[player],
                      g_frontendKeyEntries[index].flags[player]);
#endif
    }
    costumes = g_profileCharacterUnlockCounts[player][kind];
    if (costumes <= 0) {
        costumes = 1;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[player].choice = Graphu64_NextRandom() % costumes;
#else
#line 403
    g_characterSelectionMenu->players[player].choice = Graphu64_NextRandom() % costumes;
#endif
}

s32 Menu_CountPendingCharacterSelections(void) {
    s32 count = 0;
    s32 i;

    for (i = 0; i < 4; i++) {
#if __SIZEOF_POINTER__ > 4
        if ((u32) (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].selectionState - 1) < 2) {
#else
#line 411
        if ((u32) (g_characterSelectionMenu->players[i].selectionState - 1) < 2) {
#endif
            count++;
        }
    }
    return count;
}

#if defined(VERSION_US)
unsigned int k_CharacterUnlocksEncodedWords[1] = {
    0x595F3165,
};
#endif

#if defined(VERSION_EU_X)
unsigned int k_CharacterUnlocksEncodedWordsBlock2[1] = {
    0x0044333C,
};
#endif

#if defined(VERSION_EU)
unsigned int k_CharacterUnlocksEncodedWordsBlock3[1] = {
    0x01770178,
};
#endif

#if defined(VERSION_DE)
unsigned int k_CharacterUnlocksEncodedWordsBlock1[1] = {
    0x0042148C,
};
#endif
