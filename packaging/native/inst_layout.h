/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_LAYOUT_H
#define INST_LAYOUT_H
/* The layout of unpacked ROM assets in F (program/base or a legacy user folder):
 *   F/packs/<id>/     the pack of one ROM, one folder per dump id, also for a single ROM
 *   F/packs/ROMS      the record: the ids laid, one per line, in the order of the catalogue
 *   F/packs/.stage-<id>  staging, renamed onto packs/<id> and removed on every exit
 * Nothing else in F is read or written here: settings, bindings, Controller Paks and saves are the player's.
 * No SDL and no game facts beyond the catalogue. */
#include "packaging/native/inst.h"

#define INST_LAYOUT_RECORD "ROMS"
#define INST_LAYOUT_LIMIT 16

typedef struct {
    size_t count;
    const InstDump *dump[INST_LAYOUT_LIMIT]; /* the ids now laid, catalogue order */
    bool laid[INST_LAYOUT_LIMIT];            /* written by this call; false: already there and verified */
    size_t removed;                          /* packs and leftovers deleted */
    bool record_written;
} InstLayoutResult;

/* Called before each ROM is laid (done of total ROMs finished so far) and once more at the end. */
typedef void (*InstLayoutProgress)(void *context, const InstDump *dump, size_t done, size_t total);

/* The ids in F/packs/ROMS. 0 with *count 0 when no record exists. -1 (errno EINVAL) when it is malformed, names an
 * id that is no catalogue row with a pack, or repeats one. */
int inst_layout_read(const InstGame *game, const char *folder, const InstDump **out, size_t capacity,
                     size_t *count);

/* True when F/packs holds a record or any entry: the folder already has an install. */
bool inst_layout_exists(const char *folder);

/* Use the program tree only after setup has committed its cartridge record. */
bool inst_layout_recorded(const char *folder);

/* Explicit setup can rebuild verified user packs without the original ROMs. */
int inst_layout_upgrade(const InstGame *game, const char *user, const char *folder,
                        char *err, size_t err_size);

/* Makes F/packs hold exactly the packs of `want` (dumps in any order, repeats ignored).
 * A current pack that verifies against its manifest is left alone. Setup splits older flat packs.
 * A wanted dump with no pack there is staged from the ROM in roms[] that has it, and refused when none does.
 * Every pack not wanted, every stage leftover and the folders and markers of the earlier generation layout
 * (packs.current, packs.pending-*, CARTS, cart-*) are deleted after the new set is in place.
 * 0 ok. -1 failed, with a message that names the path and the cure in err. */
int inst_layout_apply(const InstGame *game, const char *folder, const InstDump *const *want, size_t want_count,
                      const InstRom *roms, size_t rom_count, InstLayoutProgress progress, void *context,
                      InstLayoutResult *result, char *err, size_t err_size);

/* Opens the pack of one dump from F/packs/<id>; NULL when it is missing or fails its manifest. */
InstPack *inst_layout_open(const InstGame *game, const char *folder, const InstDump *dump);

#endif
