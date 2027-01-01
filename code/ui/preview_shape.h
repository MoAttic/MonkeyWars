/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_PREVIEW_SHAPE_H
#define UI_PREVIEW_SHAPE_H
/* What the framing of a 3D bay needs to know of the bust of a fighter of the cartridge, whatever fighter.
 *
 * A bust is measured once, from its points as the camera of the menu sees them. preview_bay.h frames it for its bay.
 * Every length is in heights of the picture of the menu camera, x to the right and y down, from the top left of the picture.
 * Pure C: no renderer, no clock and no state. */
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** A point of a bust in the picture of the camera and the bone that carries it. */
typedef struct PreviewPoint {
    float x, y;
    uint32_t bone;
} PreviewPoint;

/** The most bones a bust may have. */
enum { PREVIEW_BONES = 256 };

/** A bust as the camera sees it. The triangles are the indices, three at a time. A point none of them uses counts for nothing. */
typedef struct PreviewMesh {
    const PreviewPoint *points;
    const uint16_t *indices;
    uint32_t count, index_count;
} PreviewMesh;

/** What the framing needs to know of a bust. */
typedef struct PreviewShape {
    float top;    /* the top of the head, with its horns, hat or crest and what stands over it */
    float chin;   /* the lower end of the head */
    float floor;  /* where the bust ends */
    float middle; /* the middle of the head across */
    float width;  /* the width of the head */
    float left, right; /* the sides of the bust down to its floor */
    bool swarm;        /* many bodies with no one head: the box above is that of everything shown, and all of it stays in the bay */
} PreviewShape;

/**
 * Measures a bust. The head is the highest large part near the axis with what sits on it. A bust with something higher over that
 * part has no head of its own, and its upper part counts as the head.
 * @param bust The bust.
 * @param axis The line across the picture the cartridge puts the faces of this bay on.
 * @param panel The width of its panel there.
 * @param out Receives the shape. A refusal leaves it unchanged.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null pointer, no triangle, an index or a bone out of range or
 *         a point that is not finite, or MOTECH_ERR_NOT_FOUND for a bust with nothing near the axis.
 */
[[nodiscard]] int PreviewShape_Measure(const PreviewMesh *bust, float axis, float panel, PreviewShape *out);

/**
 * Measures a swarm: the box of everything it shows, as it has no head of its own to frame by.
 * @param bust The swarm.
 * @param out Receives the shape. A refusal leaves it unchanged.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null pointer, no triangle, an index or a bone out of range or
 *         a point that is not finite, or MOTECH_ERR_NOT_FOUND for a swarm with no width or height.
 */
[[nodiscard]] int PreviewShape_MeasureSwarm(const PreviewMesh *bust, PreviewShape *out);

/**
 * Tells whether a shape has a head with a width, over a chin and a floor.
 * @param shape The shape.
 * @return True when it does.
 */
[[nodiscard]] bool PreviewShape_HasSize(const PreviewShape *shape);

#ifdef __cplusplus
}
#endif
#endif
