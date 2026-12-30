#include <math.h>
#include "include_asm.h"
#include "COMMON/LONE/g_defaultCameraSurfaceType.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/LONE/MENU_TINT_ALPHA.H"
#include "MENU/PAK/MENU_INITIALIZEMENU.H"

/** Tint alpha the wobbling menu model draw leaves for the red menu actor effect. */
s32 g_menuTintAlpha;
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "MENU/OPTION_AND_TEXT_LAYER_VIEWS.H"
#include "TYPES.H"
#include "COMMON/MENU_TEXT.H"
#include "COMMON/MENU_UI_PROVIDERS.H"

#include "MENU/PAK/pak_menu_entries.H"

/* Measures three text layers, positions their labels, and renders the composite text. The selection of the entry is the
 * place of the knob along the bar, 0 to 255. */
void Menu_DrawLayeredMenuText(MenuBuildEntry *entry, CItemInfo *placed, CItemInfo *bounds, MenuBuildState *menu) {
    MenuBuildEntry current;
    CItemInfo first = *placed, second = *placed, third = *placed;
    char **words = (char **)entry->resource;
    const s32 center = (bounds->left + bounds->right) / 2;
    current = *entry;
    current.type = 0;
    Menu_MeasureMenuText(&current, &first);
    current.type = 1;
    current.resource = 0;
    Menu_MeasureMenuText(&current, &second);
    Menu_MeasureMenuText(&current, &third);
    current.type = entry->type;
    placed->m_Top += first.height;
    if (entry->flags & 1u) {
        placed->left = center - (second.width + third.width) / 2;
    }
    placed->left += third.width / 2;
    Menu_DrawMenuOptionSprite(&current, placed, bounds, menu);
    placed->left += (entry->selection * second.width) / 256 - third.width / 2;
    placed->m_Top += second.height / 2 - third.height / 2;
    Menu_DrawMenuOptionSprite(&current, placed, bounds, menu);
    if (entry->flags & 1u) {
        placed->left = center - first.width / 2;
    }
    Menu_DrawStyledMenuText(entry, placed, bounds, menu, RW_LOCALIZED_TEXT(words[0], words, words, g_languageIndex), 0);
}

#include "COMMON/AIPROFILE.H"
#include "COMMON/WORLD.H"
#include "COMMON/OBJECTRECAT28.H"
#include "renderer/r_model.h"
#include "COMMON/MATH_HELPERS.H"
#include "PORT/PREVIEW_STAGE.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"

/** Radians the pulse of the selected model moves on in one built frame. */
static constexpr f32 PULSE_RATE = 10.0f * RW_PI_F6 / 180.0f;
typedef struct PakModelDefinition {
    s32 kind, model, variant;
    CVector3 offset, scale;
    f32 rotationSpeed;
} PakModelDefinition;
#include "MENU/MENU_BUILD_STATE.H"
#include "COMMON/MENU_ITEM_METRICS.H"
extern s32 g_lightingBufferIndex, g_hudReferenceViewportWidth, g_gameLoopFrameCount;
extern void Bound_DrawActorWithRedMenuEffect(struct LevelActor *levelActor,
                                             struct Dest *behavior,
                                             struct ActorRenderSettings *settings);
extern void Bound_DrawActorWithMenuLighting(struct LevelActor *levelActor,
                                            struct Dest *behavior,
                                            struct ActorRenderSettings *settings);
#include <string.h>
extern u8 *Scene_FindActorDefinition(void *, s32, s32);
extern void Graphu64_TransformPoint(void *, CVector3 *, CVector3 *);
extern void Gobjinst_InitializeActor(u8 *, s32, s32, s32, u8 *, s32, void *, f32, CVector3, s32, CVector3, CVector3);
extern void Gobjinst_DispatchActorTypeUpdate(u8 *);
extern s32 Cache_GetResourceActivityState(void);
extern void Cache_SetResourceActivityState(unsigned int);
extern void Scene_ChangeInstanceModel(struct Shared_World *world, void *drawnActor, s32 modelId, s32 extra);
extern void Gobjinst_RotatePoseMatrixBuffers(u8 *);
extern void Gobjinst_UpdateActorRootDisplacement(u8 *, f32);
extern void Gobjinst_DrawVisibleCachedActor(void *object, void *camera);
static inline PreviewWidget *pakLoadModel(MenuBuildEntry *entry, s32 id, s32 variant) {
    MenuCharacterPreviewState *owner = entry->extra;
    PreviewWidget *source = (PreviewWidget *)(void *)Scene_FindActorDefinition(&g_world, id, variant);
    if (source == 0) {
        owner->active = 0;
        return 0;
    }
    owner->selection = id;
    owner->active = 1;
    owner->model = *source;
    owner->model.x = 0.0f;
    owner->model.y = 0.0f;
    owner->model.dx = 0.0f;
    owner->model.dy = 0.0f;
    owner->model.dz = 0.0f;
    owner->model.depth = 10240.0f;
    owner->size = owner->model.size;
    return &owner->model;
}
/* Draws the 3D preview model of a menu entry: scales it to the menu screen, loads and places the model once, pulses the
 * global opacity, picks the selected or idle draw for the row of the cursor, then draws it. */
void Menu_DrawMenuModel(MenuBuildEntry *entry, CItemInfo *cursor, CItemInfo *unusedBounds, MenuBuildState *context) {
    (void)unusedBounds;
    CVector3 zero;
    CVector3 offset;
    CVector3 placed;
    CVector3 scaled;
    MenuCharacterPreviewState *widget, *selectedWidget;
    PakModelDefinition *def;
    LevelActor *draw;
    PreviewWidget *link;
    f32 ratioX;
    f32 ratioY;
    f32 opacity;
    memset(&zero, 0, 12);
    selectedWidget = ((MenuCharacterPreviewState *)(entry->extra));
    if (selectedWidget == 0) return;
    widget = selectedWidget;
    def = ((PakModelDefinition *)(entry->resource));
    draw = &widget->actor;
    if (widget->active == 0) return;
    {
        /* The preview owns one projection per lighting buffer and no separate modelview: its view is the identity. */
        static const float preview_modelview[16] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                                                    0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
        const float *projection = (const float *)&((MenuModelScreen *)(context->context))->matrices[g_lightingBufferIndex];
        if (R_ViewSet(0, projection, preview_modelview) < 0) return;
    }
    {
        MenuModelScreen *screen = ((MenuModelScreen *)(context->context));
        ratioX = screen->width / (f32)g_hudReferenceViewportWidth;
        ratioY = screen->height;
        scaled.x = def->scale.x * ratioX;
        scaled.z = def->scale.z * ratioX;
        ratioY /= (f32)g_hudReferenceViewportHeight;
        scaled.y = def->scale.y * ratioY;
    }
    widget->size = widget->model.size;
    link = 0;
    if ((entry->flags & 0x2000000u) == 0) {
        link = pakLoadModel(entry, def->model, def->variant);
    }
    offset = def->offset;
    offset.y = offset.y - widget->size * scaled.y * 0.8f;
    Graphu64_TransformPoint(&((MenuModelScreen *)(context->context))->camera, &offset, &placed);
    if (link != 0 && (entry->flags & 0x2000000u) == 0) {
        Gobjinst_InitializeActor((u8 *)draw, -1, def->kind, g_defaultCameraSurfaceType, (u8 *)link, -1, 0,
                         ((MenuModelScreen *)(context->context))->heading + RW_PI_F6, placed, 0,
                         def->scale, zero);
        Gobjinst_DispatchActorTypeUpdate((u8 *)draw);
        widget->spinStart = (u32)g_gameLoopFrameCount;
        entry->flags |= 0x2000000u;
    }
    /* The first picture of the model has turned one step. */
    const PreviewSpinPose spin = Preview_StageSpin((PreviewSpinRate){.turn = (double)def->rotationSpeed},
                                                   (u32)g_gameLoopFrameCount - widget->spinStart + 1.0);
    const f32 pulse = Preview_StageSpin((PreviewSpinRate){.wobble = (double)PULSE_RATE}, (u32)g_gameLoopFrameCount).wave + 1.0f;
    opacity = context->openA * context->openB;
    g_menuTintAlpha = (s32)(opacity * (pulse * 50.0f + 50.0f));
    if (context->selected == cursor->entryIndex) {
        ((draw->behavior.draw) = (Bound_DrawActorWithRedMenuEffect));
#line 211
    } else {
        ((draw->behavior.draw) = (Bound_DrawActorWithMenuLighting));
#line 213
    }
    if (Cache_GetResourceActivityState() == 0) {
        Cache_SetResourceActivityState(1);
    }
    if (widget->selection == 11) {
        Scene_ChangeInstanceModel(&g_world, draw, Character_ModelId(((struct ActorDefinitionHeader *)(draw->definition))->character), 1);
#line 219
    }
    if (g_multiplayerItemRenderState != 4) {
        g_multiplayerItemRenderState = 4;
    }
    draw->scale = scaled;
    draw->position0 = placed;
    draw->behavior.previousPosition = placed;
    Gobjinst_RotatePoseMatrixBuffers((u8 *)draw);
    draw->position0 = placed;
    draw->behavior.previousPosition = placed;
    Gobjinst_UpdateActorRootDisplacement((u8 *)draw, g_frameElapsedTime);
    draw->yaw = ((MenuModelScreen *)(context->context))->heading + RW_PI_F6 + spin.turn;
    draw->position0 = placed;
    draw->behavior.previousPosition = placed;
    Geometry_PreviewOwner(widget);
    Geometry_BeginModelBatch();
    Gobjinst_DrawVisibleCachedActor(draw, ((MenuModelScreen *)(context->context)));
    Geometry_FlushModelBatch();
    Geometry_PreviewOwner(NULL);
}

#include "MENU/OBJECT1C8.H"
#include "MENU/MENU_BOX.H"
#include "MENU/MENU_BUILD_STATE.H"
extern void *Menu_GetListContext(s8 *member);
extern void Menu_StopMenuPulse(MenuBuildState *object);
extern void Menu_StartMenuPulse(MenuBuildState *object);
/* Private block size of an item: type 3 items own 0x480 bytes (inline copy of Menu_GetMenuItemExtraSize). */
static inline s32 menuItemExtraSize(MenuBuildItem *definition) {
    s32 size = 0;
    if (definition->type == 3) size = 1152;
    return size;
}
/* Fills one entry from its item and hands it the next private block (inline copy of
   Menu_InitMenuItemFromDescriptor). */
static inline void initializeMenuEntry(MenuBuildEntry *entry, MenuBuildItem *definition, s32 index, MenuBuildState *menu, u8 **extra) {
    entry->index = index;
    entry->type = definition->type;
    entry->flags = definition->flags | 0x1800000u;
    entry->x = definition->x;
    entry->y = definition->y;
    entry->red = definition->red;
    entry->green = definition->green;
    entry->blue = definition->blue;
    entry->alpha = definition->alpha;
    entry->resource = definition->resource;
    ((entry->definition) = (definition));
    entry->selection = -1;
    ((entry->menu) = (menu));
    if (menuItemExtraSize(definition) != 0) {
        ((entry->extra) = (*extra));
        if (definition->type == 3) ((MenuCharacterPreviewState *)(void *)*extra)->active = 1;
        *extra += menuItemExtraSize(definition);
    }
}
/* Builds a menu in MENU's block from DEFINITION: copies the header, builds one entry per item with
   the private blocks packed after the entry array, stores the arguments, resets the eight highlight
   vertices of both banks from the default corner table, clears the input words, runs the definition's setup
   callback and then the confirm callback of every entry whose item asks for one (flag 0x4000000). */
void Menu_InitializeMenu(MenuBuildState *menu, void **allocation, MenuBuildDefinition *definition, intptr_t value18, intptr_t value1C, struct ControllerProfile *input, intptr_t value24, MessageList *owner) {
    u8 *extra;
    MenuBuildEntry *entry;
    s32 i, bank;
    menu->selected = definition->x;
    menu->x = definition->y;
    menu->y = definition->kind;
    ((menu->allocation) = (void *)(allocation));
    ((menu->entries) = ((MenuBuildEntry *)(menu + 1)));
    menu->count = definition->count;
    extra = (u8 *)(menu + 1);
    extra += (size_t)definition->count * sizeof(MenuBuildEntry);
    i = 0;
    if (definition->count > 0) {
        do {
            initializeMenuEntry(&((MenuBuildEntry *)(menu->entries))[i], &((MenuBuildItem *)(definition->items))[i], i, menu, &extra);
        } while (++i < definition->count);
    }
    ((menu->definition) = (definition));
    menu->value18 = value18;
    menu->selectionPlayer = (struct SharedPlayer *)value1C;
    ((menu->input) = (input));
    menu->value24 = value24;
    menu->state = 0;
    menu->ownerSlot = (u16)owner->rotation;
    menu->fade = 0.0f;
    menu->openA = 0.0f;
    menu->openB = 0.0f;
    menu->shadowEnabled = 1;
    menu->shadowClearRequest = 0;
    ((menu->context) = (Menu_GetListContext((s8 *)owner)));
    ((menu->owner) = (owner));
    for (bank = 0; bank < 2; bank++) {
        for (i = 0; i < 8; i++) {
            menu->vertices[bank][i].ob[0] = (s16)g_menuBoxCorners[i].x;
            menu->vertices[bank][i].ob[1] = (s16)g_menuBoxCorners[i].y;
            menu->vertices[bank][i].ob[2] = (s16)g_menuBoxCorners[i].z;
            menu->vertices[bank][i].cn[0] = (u8)g_menuBoxCorners[i].red;
            menu->vertices[bank][i].cn[1] = (u8)g_menuBoxCorners[i].green;
            menu->vertices[bank][i].cn[2] = (u8)g_menuBoxCorners[i].blue;
            menu->vertices[bank][i].cn[3] = 0xFF;
            menu->vertices[bank][i].tc[0] = 0;
            menu->vertices[bank][i].tc[1] = 0;
        }
    }
    input->buttons = 0;
    input->pressedButtons = 0;
    input->history[1] = 0;
    Menu_StopMenuPulse(menu);
    Menu_StartMenuPulse(menu);
    if (definition->initialize != NULL) definition->initialize(menu, owner);
    i = menu->count;
    entry = ((MenuBuildEntry *)(menu->entries));
    while (--i != -1) {
        if (entry->definition->flags & 0x4000000u) {
            if (entry->definition->confirm != NULL) (void)entry->definition->confirm(entry, menu, owner);
        }
        entry++;
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
