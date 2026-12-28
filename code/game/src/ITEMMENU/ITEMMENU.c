#include "COMMON/LEVEL_ACTOR.H"
extern char g_sceneCollisionStorage[];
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

void ItemMenu_UpdateToggleMenu(ToggleMenu *toggleMenu, SharedPlayer *input) {
    CItemMenu *menu = (CItemMenu *)toggleMenu;
    CItem *item;
    s32 i;
    /* The counters count authored frames. The buttons are read on every frame. */
    const bool due = Game_AuthoredFrameDue();
    if (due) {
        menu->m_FrameCount++;
    }
    if (ItemMenu_IsSelectedEntryActive(toggleMenu) == 0) {
        return;
    }
    if (menu->active < 2) {
        if (((u32)input->inputFlags & 0x20U) && menu->active != 1) {
            menu->active = 1;
        }
    } else if (!((u32)input->inputFlags & 0x20U) && menu->active != 3) {
        menu->active = 3;
        item = selected_entry(menu);
        if (item->active != 0) {
            if (item->selectCallback != NULL) {
#line 57
                if (((ItemMenuCallback)item->selectCallback)(input, item) == 1) {
#line 58
                    ItemMenu_ToggleEntry(item, menu);
                }
            } else {
                ItemMenu_ToggleEntry(item, menu);
            }
        }
    }
    for (i = 0; i < 4; i++) {
        item = &menu->entries[i];
        if (due && item->transitionStep > 0) {
            item->transitionStep--;
        } else if (due && item->transitionStep < 0) {
            item->transitionStep++;
        }
        if (item->active != 0 && item->state != 0 && item->updateCallback != NULL &&
#line 75
            ((ItemMenuCallback)item->updateCallback)(input, item) == 0) {
#line 76
            ItemMenu_ToggleEntry(item, menu);
        }
    }
    if (due && ++menu->m_ItemAlphaFade >= 5) {
        menu->m_ItemAlphaFade = -5;
    }
    if (due && ++menu->m_ItemAlphaFade >= 5) {
        menu->m_ItemAlphaFade = -5;
    }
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

/* 802A6AC0_7.CPP */


/* Draw active toggle-menu items in activation order, then draw the open menu
* with a pulsing highlight on its selected item. */
void ItemMenu_DrawEntries(ToggleMenu *toggleMenu, SharedPlayer *player) {
    CItemMenu *panel = (CItemMenu *)toggleMenu;
    CItem *sorted[4];
    s32 width;
    s32 height;
    CItem *slot;
    CItem *first;
    CItem *second;
    s32 i;
    s32 swapped;
    s32 n;
    s16 magnitude;
    s32 pulse;
    s16 r, g, b;
    f32 spacing;
    f32 opacity;
    f32 unit;
    f32 colorScale;
    f32 fadeStep;
    f32 grid;
    f32 origin;
    s32 row;
    f32 factor;

    if (player->view == NULL) {
        return;
    }
    spacing = 0.0f;
    for (i = 0; i < 4; i++) {
        sorted[i] = &panel->entries[i];
    }
    do {
        swapped = 0;
        for (i = 0; i < 3; i++) {
            first = sorted[i];
            second = sorted[i + 1];
            if ((u32)first->transitionFrame > (u32)second->transitionFrame) {
                swapped = 1;
                sorted[i] = second;
                sorted[i+1] = first;
            }
        }
    } while (swapped);
    r = g = b = 255;
    i = 0;
    n = i;
    colorScale = 255.0f;
    fadeStep = 0.1f;
    grid = 0.25f;
    origin = 0.75f;

    const HudCounterView view = Hud_ViewOf((GameplayCamera *)(player->view));
#line 205
    for (i = 0; i < 4; i++) {
        slot = sorted[i];
        magnitude = slot->transitionStep;
        if ((f32)magnitude < 0.0f) {
            magnitude = (s16)-magnitude;
        }
        if (slot->active && (slot->state || magnitude != 0)) {
            OnScreen_GetImageDimensions(slot->imageResource, slot->imageFrameOrTextureHandle, &width, &height);
            if (width != 0) {
                opacity = (magnitude != slot->transitionStep ? (f32)magnitude : (f32)(5-magnitude)) * fadeStep;
                row = n / 4;
                const u32 tint = ((u32)(u8)r << 24U) | ((u32)(u8)g << 16U) |
                                 ((u32)(u8)b << 8U) | (u32)(u8)(s32)(opacity * colorScale);
                const HudSpritePlace place =
                    Hud_CentredSprite(&view, 640.0f, 480.0f, origin - (f32)(n - row * 4) * grid + spacing,
                                      origin - (f32)row, (f32)width, (f32)height, 1.0f);
                OnScreen_DrawSpriteResource(slot->imageResource, slot->imageFrameOrTextureHandle, place.x, place.y,
                                            place.scaleX, place.scaleY, 1, tint);
                if (magnitude != slot->transitionStep && opacity < grid) {
                    spacing += grid - opacity;
                }
                n++;
            }
        }
    }
    if (panel->active) {
        i = 0;
        n = i;
        unit = 0.5f;

        colorScale = (f32)(panel->m_ModePos*51);
        for (i = 0; i < 4; i++) {
            slot = &panel->entries[i];
            if (slot->active) {
                OnScreen_GetImageDimensions(slot->imageResource, slot->imageFrameOrTextureHandle, &width, &height);
                if (width != 0) {
                    row = n / 4;
                    const HudSpritePlace place =
                        Hud_CentredSprite(&view, 320.0f, 240.0f, 0.5f * (f32)(n - row * 4) - 0.75f, 2.0f * (f32)row - 0.5f,
                                          (f32)width, (f32)height, 1.0f);
                    if (i == panel->m_LastItemPos) {
                        pulse = panel->m_ItemAlphaFade;
                        const s32 level = (RW_ABS(pulse) * 191) / 5 + 64;
                        factor = (f32)level;
                        opacity = factor * 0.00390625f;
                        r = 255;
                        g = 255;
                        b = 255;
                    } else {
                        r = 128;
                        g = 128;
                        b = 128;
                        opacity = unit;
                    }
                    const u32 tint = ((u32)(u8)r << 24U) | ((u32)(u8)g << 16U) |
                                     ((u32)(u8)b << 8U) | (u32)(u8)(s32)(opacity * colorScale);
                    n++;
                    OnScreen_DrawSpriteResource(slot->imageResource, slot->imageFrameOrTextureHandle, place.x, place.y,
                                                place.scaleX, place.scaleY, 1, tint);
                }
            }
        }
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
}

/* Finds or allocates one of four records and updates its parameters. */
s32 ItemMenu_SetEntry(char *menu, s32 entryValue, s32 entryKey, s32 imageResource, s32 imageFrame, f32 restoreValue, s32 restoreExtra, void *selectCallback, void *updateCallback) {
    s32 entryIndex;
    u32 key;
    char *entryStorage;
    CItem *unusedPointer;
    CItem *unusedPointer1;
    /* An entry holds the key in one byte, so the search compares that byte. */
    key = (u32)entryKey & 0xFFU;
    for (entryIndex = 0; entryIndex < 4; entryIndex++) {
        if (((CItemMenu *)menu)->entries[entryIndex].active != 0 &&
            ((CItemMenu *)menu)->entries[entryIndex].key == key) {
            break;
        }
    }
    if (entryIndex == 4) {
        for (entryIndex = 0; entryIndex < 4; entryIndex++) {
            if (((CItemMenu *)menu)->entries[entryIndex].active == 0) {
                break;
            }
        }
        if (entryIndex == 4) {
            return 0;
        }
    }
    entryStorage = (char *)&((CItemMenu *)menu)->entries[entryIndex];
    ((CItemMenu *)menu)->m_LastItemPos = (short)entryIndex;
    ((CItem *)(entryStorage))->active = 1;
    ((CItem *)(entryStorage))->resource = entryValue;
    ((CItem *)(entryStorage))->key = entryKey;
    ((CItem *)(entryStorage))->imageResource = imageResource;
    ((CItem *)(entryStorage))->imageFrameOrTextureHandle = imageFrame;
    ((CItem *)(entryStorage))->restoreValue = restoreValue;
    ((CItem *)(entryStorage))->restoreExtra = restoreExtra;
    ((CItem *)(entryStorage))->selectCallback = selectCallback;
    ((CItem *)(entryStorage))->generation = (u8) (((CItem *)(entryStorage))->generation + 1);
    ((CItem *)(entryStorage))->updateCallback = updateCallback;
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

void ItemMenu_RestoreBootMemoryNoOp(void) {
}

s32 ItemMenu_IsRestorableAddress(u32 address) {
    address |= 0x80000000;
    if (((address) >= ((uintptr_t)(&(g_systemBootMarker))) && (address) < ((uintptr_t)(&(g_systemBootMarker))) + (16)) || address == ((uintptr_t)(&g_systemBootMarkerComparison))) {
#line 440
        return 0;
    }
    if (g_systemBootMarkerComparison != 0) {
        return 1;
    }
    if (((address) >= ((uintptr_t)(&(g_controllerActorSnapshot))) && (address) < ((uintptr_t)(&(g_controllerActorSnapshot))) + (1072))) {
        return 0;
    }
    if (((address) >= ((uintptr_t)(&(g_gameSettings))) && (address) < ((uintptr_t)(&(g_gameSettings))) + offsetof(Shared_Game, state))) {
        return 0;
    }
    if (((address) >= ((uintptr_t)(&(g_worldSnapshotNoteData))) && (address) < ((uintptr_t)(&(g_worldSnapshotNoteData))) + (22528))) {
        return 0;
    }
    if (((address) >= ((uintptr_t)(&(g_sceneCollisionStorage))) && (address) < ((uintptr_t)(&(g_sceneCollisionStorage))) + (0x5000))) {
        return 0;
    }
    if (address >= ((uintptr_t)(&g_gameSettings.counters)) && address <= ((uintptr_t)(&g_gameSettings.counters)) + 176) {
#line 458
        return 0;
    }
    return 1;
}

void ItemMenu_IsRestorableAddressNoOp(void) {
}

/* 800CB0A0.CPP */
