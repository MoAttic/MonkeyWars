/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the list of the installed packs and mods (assets/pack_shelf.h) over real packs on the disk, the real catalog, the real
 * settings and their file. Only the list of the mods is faked. A start reads the settings and then the packs, as the program does. */
#include "assets/pack_shelf.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_additive.h"
#include "motech/config.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "packaging/native/inst_zip.h"
#include "qcommon/com_format.h"
#include "qcommon/pack_mods.h"
#include "tests/test_check.h"

/* Formats text that must fit its array. */
#define FORMAT(out, ...) Test_Check(Com_Format(out, sizeof(out), __VA_ARGS__), "the text fits its buffer")

enum { ALPHA, BETA, ARCADE, DINO, SHOWN }; /* the rows in order */

static const char *const mod_ids[] = {"", "arcade", "dino"};
static const char *const mod_names[] = {"Vanilla", "Arcade", "Dino Mod"};
enum { MODS = sizeof mod_ids / sizeof mod_ids[0] };

static char root[512];
static MoTechCvarRegistry *cvars;
static MoTechConsole *console;
static MoTechConfig *config;
static int turns;

int Mods_Count(void)
{
    return MODS;
}

const char *Mods_Name(int index)
{
    return index >= 0 && index < MODS ? mod_names[index] : nullptr;
}

const char *Mods_Id(int index)
{
    return index >= 0 && index < MODS ? mod_ids[index] : nullptr;
}

/** Counts the turns that the program is told of. */
static void changed(void *user)
{
    Test_Check(user == &turns, "the user is handed on");
    ++turns;
}

/** Writes a pack with no entries. */
static void write_pack(const char *id)
{
    char path[1024], error[160] = "", name[128], json[256];
    FORMAT(path, "%s/packs/%s", root, id);
    Test_Check(motech_fs_mkdirs(motech_fs_host(), path) == MOTECH_OK, path);
    FORMAT(path, "%s/packs/%s/%s.modpak", root, id, id);
    InstZipWriter *zip = inst_zip_writer_create(path, error, sizeof error);
    Test_Check(zip != nullptr, error);
    FORMAT(name, "data/%s/pack.json", id);
    FORMAT(json,
           "{\"schema\":\"motech.pack/1\",\"id\":\"%s\",\"kind\":\"modpak\",\"title\":\"The %s\",\"content\":{\"characters\":[],"
           "\"arenas\":[],\"weapons\":[],\"ammo_pools\":[]}}",
           id, id);
    Test_Check(inst_zip_writer_add(zip, name, json, strlen(json)) == 0, name);
    Test_Check(inst_zip_writer_finish(zip, error, sizeof error) == 0, error);
}

/** Digests the archive of a pack. */
static MoTechDigest digest_of(const char *id)
{
    char path[1024];
    void *bytes = nullptr;
    size_t size = 0;
    MoTechDigest digest;
    const MoTechFs *fs = motech_fs_host();
    FORMAT(path, "%s/packs/%s/%s.modpak", root, id, id);
    Test_Check(fs->read(fs->self, path, 65536, &bytes, &size) == MOTECH_OK && size, "the archive is on the disk");
    motech_pack_sha256(bytes, size, &digest);
    free(bytes);
    return digest;
}

/** Starts the program: its settings, the file of them when there is one, then the packs. */
static void start(void)
{
    cvars = motech_cvar_registry_create();
    console = motech_console_create(cvars);
    config = motech_config_create(console, cvars, root);
    Test_Check(config && motech_cvar_register(cvars, "fs_game", "", MOTECH_CVAR_ARCHIVE), "the settings stand");
    char *text = nullptr;
    const int read = motech_config_read_file(config, "config.cfg", &text);
    Test_Check(read == MOTECH_ERR_NOT_FOUND || (read == MOTECH_OK && motech_config_load_text(config, text) == MOTECH_OK),
               "the saved settings are read");
    free(text);
    turns = 0;
    Pack_ShelfBind(cvars, changed, &turns);
    Test_Check(Pack_AdditiveOpen(root, nullptr, 0) == MOTECH_OK && Pack_AdditiveCount() == 2, "the packs are read");
}

/** Ends the program. */
static void stop(void)
{
    Pack_ShelfBind(nullptr, nullptr, nullptr);
    Pack_AdditiveClose();
    motech_config_destroy(config);
    motech_console_destroy(console);
    motech_cvar_registry_destroy(cvars);
}

/**
 * Reloads the packs as the program does after a turn.
 * @return What Pack_ShelfFollow answers.
 */
static bool reload(void)
{
    Test_Check(Pack_AdditiveOpen(root, nullptr, 0) == MOTECH_OK, "the packs reload");
    return Pack_ShelfFollow();
}

static bool shows_on(size_t row)
{
    Pack_ShelfEntry entry;
    Test_Check(Pack_ShelfAt(row, &entry), "the row is there");
    return entry.on;
}

/** The list holds each pack and mod of the disk once, and nothing the game has built in. */
static void check_list(void)
{
    static const char *const titles[SHOWN] = {"The alpha", "The beta-2", "Arcade", "Dino Mod"};
    Pack_ShelfEntry entry;
    for (size_t i = 0; i < SHOWN; ++i)
        Test_Check(Pack_ShelfAt(i, &entry) && !strcmp(entry.title, titles[i]) && entry.on == (i < ARCADE), titles[i]);
    Test_Check(!Pack_ShelfAt(SHOWN, &entry), "no built in mode and no game without a mod follows");
}

/** A turn is told and saved, and the next reload takes it. */
static void check_turns(void)
{
    Test_Check(Pack_ShelfTurn(BETA, false) == MOTECH_OK && turns == 1 && !shows_on(BETA), "a pack turns off and the program hears it");
    Test_Check(!Pack_AdditiveAt(BETA)->off, "it stands until the reload");
    const Pack_Additive *const held = Pack_AdditiveAt(BETA);
    Test_Check(!reload() && Pack_AdditiveAt(BETA) == held && held->off && !Pack_AdditiveAt(ALPHA)->off,
               "the reload takes it with no restart and leaves the other pack");
    Test_Check(Pack_ShelfTurn(BETA, false) == MOTECH_OK && turns == 1, "a turn to the same state is none");

    const MoTechCvar *mod = motech_cvar_find(cvars, "fs_game");
    Test_Check(Pack_ShelfTurn(ARCADE, true) == MOTECH_OK && !strcmp(mod->string, "arcade") && shows_on(ARCADE), "a mod goes on");
    Test_Check(Pack_ShelfTurn(DINO, true) == MOTECH_OK && shows_on(DINO) && !shows_on(ARCADE), "one mod is on at a time");
    Test_Check(Pack_ShelfTurn(ARCADE, false) == MOTECH_OK && shows_on(DINO), "to turn off another mod leaves it alone");
    Test_Check(Pack_ShelfTurn(DINO, false) == MOTECH_OK && !mod->string[0] && !shows_on(DINO), "a mod goes off");
    Test_Check(Pack_ShelfTurn(DINO, true) == MOTECH_OK && turns == 1, "the setting of the mods tells the program itself");
    Test_Check(Pack_ShelfTurn(SHOWN, true) == MOTECH_ERR_NOT_FOUND, "a row past the end turns nothing");
}

/** A pack keeps its state while a match plays, whoever turns it. */
static void check_match(void)
{
    Pack_ShelfLock(true);
    Test_Check(Pack_ShelfTurn(ALPHA, false) == MOTECH_ERR_UNSUPPORTED && turns == 0, "no row turns during a match");
    Test_Check(motech_cvar_set(cvars, "pack.alpha", "0") == MOTECH_OK && turns == 1, "the console turns the setting");
    Test_Check(reload() && !Pack_AdditiveAt(ALPHA)->off && shows_on(ALPHA) && turns == 1,
               "the pack stays, and its setting goes back with no further reload");
    Pack_ShelfLock(false);
    Test_Check(motech_cvar_set(cvars, "pack.alpha", "0") == MOTECH_OK && !reload() && Pack_AdditiveAt(ALPHA)->off,
               "after the match the console turns it off");
    Test_Check(Pack_ShelfTurn(ALPHA, true) == MOTECH_OK && !reload() && !Pack_AdditiveAt(ALPHA)->off, "and the row on again");
}

/** An active mod that the list of the mods lacks still has a row, so it can be turned off. */
static void check_unlisted_mod(void)
{
    Pack_ShelfEntry entry;
    Test_Check(motech_cvar_set(cvars, "fs_game", "ghost") == MOTECH_OK && Pack_ShelfAt(SHOWN, &entry) && entry.on &&
                   !strcmp(entry.title, "ghost") && !Pack_ShelfAt(SHOWN + 1, &entry),
               "the unlisted mod comes last");
    Test_Check(Pack_ShelfTurn(SHOWN, false) == MOTECH_OK && !Pack_ShelfAt(SHOWN, &entry), "and goes when it is turned off");
}

int main(void)
{
    const char *temporary = getenv("TMPDIR");
    FORMAT(root, "%s/pack_shelf_XXXXXX", temporary ? temporary : "/tmp");
    Test_Check(mkdtemp(root) != nullptr, "work folder");
    write_pack("alpha");
    write_pack("beta-2");
    const MoTechDigest alpha = digest_of("alpha"), beta = digest_of("beta-2");

    start();
    check_list();
    check_turns();
    Test_Check(motech_config_save(config, "config.cfg") == MOTECH_OK, "the settings are saved");
    stop();

    start();
    Test_Check(Pack_AdditiveAt(BETA)->off && !shows_on(BETA) && shows_on(ALPHA) && shows_on(DINO) && turns == 0,
               "the choice outlives the program");
    Test_Check(Pack_ShelfTurn(BETA, true) == MOTECH_OK && turns == 1 && !reload() && !Pack_AdditiveAt(BETA)->off,
               "a pack that was off at the start goes on with no restart");
    turns = 0;
    check_match();
    check_unlisted_mod();
    /* A setting that was edited by hand. */
    Test_Check(motech_config_load_text(config, "seta pack.beta.2 \"0\"") == MOTECH_OK && !reload() && Pack_AdditiveAt(BETA)->off,
               "a line of the settings turns a pack too");
    stop();
    Pack_ShelfEntry entry;
    Test_Check(Pack_ShelfAt(0, &entry) && !strcmp(entry.title, "Arcade") && !entry.on,
               "with no pack the mods come first");

    const MoTechDigest alpha_after = digest_of("alpha"), beta_after = digest_of("beta-2");
    Test_Check(motech_pack_digest_equal(&alpha, &alpha_after) && motech_pack_digest_equal(&beta, &beta_after),
               "no turn changed a file of a pack");
    Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, root) == MOTECH_OK, "clean");
    return 0;
}
