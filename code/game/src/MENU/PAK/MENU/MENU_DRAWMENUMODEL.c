#include "include_asm.h"
#include "COMMON/LONE/g_defaultCameraSurfaceType.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/LONE/MENU_TINT_ALPHA.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "MENU/OPTION_AND_TEXT_LAYER_VIEWS.H"
#include "TYPES.H"
#include "COMMON/MENU_TEXT.H"
#include "COMMON/MENU_UI_PROVIDERS.H"

extern void Menu_MeasureMenuText(LayeredText *, TextLayerMetrics *);
extern void Menu_DrawMenuOptionSprite(MenuOption *option, MenuOptionBox *box, s32 dir, MenuOptionFade *fadeState);
extern void Menu_DrawStyledMenuText(LayeredText *, MenuOptionBox *, int, void *, void *, int);

#if !(defined(VERSION_DE) || defined(VERSION_US_REV1))
void Menu_DrawLayeredMenuText(LayeredText *source, MenuOptionBox *position, MenuOptionBox *bounds, int flags) {
    LayeredText current;
    TextLayerMetrics first, second, third;
    int center;
    LayeredText *draw;
    center = (bounds->left + bounds->right) / 2;
    current = *source;
    current.mode = 0;
    Menu_MeasureMenuText(&current, &first);
    current = *source;
    current.mode = 1;
    current.text = 0;
    Menu_MeasureMenuText(&current, &second);
    current = *source;
    current.mode = 1;
    current.text = 0;
    Menu_MeasureMenuText(&current, &third);
    current = *source;
    current.text = 0;
    position->top += first.height;
    if (source->flags & 1) {
        position->left = center - (second.width + third.width) / 2;
    }
    position->left += third.width / 2;
    Menu_DrawMenuOptionSprite(&current, position, bounds, flags);
    current = *source;
    current.text = 0;
    position->left += (source->spacing * second.width) / 256 - third.width / 2;
    position->top += second.height / 2 - third.height / 2;
    Menu_DrawMenuOptionSprite(&current, position, bounds, flags);
    current = *source;
    if (source->flags & 1) {
        position->left = center - first.width / 2;
    }
    draw = &current;
    Menu_DrawStyledMenuText(draw, position, bounds, flags, RW_LOCALIZED_TEXT(*draw->text, draw->text, draw->text, g_languageIndex), 0);
}
#endif

#if defined(VERSION_DE) || defined(VERSION_US_REV1)
/* Measures three text layers, positions their labels, and renders the composite text. */
void Menu_DrawLayeredMenuText(LayeredText *source, MenuOptionBox *position, MenuOptionBox *bounds, int flags) {
    LayeredText current;
    TextLayerMetrics first, second, third;
    int center;
    LayeredText *draw;
    center = (bounds->left + bounds->right) / 2;
    current = *source;
    current.mode = 0;
    Menu_MeasureMenuText(&current, &first);
    current = *source;
    current.mode = 1;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(current.text, 0);
#else
#line 71
    current.text = 0;
#endif
#line 72
    Menu_MeasureMenuText(&current, &second);
    current = *source;
    current.mode = 1;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(current.text, 0);
#else
#line 75
    current.text = 0;
#endif
#line 76
    Menu_MeasureMenuText(&current, &third);
    current = *source;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(current.text, 0);
#else
#line 78
    current.text = 0;
#endif
#line 79
    position->top += first.height;
    if (source->flags & 1) {
        position->left = center - (second.width + third.width) / 2;
    }
    position->left += third.width / 2;
#if __SIZEOF_POINTER__ > 4
    Menu_DrawMenuOptionSprite(&current, position, GUEST_WORD(s32, bounds), GUEST_PTR(flags, MenuOptionFade *));
#else
#line 84
    Menu_DrawMenuOptionSprite(&current, position, GUEST_WORD(int, bounds), GUEST_PTR(flags, void *));
#endif
#line 85
    current = *source;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(current.text, 0);
#else
#line 86
    current.text = 0;
#endif
#line 87
    position->left += (source->spacing * second.width) / 256 - third.width / 2;
    position->top += second.height / 2 - third.height / 2;
#if __SIZEOF_POINTER__ > 4
    Menu_DrawMenuOptionSprite(&current, position, GUEST_WORD(s32, bounds), GUEST_PTR(flags, MenuOptionFade *));
#else
#line 89
    Menu_DrawMenuOptionSprite(&current, position, GUEST_WORD(int, bounds), GUEST_PTR(flags, void *));
#endif
#line 90
    current = *source;
    if (source->flags & 1) {
        position->left = center - first.width / 2;
    }
    draw = &current;
#if __SIZEOF_POINTER__ > 4
    Menu_DrawStyledMenuText(draw, position, GUEST_WORD(int, bounds), GUEST_PTR(flags, void *), GUEST_PTR(RW_LOCALIZED_TEXT(GUEST_GET(*GUEST_GET(draw->text, N64cGuestPtr *), char *), draw->text, draw->text, g_languageIndex), void *), 0);
#else
#line 95
    Menu_DrawStyledMenuText(draw, position, GUEST_WORD(int, bounds), GUEST_PTR(flags, void *), GUEST_PTR(RW_LOCALIZED_TEXT(*draw->text, draw->text, draw->text, g_languageIndex), void *), 0);
#endif
#line 96
}
#endif

#include "COMMON/WORLD.H"
#include "COMMON/OBJECTRECAT28.H"
#include "gbi.h"
#include "COMMON/MATH_HELPERS.H"
typedef struct PakModelDefinition {
    s32 kind, model, variant;
    CVector3 offset, scale;
    u8 reserved24[8];
    f32 rotationSpeed;
} PakModelDefinition;
#if __SIZEOF_POINTER__ > 4
typedef struct PakModelEntry {
    u8 reserved0[8];
    u32 flags;
    u8 reservedC[8];
    N64cGuestPtr definition;
    u8 reserved18[8];
    N64cGuestPtr state;
} PakModelEntry;
#else
#line 109
typedef struct PakModelEntry {
    u8 reserved0[8];
    u32 flags;
    u8 reservedC[8];
    PakModelDefinition *definition;
    u8 reserved18[8];
    MenuCharacterPreviewState *state;
} PakModelEntry;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct PakModelContext {
    s16 selection;
    u8 reserved2[0x2E];
    f32 fade, alpha;
    u8 reserved38[8];
    N64cGuestPtr screen;
} PakModelContext;
#else
#line 117
typedef struct PakModelContext {
    s16 selection;
    u8 reserved2[0x2E];
    f32 fade, alpha;
    u8 reserved38[8];
    MenuModelScreen *screen;
} PakModelContext;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 166
extern Gfx *g_displayListCursor;
#endif
extern s32 g_lightingBufferIndex, g_hudReferenceViewportWidth, g_gameLoopFrameCount;
extern f32 literals_Scene_GetPlatformRoutePoint;
extern u8 addrLow_Bound_DrawActorWithRedMenuEffect[], addrLow_Bound_DrawActorWithMenuLighting[];
extern void XPlus_FillMemory(void *, s32, s32);
extern u8 *Scene_FindActorDefinition(void *, s32, s32);
extern void Graphu64_TransformPoint(void *, CVector3 *, CVector3 *);
extern void Gobjinst_InitializeActor(u8 *, s32, s32, s32, u8 *, s32, s32, f32, CVector3, s32, CVector3, CVector3);
extern void Gobjinst_DispatchActorTypeUpdate(u8 *);
extern s32 Cache_GetResourceActivityState(void);
extern void Cache_SetResourceActivityState(unsigned int);
extern void Scene_ChangeInstanceModel(void *, u8 *, s32, s32);
extern void Gobjinst_RotatePoseMatrixBuffers(u8 *);
extern void Gobjinst_UpdateActorRootDisplacement(u8 *);
extern void Gobjinst_DrawVisibleCachedActor(void *object, void *camera);
static inline PreviewWidget *pakLoadModel(PakModelEntry *entry, s32 id, s32 variant) {
#if __SIZEOF_POINTER__ > 4
    MenuCharacterPreviewState *owner = GUEST_GET(entry->state, MenuCharacterPreviewState *);
#else
#line 182
    MenuCharacterPreviewState *owner = entry->state;
#endif
    PreviewWidget *source = (PreviewWidget *)Scene_FindActorDefinition(&g_world, id, variant);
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
/* Draws a menu entrys 3D preview model: scales it to the menu screen, loads and places the model once,n GAPS-TRIAGE.md HANDOFF.md PLAN-100.md STATUS.md TOOL-GAPS.md TOOLING-INTERIM-HANDOFF.md TYPES-PLAN.md __pycache__ archive attic attic-local backups batch-run-2.log batch-run-3.log batch-run-4.log batch-run-5.log batch-run-6.log batch1-run.log batch_cycle.sh check-batch1.log cmp cmp_acluster-34.out cmp_acluster-5C.out cmp_acluster-60.out cmp_acluster-A8.out cmp_acluster-c494-v2.out cmp_acluster-c494-v3.out cmp_acluster-c494.out cmp_acluster-d1342.out cmp_acluster-da5c2.out cmp_ceb0_reconcile.err cmp_ceb0_reconcile.json cmp_ceb0_reconcile2.out corpus cycle2.log cycle3.log cycle6.log dashboard exp gate gen_data_candidates.py gh-cred.sh gh-out gh-work ghidra-proj ghidra_12.1.4_PUBLIC_20260921.zip ghscripts handoff-archive-2026-10-12-0315.md handoff-archive-2026-10-12-1015.md handoff-archive-2026-10-12-1240.md handoff-archive-2026-10-12-1415.md handoff-archive-2026-10-12-1735.md handoff-archive-2026-10-12-1850.md handoff-archive-2026-10-12-2155.md harvest-ledger.tsv harvest_loop.py landings.tsv lanes logs makecheck-0013.log makecheck-gate2.log next.json night.log night.sh noc-free.json orch parked.txt plan_gen.py queue ref snapshots span_map.py state structs sub_acluster-D134.out sub_acluster-c494.out sub_acluster-c494b.out sub_acluster-c494c.out sub_acluster1.out t_1FD8.s t_8020.s types-census view-debt.txt work pulses the global opacity, picks the selected or idle update for the cursors row, then draws it. */
typedef struct PakMenuCursor {
    s32 selection;
} PakMenuCursor;
void Menu_DrawMenuModel(PakModelEntry *entry, PakMenuCursor *cursor, void *unused, PakModelContext *context) {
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
    f32 wobble, opacity;
    XPlus_FillMemory(&zero, 0, 12);
#if __SIZEOF_POINTER__ > 4
    selectedWidget = GUEST_GET(entry->state, MenuCharacterPreviewState *);
#else
#line 217
    selectedWidget = entry->state;
#endif
    if (selectedWidget == 0) return;
    widget = selectedWidget;
#if __SIZEOF_POINTER__ > 4
    def = GUEST_GET(entry->definition, PakModelDefinition *);
#else
#line 220
    def = entry->definition;
#endif
    draw = &widget->actor;
    if (widget->active == 0) return;
#if __SIZEOF_POINTER__ > 4
    gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), &GUEST_GET(context->screen, MenuModelScreen *)->matrices[g_lightingBufferIndex], G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
#else
#line 223
    gSPMatrix(g_displayListCursor++, &context->screen->matrices[g_lightingBufferIndex], G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
#endif
    {
#if __SIZEOF_POINTER__ > 4
        MenuModelScreen *screen = GUEST_GET(context->screen, MenuModelScreen *);
#else
#line 225
        MenuModelScreen *screen = context->screen;
#endif
        ratioX = screen->width / (f32)g_hudReferenceViewportWidth;
        ratioY = screen->height;
        scaled.x = def->scale.x * ratioX;
        scaled.z = def->scale.z * ratioX;
        ratioY /= (f32)g_hudReferenceViewportHeight;
        scaled.y = def->scale.y * ratioY;
    }
    widget->size = widget->model.size;
    link = 0;
    if (!(entry->flags & 0x2000000)) {
        link = pakLoadModel(entry, def->model, def->variant);
    }
    offset = def->offset;
    offset.y = offset.y - widget->size * scaled.y * 0.8f;
#if __SIZEOF_POINTER__ > 4
    Graphu64_TransformPoint(&GUEST_GET(context->screen, MenuModelScreen *)->camera, &offset, &placed);
#else
#line 240
    Graphu64_TransformPoint(&context->screen->camera, &offset, &placed);
#endif
    if (link != 0 && !(entry->flags & 0x2000000)) {
        Gobjinst_InitializeActor(draw, -1, def->kind, g_defaultCameraSurfaceType, link, -1, 0,
#if __SIZEOF_POINTER__ > 4
                         GUEST_GET(context->screen, MenuModelScreen *)->heading + RW_PI_F6, placed, 0,
#else
#line 243
                         context->screen->heading + RW_PI_F6, placed, 0,
#endif
                         def->scale, zero);
        Gobjinst_DispatchActorTypeUpdate(draw);
        entry->flags |= 0x2000000;
    }
    wobble = Gu_Sinf((f32)(u32)((u32)g_gameLoopFrameCount * 10U) * (RW_PI_F6 / 180.0f)) + 1.0f;
    opacity = context->fade * context->alpha;
    g_menuTintAlpha = (s32)(opacity * (wobble * 50.0f + 50.0f));
    if (context->selection == cursor->selection) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_CB(draw->update, addrLow_Bound_DrawActorWithRedMenuEffect);
#else
#line 210
        draw->update = addrLow_Bound_DrawActorWithRedMenuEffect;
#endif
#line 211
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_CB(draw->update, addrLow_Bound_DrawActorWithMenuLighting);
#else
#line 212
        draw->update = addrLow_Bound_DrawActorWithMenuLighting;
#endif
#line 213
    }
    if (Cache_GetResourceActivityState() == 0) {
        Cache_SetResourceActivityState(1);
    }
    if (widget->selection == 11) {
#if __SIZEOF_POINTER__ > 4
        Scene_ChangeInstanceModel(&g_world, draw, g_characterModelIds[GUEST_GET(draw->definition, struct ActorDefinitionHeader *)->character], 1);
#else
#line 218
        Scene_ChangeInstanceModel(&g_world, draw, g_characterModelIds[draw->definition->character], 1);
#endif
#line 219
    }
    if (g_multiplayerItemRenderState != 4) {
        g_multiplayerItemRenderState = 4;
#if __SIZEOF_POINTER__ > 4
        gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 222
        gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CYC_2CYCLE);
#else
#line 223
        gDPSetCycleType(g_displayListCursor++, G_CYC_2CYCLE);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetTexturePersp(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TP_PERSP);
#else
#line 224
        gDPSetTexturePersp(g_displayListCursor++, G_TP_PERSP);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetTextureFilter(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TF_BILERP);
#else
#line 225
        gDPSetTextureFilter(g_displayListCursor++, G_TF_BILERP);
#endif
    }
    draw->scale = scaled;
    draw->position0 = placed;
    draw->referencePosition = placed;
    Gobjinst_RotatePoseMatrixBuffers(draw);
    draw->position0 = placed;
    draw->referencePosition = placed;
    Gobjinst_UpdateActorRootDisplacement(draw);
    draw->yaw = draw->yaw + def->rotationSpeed * literals_Scene_GetPlatformRoutePoint;
    draw->position0 = placed;
    draw->referencePosition = placed;
    Geometry_BeginModelBatch();
#if __SIZEOF_POINTER__ > 4
    Gobjinst_DrawVisibleCachedActor(draw, GUEST_GET(context->screen, MenuModelScreen *));
#else
#line 238
    Gobjinst_DrawVisibleCachedActor(draw, context->screen);
#endif
    Geometry_FlushModelBatch();
}

#include "MENU/OBJECT1C8.H"
#include "MENU/MENU_BOX.H"
extern void *Menu_GetListContext(s8 *member);
extern void Menu_StopMenuPulse(struct Object1C8 *object);
extern void Menu_StartMenuPulse(struct Object1C8 *object);
typedef struct MenuBuildState MenuBuildState;
typedef struct MenuBuildEntry MenuBuildEntry;
/* One row of a menu definition's item table (0x24 bytes). */
#if __SIZEOF_POINTER__ > 4
typedef struct MenuBuildItem {
    s16 type;
    u16 reserved02;
    u32 flags;
    s16 x, y;
    u8 red, green, blue, alpha;
    s32 resource;
    u8 reserved14[8];
    N64cGuestPtr initialize;
    u8 reserved20[4];
} MenuBuildItem;
#else
#line 250
typedef struct MenuBuildItem {
    s16 type;
    u16 reserved02;
    u32 flags;
    s16 x, y;
    u8 red, green, blue, alpha;
    s32 resource;
    u8 reserved14[8];
    void (*initialize)(MenuBuildEntry *, MenuBuildState *, MessageList *);
    u8 reserved20[4];
} MenuBuildItem;
#endif
/* The definition a menu is built from: its item table and count, an optional setup callback and its
   screen position (unit view of struct Dialog). */
#if __SIZEOF_POINTER__ > 4
typedef struct MenuBuildDefinition {
    N64cGuestPtr items;
    s16 count;
    u16 reserved06;
    N64cGuestPtr initialize;
    u8 reserved0C[12];
    s16 x, y, kind;
    u16 reserved1E;
    s32 value;
} MenuBuildDefinition;
#else
#line 263
typedef struct MenuBuildDefinition {
    MenuBuildItem *items;
    s16 count;
    u16 reserved06;
    void (*initialize)(MenuBuildState *, MessageList *);
    u8 reserved0C[12];
    s16 x, y, kind;
    u16 reserved1E;
    s32 value;
} MenuBuildDefinition;
#endif
/* A live menu entry built from one item (0x28 bytes); `extra` points at its private block. */
#if __SIZEOF_POINTER__ > 4
struct MenuBuildEntry {
    s32 index;
    s16 type;
    u16 reserved06;
    u32 flags;
    s16 x, y;
    u8 red, green, blue, alpha;
    s32 resource;
    N64cGuestPtr definition;
    s32 selection;
    N64cGuestPtr extra;
    N64cGuestPtr menu;
};
#else
#line 274
struct MenuBuildEntry {
    s32 index;
    s16 type;
    u16 reserved06;
    u32 flags;
    s16 x, y;
    u8 red, green, blue, alpha;
    s32 resource;
    MenuBuildItem *definition;
    s32 selection;
    u8 *extra;
    MenuBuildState *menu;
};
#endif
/* The menu block: this header, then `count` entries, then the private blocks of the entries that
   need one. */
#if __SIZEOF_POINTER__ > 4
struct MenuBuildState {
    s16 x, y, kind;
    u16 reserved06;
    N64cGuestPtr allocation;
    N64cGuestPtr entries;
    s32 count;
    N64cGuestPtr definition;
    s32 value18, value1C;
    N64cGuestPtr input;
    s32 value24;
    u16 state, ownerSlot;
    s32 value2C, value30, value34, value38, value3C;
    N64cGuestPtr context;
    N64cGuestPtr owner;
    Vtx_t vertices[2][8];
    u8 reserved148[0x90];
};
#else
#line 289
struct MenuBuildState {
    s16 x, y, kind;
    u16 reserved06;
    void **allocation;
    MenuBuildEntry *entries;
    s32 count;
    MenuBuildDefinition *definition;
    s32 value18, value1C;
    PakMenuInputStateView *input;
    s32 value24;
    u16 state, ownerSlot;
    s32 value2C, value30, value34, value38, value3C;
    void *context;
    MessageList *owner;
    Vtx_t vertices[2][8];
    u8 reserved148[0x90];
};
#endif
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
    entry->flags = definition->flags | 0x1800000;
    entry->x = definition->x;
    entry->y = definition->y;
    entry->red = definition->red;
    entry->green = definition->green;
    entry->blue = definition->blue;
    entry->alpha = definition->alpha;
    entry->resource = definition->resource;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(entry->definition, definition);
#else
#line 325
    entry->definition = definition;
#endif
    entry->selection = -1;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(entry->menu, menu);
#else
#line 327
    entry->menu = menu;
#endif
    if (menuItemExtraSize(definition) != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(entry->extra, *extra);
#else
#line 329
        entry->extra = *extra;
#endif
        if (definition->type == 3) ((struct MenuItemVisibilityFlagView *)*extra)->flag = 1;
        *extra += menuItemExtraSize(definition);
    }
}
/* Builds a menu in MENU's block from DEFINITION: copies the header, builds one entry per item with
   the private blocks packed after the entry array, stores the arguments, resets the eight highlight
   vertices of both banks from the default corner table, clears the input words, runs the definition's setup
   callback and then the setup callback of every entry whose item asks for one (flag 0x4000000). */
void Menu_InitializeMenu(MenuBuildState *menu, void **allocation, MenuBuildDefinition *definition, s32 value18, s32 value1C, PakMenuInputStateView *input, s32 value24, MessageList *owner) {
    u8 *extra;
    MenuBuildEntry *entry;
    s32 i, bank;
    menu->x = definition->x;
    menu->y = definition->y;
    menu->kind = definition->kind;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(menu->allocation, allocation);
#else
#line 345
    menu->allocation = allocation;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(menu->entries, (MenuBuildEntry *)(menu + 1));
#else
#line 346
    menu->entries = (MenuBuildEntry *)(menu + 1);
#endif
    menu->count = definition->count;
    extra = (u8 *)(menu + 1);
    extra += definition->count * sizeof(MenuBuildEntry);
    i = 0;
    if (definition->count > 0) {
        do {
#if __SIZEOF_POINTER__ > 4
            initializeMenuEntry(&GUEST_GET(menu->entries, MenuBuildEntry *)[i], &GUEST_GET(definition->items, MenuBuildItem *)[i], i, menu, &extra);
#else
#line 353
            initializeMenuEntry(&menu->entries[i], &definition->items[i], i, menu, &extra);
#endif
        } while (++i < definition->count);
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(menu->definition, definition);
#else
#line 356
    menu->definition = definition;
#endif
    menu->value18 = value18;
    menu->value1C = value1C;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(menu->input, input);
#else
#line 359
    menu->input = input;
#endif
    menu->value24 = value24;
    menu->state = 0;
    menu->ownerSlot = owner->rotation;
    menu->value2C = 0;
    menu->value30 = 0;
    menu->value34 = 0;
    menu->value38 = 1;
    menu->value3C = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(menu->context, Menu_GetListContext((s8 *)owner));
#else
#line 368
    menu->context = Menu_GetListContext((s8 *)owner);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(menu->owner, owner);
#else
#line 369
    menu->owner = owner;
#endif
    for (bank = 0; bank < 2; bank++) {
        for (i = 0; i < 8; i++) {
            menu->vertices[bank][i].ob[0] = g_menuBoxCorners[i].x;
            menu->vertices[bank][i].ob[1] = g_menuBoxCorners[i].y;
            menu->vertices[bank][i].ob[2] = g_menuBoxCorners[i].z;
            menu->vertices[bank][i].cn[0] = g_menuBoxCorners[i].red;
            menu->vertices[bank][i].cn[1] = g_menuBoxCorners[i].green;
            menu->vertices[bank][i].cn[2] = g_menuBoxCorners[i].blue;
            menu->vertices[bank][i].cn[3] = 0xFF;
            menu->vertices[bank][i].tc[0] = 0;
            menu->vertices[bank][i].tc[1] = 0;
        }
    }
    input->buttons = 0;
    input->pressedButtons = 0;
    input->history1 = 0;
    Menu_StopMenuPulse((struct Object1C8 *)menu);
    Menu_StartMenuPulse((struct Object1C8 *)menu);
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_CB(definition->initialize, void (*)(MenuBuildState *, MessageList *)) != 0) GUEST_GET_CB(definition->initialize, void (*)(MenuBuildState *, MessageList *))(menu, owner);
#else
#line 388
    if (definition->initialize != 0) definition->initialize(menu, owner);
#endif
    i = menu->count;
#if __SIZEOF_POINTER__ > 4
    entry = GUEST_GET(menu->entries, MenuBuildEntry *);
#else
#line 390
    entry = menu->entries;
#endif
    while (--i != -1) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(entry->definition, MenuBuildItem *)->flags & 0x4000000) {
#else
#line 392
        if (entry->definition->flags & 0x4000000) {
#endif
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(GUEST_GET(entry->definition, MenuBuildItem *)->initialize) != 0) GUEST_GET_CB(GUEST_GET(entry->definition, MenuBuildItem *)->initialize, void (*)(MenuBuildEntry *, MenuBuildState *, MessageList *))(entry, menu, owner);
#else
#line 393
            if (entry->definition->initialize != 0) entry->definition->initialize(entry, menu, owner);
#endif
        }
        entry++;
    }
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../include/PORT/GUEST_CHECKS/SRC_MENU_PAK_MENU_MENU_DRAWMENUMODEL_C.H")
#include "../../../../include/PORT/GUEST_CHECKS/SRC_MENU_PAK_MENU_MENU_DRAWMENUMODEL_C.H"
#endif
#endif
/* end of guest layout checks */
