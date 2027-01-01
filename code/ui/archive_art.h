/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Names for the pictures of the cartridge's menu resource archive that the Create Match pages draw.
 *
 * The importer writes every texture of the archive to textures/ui/<record>.png with the record in four digits, so the image
 * key of a picture is its record. Every supported cartridge numbers the records the same way.
 */
#ifndef UI_ARCHIVE_ART_H
#define UI_ARCHIVE_ART_H

/* The steel consoles, the narrow bar, the edges of the glass between them and its scanline. */
#define UI_ART_CONSOLE_RIGHT "0002"
#define UI_ART_CONSOLE_LEFT "0003"
#define UI_ART_CONSOLE_BAR "0006"
/* The consoles with their strap painted out (console_strap.h), made from the two pictures above. */
#define UI_ART_CONSOLE_PLAIN_RIGHT "plain/" UI_ART_CONSOLE_RIGHT
#define UI_ART_CONSOLE_PLAIN_LEFT "plain/" UI_ART_CONSOLE_LEFT
/* The warm steel of their straps alone, clear everywhere else, made from the same two. */
#define UI_ART_CONSOLE_WARM_RIGHT "warm/" UI_ART_CONSOLE_RIGHT
#define UI_ART_CONSOLE_WARM_LEFT "warm/" UI_ART_CONSOLE_LEFT
/* The edge a drawer of the right console leaves while it is away (console_steel.h), made from its picture. */
#define UI_ART_CONSOLE_REST "rest/" UI_ART_CONSOLE_RIGHT
#define UI_ART_GLASS_RIGHT "0008"
#define UI_ART_GLASS_LEFT "0009"
#define UI_ART_SCANLINE "0187"

/* The racks beside the bays, six slots each, and the plates that cover the slots of an unused rack, top to bottom. */
#define UI_ART_RACK_RIGHT_UPPER "0011"
#define UI_ART_RACK_LEFT_UPPER "0012"
#define UI_ART_RACK_RIGHT_LOWER "0013"
#define UI_ART_RACK_LEFT_LOWER "0014"
#define UI_ART_PLATES_LEFT_UPPER {"0080", "0087", "0090", "0073", "0071", "0081"}
#define UI_ART_PLATES_RIGHT_UPPER {"0070", "0088", "0091", "0079", "0083", "0072"}
#define UI_ART_PLATES_LEFT_LOWER {"0082", "0069", "0094", "0075", "0074", "0085"}
#define UI_ART_PLATES_RIGHT_LOWER {"0084", "0067", "0093", "0077", "0078", "0086"}

/* The portrait grid: its empty cell, the random choice and the cursor of each seat. */
#define UI_ART_CELL "0043"
#define UI_ART_PORTRAIT_RANDOM "0053"
/* The four cursors of the cartridge are one frame in four colours, so the first serves as an ink for the colour of every player. */
#define UI_ART_INK_CURSOR "ink/ui/0047"

/* The empty socket of a medal. */
#define UI_ART_SOCKET "0180"

/* The OK badge of a rack, the dot of a free seat and the wire of a rack. */
#define UI_ART_OK "0178"
#define UI_ART_DOT "0199"
#define UI_ART_WIRE "0190"
/* The shape of OK as an ink, for a tile that has it cut into steel. The weapons have shapes of their own (weapon_icon.h). */
#define UI_ART_INK_OK "ink/ui/" UI_ART_OK

/* The arrows of a selector, pointing left and right: 4 cells wide and 10 tall. */
#define UI_ART_ARROW_LEFT "0195"
#define UI_ART_ARROW_RIGHT "0196"

/* The Controller Pak pages: the two halves of the steel square with the bar on each side of it, the lined glow inside its left
 * and right edge, the boxed icons and the arrows of the name entry. The two upright arrows are one picture. */
#define UI_ART_PAK_FRAME_RIGHT "0004"
#define UI_ART_PAK_FRAME_LEFT "0005"
#define UI_ART_PAK_GLOW_RIGHT "0015"
#define UI_ART_PAK_GLOW_LEFT "0016"
#define UI_ART_PAK_CREATE "0059"
#define UI_ART_PAK_DELETE "0060"
#define UI_ART_PAK_MANAGE "0061"
#define UI_ART_PAK_CARD "0062"
#define UI_ART_PAK_LOAD "0063"
#define UI_ART_ARROWS_UPRIGHT "0184"

/* The leaping figure of UI_ART_PAK_CREATE with its frame, and the skull of the sprite sheets without its green glow, as inks a page
 * draws in a colour of its own (UI_AssetsInk). */
#define UI_ART_FIGURE "ink/ui/" UI_ART_PAK_CREATE
#define UI_ART_SKULL "ink/sprites/0022/f01"

/* The two halves of a chain link, its upright and its cross bar. */
#define UI_ART_LINK_LEFT "0189"
#define UI_ART_LINK_RIGHT "0192"
#define UI_ART_LINK_RING "0197"
#define UI_ART_LINK_UPRIGHT "0198"
/* The two arches of a tall ring. */
#define UI_ART_ARCH_TOP "0194"
#define UI_ART_ARCH_FOOT "0193"
#define UI_ART_LINK_BAR "0200"

#endif
