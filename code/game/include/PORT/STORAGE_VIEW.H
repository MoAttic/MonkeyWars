#ifndef PORT_STORAGE_VIEW_H
#define PORT_STORAGE_VIEW_H
/* Linker-owned guest symbols can contain several overlaid records. Keep one
 * storage declaration across units and interpret its address at the use site.
 * __typeof__ also handles arrays without decaying them to host pointers. */
#define STORAGE_VIEW(symbol, ...) (*(__typeof__(__VA_ARGS__) *)(void *)&(symbol))
#endif
