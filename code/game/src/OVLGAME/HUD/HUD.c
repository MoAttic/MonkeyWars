#include "MENU/PICKUP_DRAWSCALEDINTENSITYTILEGRID.H"
#include "include_asm.h"
#include "TYPES.H"
#include "ONSCRN/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
extern void Hud_EmptyCallback(void);

extern void Lists_InitFromPool(void *lists, void *pool, s32 stride, s32 count);
extern void Lists_ClearHeader(void *list);
extern s32 Lists_Append(void *list, void *node);
extern void List_InitializeIntrusive(void *list, s32 nextOffset, s32 prevOffset);
extern void List_AppendIntrusive(void *list, void *node);
extern void Fx_UpdateEffectLists(void *owner);
extern void OnScreen_InitMover(void *mover, s16 x, s16 y);
extern unsigned char g_hudPrimaryByteLookupSource[];
extern unsigned char g_hudSecondaryByteLookupSource[];
extern s32 g_hudFirstPanelMoverScript;
extern s32 g_hudSecondPanelMoverScript;


#include "COMMON/OBJRECAT18V6.H"

extern u8 g_fontGlyphLookup[256], g_fontAlternateGlyphLookup[256];

typedef struct HudTables {
    char pad0[0x90];
    s32 words[4];                              /* +0x90 */

} HudTables;



/* Initialises the actor world: builds the two list pools (0x20 shapes of 0x54 bytes, 3 tails of 0x1C), links the
 * 96 actors of 0xB8 bytes into the actor list, empties the record list and its 10 cells, links the 100 records of
 * 0x50 bytes into it, clears the mode and cursor words and finishes through Fx_UpdateEffectLists. */
void Hud_InitializeWorldActorPools(RibbonWorld *world) {
    s32 i;

    Lists_InitFromPool(&world->lists, world->shapes, sizeof(world->shapes[0]), 32);
    Lists_InitFromPool(&world->timerLists, world->timers, sizeof(world->timers[0]), 3);
    Lists_ClearHeader(&world->actorList);
    for (i = 0; i < 96; i++) {
        Lists_Append(&world->actorList, world->actors[i]);
    }
    List_InitializeIntrusive(&world->recordList, 0, sizeof(void *));
    for (i = 0; i < 10; i++) {
        List_InitializeIntrusive(&world->cells[i], 0, sizeof(void *));
    }
    for (i = 0; i < 100; i++) {
        List_AppendIntrusive(&world->recordList, world->records[i]);
    }
    world->mode = 0;
    world->cursor = 0;
    Fx_UpdateEffectLists(world);
#line 74
}

/* Resets the hud: clears the four words at 0x90, runs Hud_EmptyCallback and OnScreen_LoadFontTexture, then fills the two
 * 0x100-byte tables used by the text renderer from the pair lists g_hudPrimaryByteLookupSource and g_hudSecondaryByteLookupSource (0x75 pairs each, 0x5C in de). */
void Hud_ResetHudCharTables(HudTables *hud) {
#if defined(VERSION_DE)
    s32 pairs = 92;
#else
    s32 pairs = 117;
#endif
    hud->words[0] = 0;
    hud->words[1] = 0;
    hud->words[2] = 0;
    hud->words[3] = 0;
    Hud_EmptyCallback();
    OnScreen_LoadFontTexture();
    Pickup_BuildByteLookup(0, g_hudPrimaryByteLookupSource, pairs, g_fontGlyphLookup);
    Pickup_BuildByteLookup(0, g_hudSecondaryByteLookupSource, pairs, g_fontAlternateGlyphLookup);
#line 92
}

void Hud_EmptyCallback(void) {
}
/* Starts the panel's two movers: each is reset to (0, -0x28) and (0, -0x14) with its target word cleared, and
 * given its frame table (g_hudFirstPanelMoverScript, g_hudSecondPanelMoverScript) through OnScreen_StartMoverScript. */
void Hud_StartPanelMovers(void *storage) {
    Hud *panel = storage;
    panel->bars[0].enabled = 0;
    OnScreen_InitMover(&panel->bars[0], 0, -40);
    OnScreen_StartMoverScript(&panel->bars[0], &g_hudFirstPanelMoverScript);
    panel->bars[1].enabled = 0;
    OnScreen_InitMover(&panel->bars[1], 0, -20);
    OnScreen_StartMoverScript(&panel->bars[1], &g_hudSecondPanelMoverScript);
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
