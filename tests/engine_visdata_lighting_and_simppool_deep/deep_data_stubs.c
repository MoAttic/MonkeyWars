/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Storage for a symbol the linked data names and no test reads.
 */

/* A display list in the linked data holds the address of this player resource. The sanitizer build
 * keeps that list. */
_Alignas(4) unsigned char g_playerModelLighting[24];
