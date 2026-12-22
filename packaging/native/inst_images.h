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
#define INST_IMAGES_INDEX "index.txt"
#define INST_IMAGES_NAME "%016llx_%016llx.png"
#define INST_IMAGES_FONT_WIDTHS "data/ui_font_widths.bin"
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
 * Exports the texture group of a world slice below stage/images/world.
 *
 * @param stage The staging folder, which already exists.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param write Writes one new file.
 * @param written Receives the number of PNG files written, may be NULL.
 * @return 0 on success, -1 with errno set. A slice with no texture group is EILSEQ: nothing is skipped quietly.
 */
int inst_images_export(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, size_t *written);

/**
 * Exports the menu whoosh sweep, the 13 frames of sprite 103 of the world's sprite group, as
 * stage/images/ui/whoosh_00.png to whoosh_12.png.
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
 * Exports the boot pictures of the menu resource archive: stage/images/ui/logo.png is the title picture,
 * stage/images/ui/rock.png the cartridge rock (archive record 1) and stage/images/ui/rock_inset.png its inset (record 7).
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
 * Exports the two fonts of the menu resource archive. Font 0, the sharp anti-aliased proportional menu font, is
 * stage/fonts/font.png with stage/data/ui_font_widths.bin. Its 16 by 6 grid is cropped to the ink: every glyph keeps only its
 * inked columns left aligned, and a cell is as wide as the widest glyph and as tall as the rows between the highest and the
 * lowest inked row of any glyph. Font 1, the thin title prompt font,
 * is stage/fonts/prompt_font.png (cells of 12 pixels) with stage/data/ui_prompt_font_widths.bin. Each width table holds 96
 * bytes, byte i being the inked columns of character 32 + i.
 * inst_images_export_boot calls this.
 *
 * @param stage The staging folder, which already exists.
 * @param rom The normalised big endian ROM.
 * @param size Its length.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set. A ROM whose archive lacks either font is EILSEQ.
 */
int inst_images_export_archive_fonts(const char *stage, const uint8_t *rom, size_t size, InstWriteFile write);

/**
 * Exports the game's HUD banner font as stage/fonts/hud_font.png: a 16 column by 6 row grid of 24 by 24 cells holding the
 * characters 32 to 127 row by row, drawn from the glyphs of sprite 2 of the world's sprite group through the game's
 * character to glyph table. A character the table does not name stays a clear cell. Each glyph is trimmed of its clear
 * columns and sits left aligned in its cell. stage/data/ui_hud_font_widths.bin holds 96 bytes, byte i being the inked columns of
 * character 32 + i, 0 for a clear cell.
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
