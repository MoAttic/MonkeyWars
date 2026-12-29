/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The gib sheets of the base characters. The cartridge has 16 bodies on one skeleton and the raptor on another. Each has a
 * sheet of its own, measured on its mesh, and each costume its skin of the cuts. The German cartridge has machines for two of the
 * bodies, with sheets of their own.
 */
#ifndef GIB_CAST_H
#define GIB_CAST_H

#include <stdint.h>

#include "assets/pack_gibs.h"

enum { GIB_CAST_BODIES = 16, GIB_CAST_JOINTS = 22, GIB_RAPTOR_JOINTS = 26, GIB_COSTUMES = 3 };

typedef struct GibWho {
    uint32_t joints;  /* of its model: GIB_CAST_JOINTS or GIB_RAPTOR_JOINTS */
    int32_t body;     /* the variant of the model it shows. The raptor has 0 alone */
    uint32_t costume; /* below GIB_COSTUMES */
    uint32_t triangles; /* of its model, which tell the two figures of a body apart */
} GibWho;

/**
 * Gives the sheet of a base character.
 * @param who The body and the costume it dies in.
 * @param sheet Receives the sheet. Its places count in units of the model from the hips, x to the right hand, y up and z ahead.
 * @param standing Receives a column major matrix for each joint, from the model to that space.
 * @return False for a body that has no sheet. Nothing is written then.
 */
bool GibCast_Sheet(const GibWho *who, GibSheet *sheet, float (*standing)[16]);

/**
 * Gives the skin of the cuts of a base character, which tells whether it is flesh or a machine.
 * @param who The body and the costume it wears.
 * @param skin Receives the skin.
 * @return False for a body that has no sheet. Nothing is written then.
 */
bool GibCast_Skin(const GibWho *who, GibSkin *skin);

#endif
