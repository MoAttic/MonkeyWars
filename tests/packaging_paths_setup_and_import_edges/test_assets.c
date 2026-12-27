/* SPDX-License-Identifier: GPL-3.0-or-later */
/* inst_assets.c refusals: damaged packs and manifests, interrupted extractions, cancel and repeated
 * teardown. usage: test_assets WORK_DIR */
#include "../test_text.h"
#include "packaging/native/inst_zip.h"
#include "support.h"

#include <errno.h>
#include <setjmp.h>
#include <signal.h>

#if __has_feature(address_sanitizer)
#include <sanitizer/lsan_interface.h>
static void leaks_pause(void) { __lsan_disable(); }
static void leaks_resume(void) { __lsan_enable(); }
#else
static void leaks_pause(void) {}
static void leaks_resume(void) {}
#endif

static uint8_t plain[ROM_BYTES], recipe[ROM_BYTES], old[ROM_BYTES];
static InstDump dumps[3];
static const InstGame game = {.game = "monkeywars",
                              .game_id = "ragewars",
                              .title = "Synthetic Game",
                              .product = "MonkeyWars",
                              .version = "monkeywars 0.0.0 test",
                              .dumps = dumps,
                              .dump_count = 3};

/* A pack.json for dump, the pack line starting with line. */
static char *manifest(int format, const InstDump *dump, const char *sha256, const char *line) {
    InstManifest m = {.format = format};
    Test_Text(m.game, sizeof m.game, "%s", "ragewars");
    Test_Text(m.dump, sizeof m.dump, "%s", dump->id);
    Test_Text(m.dump_sha256, sizeof m.dump_sha256, "%s", sha256);
    Test_Text(m.extracted, sizeof m.extracted, "%s", line);
    size_t length = 0;
    char *text = inst_manifest_text(&m, &length);
    CHECK(text != NULL && length == strlen(text));
    inst_manifest_release(&m);
    inst_manifest_release(&m);
    return text;
}

static const char *pack_with(const char *name, const void *bytes, size_t size) {
    const char *path = path_of("%s/%s", work, name);
    char err[128] = "";
    InstZipWriter *writer = inst_zip_writer_create(path, err, sizeof err);
    CHECK(writer != NULL);
    CHECK(inst_zip_writer_add(writer, name, "synthetic", 9) == 0);
    if (bytes)
        CHECK(inst_zip_writer_add(writer, INST_PACK_FILE, bytes, size) == 0);
    CHECK(inst_zip_writer_finish(writer, err, sizeof err) == 0);
    return path;
}

static void verify(const char *path, InstAssetsStatus expect, const char *reason) {
    const InstDump *dump = &dumps[0];
    char err[512] = "";
    CHECK(inst_assets_verify_pk3(&game, path, &dump, err, sizeof err) == expect);
    CHECK(strstr(err, reason) != NULL);
    CHECK((dump != NULL) == (expect == INST_ASSETS_OK));
}

static void verify_manifest(const char *name, char *text, InstAssetsStatus expect,
                            const char *reason) {
    verify(pack_with(name, text, strlen(text)), expect, reason);
    free(text);
}

static void damaged_packs(void) {
    verify(path_of("%s/absent.pk3", work), INST_ASSETS_DAMAGED, "unreadable");
    const char *junk = path_of("%s/junk.pk3", work);
    spill(junk, plain, sizeof plain);
    verify(junk, INST_ASSETS_DAMAGED, "unreadable");
    verify(pack_with("no-manifest.pk3", NULL, 0), INST_ASSETS_DAMAGED, "is missing pack.json");
    verify(pack_with("rom.z64", NULL, 0), INST_ASSETS_DAMAGED, "must not contain rom.z64");
    verify(pack_with("words.pk3", "not json", 8), INST_ASSETS_DAMAGED, "pack index");
    verify(pack_with("nul.pk3", "{\0}", 3), INST_ASSETS_DAMAGED, "pack index");

    const InstDump *d = &dumps[0];
    verify_manifest("ok.pk3", manifest(INST_FORMAT, d, d->sha256, "x"), INST_ASSETS_OK, "verified");
    verify_manifest("newer.pk3", manifest(INST_FORMAT + 1, d, d->sha256, "x"), INST_ASSETS_NEWER,
                    "newer version");
    verify_manifest("older.pk3", manifest(INST_FORMAT - 1, d, d->sha256, "x"), INST_ASSETS_OLDER,
                    "older version");
    verify_manifest("sha.pk3", manifest(INST_FORMAT, d, dumps[1].sha256, "x"), INST_ASSETS_DAMAGED,
                    "cannot run");
    verify_manifest("unsupported.pk3", manifest(INST_FORMAT, &dumps[2], dumps[2].sha256, "x"),
                    INST_ASSETS_DAMAGED, "cannot run");
    const InstDump *laid = &dumps[1];
    verify_manifest("stale.pk3",
                    manifest(INST_FORMAT, laid, laid->sha256, "ragewars-us-rev1-pack-1 x"),
                    INST_ASSETS_OLDER, "older version");
    verify_manifest("hollow.pk3",
                    manifest(INST_FORMAT, laid, laid->sha256, "ragewars-us-rev1-pack-7 x"),
                    INST_ASSETS_DAMAGED, "lacks its audio");

    /* One flipped payload byte fails the checksum, and a cut file has no directory. */
    char *text = manifest(INST_FORMAT, d, d->sha256, "x");
    const char *whole = pack_with("flip.pk3", text, strlen(text));
    free(text);
    FILE *f = fopen(whole, "r+b");
    CHECK(f != NULL);
    uint8_t bytes[4096];
    const size_t size = fread(bytes, 1, sizeof bytes, f);
    size_t at = 0;
    while (at + 9 <= size && memcmp(bytes + at, "synthetic", 9) != 0)
        at++;
    CHECK(at + 9 <= size);
    CHECK(fseek(f, (long)at, SEEK_SET) == 0 && fputc('S', f) == 'S' && fclose(f) == 0);
    verify(whole, INST_ASSETS_DAMAGED, "damaged");
    CHECK(truncate(whole, (off_t)(size / 2)) == 0);
    verify(whole, INST_ASSETS_DAMAGED, "unreadable");
}

/* Flips the first byte of the "synthetic" payload, leaving its recorded CRC-32 behind. */
static void flip_payload(const char *path) {
    FILE *f = fopen(path, "r+b");
    CHECK(f != NULL);
    uint8_t bytes[4096];
    const size_t size = fread(bytes, 1, sizeof bytes, f);
    size_t at = 0;
    while (at + 9 <= size && memcmp(bytes + at, "synthetic", 9) != 0)
        at++;
    CHECK(at + 9 <= size);
    CHECK(fseek(f, (long)at, SEEK_SET) == 0 && fputc('S', f) == 'S' && fclose(f) == 0);
}

/* Puts a synthetic pack at to, holding text as its pack.json, or no pack.json for NULL. */
static void install(const char *to, const char *name, const char *text) {
    CHECK(rename(pack_with(name, text, text ? strlen(text) : 0), to) == 0);
}

static void launch_refuses(const char *user, InstAssetsStatus expect, const char *reason) {
    InstAssets assets;
    CHECK(inst_assets_check(&assets, &game, user, NULL) == expect);
    CHECK(strstr(assets.message, reason) != NULL && assets.dump == NULL);
}

/* The launch check reads the directory and pack.json only, and stops at the first usable pack. */
static void launch_checks(void) {
    const char *user = path_of("%s/launch", work);
    CHECK(inst_user_prepare_game(user, "ragewars") == 0);
    const char *first = path_of("%s/games/ragewars/plain.pk3", user);
    const char *second = path_of("%s/games/ragewars/us-rev1.pk3", user);
    const InstDump *d = &dumps[0], *laid = &dumps[1];
    char *good = manifest(INST_FORMAT, d, d->sha256, "x");
    char *newer = manifest(INST_FORMAT + 1, d, d->sha256, "x");
    char *hollow = manifest(INST_FORMAT, laid, laid->sha256, "ragewars-us-rev1-pack-7 x");

    /* A payload that no longer matches its CRC-32 is not read at launch, and an import still refuses it. */
    install(first, "launch-flip.pk3", good);
    flip_payload(first);
    InstAssets assets;
    CHECK(inst_assets_check(&assets, &game, user, NULL) == INST_ASSETS_OK);
    CHECK(assets.dump == d && !strcmp(assets.cart, first));
    verify(first, INST_ASSETS_DAMAGED, "checksum mismatch");

    /* A newer pack later in catalog order would decide the result if the check opened it. */
    install(second, "launch-newer.pk3", newer);
    CHECK(inst_assets_check(&assets, &game, user, NULL) == INST_ASSETS_OK && assets.dump == d);
    install(first, "launch-newer-first.pk3", newer);
    install(second, "launch-hollow.pk3", hollow);
    launch_refuses(user, INST_ASSETS_NEWER, "newer version");

    CHECK(remove(first) == 0);
    launch_refuses(user, INST_ASSETS_DAMAGED, "lacks its audio");
    CHECK(remove(second) == 0);
    install(first, "launch-bare.pk3", NULL);
    launch_refuses(user, INST_ASSETS_DAMAGED, "is missing pack.json");
    install(first, "launch-words.pk3", "not json");
    launch_refuses(user, INST_ASSETS_DAMAGED, "pack index");
    spill_text(first, "no central directory");
    launch_refuses(user, INST_ASSETS_DAMAGED, "unreadable");
    free(good);
    free(newer);
    free(hollow);
}

static InstRom loaded(const uint8_t *image, const char *name) {
    const char *path = path_of("%s/%s.z64", work, name);
    spill(path, image, ROM_BYTES);
    InstRom rom;
    CHECK(inst_rom_load(&rom, &game, path) == INST_ROM_SUPPORTED);
    return rom;
}

static InstAssetsStatus check(const char *user, const char *prog, InstAssets *assets) {
    memset(assets, 0x5A, sizeof *assets);
    const InstAssetsStatus status = inst_assets_check(assets, &game, user, prog);
    CHECK(assets->status == status);
    return status;
}

/* The process ids the installer meets here. No process is started: the linker's --wrap answers for getpid, kill and
 * _exit. DEAD_PID names an installer that was killed, LIVE_PID one that still runs. */
enum { DEAD_PID = 0x7ffffff0, LIVE_PID = 0x7ffffff1 };

static pid_t pid_now; /* what getpid gives, 0 for the real one */
static jmp_buf killed;
static int exit_status;

pid_t real_getpid(void) __asm__("__real_getpid");
pid_t fake_getpid(void) __asm__("__wrap_getpid");
int real_kill(pid_t pid, int signal) __asm__("__real_kill");
int fake_kill(pid_t pid, int signal) __asm__("__wrap_kill");
[[noreturn]] void fake_exit(int status) __asm__("__wrap__exit");

pid_t fake_getpid(void) { return pid_now ? pid_now : real_getpid(); }

int fake_kill(pid_t pid, int signal) {
    if (pid == LIVE_PID)
        return 0;
    if (pid == DEAD_PID) {
        errno = ESRCH;
        return -1;
    }
    return real_kill(pid, signal);
}

void fake_exit(int status) {
    exit_status = status;
    longjmp(killed, 1);
}

/* Extracts in an installer that dies at point, as a killed one does: it returns to no caller and cleans nothing. */
static void extract_and_die(const char *user, const InstRom *rom, const char *point) {
    char err[256];
    CHECK(setenv("RAGE_INSTALL_FAIL_AFTER", point, 1) == 0);
    exit_status = 0;
    pid_now = DEAD_PID;
    leaks_pause(); /* what a killed process held is not a leak */
    if (setjmp(killed) == 0) {
        (void)inst_assets_extract(&game, user, rom, NULL, err, sizeof err);
        CHECK(!"the extraction did not die");
    }
    leaks_resume();
    pid_now = 0;
    CHECK(unsetenv("RAGE_INSTALL_FAIL_AFTER") == 0);
    CHECK(exit_status == 9);
}

static void interrupted_extractions(void) {
    static InstAssets assets;
    InstRom rom = loaded(plain, "plain");
    const char *user = path_of("%s/interrupted", work);
    const char *games = path_of("%s/games/ragewars", user);
    static const char *const points[] = {"1", "manifest", "rename"};
    for (size_t i = 0; i < sizeof points / sizeof points[0]; ++i) {
        extract_and_die(user, &rom, points[i]);
        CHECK(!exists(path_of("%s/plain.pk3", games)));
        CHECK(check(user, NULL, &assets) == INST_ASSETS_MISSING);
        CHECK(entries(games) == 0); /* the dead process's partial pack is gone */
    }

    /* A kill while a pack is replaced keeps the installed one. */
    char err[256];
    CHECK(inst_assets_extract(&game, user, &rom, NULL, err, sizeof err) == 0);
    for (size_t i = 0; i < sizeof points / sizeof points[0]; ++i) {
        extract_and_die(user, &rom, points[i]);
        CHECK(check(user, NULL, &assets) == INST_ASSETS_OK);
        CHECK(entries(games) == 1);
    }
    CHECK(remove(path_of("%s/plain.pk3", games)) == 0);

    /* A partial pack of a running process is left alone, a dead one's folder goes with its
     * contents. */
    const char *live = path_of("%s/.plain.pk3.tmp.%ld", games, (long)LIVE_PID);
    spill_text(live, "partial");
    const char *dead = folder(path_of("%s/.plain.pk3.tmp.%ld", games, (long)DEAD_PID));
    spill_text(path_of("%s/inside", dead), "partial");
    CHECK(check(user, NULL, &assets) == INST_ASSETS_MISSING);
    CHECK(exists(live) && !exists(dead));
    inst_rom_free(&rom);
}

static void refused_extractions(void) {
    static InstAssets assets;
    InstRom rom = loaded(plain, "plain");
    const char *user = path_of("%s/user", work);
    const char *games = path_of("%s/games/ragewars", user);
    char err[512] = "", out[INST_PATH] = "";

    InstRom bad = rom;
    bad.kind = INST_ROM_BAD_DUMP;
    CHECK(inst_assets_extract(&game, user, &bad, NULL, err, sizeof err) == -1);
    CHECK(inst_assets_extract(&game, user, NULL, NULL, err, sizeof err) == -1);
    CHECK(strstr(err, "only a supported dump") != NULL && !exists(user));

    InstProgress progress = {0};
    atomic_store(&progress.cancel, 1);
    CHECK(inst_assets_extract(&game, user, &rom, &progress, err, sizeof err) == 1);
    CHECK(entries(games) == 0);

    const char *file = path_of("%s/user_is_a_file", work);
    spill_text(file, "x");
    CHECK(inst_assets_extract(&game, file, &rom, NULL, err, sizeof err) == -1 &&
          strstr(err, "cannot prepare"));

    /* A supported dump whose cartridge sections are not there fails inside the importer and leaves
     * nothing. */
    InstRom short_rom = loaded(recipe, "recipe");
    CHECK(inst_assets_extract(&game, user, &short_rom, NULL, err, sizeof err) == -1);
    CHECK(err[0] != '\0' && entries(games) == 0);
    inst_rom_free(&short_rom);

    /* A folder where the pack belongs refuses the rename. */
    const char *final = folder(path_of("%s/plain.pk3", games));
    CHECK(inst_assets_extract(&game, user, &rom, NULL, err, sizeof err) == -1);
    CHECK(strstr(err, "cannot install") != NULL && entries(games) == 1);
    CHECK(rmdir(final) == 0);

    atomic_store(&progress.cancel, 0);
    for (int round = 0; round < 2; ++round) {
        CHECK(inst_assets_extract_pk3(&game, user, &rom, &progress, NULL, NULL, out, sizeof out,
                                      err, sizeof err) == 0);
        CHECK(!strcmp(out, path_of("%s/plain.pk3", games)) && entries(games) == 1);
        CHECK(atomic_load(&progress.done) == ROM_BYTES);
        CHECK(check(user, NULL, &assets) == INST_ASSETS_OK && assets.dump == &dumps[0]);
    }

    CHECK(inst_set_fs_game("../escape") == -1);
    CHECK(inst_set_fs_game("absent") == 0);
    CHECK(check(user, NULL, &assets) == INST_ASSETS_IO &&
          strstr(assets.message, "mod cannot be mounted"));
    CHECK(inst_set_fs_game(NULL) == 0);

    /* With no user pack the program's own one serves, and a damaged one is named. */
    const char *empty = path_of("%s/empty", work);
    CHECK(check(empty, user, &assets) == INST_ASSETS_OK && assets.predistributed);
    spill_text(out, "cut");
    CHECK(check(user, NULL, &assets) == INST_ASSETS_DAMAGED);
    CHECK(check(empty, user, &assets) == INST_ASSETS_MISSING);

    static char deep[INST_PATH];
    memset(deep, 'u', sizeof deep - 1);
    CHECK(check(deep, NULL, &assets) == INST_ASSETS_IO);

    /* The retired <user>/base tree is reported as older data and left untouched. */
    const char *legacy = folder(path_of("%s/legacy", work));
    folder(path_of("%s/base", legacy));
    spill_text(path_of("%s/base/MANIFEST", legacy), "old");
    CHECK(check(legacy, NULL, &assets) == INST_ASSETS_OLDER);
    CHECK(holds(path_of("%s/base/MANIFEST", legacy), "old", 3));
    inst_rom_free(&rom);
}

int main(int argc, char **argv) {
    work_open(argc, argv, "assets");
    static RomHashes hashes[3];
    rom_fill(plain, sizeof plain, "NRWE", 1);
    rom_fill(recipe, sizeof recipe, "NRWE", 2);
    rom_fill(old, sizeof old, "NRWE", 3);
    dumps[0] = rom_dump("plain", plain, sizeof plain, true, &hashes[0]);
    dumps[1] = rom_dump("us-rev1", recipe, sizeof recipe, true, &hashes[1]);
    dumps[2] = rom_dump("unsupported", old, sizeof old, false, &hashes[2]);
    damaged_packs();
    launch_checks();
    interrupted_extractions();
    refused_extractions();
    inst_pack_close(NULL);
    work_close();
    return 0;
}
