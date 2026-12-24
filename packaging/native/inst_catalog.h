/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_CATALOG_H
#define INST_CATALOG_H
/**
 * @module The asset catalog of a pack: data/catalog.json, one row for each entry of each cartridge table and the pack
 * file that holds it.
 *
 *   {"version":1,"cart":"<id>",
 *    "tables":[{"name":"menu/textures","count":201}, ...],
 *    "assets":[{"table","index","part":[...],"kind","rom","size","width","height","path"}, ...]}
 *
 * "rom" and "size" are the entry's place and stored bytes in the cartridge. "part" tells the rows of one entry apart, a
 * frame, a palette or a section, and is left out for an entry of one row. "width" and "height" are there for pictures.
 * The table "installer" lists the pack files that no cartridge entry names, with the file's own size and no "rom".
 *
 * A catalog is finished only when it is whole: each declared entry has a row, each row names a written file, and a
 * picture has the size the cartridge gives it.
 */
#include <stddef.h>
#include <stdint.h>

#define INST_CATALOG_FILE "data/catalog.json"
/** The table of the pack files that come from the installer and not from a cartridge table. */
#define INST_CATALOG_INSTALLER "installer"

enum { INST_CATALOG_VERSION = 1, INST_CATALOG_PARTS = 3, INST_CATALOG_PATH = 96 };

/** One row. */
typedef struct {
    size_t index;                      /**< the entry's place in its table */
    unsigned part[INST_CATALOG_PARTS]; /**< the row's place in the entry */
    unsigned part_count;
    const char *kind;                  /**< a string that outlives the catalog */
    size_t rom, size;                  /**< the cartridge offset and the bytes stored there */
    uint32_t width, height;            /**< the picture's size in the cartridge, 0 when the file alone tells it */
    bool within;                       /**< the entry is a region of its file: the file's own picture size is not checked */
    const char *path;                  /**< the pack file, copied */
} InstCatalogRow;

typedef struct InstCatalog InstCatalog;

/**
 * Makes an empty catalog.
 * @param cart The cart id, copied.
 * @return The catalog, nullptr when memory is gone.
 */
InstCatalog *inst_catalog_new(const char *cart);

/**
 * Releases a catalog.
 * @param catalog The catalog, may be nullptr.
 */
void inst_catalog_free(InstCatalog *catalog);

/**
 * Declares one cartridge table and the entries the cartridge says it has.
 * @param catalog The catalog.
 * @param name The table's name, copied, not declared before.
 * @param count Its entries, 0 for an empty table.
 * @return The table's number, -1 with errno EINVAL, EEXIST or ENOMEM.
 */
int inst_catalog_table(InstCatalog *catalog, const char *name, size_t count);

/**
 * Adds one row.
 * @param catalog The catalog.
 * @param table The table's number.
 * @param row The row.
 * @return 0 on success, -1 with errno EINVAL for a row that does not fit its table and ENOMEM.
 */
int inst_catalog_add(InstCatalog *catalog, int table, const InstCatalogRow *row);

/**
 * Records one written pack file.
 * @param catalog The catalog.
 * @param path The pack path, copied.
 * @param bytes Its content, whose PNG header gives a picture's size.
 * @param size Its length.
 * @return 0 on success, -1 with errno EINVAL or ENOMEM.
 */
int inst_catalog_file(InstCatalog *catalog, const char *path, const uint8_t *bytes, size_t size);

/**
 * Checks the catalog against the written files and builds its JSON text.
 * @param catalog The catalog.
 * @param json Receives a malloc'd text, freed by the caller.
 * @param size Receives its length.
 * @param err Receives the first defect as text, may be nullptr.
 * @param err_cap Room in err.
 * @return 0 on success, -1 with errno EILSEQ for an entry with no row, a row with no file, a picture of another size
 *         or a path written twice, and ENOMEM.
 */
int inst_catalog_finish(InstCatalog *catalog, char **json, size_t *size, char *err, size_t err_cap);
#endif
