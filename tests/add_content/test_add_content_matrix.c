/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Every edition of Rage Wars with every set of Turok packs. A player adds the ROMs while the game runs, and a reload plays
 * them with no restart. Every other release, a bad dump and a file that is gone are told as what they are and install nothing.
 * usage: test_add_content_matrix FIXTURES WORK_DIR
 *
 * The installer, the packs and the audit are the real ones. A made ROM holds the header of a real one, and its digest is turned into
 * the one that the game knows. The library that makes the packs of other games writes a small one.
 */
#include <stdio.h>

#include "assets/pack_additive.h"
#include "assets/pack_plugin.h"
#include "content_disk.h"
#include "moa_example_mods.h"
#include "packaging/native/inst_content.h"
#include "packaging/native/inst_inbox.h"
#include "packaging/native/inst_packs.h"
#include "packaging/native/tests/pack_made.h"

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

enum { TUROKS = 3, SETS = 1 << TUROKS, SMALL = 4096, CART_AT = 0x3b, CART = 4, REVISION_AT = 0x3f, MADE_MOST = 16 };

/** A Turok pack and two releases that it is made from. */
typedef struct {
    const char *id, *carts[2];
    size_t pack;
} Turok;
static const Turok k_turoks[TUROKS] = {
    {"turok1", {"NTUE", "NTUD"}, INST_PACK_TUROK1}, {"turok2", {"NT2E", "NT2P"}, INST_PACK_TUROK2}, {"turok3", {"NTKE", "NTKP"}, INST_PACK_TUROK3}};

static InstContent *s_content;
static MoTechInstaller *s_installer;

static bool in_set(unsigned set, size_t turok) {
    return (set >> turok & 1u) != 0;
}

/* ---- made ROMs ---- */

/** The digests of the made ROMs, and the ones that stand for them. */
static struct {
    MoTechDigest made, real;
} s_known[MADE_MOST];
static size_t s_known_count;

void real_digest_end(MoTechDigestStream *stream, MoTechDigest *out) __asm__("__real_motech_pack_digest_end");
void stub_digest_end(MoTechDigestStream *stream, MoTechDigest *out) __asm__("__wrap_motech_pack_digest_end");

void stub_digest_end(MoTechDigestStream *stream, MoTechDigest *out) {
    real_digest_end(stream, out);
    for (size_t i = 0; i < s_known_count; ++i) {
        if (motech_pack_digest_equal(out, &s_known[i].made)) {
            *out = s_known[i].real;
            return;
        }
    }
}

/** The byte orders of a dump, each by what turns the place of a byte within its word. */
typedef enum { ORDER_BIG = 0, ORDER_HALF = 1, ORDER_LITTLE = 3 } Order;

/** Makes the image of a cartridge. fill makes two dumps of one cartridge differ. */
static uint8_t *image_of(const char *cart, uint8_t revision, uint8_t fill, size_t size) {
    static const uint8_t head[] = {0x80, 0x37, 0x12, 0x40};
    uint8_t *image = malloc(size);
    Test_Check(image != nullptr, "the memory of a ROM");
    memset(image, fill, size);
    memcpy(image, head, sizeof head);
    memcpy(image + CART_AT, cart, CART);
    image[REVISION_AT] = revision;
    return image;
}

/** Writes an image to the ROM folder in a byte order. */
static const char *put_rom(const char *name, const uint8_t *image, size_t size, Order order) {
    char rel[64];
    Test_Text(rel, sizeof rel, "roms/%s", name);
    uint8_t *file = malloc(size);
    Test_Check(file != nullptr, "the memory of a file");
    for (size_t i = 0; i < size; ++i)
        file[i ^ (size_t)order] = image[i];
    const char *path = under(rel);
    put(path, file, size);
    free(file);
    return path;
}

/** The edition of a pack, or its first one for a null id. */
static const MoTechInstallerEdition *edition_of(const char *pack, const char *id) {
    const MoTechInstallerConfig *config = inst_content_config(s_content);
    for (size_t i = 0; i < config->edition_count; ++i) {
        const MoTechInstallEdition *edition = &config->editions[i].edition;
        if (!strcmp(edition->pack, pack) && (!id || !strcmp(edition->id, id)))
            return &config->editions[i];
    }
    Test_Check(false, "the game lists the edition");
    return nullptr;
}

/** Has an image read as the good dump of an edition. */
static void know(const uint8_t *image, size_t size, const MoTechInstallerEdition *edition) {
    MoTechDigest made;
    Test_Check(s_known_count < MADE_MOST, "room for a made ROM");
    motech_pack_sha256(image, size, &made);
    s_known[s_known_count].made = made;
    s_known[s_known_count++].real = edition->edition.parts[0].digest;
}

/* ---- the library of the other games ---- */

MoaModsStatus stub_moa_mods_install(const MoaModsFolders *folders, MoaModsScan *scan, MoaModsProgressFn progress, void *context)
    __asm__("__wrap_moa_mods_install");
MoaModsStatus real_moa_mods_identify(const char *path, MoaModsRom *out) __asm__("__real_moa_mods_identify");
MoaModsStatus stub_moa_mods_identify(const char *path, MoaModsRom *out) __asm__("__wrap_moa_mods_identify");

/** A made ROM of add_set is a good dump, which the real library calls a damaged one. Its name starts with the pack. */
MoaModsStatus stub_moa_mods_identify(const char *path, MoaModsRom *out) {
    const MoaModsStatus answer = real_moa_mods_identify(path, out);
    const char *name = strrchr(path, '/') + 1;
    for (size_t i = 0; answer == MOA_MODS_DAMAGED && i < TUROKS; ++i) {
        if (strncmp(name, k_turoks[i].id, strlen(k_turoks[i].id)) == 0) {
            out->message[0] = '\0';
            return MOA_MODS_OK;
        }
    }
    return answer;
}

/** Tells whether the serial of a pack names a cartridge that the pack is made from. */
static bool serial_fits(const MoaModsRom *rom) {
    for (size_t i = 0; i < TUROKS; ++i)
        if (!strcmp(k_turoks[i].id, rom->id))
            return !strncmp(rom->serial, "NUS-", 4) && !strncmp(rom->serial + 4, k_turoks[i].carts[0], CART);
    return false;
}

/** Writes a pack with no characters. */
MoaModsStatus stub_moa_mods_install(const MoaModsFolders *folders, MoaModsScan *scan, MoaModsProgressFn progress, void *context) {
    MoaModsRom *rom = &scan->roms[0];
    (void)progress, (void)context;
    Test_Check(scan->count == 1 && serial_fits(rom), "the ROM of the pack is asked for");
    char folder[INST_PATH], path[128], text[512], err[256] = "";
    Test_Text(folder, sizeof folder, "%s/packs", folders->user);
    Test_Check(motech_fs_mkdirs(motech_fs_host(), folder) == MOTECH_OK, "the folder of the packs");
    Test_Text(rom->pack_path, sizeof rom->pack_path, "%s/%s.rompack", folder, rom->id);
    InstZipWriter *writer = inst_zip_writer_create(rom->pack_path, err, sizeof err);
    Test_Check(writer != nullptr, err);
    Test_Text(path, sizeof path, "data/%s/pack.json", rom->id);
    Test_Text(text, sizeof text,
              "{\"schema\":\"motech.pack/1\",\"id\":\"%s\",\"kind\":\"rompack\",\"title\":\"Made\","
              "\"content\":{\"characters\":[],\"arenas\":[],\"weapons\":[],\"ammo_pools\":[]}}",
              rom->id);
    Test_Check(!inst_zip_writer_add(writer, path, text, strlen(text)), path);
    Test_Text(text, sizeof text, "{\"files\":{\"%s\":{}}}", path);
    Test_Text(path, sizeof path, "data/%s/extract-manifest.json", rom->id);
    Test_Check(!inst_zip_writer_add(writer, path, text, strlen(text)), path);
    Test_Check(!inst_zip_writer_finish(writer, err, sizeof err), err);
    return MOA_MODS_OK;
}

/* ---- the installer, with keys alone ---- */

static void open_installer(void) {
    static char roms[INST_PATH];
    static MoTechInstallerPlace place;
    Test_Text(roms, sizeof roms, "%s", under("roms"));
    place = (MoTechInstallerPlace){.title = "ROM folder", .path = roms};
    const InstContentSetup setup = {.game = &inst_game, .user = disk_user, .places = &place, .place_count = 1};
    s_content = inst_content_open(&setup);
    Test_Check(s_content && motech_installer_create(inst_content_config(s_content), &s_installer) == MOTECH_OK, "the installer opens");
}

static void close_installer(void) {
    motech_installer_destroy(s_installer);
    inst_content_close(s_content);
    s_installer = nullptr;
    s_content = nullptr;
    s_known_count = 0;
}

static void mark(const char *path) {
    Test_Check(motech_installer_mark(s_installer, path) == MOTECH_OK, path);
}

/** Has the marked files read, or installs the chosen ones. */
static void press(MoTechInstallerPhase phase) {
    press_first_button(s_installer);
    finish(s_installer);
    Test_Check(motech_installer_phase(s_installer) == phase, "the work ends where it should");
}

static MoTechInstallerRom file_at(size_t index) {
    MoTechInstallerRom out = {0};
    Test_Check(motech_installer_rom(s_installer, index, &out) == MOTECH_OK, "a marked file");
    return out;
}

static void expect(size_t index, MoTechRomState state, const char *what) {
    const MoTechInstallerRom file = file_at(index);
    if (file.state != state)
        (void)fprintf(stderr, "%s is %d and not %d (%s)\n", file.path, (int)file.state, (int)state, file.reason);
    Test_Check(file.state == state, what);
}

/** Checks the first region of each game. The second one is a repeat. */
static void expect_regions(MoTechRomState state, const char *what) {
    for (size_t i = 0; i < motech_installer_rom_count(s_installer); ++i)
        expect(i, i % 2u == 0 ? state : MOTECH_ROM_REPEAT, i % 2u == 0 ? what : "another region is the same game");
}

/** Adds a set of Turok ROMs in one go, each in another byte order and with a second region of the same game, which adds nothing. */
static void add_set(unsigned set) {
    static const Order orders[TUROKS] = {ORDER_HALF, ORDER_LITTLE, ORDER_BIG};
    size_t marked = 0;
    open_installer();
    for (size_t i = 0; i < TUROKS; ++i) {
        if (!in_set(set, i))
            continue;
        for (size_t region = 0; region < COUNT(k_turoks[i].carts); ++region) {
            char name[32];
            Test_Text(name, sizeof name, "%s-%zu", k_turoks[i].id, region);
            uint8_t *image = image_of(k_turoks[i].carts[region], 0, 1, SMALL);
            mark(put_rom(name, image, SMALL, orders[i]));
            free(image);
        }
        ++marked;
    }
    if (marked) {
        press(MOTECH_INSTALLER_REVIEW);
        expect_regions(MOTECH_ROM_NEW, "the ROM is known and its pack is new");
        press(MOTECH_INSTALLER_REPORT);
        expect_regions(MOTECH_ROM_ADDED, "the pack is added");
    }
    Test_Check(motech_installer_totals(s_installer).added == marked, "every ROM of the set gave its pack");
    close_installer();
}

/* ---- the packs that play ---- */

/** Checks that the packs of a set play, and no other. */
static void plays(const MoTechVfs *vfs, unsigned set) {
    size_t wanted = 0;
    for (size_t i = 0; i < TUROKS; ++i) {
        char path[64];
        Test_Text(path, sizeof path, "data/%s/pack.json", k_turoks[i].id);
        Test_Check(motech_vfs_exists(vfs, path) == in_set(set, i), k_turoks[i].id);
        wanted += in_set(set, i) ? 1u : 0u;
    }
    Test_Check(Pack_AdditiveCount() == wanted, "the packs of the set play and no other");
}

/** What the start of the game says about the packs on the disk. */
static MoTechPackVerdict start(unsigned set) {
    const InstPackImporter importer = inst_ragewars_importer(&inst_game);
    InstPacks packs = {.game = &inst_game, .importer = &importer, .user = disk_user, .mod = ""};
    MoTechPackResult results[INST_PACKS_COUNT];
    Test_Check(inst_packs_look(&packs, results) == MOTECH_OK, "the packs are looked at");
    for (size_t i = 0; i < TUROKS; ++i)
        Test_Check(results[k_turoks[i].pack].state == (in_set(set, i) ? MOTECH_PACK_READY : MOTECH_PACK_ABSENT), k_turoks[i].id);
    return inst_packs_verdict(&packs, results);
}

/** Installs the pack of an edition of Rage Wars, as the first start does. */
static void put_rage_wars(const char *edition) {
    char version[64];
    Test_Text(version, sizeof version, "ragewars-%s-recipe-%u", edition, inst_assets_recipe_number(edition));
    pack_made(disk_user, edition, version, nullptr, nullptr, 0);
}

static void mount(MoTechVfs *vfs) {
    Test_Check(vfs && Pack_MountGame(vfs, disk_user, inst_game.game_id, nullptr) == MOTECH_OK, "the game mounts its packs");
}

static void reload(MoTechVfs *vfs) {
    Test_Check(Pack_Reload(vfs, disk_user, inst_game.game_id, nullptr) == MOTECH_OK, "the packs are loaded with no restart");
}

static void new_user(const char *work, const char *name, unsigned set) {
    char user[INST_PATH];
    (void)fprintf(stderr, "content matrix: %s, set %u\n", name, set);
    Test_Text(user, sizeof user, "%s/%s-%u", work, name, set);
    disk_start(user);
}

/** One row: the edition plays, the set is added and plays after a reload of the same mount, and the next start finds it all. */
static void row(const char *work, const char *edition, unsigned set) {
    char editions[2][64] = {"", ""};
    new_user(work, edition, set);
    put_rage_wars(edition);
    MoTechVfs *vfs = motech_vfs_create();
    mount(vfs);
    plays(vfs, 0);
    add_set(set);
    plays(vfs, 0);
    reload(vfs);
    plays(vfs, set);
    Test_Check(Pack_MountedEditions(vfs, editions, 2) == 1 && !strcmp(editions[0], edition), "the edition is the same one");
    Pack_Unmount(vfs);
    Test_Check(start(set) == MOTECH_PACK_BOOT, "the next start boots");
    mount(vfs);
    plays(vfs, set);
    Pack_Unmount(vfs);
    motech_vfs_destroy(vfs);
}

/** Turok packs alone are no game: the start asks for the ROM of Rage Wars, whatever else is there. */
static void turok_alone(const char *work, unsigned set) {
    new_user(work, "alone", set);
    add_set(set);
    Test_Check(start(set) == MOTECH_PACK_FIRST_START, "the start asks for the ROM of Rage Wars");
    MoTechVfs *vfs = motech_vfs_create();
    Test_Check(vfs && Pack_MountGame(vfs, disk_user, inst_game.game_id, nullptr) == MOTECH_ERR_NOT_FOUND, "and nothing plays");
    motech_vfs_destroy(vfs);
}

/** One pack after the other, each playing before the next is added. */
static void one_by_one(const char *work) {
    new_user(work, "one-by-one", SETS - 1);
    put_rage_wars("us-rev1");
    MoTechVfs *vfs = motech_vfs_create();
    mount(vfs);
    for (unsigned i = 0; i < TUROKS; ++i) {
        add_set(1u << i);
        reload(vfs);
        plays(vfs, (2u << i) - 1u);
    }
    Pack_Unmount(vfs);
    motech_vfs_destroy(vfs);
}

/* ---- releases and bad files ---- */

/** The ROM of each edition of Rage Wars is known as that edition. */
static void regions_of_rage_wars(const char *work) {
    enum { EDITIONS = 5 }; /* USA 1.1, USA 1.0, Europe, Europe with more languages and Germany */
    new_user(work, "regions", 0);
    open_installer();
    for (size_t i = 0; i < EDITIONS; ++i) {
        const InstDump *dump = &inst_game.dumps[i];
        uint8_t *image = image_of(dump->cart, (uint8_t)dump->revision, 1, dump->size);
        know(image, dump->size, edition_of(inst_game.game_id, dump->id));
        mark(put_rom(dump->id, image, dump->size, ORDER_BIG));
        free(image);
    }
    press(MOTECH_INSTALLER_REVIEW);
    for (size_t i = 0; i < EDITIONS; ++i) {
        const MoTechInstallerRom file = file_at(i);
        expect(i, MOTECH_ROM_NEW, inst_game.dumps[i].label);
        Test_Check(file.chosen && file.edition && !strcmp(file.edition->edition.id, inst_game.dumps[i].id), inst_game.dumps[i].label);
    }
    close_installer();
}

/** Releases that no pack is made from, and files that are no good dump. None is chosen and none installs. */
static void refused(const char *work) {
    static const char k_release[] = "this release is not supported", k_dump[] = "no good dump of this cartridge";
    static const struct {
        const char *what, *cart;
        MoTechRomState state;
        const char *reason;
    } rows[] = {
        {"Rage Wars, Japan", "NRWJ", MOTECH_ROM_UNKNOWN, k_release}, {"a bad Turok 1, USA", "NTUE", MOTECH_ROM_DAMAGED, k_dump},
        {"Turok 1, Japan", "NTUJ", MOTECH_ROM_UNKNOWN, k_release},   {"a bad Turok 2, USA", "NT2E", MOTECH_ROM_DAMAGED, k_dump},
        {"a bad Turok 2, Europe", "NT2P", MOTECH_ROM_DAMAGED, k_dump}, {"Turok 2, Japan", "NT2J", MOTECH_ROM_UNKNOWN, k_release},
        {"a bad Turok 3, USA", "NTKE", MOTECH_ROM_DAMAGED, k_dump},  {"Turok 3, Japan", "NTKJ", MOTECH_ROM_UNKNOWN, k_release},
        {"a bad Rage Wars", "NRWE", MOTECH_ROM_DAMAGED, k_dump},     {"a bad Turok 1", "NTUP", MOTECH_ROM_DAMAGED, k_dump},
        {"a bad Turok 2", "NT2X", MOTECH_ROM_DAMAGED, k_dump},       {"a bad Turok 3", "NTKP", MOTECH_ROM_DAMAGED, k_dump},
        {"another game", "NXXE", MOTECH_ROM_UNKNOWN, ""},
    };
    enum { ROWS = COUNT(rows), EMPTY = ROWS, GONE, TEXT, FILES };
    new_user(work, "refused", 0);
    put_rage_wars("us-rev1");
    open_installer();
    for (size_t i = 0; i < ROWS; ++i) {
        uint8_t *image = image_of(rows[i].cart, 0, (uint8_t)(i + 2u), SMALL);
        mark(put_rom(rows[i].cart, image, SMALL, ORDER_BIG));
        free(image);
    }
    put(under("roms/empty"), "", 0);
    put(under("roms/text"), "no ROM", 6);
    mark(under("roms/empty"));
    mark(under("roms/gone"));
    mark(under("roms/text"));
    press(MOTECH_INSTALLER_REVIEW);
    for (size_t i = 0; i < ROWS; ++i) {
        expect(i, rows[i].state, rows[i].what);
        Test_Check(!strcmp(file_at(i).reason, rows[i].reason), rows[i].what);
    }
    expect(EMPTY, MOTECH_ROM_DAMAGED, "an empty file is damaged");
    expect(GONE, MOTECH_ROM_UNREADABLE, "a file that is gone cannot be read");
    expect(TEXT, MOTECH_ROM_UNKNOWN, "a text is no ROM");
    Test_Check(motech_installer_rom_count(s_installer) == FILES, "every file is listed");
    for (size_t i = 0; i < FILES; ++i)
        Test_Check(!file_at(i).chosen, "none is chosen");
    close_installer();
    Test_Check(start(0) == MOTECH_PACK_BOOT, "the game boots as before");
}

int main(int argc, char **argv) {
    static const char *const editions[] = {"us-rev1", "us", "eu", "eu-x", "de"};
    Test_Check(argc == 3, "usage: test_add_content_matrix FIXTURES WORK_DIR");
    for (unsigned set = 0; set < SETS; ++set) {
        for (size_t i = 0; i < COUNT(editions); ++i)
            row(argv[2], editions[i], set);
        turok_alone(argv[2], set);
    }
    one_by_one(argv[2]);
    regions_of_rage_wars(argv[2]);
    refused(argv[2]);
    (void)printf("content matrix: %zu editions by %d sets of packs\n", COUNT(editions), (int)SETS);
    return 0;
}
