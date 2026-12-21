#ifndef COMMON_OBJRECAT20V1_H
#define COMMON_OBJRECAT20V1_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"


struct RecordOutputFieldsView;
typedef struct RecordOutputFieldsView RecordOutputFieldsView;



extern void SetFrameDirection(void *frame, void *direction);


struct RecordOutputFieldsView;

extern void OnFrameComplete(void *schedule);

extern void ClearFrameDirection(void *frame);


#endif
