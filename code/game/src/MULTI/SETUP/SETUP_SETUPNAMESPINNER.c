#include "COMMON/GAME_SESSION.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/MENURECAT20V1.H"
#include "TYPES.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "MULTI/SETUP_SETUPNAMESPINNER.H"

extern s32 Player_GetPlayerIndex(void *, void *);
extern void *g_defaultPlayerNameOne;
#include "COMMON/LONE/G_LANGUAGEINDEX.H"

enum {
    NAME_SPINNERS = sizeof g_multiplayerNameEntryStates / sizeof g_multiplayerNameEntryStates[0],
    NAME_SLOT_PARTS = sizeof((NameSlotModel *)0)->part / sizeof((NameSlotModel *)0)->part[0],
    NAME_LENGTH = 8,
    NAME_SLOT_HIGHLIGHT = 0x1800000
};

/* Highlights the name slot of the menu's player (display flags 0x1800000 on its model part, cleared on the other three),
   resets that spinner's timer and copies the slot's name (up to its end mark, trailing blanks dropped, none when it
   starts like the default name) into the spinner; value and max = its length. A player outside the four slots has no spinner. */
void Setup_SetupNameSpinner(MenuBuildState *menu) {
    if (menu == nullptr || menu->entries == nullptr) {
        return;
    }
    const s32 index = Player_GetPlayerIndex(&g_gameSession.menu[0], menu->selectionPlayer);
    NameSlotModel *model = (NameSlotModel *)menu->entries;
    const s32 slot = (index >= 1 && index < NAME_SLOT_PARTS) ? index : 0;

    for (s32 part = 0; part < NAME_SLOT_PARTS; part++) {
        if (part == slot) {
            model->part[part].flags |= (u32)NAME_SLOT_HIGHLIGHT;
        } else {
            model->part[part].flags &= ~(u32)NAME_SLOT_HIGHLIGHT;
        }
    }
    if (index < 0 || index >= NAME_SPINNERS) {
        return;
    }
    const u8 *source = g_gameSettings.playerSettings[index].name;
    /* A shorter name ends at its end mark, and the bytes after the mark are left over from an earlier name. */
    s32 used = 0;
    while (used < NAME_LENGTH && source[used] != 0) {
        used++;
    }
    s32 trailing = NAME_LENGTH - used;
    for (s32 i = used - 1; i >= 0 && source[i] == ' '; i--) {
        trailing++;
    }
    /* Only the first character is compared with the default name, as in the original game. */
    if (source[0] == *(const u8 *)g_defaultPlayerNameOne) {
        trailing = NAME_LENGTH;
    }
    const s32 length = NAME_LENGTH - trailing;
    g_multiplayerNameEntryStates[index].timer = 0;
    for (s32 i = 0; i < length; i++) {
        g_multiplayerNameEntryStates[index].text[i] = source[i];
    }
    g_multiplayerNameEntryStates[index].text[length] = 0;
    g_multiplayerNameEntryStates[index].value = length;
    g_multiplayerNameEntryStates[index].count = length;
}

/* Runs the cursor blink timer of the menu player's spinner and moves the cursor inside the entered name. */
s32 Setup_UpdateNameCursor(void *unused, MenuBuildState *menu) {
    s32 i;
    f32 t;

    if (menu == nullptr) {
        return 0;
    }
    i = Player_GetPlayerIndex(&g_gameSession.menu[0], menu->selectionPlayer);
    if (i < 0 || i >= NAME_SPINNERS) {
        return 0;
    }
    t = g_multiplayerNameEntryStates[i].timer + g_frameElapsedTime;
    g_multiplayerNameEntryStates[i].timer = t;
    if (t >= g_multiplayerNameEntryTimingLimits) {
        g_multiplayerNameEntryStates[i].timer = t - g_multiplayerNameEntryTimingLimits;
    }
    if (menu->selected == 1) {
        if (Control_IsLeftPressed(menu->input) != 0 && g_multiplayerNameEntryStates[i].value > 0) {
            g_multiplayerNameEntryStates[i].value--;
            g_multiplayerNameEntryStates[i].timer = 0;
        } else if (Control_IsRightPressed(menu->input) != 0) {
            if (g_multiplayerNameEntryStates[i].value < g_multiplayerNameEntryStates[i].count) {
                g_multiplayerNameEntryStates[i].value++;
                g_multiplayerNameEntryStates[i].timer = 0;
            }
        }
    }
    return 0;
}

