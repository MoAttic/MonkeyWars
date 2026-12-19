/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "rom_pick.h"
#include "packaging/native/inst_icon.h"
#include "packaging/native/inst_layout.h"
#include "packaging/native/inst_sprite.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SDL_Mutex *lock;
static char pending_uri[2048];
static bool have_pending, pick_failed;

static void SDLCALL picked(void *user, const char *const *files, int filter) {
    (void)user;
    (void)filter;
    SDL_LockMutex(lock);
    if (!files) {
        pick_failed = true;
    } else if (files[0]) {
        (void)snprintf(pending_uri, sizeof(pending_uri), "%s", files[0]);
        have_pending = true;
    } else {
        pick_failed = true; /* cancelled */
    }
    SDL_UnlockMutex(lock);
}

static void set_message(RomPick *pick, const char *text) {
    (void)snprintf(pick->message, sizeof(pick->message), "%s", text);
    SDL_Log("rom: %s", pick->message);
}

static void refresh_icon_state(RomPick *pick) {
    SDL_PathInfo info;
    pick->has_icon = pick->icon_path[0] && SDL_GetPathInfo(pick->icon_path, &info) &&
                     info.type == SDL_PATHTYPE_FILE && info.size > 0;
}

static void extract_monkey_icon(RomPick *pick, const InstRom *rom) {
    if (!rom || !rom->bytes || !rom->size)
        return;
    int w = 0, h = 0;
    uint8_t *rgba = inst_sprite_decode(rom->bytes, rom->size, INST_SPRITE_FRAG_TAG_MONKEY, 0, &w, &h);
    if (!rgba)
        return;
    if (inst_icon_write_scaled_png(pick->icon_path, rgba, w, h, 256))
        pick->has_icon = true;
    char pak_icon[INST_PATH];
    if (snprintf(pak_icon, sizeof pak_icon, "%s/packs/icon.png", pick->user) < (int)sizeof pak_icon) {
        char packs_dir[INST_PATH];
        if (snprintf(packs_dir, sizeof packs_dir, "%s/packs", pick->user) < (int)sizeof packs_dir &&
            SDL_CreateDirectory(packs_dir))
            (void)inst_icon_write_scaled_png(pak_icon, rgba, w, h, 256);
    }
    free(rgba);
}

bool RomPick_Init(RomPick *pick, const InstGame *game, const char *storage) {
    *pick = (RomPick){0};
    if (!lock)
        lock = SDL_CreateMutex();
    if (!lock || snprintf(pick->user, sizeof(pick->user), "%s/user", storage) >= (int)sizeof(pick->user) ||
        inst_user_prepare(pick->user) ||
        snprintf(pick->path, sizeof(pick->path), "%s/base/rom.z64", pick->user) >= (int)sizeof(pick->path) ||
        snprintf(pick->icon_path, sizeof(pick->icon_path), "%s/monkeywars.png", pick->user) >=
            (int)sizeof(pick->icon_path))
        return false;

    /* An earlier install holds cartridge packs, or the single-ROM base tree. */
    char manifest[INST_PATH];
    pick->existing_install =
        inst_layout_exists(pick->user) ||
        (snprintf(manifest, sizeof manifest, "%s/base/" INST_PACK_FILE, pick->user) < (int)sizeof manifest &&
         SDL_GetPathInfo(manifest, NULL));
    refresh_icon_state(pick);

    InstAssets assets;
    if (inst_assets_check(&assets, game, pick->user, NULL) == INST_ASSETS_OK) {
        pick->state = ROM_PICK_READY;
        pick->kind = INST_ROM_SUPPORTED;
        pick->existing_install = true;
        (void)snprintf(pick->path, sizeof(pick->path), "%s", assets.cart);
        set_message(pick, "verified base pack (saves and settings preserved)");
    } else if (assets.status == INST_ASSETS_NEWER || assets.status == INST_ASSETS_IO) {
        set_message(pick, assets.message);
        return false;
    } else {
        set_message(pick, assets.status == INST_ASSETS_OLDER
                              ? "Your game data was extracted by an older version. Choose your ROM again to extract it fresh while keeping saves and settings."
                          : assets.status == INST_ASSETS_DAMAGED
                              ? "Existing game data is incomplete or damaged. Choose your ROM again to upgrade in place while keeping saves and settings."
                              : "Choose your own Rage Wars ROM (USA v1.1), or a zip containing it. Game data is not included.");
    }
    return true;
}

static bool open_picker_internal(RomPick *pick, SDL_Window *window) {
    (void)SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Choose your ROM", pick->message, window);
    SDL_LockMutex(lock);
    have_pending = pick_failed = false;
    SDL_UnlockMutex(lock);
    pick->state = ROM_PICK_WAITING;
    set_message(pick, "opening the document picker");
    SDL_ShowOpenFileDialog(picked, NULL, window, NULL, 0, NULL, false);
    return true;
}

bool RomPick_Open(RomPick *pick, SDL_Window *window) {
    if (pick->state == ROM_PICK_WAITING || pick->state == ROM_PICK_READY)
        return false;
    return open_picker_internal(pick, window);
}

bool RomPick_Upgrade(RomPick *pick, SDL_Window *window) {
    if (pick->state == ROM_PICK_WAITING)
        return false;
    pick->existing_install = true;
    set_message(pick, "Existing install detected. Choose your ROM to upgrade in place while preserving saves and settings.");
    return open_picker_internal(pick, window);
}

static bool copy_in(const char *uri, const char *destination) {
    SDL_IOStream *in = SDL_IOFromFile(uri, "rb");
    if (!in)
        return false;
    SDL_IOStream *out = SDL_IOFromFile(destination, "wb");
    if (!out) {
        SDL_CloseIO(in);
        return false;
    }
    static unsigned char block[1 << 16];
    size_t total = 0;
    bool ok = true;
    for (;;) {
        size_t got = SDL_ReadIO(in, block, sizeof(block));
        if (!got)
            break;
        total += got;
        if (total > INST_ROM_LIMIT || SDL_WriteIO(out, block, got) != got) {
            ok = false;
            break;
        }
    }
    ok = SDL_CloseIO(out) && ok;
    SDL_CloseIO(in);
    return ok && total > 0;
}

void RomPick_Poll(RomPick *pick, const InstGame *game) {
    if (pick->state != ROM_PICK_WAITING)
        return;
    char uri[sizeof(pending_uri)];
    bool got, failed;
    SDL_LockMutex(lock);
    got = have_pending;
    failed = pick_failed;
    memcpy(uri, pending_uri, sizeof(uri));
    have_pending = pick_failed = false;
    SDL_UnlockMutex(lock);
    if (failed) {
        pick->state = ROM_PICK_NONE;
        set_message(pick, "picker cancelled");
        return;
    }
    if (!got)
        return;
    char temporary[INST_PATH + 16];
    (void)snprintf(temporary, sizeof(temporary), "%s/picked.tmp", pick->user);
    SDL_Log("rom: picked %s", uri);
    if (!copy_in(uri, temporary)) {
        (void)SDL_RemovePath(temporary);
        pick->state = ROM_PICK_REJECTED;
        set_message(pick, "could not read the picked file");
        return;
    }
    InstRom rom = {0};
    pick->kind = inst_rom_load(&rom, game, temporary);
    char error[512] = "";
    if (pick->kind == INST_ROM_SUPPORTED &&
        inst_assets_extract(game, pick->user, &rom, NULL, error, sizeof(error)) == 0) {
        extract_monkey_icon(pick, &rom);
        InstAssets assets;
        if (inst_assets_check(&assets, game, pick->user, NULL) == INST_ASSETS_OK) {
            pick->state = ROM_PICK_READY;
            if (pick->existing_install)
                pick->upgraded_in_place = true;
            pick->existing_install = true;
            (void)snprintf(pick->path, sizeof(pick->path), "%s", assets.cart);
            (void)snprintf(pick->message, sizeof(pick->message), "ROM %s sha256 %s installed in base",
                           rom.dump ? rom.dump->id : "?", rom.sha256);
            SDL_Log("rom: %s", pick->message);
        } else {
            pick->state = ROM_PICK_REJECTED;
            set_message(pick, assets.message);
        }
    } else {
        pick->state = ROM_PICK_REJECTED;
        set_message(pick, error[0] ? error : rom.message);
    }
    (void)SDL_RemovePath(temporary);
    inst_rom_free(&rom);
}
