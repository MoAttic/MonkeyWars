#ifndef GAMEFLOW_GAMEFLOW_H
#define GAMEFLOW_GAMEFLOW_H
#include "COMMON/RESULTS.H"
#include "RENDER/VISIBLE_EFFECT_NODE_VIEWS.H"
extern void *GetPackSection(void *table, s32 index);
extern s32 GetPackSectionOffsetAndSize(s32 directoryAddress, s32 sectionIndex, s32 *sectionSizeOut);
extern void GetPackBaseAndSize(int *directory, int * *packBaseOut, int *packSizeOut);
extern int GetRecordBlockSize(int *recordHeader);
extern void GetChunkStorage(void *, void * *, s32 *);
extern void *GetChunkPayload(int *, int *);
extern void TransposeRecords(void *sourceBlock, void *destinationBlock, s32 copyBack);
extern void UpdateEffectPool(EffectSlotPool *world);
extern void InitializeEffectSlot(struct EffectSlot *effectSlot);
extern void UpdateEffectMotionAndBounds(SceneEffect *effect);
extern void DrawVisibleEffects(char *effectPool, char *view);
extern void *AllocateActorFromPool(EffectSlotPool *);

#include "TYPES.H"
#include "COMMON/WORLD.H"
void CollectVisibleEffectNodes(EffectSlotPool *effectPool, Shared_World *world);
s32 GetPackSectionSize(s32 *table, s32 index);
s32 GetPackSize(s32 *bitSet);
int GetDirectoryEntry(int *directory, int bankOffset, int level);
s32 LocatePackSection(void *directory, s32 bankOffset, s32 sectionIndex, s32 *sectionSizeOut);
void *GetSizedPackSection(void * packAddress, s32 sectionIndex, s32 *sectionSizeOut);
#endif
