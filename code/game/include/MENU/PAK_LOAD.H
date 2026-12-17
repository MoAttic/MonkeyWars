#include "PORT/STORAGE_VIEW.H"
#ifndef MENU_PAK_LOAD_H
#define MENU_PAK_LOAD_H
#include "COMMON/RECORDRECAT1C.H"
#include "COMMON/LONE/g_pakDefaultPreviewTypeLabel.H"
#include "COMMON/PAK_MENU.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
extern struct Saved g_pakControllerRecord;
#undef g_playerViewRenderContext
extern unsigned char g_playerViewRenderContext[];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, Shared_MenuData)
#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern struct Saved g_pakLoadedProfileEuropean;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakProfileGameNames[], g_pakSnapshotGameNames[], g_pakCompanyCodes[], g_pakLegacySnapshotGameNames[], g_pakDefaultNoteNamesLocalized[];
extern N64cGuestPtr g_localizedPakStatusHeading[];
extern struct Dialog g_pakLoadedBlockDialogEuropean, g_pakSelectedBlockDialogEuropean, g_pakLoadedProfileDialogEuropean, g_pakSelectedProfileDialogEuropean, g_pakOtherNoteDialogEuropean, g_pakLoadErrorDialogEuropean;
static __inline__ char *rw_pak_profile_name(Shared_Game *settings) { return GUEST_GET(g_pakProfileGameNames[settings->language], char *); }
static __inline__ char *rw_pak_block_name(Shared_Game *settings) { return GUEST_GET(g_pakSnapshotGameNames[settings->language], char *); }
static __inline__ char *rw_pak_company(Shared_Game *settings) { return GUEST_GET(g_pakCompanyCodes[settings->language], char *); }
static __inline__ char *rw_pak_game_code(Shared_Game *settings) { return GUEST_GET(g_pakLegacySnapshotGameNames[settings->language], char *); }
static __inline__ char *rw_pak_invalid_name(Shared_Game *settings) { return GUEST_GET(g_pakDefaultNoteNamesLocalized[settings->language], char *); }
static __inline__ u8 *rw_pak_note_text(Shared_Game *settings) { return GUEST_GET(g_localizedPakStatusHeading[settings->language], u8 *); }
#else
#line 11
extern char *g_pakProfileGameNames[], *g_pakSnapshotGameNames[], *g_pakCompanyCodes[], *g_pakLegacySnapshotGameNames[], *g_pakDefaultNoteNamesLocalized[];
extern u8 *g_localizedPakStatusHeading[];
extern struct Dialog g_pakLoadedBlockDialogEuropean, g_pakSelectedBlockDialogEuropean, g_pakLoadedProfileDialogEuropean, g_pakSelectedProfileDialogEuropean, g_pakOtherNoteDialogEuropean, g_pakLoadErrorDialogEuropean;
static __inline__ char *rw_pak_profile_name(Shared_Game *settings) { return g_pakProfileGameNames[settings->language]; }
static __inline__ char *rw_pak_block_name(Shared_Game *settings) { return g_pakSnapshotGameNames[settings->language]; }
static __inline__ char *rw_pak_company(Shared_Game *settings) { return g_pakCompanyCodes[settings->language]; }
static __inline__ char *rw_pak_game_code(Shared_Game *settings) { return g_pakLegacySnapshotGameNames[settings->language]; }
static __inline__ char *rw_pak_invalid_name(Shared_Game *settings) { return g_pakDefaultNoteNamesLocalized[settings->language]; }
static __inline__ u8 *rw_pak_note_text(Shared_Game *settings) { return g_localizedPakStatusHeading[settings->language]; }
#endif
static __inline__ struct Dialog *rw_pak_loaded_block_dialog(void) { return &g_pakLoadedBlockDialogEuropean; }
static __inline__ struct Dialog *rw_pak_selected_block_dialog(void) { return &g_pakSelectedBlockDialogEuropean; }
static __inline__ struct Dialog *rw_pak_loaded_profile_dialog(void) { return &g_pakLoadedProfileDialogEuropean; }
static __inline__ struct Dialog *rw_pak_selected_profile_dialog(void) { return &g_pakSelectedProfileDialogEuropean; }
static __inline__ struct Dialog *rw_pak_other_note_dialog(void) { return &g_pakOtherNoteDialogEuropean; }
static __inline__ struct Dialog *rw_pak_load_error_dialog(void) { return &g_pakLoadErrorDialogEuropean; }
static __inline__ struct Saved *rw_pak_loaded_profile(void) { return &g_pakLoadedProfileEuropean; }
#else
extern struct Saved g_pakLoadedProfile;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakProfileGameNameFixed, g_pakSnapshotGameNameFixed, g_pakLegacySnapshotGameNameFixed, g_pakDefaultNoteNameFixed;
extern N64cGuestPtr g_pakCompanyCodeFixed;
extern struct Dialog g_pakLoadedBlockDialog, g_pakSelectedBlockDialog, g_pakLoadedProfileDialog, g_pakSelectedProfileDialog, g_pakOtherNoteDialog, g_pakLoadErrorDialog;
static __inline__ char *rw_pak_profile_name(Shared_Game *settings) { return GUEST_GET(g_pakProfileGameNameFixed, char *); }
static __inline__ char *rw_pak_block_name(Shared_Game *settings) { return GUEST_GET(g_pakSnapshotGameNameFixed, char *); }
static __inline__ char *rw_pak_company(Shared_Game *settings) { return GUEST_GET(g_pakCompanyCodeFixed, char *); }
static __inline__ char *rw_pak_game_code(Shared_Game *settings) { return GUEST_GET(g_pakLegacySnapshotGameNameFixed, char *); }
static __inline__ char *rw_pak_invalid_name(Shared_Game *settings) { return GUEST_GET(g_pakDefaultNoteNameFixed, char *); }
static __inline__ u8 *rw_pak_note_text(Shared_Game *settings) { return GUEST_GET(g_pakDefaultPreviewTypeLabel, u8 *); }
#else
#line 29
extern char *g_pakProfileGameNameFixed, *g_pakSnapshotGameNameFixed, *g_pakLegacySnapshotGameNameFixed, *g_pakDefaultNoteNameFixed;
extern u8 *g_pakCompanyCodeFixed;
extern struct Dialog g_pakLoadedBlockDialog, g_pakSelectedBlockDialog, g_pakLoadedProfileDialog, g_pakSelectedProfileDialog, g_pakOtherNoteDialog, g_pakLoadErrorDialog;
static __inline__ char *rw_pak_profile_name(Shared_Game *settings) { return g_pakProfileGameNameFixed; }
static __inline__ char *rw_pak_block_name(Shared_Game *settings) { return g_pakSnapshotGameNameFixed; }
static __inline__ char *rw_pak_company(Shared_Game *settings) { return (char *)g_pakCompanyCodeFixed; }
static __inline__ char *rw_pak_game_code(Shared_Game *settings) { return g_pakLegacySnapshotGameNameFixed; }
static __inline__ char *rw_pak_invalid_name(Shared_Game *settings) { return g_pakDefaultNoteNameFixed; }
static __inline__ u8 *rw_pak_note_text(Shared_Game *settings) { return g_pakDefaultPreviewTypeLabel; }
#endif
static __inline__ struct Dialog *rw_pak_loaded_block_dialog(void) { return &g_pakLoadedBlockDialog; }
static __inline__ struct Dialog *rw_pak_selected_block_dialog(void) { return &g_pakSelectedBlockDialog; }
static __inline__ struct Dialog *rw_pak_loaded_profile_dialog(void) { return &g_pakLoadedProfileDialog; }
static __inline__ struct Dialog *rw_pak_selected_profile_dialog(void) { return &g_pakSelectedProfileDialog; }
static __inline__ struct Dialog *rw_pak_other_note_dialog(void) { return &g_pakOtherNoteDialog; }
static __inline__ struct Dialog *rw_pak_load_error_dialog(void) { return &g_pakLoadErrorDialog; }
static __inline__ struct Saved *rw_pak_loaded_profile(void) { return &g_pakLoadedProfile; }
#endif
#endif
