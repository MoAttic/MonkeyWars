#ifndef FRONTEND_PREVIEW_MODEL_IMAGE_H
#define FRONTEND_PREVIEW_MODEL_IMAGE_H
#include "TYPES.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#else
#endif
static inline s32 previewModelImage(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
return (s32)GUEST_GET(g_matchResult5052TextEu[g_languageIndex], char *);
#else
#line 11
return (s32)g_matchResult5052TextEu[g_languageIndex];
#endif
#else
#if __SIZEOF_POINTER__ > 4
return (s32)GUEST_GET_WORD(g_matchResult5052TextDe);
#else
#line 13
return (s32)g_matchResult5052TextDe;
#endif
#line 14
#endif
}
#endif
