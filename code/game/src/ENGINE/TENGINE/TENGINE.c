#include <stdio.h>
#include <string.h>
#line 1
#include "COMMON/HOST_LIBC.H"
#include "include_asm.h"
#include "COMMON/PAKQUEUESTATE.H"
#include "RENDER/RESIDENT_TEXTURE_MENU_VIEWS.H"
#include "ENGINE/TENGINE.H"

#if defined(VERSION_US_REV1)
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENTSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "RENDER/GETPACKSECTION.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "PORT/GAME_FAIL.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "COMMON/HOST_LIBC.H"
#include "TYPES.H"
#include "stddef.h"
#include "qcommon/com_opaque.h"
u32 LocatePackSection(void *, s32, s32, u32 *);

/* Separate-object views of the menu state words (each access has its own lui; DATA-FRAME-O1 F2b). */
extern void *g_artsendSelectedTextureResource;
/* Releases the previous texture viewer entry, loads entry g_artsendTextureViewer.selectionIndex from the resident pack,
   wraps the frame selection into its texture/palette tables and prints the "tex N frm F of C" title. */
void Tengine_LoadSelectedTexture(void) {
    u32 size;
    u32 key;
    struct CacheResourceNode *resource;
    s32 *entries;
    s32 *textures;
    s32 *palettes;
    s32 texture;
    s32 palette;
    s32 frame;
    u8 *name;
    s32 i;
    Shared_World *world = &g_world;

    if (((struct CacheResourceNode *)(g_artsendSelectedTextureResource)) != NULL) {
        Cache_UnlockResource(NULL, ((struct CacheResourceNode *)(g_artsendSelectedTextureResource)));
    }
    ((g_artsendSelectedTextureResource) = (NULL));
    g_artsendTextureResetWordOne = 0;
    g_artsendTextureResetWordTwo = 0;
    g_artsendActionMappingSelection = 0;
    key = LocatePackSection(((void *)(world->textureDirectory)), world->textureBank, g_artsendTextureViewer.selectionIndex, &size);
    resource = Cache_RequestResource(0, key - 1, key, size, 9, (uintptr_t)-1, (void *)&Textload_PrepareTextureVariation, "Artsend Texture", 1);
    if (resource == NULL) {
        G_Fatal("texture resource %d at %#x of %d bytes did not load", (int)key - 1, (unsigned)key, (int)size);
    }
    entries = ((void *)(uintptr_t)(resource->data));
    if (!entries) {
        Cache_UnlockResource(NULL, resource);
        return;
    }
#line 48
    textures = GetPackSection(entries, 1);
    palettes = GetPackSection(entries, 2);
    if (*textures <= 0 || *palettes <= 0) {
        G_Fatal("texture resource %d holds %d textures and %d palettes", (int)key - 1, (int)*textures, (int)*palettes);
    }
    while (g_artsendTextureViewer.selectionValue < 0) {
        g_artsendTextureViewer.selectionValue += *textures;
    }
    texture = g_artsendTextureViewer.selectionValue % *textures;
    palette = g_artsendTextureViewer.selectionValue % *palettes;
    ((g_artsendTextureViewer.resource) = (resource));
#line 56
    ((g_artsendTextureViewer.textureOverride) = (GetPackSection(textures, texture)));
#line 57
    ((g_artsendTextureViewer.paletteOverride) = (GetPackSection(palettes, palette)));
#line 58
    ((g_artsendTextureViewer.selector) = (GetPackSection(entries, 0)));
#line 59
    g_artsendTextureViewer.overridesOff = 0;
    ((g_artsendTextureViewer.entryTable) = (entries));
#line 61
    ((g_artsendTextureViewer.textureTable) = (textures));
#line 62
    ((g_artsendTextureViewer.paletteTable) = (palettes));
#line 63
    frame = texture;
    if (*entries == 4) {
        name = GetPackSection(entries, 3);
        for (i = 0; i < (s32)strlen((const char *)name); i++) {
            if (name[i] == '.') {
                name[i] = '\0';
                break;
            }
        }
        if (snprintf(g_artsendTextureViewer.displayData, sizeof g_artsendTextureViewer.displayData,
                     "tex %d frm %d of %d, %s", g_artsendTextureViewer.selectionIndex, frame, *textures, name) < 0) {
            G_Fatal("texture resource %d has a title that cannot be written", (int)key - 1);
        }
    } else if (snprintf(g_artsendTextureViewer.displayData, sizeof g_artsendTextureViewer.displayData,
                        "tex %d frm %d of %d", g_artsendTextureViewer.selectionIndex, texture, *textures) < 0) {
        G_Fatal("texture resource %d has a title that cannot be written", (int)key - 1);
    }
    g_artsendTextureViewer.frameCount = 0;
}
#endif

#if defined(VERSION_US_REV1)
/* Handles repeated menu navigation inputs and draws the current menu display.
 * The index/value/changed words form the contiguous selection record; named globals
 * and owner fields provide views of that same menu state. */
#include "COMMON/RESIDENTSTATE.H"
#include "TYPES.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/SCENE_FRAME_AND_EFFECT_UPDATES.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/TEXTURE_REQUEST.H"
#include "COMMON/CHANNEL.H"

struct ArtsendTextureSelection;



/* Counts one held frame of a button and tells when the hold repeats. */
static s32 hold_repeats(s32 *count) {
    const s32 held = *count;
    *count = held + 1;
    if (held < 3) {
        return 0;
    }
    *count = 0;
    return 1;
}

static void toggle_title(u32 buttons) {
    if ((buttons & 0x10U) == 0U) {
        g_artsendToggleButtonHeld = 0;
        return;
    }
    if (g_artsendToggleButtonHeld != 0) {
        return;
    }
    if (g_artsendTextureViewer.alternateTitle == 0) {
        Camera_PostScreenMessage(g_gameSession.players, &g_gameSession.players->rendering, Com_Opaque(s_artsendActivatedText));
        g_artsendTextureViewer.titleWasShown = 1;
    } else {
        Camera_PostScreenMessage(g_gameSession.players, &g_gameSession.players->rendering, s_artsendDeactivatedText);
    }
    g_artsendToggleButtonHeld = 1;
    g_artsendTextureViewer.alternateTitle = (u8) ((u8) g_artsendTextureViewer.alternateTitle < 1U);
}

static void step_frame(u32 buttons) {
    if ((buttons & 0x200U) != 0U && hold_repeats(&g_artsendPreviousFrameHoldCount)) {
        g_artsendTextureSelectionChanged = 1;
        g_artsendTextureFrameSelection -= 1;
    }
    if ((buttons & 0x100U) != 0U && hold_repeats(&g_artsendNextFrameHoldCount)) {
        g_artsendTextureSelectionChanged = 1;
        g_artsendTextureFrameSelection += 1;
    }
}

static void select_previous_texture(void) {
    s32 lower = g_artsendTextureSelectionIndex - 1;
    s32 wrapped = (lower + g_artsendTextureSelection.count) % g_artsendTextureSelection.count;
    g_artsendTextureViewer.titleWasShown = 1;
    ((struct ArtsendTextureSelection *)&g_artsendTextureSelectionIndex)->index = lower;
    g_artsendTextureSelectionIndex = wrapped;
    if (wrapped < 0) {
        wrapped = -wrapped;
    }
    g_artsendTextureViewer.selectionIndex = wrapped;
}

static void select_forward_texture(s32 step) {
    const s32 next = g_artsendTextureSelectionIndex + step;
    const s32 wrapped = next % g_artsendTextureSelection.count;
    g_artsendTextureSelectionChanged = 1;
    g_artsendTextureViewer.selectionIndex = next;
    g_artsendTextureSelectionIndex = wrapped;
}

static void step_texture(u32 buttons) {
    if ((buttons & 0x200U) != 0U && hold_repeats(&g_artsendPreviousTextureHoldCount)) {
        select_previous_texture();
    }
    if ((buttons & 0x100U) != 0U && hold_repeats(&g_artsendNextTextureHoldCount)) {
        select_forward_texture(1);
    }
}

static void select_previous_page(void) {
    const s32 lower = g_artsendTextureSelectionIndex - 5;
    s32 wrapped = (lower + g_artsendTextureSelection.count) % g_artsendTextureSelection.count;
    struct ArtsendTextureSelection *selection = (struct ArtsendTextureSelection *)&g_artsendTextureSelectionIndex;
    g_artsendTextureViewer.selectionIndex = lower;
    g_artsendTextureSelectionIndex = wrapped;
    if (wrapped < 0) {
        wrapped = -wrapped;
    }
    selection->index = wrapped;
    selection->changed = 1;
}

static void step_page(u32 buttons) {
    if ((buttons & 0x400U) != 0U && hold_repeats(&g_artsendPreviousPageHoldCount)) {
        select_previous_page();
    }
    if ((buttons & 0x800U) != 0U && hold_repeats(&g_artsendNextPageHoldCount)) {
        select_forward_texture(5);
    }
}

void Tengine_UpdateArtsendTexturePreview(void) {
    f32 scale;

    /* The selection wraps by the texture count, so a pack of none has nothing to view. */
    if (g_textureVariationBypassEnabled != 0 && g_artsendTextureSelection.count > 0) {
        const u32 buttons = (u32)g_controllerProfiles[0].buttons;
        toggle_title(buttons);
        if ((buttons & 0x2000U) != 0U) {
            step_frame(buttons);
        } else {
            step_texture(buttons);
            step_page(buttons);
        }
        g_artsendTextureViewer.frameCount += 1;
        if (g_artsendTextureViewer.titleWasShown != 0) {
            Tengine_LoadSelectedTexture();
            g_artsendTextureViewer.titleWasShown = 0;
        }
        OnScreen_SetupTextRendering();
        scale = g_artsendTextureTitleScale;
        OnScreen_LoadTextTileModeOne();
        OnScreen_SetTextScale(scale, scale);
        OnScreen_SetTextColors(0xFF, 0xFF, 0xFF, 200, 200, 200);
        Onscrn_DrawText((char *)&g_artsendTextureViewer.displayData, 16, g_hudReferenceViewportHeight - 48, 0xFF, 0, 0, scale, scale);
    }
}
#endif
