/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The bounds of the text and texture viewer state: the results lines, the sequence viewport and the texture selection. */
#include <setjmp.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RESIDENTSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "RENDER/RESIDENT_TEXTURE_MENU_VIEWS.H"
#include "test_check.h"

extern void Cinema_AddMessage(const char *goal);
extern void TextLoad_SelectNextArtsendTexture(void);
extern void TextLoad_SelectPreviousArtsendPage(void);
extern int TextLoad_GetArtsendPrimaryButtonMask(void);

struct ArtsendTextureMenuState g_artsendTextureViewer;
ResidentState g_artsendTextureSelection;
s32 g_artsendNextTextureHoldCount;
s32 g_artsendPreviousPageHoldCount;
void *g_cinemaSequenceState;
GameSession g_gameSession; /* no sequence runs here, so no camera of it is moved */

static Shared_MenuContext s_context;
static jmp_buf s_stopped;
static bool s_expect_stop;

void G_Fatal(const char *format, ...) {
    if (s_expect_stop) {
        longjmp(s_stopped, 1);
    }
    (void)fprintf(stderr, "FAIL: the game stopped: %s\n", format);
    exit(EXIT_FAILURE);
}

static void test_messages(void) {
    g_cinemaSequenceState = &s_context;
    for (int line = 0; line < 5; ++line) {
        Cinema_AddMessage("a results line that is longer than one message slot can hold");
    }
    Test_Check(s_context.messageCount == 5, "five lines fit");
    Test_Check(strlen(s_context.messages[4]) == sizeof s_context.messages[4] - 1, "a long line is cut to its slot");
    s_expect_stop = true;
    if (setjmp(s_stopped) == 0) {
        Cinema_AddMessage("one too many");
        Test_Check(false, "a sixth line stops the game");
    }
    s_expect_stop = false;
    Test_Check(s_context.messageCount == 5, "the count is untouched by the refused line");
}

static void test_viewport(void) {
    g_cinemaSequenceState = &s_context;
    Cinema_SetViewport(0, 240, 3, 4);
    Test_Check(s_context.loopBounds[1] == 1 && s_context.loopBounds[2] == 1, "a viewport of no size is one pixel");
    Cinema_SetViewport(1337, 777, 3, 4);
    Test_Check(s_context.loopBounds[1] == 1337 && s_context.loopBounds[2] == 777, "a viewport keeps its size");
}

static void test_texture_selection(void) {
    g_artsendNextTextureHoldCount = 3;
    g_artsendTextureSelection.count = 0;
    TextLoad_SelectNextArtsendTexture();
    Test_Check(g_artsendTextureSelection.index == 0, "a viewer of no textures keeps its selection");

    g_artsendPreviousPageHoldCount = 3;
    g_artsendTextureViewer.active = 0;
    TextLoad_SelectPreviousArtsendPage();
    Test_Check(g_artsendTextureViewer.selectionIndex == 0, "a page step over no textures does nothing");

    g_artsendPreviousPageHoldCount = 3;
    g_artsendTextureViewer.active = 12;
    g_artsendTextureViewer.selectionIndex = 2;
    TextLoad_SelectPreviousArtsendPage();
    Test_Check(g_artsendTextureViewer.selectionIndex == 9, "a page step wraps over the start");

    FrontendInputSelector selector = {.mode = 0, .reserved1 = 0, .primaryButton = 40, .secondaryButton = 0};
    g_artsendTextureViewer.selector = &selector;
    Test_Check(TextLoad_GetArtsendPrimaryButtonMask() == 0, "a button past the word names no button");
    selector.primaryButton = 15;
    Test_Check(TextLoad_GetArtsendPrimaryButtonMask() == 0x8000, "a button is its bit");
}

int main(void) {
    test_messages();
    test_viewport();
    test_texture_selection();
    puts("engine_text: ok");
    return 0;
}
