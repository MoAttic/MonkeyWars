/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_CATALOG_CART_H
#define INST_CATALOG_CART_H
/**
 * @module The walk over the cartridge tables that fills a catalog. It reads every table from the ROM on its own, never
 * from what the exporters wrote, so an entry an exporter leaves out is a row with no file and the catalog refuses it.
 *
 * The tables, with one count each from the cartridge's own headers:
 *   menu/textures, menu/fonts, menu/font_palettes, menu/glyphs, menu/pages, menu/text/<language>
 *   boot/messages/<language>, boot/hud_glyphs
 *   audio/samples, audio/instruments, audio/sounds, audio/presets, audio/songs
 *   world/groups, world/models, world/animations, world/textures, world/sprites, world/levels, world/cinemas, world/trials
 */
#include "packaging/native/inst.h"
#include "packaging/native/inst_catalog.h"
#include "packaging/native/inst_text.h"

/** The cartridge a catalog describes. */
typedef struct {
    const uint8_t *rom;  /**< the normalised big endian image the exporters read */
    const uint8_t *cart; /**< the image as it was dumped, which holds the resident text */
    size_t size;         /**< the length of both */
    const InstPackSlice *audio, *graphics, *world;
    const InstTextFacts *facts;
} InstCatalogSource;

/**
 * Adds every table of a cartridge to a catalog.
 * @param catalog The catalog.
 * @param source The cartridge.
 * @param err Receives the table that does not read, may be nullptr.
 * @param err_cap Room in err.
 * @return 0 on success, -1 with errno EILSEQ for a table that does not read whole, EINVAL and ENOMEM.
 */
int inst_catalog_cart(InstCatalog *catalog, const InstCatalogSource *source, char *err, size_t err_cap);
#endif
