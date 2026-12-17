/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Android alpha shell: proves the platform seams on a phone before the game boots on them. It starts the real
 * Sys_* layer (GLES3 video, SDL audio, USB-C and Bluetooth SDL3 gamepad input, app storage), picks and identifies the
 * user's ROM through the document picker on first run, round-trips a save file, and draws a status screen:
 *   top row, left to right: ROM (grey none, amber picking, green supported, red rejected), video, save, audio;
 *   a spinning triangle and a checker quad (vertex colors, textures, depth); and gamepad button indicators. */
#include "android_game.h"
#include "packaging/native/inst.h"
#include "sys/sys_local.h"
#include "renderer/r_public.h"
#include "rom_pick.h"
#include "client/snd_public.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { MAX_QUADS = 96, MAX_VERTS = 4 * MAX_QUADS + 3, MAX_INDEX = 6 * MAX_QUADS + 3 };
enum { MATERIAL_SOLID, MATERIAL_CHECKER, MATERIAL_BLEND, MATERIAL_COUNT };

typedef struct {
    R_Vertex vertices[MAX_VERTS];
    uint32_t indices[MAX_INDEX];
    R_Batch batches[MAX_QUADS + 1];
    size_t vertex_count, index_count, batch_count;
    float width, height;
} Scene;

static S_Mixer mixer;

static void mix(void *context, float *stereo, size_t frames) {
    S_Mix(context, stereo, frames);
}
static void scene_begin(Scene *scene, float width, float height) {
    scene->vertex_count = scene->index_count = scene->batch_count = 0;
    scene->width = width;
    scene->height = height;
}
static void add_batch(Scene *scene, uint32_t first, uint32_t material) {
    scene->batches[scene->batch_count++] =
        (R_Batch){.first_index = first,
                  .index_count = (uint32_t)scene->index_count - first,
                  .material_index = material};
}
static float depth_for(const Scene *scene) {
    return 0.95f - 0.0005f * (float)scene->batch_count;
}
/* Rectangle in normalized window coordinates (0..1, origin top-left). */
static void rect(Scene *scene, float x0, float y0, float x1, float y1, const float color[4],
                 uint32_t material, float uv_scale) {
    if (scene->batch_count >= MAX_QUADS)
        return;
    const uint32_t base = (uint32_t)scene->vertex_count;
    const float z = depth_for(scene);
    const float xs[4] = {x0, x1, x1, x0}, ys[4] = {y0, y0, y1, y1};
    const float us[4] = {0, 1, 1, 0}, vs[4] = {0, 0, 1, 1};
    for (int i = 0; i < 4; ++i) {
        R_Vertex *v = &scene->vertices[scene->vertex_count++];
        *v = (R_Vertex){{xs[i] * 2.0f - 1.0f, 1.0f - ys[i] * 2.0f, z},
                        {color[0], color[1], color[2], color[3]},
                        {us[i] * uv_scale, vs[i] * uv_scale}};
    }
    const uint32_t first = (uint32_t)scene->index_count;
    static const uint32_t order[6] = {0, 1, 2, 0, 2, 3};
    for (int i = 0; i < 6; ++i)
        scene->indices[scene->index_count++] = base + order[i];
    add_batch(scene, first, material);
}
/* A square of the given pixel size centered on a normalized point. */
static void square(Scene *scene, float cx, float cy, float pixels, const float color[4],
                   uint32_t material) {
    const float hw = pixels * 0.5f / scene->width, hh = pixels * 0.5f / scene->height;
    rect(scene, cx - hw, cy - hh, cx + hw, cy + hh, color, material, 1.0f);
}
static void spinner(Scene *scene, float seconds) {
    const uint32_t base = (uint32_t)scene->vertex_count;
    const float cx = 0.5f, cy = 0.55f, radius_px = scene->height * 0.16f;
    static const float colors[3][4] = {{1, 0.2f, 0.2f, 1}, {0.2f, 1, 0.3f, 1}, {0.3f, 0.4f, 1, 1}};
    for (int i = 0; i < 3; ++i) {
        const float angle = seconds * 1.5f + (float)i * 2.0943951f;
        const float px = cx + cosf(angle) * radius_px / scene->width;
        const float py = cy + sinf(angle) * radius_px / scene->height;
        scene->vertices[scene->vertex_count++] =
            (R_Vertex){{px * 2.0f - 1.0f, 1.0f - py * 2.0f, depth_for(scene)},
                       {colors[i][0], colors[i][1], colors[i][2], 1},
                       {0, 0}};
    }
    const uint32_t first = (uint32_t)scene->index_count;
    for (uint32_t i = 0; i < 3; ++i)
        scene->indices[scene->index_count++] = base + i;
    add_batch(scene, first, MATERIAL_SOLID);
}
static void make_checker(uint8_t pixels[16 * 16 * 4]) {
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            const uint8_t on = (uint8_t)(((x / 4) + (y / 4)) & 1 ? 230 : 60);
            uint8_t *p = pixels + (y * 16 + x) * 4;
            p[0] = on;
            p[1] = on;
            p[2] = (uint8_t)(on / 2 + 100);
            p[3] = 255;
        }
}
/* A save file that survives relaunches: counts launches. */
static bool save_roundtrip(uint32_t *launches) {
    const char *data = Sys_UserPath(SYS_PATH_DATA);
    char path[SYS_PATH_SIZE];
    if (!data || snprintf(path, sizeof(path), "%s/alpha.sav", data) >= (int)sizeof(path))
        return false;
    uint32_t count = 0;
    size_t size = 0;
    if (Sys_ReadFile(path, &count, sizeof(count), &size) && size != sizeof(count))
        count = 0;
    ++count;
    uint32_t back = 0;
    if (!Sys_WriteFile(path, &count, sizeof(count)) ||
        !Sys_ReadFile(path, &back, sizeof(back), &size) || size != sizeof(back) || back != count)
        return false;
    *launches = count;
    SDL_Log("save: %s launch #%u", path, (unsigned)count);
    return true;
}

/* Test mode: when <storage>/run-iface exists (adb run-as creates it) its words are the arguments of rw-iface
 * (tests/iface/rw_iface.c, built into this library as rw_iface_main). Output goes to <storage>/iface.log and the
 * exit code to <storage>/iface.rc. The flag is consumed, so the next launch is the normal shell. */
int rw_iface_main(int argc, char **argv);
static bool run_iface(const char *storage) {
    char flag[SYS_PATH_SIZE], text[1024];
    (void)snprintf(flag, sizeof(flag), "%s/run-iface", storage);
    size_t size = 0;
    if (!Sys_ReadFile(flag, text, sizeof(text) - 1, &size))
        return false;
    text[size] = '\0';
    (void)SDL_RemovePath(flag);
    char *args[32] = {"rw-iface"};
    int count = 1;
    for (char *word = strtok(text, " \t\r\n"); word && count < 31; word = strtok(NULL, " \t\r\n"))
        args[count++] = word;
    char path[SYS_PATH_SIZE];
    (void)snprintf(path, sizeof(path), "%s/iface.log", storage);
    if (!freopen(path, "w", stdout) || !freopen(path, "a", stderr))
        return true;
    setvbuf(stdout, NULL, _IONBF, 0);
    SDL_setenv_unsafe("SDL_VIDEODRIVER", "android", 1); /* a real window and GLES context, not offscreen */
    const int rc = rw_iface_main(count, args);
    char rc_text[16];
    (void)snprintf(rc_text, sizeof(rc_text), "%d\n", rc);
    (void)snprintf(path, sizeof(path), "%s/iface.rc", storage);
    (void)Sys_WriteFile(path, rc_text, strlen(rc_text));
    return true;
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    const char *storage = SDL_GetAndroidInternalStoragePath();
    if (!storage) {
        SDL_Log("fatal: no app storage");
        return 1;
    }
    if (run_iface(storage))
        return 0;
#ifdef RAGE_ANDROID_GAME
    /* The real game is the default; <storage>/run-shell (adb run-as) keeps the interface-proof shell below. */
    char shell_flag[SYS_PATH_SIZE];
    (void)snprintf(shell_flag, sizeof(shell_flag), "%s/run-shell", storage);
    SDL_PathInfo shell_info;
    if (!SDL_GetPathInfo(shell_flag, &shell_info))
        return Android_RunGame(storage);
#endif
    /* The Linux user-tree resolution in sys_file.c honors these; Android has no HOME. */
    char xdg[SYS_PATH_SIZE];
    (void)snprintf(xdg, sizeof(xdg), "%s/data", storage);
    SDL_setenv_unsafe("XDG_DATA_HOME", xdg, 1);
    (void)snprintf(xdg, sizeof(xdg), "%s/config", storage);
    SDL_setenv_unsafe("XDG_CONFIG_HOME", xdg, 1);
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    const Sys_Config config = {.application_id = "monkeywars",
                               .window_title = "MonkeyWars",
                               .width = 1280,
                               .height = 720};
    if (!Sys_Init(&config)) {
        SDL_Log("fatal: Sys_Init failed");
        return 1;
    }
    Sys_ControllerDevices devices;
    (void)Sys_DiscoverControllers(&devices);

    uint32_t launches = 0;
    const bool save_ok = save_roundtrip(&launches);
    S_Init(&mixer);
    const bool audio_ok = Sys_AudioOpen(mix, &mixer);
    SDL_Log("audio: %s", audio_ok ? "open" : "unavailable");
    RomPick rom;
    RomPick_Init(&rom, &inst_game, storage);

    uint8_t checker_pixels[16 * 16 * 4];
    make_checker(checker_pixels);
    const R_Texture textures[1] = {{16, 16, checker_pixels}};
    const R_Material materials[MATERIAL_COUNT] = {
        {R_TEXTURE_NONE, R_WRAP_REPEAT, R_WRAP_REPEAT, R_FILTER_NEAREST, R_ALPHA_OPAQUE, 0},
        {0, R_WRAP_REPEAT, R_WRAP_REPEAT, R_FILTER_NEAREST, R_ALPHA_OPAQUE, 0},
        {R_TEXTURE_NONE, R_WRAP_REPEAT, R_WRAP_REPEAT, R_FILTER_NEAREST, R_ALPHA_BLEND, 0}};
    static Scene scene;
    scene_begin(&scene, 1280, 720);
    static const float white[4] = {1, 1, 1, 1};
    rect(&scene, 0, 0, 0.1f, 0.1f, white, MATERIAL_SOLID, 1);
    R_Mesh resources = {.vertices = scene.vertices,
                        .vertex_count = 4,
                        .indices = scene.indices,
                        .index_count = 6,
                        .textures = textures,
                        .texture_count = 1,
                        .materials = materials,
                        .material_count = MATERIAL_COUNT,
                        .batches = scene.batches,
                        .batch_count = 1};
    const bool video_ok = Sys_SetRenderResources(&resources);
    if (!Sys_StartTicks(60))
        SDL_Log("fatal: ticks");
    const uint64_t start = Sys_Nanoseconds();
    uint64_t frames = 0;
    bool captured = false, tone_played = false;
    Sys_Input input;
    while (Sys_WaitTick(&input) && !input.quit) {
        ++frames;
        RomPick_Poll(&rom, &inst_game);
        if (rom.state == ROM_PICK_NONE || rom.state == ROM_PICK_REJECTED) {
            /* Ask on the first frame, and again whenever the user taps after a rejection. */
            if (frames == 30 || input.mouse[0])
                RomPick_Open(&rom, sys_window);
        }
        Sys_Gamepad *pad = &input.pads[0];
        if (pad->buttons[SYS_PAD_FIRE] && audio_ok && !tone_played) {
            Sys_AudioLock();
            (void)S_StartTone(&mixer, 440.0, 0.1f, 0.25);
            Sys_AudioUnlock();
            tone_played = true;
        }
        if (!pad->buttons[SYS_PAD_FIRE])
            tone_played = false;

        const float seconds = (float)(Sys_Nanoseconds() - start) * 1e-9f;
        scene_begin(&scene, 720.0f * Sys_VideoAspect(), 720.0f);
        static const float grey[4] = {0.5f, 0.5f, 0.5f, 1}, amber[4] = {1, 0.7f, 0.1f, 1},
                           green[4] = {0.2f, 0.85f, 0.3f, 1}, red[4] = {0.9f, 0.2f, 0.2f, 1};
        const float *rom_color = rom.state == ROM_PICK_READY     ? green
                                 : rom.state == ROM_PICK_WAITING ? amber
                                 : rom.state == ROM_PICK_REJECTED ? red
                                                                  : grey;
        const float *states[4] = {rom_color, video_ok ? green : red, save_ok ? green : red,
                                  audio_ok ? green : red};
        for (int i = 0; i < 4; ++i)
            square(&scene, 0.06f + 0.07f * (float)i * 720.0f / scene.width, 0.09f, 48, states[i],
                   MATERIAL_SOLID);
        rect(&scene, 0.5f - 130.0f / scene.width, 0.4f - 130.0f / scene.height,
             0.5f + 130.0f / scene.width, 0.4f + 130.0f / scene.height, white, MATERIAL_CHECKER,
             4.0f);
        spinner(&scene, seconds);
        static const float off[4] = {0.25f, 0.25f, 0.3f, 1}, on[4] = {1, 0.9f, 0.2f, 1};
        square(&scene, 0.9f, 0.85f, 90, pad->buttons[SYS_PAD_FIRE] ? on : off, MATERIAL_SOLID);
        square(&scene, 0.9f, 0.3f, 90, pad->buttons[SYS_PAD_JUMP] ? on : off, MATERIAL_SOLID);
        R_Mesh mesh = resources;
        mesh.vertices = scene.vertices;
        mesh.vertex_count = scene.vertex_count;
        mesh.indices = scene.indices;
        mesh.index_count = scene.index_count;
        mesh.batches = scene.batches;
        mesh.batch_count = scene.batch_count;
        R_CommandList list;
        const float clear[4] = {0.05f, 0.08f, 0.2f, 1};
        R_Begin(&list, clear);
        if (!R_SubmitMesh(&list, &mesh) || !Sys_Render(&list))
            SDL_Log("frame %llu: render failed", (unsigned long long)frames);
        if (!captured && frames == 150) {
            char shot[SYS_PATH_SIZE];
            (void)snprintf(shot, sizeof(shot), "%s/frame.ppm", storage);
            captured = Sys_CaptureFrame(shot);
            SDL_Log("capture: %s %s", shot, captured ? "ok" : "failed");
        }
        if (frames % 300 == 0)
            SDL_Log("alive: frames=%llu rom=%d pad_axes=%.2f,%.2f fire=%d",
                    (unsigned long long)frames, (int)rom.state, pad->axes[0], pad->axes[1],
                    pad->buttons[SYS_PAD_FIRE]);
    }
    Sys_Shutdown();
    return 0;
}
