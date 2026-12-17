#include "PORT/STORAGE_VIEW.H"
#ifndef ACHIEVE_MODELPREVIEWSCREEN_H
#define ACHIEVE_MODELPREVIEWSCREEN_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/MENU_SCREEN_SETUP.H"



#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_resultsModelPreviewScreen;
#else
#line 12
extern GUEST_PTR_FIELD(void *) g_resultsModelPreviewScreen;
#define g_resultsModelPreviewScreen STORAGE_VIEW(g_resultsModelPreviewScreen, ModelPreviewScreen *)
#endif

extern s32 Model_SetPreviewModel(void *,s32);


#if defined(VERSION_DE)
enum { RESULTS_MODEL_PREVIEW_IMAGE_WIDGET_ID = 638, PREVIEW_ID_SHIFT = 0 };
#elif defined(VERSION_EU_X)
enum { RESULTS_MODEL_PREVIEW_IMAGE_WIDGET_ID = 647, PREVIEW_ID_SHIFT = 9 };
#else
enum { RESULTS_MODEL_PREVIEW_IMAGE_WIDGET_ID = 642, PREVIEW_ID_SHIFT = 4 };
#endif
#endif
