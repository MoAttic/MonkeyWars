#include "COMMON/LEVEL_ACTOR.H"
#include <stddef.h>
#include "COMMON/OBJRECAT18V6.H"
#include "SYSTEM/TIMED_EFFECT_AND_ITEM_MENU_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MATH_HELPERS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "COMMON/ALFXPARAM.H"
#include "TYPES.H"
#include "COMMON/OSTHREAD_S.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "RENDER/STARTSESSIONTHREADS.H"
#include "ITEMMENU/ITEMMENU.H"
#include "RESMGR/X_PLUS.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "COMMON/ACTORRECAT5E0.H"
#include "PORT/HUD_VIEW.H"
#include "include_asm.h"
#include "COMMON/FIXED_STEP.H"

/* 802A6AC0_4.CPP */
/* Steps a four-item toggle menu: counts frames, and once ItemMenu_IsSelectedEntryActive allows input opens the menu on button 0x20 or, on release, closes it after running the selected item's select callback (toggling it when that reports 1, or directly when it has none); each frame it settles every item's bounce animation toward zero, toggles an enabled item off when its own update callback fails, advances the blink counter twice, and then either finishes opening, finishes closing, or moves the selection through ItemMenu_AdvanceSelection on buttons 0x100 and 0x200. Toggling an item starts its bounce at +5 with the current frame and its restore values, or at -5 when switching off. */


/* A menu is one CItemMenu record of CItem entries, the layout ItemMenu_SetEntry writes. ToggleMenu names that record
 * for the callers: its MenuItem view lacks two words of each entry, so nothing here reads through it. In CItemMenu the
 * open state is `active`, the open timer `m_ModePos`, the cursor `m_LastItemPos` and the blink `m_ItemAlphaFade`. */
typedef s32 (*ItemMenuCallback)(void *input, CItem *item);

static inline CItem *selected_entry(CItemMenu *menu) {
    return &menu->entries[(u32)menu->m_LastItemPos % 4U];
}

/* Runs the select callback of the item under the cursor, then toggles it when that reports 1 or there is none. */
static void run_selected(SharedPlayer *input, CItemMenu *menu) {
    CItem *item = selected_entry(menu);
    if (item->active == 0) {
        return;
    }
    if (item->selectCallback != NULL && ((ItemMenuCallback)item->selectCallback)(input, item) != 1) {
        return;
    }
    ItemMenu_ToggleEntry(item, menu);
}

/* Button 0x20 starts to open the menu, and its release starts to close it over the selected item. */
static void read_open_button(SharedPlayer *input, CItemMenu *menu) {
    const bool held = ((u32)input->inputFlags & 0x20U) != 0;

    if (menu->active < 2) {
        if (held && menu->active != 1) {
            menu->active = 1;
        }
    } else if (!held && menu->active != 3) {
        menu->active = 3;
        run_selected(input, menu);
    }
}

/* Settles the bounce of one item and switches it off when its update callback fails. */
static void settle_item(SharedPlayer *input, CItemMenu *menu, CItem *item, bool due) {
    if (due && item->transitionStep > 0) {
        item->transitionStep--;
    } else if (due && item->transitionStep < 0) {
        item->transitionStep++;
    }
    const bool watched = item->active != 0 && item->state != 0;
    if (watched && item->updateCallback != NULL && ((ItemMenuCallback)item->updateCallback)(input, item) == 0) {
        ItemMenu_ToggleEntry(item, menu);
    }
}

/* The blink counter advances twice a frame. */
static void advance_blink(CItemMenu *menu, bool due) {
    for (s32 step = 0; step < 2; step++) {
        if (due && ++menu->m_ItemAlphaFade >= 5) {
            menu->m_ItemAlphaFade = -5;
        }
    }
}

/* Finishes opening or closing, or moves the selection of a menu that is at rest. */
static void advance_open_state(ToggleMenu *toggleMenu, const SharedPlayer *input, bool due) {
    CItemMenu *menu = (CItemMenu *)toggleMenu;

    if (menu->active == 1) {
        if (due && ++menu->m_ModePos >= 5) {
            menu->active = 2;
        }
    } else if (menu->active == 3) {
        if (due && --menu->m_ModePos == 0) {
            menu->active = 0;
        }
    } else if ((u32)input->actionFlags & 0x100U) {
        ItemMenu_AdvanceSelection(toggleMenu, 0);
    } else if ((u32)input->actionFlags & 0x200U) {
        ItemMenu_AdvanceSelection(toggleMenu, 1);
    }
}

void ItemMenu_UpdateToggleMenu(ToggleMenu *toggleMenu, SharedPlayer *input) {
    CItemMenu *menu = (CItemMenu *)toggleMenu;
    /* The counters count thirtieths of a second. The buttons are read on every tick. */
    const bool due = Game_TimerStep(&menu->seconds, (float)g_tickSeconds, Game_StepSeconds(GAME_AUTHORED_STEP));

    if (due) {
        menu->m_FrameCount++;
    }
    if (ItemMenu_IsSelectedEntryActive(toggleMenu) == 0) {
        return;
    }
    read_open_button(input, menu);
    for (s32 i = 0; i < 4; i++) {
        settle_item(input, menu, &menu->entries[i], due);
    }
    advance_blink(menu, due);
    advance_open_state(toggleMenu, input, due);
}

/* 802A6AC0_7.CPP */


/* Orders the items by the frame they were switched on, oldest first. */
static void sort_by_activation(CItem *sorted[4]) {
    s32 swapped;

    do {
        swapped = 0;
        for (s32 i = 0; i < 3; i++) {
            CItem *first = sorted[i];
            CItem *second = sorted[i + 1];
            if ((u32)first->transitionFrame > (u32)second->transitionFrame) {
                swapped = 1;
                sorted[i] = second;
                sorted[i + 1] = first;
            }
        }
    } while (swapped);
}

/* Draws the switched-on items in a row, each fading with its bounce. */
static void draw_active_items(CItem *const sorted[4], const HudCounterView *view) {
    const f32 fadeStep = 0.1f;
    const f32 grid = 0.25f;
    const f32 origin = 0.75f;
    f32 spacing = 0.0f;
    s32 n = 0;

    for (s32 i = 0; i < 4; i++) {
        CItem *slot = sorted[i];
        const s16 step = slot->transitionStep;
        const s16 magnitude = (s16)(step < 0 ? -step : step);
        const bool shown = slot->state || magnitude != 0;
        if (!slot->active || !shown) {
            continue;
        }
        s32 width = 0;
        s32 height = 0;
        OnScreen_GetImageDimensions(slot->imageResource, slot->imageFrameOrTextureHandle, &width, &height);
        if (width == 0) {
            continue;
        }
        const bool leaving = magnitude != step;
        const f32 opacity = (leaving ? (f32)magnitude : (f32)(5 - magnitude)) * fadeStep;
        const s32 row = n / 4;
        const u32 tint = 0xFFFFFF00U | (u32)(u8)(s32)(opacity * 255.0f);
        const HudSpritePlace place =
            Hud_CentredSprite(view, 640.0f, 480.0f, origin - (f32)(n - row * 4) * grid + spacing,
                              origin - (f32)row, (f32)width, (f32)height, 1.0f);
        OnScreen_DrawSpriteResource(slot->imageResource, slot->imageFrameOrTextureHandle, place.x, place.y,
                                    place.scaleX, place.scaleY, 1, tint);
        if (leaving && opacity < grid) {
            spacing += grid - opacity;
        }
        n++;
    }
}

/* The opacity of the selected item of the open menu, pulsing with the blink counter. */
static f32 pulse_opacity(s32 blink) {
    const s32 level = (RW_ABS(blink) * 191) / 5 + 64;
    return (f32)level * 0.00390625f;
}

/* Draws the open menu with a pulsing highlight on its selected item. */
static void draw_open_menu(CItemMenu *panel, const HudCounterView *view) {
    const f32 colorScale = (f32)(panel->m_ModePos * 51);
    s32 n = 0;

    for (s32 i = 0; i < 4; i++) {
        CItem *slot = &panel->entries[i];
        if (!slot->active) {
            continue;
        }
        s32 width = 0;
        s32 height = 0;
        OnScreen_GetImageDimensions(slot->imageResource, slot->imageFrameOrTextureHandle, &width, &height);
        if (width == 0) {
            continue;
        }
        const s32 row = n / 4;
        const HudSpritePlace place =
            Hud_CentredSprite(view, 320.0f, 240.0f, 0.5f * (f32)(n - row * 4) - 0.75f, 2.0f * (f32)row - 0.5f,
                              (f32)width, (f32)height, 1.0f);
        const bool selected = i == panel->m_LastItemPos;
        const f32 opacity = selected ? pulse_opacity(panel->m_ItemAlphaFade) : 0.5f;
        const u32 shade = selected ? 0xFFFFFF00U : 0x80808000U;
        const u32 tint = shade | (u32)(u8)(s32)(opacity * colorScale);
        n++;
        OnScreen_DrawSpriteResource(slot->imageResource, slot->imageFrameOrTextureHandle, place.x, place.y,
                                    place.scaleX, place.scaleY, 1, tint);
    }
}

/* Draw active toggle-menu items in activation order, then draw the open menu
* with a pulsing highlight on its selected item. */
void ItemMenu_DrawEntries(ToggleMenu *toggleMenu, SharedPlayer *player) {
    CItemMenu *panel = (CItemMenu *)toggleMenu;
    CItem *sorted[4];

    if (player->view == NULL) {
        return;
    }
    for (s32 i = 0; i < 4; i++) {
        sorted[i] = &panel->entries[i];
    }
    sort_by_activation(sorted);
    const HudCounterView view = Hud_ViewOf((GameplayCamera *)(player->view));
    draw_active_items(sorted, &view);
    if (panel->active) {
        draw_open_menu(panel, &view);
    }
}

void ItemMenu_ResetEntries(CItemMenu *rec) {
    int i;
    for (i = 0; i < 4; i++) {
        ItemMenu_ClearEntry(&rec->entries[i]);
    }
    rec->active = 0;
    rec->m_ModePos = 0;
    rec->m_LastItemPos = 0;
    rec->m_ItemAlphaFade = -5;
    rec->m_FrameCount = 0;
    rec->seconds = 0.0f;
}

/* Finds or allocates one of four records and updates its parameters. */
s32 ItemMenu_SetEntry(char *menu, s32 entryValue, s32 entryKey, s32 imageResource, s32 imageFrame, f32 restoreValue, s32 restoreExtra, void *selectCallback, void *updateCallback) {
    CItemMenu *panel = (CItemMenu *)(void *)menu;
    /* An entry holds the key in one byte, so the search compares that byte. */
    const struct {
        s32 resource;
        u8 key;
        s32 image;
        s32 frame;
        f32 restoreValue;
        s32 restoreExtra;
    } fill = {entryValue, (u8)entryKey, imageResource, imageFrame, restoreValue, restoreExtra};
    s32 entryIndex;

    for (entryIndex = 0; entryIndex < 4; entryIndex++) {
        if (panel->entries[entryIndex].active != 0 && panel->entries[entryIndex].key == fill.key) {
            break;
        }
    }
    if (entryIndex == 4) {
        for (entryIndex = 0; entryIndex < 4; entryIndex++) {
            if (panel->entries[entryIndex].active == 0) {
                break;
            }
        }
        if (entryIndex == 4) {
            return 0;
        }
    }
    CItem *entry = &panel->entries[entryIndex];
    panel->m_LastItemPos = (short)entryIndex;
    entry->active = 1;
    entry->resource = fill.resource;
    entry->key = fill.key;
    entry->imageResource = fill.image;
    entry->imageFrameOrTextureHandle = fill.frame;
    entry->restoreValue = fill.restoreValue;
    entry->restoreExtra = fill.restoreExtra;
    entry->selectCallback = selectCallback;
    entry->generation = (u8)(entry->generation + 1);
    entry->updateCallback = updateCallback;
    return 1;
}

s32 ItemMenu_IsSelectedEntryActive(ToggleMenu *menu)
{
    return selected_entry((CItemMenu *)menu)->active != 0;
}

/* Moves a menu's cursor at 0xE4 over its four 0x38-byte entries, forward when backward is zero and backward otherwise, wrapping around and skipping entries whose word at 0x4 is zero; returns the entry landed on. A menu with no active entry ends after one full turn, where it started. */
s32 ItemMenu_AdvanceSelection(ToggleMenu *toggleMenu, s32 backward) {
    CItemMenu *menu = (CItemMenu *)toggleMenu;
    const u32 step = backward == 0 ? 1U : 3U;
    u32 cursor = (u32)menu->m_LastItemPos % 4U;
    s32 tries;
    for (tries = 0; tries < 4; tries++) {
        cursor = (cursor + step) % 4U;
        if (menu->entries[cursor].active != 0) {
            break;
        }
    }
    menu->m_LastItemPos = (short)cursor;
    return (s32)cursor;
}

void ItemMenu_ClearEntry(CItem *entry) {
    entry->state = 0;
    entry->active = 0;
    entry->generation = 0;
    entry->transitionStep = 0;
    entry->transitionFrame = 0;
}

void ItemMenu_ToggleEntry(CItem *entry, CItemMenu *menu) {
    s32 enabled;
    enabled = entry->state == 0;
    entry->state = enabled;
    if (enabled != 0) {
        entry->transitionStep = 5;
        entry->transitionFrame = menu->m_FrameCount;
        entry->value = entry->restoreValue;
        entry->extra = entry->restoreExtra;
        return;
    }
    entry->transitionStep = -5;
}

extern void StartSessionThreads(void);

/**
 * Game entry. Marks the boot as cold or warm and opens the session. Resident storage is initialized by the C runtime
 * before this entry.
 * @return Zero.
 */
s32 ItemMenu_RestoreBootMemory(void) {
    g_systemBootMarkerComparison = !g_systemBootMarker;
    g_systemBootMarker = 1;
    StartSessionThreads();
    return 0;
}

/* True when the address lies in the range of that many bytes from the base. */
static bool in_region(u32 address, uintptr_t base, uintptr_t size) {
    return address >= base && address < base + size;
}

s32 ItemMenu_IsRestorableAddress(u32 address) {
    address |= 0x80000000;
    if (in_region(address, (uintptr_t)&g_systemBootMarker, 16) ||
        address == (uintptr_t)&g_systemBootMarkerComparison) {
        return 0;
    }
    if (g_systemBootMarkerComparison != 0) {
        return 1;
    }
    if (in_region(address, (uintptr_t)&g_controllerActorSnapshot, 1072)) {
        return 0;
    }
    if (in_region(address, (uintptr_t)&g_gameSettings, offsetof(Shared_Game, state))) {
        return 0;
    }
    if (in_region(address, (uintptr_t)g_worldSnapshotNoteData, sizeof g_worldSnapshotNoteData)) {
        return 0;
    }
    if (in_region(address, (uintptr_t)g_sceneCollisionStorage, sizeof g_sceneCollisionStorage)) {
        return 0;
    }
    /* The counters count as protected through their last byte, one past the range of the others. */
    if (in_region(address, (uintptr_t)&g_gameSettings.counters, 177)) {
        return 0;
    }
    return 1;
}

/* 800CB0A0.CPP */
