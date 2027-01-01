extern unsigned int Control_IsAButtonPressed(void *);
extern int Control_IsNavDown(void *);
extern int Control_IsNavUp(void *);
extern void Menu_StepSpriteFrame(void *);
#include <math.h>
#include "COMMON/FIXED_STEP.H"
#include <stddef.h>
#include <stdint.h>
#include "include_asm.h"
#include "MENU/PAK/pak_menu_entries.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "MENU/pak_menu_entries.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/OPTION_AND_TEXT_LAYER_VIEWS.H"
#include "COMMON/MENU_UI_PROVIDERS.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"

/* The pixel a float names. A value no pixel can hold saturates and a value that is no number is pixel zero. */
static s32 to_pixels(f32 value) {
    if (value != value) {
        return 0;
    }
    if (value >= 2147483520.0f) {
        return 2147483520;
    }
    return value <= -2147483648.0f ? INT32_MIN : (s32)value;
}

/* The byte a float names, held inside 0 to 255. */
static u8 to_byte(f32 value) {
    if (!(value > 0.0f)) {
        return 0;
    }
    return value >= 255.0f ? (u8)255 : (u8)value;
}

/* The four step bytes of an entry, left, right, up and down, lie in its colour bytes. */
static s8 *entry_steps(MenuBuildEntry *entry) {
    return (s8 *)((u8 *)entry + offsetof(MenuBuildEntry, red));
}

/* Writes the way back into the step byte of the entry the cursor came to, when its flag allows. */
static void record_reverse_step(const MenuBuildEntry *entry, s8 *nav, u8 dir, s8 back) {
    static const struct {
        u32 allows;
        s32 slot;
    } k_reverse[4] = {{0x80000u, 1}, {0x40000u, 0}, {0x200000u, 3}, {0x100000u, 2}};

    if ((entry->flags & k_reverse[dir - 16].allows) != 0) {
        nav[k_reverse[dir - 16].slot] = back;
    }
}

/* Moves a menu cursor through its entry table in one direction (16 to 19, reading the step byte of the current entry), wrapping at either end, recording the reverse step on the new entry when its flag allows, until it reaches an entry flagged 0x1800000 whose item has a confirm action. A menu with no such entry on the way keeps its cursor. */
void Menu_MoveMenuCursor(MenuBuildState *menu, u8 dir) {
    MenuBuildEntry *entries = (MenuBuildEntry *)(menu->entries);
    const s32 count = menu->count;
    const s32 start = menu->selected;

    if (dir < 16 || dir > 19) {
        return;
    }
    if (start < 0 || start >= count) {
        return;
    }
    /* A walk that finds an entry visits each at most once. */
    for (s32 step = 0; step < count; step++) {
        const s32 old = menu->selected;
        s32 next = old + entry_steps(&entries[old])[dir - 16];

        if (next < 0) {
            next = count - 1;
        } else if (next >= count) {
            next = 0;
        }
        menu->selected = (s16)next;
        MenuBuildEntry *entry = &entries[next];
        record_reverse_step(entry, entry_steps(entry), dir, (s8)(old - next));
        if ((entry->flags & 0x1800000u) == 0x1800000u && entry->definition->confirm != NULL) {
            return;
        }
    }
    menu->selected = (s16)start;
}

/* Update entry callbacks, animate opening/closing, and handle the selected entry. */
extern f32 literals_Scene_GetPlatformRoutePoint;
extern const f32 g_pakMenuAnimationLimits[4];
extern f32 g_menuPanelOpenRate, g_menuPanelOpenLimit, g_menuPanelCloseRate;
static void run_entry_updates(MenuBuildState *menu, MessageList *list) {
    MenuBuildEntry *entry = ((MenuBuildEntry *)(menu->entries));

    for (s32 i = menu->count; i > 0; i--) {
        if (entry->definition->update != NULL) {
            entry->definition->update(entry, menu, list);
        }
        entry++;
    }
}

/* Advances the opening or closing of a dialog. Returns true once it has closed. */
static bool step_dialog_motion(MenuBuildState *menu, f32 advance) {
    switch (menu->state) {
    case 0:
        menu->openA += advance;
        if (menu->openA >= g_pakMenuAnimationLimits[0]) {
            menu->openA = g_pakMenuAnimationLimits[0];
            menu->state = 1;
        }
        break;
    case 1:
        menu->openB += advance * g_menuPanelOpenRate;
        if (menu->openB >= g_menuPanelOpenLimit) {
            menu->openB = g_menuPanelOpenLimit;
            menu->state = 2;
        }
        break;
    case 3:
        menu->openB -= advance * g_menuPanelCloseRate;
        if (menu->openB <= 0.0f) {
            menu->openB = 0.0f;
            menu->state = 4;
        }
        break;
    case 4:
        menu->openA -= advance;
        if (menu->openA <= 0.0f) {
            menu->openA = 0.0f;
            return true;
        }
        break;
    default:
        break;
    }
    return false;
}

/* Moves a slider by the held buttons. Returns true while a button holds it. */
static bool slide_value(MenuBuildEntry *entry, u32 buttons, s32 slide) {
    if ((buttons & 0x20202u) != 0) {
        entry->selection -= slide;
        if (entry->selection < 0) {
            entry->selection = 0;
        }
        return true;
    }
    if ((buttons & 0x40101u) != 0) {
        entry->selection += slide;
        if (entry->selection >= 256) {
            entry->selection = 0xFF;
        }
        return true;
    }
    return false;
}

/* Moves the cursor by the pressed directions. An entry that takes left and right itself keeps them. */
static void move_by_input(MenuBuildState *menu, struct ControllerProfile *input, u32 selectionFlags,
                          bool allowRepeat) {
    if (selectionFlags == 0) {
        if (Control_IsLeftPressed(input) != 0) {
            Menu_MoveMenuCursor(menu, 16);
        }
        if (Control_IsRightPressed(input) != 0) {
            Menu_MoveMenuCursor(menu, 17);
        }
    } else if (((u32)input->buttons & 0x60303u) != 0) {
        allowRepeat = false;
    }
    if (!allowRepeat) {
        return;
    }
    if (Control_IsNavUp(input) != 0) {
        Menu_MoveMenuCursor(menu, 18);
    }
    if (Control_IsNavDown(input) != 0) {
        Menu_MoveMenuCursor(menu, 19);
    }
}

static bool confirm_pressed(struct ControllerProfile *input, u32 selectionFlags) {
    if (Control_IsAButtonPressed(input) != 0) {
        return true;
    }
    if (selectionFlags == 0) {
        return false;
    }
    return Control_IsLeftPressed(input) != 0 || Control_IsRightPressed(input) != 0;
}

/* Runs the confirm action of an entry and closes the dialog, unless the action refuses. */
static void confirm_entry(MenuBuildEntry *entry, MenuBuildState *menu, MessageList *list) {
    MenuEntryConfirmCallback *confirm = entry->definition->confirm;

    if (confirm != NULL && confirm(entry, menu, list) == 0) {
        return;
    }
    menu->state = 3;
}

s32 Menu_UpdateMenuEntries(MenuBuildState *menu, MessageList *list) {
    struct ControllerProfile *input = menu->input;
    s32 closeRequested = 0;
    /* The motion of a dialog and of its sliders steps once an authored frame. Its buttons are read on every tick. */
    const bool due = Game_AuthoredFrameDue();
    const f32 advance = due ? literals_Scene_GetPlatformRoutePoint : 0.0f;
    const s32 slide = due ? 2 : 0;

    if (menu->definition->hold != NULL) {
        closeRequested = menu->definition->hold(menu, list);
    }
    run_entry_updates(menu, list);
    if (menu->selected < 0 || menu->selected >= menu->count) {
        return 0;
    }
    MenuBuildEntry *entry = ((MenuBuildEntry *)(menu->entries)) + menu->selected;
    menu->fade += advance;
    const u32 selectionFlags = entry->flags & 0x400000u;
    if (due) {
        Menu_StepSpriteFrame(menu);
    }
    if (step_dialog_motion(menu, advance)) {
        return 1;
    }
    if (menu->state >= 3 || menu->state < 0) {
        return 0;
    }
    if (closeRequested != 0) {
        menu->state = 4;
    }
    if ((entry->flags & 8u) != 0) {
        return 0;
    }
    const bool held = entry->type == 2 && slide_value(entry, (u32)input->buttons, slide);
    move_by_input(menu, input, selectionFlags, !held);
    if (menu->state != 2) {
        return 0;
    }
    if (confirm_pressed(input, selectionFlags)) {
        confirm_entry(entry, menu, list);
    }
    return 0;
}


extern void *Menu_GetListContext(s8 *);
extern u32 g_gameLoopFrameCount;
extern const f32 g_menuCenterFraction;

static void reset_extent(CItemInfo *item) {
    item->width = 0;
    item->height = 0;
    item->left = 0;
    item->right = 0;
    item->m_Top = 0;
    item->m_Bottom = 0;
}

/* Widens the bounds to hold one more item. */
static void grow_bounds(CItemInfo *bounds, const CItemInfo *item) {
    bounds->left = bounds->left < item->left ? bounds->left : item->left;
    bounds->right = bounds->right > item->right ? bounds->right : item->right;
    bounds->m_Top = bounds->m_Top < item->m_Top ? bounds->m_Top : item->m_Top;
    bounds->m_Bottom = bounds->m_Bottom > item->m_Bottom ? bounds->m_Bottom : item->m_Bottom;
}

static void empty_bounds(CItemInfo *bounds) {
    bounds->left = 1024;
    bounds->right = -1024;
    bounds->m_Top = 1024;
    bounds->m_Bottom = -1024;
}

/* The size of the block of all visible entries. An anchored one, flag 0x20000000, takes the whole range. */
static void measure_block(const MenuBuildState *menu, CItemInfo *bounds) {
    CItemInfo metrics = {0};

    empty_bounds(bounds);
    reset_extent(&metrics);
    for (s32 i = 0; i < menu->count; i++) {
        MenuBuildEntry *entry = &((MenuBuildEntry *)(menu->entries))[i];
        if ((entry->flags & 0x800000u) == 0) {
            continue;
        }
        if ((entry->flags & 0x20000000u) != 0) {
            reset_extent(&metrics);
            empty_bounds(&metrics);
        } else {
            Menu_MeasureMenuText(entry, &metrics);
        }
        grow_bounds(bounds, &metrics);
    }
    bounds->width = bounds->right - bounds->left;
    bounds->height = bounds->m_Bottom - bounds->m_Top;
}

/* The rectangle of one entry in the block: from the block's corner, or centred, left or right aligned. */
static CItemInfo place_entry(const MenuBuildEntry *entry, const CItemInfo *metrics, const CItemInfo *bounds,
                             f32 centerX) {
    CItemInfo placed = *metrics;

    if ((entry->flags & 0x20000000u) == 0) {
        placed.left += bounds->left;
        placed.right += bounds->left;
        placed.m_Top += bounds->m_Top;
        placed.m_Bottom += bounds->m_Top;
    }
    if ((entry->flags & 1u) != 0) {
        const s32 half = metrics->width / 2;
        placed.left = to_pixels(centerX - (f32)half);
        placed.right = placed.left + metrics->width;
    }
    if ((entry->flags & 2u) != 0) {
        placed.left = bounds->left;
        placed.right = placed.left + metrics->width;
    }
    if ((entry->flags & 4u) != 0) {
        placed.right = bounds->right;
        placed.left = placed.right - metrics->width;
    }
    return placed;
}

/* The pulsing bar behind the selected entry. */
static void draw_highlight(const MenuBuildState *menu, const CItemInfo *placed) {
    const f32 alpha = menu->openA * menu->openB *
                      ((sinf((f32)(g_gameLoopFrameCount * 10u) * 0.017453294f) + 1.0f) * 50.0f + 50.0f);
    OnScreen_DrawBevelBox(placed->left - 4, placed->m_Top, placed->right + 4, placed->m_Bottom, 0, 0, 255, 0, 10,
                          to_byte(alpha));
    g_multiplayerItemRenderState = -1;
}

/* Measures one entry in turn. An anchored one covers its view. Its metrics carry over to the next. */
static void measure_entry(MenuBuildEntry *entry, const GameplayCamera *data, CItemInfo *metrics) {
    Menu_MeasureMenuText(entry, metrics);
    if ((entry->flags & 0x20000000u) != 0) {
        reset_extent(metrics);
        metrics->left = to_pixels(data->viewLeft);
        metrics->m_Top = to_pixels(data->viewTop);
    }
}

/* Lay out visible menu entries and draw their callbacks with a pulsing selection highlight. */
void Menu_DrawMenuEntries(MenuBuildState *menu, MessageList *list) {
    CItemInfo bounds = {0};
    CItemInfo metrics = {0};
    GameplayCamera *data = (GameplayCamera *)Menu_GetListContext((s8 *)list);

    measure_block(menu, &bounds);
    if (bounds.width < 0 || bounds.height < 0) {
        return;
    }
    const f32 centerX = data->viewLeft + data->viewWidth * g_menuCenterFraction + (f32)menu->x;
    const f32 centerY = data->viewTop + data->viewHeight * g_menuCenterFraction + (f32)menu->y;
    const s32 halfWidth = bounds.width / 2;
    const s32 halfHeight = bounds.height / 2;
    bounds.left = to_pixels(centerX - (f32)halfWidth);
    bounds.right = to_pixels(centerX + (f32)halfWidth);
    bounds.m_Top = to_pixels(centerY - (f32)halfHeight);
    bounds.m_Bottom = to_pixels(centerY + (f32)halfHeight);
    reset_extent(&metrics);
    g_multiplayerItemRenderState = -1;
    for (s32 i = 0; i < menu->count; i++) {
        MenuBuildEntry *entry = &((MenuBuildEntry *)(menu->entries))[i];
        if ((entry->flags & 0x800000u) == 0) {
            continue;
        }
        metrics.entryIndex = i;
        measure_entry(entry, data, &metrics);
        CItemInfo placed = place_entry(entry, &metrics, &bounds, centerX);
        if (menu->selected == i && entry->type != 3 && (entry->flags & 8u) == 0) {
            draw_highlight(menu, &placed);
        }
        if (entry->definition->draw != NULL) {
            entry->definition->draw(entry, &placed, &bounds, menu);
        }
    }
}


#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/VIDEO_DIMENSIONS.H"
extern s32 g_hudReferenceViewportWidth;
/* Draws the dark backing panel behind a menu: as wide as the screen, centred on the menu's anchor, and as
 * tall as a fraction of the screen height less a margin. The relative pass places it above the anchor, the
 * other below. Measures every entry first and draws nothing when the menu has no extent. */
void Menu_DrawMenuPanel(MenuBuildState *menu, MenuBuildEntry *text, s32 relative) {
    GameplayCamera *data = (GameplayCamera *)(menu->context);
    CItemInfo panel;
    CItemInfo bounds;
    s32 i;
    f32 centerX;
    f32 height;
    s32 top;
    (void)text;
    panel.left = 1024;
    panel.right = -1024;
    panel.m_Top = 1024;
    panel.m_Bottom = -1024;
    bounds.width = 0;
    bounds.height = 0;
    bounds.left = 0;
    bounds.right = 0;
    bounds.m_Top = 0;
    bounds.m_Bottom = 0;
    for (i = 0; i < menu->count; i++) {
        Menu_MeasureMenuText(&((MenuBuildEntry *)(menu->entries))[i], &bounds);
        panel.left = panel.left < bounds.left ? panel.left : bounds.left;
        panel.right = panel.right > bounds.right ? panel.right : bounds.right;
        panel.m_Top = panel.m_Top < bounds.m_Top ? panel.m_Top : bounds.m_Top;
        panel.m_Bottom = panel.m_Bottom > bounds.m_Bottom ? panel.m_Bottom : bounds.m_Bottom;
    }
    panel.width = panel.right - panel.left;
    panel.height = panel.m_Bottom - panel.m_Top;
    if (panel.width < 0 || panel.height < 0) {
        return;
    }
    centerX = data->viewLeft + data->viewWidth * 0.5f + (f32)menu->x;
    panel.width = SCREEN_WD;
    const s32 halfWidth = panel.width / 2;
    panel.left = to_pixels(centerX - (f32)halfWidth);
    panel.right = to_pixels(centerX + (f32)halfWidth);
    height = (f32)SCREEN_HT * 0.21621622f;
    if (SCREEN_HT >= 223) {
        height -= 13.0f;
    } else {
        height -= 9.0f;
    }
    if (relative != 0) {
        top = to_pixels(data->viewTop + data->viewHeight + (f32)menu->y - height);
    } else {
        top = to_pixels(data->viewTop + (f32)menu->y);
    }
    panel.m_Top = top;
    panel.m_Bottom = to_pixels((f32)top + height);
    panel.height = panel.m_Bottom - panel.m_Top;
    OnScreen_DrawBevelBox(panel.left, panel.m_Top, panel.right, panel.m_Bottom, 1, 0, 0, 0, 0, to_byte(menu->openA * 192.0f));
}
