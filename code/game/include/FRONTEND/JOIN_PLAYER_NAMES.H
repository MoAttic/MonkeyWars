#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef FRONTEND_JOIN_PLAYER_NAMES_H
#define FRONTEND_JOIN_PLAYER_NAMES_H
#include "TYPES.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#if __SIZEOF_POINTER__ > 4
typedef struct JoinNameEntry { N64cGuestPtr names; s32 pad; } JoinNameEntry;
#else
#line 5
typedef struct JoinNameEntry { u8 **names; s32 pad; } JoinNameEntry;
#endif
#line 6
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_characterPreviewTextReferenceEu1[], g_slotSelectionTextReferenceEu4[];
#else
#line 7
extern u8 *g_characterPreviewTextReferenceEu1[], *g_slotSelectionTextReferenceEu4[];
#endif
extern JoinNameEntry g_joinPlayerNamesLocalized[];
#else
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_characterPreviewTextReferenceShared1[], g_slotSelectionTextReferenceShared3[];
#else
#line 10
extern u8 *g_characterPreviewTextReferenceShared1[], *g_slotSelectionTextReferenceShared3[];
#endif
extern JoinNameEntry g_joinPlayerNamesDefault[];
#endif
static inline u8 *joinName15(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(g_characterPreviewTextReferenceEu1[g_languageIndex], u8 *);
#else
#line 15
    return g_characterPreviewTextReferenceEu1[g_languageIndex];
#endif
#else
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(g_characterPreviewTextReferenceShared1[0], u8 *);
#else
#line 17
    return g_characterPreviewTextReferenceShared1[0];
#endif
#endif
}
static inline u8 *joinName16(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(g_slotSelectionTextReferenceEu4[g_languageIndex], u8 *);
#else
#line 22
    return g_slotSelectionTextReferenceEu4[g_languageIndex];
#endif
#else
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(g_slotSelectionTextReferenceShared3[0], u8 *);
#else
#line 24
    return g_slotSelectionTextReferenceShared3[0];
#endif
#endif
}
static inline u8 *joinTeamName(s32 index) {
#if __SIZEOF_POINTER__ > 4
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return GUEST_PTR(GUEST_GET(g_joinPlayerNamesLocalized[index].names, u32 *)[g_languageIndex], u8 *);
#else
    return GUEST_PTR(*GUEST_GET(g_joinPlayerNamesDefault[index].names, u32 *), u8 *);
#endif
#else
#line 28
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return g_joinPlayerNamesLocalized[index].names[g_languageIndex];
#else
    return *g_joinPlayerNamesDefault[index].names;
#endif
#endif
#line 33
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_FRONTEND_JOIN_PLAYER_NAMES_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_FRONTEND_JOIN_PLAYER_NAMES_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
