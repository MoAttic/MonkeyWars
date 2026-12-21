/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L /* setenv */
#endif
#include "../../code/qcommon/pack_mods.h"
#include "../../code/game/include/PORT/MUSIC_TRACKS.H"
#include <SDL3/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void check(bool ok, const char *reason)
{
    if (!ok) {
        fprintf(stderr, "%s\n", reason);
        exit(1);
    }
}

static bool reads(const char *name, const char *expected)
{
    size_t size;
    void *data = Mods_Read(name, 1024, &size);
    const bool matches = data && size == strlen(expected) && !memcmp(data, expected, size);
    free(data);
    return matches;
}

static int32_t read_i32(const uint8_t *p, uint32_t off)
{
    int32_t v = 0;
    memcpy(&v, p + off, 4);
    return v;
}

static uint32_t read_u32(const uint8_t *p, uint32_t off)
{
    uint32_t v = 0;
    memcpy(&v, p + off, 4);
    return v;
}

static char saved_game[64];
static bool save(const char *game)
{
    if (!*game)
        return false;
    snprintf(saved_game, sizeof saved_game, "%s", game);
    return true;
}

static const char *user;
static char base[4096];
static void open_mod(const char *game)
{
    Mods_Open(user, game, save);
    Mods_Mount(base);
}

static bool refuse(const void *bytes, uint32_t size, void *context)
{
    (void)bytes;
    (void)size;
    (void)context;
    return false;
}

static bool named(const char *name, const char *expected) { return name && !strcmp(name, expected); }

static float largest(const float *samples, size_t count)
{
    float top = samples[0];
    for (size_t i = 1; i < count; ++i)
        if (top < samples[i])
            top = samples[i];
    return top;
}

typedef struct {
    int16_t ob[3];
    uint16_t flag;
    int16_t tc[2];
    int8_t n[3];
    uint8_t a;
} FakeVtx;

int main(int argc, char **argv)
{
    check(argc == 2, "fixture directory required");
#ifndef _WIN32
    setenv("RAGE_MODS_TRACE", "1", 1); /* the player's environment turns no trace on: only a rig does, through Mods_SetTrace */
#endif
    check(!Mods_Tracing(), "the trace is off at start");
    Mods_SetTrace(true);
    check(Mods_Tracing(), "a rig turns the trace on");
    Mods_SetTrace(false);
    check(!Mods_Tracing(), "and off again");
    user = argv[1];
    snprintf(base, sizeof base, "%s/packs/active", user);
    open_mod("Arcade");
    check(Mods_Count() == 3 && Mods_Current() == 1 && named(Mods_Name(0), "Vanilla") &&
              named(Mods_Name(1), "Arcade Pack") && named(Mods_Name(2), "Spare"),
          "sorted discovery uses optional metadata and falls back to a directory name");
    check(reads("levels/1/arena.bin", "ln") && reads("characters/2/model.bin", "2c") &&
              reads("weapons/3/model.bin", "1w") && reads("music/stock.wav", "bm"),
          "loose over archives, later archive over earlier archive, and base fallback across the four namespaces");

    const unsigned results_last = MUSIC_TRACK_RESULTS_FIRST + MUSIC_TRACK_RESULTS_COUNT - 1;
    check(named(Mods_MusicAlias(MUSIC_TRACK_TITLE), "title") && named(Mods_MusicAlias(MUSIC_TRACK_MENU), "menu") &&
              named(Mods_MusicAlias(MUSIC_TRACK_RESULTS_FIRST), "results") &&
              named(Mods_MusicAlias(results_last), "results") &&
              Mods_MusicAlias(MUSIC_TRACK_RESULTS_FIRST - 1) == NULL && Mods_MusicAlias(results_last + 1) == NULL &&
              Mods_MusicAlias(50) == NULL,
          "frontend music track aliases follow the game's own track ids for title, menu, and every results track");

    check(SDL_Init(0), SDL_GetError());

    /* Cartridge asset overrides and glb model registration. */
    Mods_AddCartAsset("level.1", 2, 2, NULL, NULL);
    Mods_AddCartAsset("model.2", 5, 2, NULL, NULL);
    /* A replacement the cartridge layout refuses is reported and never stored: the base bytes stay. */
    check(!Mods_AddCartAsset("model.3", 10, 2, refuse, NULL), "a replacement the layout refuses is reported");
    Mods_AddCartAsset("model.4", 13, 2, NULL, NULL);
    Mods_AddCartAsset("model.7", 0x1000, 0x100, NULL, NULL);
    Mods_AddCartAsset("model.8", 0x2000, 0x100, NULL, NULL);
    Mods_AddCartAsset("model.9", 0x3000, 0x100, NULL, NULL);
    Mods_AddCartAsset("model.10", 0x4000, 0x100, NULL, NULL);
    Mods_AddCartAsset("model.11", 0x5000, 0x100, NULL, NULL);
    Mods_AddCartAsset("model.12", 0x6000, 0x100, NULL, NULL);
    Mods_AddCartAsset("model.13", 0x7000, 0x100, NULL, NULL);
    char data[16];
    memset(data, '.', sizeof data);
    Mods_ApplyCartAssets(0, data, sizeof data);
    check(!memcmp(data, "..ln.2c.........", sizeof data), "ROM reads mix overridden resources with baseline bytes");
    memset(data, '.', sizeof data);
    Mods_ApplyCartAssets(3, data, 4);
    check(!memcmp(data, "n.2c", 4), "partial ROM reads see the same overridden bytes");

    /* Music loading: match track ID, menu alias, title alias, manifest results mapping, and malformed fallback. */
    size_t frames = 0;
    float *samples = Mods_LoadMusic(50, 22050, &frames);
    check(samples && frames > 100 && largest(samples, 2 * frames) > .05f, "track ID decodes a WAV from a pack");
    Mods_FreeMusic(samples);
    samples = Mods_LoadMusic(MUSIC_TRACK_MENU, 22050, &frames);
    check(samples && frames > 100, "the menu music track resolves music/menu.wav");
    Mods_FreeMusic(samples);
    samples = Mods_LoadMusic(MUSIC_TRACK_TITLE, 22050, &frames);
    check(samples && frames > 100, "the title music track resolves music/title.wav");
    Mods_FreeMusic(samples);
    for (unsigned track = MUSIC_TRACK_RESULTS_FIRST; track <= results_last; ++track) {
        samples = Mods_LoadMusic(track, 22050, &frames);
        check(samples && frames > 100, "every results music track resolves the mod.json results mapping");
        Mods_FreeMusic(samples);
    }
    check(!Mods_LoadMusic(results_last + 1, 22050, &frames) && !frames, "the track after the results tracks has no alias");
    check(!Mods_LoadMusic(53, 22050, &frames) && !frames, "malformed WAV falls back to cartridge music");
    check(!Mods_LoadMusic(51, 22050, &frames) && !frames, "missing track keeps the original music");

    /* Gun model override (model.3 at ROM offset 10..12) with texture + fit_bounds. */
    uint8_t old_sec0[8 + 2 * sizeof(FakeVtx)] = {0};
    const uint32_t stride = 16, count = 2;
    memcpy(old_sec0 + 0, &stride, 4);
    memcpy(old_sec0 + 4, &count, 4);
    const FakeVtx bv0 = {{-40, -20, -80}, 0, {0, 0}, {0, 127, 0}, 255};
    const FakeVtx bv1 = {{40, 20, 80}, 0, {0, 0}, {0, 127, 0}, 255};
    memcpy(old_sec0 + 8, &bv0, sizeof bv0);
    memcpy(old_sec0 + 8 + sizeof bv0, &bv1, sizeof bv1);
    const uint8_t sec1[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    const uint8_t sec3[8] = {3, 3, 3, 3, 3, 3, 3, 3};
    const uint8_t sec4[8] = {4, 4, 4, 4, 4, 4, 4, 4};
    uint8_t sec5[16] = {0};
    const uint32_t node_stride = 112, node_count = 4;
    memcpy(sec5, &node_stride, 4);
    memcpy(sec5 + 4, &node_count, 4);

    const uint32_t weapon_size = Mods_ModelOverrideSize(10, 1, 0, sizeof sec1, sizeof sec3, sizeof sec4, sizeof sec5, 4);
    check(weapon_size > 0, "weapon glb override with texture reports non-zero expanded pack size");
    uint8_t *weapon_pack = calloc(weapon_size, 1);
    check(weapon_pack != NULL, "allocate the weapon pack");
    check(Mods_ModelOverrideBuild(10, weapon_pack, weapon_size, 1, 0, old_sec0, (uint32_t)sizeof old_sec0, sec1,
                                  sizeof sec1, sec3, sizeof sec3, sec4, sizeof sec4, sec5, sizeof sec5, 4) == 1,
          "weapon glb override builds expanded N64 pack cleanly");
    check(read_i32(weapon_pack, 0) == 6, "animated weapon pack has 6 sections");
    const uint32_t w_sec0 = (uint32_t)read_i32(weapon_pack, 4);
    check(read_u32(weapon_pack, w_sec0) == 16 && read_u32(weapon_pack, w_sec0 + 4) == 24,
          "weapon quad prism triangulates to 8 triangles (24 vertices)");
    const uint32_t w_sec2 = (uint32_t)read_i32(weapon_pack, 12);
    const uint32_t w_part0 = w_sec2 + (uint32_t)read_i32(weapon_pack, w_sec2 + 4);
    const uint32_t w_dl = w_part0 + (uint32_t)read_i32(weapon_pack, w_part0 + 8);
    check((read_u32(weapon_pack, w_dl) >> 24) == 0xE7u && read_u32(weapon_pack, w_dl + 8) == 0xD7000002u &&
              read_u32(weapon_pack, w_dl + 12) == 0xFFFFFFFFu && (read_u32(weapon_pack, w_dl + 16) >> 24) == 0xFDu &&
              read_u32(weapon_pack, w_dl + 72) == 0xE3001001u && read_u32(weapon_pack, w_dl + 76) == 0u,
          "textured weapon display list emits PipeSync, full-scale gSPTexture, G_SETTIMG, and G_TT_NONE");
    free(weapon_pack);

    /* Character model override (model.2 at ROM offset 5..7) with two bones (bone_0 and bone_1). */
    const uint32_t char_size = Mods_ModelOverrideSize(5, 1, 0, sizeof sec1, sizeof sec3, sizeof sec4, sizeof sec5, 4);
    check(char_size > 0, "skinned character glb override reports non-zero pack size");
    uint8_t *char_pack = calloc(char_size, 1);
    check(char_pack != NULL, "allocate the character pack");
    check(Mods_ModelOverrideBuild(5, char_pack, char_size, 1, 0, old_sec0, (uint32_t)sizeof old_sec0, sec1,
                                  sizeof sec1, sec3, sizeof sec3, sec4, sizeof sec4, sec5, sizeof sec5, 4) == 1,
          "skinned character glb override builds expanded N64 pack cleanly");
    const uint32_t c_sec2 = (uint32_t)read_i32(char_pack, 12);
    const uint32_t c_part0 = c_sec2 + (uint32_t)read_i32(char_pack, c_sec2 + 4);
    const uint32_t c_mat = c_part0 + (uint32_t)read_i32(char_pack, c_part0 + 4);
    const uint32_t c_dl = c_part0 + (uint32_t)read_i32(char_pack, c_part0 + 8);
    check(read_i32(char_pack, c_mat) == 4, "double_sided sets cull-disable material flag");
    check(read_u32(char_pack, c_dl) == 0xDA380003u && read_u32(char_pack, c_dl + 4) == 0x01000000u,
          "character display list binds bone 0 in Segment 1");
    check(read_u32(char_pack, c_dl + 24) == 0xDA380003u && read_u32(char_pack, c_dl + 28) == 0x01000040u,
          "character display list binds bone 1 in Segment 1");
    check(Mods_ModelOverrideSize(5, 1, 0, 8, 8, 8, 16, 1) == 0,
          "character model referencing bone 1 on a 1-bone skeleton falls back cleanly");
    free(char_pack);

    /* Manifest-mapped weapon override (model.7 at 0x1000..0x1100), tested on static/pickup path (extra=0, sentinel=1). */
    const uint32_t mapped_size = Mods_ModelOverrideSize(0x1020, 0, 1, 8, 0, 0, 0, 0);
    check(mapped_size > 0, "mod.json mapped weapon override resolves inside ROM range");
    uint8_t *mapped_pack = calloc(mapped_size, 1);
    check(mapped_pack != NULL, "allocate the mapped pack");
    check(Mods_ModelOverrideBuild(0x1020, mapped_pack, mapped_size, 0, 1, NULL, 0, sec1, 8, NULL, 0, NULL, 0, NULL, 0,
                                  0) == 1,
          "static pickup override builds 4-section pack with sentinel");
    check(read_i32(mapped_pack, 0) == 4, "static sentinel pack has 4 sections");
    free(mapped_pack);

    /* Malformed model overrides must all be rejected cleanly with fallback (size == 0). */
    check(Mods_ModelOverrideSize(0x2000, 1, 0, 8, 8, 8, 16, 4) == 0, "out-of-range glb index rejected");
    check(Mods_ModelOverrideSize(0x3000, 1, 0, 8, 8, 8, 16, 4) == 0, "out-of-range N64 vertex coordinate rejected");
    check(Mods_ModelOverrideSize(0x4000, 1, 0, 8, 8, 8, 16, 4) == 0, "non-power-of-two model texture rejected");
    check(Mods_ModelOverrideSize(0x5000, 1, 0, 8, 8, 8, 16, 4) == 0, "empty glb mesh rejected");
    check(Mods_ModelOverrideSize(0x6000, 1, 0, 8, 8, 8, 16, 4) == 0, "glb node transform rejected");
    check(Mods_ModelOverrideSize(0x7000, 1, 0, 8, 8, 8, 16, 4) == 0, "glb line primitive rejected");

    check(Mods_Crosshair().width == 25, "crosshair descriptor and bitmap load through the pack");
    const ModCrosshairPlace menu = Mods_CrosshairPlace(true, .125f, 0.f, .75f, 1.f);
    const ModCrosshairPlace corner = Mods_CrosshairPlace(false, 0.f, .5f, .5f, .5f);
    check(!menu.visible && corner.visible && corner.x == -.5f && corner.y == -.5f,
          "crosshair follows the game picture and is hidden in menus");

    Mods_Select(0);
    check(Mods_Current() == 1, "a failed write keeps the selector on the saved choice");
    Mods_Select(2);
    check(Mods_Current() == 2 && !strcmp(saved_game, "Spare") && reads("levels/1/arena.bin", "ln"),
          "selection saves the folder ID while the live mount stays fixed");
    static const char *const ids[] = {"Unknown", "../Arcade", ""};
    for (size_t i = 0; i < sizeof ids / sizeof *ids; ++i) {
        open_mod(ids[i]);
        Mods_AddCartAsset("model.3", 10, 2, NULL, NULL);
        check(Mods_Current() == 0 && reads("levels/1/arena.bin", "bl") && reads("characters/2/model.bin", "bc") &&
                  reads("weapons/3/model.bin", "bw") && reads("music/stock.wav", "bm") && !Mods_Crosshair().pixels &&
                  !Mods_LoadMusic(50, 22050, &frames) && !Mods_LoadMusic(52, 22050, &frames) &&
                  Mods_ModelOverrideSize(10, 1, 0, 8, 8, 8, 16, 4) == 0,
              "empty, unknown and invalid mod IDs mount only the base");
    }
    /* Crossing multiple Ranges realloc growth boundaries (16 -> 32 -> 64) in non-monotonic order must keep indices valid. */
    open_mod("Arcade");
    for (unsigned i = 0; i < 48; ++i) {
        char label[32];
        const unsigned id = 100u + ((i * 17u) % 48u);
        snprintf(label, sizeof label, "model.%u", id);
        check(Mods_AddCartAsset(label, 0x10000u + id * 0x100u, 0x80u, NULL, NULL),
              "registering many cartridge models across table growth succeeds");
    }
    check(Mods_AddCartAsset("model.7", 0x1000, 0x100, NULL, NULL) &&
              Mods_ModelOverrideSize(0x1020, 0, 1, 8, 0, 0, 0, 0) > 0,
          "manifest override still resolves after Ranges table growth");
    Mods_Close();
    SDL_Quit();
}
