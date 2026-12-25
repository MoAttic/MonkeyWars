/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The lighting overlay of a level: lights.json (motech.lights/1) and atmosphere.json (motech.atmosphere/1), lengths in
 * metres. A cartridge level reads them from levels/NNNN, where the game carries the pair of every arena and a pack or
 * mod file of the same path takes the place of the built in one. A pack arena reads them from its own directory and has
 * no built in pair. Both readers are strict: a missing, unknown or out of range member refuses the document. */
#ifndef PACK_OVERLAY_H
#define PACK_OVERLAY_H

#include <stddef.h>
#include <stdint.h>

#include <motech/pack.h>

#include "renderer/r_rig.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Fills the ambient and lights of rig from a motech.lights/1 document. Its dynamic rig is taken. Its authentic rig is
 * checked and left, since Authentic draws the game's own lighting. MOTECH_OK or MOTECH_ERR_FORMAT. */
int Pack_OverlayParseLights(const void *text, size_t size, R_Rig *rig);
/* Fills the fog, underwater fog, sky and sampling of rig from a motech.atmosphere/1 document. MOTECH_OK or
 * MOTECH_ERR_FORMAT. */
int Pack_OverlayParseAtmosphere(const void *text, size_t size, R_Rig *rig);
/* Loads the rig of level id from vfs, or from the built in overlays when vfs holds neither file. MOTECH_OK,
 * MOTECH_ERR_NOT_FOUND when the level has no overlay, MOTECH_ERR_FORMAT for a bad document or one file without its
 * partner, or the status of the read that failed. */
int Pack_OverlayLoad(MoTechVfs *vfs, uint32_t id, R_Rig *rig);
/* Fills the ambient and lights of rig from the authentic rig of a pack arena's lights.json and leaves the rest of rig
 * zero. MOTECH_OK, MOTECH_ERR_NOT_FOUND when id names no pack arena or the file is absent, MOTECH_ERR_FORMAT for a bad
 * document, or the status of the read that failed. */
int Pack_OverlayLoadAuthentic(MoTechVfs *vfs, uint32_t id, R_Rig *rig);

#ifdef __cplusplus
}
#endif

#endif /* PACK_OVERLAY_H */
