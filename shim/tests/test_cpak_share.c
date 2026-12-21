/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Controller Pak file on a share that can fail: the file is replaced whole or not at all, a failed save keeps
 * the card in memory and is tried again when the card changes or at a forced flush, and a file that cannot be read is never replaced by a blank card. */
#include "../n64c_os.h"
#include "../../code/input/native_cont.h"
#include "../../code/input/native_cpak.h"
#include "../../code/input/native_si.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static const char *dir = "n64c_test_share";
static const char *path = "n64c_test_share/pak.mpk";
static const char *tmp = "n64c_test_share/pak.mpk.tmp";

static int slurp(const char *p, unsigned char *out)
{
    FILE *f = fopen(p, "rb");
    if (!f)
        return -1;
    size_t n = fread(out, 1, NATIVE_CPAK_BYTES + 1, f);
    fclose(f);
    return (int)n;
}
static void start(const char *p)
{
    N64cConfig cfg = {.pak_path = p};
    n64c_init(&cfg);
}
int main(void)
{
    static unsigned char before[NATIVE_CPAK_BYTES + 1], after[NATIVE_CPAK_BYTES + 1], blank[NATIVE_CPAK_BYTES];
    native_cpak_format(blank);
    rmdir(tmp);
    remove(tmp);
    remove(path);
    rmdir(dir);
    CHECK(mkdir(dir, 0777) == 0);

    /* a missing file is a new card: formatted, saved whole, no staging file left */
    start(path);
    CHECK(native_cont_pak_present(0));
    CHECK(slurp(path, after) == NATIVE_CPAK_BYTES && !memcmp(after, blank, sizeof blank));
    CHECK(access(tmp, F_OK) != 0);

    /* a write is held in memory and the file follows at the flush, as the whole card */
    u8 *image = native_cont_pak_image(0);
    CHECK(image != NULL);
    image[0x1000] = 0x5A;
    CHECK(native_cont_pak_commit(0x1000, 32) == 0);
    CHECK(native_cont_pak_flush(1) == 0);
    CHECK(slurp(path, after) == NATIVE_CPAK_BYTES && after[0x1000] == 0x5A);
    CHECK(access(tmp, F_OK) != 0);

    /* the poll hands the card to the writer thread and returns: the forced flush that follows waits for the file, and a
     * write made while the save was running is saved by the next one */
    image[0x1800] = 0x42;
    CHECK(native_cont_pak_commit(0x1800, 32) == 0);
    CHECK(native_cont_pak_flush(0) == 0);
    image[0x1801] = 0x43;
    CHECK(native_cont_pak_commit(0x1801, 1) == 0);
    CHECK(native_cont_pak_flush(1) == 0);
    CHECK(slurp(path, after) == NATIVE_CPAK_BYTES && after[0x1800] == 0x42 && after[0x1801] == 0x43);
    CHECK(access(tmp, F_OK) != 0);

    /* the share refuses the staging file mid game: the old file stays whole, the card stays in memory */
    CHECK(slurp(path, before) == NATIVE_CPAK_BYTES);
    CHECK(mkdir(tmp, 0777) == 0); /* a directory in the staging name fails the open for any user */
    image[0x2000] = 0x77;
    CHECK(native_cont_pak_commit(0x2000, 32) == 0);
    CHECK(native_cont_pak_flush(1) == -1);
    CHECK(slurp(path, after) == NATIVE_CPAK_BYTES && !memcmp(before, after, NATIVE_CPAK_BYTES));
    CHECK(native_cont_pak_image(0)[0x2000] == 0x77);
    /* the poll does not repeat a save that failed on this card, whatever the share does meanwhile: the share is back,
     * yet the poll makes no try and the file stays as it was */
    CHECK(rmdir(tmp) == 0);
    CHECK(native_cont_pak_flush(0) == -1);
    CHECK(slurp(path, after) == NATIVE_CPAK_BYTES && !memcmp(before, after, NATIVE_CPAK_BYTES));
    CHECK(access(tmp, F_OK) != 0);
    /* a change to the card is the next try, with no wait to run out: the decision is made from the change counts alone */
    CHECK(!native_cont_pak_save_due(1, 7, 7, 0)); /* failed on this very change: the poll waits for the card to move */
    CHECK(native_cont_pak_save_due(1, 8, 7, 0));  /* the card changed since */
    CHECK(native_cont_pak_save_due(1, 7, 7, 1));  /* forced (reset, shutdown): always */
    CHECK(native_cont_pak_save_due(0, 7, 7, 0));  /* no failure on record: the card that changed is saved */
    image[0x2001] = 0x78;
    CHECK(native_cont_pak_commit(0x2001, 1) == 0);
    CHECK(native_cont_pak_flush(0) == -1); /* handed to the writer; -1 while the failure stays on record */
    CHECK(native_cont_pak_flush(1) == 0);
    CHECK(slurp(path, after) == NATIVE_CPAK_BYTES && after[0x1000] == 0x5A && after[0x2000] == 0x77 && after[0x2001] == 0x78);
    CHECK(access(tmp, F_OK) != 0);
    /* a forced flush tries a failed card again with no change: the reset and the shutdown never skip it */
    CHECK(mkdir(tmp, 0777) == 0);
    image[0x2002] = 0x79;
    CHECK(native_cont_pak_commit(0x2002, 1) == 0);
    CHECK(native_cont_pak_flush(1) == -1);
    CHECK(rmdir(tmp) == 0);
    CHECK(native_cont_pak_flush(1) == 0);
    CHECK(slurp(path, after) == NATIVE_CPAK_BYTES && after[0x2002] == 0x79);

    /* a flush with nothing changed does not touch the file */
    CHECK(remove(path) == 0);
    CHECK(native_cont_pak_flush(1) == 0 && access(path, F_OK) != 0);

    /* the end of the run saves what the last poll had not */
    image[0x3000] = 0x33;
    CHECK(native_cont_pak_commit(0x3000, 32) == 0);
    n64c_shutdown();
    CHECK(slurp(path, after) == NATIVE_CPAK_BYTES && after[0x3000] == 0x33 && after[0x2000] == 0x77);

    /* a stale staging file from a run that died is overwritten, never read as the card */
    {
        FILE *f = fopen(tmp, "wb");
        CHECK(f != NULL);
        fputs("torn", f);
        fclose(f);
    }
    start(path);
    CHECK(native_cont_pak_present(0) && native_cont_pak_image(0)[0x3000] == 0x33);
    native_cont_pak_image(0)[0x3001] = 1;
    CHECK(native_cont_pak_commit(0x3001, 1) == 0 && native_cont_pak_flush(1) == 0);
    CHECK(access(tmp, F_OK) != 0);
    n64c_shutdown();

    /* an error that is not "no such file" never makes a blank card: the slot stays empty, nothing is created */
    CHECK(slurp(path, before) == NATIVE_CPAK_BYTES);
    {
        char under[128];
        snprintf(under, sizeof under, "%s/not-a-folder", path); /* the card file used as a folder: ENOTDIR */
        start(under);
        CHECK(!native_cont_pak_present(0));
        n64c_shutdown();
        CHECK(slurp(path, after) == NATIVE_CPAK_BYTES && !memcmp(before, after, NATIVE_CPAK_BYTES));
    }
    /* a folder that is not there (the share is not mounted): no card, no crash, nothing made */
    start("n64c_test_share/gone/pak.mpk");
    CHECK(!native_cont_pak_present(0));
    n64c_shutdown();
    CHECK(access("n64c_test_share/gone", F_OK) != 0);

    remove(path);
    rmdir(dir);
    if (fails) { printf("%d failures\n", fails); return 1; }
    printf("test_cpak_share ok\n");
    return 0;
}
#else
int main(void) { return 0; }
#endif
