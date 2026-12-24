/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_IMAGES_H
#define INST_IMAGES_H
/**
 * @module World texture export: every frame of the world slice's texture group in every palette and colour mode as one
 * RGBA PNG named by its keys, plus the key index.
 *
 * Files are images/world/<frame key>_<palette key>.png with 16 lowercase hex digits each. A texture with no palette
 * uses palette key 0000000000000000. The index is images/world/index.txt in the "f" and "p" line formats of
 * inst_world.h.
 */
#include <stddef.h>
#include <stdint.h>

#define INST_IMAGES_DIR "textures/world"
#define INST_IMAGES_UI_DIR "textures/ui"
#define INST_IMAGES_FONTS_DIR "fonts"
#define INST_IMAGES_SPRITES_DIR "textures/sprites"
#define INST_IMAGES_INDEX "index.txt"
#define INST_IMAGES_NAME "%016llx_%016llx.png"
#define INST_IMAGES_HUD_FONT_WIDTHS "data/ui_hud_font_widths.bin"

/**
 * Writes one new file. The callback refuses an existing path.
 *
 * @param path The file path.
 * @param bytes The content.
 * @param size Its length.
 * @return 0 on success, -1 with errno set.
 */
typedef int (*InstWriteFile)(const char *path, const uint8_t *bytes, size_t size);

/**
 * Builds the file name of one world image.
 *
 * @param out Receives the name relative to the images/world folder.
 * @param capacity Room in out.
 * @param frame_key The frame key.
 * @param palette_key The palette key, 0 for a texture with no palette.
 * @return 0 on success, -1 when the name does not fit.
 */
int inst_images_name(char *out, size_t capacity, uint64_t frame_key, uint64_t palette_key);

/**
 * Names the image of one frame of a world texture in one palette and colour mode.
 *
 * @param block The unpacked texture resource.
 * @param size Its length.
 * @param frame The frame.
 * @param palette The palette, ignored by a format that has none.
 * @param mode The colour mode, below inst_images_modes of the format.
 * @param out Receives the name relative to INST_IMAGES_DIR.
 * @param capacity Room in out.
 * @return 0 on success, -1 for a frame or palette that does not read.
 */
int inst_images_variation_name(const uint8_t *block, size_t size, size_t frame, size_t palette, unsigned mode, char *out,
                               size_t capacity);

/**
 * Gives the colour modes the game draws a texture format in.
 *
 * @param format The format.
 * @return The count: every mode of an RGBA16 palette, 1 for every other format.
 */
unsigned inst_images_modes(unsigned format);

/**
 * Exports the texture group of a world slice below stage/images/world.
 *
 * @param stage The staging folder, which already exists.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param write Writes one new file.
 * @param written Receives the number of PNG files written, may be NULL.
 * @return 0 on success, -1 with errno set. A slice with no texture group or an entry that does not read is EILSEQ.
 */
int inst_images_export(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, size_t *written);

/**
 * Exports the menu whoosh sweep, the 12 frames of sprite 103 of the world's sprite group, as
 * stage/images/ui/whoosh_00.png to whoosh_11.png.
 *
 * @param stage The staging folder, which already exists.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param write Writes one new file.
 * @param written Receives the number of files written, may be nullptr.
 * @return 0 on success, -1 with errno set. A slice with no whoosh sprite or one of another frame count is EILSEQ.
 */
int inst_images_export_whoosh(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, size_t *written);

/**
 * Names the picture of one frame of a sprite bundle: textures/sprites/NNNN/fNN.png by the bundle's place in the group,
 * and textures/ui/whoosh_NN.png for the menu whoosh sweep.
 *
 * @param out Receives the pack path.
 * @param capacity Room in out.
 * @param entry The bundle's place in the sprite group.
 * @param id The bundle's id.
 * @param frame The frame.
 * @return 0 on success, -1 when the path does not fit.
 */
int inst_images_sprite_path(char *out, size_t capacity, size_t entry, unsigned id, size_t frame);

/**
 * Exports every frame of every sprite bundle but the whoosh sweep, which inst_images_export_whoosh writes.
 *
 * @param stage The prefix of every written path.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param write Writes one new file.
 * @param written Receives the number of files written, may be nullptr.
 * @return 0 on success, -1 with errno set. A bundle that does not read is EILSEQ.
 */
int inst_images_export_sprites(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, size_t *written);

/**
 * Exports the boot pictures of the menu resource archive: stage/images/ui/logo.png is the title picture,
 * stage/images/ui/rock.png the cartridge rock (archive record 1) and stage/images/ui/rock_inset.png its inset (record 7). Every font of the archive goes with them.
 *
 * @param stage The staging folder, which already exists.
 * @param rom The normalised big endian ROM.
 * @param size Its length.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set. A ROM whose archive lacks any of the three pictures is EILSEQ.
 */
int inst_images_export_boot(const char *stage, const uint8_t *rom, size_t size, InstWriteFile write);

/**
 * Decodes one 8 bit colour indexed texture of the menu resource archive. A colour whose 5551 alpha bit is clear is
 * transparent.
 *
 * @param rom The normalised big endian ROM.
 * @param size Its length.
 * @param index The record of the archive's texture table.
 * @param width Receives the width.
 * @param height Receives the height.
 * @return A malloc'd RGBA buffer the caller frees, nullptr for a record that does not read.
 */
uint8_t *inst_images_archive_texture(const uint8_t *rom, size_t size, size_t index, uint32_t *width, uint32_t *height);

/**
 * Measures the inked columns of one RGBA glyph.
 *
 * @param rgba The pixels, 4 bytes each, row by row.
 * @param width Pixels in a row.
 * @param height Rows.
 * @param first Receives the first column holding a pixel with alpha, 0 for a clear glyph.
 * @return The count of columns from the first to the last inked one, 0 for a clear glyph.
 */
int inst_images_glyph_trim(const uint8_t *rgba, int width, int height, int *first);

/**
 * Renders every skin of the shared theme, from MWUI_SKIN_PANEL through MWUI_SKIN_COUNT minus one, at its pack path
 * below the staging folder and the width and height of its spec.
 *
 * @param stage The staging folder, which already exists.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
int inst_images_export_skins(const char *stage, InstWriteFile write);

/**
 * Counts the fonts of the menu resource archive.
 *
 * @param rom The normalised big endian ROM.
 * @param size Its length.
 * @param count Receives the count.
 * @return 0 on success, -1 with errno EILSEQ for an archive with no font table.
 */
int inst_images_font_count(const uint8_t *rom, size_t size, size_t *count);

/**
 * Names the atlas of one style bank of an archive font: fonts/menu_font.png for font 0, fonts/prompt_font.png for font 1
 * and fonts/font_<font>.png for any other, with _<bank> before the ending for every bank but the first.
 *
 * @param out Receives the pack path.
 * @param capacity Room in out.
 * @param font The font.
 * @param bank The bank.
 * @return 0 on success, -1 when the path does not fit.
 */
int inst_images_font_path(char *out, size_t capacity, unsigned font, unsigned bank);

/**
 * Names the metrics file of an archive font: data/ui_menu_font.bin, data/ui_prompt_font.bin or data/ui_font_<font>.bin.
 *
 * @param out Receives the pack path.
 * @param capacity Room in out.
 * @param font The font.
 * @return 0 on success, -1 when the path does not fit.
 */
int inst_images_font_metrics_path(char *out, size_t capacity, unsigned font);

/** The prompt font held in memory: bank 0 of the atlas and the 200 byte metrics file of the font. */
typedef struct InstFontCapture {
    uint8_t *rgba;      /* width by height RGBA pixels, owned by the caller (free) */
    uint32_t width, height;
    uint8_t metrics[200];
} InstFontCapture;

/**
 * Builds the thin title prompt font in memory, the bank 0 atlas and metrics of archive font 1,
 * with no file made.
 *
 * @param rom The normalised big endian ROM.
 * @param size Its length.
 * @param capture Receives the atlas and the metrics. The caller frees capture->rgba.
 * @return 0 on success, -1 with errno set. A ROM whose archive lacks the font is EILSEQ.
 */
int inst_images_prompt_font_build(const uint8_t *rom, size_t size, InstFontCapture *capture);

/**
 * Exports one font of the menu resource archive, one atlas for each style bank (inst_images_font_path). Each is a 16 column
 * by 6 row grid of square cells, the font's lineHeight rounded up to a multiple of 4, holding the characters 32 to 127 row
 * by row. A 4 bit glyph value is an index into the bank's own palette: the entry gives the colour, and its bit 0 gives an
 * alpha of 255 or 0. Index 0 is clear. The metrics file holds 96 signed widths, 96 signed baseline offsets, then
 * letterSpacing, lineHeight, verticalOffset and bitmapCount as little endian 16 bit values, 200 bytes.
 * inst_images_export_boot calls this for every font.
 *
 * @param stage The staging folder, which already exists.
 * @param rom The normalised big endian ROM.
 * @param size Its length.
 * @param font The font's place in the archive's font table.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set. A ROM whose archive lacks the font or holds a malformed record is EILSEQ.
 */
int inst_images_export_archive_font(const char *stage, const uint8_t *rom, size_t size, unsigned font, InstWriteFile write);

/**
 * Exports the HUD banner font from sprite 2 of the world's sprite group as stage/fonts/hud_font.png: a 16 column by 6 row
 * grid of 24 by 24 cells holding the characters 32 to 127 row by row, drawn through the game's character to glyph table.
 * A character the table does not name stays a clear cell. Each glyph is trimmed of its clear columns and sits left aligned
 * in its cell. stage/data/ui_hud_font_widths.bin holds 96 bytes, byte i being the inked columns of character 32 + i, 0 for
 * a clear cell. The menus do not read this font.
 *
 * @param stage The staging folder, which already exists.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set. A slice with no font sprite, a glyph that does not decode or one larger than
 *         a cell is EILSEQ.
 */
int inst_images_export_font(const char *stage, const uint8_t *world, size_t size, InstWriteFile write);
#endif
