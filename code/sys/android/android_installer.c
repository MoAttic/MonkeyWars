/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "android_installer.h"
#include "packaging/native/inst_icon.h"
#include "packaging/native/inst_sprite.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void set_error(char *err, size_t err_size, const char *msg) {
    if (err && err_size > 0)
        (void)snprintf(err, err_size, "%s", msg ? msg : "installer error");
}

static bool rom_has_pack_support(const InstRom *rom) {
    return rom && (rom->kind == INST_ROM_SUPPORTED || rom->kind == INST_ROM_UNSUPPORTED) &&
           rom->dump && inst_ragewars_pack_supported(rom->dump);
}

static void append_csv(char *buf, size_t cap, const char *item) {
    if (!buf || cap == 0 || !item || !item[0])
        return;
    size_t cur = strlen(buf);
    if (cur > 0) {
        if (cur + 2 >= cap)
            return;
        buf[cur++] = ',';
        buf[cur++] = ' ';
        buf[cur] = '\0';
    }
    (void)snprintf(buf + cur, cap - cur, "%s", item);
}

bool AndroidInstaller_InspectRom(const InstGame *game, const char *rom_path,
                                 AndroidInstallerRomInfo *out, char *err, size_t err_size) {
    if (!game || !rom_path || !rom_path[0]) {
        set_error(err, err_size, "ROM path is missing.");
        return false;
    }
    if (out)
        memset(out, 0, sizeof *out);

    InstRom rom = {0};
    const InstRomClass kind = inst_rom_load(&rom, game, rom_path);
    if (!rom_has_pack_support(&rom)) {
        if (err && err_size > 0) {
            (void)snprintf(err, err_size, "%s",
                           (kind == INST_ROM_SUPPORTED || kind == INST_ROM_UNSUPPORTED)
                               ? "This ROM revision is not supported for pack extraction."
                               : (rom.message[0] ? rom.message : "Not a supported Rage Wars ROM."));
        }
        inst_rom_free(&rom);
        return false;
    }
    if (out) {
        (void)snprintf(out->id, sizeof out->id, "%s", rom.dump->id);
        (void)snprintf(out->label, sizeof out->label, "%s", rom.dump->label);
        (void)snprintf(out->sha256, sizeof out->sha256, "%s", rom.sha256);
    }
    inst_rom_free(&rom);
    return true;
}

bool AndroidInstaller_PrepareStage(const InstGame *game, const char *const *rom_paths,
                                   size_t rom_count, const char *stage_dir, AndroidInstallerResult *out,
                                   char *err, size_t err_size) {
    if (!game || !rom_paths || rom_count == 0 || !stage_dir || !stage_dir[0]) {
        set_error(err, err_size, "Select at least one valid Rage Wars ROM file.");
        return false;
    }
    if (rom_count > INST_LAYOUT_LIMIT) {
        set_error(err, err_size, "Too many ROM files selected at once.");
        return false;
    }
    if (out)
        memset(out, 0, sizeof *out);

    InstRom *roms = calloc(rom_count, sizeof *roms);
    if (!roms) {
        set_error(err, err_size, "Out of memory while preparing ROMs.");
        return false;
    }

    const InstDump *added[INST_LAYOUT_LIMIT];
    size_t added_count = 0;
    bool ok = true;

    for (size_t i = 0; i < rom_count; ++i) {
        if (!rom_paths[i] || !rom_paths[i][0]) {
            set_error(err, err_size, "An empty ROM path was provided.");
            ok = false;
            break;
        }
        const InstRomClass kind = inst_rom_load(&roms[i], game, rom_paths[i]);
        if (!rom_has_pack_support(&roms[i])) {
            if (err && err_size > 0) {
                (void)snprintf(err, err_size, "ROM #%zu rejected: %s", i + 1,
                               (kind == INST_ROM_SUPPORTED || kind == INST_ROM_UNSUPPORTED)
                                   ? "Unsupported ROM revision."
                                   : (roms[i].message[0] ? roms[i].message
                                                         : "Not a valid Rage Wars ROM."));
            }
            ok = false;
            break;
        }
        bool seen = false;
        for (size_t k = 0; k < added_count; ++k) {
            if (added[k] == roms[i].dump)
                seen = true;
        }
        if (!seen)
            added[added_count++] = roms[i].dump;
    }

    if (ok) {
        InstLayoutResult laid = {0};
        char layout_err[512] = "";
        if (inst_layout_apply(game, stage_dir, added, added_count, roms, rom_count, NULL, NULL,
                              &laid, layout_err, sizeof layout_err) != 0) {
            set_error(err, err_size,
                      layout_err[0] ? layout_err : "Could not extract game packs from selected ROMs.");
            ok = false;
        } else {
            const InstDump *verified[INST_LAYOUT_LIMIT];
            size_t verified_count = 0;
            if (inst_layout_read(game, stage_dir, verified, INST_LAYOUT_LIMIT, &verified_count) != 0 ||
                verified_count != added_count) {
                set_error(err, err_size, "Extracted pack layout verification failed.");
                ok = false;
            } else {
                for (size_t i = 0; i < verified_count; ++i) {
                    InstPack *pack = inst_layout_open(game, stage_dir, verified[i]);
                    if (!pack) {
                        set_error(err, err_size, "Extracted pack manifest checksum verification failed.");
                        ok = false;
                        break;
                    }
                    inst_pack_close(pack);
                }
            }
            if (ok && out) {
                out->dump_count = verified_count;
                for (size_t i = 0; i < verified_count; ++i) {
                    append_csv(out->ids_csv, sizeof out->ids_csv, verified[i]->id);
                    append_csv(out->labels_csv, sizeof out->labels_csv, verified[i]->label);
                }
            }
        }
    }

    for (size_t i = 0; i < rom_count; ++i)
        inst_rom_free(&roms[i]);
    free(roms);
    return ok;
}

bool AndroidInstaller_IconPng(const InstGame *game, const char *const *rom_paths, size_t rom_count,
                              unsigned char **png, size_t *png_size) {
    *png = NULL;
    *png_size = 0;
    for (size_t i = 0; i < rom_count && !*png; ++i) {
        InstRom rom = {0};
        (void)inst_rom_load(&rom, game, rom_paths[i]);
        int w = 0, h = 0;
        uint8_t *face = rom_has_pack_support(&rom)
                            ? inst_sprite_decode(rom.bytes, rom.size, INST_SPRITE_FRAG_TAG_MONKEY, 0, &w, &h)
                            : NULL;
        inst_rom_free(&rom);
        uint8_t *square = face ? inst_icon_scale_rgba(face, w, h, 256) : NULL;
        free(face);
        if (square)
            *png = inst_icon_encode_png(square, 256, 256, 256 * 4, png_size);
        free(square);
    }
    return *png != NULL;
}
