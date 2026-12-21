/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verifies that the title screen prompt prepares clean "PRESS ANY BUTTON" text across all
 * editions and screen widths, clearing any stale ROM string id and centering cleanly. */
#include "boot/native.h"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "FRONTEND/TEXT_RENDER.H"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void Frontend_PrepareProfileResetPrompt(void *widgetNode);

static int g_stub_screen_w = 284;
static int g_stub_screen_h = 222;

void N64Eng_GetScreenSize(int *width, int *height)
{
    if (width) *width = g_stub_screen_w;
    if (height) *height = g_stub_screen_h;
}

static int failures = 0;
static int checks = 0;

static void check(int ok, const char *what)
{
    ++checks;
    if (!ok) {
        ++failures;
        fprintf(stderr, "FAIL: %s\n", what);
    }
}

static void check_file_calls_prepare(const char *root, const char *rel_path, const char *edition)
{
    char path[1024];
    FILE *fp;
    long sz;
    char *buf;
    if (snprintf(path, sizeof path, "%s/%s", root, rel_path) >= (int)sizeof path) {
        check(0, edition);
        return;
    }
    fp = fopen(path, "rb");
    if (!fp) {
        check(0, edition);
        return;
    }
    fseek(fp, 0, SEEK_END);
    sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    buf = (sz > 0) ? (char *)calloc(1, (size_t)sz + 1) : NULL;
    if (!buf || fread(buf, 1, (size_t)sz, fp) != (size_t)sz) {
        free(buf);
        fclose(fp);
        check(0, edition);
        return;
    }
    fclose(fp);
    check(strstr(buf, "Frontend_PrepareProfileResetPrompt(Node_FindWidgetByResourceId(tree,") != NULL, edition);
    free(buf);
}

int test_title_prompt_run(const char *root)
{
    /* NULL widget must be safely ignored. */
    Frontend_PrepareProfileResetPrompt(NULL);

    {
        const int widths[] = {284, 320, 426, 512};
        for (size_t i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
            union {
                MenuWidget base;
                TextWidget text;
                unsigned char raw[sizeof(MenuWidget) > sizeof(TextWidget) ? sizeof(MenuWidget) : sizeof(TextWidget)];
            } node;
            const unsigned char *resolved;

            memset(&node, 0, sizeof node);
            node.text.stringId = 42;
            node.text.align = 0x0C;
            node.base.x = 77;
            node.base.width = 50;
            g_stub_screen_w = widths[i];
            g_stub_screen_h = 222;

            Frontend_PrepareProfileResetPrompt(&node);

#if __SIZEOF_POINTER__ > 4
            check(GUEST_GET_WORD(node.text.text) != 0, "64-bit host stores non-zero guest pin token");
            resolved = GUEST_GET(node.text.text, const unsigned char *);
#else
            resolved = node.text.text;
#endif
            check(resolved != NULL && strcmp((const char *)resolved, "PRESS ANY BUTTON") == 0,
                  "title prompt resolves to exact PRESS ANY BUTTON text");
            check(node.text.stringId == -1, "title prompt clears stale ROM stringId");
            check((node.text.align & 3) == 1 && (node.text.align & ~3) == 0x0C,
                  "title prompt centers horizontally while preserving vertical align bits");
            check(node.base.x == 0 && node.base.width == widths[i],
                  "title prompt spans full screen width for clean centering");
        }
    }

    if (root && root[0] != '\0') {
        check_file_calls_prepare(root, "code/game/src/MENU/GFX/GFX_GETNORMALIZEDCOUNTER/GFX_GETNORMALIZEDCOUNTER.c",
                                 "US Rev 1 edition calls Frontend_PrepareProfileResetPrompt");
        check_file_calls_prepare(root, "code/game/src/FRONTEND/PROFILERESET/FRONTEND_CREATEPROFILERESETSCREENUS.c",
                                 "US 1.0 edition calls Frontend_PrepareProfileResetPrompt");
        check_file_calls_prepare(root,
                                 "code/game/src/FRONTEND/NODE/FRONTEND/FRONTEND_CREATEPROFILERESETSCREENEUROPEAN.c",
                                 "EU edition calls Frontend_PrepareProfileResetPrompt");
        check_file_calls_prepare(root,
                                 "code/game/src/FRONTEND/PROFILERESET/FRONTEND_CREATEPROFILERESETSCREENGERMAN.c",
                                 "DE edition calls Frontend_PrepareProfileResetPrompt");
        check_file_calls_prepare(root,
                                 "code/game/src/FRONTEND/PROFILERESET/FRONTEND_CREATEPROFILERESETSCREENEXTENDED.c",
                                 "EU Extended edition calls Frontend_PrepareProfileResetPrompt");
    }

    printf("title_prompt: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
