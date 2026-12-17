#include "PORT/STORAGE_VIEW.H"
#ifndef COMMON_LONE_RUNTIME_HEAP_H
#define COMMON_LONE_RUNTIME_HEAP_H
#include "TYPES.H"
extern unsigned char g_runtimeHeap[];
#define g_runtimeHeap STORAGE_VIEW(g_runtimeHeap, char)
#endif
