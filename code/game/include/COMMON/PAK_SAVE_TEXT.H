#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_PAK_SAVE_TEXT_H
#define COMMON_PAK_SAVE_TEXT_H
#include "COMMON/ITEMRECAT20V1.H"
/* Localized Controller Pak note metadata and result dialog resources. */
#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern struct MenuSettings g_gameSettings;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakProfileGameNames[], g_pakSnapshotGameNames[], g_pakLegacySnapshotGameNames[];
#else
#line 7
extern char *g_pakProfileGameNames[], *g_pakSnapshotGameNames[], *g_pakLegacySnapshotGameNames[];
#endif
extern char g_pakNoSpaceDialogEu[], g_pakSaveSuccessDialogEu[], g_pakSaveErrorDialogEu[];
#if __SIZEOF_POINTER__ > 4
static __inline__ char *rw_pak_save_name(void) { return GUEST_GET(g_pakProfileGameNames[g_gameSettings.language], char *); }
#else
#line 9
static __inline__ char *rw_pak_save_name(void) { return g_pakProfileGameNames[g_gameSettings.language]; }
#endif
/* Note titles are indexed through the menu settings view, the game code straight from its table:
 * both shapes are what the PAL save code compiles from (Snapshot_SaveControllerRecord, Snapshot_SaveSnapshotAndClose). */
static __inline__ struct MenuSettings *rw_pak_settings(void) { return &g_gameSettings; }
#if __SIZEOF_POINTER__ > 4
#define RW_PAK_RECORD_TITLE GUEST_GET(g_pakProfileGameNames[rw_pak_settings()->language], char *)
#define RW_PAK_SNAPSHOT_TITLE GUEST_GET(g_pakSnapshotGameNames[rw_pak_settings()->language], char *)
#define RW_PAK_GAME_CODE GUEST_GET(g_pakLegacySnapshotGameNames[g_gameSettings.language], char *)
#else
#line 14
#define RW_PAK_RECORD_TITLE (g_pakProfileGameNames[rw_pak_settings()->language])
#define RW_PAK_SNAPSHOT_TITLE (g_pakSnapshotGameNames[rw_pak_settings()->language])
#define RW_PAK_GAME_CODE (g_pakLegacySnapshotGameNames[g_gameSettings.language])
#endif
static __inline__ char *rw_pak_no_space_dialog(void) { return g_pakNoSpaceDialogEu; }
static __inline__ char *rw_pak_save_success_dialog(void) { return g_pakSaveSuccessDialogEu; }
static __inline__ char *rw_pak_save_error_dialog(void) { return g_pakSaveErrorDialogEu; }
#else
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakProfileGameNameFixed, g_pakLegacySnapshotGameNameFixed;
#else
#line 20
extern char *g_pakProfileGameNameFixed, *g_pakLegacySnapshotGameNameFixed;
#endif
extern char g_pakNoSpaceDialog[], g_pakSaveSuccessDialog[], g_pakSaveErrorDialog[];
#if __SIZEOF_POINTER__ > 4
static __inline__ char *rw_pak_save_name(void) { return GUEST_GET(g_pakProfileGameNameFixed, char *); }
#else
#line 22
static __inline__ char *rw_pak_save_name(void) { return g_pakProfileGameNameFixed; }
#endif
/* Controller Pak note header strings, four pointers in a row: "RAGE WARS", "TUROK 2", company "51",
 * game code "NRWE". The titles are read as members of this view; a member read through the getter is
 * a cheap reg+offset load that expand_call passes straight into its argument register. */
typedef struct PakNoteHeader {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr recordTitle;
#else
#line 27
    char *recordTitle;   /* g_pakProfileGameNameFixed */
#endif
#line 28
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr snapshotTitle;
#else
#line 28
    char *snapshotTitle; /* g_pakSnapshotGameNameFixed */
#endif
#line 29
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr companyCode;
#else
#line 29
    char *companyCode;   /* g_pakCompanyCodeFixed */
#endif
#line 30
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr gameCode;
#else
#line 30
    char *gameCode;      /* g_pakLegacySnapshotGameNameFixed */
#endif
#line 31
} PakNoteHeader;
static __inline__ PakNoteHeader *rw_pak_note_header(void) { return (PakNoteHeader *)&g_pakProfileGameNameFixed; }
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakSnapshotGameNameFixed;
#define RW_PAK_RECORD_TITLE GUEST_GET(g_pakProfileGameNameFixed, char *)
#define RW_PAK_SNAPSHOT_TITLE GUEST_GET(g_pakSnapshotGameNameFixed, char *)
#define RW_PAK_GAME_CODE GUEST_GET(g_pakLegacySnapshotGameNameFixed, char *)
#else
#line 33
#define RW_PAK_RECORD_TITLE (rw_pak_note_header()->recordTitle)
#define RW_PAK_SNAPSHOT_TITLE (rw_pak_note_header()->snapshotTitle)
#define RW_PAK_GAME_CODE (g_pakLegacySnapshotGameNameFixed)
#endif
#line 36
static __inline__ char *rw_pak_no_space_dialog(void) { return g_pakNoSpaceDialog; }
static __inline__ char *rw_pak_save_success_dialog(void) { return g_pakSaveSuccessDialog; }
static __inline__ char *rw_pak_save_error_dialog(void) { return g_pakSaveErrorDialog; }
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_PAK_SAVE_TEXT_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_PAK_SAVE_TEXT_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
