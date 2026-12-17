#include "TYPES.H"
#include "RESMGR/resmgr_string_memory.H"
#include "MENU/PAK/SAVE_SNAPSHOT.H"
#include "COMMON/LONE/g_controllerPakReadyDialogResource.H"
#include "COMMON/LONE/g_pakProfileActionDialogResource.H"
#include "COMMON/SHAREDPLAYER.H"
#include "MENU/PAK_LOAD.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "COMMON/CACHE_ALLOCATERESOURCE.H"
#include "COMMON/RESOURCELOCKSTATE.H"
#include "COMMON/MENURECAT24.H"
#include "RESMGR/X_PLUS.H"
#include "n64c_pakfmt.h"

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_controllerPakSnapshotPayload;
#else
#line 15
extern u8 *g_controllerPakSnapshotPayload;
#endif
extern s32 g_worldSnapshotNoteBytes;
extern s32 g_pakUseScannedChannel;
s32 Note_ReadNoteInfo(s32, s32, s32 *, u8 *, u8 *, s32 *, u8 *, u8 *);
s32 XPlus_StringLength(u8 *);
s32 Note_ReadNoteData(s32, s32, s32, s32);
u32 Note_Crc32(u8 *, u32, u32);
s32 Note_RewriteNoteData(s32, s32, s32, void *);
s32 Note_ContainsInvalidNameByte(u8 *, s32);
u8 *XPlus_CopyString(u8 *, u8 *);
void *Menu_OpenDialog(struct MenuCreationOwnerView *, struct Dialog *, s32, s32, s32);
s32 Snapshot_CheckStatusPrompt(void *, s32, s32);
static __inline__ s32 pak_note_has_game_id(u8 *company, u8 *code) { if ((XPlus_StringLength(code) == 4) && (XPlus_StringLength(company) == 2) && (XPlus_CompareStrings(code, rw_pak_game_code(&g_playerViewRenderContext.game)) == 0) && (XPlus_CompareStrings(company, rw_pak_company(&g_playerViewRenderContext.game)) == 0)) return 1; return 0; }
static __inline__ s32 pak_block_has_size(u8 *data,s32 expected) { return *(s32 *)data==expected; }
/* The controller record read in host order from a note the port wrote before it kept the cartridge's order is written
 * back once in that order. The record stays in host order afterwards. */
static void pak_rewrite_control_record(s32 channel, s32 noteIndex) {
    n64c_pakfmt_control_encode((u8 *)&g_pakControllerRecord);
    Note_RewriteNoteData(channel, noteIndex, 24, &g_pakControllerRecord);
    n64c_pakfmt_control_decode((u8 *)&g_pakControllerRecord);
}
/* Load a Controller Pak note, validate its profile or save-block
 * checksum, and open the corresponding selection or error dialog. */
s32 Snapshot_SelectNote(s32 *selection, Shared_PakMenu *menu) {
    u8 extension[8];
    u8 company[8];
    u8 code[8];
    u8 name[16];
    s32 exists;
    s32 pages;
    s32 length;
    s32 noteIndex;
    s32 expectedSize;
    s32 status;
    s32 copying;
    s32 current;
    s32 allocationSize;
    u8 *text;
    char *messageExtra;
    s32 readError;
    N64cPakFmt pakFormat;
    s32 blockState;
    s32 profileMatches;
    s32 channel;
    s32 result;
    s32 gameNote;
    s32 i;
    struct Dialog *dialog;
    struct CacheResourceBlockView *handle;
    struct CacheResourceBlockView *handle2;
    u8 *payload;
    u8 *payload2;

    readError = 0;
    noteIndex = *selection - 3;
    expectedSize = g_worldSnapshotNoteBytes + 1552;
    if (g_pakUseScannedChannel != 0) {
        channel = g_introSelectedItem;
    } else {
#if __SIZEOF_POINTER__ > 4
        channel = GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort;
#else
#line 65
        channel = menu->slot->controllerPort;
#endif
#line 66
    }
    if (Snapshot_CheckStatusPrompt(menu, channel, 0) != 0) {
        g_pakMenuPromptAccepted = 1;
        return 1;
    }
    if (g_pakNoteSelectProbesNote != 0) {
        status = Note_ReadNoteInfo(channel, noteIndex, &exists, name, extension, &pages, company, code);
        if ((status == 0) && (exists == 0)) {
            menu->state = 20;
            Snapshot_MarkSaveNotes(menu);
            return 0;
        }
        gameNote = pak_note_has_game_id(company,code);
        if (gameNote != 0) {
            Shared_Game *settings = &g_playerViewRenderContext.game;
            profileMatches = XPlus_CompareStrings(name, rw_pak_profile_name(settings)) == 0;
            blockState = XPlus_CompareStrings(name, rw_pak_block_name(settings)) == 0;
        } else {
            profileMatches = 0;
            blockState = 0;
        }
        if ((status == 0) && (exists != 0)) {
            if (profileMatches != 0) {
#if __SIZEOF_POINTER__ > 4
                if (Note_ReadNoteData(channel, noteIndex, GUEST_WORD(s32, &g_pakControllerRecord), 24)!=0) {
#else
#line 89
                if (Note_ReadNoteData(channel, noteIndex, (s32)&g_pakControllerRecord, 24)!=0) {
#endif
#line 90
                    profileMatches=0;
                    goto profile_failed;
                }
                pakFormat = n64c_pakfmt_control_decode((u8 *)&g_pakControllerRecord);
                if (pakFormat == N64C_PAKFMT_BAD) {
                    profileMatches=0;
                    goto profile_failed;
                }
                if (pakFormat == N64C_PAKFMT_LEGACY) pak_rewrite_control_record(channel, noteIndex);
                    *rw_pak_loaded_profile() =g_pakControllerRecord;
                    g_controllerPakOverwriteNoteIndex=noteIndex;
#if __SIZEOF_POINTER__ > 4
                    Menu_OpenDialog(&g_playerViewRenderContext.dialogOwner, rw_pak_selected_profile_dialog(), ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), ((s32)GUEST_GET_WORD(menu->dialogData)));
#else
#line 99
                    Menu_OpenDialog(&g_playerViewRenderContext.dialogOwner, rw_pak_selected_profile_dialog(), (s32)menu->player, (s32)menu->slot, (s32)menu->dialogData);
#endif
#line 100
                    return 1;
profile_failed:
                readError=1;
            }
            if ((blockState != 0) && (readError == 0)) {
                blockState = pages;
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *) != 0) {
#else
#line 106
                if (g_pakLoadedNoteResourceHandle != 0) {
#endif
                    Cache_DrainAndCompactResources(0);
#if __SIZEOF_POINTER__ > 4
                    Cache_ReleaseResource(0, GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *));
#else
#line 108
                    Cache_ReleaseResource(0, g_pakLoadedNoteResourceHandle);
#endif
                }
                if (blockState != 0) blockState <<= 8;
                else {
                    blockState = g_worldSnapshotNoteBytes + 1552;
                }
                handle = Cache_AllocateResource(0, blockState, 51U, g_pakSingleSaveBlockName);
#if __SIZEOF_POINTER__ > 4
                payload = GUEST_GET(handle->data, u8 *);
#else
#line 115
                payload = handle->data;
#endif
#line 116
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_pakLoadedNoteResourceHandle, handle);
#else
#line 116
                g_pakLoadedNoteResourceHandle = handle;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_controllerPakSnapshotPayload, payload);
#else
#line 117
                g_controllerPakSnapshotPayload = payload;
#endif
                XPlus_FillMemory(payload, 0, (u32) blockState);
#if __SIZEOF_POINTER__ > 4
                if (Note_ReadNoteData(channel, noteIndex, GUEST_WORD(s32, GUEST_GET(g_controllerPakSnapshotPayload, u8 *)), pages << 8)==0 &&
#else
#line 119
                if (Note_ReadNoteData(channel, noteIndex, (s32)g_controllerPakSnapshotPayload, pages << 8)==0 &&
#endif
#line 120
#if __SIZEOF_POINTER__ > 4
                    pak_block_has_size(GUEST_GET(g_controllerPakSnapshotPayload, u8 *),expectedSize) &&
#else
#line 120
                    pak_block_has_size(g_controllerPakSnapshotPayload,expectedSize) &&
#endif
#if __SIZEOF_POINTER__ > 4
                    Note_Crc32(GUEST_GET(g_controllerPakSnapshotPayload, u8 *),*(s32 *)GUEST_GET(g_controllerPakSnapshotPayload, u8 *)-4,11)==*(s32 *)(GUEST_GET(g_controllerPakSnapshotPayload, u8 *)+(*(s32 *)GUEST_GET(g_controllerPakSnapshotPayload, u8 *)-4)) &&
#else
#line 121
                    Note_Crc32(g_controllerPakSnapshotPayload,*(s32 *)g_controllerPakSnapshotPayload-4,11)==*(s32 *)(g_controllerPakSnapshotPayload+(*(s32 *)g_controllerPakSnapshotPayload-4)) &&
#endif
#if __SIZEOF_POINTER__ > 4
                    g_worldSnapshotNoteBytes==((s32 *)GUEST_GET(g_controllerPakSnapshotPayload, u8 *))[1]) {
#else
#line 122
                    g_worldSnapshotNoteBytes==((s32 *)g_controllerPakSnapshotPayload)[1]) {
#endif
                    g_controllerPakOverwriteNoteIndex=noteIndex;
#if __SIZEOF_POINTER__ > 4
                    Menu_OpenDialog(&g_playerViewRenderContext.dialogOwner, rw_pak_selected_block_dialog(), ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), ((s32)GUEST_GET_WORD(menu->dialogData)));
#else
#line 124
                    Menu_OpenDialog(&g_playerViewRenderContext.dialogOwner, rw_pak_selected_block_dialog(), (s32)menu->player, (s32)menu->slot, (s32)menu->dialogData);
#endif
#line 125
                    return 1;
                }
                blockState=0;
                readError=1;
            }
            if (profileMatches == 0) {
                if (blockState == 0) {
                    Shared_Game *settings = &g_playerViewRenderContext.game;
                    current = 0;
                    text = rw_pak_note_text(settings);
                    g_controllerPakOverwriteNoteIndex = noteIndex;
                    if (Note_ContainsInvalidNameByte(name, 16) != 0) {
                        XPlus_CopyString(name, (u8 *)rw_pak_invalid_name(settings));
                    }
                    copying = 1;
                    i = 0;
                    do {
                        if (copying != 0) {
                            current = (name)[i];
                        }
                        if (current == 0) {
                            copying = 0;
                            current = 32;
                        }
                        *text = current;
                        i += 1;
                        text += 1;
                    } while (i < 16);
                    copying = 1;
                    text += 1;
                    i = 0;
                    do {
                        if (copying != 0) {
                            current = (extension)[i];
                        }
                        if (current == 0) {
                            copying = 0;
                            current = 32;
                        }
                        *text = current;
                        i += 1;
                        text += 1;
                    } while (i < 4);
#if __SIZEOF_POINTER__ > 4
                    Menu_OpenDialog(&g_playerViewRenderContext.dialogOwner, rw_pak_other_note_dialog(), ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), ((s32)GUEST_GET_WORD(menu->dialogData)));
#else
#line 168
                    Menu_OpenDialog(&g_playerViewRenderContext.dialogOwner, rw_pak_other_note_dialog(), (s32)menu->player, (s32)menu->slot, (s32)menu->dialogData);
#endif
#line 169
                        return 1;
                }
            }
            goto done;
        }
        goto done;

    }
    if (g_pakProfileLoadActive != 0) {
        if ((g_pakProfileLoadMode_de != 0) && (readError == 0)) {
            if (((status=Note_ReadNoteInfo(channel, noteIndex, &exists, name, extension, &pages, company, code)) == 0) && (exists != 0)) {
                Shared_Game *settings = &g_playerViewRenderContext.game;
                if (XPlus_CompareStrings(name,rw_pak_profile_name(settings)) == 0) {
#if __SIZEOF_POINTER__ > 4
                if (Note_ReadNoteData(channel, noteIndex, GUEST_WORD(s32, &g_pakControllerRecord), 24)!=0) {
#else
#line 182
                if (Note_ReadNoteData(channel, noteIndex, (s32)&g_pakControllerRecord, 24)!=0) {
#endif
#line 183
                    readError=1;
                    goto done;
                }
                pakFormat = n64c_pakfmt_control_decode((u8 *)&g_pakControllerRecord);
                if (pakFormat == N64C_PAKFMT_BAD) {
                    readError=1;
                    goto done;
                }
                if (pakFormat == N64C_PAKFMT_LEGACY) pak_rewrite_control_record(channel, noteIndex);
                    *rw_pak_loaded_profile() =g_pakControllerRecord;
#if __SIZEOF_POINTER__ > 4
                    Menu_OpenDialog(&g_playerViewRenderContext.dialogOwner, rw_pak_loaded_profile_dialog(), ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), 0);
#else
#line 191
                    Menu_OpenDialog(&g_playerViewRenderContext.dialogOwner, rw_pak_loaded_profile_dialog(), (s32)menu->player, (s32)menu->slot, 0);
#endif
#line 192
                    return 1;
                }
            }
            goto done;
        }
        if ((g_pakProfileLoadActive != 0) && (g_pakProfileLoadMode_de == 0)) {
            if (readError != 0) goto show_error;
            {
                if (((status=Note_ReadNoteInfo(channel, noteIndex, &exists, name, extension, &pages, company, code)) == 0) && (exists != 0) && (XPlus_CompareStrings(name, rw_pak_block_name(&g_playerViewRenderContext.game)) == 0)) {
                    allocationSize = pages;
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *) != 0) {
#else
#line 202
                    if (g_pakLoadedNoteResourceHandle != 0) {
#endif
                        Cache_DrainAndCompactResources(0);
#if __SIZEOF_POINTER__ > 4
                        Cache_ReleaseResource(0, GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *));
#else
#line 204
                        Cache_ReleaseResource(0, g_pakLoadedNoteResourceHandle);
#endif
                    }
                    if (allocationSize != 0) allocationSize <<= 8;
                    else {
                        allocationSize = g_worldSnapshotNoteBytes + 1552;
                    }
                    handle2 = Cache_AllocateResource(0, allocationSize, 51U, g_pakSingleSaveBlockName);
#if __SIZEOF_POINTER__ > 4
                    payload2 = GUEST_GET(handle2->data, u8 *);
#else
#line 211
                    payload2 = handle2->data;
#endif
#line 212
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(g_pakLoadedNoteResourceHandle, handle2);
#else
#line 212
                    g_pakLoadedNoteResourceHandle = handle2;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(g_controllerPakSnapshotPayload, payload2);
#else
#line 213
                    g_controllerPakSnapshotPayload = payload2;
#endif
                    XPlus_FillMemory(payload2, 0, (u32) allocationSize);
#if __SIZEOF_POINTER__ > 4
                    if (Note_ReadNoteData(channel, noteIndex, GUEST_WORD(s32, GUEST_GET(g_controllerPakSnapshotPayload, u8 *)), pages << 8) == 0) {
                        length = *(s32 *)GUEST_GET(g_controllerPakSnapshotPayload, u8 *);
                        if ((length == expectedSize) && (Note_Crc32(GUEST_GET(g_controllerPakSnapshotPayload, u8 *), length - 4, 11U) == *(s32 *)(GUEST_GET(g_controllerPakSnapshotPayload, u8 *)+(*(s32 *)GUEST_GET(g_controllerPakSnapshotPayload, u8 *)-4))) && (g_worldSnapshotNoteBytes == ((s32 *)GUEST_GET(g_controllerPakSnapshotPayload, u8 *))[1])) {
                            Menu_OpenDialog(&g_playerViewRenderContext.dialogOwner, rw_pak_loaded_block_dialog(), ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), 0);
#else
#line 215
                    if (Note_ReadNoteData(channel, noteIndex, (s32)g_controllerPakSnapshotPayload, pages << 8) == 0) {
                        length = *(s32 *)g_controllerPakSnapshotPayload;
                        if ((length == expectedSize) && (Note_Crc32(g_controllerPakSnapshotPayload, length - 4, 11U) == *(s32 *)(g_controllerPakSnapshotPayload+(*(s32 *)g_controllerPakSnapshotPayload-4))) && (g_worldSnapshotNoteBytes == ((s32 *)g_controllerPakSnapshotPayload)[1])) {
                            Menu_OpenDialog(&g_playerViewRenderContext.dialogOwner, rw_pak_loaded_block_dialog(), (s32)menu->player, (s32)menu->slot, 0);
#endif
#line 219
                        return 1;
                        }
                    }
                    readError = 1;
#if __SIZEOF_POINTER__ > 4
                    if ((GUEST_GET(g_pakSnapshotResourceHandle, void *) != 0) || (GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *) != 0)) {
#else
#line 223
                    if ((g_pakSnapshotResourceHandle != 0) || (g_pakLoadedNoteResourceHandle != 0)) {
#endif
                        Cache_DrainAndCompactResources(0);
                    }
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(g_pakSnapshotResourceHandle, void *) != 0) {
#else
#line 226
                    if (g_pakSnapshotResourceHandle != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
                        Cache_ReleaseResource(0, GUEST_GET(g_pakSnapshotResourceHandle, void *));
#else
#line 227
                        Cache_ReleaseResource(0, g_pakSnapshotResourceHandle);
#endif
                    }
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *) != 0) {
#else
#line 229
                    if (g_pakLoadedNoteResourceHandle != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
                        Cache_ReleaseResource(0, GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *));
#else
#line 230
                        Cache_ReleaseResource(0, g_pakLoadedNoteResourceHandle);
#endif
                    }
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(g_pakSnapshotResourceHandle, 0);
#else
#line 232
                    g_pakSnapshotResourceHandle = 0;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(g_pakLoadedNoteResourceHandle, 0);
#else
#line 233
                    g_pakLoadedNoteResourceHandle = 0;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(g_pakSaveSnapshot, 0);
#else
#line 234
                    g_pakSaveSnapshot = 0;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(g_controllerPakSnapshotPayload, 0);
#else
#line 235
                    g_controllerPakSnapshotPayload = 0;
#endif
                    goto done;
                }
                goto done;
            }
            goto show_error;
        }
        goto done;
    }
done:
    result = 0;
    if (readError != 0) {
show_error:
        if (g_pakProfileLoadMode_de != 0) messageExtra = g_pakProfileActionDialogResource;
        else messageExtra = g_controllerPakReadyDialogResource;
        dialog = rw_pak_load_error_dialog();
        g_controllerPakSelectedNoteIndex = noteIndex;
#if __SIZEOF_POINTER__ > 4
        Menu_OpenDialog(&g_playerViewRenderContext.dialogOwner, dialog, ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), GUEST_WORD(s32, messageExtra));
#else
#line 252
        Menu_OpenDialog(&g_playerViewRenderContext.dialogOwner, dialog, (s32)menu->player, (s32)menu->slot, (s32)messageExtra);
#endif
#line 253
        result = 1;
    }
    return result;
}
