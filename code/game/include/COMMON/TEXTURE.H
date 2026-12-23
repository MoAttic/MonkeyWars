#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_TEXTURE_H
#define COMMON_TEXTURE_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
struct SwizzledImageView;
typedef struct SwizzledImageView SwizzledImageView;




extern void XMath_ShutdownMath(void);

struct SwizzledImageView;


extern int g_primitiveRenderFlagSelect30000;



extern int g_combineTexturingEnabled;

extern float g_fullImageTextureCoordinate;










extern s32 g_combineBoundImageWidth;
extern s32 g_combineBoundImageHeight;
extern s32 g_combineImageRequiresChunks;
extern s32 g_combineImageChunkState;
extern s32 g_combineBoundImageMaskComponent;
extern s32 Frontend_HasImageFormatMaskComponent(u8 *);

extern const u8 g_printfLowercaseHexDigits[];
extern const u8 g_formatUppercaseHexDigits[];
extern const u8 g_formatPercentText[];
extern const u8 g_formatSpacePadding[];
extern const u8 g_formatZeroPadding[];

extern f64 g_formatNegativeThreshold;
extern f64 g_formatZeroPrecisionScale;
extern f64 g_formatRoundingNumerator;
extern f64 g_formatScientificFractionDecimalBase;
#if defined(__has_include)
#endif
#endif
