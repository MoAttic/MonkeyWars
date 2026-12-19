#include "PORT/VALUE_BITS.H"
#include "MATH/N64_ENG.H"
#include "COMMON/FRUSTUM.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/CALLBACK.H"
#include "COMMON/RECORD.H"
#include "COMMON/WIDGETRECAT1A.H"
#include "COMMON/SLOTRECATCV1.H"
#include "COMMON/WIDGETRECAT34.H"
#include "TYPES.H"
#include "COMMON/REQUESTRECAT10.H"
#include "FRONTEND/WIDGET_FINDWIDGETATPOINT.H"
#include "FRONTEND/FRONTEND_OPENRESOURCEARCHIVE.H"
#include "MATH/SM_SMNGR.H"
#include "RESMGR/STREAM.H"
#include "MATH/math_controller_events.H"
#include "MATH/N64_ENG.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "MATH/MENU.H"
#include "COMMON/OBJRECAT3CV2.H"
#include "include_asm.h"
#include "COMMON/ANIMATION.H"
#include "COMMON/LONE/FRONTEND_VIEWPORT_WIDTH.H"
#include "PORT/NATIVE_OPTIONS.H"
#include "ui/n64c_menu_pointer.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/PAKMENU.H"
#include "MENU/CHARACTER_SELECTION_IDS.H"
#include "MENU/SCROLL.H"
#include "ui/n64c_hud.h"
#include "PORT/NATIVE_SPAN.H"

extern int SmSmngr_DeactivateCurrentScreen(s32 screenOwner);

extern void Node_ReleaseReferencedBuffer(s32 bufferId);

#include "COMMON/WIDGETRECAT1A.H"
extern void Widget_DrawVisibleWidgetClipped(void *, DrawArgsFrontendDrawVisibleWidgetClipped);

extern s32 Widget_ComputeWidgetBounds(QuadN64EngDrawNumericWidgetChildren *, QuadN64EngDrawNumericWidgetChildren *, void *, MenuDrawEventArgs *);

/* Moves menu focus and sends leave and enter events through menu and element callbacks. */

extern Element *FindMenuElement(s32 id);
static inline s32 send_event(s32 value, s32 event, s32 source, s32 amount, s32 context) {
    ScreenManager *manager;
    s32 locked;
    s32 index;
    s32 minusOne;
    s32 saved;
    s32 result;

    if (Node_IsValidScreenIndex(value) != 0) {
#if __SIZEOF_POINTER__ > 4
        if (value != GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].owner) {
#else
#line 53
        if (value != g_screenManager->screens[g_screenManager->current].owner) {
#endif
#line 54
            return 0;
        }
    }
    manager = g_screenManager;
    locked = manager->focus;
    index = manager->current;
    minusOne = -1;
    if ((value == locked) || (index == minusOne)) {
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(g_screenManager->callback)!= 0) {
#else
#line 64
    if (g_screenManager->callback != 0) {
#endif
#line 65
        saved = g_screenManager->handled;
        g_screenManager->handled = 0;
#if __SIZEOF_POINTER__ > 4
        result = GUEST_GET_CB(g_screenManager->callback, s32 (*)(s32, s32, s32, s32))(event, source, amount, context);
#else
#line 67
        result = g_screenManager->callback(event, source, amount, context);
#endif
#line 68
        if (g_screenManager->handled == 1) {
            g_screenManager->handled = saved;
            return result;
        }
        g_screenManager->handled = saved;
    }
#if __SIZEOF_POINTER__ > 4
    if (value == GUEST_GET(GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].primary, struct Element *)->id) {
#else
#line 74
    if (value == g_screenManager->screens[g_screenManager->current].primary->id) {
#endif
#line 75
        result = SmSmngr_DispatchPrimaryScreenEvent(event, source, amount, context);
    } else {
        result = DispatchElementEvent(value, event, source, amount, context);
    }
    return result;
}

typedef s32 (*FuncPtr)(s32, s32, s32, s32);

/** Mark the global object's field at offset 0x520. */

s32 SmXlate_SwitchScreen(s32);

void Menu_PopScreen(void) {
    s32 index;
    n64c_menu_pointer_clear();

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].primary)!= 0) {
#else
#line 94
    if (g_screenManager->screens[g_screenManager->current].primary != 0) {
#endif
#line 95
#if __SIZEOF_POINTER__ > 4
        SmSmngr_DeactivateCurrentScreen(GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current - 1].owner);
#else
#line 95
        SmSmngr_DeactivateCurrentScreen(g_screenManager->screens[g_screenManager->current - 1].owner);
#endif
#line 96
#if __SIZEOF_POINTER__ > 4
        StreamBufferFree(&GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].data);
#else
#line 96
        StreamBufferFree(&g_screenManager->screens[g_screenManager->current].data);
#endif
#line 97
        {
#if __SIZEOF_POINTER__ > 4
            Element *element = GUEST_GET(GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].primary, Element *);
#else
#line 98
            Element *element = g_screenManager->screens[g_screenManager->current].primary;
#endif
#line 99
            Node_ReleaseReferencedBuffer(element->id);
        }
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].primary, 0);
#else
#line 102
    g_screenManager->screens[g_screenManager->current].primary = 0;
#endif
#line 103
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].owner = 0;
#else
#line 103
    g_screenManager->screens[g_screenManager->current].owner = 0;
#endif
#line 104
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].focus, 0);
#else
#line 104
    g_screenManager->screens[g_screenManager->current].focus = 0;
#endif
#line 105
    index = g_screenManager->current - 1;
    g_screenManager->current = index;
    if (index < g_screenManager->lowIndex) {
        g_screenManager->lowIndex = index;
    }
}

#include "PORT/MENU_WIDGET_KINDS.H"
#include "PORT/MENU_POINTER_IDS.H"
static const MenuPointerIds k_pointer_ids = MENU_POINTER_IDS_RUNNING;
void Menu_SetFocusedElement(s32 id);

enum {
    TRIAL_CATALOGUE = 10, CHARACTER_SELECT = 7, EQUIPMENT_SELECT = 8,
    PLAYER_STATISTICS = 16, CONTROLLER_PAK = 19, ARENA_SELECT = 20, BOT_SETUP = 23,
    MATCH_TRANSITION = 25, PLAYER_COUNT = 26
};
enum PointerRole {
    POINTER_NONE, POINTER_FOCUS, POINTER_CHARACTER_CARD, POINTER_CHARACTER_GRID,
    POINTER_CHARACTER_VARIANT, POINTER_EQUIPMENT, POINTER_EQUIPMENT_DEFAULT, POINTER_ARENA, POINTER_TRIAL,
    POINTER_BOT, POINTER_BOT_RANK, POINTER_OVERLAY
};

extern void SmpOverlay_ShowSlotNode(sm_dlmultiuser *, s32, NodeMenuShowSlotById *);
extern void Menu_SelectPlayerCharacterVariant(s32 player, s32 choice);
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_equipmentAndResultsScreen;
#else
#line 202
extern FourPlayerResultsScreen *g_equipmentAndResultsScreen;
#endif
extern StateFlags g_equipmentSecondaryWidgetIds[][19];
extern void Equip_SelectEquipmentColumn(s32 player, s32 column);
extern int Frontend_ArenaPointerIndex(const Element *element);
extern int Frontend_ArenaPointerSelect(int index);
extern int Frontend_TrialPointerIndex(const Element *element);
extern int Frontend_TrialPointerSelect(int index);
extern int Frontend_BotPointerIndex(const Element *element, int *rank);
extern void Frontend_BotPointerSelect(int index);
extern void Frontend_PakPointerRefresh(void);

static N64cMenuPointer menuPointer;
static Element *pointerHit;
static Element *pointerFocus;
static s32 pointerHitId;
static enum PointerRole pointerRole;
static s32 pointerSlot, pointerOwner;
static float pointerHitX;
static float pointerHitLeft, pointerHitWidth; /* the hit widget's draw-space left edge and width, as hit-tested */
/* The slider row a held left button took at its press (-1 for none), the screen it is on, and the row's draw-space left
 * and width taken then: a drag measures against them, so it keeps scrubbing after the cursor leaves the bar. */
static s32 scrubRow = -1, scrubOwner;
static float scrubLeft, scrubWidth;
static s32 pointerTracking;
static float pointerX, pointerY;

static sm_dlmultiuser *pointer_overlay(void)
{
#if __SIZEOF_POINTER__ > 4
    if (pointerOwner == PLAYER_STATISTICS && GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *) && GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->menuPhase == 3)
#else
#line 226
    if (pointerOwner == PLAYER_STATISTICS && g_profileStatisticsScreen && g_profileStatisticsScreen->menuPhase == 3)
#endif
#if __SIZEOF_POINTER__ > 4
        return GUEST_PTR(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->list, void *);
#else
#line 227
        return GUEST_PTR(g_profileStatisticsScreen->list, void *);
#endif
#if __SIZEOF_POINTER__ > 4
    if (pointerOwner == CONTROLLER_PAK && GUEST_GET(g_pakProfileScreenState, struct PakMenuController *) && GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->ready == 3)
#else
#line 228
    if (pointerOwner == CONTROLLER_PAK && g_pakProfileScreenState && g_pakProfileScreenState->ready == 3)
#endif
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->list, sm_dlmultiuser *);
#else
#line 229
        return g_pakProfileScreenState->list;
#endif
    return 0;
}

static s32 overlay_cell(const Widget *widget, const sm_dlmultiuser *overlay)
{
    const Widget *shown = (const Widget *)GUEST_GET(overlay->shown[0], const Widget *);
    return shown && GUEST_GET(widget->parent, const Widget *) == GUEST_GET(shown->parent, const Widget *) && widget->kind == shown->kind &&
        (widget->flags & 0x10);
}

static s32 pointer_cue(const Widget *widget, s32 imageId)
{
    const Widget *child;
    if (widget->kind == 3) return widget->id == imageId;
    if (widget->kind != 1) return 0;
    for (child = GUEST_GET(widget->child, const Widget *); child; child = GUEST_GET(child->next, const Widget *)) {
        if (child->kind == 3 && child->id == imageId) return 1;
    }
    return 0;
}

static enum PointerRole pointer_role(const Element *element, s32 *slot)
{
    s32 i;
    const Widget *widget = (const Widget *)element;
    switch (pointerOwner) {
    case CHARACTER_SELECT:
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *) && GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[0].selectionState == 1) {
#else
#line 257
        if (g_characterSelectionMenu && g_characterSelectionMenu->players[0].selectionState == 1) {
#endif
#if __SIZEOF_POINTER__ > 4
            const sm_dlmultiuser *overlay = (const sm_dlmultiuser *)GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->slotOverlay, const sm_dlmultiuser *);
#else
#line 258
            const sm_dlmultiuser *overlay = (const sm_dlmultiuser *)GUEST_GET(g_characterSelectionMenu->slotOverlay, const sm_dlmultiuser *);
#endif
            const Widget *card = (const Widget *)GUEST_GET(overlay->shown[0], const Widget *);
            const SlotSelectionLayout *layout = &g_characterSelectionMenuEntries[0];
            if (card && widget == GUEST_GET(card->parent, const Widget *)) return POINTER_CHARACTER_GRID;
            if (overlay_cell(widget, overlay)) return POINTER_CHARACTER_CARD;
            for (i = 0; i < 3; ++i) {
                if (element->id == layout->cells[i].id) {
                    *slot = i;
                    return POINTER_CHARACTER_VARIANT;
                }
            }
            if (pointer_cue(widget, k_pointer_ids.skin_cue)) return POINTER_CHARACTER_VARIANT;
        }
        break;
    case EQUIPMENT_SELECT:
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_equipmentAndResultsScreen, FourPlayerResultsScreen *) && GUEST_GET(g_equipmentAndResultsScreen, FourPlayerResultsScreen *)->panels[0].state == 1) {
#else
#line 274
        if (g_equipmentAndResultsScreen && g_equipmentAndResultsScreen->panels[0].state == 1) {
#endif
            for (i = 0; i < 6; ++i) {
                if (element->id == g_equipmentSecondaryWidgetIds[0][i].value) {
                    *slot = i;
                    return POINTER_EQUIPMENT;
                }
            }
            if (pointer_cue(widget, k_pointer_ids.default_cue))
                return POINTER_EQUIPMENT_DEFAULT;
        }
        break;
    case ARENA_SELECT:
        *slot = Frontend_ArenaPointerIndex(element);
        if (*slot >= 0) return POINTER_ARENA;
        break;
    case TRIAL_CATALOGUE:
        *slot = Frontend_TrialPointerIndex(element);
        if (*slot >= 0) return POINTER_TRIAL;
        break;
    case BOT_SETUP: {
        int rank;
        *slot = Frontend_BotPointerIndex(element, &rank);
        if (*slot >= 0) return rank ? POINTER_BOT_RANK : POINTER_BOT;
        break;
    }
    case PLAYER_STATISTICS:
    case CONTROLLER_PAK: {
        const sm_dlmultiuser *overlay = pointer_overlay();
        if (overlay && overlay_cell(widget, overlay)) return POINTER_OVERLAY;
        break;
    }
    }
    if (element->id >= 0 && ((element->flags & 0x10) || element == pointerFocus) && FindKindHandler(element->kind))
        return POINTER_FOCUS;
    return POINTER_NONE;
}

s32 Menu_PointerDrawPoint(float *x, float *y)
{
    if (!pointerTracking) return 0;
    *x = pointerX;
    *y = pointerY;
    return 1;
}

void Menu_PointerDrawHit(Element *element, float across, float left, float width)
{
    s32 slot = -1;
    const enum PointerRole role = pointer_role(element, &slot);
    if (!role) return;
    /* Draw callbacks can submit temporary copies. Focus must address the live row. */
    if (role == POINTER_FOCUS && (element->id < 0 || FindMenuElement(element->id) != element)) return;
    pointerHit = element;
    pointerHitId = element->id;
    pointerRole = role;
    pointerSlot = slot;
    pointerHitX = across;
    pointerHitLeft = left;
    pointerHitWidth = width;
}

typedef struct {
    ScreenManager *manager;
    s32 index;
    s32 owner;
    Element *root;
} MenuPointerTarget;

static s32 pointer_target_current(const MenuPointerTarget *target)
{
    ScreenEntry *screens = target->manager ? GUEST_GET(target->manager->screens, ScreenEntry *) : 0;
    return target->root && target->manager == g_screenManager && target->index == target->manager->current &&
        target->owner == screens[target->index].owner &&
        target->root == GUEST_GET(screens[target->index].primary, Element *);
}

static s32 pointer_fade_closing(const struct ScreenEventTreeNode *node)
{
    enum { FADE_CLOSING = 2 };
    for (; node; node = GUEST_GET(node->left, const struct ScreenEventTreeNode *)) {
        const struct ScreenEventTreeNode *right;
        if (node->type == MENU_KIND_FADE && ((const MenuFadeWidget *)node)->phase == FADE_CLOSING)
            return 1;
        right = GUEST_GET(node->right, const struct ScreenEventTreeNode *);
        if (right && pointer_fade_closing(right)) return 1;
    }
    return 0;
}

static MenuPointerTarget update_pointer_target(void)
{
    ScreenManager *manager = g_screenManager;
    const s32 index = manager ? manager->current : -1;
    const ScreenEntry *screen = index >= 0 ? &GUEST_GET(manager->screens, ScreenEntry *)[index] : 0;
    Element *root = screen ? GUEST_GET(screen->primary, Element *) : 0;
    const s32 blocked = !root || NativeOptions_PointerFocusLocked(screen->owner) ||
        pointer_fade_closing(GUEST_GET(root->right, const struct ScreenEventTreeNode *)) ||
#if __SIZEOF_POINTER__ > 4
        (screen->owner == CHARACTER_SELECT && (!GUEST_GET(g_characterSelectionMenu, SelectionScreenState *) || GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->phase != 3)) ||
#else
#line 369
        (screen->owner == CHARACTER_SELECT && (!g_characterSelectionMenu || g_characterSelectionMenu->phase != 3)) ||
#endif
#if __SIZEOF_POINTER__ > 4
        (screen->owner == EQUIPMENT_SELECT && (!GUEST_GET(g_equipmentAndResultsScreen, FourPlayerResultsScreen *) || GUEST_GET(g_equipmentAndResultsScreen, FourPlayerResultsScreen *)->state != 3));
#else
#line 370
        (screen->owner == EQUIPMENT_SELECT && (!g_equipmentAndResultsScreen || g_equipmentAndResultsScreen->state != 3));
#endif
    n64c_menu_pointer_target(index, root, blocked);
    return (MenuPointerTarget){manager, index, screen ? screen->owner : 0, blocked ? 0 : root};
}

static void route_pointer(void *context, s32 event, s32 pressed)
{
    const MenuPointerTarget *target = context;
    if (!pointer_target_current(target)) return;
    s32 control = pressed;
    s32 magnitude = pressed ? (event == N64C_MENU_LEFT || event == N64C_MENU_DOWN ? -10000 : 10000) : 0;
    if (event == N64C_MENU_CONFIRM || event == N64C_MENU_BACK) {
        enum { CONTROL_A = 11, CONTROL_B = 12, EVENT_BUTTON_RELEASE = 11 };
        control = event == N64C_MENU_CONFIRM ? CONTROL_A : CONTROL_B;
        /* Confirm and Back are already press edges. Event 11 is the raw release. */
        if (!pressed) event = EVENT_BUTTON_RELEASE;
        magnitude = 0;
    }
    Menu_RouteElementEvent(GUEST_GET(target->manager->screens, ScreenEntry *)[target->index].owner, event, 3 << 16, control, magnitude);
}

static void pointer_press(MenuPointerTarget *target, s32 event)
{
    route_pointer(target, event, 1);
    route_pointer(target, event, 0);
}

static void pointer_shortcut(MenuPointerTarget *target, s32 control)
{
    if (pointer_target_current(target))
        Menu_RouteElementEvent(target->owner, 10, 3 << 16, control, 0);
}

static void character_pointer(MenuPointerTarget *target, enum N64cPointerAction action)
{
#if __SIZEOF_POINTER__ > 4
    SelectionScreenPlayer *player = &GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[0];
#else
    SelectionScreenPlayer *player = &g_characterSelectionMenu->players[0];
#endif
#if __SIZEOF_POINTER__ > 4
    sm_dlmultiuser *overlay = (sm_dlmultiuser *)GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->slotOverlay, sm_dlmultiuser *);
#else
#line 407
    sm_dlmultiuser *overlay = (sm_dlmultiuser *)GUEST_GET(g_characterSelectionMenu->slotOverlay, sm_dlmultiuser *);
#endif
    Widget *shown = (Widget *)GUEST_GET(overlay->shown[0], Widget *);
    if (!shown || overlay->locked[0]) return;

    if (pointerRole == POINTER_CHARACTER_VARIANT) {
        if (action != N64C_POINTER_CONFIRM && !n64c_menu_pointer_delta(action)) return;
        if (player->kind < 0) return;
        if (pointerSlot >= 0) {
            const SlotSelectionLayout *layout = &g_characterSelectionMenuEntries[0];
#if __SIZEOF_POINTER__ > 4
            const MenuWidget *cover = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, void *),
                                                                  layout->options[pointerSlot].id);
#else
#line 416
            const MenuWidget *cover = Node_FindWidgetByResourceId(GUEST_GET(g_characterSelectionMenu->screen, void *),
                                                                  layout->options[pointerSlot].id);
#endif
            if (!cover || (cover->flags & 8)) return;
            if (player->choice != pointerSlot) Menu_SelectPlayerCharacterVariant(0, pointerSlot);
        } else {
            pointer_shortcut(target, 0);
        }
        return;
    }
    Widget *card = (Widget *)pointerHit;
    if (n64c_menu_pointer_delta(action)) {
        /* Row links can lead through locked portraits. Traverse the live sibling list for wheel steps. */
        Widget *node, *first = 0, *last = 0, *previous = 0, *next = 0;
        Widget *parent = GUEST_GET(shown->parent, Widget *);
        if (!parent) return;
        for (node = GUEST_GET(parent->child, Widget *); node; node = GUEST_GET(node->next, Widget *)) {
            if ((node->flags & 0x118) != 0x18 || node->kind != shown->kind) continue;
            if (!first) first = node;
            if (node != shown && !next && last == shown) next = node;
            if (node == shown) previous = last;
            last = node;
        }
        const s32 forward = action == N64C_POINTER_WHEEL_DOWN || action == N64C_POINTER_STEP_RIGHT ||
            action == N64C_POINTER_STEP_DOWN;
        card = forward ? (next ? next : first) : (previous ? previous : last);
    } else if (pointerRole != POINTER_CHARACTER_CARD) {
        return;
    }
    if (!card) return;
    if (shown != card) SmpOverlay_ShowSlotNode(overlay, 0, (void *)card);
    if (action == N64C_POINTER_CONFIRM) {
        if (shown != card && card->id == CHARACTER_EMPTY_SLOT) Menu_RandomizeCharacterPreview(0);
        pointer_press(target, N64C_MENU_CONFIRM);
    }
}

static void equipment_pointer(MenuPointerTarget *target, enum N64cPointerAction action)
{
#if __SIZEOF_POINTER__ > 4
    const struct ResultsPlayerPanel *player = &GUEST_GET(g_equipmentAndResultsScreen, FourPlayerResultsScreen *)->panels[0];
#else
    const struct ResultsPlayerPanel *player = &g_equipmentAndResultsScreen->panels[0];
#endif
    if ((player->mode == 0 && pointerSlot != 5) ||
        (player->mode == 1 && pointerSlot >= 3 && pointerSlot != 5)) return;
    if (player->selection != pointerSlot) Equip_SelectEquipmentColumn(0, pointerSlot);
    if (action == N64C_POINTER_CONFIRM) {
        pointer_press(target, pointerSlot == 5 ? N64C_MENU_CONFIRM :
                      (pointerHitX < 0.5f ? N64C_MENU_LEFT : N64C_MENU_RIGHT));
    } else {
        const s32 direction = n64c_menu_pointer_direction(action, N64C_POINTER_HORIZONTAL);
        if (direction) pointer_press(target, direction);
    }
}

static void overlay_pointer(MenuPointerTarget *target, enum N64cPointerAction action)
{
    sm_dlmultiuser *overlay = pointer_overlay();
    if (!overlay || overlay->locked[0]) return;
    const s32 direction = n64c_menu_pointer_direction(action, N64C_POINTER_VERTICAL);
    if (direction) {
        pointer_press(target, direction);
        return;
    }
    if (GUEST_GET(overlay->shown[0], void *) != (void *)pointerHit) {
        SmpOverlay_ShowSlotNode(overlay, 0, (void *)pointerHit);
        if (pointerOwner == CONTROLLER_PAK) Frontend_PakPointerRefresh();
    }
    if (action == N64C_POINTER_CONFIRM) pointer_press(target, N64C_MENU_CONFIRM);
}

static void bot_pointer(MenuPointerTarget *target, enum N64cPointerAction action)
{
    const s32 direction = n64c_menu_pointer_direction(action, N64C_POINTER_VERTICAL);
    if (action == N64C_POINTER_STEP_UP || action == N64C_POINTER_STEP_DOWN) {
        pointer_press(target, direction);
        return;
    }
    Frontend_BotPointerSelect(pointerSlot);
    if (action == N64C_POINTER_HOVER) return;
    if (pointerRole == POINTER_BOT_RANK || NativeOptions_IsTabBotParent(Menu_GetPreviousScreenOwner(0))) {
        pointer_shortcut(target, 0);
    } else if (action == N64C_POINTER_CONFIRM) {
        pointer_press(target, pointerHitX < 0.5f ? N64C_MENU_LEFT : N64C_MENU_RIGHT);
    } else {
        pointer_press(target, n64c_menu_pointer_delta(action) > 0 ? N64C_MENU_RIGHT : N64C_MENU_LEFT);
    }
}

/* A left button held on a slider bar. The press takes hold and jumps the bar to the click, a drag keeps it at the cursor
 * by the row's draw-space width taken at the press (the y is never read, so the cursor may leave the bar up or down),
 * and the release lets go. A press that lands off a bar, or on another kind of row, takes nothing and the usual click
 * follows on release. */
static void slide_pointer(MenuPointerTarget *target, enum N64cPointerAction action, s32 focused)
{
    if (action == N64C_POINTER_RELEASE) {
        scrubRow = -1;
    } else if (action == N64C_POINTER_PRESS) {
        Element *hit = pointerRole == POINTER_FOCUS ? FindMenuElement(pointerHitId) : 0;
        scrubRow = -1;
        if (!hit || hit != pointerHit || (hit->flags & 0x100) || pointerHitWidth <= 0.0f) return;
        if (!NativeOptions_PointerSlide(target->owner, hit->id, pointerHitX, 1)) return;
        scrubRow = hit->id;
        scrubOwner = target->owner;
        scrubLeft = pointerHitLeft;
        scrubWidth = pointerHitWidth;
        if (hit->id != focused) Menu_SetFocusedElement(hit->id);
    } else if (action == N64C_POINTER_DRAG && scrubRow >= 0) {
        if (scrubOwner != target->owner) scrubRow = -1;
        else NativeOptions_PointerSlide(target->owner, scrubRow, (pointerX - scrubLeft) / scrubWidth, 0);
    }
}

static void finish_pointer(MenuPointerTarget *target)
{
    const MenuPointerTarget current = update_pointer_target();
    if (!current.root || !pointer_target_current(target)) return;
    const ScreenEntry *screen = &GUEST_GET(target->manager->screens, ScreenEntry *)[target->index];
    Element *focusEl = GUEST_GET(screen->focus, Element *);
    const s32 focused = focusEl ? focusEl->id : -1;
    enum N64cPointerAction action = menuPointer.action;
    if (action == N64C_POINTER_HOVER || !n64c_menu_pointer_armed()) scrubRow = -1; /* a gesture is over, or a pad took over */
    {
        /* Tell the input side whether a press here is a slider's: its press, drags and release go to the bar in place
         * of the click. A scrub in hold stays one wherever the cursor is. */
        Element *under = pointerRole == POINTER_FOCUS ? FindMenuElement(pointerHitId) : 0;
        n64c_menu_pointer_slider_hover(scrubRow >= 0 ||
            (under && under == pointerHit && !(under->flags & 0x100) &&
             NativeOptions_PointerSliderRow(screen->owner, under->id)));
    }
    if (action == N64C_POINTER_PRESS || action == N64C_POINTER_DRAG || action == N64C_POINTER_RELEASE) {
        /* Never a list's, a card's or a cell's: those read these as the step they last knew. */
        if (n64c_menu_pointer_armed() || action == N64C_POINTER_RELEASE) slide_pointer(target, action, focused);
    } else if (!n64c_menu_pointer_armed()) {
        /* A hidden cursor never activates anything. */
    } else if (action == N64C_POINTER_BACK) {
        if (n64c_menu_pointer_inside(menuPointer)) pointer_press(target, N64C_MENU_BACK);
    } else if (screen->owner == MATCH_TRANSITION && action == N64C_POINTER_CONFIRM &&
               n64c_menu_pointer_inside(menuPointer)) {
        pointer_press(target, N64C_MENU_CONFIRM);
    } else if (pointerRole >= POINTER_CHARACTER_CARD && pointerRole <= POINTER_CHARACTER_VARIANT) {
        character_pointer(target, action);
    } else if (pointerRole == POINTER_EQUIPMENT) {
        equipment_pointer(target, action);
    } else if (pointerRole == POINTER_EQUIPMENT_DEFAULT) {
        if (action == N64C_POINTER_CONFIRM) pointer_shortcut(target, 0);
    } else if (pointerRole == POINTER_OVERLAY) {
        overlay_pointer(target, action);
    } else if (pointerRole == POINTER_BOT || pointerRole == POINTER_BOT_RANK) {
        bot_pointer(target, action);
    } else if (pointerRole == POINTER_ARENA || pointerRole == POINTER_TRIAL) {
        const s32 direction = n64c_menu_pointer_direction(action, N64C_POINTER_VERTICAL);
        if (direction) {
            pointer_press(target, direction);
        } else {
            s32 accept = 1;
            if (pointerRole == POINTER_ARENA) accept = Frontend_ArenaPointerSelect(pointerSlot);
            if (pointerRole == POINTER_TRIAL) accept = Frontend_TrialPointerSelect(pointerSlot);
            if (action == N64C_POINTER_CONFIRM) {
                if (accept > 0) pointer_press(target, N64C_MENU_CONFIRM);
                else if (accept == 0) pointer_shortcut(target, 0);
            }
        }
    } else {
        Element *hit = pointerRole == POINTER_FOCUS ? FindMenuElement(pointerHitId) : 0;
        if (hit != pointerHit || (hit && (hit->flags & 0x100))) hit = 0;
        s32 row = hit ? hit->id : -1;
        /* A page whose rows hold cells hit tests them first, and may take the action whole. */
        if (NativeOptions_PointerCell(screen->owner, row, pointerHitX, action)) {
            if (row >= 0 && row != focused) Menu_SetFocusedElement(row);
            update_pointer_target();
            return;
        }
        enum N64cPointerAxis axis = N64C_POINTER_LIST;
        if (hit && screen->owner == PLAYER_COUNT) axis = N64C_POINTER_VERTICAL;
        else if (hit && (hit->kind == MENU_KIND_SLIDER || hit->kind == MENU_KIND_LIST || hit->kind == MENU_KIND_NUMERIC ||
                         NativeOptions_PointerValueRow(screen->owner, row)))
            axis = N64C_POINTER_HORIZONTAL;

        if (hit && action == N64C_POINTER_CONFIRM && NativeOptions_PointerSlide(screen->owner, row, pointerHitX, 1))
            action = N64C_POINTER_HOVER; /* a click that came with no press ahead of it still jumps the bar */
        else if (hit && (axis == N64C_POINTER_HORIZONTAL || screen->owner == PLAYER_COUNT) &&
            action == N64C_POINTER_CONFIRM)
            action = NativeOptions_PointerClick(screen->owner, row, pointerHitX);
        if (screen->owner == PLAYER_COUNT) {
            if (action == N64C_POINTER_STEP_LEFT) action = N64C_POINTER_STEP_DOWN;
            if (action == N64C_POINTER_STEP_RIGHT) action = N64C_POINTER_STEP_UP;
        }
        if (!hit && action == N64C_POINTER_CONFIRM) {
            /* A click on the menu's own empty space confirms the focused row. One outside the menu does nothing. */
            if (!n64c_menu_pointer_inside(menuPointer) || !focusEl || (focusEl->flags & 0x100)) {
                update_pointer_target();
                return;
            }
            row = focused;
        } else if (!hit && n64c_menu_pointer_inside(menuPointer) &&
                   (action == N64C_POINTER_WHEEL_UP || action == N64C_POINTER_WHEEL_DOWN))
            row = focused;
        n64c_menu_pointer_dispatch(action, row, focused, axis, Menu_SetFocusedElement, route_pointer, target);
    }
    update_pointer_target();
}

void Menu_SyncDrawViewportBounds(void) {
    /* SmSmngr_InitializeScreenManager caches the video mode active when the frontend opened
     * (480x360 on Pause with Expansion Pak). Screen 22 then switches to 284x222 via
     * Frontend_RequestScreenMode, leaving g_screenDrawWidth/Height and
     * g_frontendViewportWidth/Height stale until synced to the live framebuffer size. */
    if (n64c_enhanced_menus()) {
        int width = 0, height = 0;
        N64Eng_GetScreenSize(&width, &height);
        if (width > 0 && height > 0 &&
            (width != g_screenDrawWidth || height != g_screenDrawHeight ||
             g_frontendViewportWidth != width - 1 || g_frontendViewportHeight != height - 1)) {
            g_screenDrawWidth = width;
            g_screenDrawHeight = height;
            Node_SetDisplayClipBounds(width, height);
        }
    }
}

void Menu_DrawScreenStack(void) {
    MenuDrawEventArgs args;
    QuadN64EngDrawNumericWidgetChildren first;
    QuadN64EngDrawNumericWidgetChildren basis;
    s32 delta;
    s32 index;
    s32 offset;
    s32 now;

    Menu_SyncDrawViewportBounds();
    args.word0 = g_screenManager->eventArgument0;
    args.word4 = g_screenManager->eventArgument1;
    args.byte14 = 0xFF;
    args.word8 = 0;
    args.wordC = g_menuDefaultEventWord;
    args.word10 = g_menuDefaultEventWord;
    args.word18 = g_screenManager->eventArgument0;
    g_menuEventCount = 0;
    args.word20 = g_screenManager->eventArgument1;
    args.word1C = g_screenDrawWidth - 1;
    args.word24 = g_screenDrawHeight - 1;

    now = (s32)(N64Eng_GetTimeSeconds() * g_menuTimeTickScale);
    if (s_smackFormat == 0) {
        s_smackFormat = now;
    }
    delta = now - s_smackFormat;
    s_smackFormat = now;
    DispatchScreenRangeEvent(0, 3594, 0, &args, delta);

    index = g_screenManager->lowIndex;
    MenuPointerTarget target = update_pointer_target();
    const s32 pointerReady = target.root && target.index >= index && n64c_menu_pointer_take(&menuPointer);
    if (pointerReady) {
        int width, height;
        /* The menu manager cached its clip size before the frontend selected this video mode. */
        N64Eng_GetScreenSize(&width, &height);
        pointerX = menuPointer.x * width;
        pointerY = menuPointer.y * height;
    }
    pointerFocus = pointerReady ? GUEST_GET(GUEST_GET(target.manager->screens, ScreenEntry *)[target.index].focus, Element *) : 0;
    pointerHit = 0;
    pointerRole = POINTER_NONE;
    pointerOwner = target.owner;
    /* Enhanced Menus: the screens' draws are the menu section the renderer may grade. */
#if __SIZEOF_POINTER__ > 4
    n64c_native_menu_section(GUEST_PTR(GUEST_GET(g_currentTaskFrame, Frame *)->commands, const void *), GUEST_GET(g_displayListCursor, Gfx *), 1);
    /* The pause panel's zoom goes into the list with the section, for the native list walker (PORT/NATIVE_SPAN.H). */
    if (n64c_native_menu_zoom() != 1.0f) {
        NATIVE_SPAN(N64C_MARK_MENU_ZOOM_BEGIN, Native_SpanFixed(n64c_native_menu_zoom()));
    }
#else
#line 260
    n64c_native_menu_section(GUEST_PTR(g_currentTaskFrame->commands, const void *), g_displayListCursor, 1);
#endif
    if (g_screenManager->current >= index) {
        offset = index * 28;
        do {
            index++;
            N64Eng_RenderNoop();
#if __SIZEOF_POINTER__ > 4
            n64c_native_menu_page(GUEST_GET(GUEST_GET(g_screenManager->screens, ScreenEntry *)[index - 1].primary, Element *), GUEST_GET(g_displayListCursor, Gfx *));
#else
#line 266
            n64c_native_menu_page(GUEST_GET(GUEST_GET(g_screenManager->screens, ScreenEntry *)[index - 1].primary, Element *), g_displayListCursor);
#endif
            pointerTracking = pointerReady && index - 1 == target.index
                && menuPointer.action != N64C_POINTER_BACK && n64c_menu_pointer_inside(menuPointer);
#if __SIZEOF_POINTER__ > 4
            Widget_DrawVisibleWidgetClipped(GUEST_GET(*GUEST_PTR((offset + GUEST_GET_WORD(g_screenManager->screens)), N64cGuestPtr *), void *), VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#else
#line 559
            Widget_DrawVisibleWidgetClipped(*(void **)(offset + (s32)g_screenManager->screens), VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#endif
#line 560
            pointerTracking = 0;
            Widget_ResetTextClipBounds();
            N64Eng_ResetRenderState();
            Widget_ComputeWidgetBounds(&first, &basis,
#if __SIZEOF_POINTER__ > 4
                          GUEST_GET(*GUEST_PTR((offset + GUEST_GET_WORD(g_screenManager->screens)), N64cGuestPtr *), void *), &args);
#else
#line 566
                          *(void **)(offset + (s32)g_screenManager->screens), &args);
#endif
#line 567
            offset += 28;
        } while (g_screenManager->current >= index);
    }
#if __SIZEOF_POINTER__ > 4
    if (n64c_native_menu_zoom() != 1.0f) {
        NATIVE_SPAN(N64C_MARK_MENU_ZOOM_END, 0);
    }
    n64c_native_menu_section(GUEST_PTR(GUEST_GET(g_currentTaskFrame, Frame *)->commands, const void *), GUEST_GET(g_displayListCursor, Gfx *), 0);
#else
#line 282
    n64c_native_menu_section(GUEST_PTR(g_currentTaskFrame->commands, const void *), g_displayListCursor, 0);
#endif
    DispatchScreenRangeEvent(0, 3594, 1, 0, delta);
    g_menuElementLoadCount = 0;
    if (pointerReady) finish_pointer(&target);
}

void Menu_SetFocusedElement(s32 id) {
    Element *previous;

    ScreenManager *manager = g_screenManager;
    if (manager == 0 || manager->current < 0) {
        return;
    }
    s32 index = manager->current;
    ScreenEntry *screen = &GUEST_GET(manager->screens, ScreenEntry *)[index];
    Element *root = GUEST_GET(screen->primary, Element *);
    if (root == 0 || GetMenuScreenOwner() != screen->owner) {
        return;
    }
    Element *element = FindMenuElement(id);
    if (element == 0 || FindKindHandler(element->kind) == 0) {
        return;
    }
    previous = GUEST_GET(screen->focus, Element *);
    if (previous != 0) {
        send_event(previous->id, 16,0,0,0);
        /* A leave handler can switch screens or remove the requested widget. */
        if (g_screenManager != manager || manager->current != index ||
            GUEST_GET(screen->primary, Element *) != root || GetMenuScreenOwner() != screen->owner) {
            return;
        }
        element = FindMenuElement(id);
        if (element == 0) {
            return;
        }
    }
    GUEST_SET(screen->focus, element);
    send_event(id, 15,0,0,0);
}

void Menu_DestroyScreenManager(void) {
    ScreenManager *manager;
    s32 lowIndex;
    s32 one;

    manager = g_screenManager;
    lowIndex = manager->lowIndex;
    if (manager->current >= lowIndex) {
        one = 1;
        do {
            manager->screenChangePending = one;
            Menu_PopScreen();
            manager = g_screenManager;
        } while (manager->current >= lowIndex);
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(g_screenManager->callback)!= 0) {
#else
#line 310
    if (g_screenManager->callback != 0) {
#endif
#line 311
#if __SIZEOF_POINTER__ > 4
        GUEST_GET_CB(g_screenManager->callback, s32 (*)(s32, s32, s32, s32))(3589, 0, 0, 0);
#else
#line 311
        g_screenManager->callback(3589, 0, 0, 0);
#endif
#line 312
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(g_screenManager->cache)!= 0) {
#else
#line 313
    if (g_screenManager->cache != 0) {
#endif
#line 314
#if __SIZEOF_POINTER__ > 4
        Cache_FreeMemory(GUEST_GET(g_screenManager->cache, void *));
#else
#line 314
        Cache_FreeMemory(g_screenManager->cache);
#endif
#line 315
    }
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_screenManager->screens, void *));
#else
#line 316
    Cache_FreeMemory(g_screenManager->screens);
#endif
#line 317
    Cache_FreeMemory(g_screenManager);
#if __SIZEOF_POINTER__ > 4
/* manual-region: screen-manager-clear */
    g_screenManagerWord = 0;
#else
#line 653
    g_screenManager = 0;
#endif
#line 654
    Controller_FreeControllerContext();
    Node_NoOperation();
    Node_ClearResourceInitializationFlag();
}

void Menu_SetEventCallback(FuncPtr callback) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_CB(g_screenManager->callback, callback);
#else
#line 325
    g_screenManager->callback = callback;
#endif
#line 326
    if (callback != 0) {
        callback(3588, 0, 0, 0);
    }
}

void Menu_SetPagingEnabled(s32 enabled) {
    if (enabled != 0) {
        g_screenManager->paging = (s32) (g_screenManager->paging | 1);
        return;
    }
    g_screenManager->paging = (s32) (g_screenManager->paging & ~1);
}

void Menu_SetScreenOwnerOverride(int screenOwner) {
    g_menuScreenOwnerOverride = screenOwner;
}

s32 Menu_RouteElementEvent(s32 value, s32 event, s32 source, s32 control, s32 extra) {
    ScreenManager *manager;
    s32 blockedValue;
    s32 index;
    s32 minusOne;
    s32 saved;
    s32 result;
    Element *element;

    if (Node_IsValidScreenIndex(value) != 0) {
#if __SIZEOF_POINTER__ > 4
        if (value != GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].owner) {
#else
#line 353
        if (value != g_screenManager->screens[g_screenManager->current].owner) {
#endif
#line 354
            return 0;
        }
    }
    manager = g_screenManager;
    blockedValue = manager->focus;
    index = manager->current;
    minusOne = -1;
    if ((value == blockedValue) || (index == minusOne)) {
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(g_screenManager->callback)!= 0) {
#else
#line 364
    if (g_screenManager->callback != 0) {
#endif
#line 365
        saved = g_screenManager->handled;
        g_screenManager->handled = 0;
#if __SIZEOF_POINTER__ > 4
        result = GUEST_GET_CB(g_screenManager->callback, s32 (*)(s32, s32, s32, s32))(event, source, control, extra);
#else
#line 367
        result = g_screenManager->callback(event, source, control, extra);
#endif
#line 368
        if (g_screenManager->handled == 1) {
            g_screenManager->handled = saved;
            return result;
        }
        g_screenManager->handled = saved;
    }
#if __SIZEOF_POINTER__ > 4
    element = GUEST_GET(GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].primary, Element *);
#else
#line 374
    element = g_screenManager->screens[g_screenManager->current].primary;
#endif
#line 375
    if (value == element->id) {
        result = SmSmngr_DispatchPrimaryScreenEvent(event, source, control, extra);
    } else {
        result = DispatchElementEvent(value, event, source, control, extra);
    }
    return result;
}

void MarkMenuEventHandled(void) {
    ScreenManager *object = g_screenManager;
    object->handled = 1;
}

void Menu_SetElementUserData(s32 elementId, s32 userData) {
    ((ObjRecAt40V1 *)FindMenuElement(elementId))->value = userData;
}

void Menu_SetKindEventHandler(s32 id, s32 mode, MenuElementHandler handler)
{
    s32 index = -1;
    s32 i;
    struct MenuHandlerEntry *entry = &g_screenManager->handlers[0];

    for (i = 0; i < 64; i++, entry++) {
        if (entry->id == id) {
            index = i;
            break;
        }
    }
    entry = &g_screenManager->handlers[index];
    if (mode == 1) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_CB(entry->default_handler, handler);
#else
#line 406
        entry->default_handler = handler;
#endif
#line 407
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(entry->override_handler, 0);
#else
#line 407
        entry->override_handler = 0;
#endif
#line 408
        return;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_CB(entry->override_handler, handler);
#else
#line 410
    entry->override_handler = handler;
#endif
#line 411
}

/* The twenty-byte table owns callable values at +4 and +8. The override
 * takes precedence; an absent identifier yields no handler. */
MenuElementHandler FindKindHandler(s32 id)
{
    s32 i;
    s32 *key;
    struct MenuHandlerEntry *entry;

    key = &g_screenManager->handlers[0].id;
    entry = &g_screenManager->handlers[0];
    for (i = 0; i < 64; i++) {
        if (*key == id) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(entry->override_handler)!= 0) {
#else
#line 425
            if (entry->override_handler != 0) {
#endif
#line 426
#if __SIZEOF_POINTER__ > 4
                return GUEST_GET_CB(entry->override_handler, MenuElementHandler);
#else
#line 426
                return entry->override_handler;
#endif
#line 427
            }
#if __SIZEOF_POINTER__ > 4
            return GUEST_GET_CB(entry->default_handler, MenuElementHandler);
#else
#line 428
            return entry->default_handler;
#endif
#line 429
        }
        entry++;
        key += 5;
    }
    return 0;
}

s32 Menu_GetElementHandlerFlags(s32 kind)
{
  s32 count;
  struct MenuHandlerEntry *ptr;
  count = 0;
  ptr = g_screenManager->handlers;
  loop:
  if ((ptr->id) != kind)
  {
    goto not_found;
  }

  return ptr->flags;
  not_found:
  count += 1;

  ptr += 1;
  if (count < 64)
  {
    if (ptr)
    {
      goto loop;
    }
    else
    {
      goto loop;
    }
  }
  return 0;
}

void Menu_SetKindHandlerFlags(s32 kind, s32 flags) {
    s32 i;
    struct MenuHandlerEntry *handler;
    i = 0;
    handler = g_screenManager->handlers;
    do {
        if (handler->id == kind) {
            handler->flags = flags;
        }
        i += 1;
        handler++;
    } while (i < 64);
}

void Menu_ReturnToPreviousScreen(void) {
    if (g_screenManager->current > 0) {
        SmXlate_SwitchScreen(Menu_GetPreviousScreenOwner(0));
    }
}

s32 Menu_InvokeKindEventHandler(void *elementStorage, s32 event, s32 source, s32 parameter, s32 value)
{
    Element *element = elementStorage;
    MenuElementHandler handler;

    handler = FindKindHandler(element->kind);
    if (handler != 0) {
        return handler(elementStorage, event, source, parameter, value);
    }
    return 0;
}

s32 GetMenuScreenOwner(void) {
    s32 result;
    s32 screenIndex;
    result = g_dispatchingScreenOwner;
    if (result < 0) {
        screenIndex = g_screenManager->current;
        if (screenIndex < 0) {
            return -1;
        }
#if __SIZEOF_POINTER__ > 4
        result = GUEST_GET(g_screenManager->screens, ScreenEntry *)[screenIndex].owner;
#else
#line 508
        result = g_screenManager->screens[screenIndex].owner;
#endif
#line 509
    }
    return result;
}

s32 Menu_GetPreviousScreenOwner(s32 screenOwner) {
    s32 idx;
    s32 countMinus1;
    countMinus1 = g_screenManager->current - 1;
    idx = countMinus1 - screenOwner;
    if (idx >= 0) {
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(g_screenManager->screens, ScreenEntry *)[idx].owner;
#else
#line 519
        return g_screenManager->screens[idx].owner;
#endif
#line 520
    }
    return -1;
}

/** Return one greater than the current object's word at offset four. */
unsigned int Menu_GetScreenStackDepth(void) {
    return g_screenManager->current + 1;
}

/** Return the word at offset 0x528 of the current global object. */
unsigned int Menu_GetBlockedScreenOwner(void) {
    return g_screenManager->focus;
}

s16 Menu_GetFocusedElementId(void) {
    Element *ptr;
#if __SIZEOF_POINTER__ > 4
    ptr = GUEST_GET(GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].focus, Element *);
#else
#line 536
    ptr = g_screenManager->screens[g_screenManager->current].focus;
#endif
#line 537
    if (ptr != 0) {
        return ptr->id;
    }
    return -1;
}

void Menu_SetScreenDrawOrigin(int x, int y) {
    g_screenManager->eventArgument0 = x;
    g_screenManager->eventArgument1 = y;
}

void Menu_GetScreenDrawOrigin(s32 *xOut, s32 *yOut) {
    *xOut = g_screenManager->eventArgument0;
    *yOut = g_screenManager->eventArgument1;
}

/* ROM-grounded data: src/g_Menu_DrawScreenStackConstantWords_de_eu_eu_x_us_us_rev1.c */
const float g_Menu_DrawScreenStackConstantWords_de_eu_eu_x_us_us_rev1[1] = {
    1.0f,
};
