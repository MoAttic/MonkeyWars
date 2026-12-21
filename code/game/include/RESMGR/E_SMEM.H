#ifndef RESMGR_E_SMEM_H
#define RESMGR_E_SMEM_H
#include "COMMON/RECORD.H"
extern uintptr_t ESmem_AllocateFrameHeapLow(s32 byteCount);
extern void ESmem_RestoreFrameHeapMark(void);
#endif
