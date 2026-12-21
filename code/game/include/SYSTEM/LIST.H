#ifndef SYSTEM_LIST_H
#define SYSTEM_LIST_H
#include "TYPES.H"
#include "COMMON/S1.H"

void List_PrependIntrusive(void *list, void *node);
extern IntrusiveList g_resourceAvailableRequests;
extern IntrusiveList g_resourcePendingRequests, g_resourceCompletionRequests, g_resourcesByAddress;

extern void List_InsertBeforeIntrusive(void *list, void *anchorNode, void *insertedNode);
extern void List_InsertAfterIntrusive(void *list, void *anchorNode, void *insertedNode);
extern void List_DropIntrusiveTail(IntrusiveList *list);
extern void List_TraverseIntrusiveNodes(IntrusiveList *list);
extern void List_MoveIntrusiveToHead(void *list, void *nodeToMove);
extern void List_MoveIntrusiveToTail(void *list, void *nodeToMove);
extern void List_RemoveIntrusive(void *list, void *node);
extern void *List_CountIntrusiveNodes(void *intrusiveList);
extern int List_ContainsIntrusiveNode(IntrusiveList *list, void *wantedNode);
#endif
