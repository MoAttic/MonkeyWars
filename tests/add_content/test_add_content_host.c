/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What the game gives the content installer (inst_content.h), driven by the real installer of MoTech over a user folder on the
 * disk: every byte order of a ROM, what a file is called, editions that add to one pack, a cancel and a full disk, and the packs that
 * the start records. No ROM is ever changed. usage: test_add_content_host FIXTURES WORK_DIR
 */
#include <errno.h>
#include <threads.h>

#include "content_disk.h"
#include "moa_example_mods.h"
#include "packaging/native/inst_content.h"
#include "packaging/native/inst_packs.h"
#include "packaging/native/inst_zip.h"
#include "packaging/native/tests/pack_made.h"
#include "qcommon/com_note.h"

static const char *s_fixtures;
static InstContent *s_content;
static MoTechInstaller *s_installer;

/* ---- the library of the other games ---- */

typedef enum { MOD_MADE, MOD_WAITS, MOD_FULL } ModAnswer;
static ModAnswer s_mod;

MoaModsStatus stub_moa_mods_install(const MoaModsFolders *folders, MoaModsScan *scan, MoaModsProgressFn progress, void *context)
    __asm__("__wrap_moa_mods_install");

MoaModsStatus real_moa_mods_identify(const char *path, MoaModsRom *out) __asm__("__real_moa_mods_identify");
MoaModsStatus stub_moa_mods_identify(const char *path, MoaModsRom *out) __asm__("__wrap_moa_mods_identify");

/** Files of these names are images of Turok 1 and San Andreas, whatever they hold. */
MoaModsStatus stub_moa_mods_identify(const char *path, MoaModsRom *out) {
    static const struct {
        const char *name, *id, *serial, *message;
        MoaModsStatus answer;
    } images[] = {{"turok-usa.v64", "turok1", "NUS-NTUE-USA", "", MOA_MODS_OK},
                  {"turok-germany.zip", "turok1", "NUS-NTUD-NOE", "", MOA_MODS_OK},
                  {"andreas.iso", "gtasa", "SLUS-20946", "", MOA_MODS_OK},
                  {"andreas.chd", "gtasa", "SLUS-20946", "", MOA_MODS_OK},
                  {"demo.chd", "turok2", "NUS-NTYE-USA", "a demo, which lacks most of the game", MOA_MODS_UNSUPPORTED},
                  {"cut.iso", "gtasa", "SLUS-20946", "no good dump of this disc", MOA_MODS_DAMAGED}};
    const char *name = strrchr(path, '/') + 1;
    for (size_t i = 0; i < sizeof images / sizeof images[0]; ++i) {
        if (strcmp(images[i].name, name) != 0)
            continue;
        *out = (MoaModsRom){.id = images[i].id, .serial = images[i].serial};
        Test_Text(out->message, sizeof out->message, "%s", images[i].message);
        return images[i].answer;
    }
    return real_moa_mods_identify(path, out);
}

/** Writes a pack where the library does, works until it is stopped, or meets a full disk. */
MoaModsStatus stub_moa_mods_install(const MoaModsFolders *folders, MoaModsScan *scan, MoaModsProgressFn progress, void *context) {
    const MoTechFs *fs = motech_fs_host();
    MoaModsRom *rom = &scan->roms[0];
    const MoaModsProgress at = {.rom = rom, .activity = MOA_MODS_UNPACKING, .file = "a.glb", .done = 1, .total = 2, .fraction = 0.5f};
    char folder[INST_PATH];
    Test_Check(scan->count == 1 && !strcmp(rom->serial, "NUS-NTUE-USA"), "one pack is asked for, by the serial of its image");
    if (s_mod == MOD_WAITS) {
        while (progress(&at, context))
            thrd_yield();
        return MOA_MODS_STOPPED;
    }
    if (s_mod == MOD_FULL) {
        errno = ENOSPC;
        return MOA_MODS_FAILED;
    }
    Test_Check(progress(&at, context), "the work goes on");
    Test_Text(folder, sizeof folder, "%s/packs", folders->user);
    Test_Check((fs->mkdir)(fs->self, folder) == MOTECH_OK, "the folder of the packs");
    Test_Text(rom->pack_path, sizeof rom->pack_path, "%s/made.rompack", folder);
    put(rom->pack_path, "pack", 4);
    return MOA_MODS_OK;
}

/* ---- an installer ---- */

static void open_installer(void) {
    static char roms[INST_PATH];
    static MoTechInstallerPlace place;
    Test_Text(roms, sizeof roms, "%s", under("roms"));
    place = (MoTechInstallerPlace){.title = "ROM folder", .path = roms};
    const InstContentSetup setup = {.game = &inst_game, .user = disk_user, .places = &place, .place_count = 1};
    s_content = inst_content_open(&setup);
    Test_Check(s_content && motech_installer_create(inst_content_config(s_content), &s_installer) == MOTECH_OK, "the config is taken");
}

static void close_installer(void) {
    motech_installer_destroy(s_installer);
    inst_content_close(s_content);
    s_installer = nullptr;
    s_content = nullptr;
}

/** Puts a made ROM into the ROM folder under a name. */
static const char *rom(const char *kind, const char *name) {
    char from[INST_PATH], rel[INST_PATH];
    Test_Text(from, sizeof from, "%s/%s.z64", s_fixtures, kind);
    Test_Text(rel, sizeof rel, "roms/%s", name);
    const char *to = under(rel);
    copy(from, to);
    return to;
}

/** Puts a zip into the ROM folder that holds a made ROM once or twice. */
static const char *zipped(const char *kind, const char *name, int files) {
    char from[INST_PATH], rel[INST_PATH], why[256] = "";
    Test_Text(from, sizeof from, "%s/%s.z64", s_fixtures, kind);
    Test_Text(rel, sizeof rel, "roms/%s", name);
    const char *to = under(rel);
    void *data = nullptr;
    size_t size = 0;
    const MoTechFs *fs = motech_fs_host();
    Test_Check(fs->read(fs->self, from, DISK_READ_MOST, &data, &size) == MOTECH_OK, from);
    InstZipWriter *zip = inst_zip_writer_create(to, why, sizeof why);
    Test_Check(zip != nullptr, why);
    for (int i = 0; i < files; ++i) {
        char entry[32];
        Test_Text(entry, sizeof entry, "rom%d.z64", i);
        Test_Check(!inst_zip_writer_add(zip, entry, data, size), "the ROM is zipped");
    }
    Test_Check(!inst_zip_writer_finish(zip, why, sizeof why), why);
    free(data);
    return to;
}

static void mark(const char *path) {
    Test_Check(motech_installer_mark(s_installer, path) == MOTECH_OK, path);
}

static void check_marked(void) {
    press_first_button(s_installer);
    finish(s_installer);
    Test_Check(motech_installer_phase(s_installer) == MOTECH_INSTALLER_REVIEW, "the files are read");
}

static MoTechInstallerRom read_rom(size_t index) {
    MoTechInstallerRom out = {0};
    Test_Check(motech_installer_rom(s_installer, index, &out) == MOTECH_OK, "a marked file");
    return out;
}

static void expect_state(size_t index, MoTechRomState state, const char *what) {
    const MoTechInstallerRom at = read_rom(index);
    if (at.state != state)
        (void)fprintf(stderr, "%s is %d and not %d (%s)\n", at.path, (int)at.state, (int)state, at.reason);
    Test_Check(at.state == state, what);
}

/* ---- the tests ---- */

static char s_notes[1 << 15];

static void keep_note(const char *line) {
    const size_t used = strlen(s_notes);
    if (used + strlen(line) + 2 < sizeof s_notes)
        Test_Text(s_notes + used, sizeof s_notes - used, "%s\n", line);
}

static void expect_note(const char *line) {
    if (!strstr(s_notes, line))
        (void)fprintf(stderr, "no log line holds \"%s\" in:\n%s", line, s_notes);
    Test_Check(strstr(s_notes, line) != nullptr, line);
}

/** A USA cartridge of Turok 1 to 3 in every revision, with the real library. Its header is made and its other bytes are not those of
 * the release, so the library calls it no good dump. It never calls the release unsupported, as a build did that took Europe alone. */
static void a_usa_turok_is_a_known_release(void) {
    static const struct {
        const char *name, *cart;
        uint8_t revision;
    } carts[] = {{"t1.z64", "NTUE", 0}, {"t1r1.z64", "NTUE", 1}, {"t1r2.z64", "NTUE", 2},
                 {"t2.z64", "NT2E", 0}, {"t2r1.z64", "NT2E", 1}, {"t3.z64", "NTKE", 0}};
    enum { MADE = 1 << 12 };
    s_notes[0] = '\0';
    Com_NoteTo(keep_note);
    open_installer();
    for (size_t i = 0; i < sizeof carts / sizeof carts[0]; ++i) {
        uint8_t image[MADE] = {0x80, 0x37, 0x12, 0x40};
        memcpy(image + 0x3B, carts[i].cart, 4);
        image[0x3F] = carts[i].revision;
        char rel[INST_PATH];
        Test_Text(rel, sizeof rel, "roms/%s", carts[i].name);
        put(under(rel), image, sizeof image);
        mark(under(rel));
    }
    check_marked();
    for (size_t i = 0; i < sizeof carts / sizeof carts[0]; ++i) {
        expect_state(i, MOTECH_ROM_DAMAGED, carts[i].name);
        Test_Check(!strcmp(read_rom(i).reason, "no good dump of this cartridge"), read_rom(i).reason);
    }
    close_installer();
    Com_NoteTo(nullptr);
    expect_note(inst_game.version);
    expect_note(" .iso");
    expect_note("content: t1r2.z64: 4096 bytes, cartridge NTUE revision 2, damaged: no good dump of this cartridge");
    expect_note("content: t3.z64: 4096 bytes, cartridge NTKE revision 0, refused: no good dump of this cartridge");
}

/** A disc of more than 2 GiB is opened with its whole size and read at its far end, also while the library identifies the same file. */
static void a_large_disc_is_read_to_its_end(void) {
    const uint64_t size = (UINT64_C(3) << 30) + 2048;
    static const char tail[] = "END!";
    const char *path = under("roms/large.iso");
    FILE *file = fopen(path, "wb");
    Test_Check(file && !fseeko(file, (off_t)(size - 4), SEEK_SET) && fwrite(tail, 1, 4, file) == 4, "a sparse disc");
    Test_Close(file);
    s_notes[0] = '\0';
    Com_NoteTo(keep_note);
    open_installer();
    const MoTechInstallerHost *host = &inst_content_config(s_content)->host;
    MoTechArchiveSource source = {0};
    char end[4] = {0};
    Test_Check(host->open(host->self, path, &source) == MOTECH_OK && source.size == size, "the whole size");
    Test_Check(source.read(source.self, size - 4, end, 4) == MOTECH_OK && !memcmp(end, tail, 4), "its last bytes");
    host->close(host->self, &source);
    close_installer();
    Com_NoteTo(nullptr);
    expect_note("content: large.iso: 3221227520 bytes, not an image of another game");
    Test_Check(!remove(path), "the disc is removed");
}

/** A zip with one ROM lends the ROM, as the first start takes it. Any other zip stays an archive. */
static void opens_a_zipped_rom(void) {
    static const char *const kinds[] = {"good", "v64"};
    static uint8_t plain[1 << 16], unpacked[1 << 16];
    open_installer();
    const MoTechInstallerHost *host = &inst_content_config(s_content)->host;
    MoTechArchiveSource source = {0};
    Test_Check(host->open(host->self, rom("good", "plain.z64"), &source) == MOTECH_OK, "the plain ROM");
    const uint64_t size = source.size;
    const size_t most = size < sizeof plain ? (size_t)size : sizeof plain;
    Test_Check(source.read(source.self, 0, plain, most) == MOTECH_OK, "its bytes");
    host->close(host->self, &source);
    for (size_t i = 0; i < 2; ++i) {
        Test_Check(host->open(host->self, zipped(kinds[i], "one.zip", 1), &source) == MOTECH_OK, "a zip");
        Test_Check(source.size == size && source.read(source.self, 0, unpacked, most) == MOTECH_OK && !memcmp(plain, unpacked, most),
                   "it lends the ROM inside in one order");
        host->close(host->self, &source);
    }
    close_installer();

    open_installer();
    mark(zipped("good", "two.zip", 2));
    mark(zipped("good", "one.zip", 1));
    check_marked();
    expect_state(0, MOTECH_ROM_ARCHIVE, "a zip of two files is an archive");
    expect_state(1, MOTECH_ROM_NEW, "a zip of one ROM is its edition");
    press_first_button(s_installer);
    finish(s_installer);
    expect_state(1, MOTECH_ROM_ADDED, "and it is installed from the zip");
    close_installer();
}

/** The bytes of a ROM come out in one order, at any place and length. */
static void reads_every_byte_order(void) {
    static const char *const kinds[] = {"good", "v64", INST_ROM_NAME_LE};
    enum { MOST = 1 << 16 };
    static uint8_t whole[3][MOST];
    open_installer();
    const MoTechInstallerHost *host = &inst_content_config(s_content)->host;
    size_t size = 0;
    for (size_t i = 0; i < 3; ++i) {
        MoTechArchiveSource source = {0};
        Test_Check(host->open(host->self, rom(kinds[i], kinds[i]), &source) == MOTECH_OK, kinds[i]);
        size = source.size < MOST ? (size_t)source.size : MOST;
        Test_Check(source.read(source.self, 0, whole[i], size) == MOTECH_OK, "the bytes");
        uint8_t part[5];
        Test_Check(source.read(source.self, 3, part, sizeof part) == MOTECH_OK && !memcmp(part, whole[i] + 3, sizeof part),
                   "a part that starts and ends within a word");
        Test_Check(source.read(source.self, source.size - 1u, part, 2) == MOTECH_ERR_INVALID, "nothing past the end");
        host->close(host->self, &source);
    }
    Test_Check(!memcmp(whole[0], whole[1], size) && !memcmp(whole[0], whole[2], size), "the three files hold one image");
    MoTechArchiveSource none = {0};
    Test_Check(host->open(host->self, under("roms/gone.z64"), &none) != MOTECH_OK, "a file that is gone is refused");
    close_installer();
}

/** Each file is called what it is, and none that cannot be installed is chosen. */
static void names_what_a_file_is(void) {
    open_installer();
    mark(rom("v64", "swapped.v64"));
    mark(rom("good", "copy.z64"));
    mark(rom("other-game", "other.z64"));
    mark(rom("zip", "packed.zip"));
    mark(rom("truncated", "cut.z64"));
    put(under("roms/empty.z64"), "", 0);
    mark(under("roms/empty.z64"));
    check_marked();
    expect_state(0, MOTECH_ROM_NEW, "a ROM in another byte order is known");
    expect_state(1, MOTECH_ROM_REPEAT, "the same image again is a repeat");
    expect_state(2, MOTECH_ROM_UNKNOWN, "the ROM of another game is not known");
    expect_state(3, MOTECH_ROM_REPEAT, "the zip that the first start takes holds the same image");
    expect_state(4, MOTECH_ROM_DAMAGED, "a cartridge of the game that is cut short is damaged");
    expect_state(5, MOTECH_ROM_DAMAGED, "an empty file is damaged");
    Test_Check(read_rom(0).chosen && !read_rom(2).chosen && !read_rom(4).chosen, "only the known one is chosen");
    Test_Check(read_rom(4).reason[0] != '\0', "the damaged one says why");
    close_installer();
}

/** An edition adds its own pack beside the one that is there, and an installed one is skipped. Every ROM stays as it was. */
static void editions_add_to_one_pack(void) {
    const char *good = rom("good", "good.z64"), *alt = rom("alt", "alt.z64");
    const MoTechDigest good_rom = digest_of(good), alt_rom = digest_of(alt);
    open_installer();
    mark(good);
    check_marked();
    expect_state(0, MOTECH_ROM_NEW, "nothing is installed yet");
    press_first_button(s_installer);
    finish(s_installer);
    expect_state(0, MOTECH_ROM_ADDED, "the first edition is installed");
    Test_Check(motech_installer_totals(s_installer).added == 1, "one is added");
    close_installer();
    const char *first = "games/ragewars/fake-good.pk3";
    Test_Check(inst_assets_verify_pk3(&inst_game, under(first), nullptr, nullptr, 0) == INST_ASSETS_OK, "its pack is sound");
    const MoTechDigest first_pack = digest_of(under(first));

    open_installer();
    mark(good);
    mark(alt);
    check_marked();
    expect_state(0, MOTECH_ROM_INSTALLED, "the installed one is known by its digest");
    expect_state(1, MOTECH_ROM_EDITION, "the other one is another edition of the pack");
    Test_Check(!read_rom(0).chosen && read_rom(1).chosen, "the installed one is skipped");
    press_first_button(s_installer);
    finish(s_installer);
    expect_state(1, MOTECH_ROM_ADDED, "the second edition is added");
    close_installer();
    const MoTechDigest kept = digest_of(under(first)), good_after = digest_of(good), alt_after = digest_of(alt);
    Test_Check(there("games/ragewars/fake-alt.pk3") && motech_pack_digest_equal(&kept, &first_pack), "beside the first, which stays");
    Test_Check(motech_pack_digest_equal(&good_rom, &good_after) && motech_pack_digest_equal(&alt_rom, &alt_after),
               "no ROM was changed");
    Test_Check(!there("config/installs/stage/ragewars.fake-alt"), "no stage is left");
}

/** The start records a pack that was there before, once, so it does not show as new. */
static void the_start_records_older_packs(void) {
    const MoTechFs *fs = motech_fs_host();
    Test_Check(fs->remove_all(fs->self, under("config/installs")) == MOTECH_OK, "the packs lose their records");
    open_installer();
    mark(under("roms/good.z64"));
    check_marked();
    expect_state(0, MOTECH_ROM_NEW, "a pack with no record reads as new");
    close_installer();
    Test_Check(inst_content_adopt(&inst_game, disk_user) == 2, "both packs are recorded");
    Test_Check(inst_content_adopt(&inst_game, disk_user) == 0, "and not a second time");
    open_installer();
    mark(under("roms/good.z64"));
    check_marked();
    expect_state(0, MOTECH_ROM_INSTALLED, "and now it is installed");
    close_installer();
}

static MoTechInstallState state_of(const char *id) {
    const InstContentSetup setup = {.game = &inst_game, .user = disk_user};
    InstContent *content = inst_content_open(&setup);
    const MoTechInstallerConfig *config = inst_content_config(content);
    MoTechInstallState state = MOTECH_INSTALL_ABSENT;
    for (size_t i = 0; i < config->edition_count; ++i)
        if (!strcmp(config->editions[i].edition.id, id) && !strcmp(config->editions[i].edition.pack, "ragewars"))
            Test_Check(motech_install_state(&config->store, &config->editions[i].edition, &state) == MOTECH_OK, id);
    inst_content_close(content);
    return state;
}

/** A pack of an older recipe asks for an update, also beside other recorded editions, and is current once the start made it again. */
static void an_older_pack_can_be_updated(void) {
    pack_made(disk_user, "us-rev1", "ragewars-us-rev1-recipe-3", nullptr, nullptr, 0);
    Test_Check(inst_content_adopt(&inst_game, disk_user) == 1 && state_of("us-rev1") == MOTECH_INSTALL_OUTDATED,
               "an older pack is recorded as one");
    Test_Check(inst_content_adopt(&inst_game, disk_user) == 0, "and stays recorded");
    pack_made(disk_user, "us-rev1", PACK_US_REV1, nullptr, nullptr, 0);
    Test_Check(inst_content_adopt(&inst_game, disk_user) == 1 && state_of("us-rev1") == MOTECH_INSTALL_SAME,
               "a pack that the start made again is current");
}

/** The config of an extraction of the first pack of another game, whose ROM is the file at hand. */
static MoTechInstallerJob mod_job(const MoTechArchiveSource *source, const char *stage) {
    const MoTechInstallerConfig *config = inst_content_config(s_content);
    size_t at = 0;
    while (strcmp(config->editions[at].edition.pack, "turok1") != 0)
        ++at;
    return (MoTechInstallerJob){.edition = &config->editions[at], .roms = source, .rom_count = 1, .stage = stage};
}

/** Runs the extraction of another game to its end, or cancels it once it told of its work. */
static int run_mod(ModAnswer answer, bool cancels) {
    const MoTechFs *fs = motech_fs_host();
    const char *stage = under("cache/stage");
    Test_Check(fs->remove_all(fs->self, stage) == MOTECH_OK && (fs->mkdir)(fs->self, stage) == MOTECH_OK, "a stage");
    open_installer();
    const MoTechInstallerHost *host = &inst_content_config(s_content)->host;
    MoTechArchiveSource source = {0};
    put(under("roms/turok-usa.v64"), "an image", 8);
    Test_Check(host->open(host->self, under("roms/turok-usa.v64"), &source) == MOTECH_OK, "a ROM");
    const MoTechInstallerJob job = mod_job(&source, stage);
    void *work = nullptr;
    s_mod = answer;
    Test_Check(host->begin(host->self, &job, &work) == MOTECH_OK, "the work starts");
    MoTechInstallerProgress at = {0};
    int status = MOTECH_OK;
    bool over = false;
    while (status == MOTECH_OK && !over) {
        status = host->step(work, &at);
        over = at.done || (cancels && at.file);
    }
    if (cancels)
        Test_Check(!strcmp(at.file, "a.glb") && at.fraction == 0.5f && !at.done, "the step tells the file and how far it is");
    host->end(work);
    host->close(host->self, &source);
    close_installer();
    Test_Check(!there("cache/add_content"), "the scratch folder is gone");
    return status;
}

/** Every region and every form of a file of another game is one and the same image. A release that makes no pack says why, also where the
 * file looks like an archive. */
static void another_game_is_known_in_every_form(void) {
    static const char *const names[] = {"andreas.iso", "turok-germany.zip", "turok-usa.v64", "andreas.chd", "demo.chd", "cut.iso"};
    open_installer();
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i) {
        char rel[INST_PATH];
        Test_Text(rel, sizeof rel, "roms/%s", names[i]);
        put(under(rel), "MComprHD", 8);
        mark(under(rel));
    }
    check_marked();
    expect_state(0, MOTECH_ROM_NEW, "an ISO is the disc");
    expect_state(1, MOTECH_ROM_NEW, "a cartridge of Germany in a zip is the game");
    expect_state(2, MOTECH_ROM_REPEAT, "and one of the USA is the same game again");
    expect_state(3, MOTECH_ROM_REPEAT, "a CHD is the same disc as the ISO");
    expect_state(4, MOTECH_ROM_UNKNOWN, "a demo makes no pack");
    expect_state(5, MOTECH_ROM_DAMAGED, "a disc that is cut short is damaged");
    Test_Check(read_rom(0).chosen && read_rom(1).chosen && !read_rom(2).chosen && !read_rom(3).chosen && !read_rom(4).chosen &&
                   !read_rom(5).chosen,
               "each game is chosen once");
    Test_Check(!strcmp(read_rom(4).reason, "a demo, which lacks most of the game") && !strcmp(read_rom(5).reason, "no good dump of this disc"),
               "the reasons are those of the library");
    close_installer();
}

/** The list shows the discs of a player, which the endings of the config name. */
static void the_list_shows_every_form(void) {
    static const char *const wanted[] = {".z64", ".v64", INST_ROM_EXT_LE, ".iso", ".chd", ".bin", ".cue", ".zip"};
    open_installer();
    const MoTechInstallerConfig *config = inst_content_config(s_content);
    for (size_t i = 0; i < sizeof wanted / sizeof wanted[0]; ++i) {
        bool held = false;
        for (size_t k = 0; k < config->ending_count; ++k)
            held = held || !strcmp(config->endings[k], wanted[i]);
        Test_Check(held, wanted[i]);
    }
    close_installer();
}

/** The pack of another game comes to the stage alone. A cancel ends it at once and a full disk is told as one. */
static void another_game_writes_to_the_stage(void) {
    Test_Check(run_mod(MOD_MADE, false) == MOTECH_OK && there("cache/stage/turok1.rompack"), "the pack is on the stage");
    Test_Check(!there("packs/turok1"), "and not among the packs");
    Test_Check(run_mod(MOD_WAITS, true) == MOTECH_OK && !there("cache/stage/turok1.rompack"), "a cancel leaves nothing");
    Test_Check(run_mod(MOD_FULL, false) == MOTECH_ERR_FULL, "a full disk is told as one");
}

/** A stage that a crash left is gone after the start, and the packs are as they were. */
static void the_start_clears_a_stage(void) {
    const MoTechFs *fs = motech_fs_host();
    Test_Check((fs->mkdir)(fs->self, under("config/installs/stage")) == MOTECH_OK &&
                   (fs->mkdir)(fs->self, under("config/installs/stage/ragewars.de")) == MOTECH_OK,
               "a stage of an install that was cut off");
    put(under("config/installs/stage/ragewars.de/de.pk3"), "half", 4);
    Test_Check(inst_content_recover(disk_user) == MOTECH_OK, "the start recovers");
    Test_Check(!there("config/installs/stage/ragewars.de") && !there("games/ragewars/de.pk3"), "the half pack is gone");
    Test_Check(there("games/ragewars/fake-good.pk3"), "and the others stay");
}

/** A stopped import of the game writes no pack and leaves a cancel as its reason. */
static void a_cancel_stops_the_game_too(void) {
    InstRom loaded;
    InstProgress progress = {.cancel = 1};
    char err[256] = "";
    Test_Check(inst_rom_load(&loaded, &inst_game, under("roms/good.z64")) == INST_ROM_SUPPORTED, "the ROM");
    Test_Check(inst_assets_extract_stage(&inst_game, disk_user, &loaded, &progress, nullptr, nullptr, under("cache"), err, sizeof err) == 1,
               "a cancelled extraction says so");
    inst_rom_free(&loaded);
}

int main(int argc, char **argv) {
    Test_Check(argc == 3, "usage: test_add_content_host FIXTURES WORK_DIR");
    s_fixtures = argv[1];
    disk_start(argv[2]);
    opens_a_zipped_rom();
    disk_start(argv[2]);
    reads_every_byte_order();
    names_what_a_file_is();
    editions_add_to_one_pack();
    the_start_records_older_packs();
    an_older_pack_can_be_updated();
    a_usa_turok_is_a_known_release();
    a_large_disc_is_read_to_its_end();
    another_game_is_known_in_every_form();
    the_list_shows_every_form();
    another_game_writes_to_the_stage();
    the_start_clears_a_stage();
    a_cancel_stops_the_game_too();
    return 0;
}
