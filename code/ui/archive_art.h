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
#define UI_ART_CURSORS {"0047", "0045", "0044", "0042"}

/* The round button on the strap of each console. */
#define UI_ART_MEDALLION_LEFT "0100"
#define UI_ART_MEDALLION_RIGHT "0101"

/* The costume badges of each seat. */
#define UI_ART_COSTUMES {{"0160", "0161", "0156"}, {"0157", "0158", "0159"}, {"0166", "0167", "0168"}, {"0163", "0164", "0165"}}

/* The empty socket of a medal. */
#define UI_ART_SOCKET "0180"

/* The OK badge of a rack, the dot of a free seat and the wire of a rack. */
#define UI_ART_OK "0178"
#define UI_ART_DOT "0199"
#define UI_ART_WIRE "0190"

/* The arrows of a selector, pointing left and right: 4 cells wide and 10 tall. */
#define UI_ART_ARROW_LEFT "0195"
#define UI_ART_ARROW_RIGHT "0196"

/* The name plate of a bot, with its badge window and its yellow button, and the badge and the portrait frame of each team. */
#define UI_ART_PLATE "0010"
#define UI_ART_TEAM_BADGES {"0095", "0096", "0097", "0098", "0099"}
#define UI_ART_TEAM_FRAMES {"0042", "0048", "0041", "0047", "0046"}

/* The Controller Pak pages: the two halves of the steel square with the bar on each side of it, the lined glow inside its left
 * and right edge, the boxed icons, the button and the arrows of the name entry. The two upright arrows are one picture. */
#define UI_ART_PAK_FRAME_RIGHT "0004"
#define UI_ART_PAK_FRAME_LEFT "0005"
#define UI_ART_PAK_GLOW_RIGHT "0015"
#define UI_ART_PAK_GLOW_LEFT "0016"
#define UI_ART_PAK_COPY "0058"
#define UI_ART_PAK_CREATE "0059"
#define UI_ART_PAK_DELETE "0060"
#define UI_ART_PAK_MANAGE "0061"
#define UI_ART_PAK_CARD "0062"
#define UI_ART_PAK_LOAD "0063"
#define UI_ART_BUTTON_A "0183"
#define UI_ART_ARROWS_UPRIGHT "0184"

/* The two halves of a chain link, its upright and its cross bar. */
#define UI_ART_LINK_LEFT "0189"
#define UI_ART_LINK_RIGHT "0192"
#define UI_ART_LINK_UPRIGHT "0198"
#define UI_ART_LINK_BAR "0200"

#endif
