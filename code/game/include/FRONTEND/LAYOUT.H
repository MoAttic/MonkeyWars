#include "PORT/PTR_OPS.H"
#line 1
#ifndef FRONTEND_LAYOUT_H
#define FRONTEND_LAYOUT_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/FORMAT.H"
struct MenuWidget;

extern s32 Node_DispatchTypedWidgetEvent(void *element, s32 event, s32 source, s32 parameter, s32 value);




struct IntPair;


struct OwnedImage;





struct MenuWidget;

struct OwnedImage;
struct OwnedImage {
    u8 stream;
    u8 flags;
    s16 width;
    s16 height;
    s16 stride;
    s16 rowCount;
    s16 paletteEntries;
    char padC[4];
    s32 paletteCount;
    void *palette;
#line 69
    void *pixels;
#line 70
    s32 resourceId;
};

struct OwnedImage;













struct OwnedImage;
typedef struct OwnedImage OwnedImage;






#line 140
extern Format g_destinationPixelFormat;
extern Format g_sourcePixelFormat;
extern void *g_writeDestinationColor;
extern void *g_readSourceColor;
extern void *g_writeDestinationIndex;
extern void *g_readSourceIndex;
extern void g_Frontend_WriteDestinationHalfwordPixelAddress(void);
extern void g_Frontend_WriteDestinationThreeBytePixelAddress(void);
extern void g_Frontend_WriteDestinationWordPixelAddress(void);
extern void g_Frontend_WriteDestinationNibbleIndexAddress(void);
extern void g_Frontend_WriteDestinationByteIndexAddress(void);
extern void g_Frontend_ReadSourceHalfwordPixelAddress(void);
extern void g_Frontend_ReadSourceThreeBytePixelAddress(void);
extern void g_Frontend_ReadSourceWordPixelAddress(void);
extern void g_Frontend_ReadSourceNibbleIndexAddress(void);
extern void g_Frontend_ReadSourceByteIndexAddress(void);
extern void g_Frontend_UseHalfwordPixelOffsetAddress(void);
extern void g_Frontend_UseThreeBytePixelOffsetAddress(void);
extern void g_Frontend_UseWordPixelOffsetAddress(void);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
