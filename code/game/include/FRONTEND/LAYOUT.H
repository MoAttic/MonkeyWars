#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef FRONTEND_LAYOUT_H
#define FRONTEND_LAYOUT_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/FORMAT.H"
struct MenuWidget;

extern s32 Node_DispatchTypedWidgetEvent(void *element, s32 event, s32 source, s32 parameter, s32 value);




struct Layout;
typedef struct Layout Layout;



struct GridList;
struct GridList {
    char pad0[0x48];
    u8 columns;
    u8 rows;
};

struct EntryFrontendSetGridCellValues;
struct IntPair;
struct EntryFrontendSetGridCellValues {
    char pad_00[0x44];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr cells;
#else
#line 29
    struct IntPair *cells;
#endif
#line 30
    u8 pad_48[3];
    u8 width;
};

struct OwnedImage;



struct ObjectFrontendDestroyGridList;
struct ObjectFrontendDestroyGridList {
    char pad[0x44];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr child;
#else
#line 41
    void *child;
#endif
#line 42
};

struct Layout;
struct Layout {
    s32 pad0[5];
    u16 x;
    u16 y;
    u16 width;
    u16 height;
    s32 pad1C[4];
};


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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr palette;
#else
#line 68
    void *palette;
#endif
#line 69
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr pixels;
#else
#line 69
    void *pixels;
#endif
#line 70
    s32 resourceId;
};

struct OwnedImage;

struct t_dltext;
typedef struct t_dltext sm_dltext;

struct t_dltext;
struct t_dltext {
    Layout Hdr;
    u8 Font;
    u8 FontClut;
    u8 FontHighlighted;
    u8 FontHighlightedClut;
    s32 pad30[2];
    s32 pString;
};


struct GridList;
typedef struct GridList GridList;

struct EntryFrontendSetGridDimensionArrays;
struct EntryFrontendSetGridDimensionArrays {
    char pad[0x58];
    s32 first;
    s32 second;
};


struct EntryFrontendSetGridCellValues;
typedef struct EntryFrontendSetGridCellValues EntryFrontendSetGridCellValues;



struct sm_dllistbox;
struct sm_dllistbox {
    Layout layout;
    s32 pad2C[6];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr contents;
#else
#line 110
    s32 *contents;
#endif
#line 111
    char pad48[3];
    u8 columns;
    u8 selectedRow;
    u8 selectedCol;
    u8 rowScroll;
    u8 colScroll;
    u8 headerRows;
    u8 headerCols;
    u8 headerFg;
    u8 headerBg;
    u8 fg;
    u8 bg;
    u8 selectedFg;
    u8 selectedBg;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widths;
#else
#line 125
    s32 *widths;
#endif
#line 126
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr heights;
#else
#line 126
    s32 *heights;
#endif
#line 127
};


struct OwnedImage;
typedef struct OwnedImage OwnedImage;



struct sm_dllistbox;
typedef struct sm_dllistbox sm_dllistbox;


#if __SIZEOF_POINTER__ > 4
typedef struct ImageDescriptor { u8 format; char pad1[7]; s16 width; char padA[0xA]; N64cGuestPtr pixels; N64cGuestPtr palette; } ImageDescriptor;
#else
#line 139
typedef struct ImageDescriptor { u8 format; char pad1[7]; s16 width; char padA[0xA]; void *pixels, *palette; } ImageDescriptor;
#endif
#line 140
extern Format g_destinationPixelFormat;
extern Format g_sourcePixelFormat;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_writeDestinationColor;
#else
#line 192
extern void (*g_writeDestinationColor)(void);
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_readSourceColor;
#else
#line 193
extern void (*g_readSourceColor)(void);
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_writeDestinationIndex;
#else
#line 194
extern void (*g_writeDestinationIndex)(void);
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_readSourceIndex;
#else
#line 195
extern void (*g_readSourceIndex)(void);
#endif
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
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_FRONTEND_LAYOUT_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_FRONTEND_LAYOUT_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
