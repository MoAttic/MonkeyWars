#ifndef COMMON_MESSAGESEMAPHORE_H
#define COMMON_MESSAGESEMAPHORE_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"





extern int g_xplusSortPartitionThreshold;



extern int g_xplusRandomState;



extern int g_xplusSortMedianThreshold;




extern int g_xplusSortElementSize;



#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_xplusSortComparator;
#else
#line 27
extern signed int ( *g_xplusSortComparator)(char *, char *);
#endif
#endif
