/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_PREVIEW_BAY_H
#define UI_PREVIEW_BAY_H
/* A 3D bay of the menus: where it is, how wide it is, what part of the picture of the menu camera it shows and how the camera is
 * laid over the target for that. Character Select, the loadout, the pause and the mission tree all frame their fighters by it, the
 * fighters of the cartridge as well as pack characters.
 *
 * The cartridge drew every preview through the one full screen camera of the menu and cut each to its panel, so the model
 * positions of its tables only stand inside a panel under that camera. A bay keeps that camera and moves its picture.
 * Lengths of the picture are in its heights, x to the right and y down, from its top left.
 * Pure C: no renderer, no clock and no state. */
#include "motech/status.h"
#include "motech/viewport.h"

#include "mwui_menu.h"
#include "preview_shape.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The menu grid the panels of the cartridge are written on, whose picture the camera shows at 4:3. */
#define PREVIEW_GRID_COLUMNS 284.0f
#define PREVIEW_GRID_ROWS 222.0f
#define PREVIEW_PICTURE (4.0f / 3.0f)

/** The two widths of a bay: the one of the cartridge, and twice that. A bay that slides open is between them. */
typedef enum PreviewBayWidth { PREVIEW_BAY_NARROW, PREVIEW_BAY_WIDE, PREVIEW_BAY_WIDTHS } PreviewBayWidth;

/** The seats whose bays the mission tree and the pause show, the upper one and the lower one. */
typedef enum PreviewBaySeat { PREVIEW_BAY_UPPER = 0, PREVIEW_BAY_LOWER = 2 } PreviewBaySeat;

/** How a bay of one width frames a fighter. */
typedef struct PreviewBayRule {
    float across; /* its width, in widths of a bay of the cartridge as tall */
    float trim;   /* the most each side of a head may lose, as a share of the head */
    float bare;   /* the share of the bay that may stay empty before a head loses anything */
} PreviewBayRule;

/** The part of the picture a bay shows. */
typedef struct PreviewFrame {
    float x, y;   /* the middle */
    float height; /* its width is the height times the shape of the bay */
} PreviewFrame;

/** A bay. */
typedef struct PreviewBay {
    MoTechViewportSize target;
    MoTechViewportRect box; /* in target pixels */
    MwuiRect panel;         /* the panel of the cartridge for this seat, in picture heights */
    PreviewBayRule rule;    /* narrow, wide or between them */
    PreviewFrame frame;     /* what it shows */
    MoTechSubViewportFit fit; /* how the camera is laid over the target to show it */
} PreviewBay;

/** The fighter of a bay: the bust of one of the cartridge, or a pack character. */
typedef struct PreviewSubject {
    const PreviewShape *bust; /* nullptr for a pack character, which stands to its size in the panel (PreviewBay_Stand) */
    float aside, up;          /* how far its pack moves a pack character right and up, in widths and heights of the panel */
} PreviewSubject;

/** A pack character on its feet, in metres, and what its pack adds to its crop. */
typedef struct PreviewFigure {
    float head;      /* the height of its head tag */
    float crown;     /* what stands over the tag */
    float zoom;      /* 1 for its own crop, more comes closer */
    float right, up; /* a move in shares of the width and the height of the panel */
} PreviewFigure;

/** Where a pack character stands in the picture of the camera. */
typedef struct PreviewStand {
    float x, y;  /* its head tag */
    float metre; /* the length of a metre */
} PreviewStand;

/**
 * Opens a bay: finds its rule from the shape of its box. It shows nothing yet.
 * @param target The target.
 * @param box The box of the bay, in target pixels.
 * @param panel The panel of the cartridge for its seat, in cells of the menu grid.
 * @param out Receives the bay. A refusal leaves it unchanged, as for each call below.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null pointer or a target, a box or a panel with no size.
 */
[[nodiscard]] int PreviewBay_Open(MoTechViewportSize target, MwuiRect box, MwuiRect panel, PreviewBay *out);

/**
 * Opens a bay that shows the whole picture of the camera in a box, edge for edge, as the models in front of a page stand.
 * @param target The target.
 * @param box The box, in target pixels.
 * @param out Receives the bay.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null pointer or a target or a box with no size.
 */
[[nodiscard]] int PreviewBay_OpenPage(MoTechViewportSize target, MwuiRect box, PreviewBay *out);

/**
 * Tells how much larger a fighter stands in a bay than in one of the cartridge as tall. The cartridge fills its narrow bays from
 * side to side. A head grows by the root of what a bay is wider, so it keeps its share of the surface of the bay and the
 * shoulders run past both sides.
 * @param bay The bay.
 * @return 1 for a narrow bay, the root of two for a wide one.
 */
[[nodiscard]] float PreviewBay_Closer(const PreviewBay *bay);

/**
 * Shows a fighter in a bay. The size of a bust comes from its head, the whole head is in the bay, and the cut edge a bust ends in
 * never shows. A pack character is shown in the part of its panel around the head.
 * @param bay The open bay, which receives the frame and the fit.
 * @param subject The fighter.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null pointer or a shape with no size.
 */
[[nodiscard]] int PreviewBay_Show(PreviewBay *bay, const PreviewSubject *subject);

/**
 * Lays the camera over the target so that a bay shows a part of its picture. The part may reach past the picture on any side or
 * lie wholly beside it: the whole picture is laid where it belongs, and the bay cuts it.
 * @param bay The open bay, which receives the frame and the fit.
 * @param frame The part.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null pointer or a part at no place or with no size.
 */
[[nodiscard]] int PreviewBay_ShowFrame(PreviewBay *bay, PreviewFrame frame);

/**
 * Finds where a pack character stands so that its bust fills the panel of its bay, whatever its size.
 * @param bay The open bay.
 * @param figure The character.
 * @param out Receives the place.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null pointer or a character with no height or no zoom.
 */
[[nodiscard]] int PreviewBay_Stand(const PreviewBay *bay, const PreviewFigure *figure, PreviewStand *out);

#ifdef __cplusplus
}
#endif
#endif
