#ifndef MENU_ITEMS_BATCH_BATCH_H
#define MENU_ITEMS_BATCH_BATCH_H
#include "TYPES.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"

void Batch_InitEntryBatch(EntryBlock *batch, s32 *entries, s32 count);
void Batch_InitSlotPool(SlotPool *pool, void *resource);
#endif
