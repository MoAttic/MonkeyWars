/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native shadow (render/native_shadow.h) on a fake backend, over a real translation: a list in game memory with a fill,
 * a call into a second list and a stored draw is translated by n64c_dl_translate and drawn as passes in list order, and the
 * native picture is written beside a shot. */
#include "gfx/n64c_dl.h"
#include "render/native_render.h"
#include "render/native_shadow.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

typedef struct {
    int opens, updates, renders, captures;
    size_t passes;
    char path[256];
} Fake;

static bool fake_open(void *user, uint32_t *width, uint32_t *height) {
    Fake *fake = user;
    ++fake->opens;
    *width = 640;
    *height = 480;
    return true;
}

static bool fake_update(void *user, const R_Mesh *resources, size_t keep) {
    (void)resources;
    (void)keep;
    ++((Fake *)user)->updates;
    return true;
}

static bool fake_render(void *user, const R_CommandList *commands) {
    Fake *fake = user;
    ++fake->renders;
    fake->passes = commands->pass_count;
    return R_Validate(commands);
}

static bool fake_capture(void *user, const char *path) {
    Fake *fake = user;
    ++fake->captures;
    snprintf(fake->path, sizeof fake->path, "%s", path);
    return true;
}

static bool refuse_open(void *user, uint32_t *width, uint32_t *height) {
    (void)user;
    (void)width;
    (void)height;
    return false;
}

/* One command of a list in the game's memory: two words in the host's order. */
static void command(uint32_t *memory, uint32_t physical, uint32_t w0, uint32_t w1) {
    memory[physical / 4] = w0;
    memory[physical / 4 + 1] = w1;
}

int main(void) {
    N64cDlStats unused;
    (void)unused;
    /* Nothing installed: every call does nothing. */
    check(!n64c_native_shadow_active(), "nothing is installed at first");
    n64c_native_shadow_task(NULL, 0);
    check(!n64c_native_shadow_capture_beside("shot.ppm"), "no capture with nothing installed");
    check(!n64c_native_shadow_last(NULL), "no last frame");

    /* A host with no way to render is not installed. */
    const N64cShadowHost incomplete = {.open = fake_open};
    n64c_native_shadow_install(&incomplete);
    check(!n64c_native_shadow_active(), "an incomplete host is refused");

    /* A host whose backend does not open stops after the first try and says so once. */
    Fake refused_fake;
    memset(&refused_fake, 0, sizeof refused_fake);
    const N64cShadowHost refusing = {.present = {fake_update, fake_render, fake_capture, &refused_fake}, .open = refuse_open};
    n64c_native_shadow_install(&refusing);
    check(n64c_native_shadow_active(), "a host that has not tried to open is active");
    uint32_t memory[1024];
    memset(memory, 0, sizeof memory);
    const N64cGfxMem mem = {.base = (const uint8_t *)memory, .mask = sizeof memory - 1, .replay = 0};
    command(memory, 0x100, 0xDF000000u, 0);
    n64c_native_shadow_task(&mem, 0x80000100u);
    check(!n64c_native_shadow_active() && refused_fake.renders == 0, "a backend that does not open is dropped");

    /* The list: a colour and a rectangle, a call into a second list that holds a guest command, and a stored draw. */
    uint32_t id_texels[4] = {0xff0000ffu, 0xff00ff00u, 0xffff0000u, 0xff00ffffu};
    const R_TextureHandle texture = R_RegisterTexture(2, 2, (const uint8_t *)id_texels);
    R_MaterialDef def = R_MaterialDefault(texture);
    def.state.depth_test = def.state.depth_write = false;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    const R_Quad quad = {.x = 100, .y = 100, .width = 32, .height = 32, .src_width = 2, .src_height = 2, .color = {1, 1, 1, 1}};
    R_NativeDraw *built = R_NativeDrawFromQuads(&quad, 1, material, 320, 240, NULL);
    check(built != NULL, "build a quad draw");
    if (!built)
        return EXIT_FAILURE;
    const uint64_t draw_id = n64c_native_render_submit_draw(built);
    R_NativeDrawFree(built);
    check(draw_id != 0, "store the quad draw");

    memset(memory, 0, sizeof memory);
    command(memory, 0x100, n64c_dl_fill_color_w0(200, 100, 50), n64c_dl_fill_color_w1(255));
    command(memory, 0x108, n64c_dl_fill_rect_w0(20, 30), n64c_dl_fill_rect_w1(120, 130));
    command(memory, 0x110, 0xDE000000u, 0x80000200u); /* G_DL: call the list at 0x200 */
    command(memory, 0x118, n64c_dl_draw_w0(draw_id), n64c_dl_draw_w1(draw_id));
    command(memory, 0x120, 0xDF000000u, 0);
    command(memory, 0x200, 0xE7000000u, 0); /* G_RDPPIPESYNC */
    command(memory, 0x208, 0xDF000000u, 0);

    Fake fake;
    memset(&fake, 0, sizeof fake);
    const N64cShadowHost host = {.present = {fake_update, fake_render, fake_capture, &fake}, .open = fake_open};
    n64c_native_shadow_install(&host);
    check(n64c_native_shadow_active(), "the host is installed");
    n64c_native_shadow_task(&mem, 0x80000100u);
    N64cPresentStats stats;
    check(n64c_native_shadow_last(&stats), "a task was drawn");
    check(fake.opens == 1 && fake.renders == 1, "the backend opens once and draws the task");
    check(stats.fills == 1 && stats.draws == 1 && stats.passes == 2 && fake.passes == 2,
          "the fill and the stored draw are two passes, found through the call");
    check(stats.foreign >= 1, "the guest command in the called list is counted");
    n64c_native_shadow_task(&mem, 0x80000100u);
    check(fake.opens == 1 && fake.renders == 2, "the second task draws on the open backend");

    check(n64c_native_shadow_capture_beside("shots/pause-4p.ppm") && fake.captures == 1 &&
              !strcmp(fake.path, "shots/pause-4p.native.ppm"),
          "the native picture lands beside the shot with .native.ppm in place of .ppm");
    check(n64c_native_shadow_capture_beside("shot") && !strcmp(fake.path, "shot.native.ppm"),
          "a name with no .ppm ending gets .native.ppm after it");

    n64c_native_shadow_reset();
    check(n64c_native_shadow_active(), "a reset keeps the install");
    n64c_native_shadow_task(&mem, 0x80000100u);
    check(fake.opens == 2, "after a reset the backend opens again");
    n64c_native_shadow_install(NULL);
    check(!n64c_native_shadow_active(), "installing none turns it off");
    n64c_native_render_reset();

    if (failures) {
        fprintf(stderr, "native_shadow: %d failures\n", failures);
        return EXIT_FAILURE;
    }
    puts("native_shadow: a translated list drawn as native passes beside the interpreter");
    return EXIT_SUCCESS;
}
