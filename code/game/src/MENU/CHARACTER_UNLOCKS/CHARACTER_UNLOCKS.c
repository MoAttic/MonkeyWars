#include "COMMON/OBJRECAT4V7.H"
extern s32 Graphu64_NextRandom(void);
#include "include_asm.h"
#include "COMMON/VIDEO_DIMENSIONS.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "renderer/r_model.h"
#include "ui/screens/select_state.h"
#include "ui/ui_screen.h"
#include "motech/status.h"

#include "ui/preview_fit.h"

/** Model state the player preview draws with: its scissor is the solved MWUI_VIEWPORT box of the player being drawn. */
R_ModelState g_selectPreviewState;
/** How the menu camera is laid over the target for that box. */
PreviewFit g_selectPreviewFit;
#include "TYPES.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/SCREEN_SWITCH.H"

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileCharacterUnlockCounts ((u8 (*)[0x190])(ProfileStorage() + 0x57))

/* Enables character choices unlocked by active players and highlights the selected profile's unlocked characters. */
#if defined(VERSION_DE)
enum { UNLOCK_MARK = 129 };
#elif defined(VERSION_EU_X)
enum { UNLOCK_MARK = 135 };
#else
enum { UNLOCK_MARK = 131 };
#endif


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotIndices ProfilePlayerBytes()


#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#define g_profileUnlockedTrialBits ((u8 *)(ProfileStorage() + 0x54))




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




/* Chooses a different enabled random character, updates its preview and selects an available costume. */















/* Counts how many of the four 0x4C8-byte entries g_characterSelectionMenu points to are in state 1 or 2. */





/**
 * Turns the fill the model drawers put over a preview to opaque white, or to the red flash of a choice just confirmed.
 * @param flash True for the flash.
 */
static void preview_fill(bool flash) {
    g_menuModelFillEnabled = flash ? 3 : 0;
    g_menuModelFillColor[0] = flash ? 150.0f : 255.0f;
    g_menuModelFillColor[1] = flash ? 0.0f : 255.0f;
    g_menuModelFillColor[2] = flash ? 0.0f : 255.0f;
    g_menuModelFillColor[3] = flash ? 100.0f : 255.0f;
    if (flash) {
        g_menuModelFillColor[4] = 100.0f;
    }
}

/**
 * Draws the character select bays into the open frame: each bay black, then the portrait of a seated player inside it.
 */
void Menu_DrawCharacterPreviews(void) {
    SelectionScreenState *menu = g_characterSelectionMenu;
    MwuiRect bays[UI_SELECT_PLAYERS];
    uint32_t target_w = 0;
    uint32_t target_h = 0;

    if (menu == NULL || menu->phase != 3 || UI_ScreenTop(UI_LAYER_MENU) != UI_SELECT_OWNER_CHARACTER) {
        return;
    }
    Hud_TargetSize(&target_w, &target_h);
    const float to_grid_x = (float)g_hudReferenceViewportWidth / (float)target_w;
    const float to_grid_y = (float)g_hudReferenceViewportHeight / (float)target_h;
    for (int i = 0; i < UI_SELECT_PLAYERS; i++) {
        const int status = UI_SelectViewportRect(UI_SELECT_OWNER_CHARACTER, UI_SELECT_ID_CHARACTER_VIEW + i,
                                                 (float)target_w, (float)target_h, &bays[i]);
        if (status != MOTECH_OK) {
            G_Fatal("character select has no bay for player %d in a %ux%u target: status %d", i, (unsigned)target_w,
                    (unsigned)target_h, status);
        }
        Hud_Fill(bays[i].x0 * to_grid_x, bays[i].y0 * to_grid_y, bays[i].x1 * to_grid_x, bays[i].y1 * to_grid_y, 0, 0, 0,
                 255);
    }
    for (int i = 0; i < UI_SELECT_PLAYERS; i++) {
        SelectionScreenPlayer *entry = &menu->players[i];
        const MenuScissorRect *panel = &g_menuPlayerScissorRects[i];
        const MwuiRect cells = {(float)panel->left, (float)panel->top, (float)panel->right, (float)panel->bottom};

        if (entry->selectionState != 1 && entry->selectionState != 3) {
            continue;
        }
        if (!preview_fit((float)target_w, (float)target_h, cells, bays[i], &g_selectPreviewFit)) {
            continue; /* the target is so small that the bay holds no pixel */
        }
        g_selectPreviewState.scissor =
            (R_Scissor){(int32_t)bays[i].x0, (int32_t)bays[i].y0, (uint32_t)(bays[i].x1 - bays[i].x0),
                        (uint32_t)(bays[i].y1 - bays[i].y0), true};
        g_selectPreviewState.preview = true;
        g_selectPreviewState.owner = (uint64_t)(i + 1);
        preview_fill(entry->tintFramesLeft > 0);
        if (entry->tintFramesLeft > 0) {
            entry->tintFramesLeft--;
        }
        /* The parts of a portrait share one depth, cleared of the world and of the portrait before. */
        Hud_DepthClear();
        Preview_DrawModelPreview(&entry->model);
    }
    preview_fill(false);
    g_selectPreviewState = (R_ModelState){0};
}

/**
 * Loads the preview model of the character a player's entry names, placed by the roster table for that player's panel.
 * @param entry Entry of the player, with its character key set.
 * @param player Player slot 0 to 3.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_NOT_FOUND.
 */
int Menu_LoadCharacterPreview(SelectionScreenPlayer *entry, s32 player) {
    if (entry == NULL || player < 0 || player >= UI_SELECT_PLAYERS) {
        return MOTECH_ERR_INVALID;
    }
    const CharacterRosterRow *row = &g_frontendKeyEntries[Key_FindCharacterPreviewRow(entry->kind)];
    if (row->key != entry->kind) {
        return MOTECH_ERR_INVALID;
    }
    const CVector3 scale = {row->scale[player], row->scale[player], row->scale[player]};
    return Preview_InitModelPreview(&entry->model, 9, row->characterIndex + 911, 75, 24000, scale, row->position[player],
                                    row->rotationY[player], row->flags[player]) != NULL
               ? MOTECH_OK
               : MOTECH_ERR_NOT_FOUND;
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
                found = found || Player_TestAchievementFlag7(&g_localPlayerProfiles[j], g_frontendKeyEntries[i].characterIndex);
            }
        }
        if (g_gameSettings.controllerMode == 0 || g_gameSettings.controllerMode == 2) {
            if (g_gameSettings.flags & 0x8000000) {
                found = 1;
            }
        }
        if (G_OptionToggle("g_enableAllUnlocks")) {
            found = 1;
        }
        Defs_SetBitValue(bits, i, found);
    }
    if (g_gameSettings.controllerMode == 1) {
        Defs_SetBitValue(bits, 11, 0);
        Defs_SetBitValue(bits, 12, 0);
        Defs_SetBitValue(bits, 13, 0);
        Defs_SetBitValue(bits, 14, 0);
    }
    if (g_gameSettings.controllerMode == 0 || g_gameSettings.controllerMode == 2) {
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
    Shared_PlayerSettingsRecord *slot;
    int kind;

    ((SelectionScreenState *)(g_characterSelectionMenu))->players[player].selectionState = 3;
#line 326
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[player].tintFramesLeft = 1;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[player].kind = choice;
    Key_FindCharacterPreviewRow(choice);
    Preview_SetPreviewTransformUpdate(&((SelectionScreenState *)(g_characterSelectionMenu))->players[player].model, 0);

    count = 0;
    for (j = 0; j < 4; j++) {
        if (((SelectionScreenState *)(g_characterSelectionMenu))->players[j].selectionState == 1 || ((SelectionScreenState *)(g_characterSelectionMenu))->players[j].selectionState == 2) {
            count++;
        }
    }
    if (count != 0) {
        return;
    }

    slot = g_gameSettings.playerSettings;
    for (i = 0; i < 8; i++) {
        slot[i].enabled = 0;
        if (selection_row(((SelectionScreenState *)(g_characterSelectionMenu)), i)->selectionState == 3) {
            slot[i].locked = 0;
            slot[i].enabled = 1;
            slot[i].slot = i;
            kind = Key_GetCharacterPreviewModel(selection_row(((SelectionScreenState *)(g_characterSelectionMenu)), i)->kind);
            slot[i].character = kind;
            if (g_gameSettings.controllerMode == 1) {
                g_profileCharacterSelections[i * 400] = kind;
            }
            slot[i].variant = (u8)selection_row(((SelectionScreenState *)(g_characterSelectionMenu)), i)->choice;
        }
    }
    G_ScreenSwitch(g_gameSettings.controllerMode == 1 ? 10 : 8);
}

void Menu_RandomizeCharacterPreview(s32 player) {
    s32 tries;
    s32 done;
    s32 id;
    s32 kind;
    s32 costumes;

    u8 unlocked[4];

    tries = 0;
    done = 0;
    character_unlock_bits(unlocked);
    do {
        const s32 roster = Graphu64_NextRandom() % 17;

        id = g_frontendKeyEntries[roster].key;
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
    {
        const int status = Menu_LoadCharacterPreview(&((SelectionScreenState *)(g_characterSelectionMenu))->players[player], player);
        if (status != MOTECH_OK) {
            G_Fatal("no preview model for the random character %d of player %d: status %d", (int)id, (int)player, status);
        }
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
