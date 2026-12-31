/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the preview seam asks of the test and the test of the seam. */
#ifndef LIFECYCLE_PREVIEW_SEAM_H
#define LIFECYCLE_PREVIEW_SEAM_H

#include <stddef.h>
#include <stdint.h>

typedef struct Vector {
    float x, y, z;
} Vector;

void Seam_NoteInt(int64_t value);
void Seam_NoteFloat(float value);
void Seam_NoteBytes(const void *bytes, size_t size);
int Seam_Locks(void);

void Test_InitActor(void *actor);
void Test_NotePoseStep(float step);
void Test_NoteDrawnActor(const void *actor);
void *Test_FindActorDefinition(int32_t id, int32_t kind);
void *Test_GetModelDefinition(int index);
void Test_SetItemModel(void *item, int32_t model);
void Test_SetItemFlags(void *item, int32_t flags);

#endif
