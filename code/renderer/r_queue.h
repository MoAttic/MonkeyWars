/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_QUEUE_H
#define R_QUEUE_H
#include "r_list.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Each frame slot owns an ordered sequence of native draw items. Taking a scene transfers
 * ownership to the host, which releases the items after interpolation and presentation. */
typedef struct {
    R_List items;
    uint32_t surface;
    uint32_t tick;
} R_Scene;

void R_QueueBegin(const void *root);
void R_QueueFrameTarget(uint32_t surface, uint32_t tick16, uint16_t width, uint16_t height);
bool R_QueueTakeScene(const void *root, R_Scene *out);
void R_QueueUIAnchor(uint8_t edge, bool panel);
void R_QueuePreview(bool active);
void R_QueueUI(uint64_t draw);
void R_QueueDraw(const void *key, uint64_t id);
void R_QueueFill(const void *key, uint32_t r, uint32_t g, uint32_t b, uint32_t a,
                 uint32_t left, uint32_t top, uint32_t right, uint32_t bottom);
void R_QueueTexrect(const void *key, R_TexRect rect);
void R_QueueSpan(const void *key, uint32_t kind, uint32_t data);
void R_QueueDepthClear(const void *key);
void R_QueueReset(void);

#ifdef __cplusplus
}
#endif
#endif
