/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Exercise SAF completion, sprite 507 icon extraction, and in-place upgrade detection on Android
 * without a device or copyrighted data. */
#include "sys/android/rom_pick.h"
#include "packaging/native/inst_icon.h"
#include "packaging/native/inst_layout.h"
#include "packaging/native/inst_sprite.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static InstAssetsStatus status;
static InstRomClass kind = INST_ROM_SUPPORTED;
static int extracts, messages, icons_written;
static bool detect_existing;
static SDL_DialogFileCallback callback;
static const InstDump dump = {.id = "test"};
static uint8_t fake_rom_bytes[8] = {0x80, 0x37, 0x12, 0x40, 1, 2, 3, 4};

int inst_user_prepare(const char *user) { return SDL_CreateDirectory(user) ? 0 : -1; }
bool inst_layout_exists(const char *folder) {
    (void)folder;
    return detect_existing;
}
uint8_t *inst_sprite_decode(const uint8_t *rom, size_t size, uint32_t resource_id, int frame,
                            int *width, int *height) {
    (void)rom;
    (void)size;
    assert(resource_id == INST_SPRITE_FRAG_TAG_MONKEY && frame == 0);
    *width = 4;
    *height = 4;
    uint8_t *rgba = calloc(4 * 4, 4);
    assert(rgba != NULL);
    memset(rgba, 255, 4 * 4 * 4);
    return rgba;
}
bool inst_icon_write_scaled_png(const char *path, const uint8_t *src, int src_w, int src_h,
                                int dst_size) {
    (void)src;
    assert(src_w == 4 && src_h == 4 && dst_size == 256);
    ++icons_written;
    return SDL_SaveFile(path, "PNG!", 4);
}
InstAssetsStatus inst_assets_check(InstAssets *assets, const InstGame *game, const char *user,
                                   const char *prog) {
    (void)game;
    (void)prog;
    *assets = (InstAssets){.status = status};
    snprintf(assets->cart, sizeof assets->cart, "%s/base/rom.z64", user);
    snprintf(assets->message, sizeof assets->message, "asset status %d", status);
    return status;
}
InstRomClass inst_rom_load(InstRom *rom, const InstGame *game, const char *path) {
    (void)game;
    SDL_PathInfo info;
    assert(SDL_GetPathInfo(path, &info) && info.size == 7);
    *rom = (InstRom){.kind = kind, .bytes = fake_rom_bytes, .size = sizeof fake_rom_bytes, .dump = &dump};
    snprintf(rom->message, sizeof rom->message, "unsupported ROM");
    return kind;
}
void inst_rom_free(InstRom *rom) { (void)rom; }
int inst_assets_extract(const InstGame *game, const char *user, const InstRom *rom,
                        InstProgress *progress, char *error, size_t capacity) {
    (void)game;
    (void)user;
    (void)rom;
    (void)progress;
    (void)error;
    (void)capacity;
    ++extracts;
    status = INST_ASSETS_OK;
    return 0;
}
bool SDL_ShowSimpleMessageBox(SDL_MessageBoxFlags flags, const char *title, const char *message,
                              SDL_Window *window) {
    (void)flags;
    (void)title;
    (void)window;
    assert(message[0]);
    ++messages;
    return true;
}
void SDL_ShowOpenFileDialog(SDL_DialogFileCallback cb, void *user, SDL_Window *window,
                            const SDL_DialogFileFilter *filters, int count, const char *location,
                            bool many) {
    (void)user;
    (void)window;
    (void)filters;
    (void)count;
    (void)location;
    (void)many;
    callback = cb;
}

int main(int argc, char **argv) {
    assert(argc == 2);
    const char *storage = argv[1];
    char input[INST_PATH], temporary[INST_PATH], save_file[INST_PATH];
    snprintf(input, sizeof input, "%s/input.zip", storage);
    snprintf(temporary, sizeof temporary, "%s/user/picked.tmp", storage);
    snprintf(save_file, sizeof save_file, "%s/user/save.sav", storage);
    assert(SDL_SaveFile(input, "fixture", 7));
    InstGame game = {0};
    RomPick pick;
    status = INST_ASSETS_MISSING;
    detect_existing = false;
    assert(RomPick_Init(&pick, &game, storage) && pick.state == ROM_PICK_NONE && !pick.existing_install);
    assert(SDL_SaveFile(save_file, "keep", 4));
    assert(RomPick_Open(&pick, NULL));
    assert(!RomPick_Open(&pick, NULL));
    const char *selection[] = {input, NULL};
    callback(NULL, selection, 0);
    RomPick_Poll(&pick, &game);
    assert(pick.state == ROM_PICK_READY && extracts == 1 && pick.has_icon && icons_written >= 1 &&
           strstr(pick.path, "/base/rom.z64"));
    SDL_PathInfo info;
    assert(!SDL_GetPathInfo(temporary, &info));

    /* Existing install detected and upgraded in place while preserving saves. */
    detect_existing = true;
    assert(RomPick_Init(&pick, &game, storage) && pick.state == ROM_PICK_READY &&
           pick.existing_install && pick.has_icon);
    assert(!RomPick_Open(&pick, NULL) && messages == 1);
    assert(RomPick_Upgrade(&pick, NULL) && pick.state == ROM_PICK_WAITING);
    callback(NULL, selection, 0);
    RomPick_Poll(&pick, &game);
    assert(pick.state == ROM_PICK_READY && pick.upgraded_in_place && extracts == 2);
    assert(SDL_GetPathInfo(save_file, &info) && info.size == 4);

    status = INST_ASSETS_DAMAGED;
    assert(RomPick_Init(&pick, &game, storage) && pick.state == ROM_PICK_NONE && pick.existing_install);
    assert(strstr(pick.message, "damaged"));
    assert(RomPick_Open(&pick, NULL));
    const char *cancel[] = {NULL};
    callback(NULL, cancel, 0);
    RomPick_Poll(&pick, &game);
    assert(pick.state == ROM_PICK_NONE && extracts == 2);
    assert(RomPick_Open(&pick, NULL));
    kind = INST_ROM_BAD_DUMP;
    callback(NULL, selection, 0);
    RomPick_Poll(&pick, &game);
    assert(pick.state == ROM_PICK_REJECTED && extracts == 2);
    assert(!SDL_GetPathInfo(temporary, &info));
    kind = INST_ROM_SUPPORTED;
    assert(RomPick_Open(&pick, NULL));
    callback(NULL, selection, 0);
    RomPick_Poll(&pick, &game);
    assert(pick.state == ROM_PICK_READY && pick.upgraded_in_place && extracts == 3);
    status = INST_ASSETS_NEWER;
    assert(!RomPick_Init(&pick, &game, storage));
    puts("rom_pick_test OK: first run, sprite 507 icon, in-place upgrade, damage, cancel, reject, restore, newer");
    return 0;
}
