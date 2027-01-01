/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The picture of the Tiny benchmark, drawn on the processor alone. It takes the command
 * list that the renderer builds for a GPU device (renderer/r_public.h) and follows the same rules
 * for depth, fog, cut outs and blending. It draws what the scene of the benchmark uses and refuses
 * every other state. Only the benchmark and its test link it: the game draws on a GPU.
 */
#ifndef TINY_VIEW_H
#define TINY_VIEW_H

#include <stddef.h>
#include <stdint.h>

#include "renderer/r_public.h"

/** The picture and its depth. Made by Tiny_ViewCreate and freed by Tiny_ViewDestroy. */
typedef struct TinyView TinyView;

/**
 * Makes a picture of a size.
 * @param width Width in pixels, from 1 to TINY_VIEW_EDGE.
 * @param height Height in pixels, from 1 to TINY_VIEW_EDGE.
 * @return The picture, nullptr for another size or without memory.
 */
[[nodiscard]] TinyView *Tiny_ViewCreate(uint32_t width, uint32_t height);

/** The longest side of a picture. */
enum { TINY_VIEW_EDGE = 8192 };

/**
 * Frees a picture.
 * @param view The picture, or nullptr for none.
 */
void Tiny_ViewDestroy(TinyView *view);

/**
 * Draws every pass of a list.
 * @param view The picture.
 * @param list A list that R_Validate accepts.
 * @return True when all of it was drawn. False for a list that is not valid, for a state that this
 * picture does not draw and without memory.
 */
[[nodiscard]] bool Tiny_ViewDraw(TinyView *view, const R_CommandList *list);

/**
 * Gives the pixels of the last draw.
 * @param view The picture.
 * @return Width times height pixels, 0xAABBGGRR from the top left.
 */
const uint32_t *Tiny_ViewPixels(const TinyView *view);

/**
 * Gives the triangles of the last draw that lay in front of the eye and faced it.
 * @param view The picture.
 * @return The count.
 */
size_t Tiny_ViewTriangles(const TinyView *view);

#endif
