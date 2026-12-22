#include "PORT/STORAGE_VIEW.H"
#include "COMMON/OBJRECAT4V7.H"
extern s32 Graphu64_NextRandom(void);
#include "include_asm.h"
#include "COMMON/VIDEO_DIMENSIONS.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "renderer/r_model.h"
#include "ui/screens/select_state.h"
#include "ui/ui_screen.h"
#include "motech/status.h"

/** Model state the player preview draws with: its scissor is the solved MWUI_VIEWPORT box of the player being drawn. */
R_ModelState g_selectPreviewState;
#include "TYPES.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/SCREEN_SWITCH.H"



extern unsigned int g_menuPlayerScissorRects[16];
#define g_menuPlayerScissorRects STORAGE_VIEW(g_menuPlayerScissorRects, struct CacheResourceBlockView [])

extern s32 g_hudReferenceViewportWidth;



extern void Preview_DrawModelPreview(void *);
#include "COMMON/PROFILE_FIELDS.H"
#define g_profileCharacterUnlockCounts ((u8 (*)[0x190])(ProfileStorage() + 0x57))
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

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotIndices ProfilePlayerBytes()


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileUnlockedTrialBits ((u8 *)(ProfileStorage() + 0x54))


extern unsigned char g_frontendKeyUnlockEntries[];
#define g_frontendKeyUnlockEntries STORAGE_VIEW(g_frontendKeyUnlockEntries, s32 [][28])


extern s32 Player_TestAchievementFlag7(void *profile, s32 character);
extern s32 Defs_TestBit(void *bitArray, s32 index);

extern void Defs_SetBitValue(u8 *bits, s32 index, s32 value);

/* Cycles player p's choice on the screen g_characterSelectionMenu: dims the item for the current choice at 0x18
   of p's 0x4C8-byte entry (from p's 36-byte layout row g_characterSelectionMenuEntries, cells from 0xC) to alpha 0x50
   through Widget_SetWidgetFlag40_EquipActivateequipmentpanel(0), advances the choice modulo the count byte (at least one) found at
   0x57 plus the index Key_GetCharacterPreviewModel gives for the entry's word at 0x10 in p's 400-byte record of
   g_localPlayerProfiles, highlights the new choice's item with alpha 0x96 and stores it. Written from the
   assembly with the entries as an array member of the screen. */














/* Activates player p's panel on the screen g_characterSelectionMenu: passes p and the frame item id from p's
   36-byte layout row g_characterSelectionMenuEntries, takes the row's cursor item into the word at 0x8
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


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileCharacterSelections ((unsigned char *)(ProfileStorage() + 0xf))



extern void Preview_SetPreviewTransformUpdate(void *, int);


/* Chooses a different enabled random character, updates its preview and selects an available costume. */











extern s_CharacterData g_frontendKeyEntries[];




/* Counts how many of the four 0x4C8-byte entries g_characterSelectionMenu points to are in state 1 or 2. */





/* Draw callback of the four-player screen g_characterSelectionMenu:on draw event 1 in state 3 it clips the display list to each joined or ready player's viewport in g_menuPlayerScissorRects and draws that panel through Preview_DrawModelPreview, in the flash fill (mode 3) while the panel's flash counter runs down and in opaque white otherwise, then restores the full-screen clip and the white fill; returns zero. */
s32 Menu_RenderPlayerCharacterPreviews(void *unusedObject, void *unusedContext, s32 event)
{
    s32 i;
    if (event == 1 && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER && ((SelectionScreenState *)(g_characterSelectionMenu))->phase == 3) {
        g_menuModelFillEnabled = 0;
        g_menuModelFillColor[0] = 255.0f;
        g_menuModelFillColor[1] = 255.0f;
        g_menuModelFillColor[2] = 255.0f;
        g_menuModelFillColor[3] = 255.0f;
        for (i = 0; i < 4; i++) {
            if (((SelectionScreenState *)(g_characterSelectionMenu))->players[i].selectionState == 1 || ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].selectionState == 3) {
                if (((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind != -1) {
                    MwuiRect box;
                    if (UI_SelectViewportRect(UI_SELECT_OWNER_CHARACTER, UI_SELECT_ID_CHARACTER_VIEW + i, (float)SCREEN_WD, (float)SCREEN_HT, &box) != MOTECH_OK) {
                        continue;
                    }
                    g_selectPreviewState.view = (R_Viewport){box.x0, box.y0, box.x1 - box.x0, box.y1 - box.y0, 0.0f, 1.0f, true};
                    g_selectPreviewState.scissor = (R_Scissor){(int32_t)box.x0, (int32_t)box.y0, (uint32_t)(box.x1 - box.x0), (uint32_t)(box.y1 - box.y0), true};
                    g_selectPreviewState.preview = true;
                    g_selectPreviewState.owner = (uint64_t)(i + 1);
                    if (((SelectionScreenState *)(g_characterSelectionMenu))->players[i].tintFramesLeft > 0) {
                        g_menuModelFillColor[0] = 150.0f;
                        g_menuModelFillColor[1] = 0.0f;
                        g_menuModelFillColor[2] = 0.0f;
                        g_menuModelFillColor[3] = 100.0f;
                        g_menuModelFillColor[4] = 100.0f;
                        g_menuModelFillEnabled = 3;
                        ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].tintFramesLeft--;
                    } else {
                        g_menuModelFillEnabled = 0;
                        g_menuModelFillColor[0] = 255.0f;
                        g_menuModelFillColor[1] = 255.0f;
                        g_menuModelFillColor[2] = 255.0f;
                        g_menuModelFillColor[3] = 255.0f;
                    }
                    Preview_DrawModelPreview(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].model);
                }
            }
        }
        g_menuModelFillEnabled = 0;
        g_selectPreviewState.scissor.enabled = false;
        g_selectPreviewState.view.enabled = false;
        g_selectPreviewState.preview = false;
        g_menuModelFillColor[0] = 255.0f;
        g_menuModelFillColor[1] = 255.0f;
        g_menuModelFillColor[2] = 255.0f;
        g_menuModelFillColor[3] = 255.0f;
    }
    return 0;
}

/**
 * Works out which of the seventeen characters the profiles unlocked for the current trial kind.
 * @param bits Receives one bit per roster row.
 */
static void character_unlock_bits(u8 bits[4]) {
    s32 i;
    s32 j;
    s32 found;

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
        if (G_OptionToggle("g_enableAllUnlocks")) {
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
}

/**
 * Steps a player's costume choice to the next costume the profile unlocked for the chosen character.
 * @param player Player slot 0 to 3.
 */
void Menu_CyclePlayerCharacterVariant(s32 player) {
    s32 choice;
    s32 count;

    choice = ((SelectionScreenState *)(g_characterSelectionMenu))->players[player].choice;
    count = g_profileCharacterUnlockCounts[player][Key_GetCharacterPreviewModel(((SelectionScreenState *)(g_characterSelectionMenu))->players[player].kind)];
    if (count <= 0) {
        count = 1;
    }
    choice = (choice + 1) % count;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[player].choice = choice;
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

    ((SelectionScreenState *)(g_characterSelectionMenu))->players[player].selectionState = 3;
#line 326
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[player].tintFramesLeft = 1;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[player].kind = choice;
    Key_FindCharacterPreviewRow(choice);
    Preview_SetPreviewTransformUpdate(((SelectionScreenState *)(g_characterSelectionMenu))->players[player].model, 0);

    count = 0;
    for (j = 0; j < 4; j++) {
        if (((SelectionScreenState *)(g_characterSelectionMenu))->players[j].selectionState == 1 || ((SelectionScreenState *)(g_characterSelectionMenu))->players[j].selectionState == 2) {
            count++;
        }
    }
    if (count != 0) {
        return;
    }

    slot = g_gameSettings->roster;
    for (i = 0; i < 8; i++) {
        slot[i].active = 0;
        if (selection_row(((SelectionScreenState *)(g_characterSelectionMenu)), i)->selectionState == 3) {
            slot[i].m_IsBot = 0;
            slot[i].active = 1;
            slot[i].m_nController = i;
            kind = Key_GetCharacterPreviewModel(selection_row(((SelectionScreenState *)(g_characterSelectionMenu)), i)->kind);
            slot[i].m_nCharacter = kind;
            if (g_gameSettings->trialKind == 1) {
                g_profileCharacterSelections[i * 400] = kind;
            }
            slot[i].variant = (u8)selection_row(((SelectionScreenState *)(g_characterSelectionMenu)), i)->choice;
        }
    }
    G_ScreenSwitch(g_gameSettings->trialKind == 1 ? 10 : 8);
}

void Menu_RandomizeCharacterPreview(s32 player) {
    s32 tries;
    s32 done;
    s32 id;
    s32 kind;
    s32 index;
    s32 costumes;

    u8 unlocked[4];

    tries = 0;
    done = 0;
    character_unlock_bits(unlocked);
    do {
        const s32 roster = Graphu64_NextRandom() % 17;

        id = g_frontendKeyEntries[roster].id;
        if (Defs_TestBit(unlocked, roster) && ((SelectionScreenState *)(g_characterSelectionMenu))->players[player].kind != id) {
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
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[player].kind = id;
    kind = Key_GetCharacterPreviewModel(id);
    index = Key_FindCharacterPreviewRow(((SelectionScreenState *)(g_characterSelectionMenu))->players[player].kind);
    {
        CVector3 scale;
        scale.x = g_frontendKeyEntries[index].scale[player];
        scale.y = g_frontendKeyEntries[index].scale[player];
        scale.z = g_frontendKeyEntries[index].scale[player];
        Preview_InitModelPreview(((SelectionScreenState *)(g_characterSelectionMenu))->players[player].model, 9, kind + 911, 75, 24000, scale,
                      g_frontendKeyEntries[index].m_vPos[player], g_frontendKeyEntries[index].m_fRotY[player],
                      g_frontendKeyEntries[index].flags[player]);
    }
    costumes = g_profileCharacterUnlockCounts[player][kind];
    if (costumes <= 0) {
        costumes = 1;
    }
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[player].choice = Graphu64_NextRandom() % costumes;
}

s32 Menu_CountPendingCharacterSelections(void) {
    s32 count = 0;
    s32 i;

    for (i = 0; i < 4; i++) {
        if ((u32) (((SelectionScreenState *)(g_characterSelectionMenu))->players[i].selectionState - 1) < 2) {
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
