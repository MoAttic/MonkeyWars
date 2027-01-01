/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Game packs that a test writes: pack.json and, for a whole pack, every file a playing pack must hold, each of one byte. */
#ifndef PACK_MADE_H
#define PACK_MADE_H

#include <string.h>

#include "../../../tests/test_check.h"
#include "../../../tests/test_text.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_zip.h"

#define PACK_US_REV1 "ragewars-us-rev1-recipe-5"
#define PACK_US "ragewars-us-recipe-5"
#define PACK_EU "ragewars-eu-recipe-5"
#define PACK_DE "ragewars-de-recipe-5"

static inline void pack_made_path(char out[INST_PATH], const char *user, const char *edition)
{
    Test_Text(out, INST_PATH, "%s/games/%s/%s.pk3", user, inst_game.game_id, edition);
}

/** Installs a pack of an edition. more are files that it holds beside the required ones. */
static inline void pack_made(const char *user, const char *edition, const char *version, const char *beside,
                             const char *const *more, size_t count)
{
    static const char *const required[] = {
        "data/catalog.json", "data/audio/cues.json", "audio/music/0052.mid", "data/music/0052.json", "textures/ui/0000.png",
        "fonts/menu_font.png", "fonts/prompt_font.png", "fonts/hud_font.png", "data/ui/buttons/atlas.json", "data/ui/buttons/cap-metrics.json",
        "data/ui_menu_font.bin", "data/ui_prompt_font.bin", "data/ui_hud_font_widths.bin", "textures/ui/focus_bar.png",
        "textures/ui/cursor.png", "textures/ui/cursor_hover.png", "textures/ui/cursor_tekbow.png",
        "textures/ui/cursor_tekbow_hover.png", "textures/ui/logo.png", "textures/ui/rock.png", "textures/ui/rock_inset.png",
        "textures/ui/whoosh_00.png", "textures/world/index.txt", "levels/0000/level.json",
    };
    const InstDump *dump = inst_dump_by_id(&inst_game, edition);
    Test_Check(dump != nullptr, "the game knows the edition");
    InstManifest m = {.format = INST_FORMAT};
    Test_Text(m.game, sizeof m.game, "%s", inst_game.game_id);
    Test_Text(m.dump, sizeof m.dump, "%s", dump->id);
    Test_Text(m.dump_sha256, sizeof m.dump_sha256, "%s", dump->sha256);
    Test_Text(m.extracted, sizeof m.extracted, "%s 2026-12-28T00:00:00Z test", version);
    Test_Text(m.beside, sizeof m.beside, "%s", beside ? beside : "");
    char path[INST_PATH], text[1024], err[256] = "";
    pack_made_path(path, user, edition);
    const size_t length = inst_manifest_format(&m, text, sizeof text);
    InstZipWriter *writer = inst_zip_writer_create(path, err, sizeof err);
    Test_Check(length && writer && !inst_zip_writer_add(writer, INST_PACK_FILE, text, length), "a pack is started");
    for (size_t i = 0; !beside && i < sizeof required / sizeof required[0]; ++i)
        Test_Check(!inst_zip_writer_add(writer, required[i], "x", 1), required[i]);
    for (size_t i = 0; i < count; ++i)
        Test_Check(!inst_zip_writer_add(writer, more[i], "x", 1), more[i]);
    Test_Check(!inst_zip_writer_finish(writer, err, sizeof err), err);
}

#endif
