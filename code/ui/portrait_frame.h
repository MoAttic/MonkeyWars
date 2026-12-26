/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_PORTRAIT_FRAME_H
#define UI_PORTRAIT_FRAME_H
/* How the bust of a fighter is framed in a 3D bay of the menus, whatever fighter and whatever the shape of the bay.
 *
 * A bust is measured once, from its points as the camera of the menu sees them, and placed for the bay it stands in. The size of
 * a portrait comes from its head, the whole head is in the bay, and the cut edge a bust ends in never shows.
 * Every length is in heights of the picture of the menu camera, x to the right and y down, from the top left of the picture.
 * Pure C: no renderer, no clock and no state. */
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A point of a bust in the picture of the camera and the bone that carries it. */
typedef struct PortraitPoint {
    float x, y;
    uint32_t bone;
} PortraitPoint;

/* The most bones a bust may have. */
enum { PORTRAIT_BONES = 256 };

/* What the framing needs to know of a bust. */
typedef struct PortraitShape {
    float top;    /* the top of the head, with its horns, hat or crest */
    float chin;   /* the lower end of the head */
    float floor;  /* where the bust ends */
    float middle; /* the middle of the head across */
    float width;  /* the width of the head */
    float left, right; /* the sides of the bust as far down as a bay shows it */
} PortraitShape;

/* The part of the picture a bay shows. */
typedef struct PortraitFrame {
    float x, y;   /* the middle */
    float height; /* its width is the height times the shape of the bay */
} PortraitFrame;

/* The part of the frame of a wide bay a fighter is shown by, in shares of the bay from its top left. The height follows the width,
 * so the part has the shape of the bay. */
typedef struct PortraitCrop {
    float left, top, width;
} PortraitCrop;

/* Measures a bust. The triangles are the indices, three at a time. axis is the line across the picture the cartridge puts the
 * faces of this bay on, and panel the width of its panel there.
 * The head is the highest large part near the axis with what sits on it. A bust with something higher over that part has no head
 * of its own, and its upper part counts as the head.
 * Answers MOTECH_OK, or MOTECH_ERR_INVALID for a null pointer, no triangle, an index or a bone out of range, or a point that is not
 * finite, or MOTECH_ERR_NOT_FOUND for a bust with nothing near the axis. A refusal leaves out unchanged. */
[[nodiscard]] int Portrait_Measure(const PortraitPoint *points, uint32_t count, const uint16_t *indices, uint32_t index_count,
                                   float axis, float panel, PortraitShape *out);

/* Places a measured bust in a bay. aspect is the width of the bay divided by its height.
 * Answers MOTECH_OK, or MOTECH_ERR_INVALID for a null pointer, an aspect that is not finite and positive or a shape with no size.
 * A refusal leaves out unchanged. */
[[nodiscard]] int Portrait_Place(const PortraitShape *shape, float aspect, PortraitFrame *out);

/* Moves a frame in on a part of itself. aspect is the width of the bay divided by its height, and share how much of the way it
 * goes, from 0 for the frame as it is to 1 for the whole part, so a bay that slides open moves in as it opens.
 * Answers MOTECH_OK, or MOTECH_ERR_INVALID for a null pointer, an aspect that is not finite and positive, a share outside 0 to 1 or
 * a part with no width or outside the bay. A refusal leaves the frame unchanged. */
[[nodiscard]] int Portrait_Crop(PortraitFrame *frame, const PortraitCrop *crop, float aspect, float share);

#ifdef __cplusplus
}
#endif
#endif
