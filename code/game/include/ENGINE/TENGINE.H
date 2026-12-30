#ifndef ENGINE_TENGINE_H
#define ENGINE_TENGINE_H
#include "TYPES.H"
struct ResourceLoadRequest;
extern void Textload_PrepareTextureVariation(uintptr_t argument, struct ResourceLoadRequest *loadRequest);
extern s32 g_artsendTextureFrameSelection;
extern s32 g_artsendActionMappingSelection;
extern s32 g_artsendTextureResetWordOne;

void Tengine_UpdateArtsendTexturePreview(void);
#endif
