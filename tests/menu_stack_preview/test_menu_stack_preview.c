/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The 3D preview a screen draws after the stack's widgets (Results_RenderResultsOptionsPreview) must not draw over a
 * screen opened above it. OPTIONS on the Trials catalogue opens the port's Options page over the catalogue: the
 * catalogue stays in the stack and keeps getting the draw event, and its model portrait drew on top of the page.
 *
 * The real range dispatch (DispatchScreenRangeEvent) and the real preview draw run. Only the screen archive, the
 * model draw and the display list the preview scissors are faked. The stack is walked as the menu draw walks it:
 * catalogue under the Options page, then the catalogue alone. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/SHARED_GAMESLOT.H"

enum { CATALOGUE = 10, OPTIONS = 20001, DRAW_EVENT = 3594, DRAW_AFTER = 1 };

extern s32 DispatchScreenRangeEvent(s32 recurse, s32 event, s32 value, void *argument, s32 context);
extern s32 Results_RenderResultsOptionsPreview(void *unused0, void *unused1, s32 event);

static int failures;
static void check(int ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++failures;
}

/* Guest words: the host blocks the objects hold through them, and the display list the preview scissors. */
enum { WORD_BASE = 0x80010000u, LIST_WORD = 0x80100000u };
static const void *guest_table[32];
static unsigned guest_table_count;
static unsigned long long display_list[64]; /* eight bytes a command, as the preview's scissors write them */
static void (*callbacks[4])(void);
static unsigned callback_count;
void *guest_pointer(u32 word)
{
    if (word >= LIST_WORD && word < LIST_WORD + sizeof display_list) return (char *)display_list + (word - LIST_WORD);
    if (word < WORD_BASE || (word & 3u)) return NULL;
    unsigned idx = (word - WORD_BASE) >> 2u;
    return idx < guest_table_count ? (void *)guest_table[idx] : NULL;
}
u32 n64c_guest_word(const void *host)
{
    if (!host) return 0u;
    if ((const char *)host >= (const char *)display_list && (const char *)host <= (const char *)display_list + sizeof display_list)
        return LIST_WORD + (u32)((const char *)host - (const char *)display_list);
    for (unsigned i = 0; i < guest_table_count; ++i)
        if (guest_table[i] == host) return WORD_BASE + (i << 2u);
    assert(guest_table_count < sizeof guest_table / sizeof guest_table[0]);
    guest_table[guest_table_count] = host;
    return WORD_BASE + (guest_table_count++ << 2u);
}
void (*n64c_callback_resolve(unsigned int token))(void)
{
    return token >= 1 && token <= callback_count ? callbacks[token - 1] : NULL;
}
unsigned int n64c_callback_register(void (*function)(void))
{
    assert(callback_count < sizeof callbacks / sizeof callbacks[0]);
    callbacks[callback_count] = function;
    return ++callback_count;
}

/* The game data the preview reads. */
Shared_Game g_gameSettings;
u32 g_screenManagerWord; /* the header names its symbol g_screenManager */
int g_dispatchingScreenOwner = -1;
s32 g_menuModelFillEnabled;
float g_menuModelFillColor[4];
unsigned int g_menuPlayerScissorRects[16];
N64cGuestPtr g_displayListCursor;
static unsigned scissors, surfaces;
void R_CaptureSurface(unsigned width, unsigned height) {
    (void)width; (void)height;
    ++surfaces;
}
void R_CaptureScissor(unsigned x, unsigned y, unsigned right, unsigned bottom) {
    (void)x; (void)y; (void)right; (void)bottom;
    ++scissors;
}
N64cGuestPtr g_trialCatalogueScreen;
s32 g_hudReferenceViewportWidth = 320;
s32 g_hudReferenceViewportHeight = 240;

/* The catalogue's screen record: the state byte the draw reads sits where struct ResultsOptionsScreen puts it. */
static unsigned char catalogue_screen[0xB00];
enum { STATE_OFFSET = 0x988, DRAWING_STATE = 3 };

static ScreenManager manager;
static ScreenEntry stack[2];
static Element elements[2];

static int model_draws;
void Preview_DrawModelPreview(char *panel) { (void)panel; ++model_draws; }
s32 GetMenuScreenOwner(void) { return manager.current >= 0 ? stack[manager.current].owner : -1; }
void Menu_SetOptionsSceneSelection(s32 key) { (void)key; }
void Widget_SetWidgetFlag08(void *widget, s32 on) { (void)widget; (void)on; }
void Widget_SetWidgetFlag40(void *widget, s32 on) { (void)widget; (void)on; }
void MarkMenuEventHandled(void) {}
/* The range event walks no child trees here (recurse is zero), so this is never reached. */
void Smos_DispatchDescendantScreenEvent(void *node, s32 a, s32 b, s32 c, s32 d, s32 e)
{
    (void)node, (void)a, (void)b, (void)c, (void)d, (void)e;
}
void Menu_SetFocusedElement(s32 id) { (void)id; }
void Menu_ReturnToPreviousScreen(void) {}
s32 SmXlate_SwitchScreen(s32 index) { (void)index; return 0; }
__attribute__((no_instrument_function)) void __cyg_profile_func_enter(void *fn, void *site) { (void)fn, (void)site; }
__attribute__((no_instrument_function)) void __cyg_profile_func_exit(void *fn, void *site) { (void)fn, (void)site; }

/* The catalogue draws as it does in the game: its handler is the preview draw, the Options page has none. The menu
 * draw hands the post draw event to every screen from the lowest drawn one to the top. */
static void build_stack(int depth)
{
    memset(&manager, 0, sizeof manager);
    memset(stack, 0, sizeof stack);
    memset(elements, 0, sizeof elements);
    memset(catalogue_screen, 0, sizeof catalogue_screen);
    *(int *)(catalogue_screen + STATE_OFFSET) = DRAWING_STATE;
    g_trialCatalogueScreen.gword = n64c_guest_word(catalogue_screen);
    g_gameSettings.controllerMode = 2; /* two views: the banner timers the one player screen runs stay out of the way */
    g_displayListCursor.gword = n64c_guest_word(display_list);
    elements[0].handler.gword = n64c_callback_register((void (*)(void))Results_RenderResultsOptionsPreview);
    stack[0].primary.gword = n64c_guest_word(&elements[0]);
    stack[0].owner = CATALOGUE;
    stack[1].primary.gword = n64c_guest_word(&elements[1]);
    stack[1].owner = OPTIONS;
    manager.screens.gword = n64c_guest_word(stack);
    manager.lowIndex = 0;
    manager.current = depth - 1;
    g_screenManagerWord = n64c_guest_word(&manager);
    model_draws = 0;
}

int main(void)
{
    build_stack(1);
    DispatchScreenRangeEvent(0, DRAW_EVENT, DRAW_AFTER, NULL, 0);
    check(model_draws == 2 && scissors >= 2 && surfaces >= 1, "the catalogue on top draws its portrait panels");

    build_stack(2);
    DispatchScreenRangeEvent(0, DRAW_EVENT, DRAW_AFTER, NULL, 0);
    check(model_draws == 0, "the catalogue under the Options page draws no portrait over it");

    build_stack(2);
    manager.current = 0;
    DispatchScreenRangeEvent(0, DRAW_EVENT, DRAW_AFTER, NULL, 0);
    check(model_draws == 2, "the portrait draws again once the Options page is gone");

    /* Outside a range event nothing is being dispatched, so a draw made directly is the top screen's. */
    build_stack(2);
    check(Results_RenderResultsOptionsPreview(NULL, NULL, DRAW_AFTER) == 0 && model_draws == 2,
          "a draw outside a range dispatch is the top screen's own");
    return failures ? 1 : 0;
}
