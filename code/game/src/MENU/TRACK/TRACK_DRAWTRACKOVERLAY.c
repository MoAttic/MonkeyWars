#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/ACCESS_S8_10F.H"
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/TRIPLE.H"
#include "MENU/TRACK_EVALUATETRACKOPACITY.H"
#include "MENU/TRACK_EVALUATETRACKCOLOR.H"
#include "MENU/TRACK_DRAWLETTERBOXBANDS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/WORLD.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "COMMON/AIPROFILE.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "PORT/GAME_FAIL.H"
#include "RENDER/GETPACKSECTION.H"

extern void DrawColorRectangle(void *,u8 *,s32,s32,s32,s32);
static inline u32 toUnsigned(f32 v,f32 limit) {
    (void)limit;
    if (!(v > 0.0f)) {
        return 0;
    }
    return v >= 4294967296.0f ? 0xFFFFFFFFu : (u32)v;
}
static inline f32 unsignedWidth(u32 v) { f64 d=(s32)v; if((s32)v<0)d+=g_trackOverlayWidthUnsignedBias; return (f32)d; }
static inline f32 unsignedHeight(u32 v) { f64 d=(s32)v; if((s32)v<0)d+=g_trackOverlayHeightUnsignedBias; return (f32)d; }
void Track_DrawTrackOverlay(GameplayCamera *camera) {
    CVector3 color,baseColor;
    u8 rgba[4];
    u32 width,height,right,bottom;
    f32 alpha,scale,value;
    if(((Shared_MenuContext *)(g_cinemaSequenceState))->active) {
        width = toUnsigned(camera->viewLeft, 0.0f);
        height = toUnsigned(camera->viewTop, 0.0f);
        right = toUnsigned(unsignedWidth(width) + camera->viewWidth, 0.0f);
        bottom = toUnsigned(unsignedHeight(height) + camera->viewHeight, 0.0f);
        baseColor=Track_EvaluateTrackColor(((Shared_MenuContext *)(g_cinemaSequenceState))->time);
        alpha=Track_EvaluateTrackOpacity(((Shared_MenuContext *)(g_cinemaSequenceState))->time);
        color=baseColor;
        if(((Shared_MenuContext *)(g_cinemaSequenceState))->fadeRequested) {
            scale=((Shared_MenuContext *)(g_cinemaSequenceState))->fade;
            if(scale<0.0f)scale=0.0f;
            color.x=baseColor.x*scale;
            color.y=baseColor.y*scale;
            color.z=baseColor.z*scale;
            alpha+=g_trackOverlayAlphaAndColorScales-scale;
        }
        value=color.x*((f32 *)&g_trackOverlayAlphaAndColorScales)[1];
        if(!(value<=((f32 *)&g_trackOverlayAlphaAndColorScales)[1]))value=((f32 *)&g_trackOverlayAlphaAndColorScales)[1];
        if(!(0.0f<=value))value=0.0f;
        rgba[0]=(u8)toUnsigned(value,((f32 *)&g_trackOverlayGreenScale)[-1]);
        value=color.y*g_trackOverlayGreenScale;
        if(!(value<=g_trackOverlayGreenScale))value=g_trackOverlayGreenScale;
        if(!(0.0f<=value))value=0.0f;
        rgba[1]=(u8)toUnsigned(value,((f32 *)&g_trackOverlayGreenScale)[1]);
        value=color.z*g_trackOverlayBlueAndAlphaScales;
        if(!(value<=g_trackOverlayBlueAndAlphaScales))value=g_trackOverlayBlueAndAlphaScales;
        if(!(0.0f<=value))value=0.0f;
        rgba[2]=(u8)toUnsigned(value,((f32 *)&g_trackOverlayBlueAndAlphaScales)[1]);
        value=alpha*((f32 *)&g_trackOverlayBlueAndAlphaScales)[2];
        if(!(value<=((f32 *)&g_trackOverlayBlueAndAlphaScales)[2]))value=((f32 *)&g_trackOverlayBlueAndAlphaScales)[2];
        if(!(0.0f<=value))value=0.0f;
        rgba[3]=(u8)toUnsigned(value,((f32 *)&g_trackOverlayAlphaAndColorScales)[8]);
        value=0.0f;
        {
            extern s32 Cinema_IsSequenceInWindow(void);
            extern void CCinema_DrawMessages(void);
            if (Cinema_IsSequenceInWindow() && ((Shared_MenuContext *)(g_cinemaSequenceState))->messageCount > 0) {
                CCinema_DrawMessages();
            }
        }
        DrawColorRectangle(&g_gameSession,rgba,width,height,right,bottom);
    }
    if(((void *)(g_cinemaLetterboxEnabled)))Track_DrawLetterboxBands();
}

/* When the entry table is available, loads it through LocatePackSection and Cache_RequestResource, finds the
   last 0x4C-byte entry whose ids match the object's u16 ids at 4 and 0xA, and on a match records
   the owner, the id, the entry index and a pending flag in the current record; the loaded table
   is then released through Cache_UnlockResource. */










extern const char g_cinemaDirectoryText[];

extern s32 LocatePackSection(s32 *, s32, s32, s32 *);



/* Returns 1 unless one of the current record's track-2 references names an item, in the first or
   second item table of g_world_AchieveUpdateresultsscreen by its side flag, whose kind and subkind are 1 and 5, 9 and 4,
   or 10 and 3. */













void Track_RequestTrackByIds(LevelActor *owner, TrackRequestIds *obj) {
    s32 size;
    s32 **table;
    s32 key;
    s32 found;
    s32 i;
    s32 n;
    TrackOverlayIdEntry *entry;
    s32 id4;
    s32 idA;

    found = -1;
    if (g_cinemaPlaybackFlag != 0) {
        id4 = obj->trackId;
        idA = obj->variantId;
        key = LocatePackSection(((s32 *)(g_world.trackBundle)), g_world.trackLookup, 0, &size);
        if (key == 0) {
            table = 0;
        } else {
            table = Cache_RequestResource(0, key, key, size, 51, 0, 0, g_cinemaDirectoryText, 1);
        }
        if (table == 0) {
            G_Fatal("the cinema directory at %#x of %d bytes did not load", (unsigned)key, (int)size);
        }
        n =*((s32 *)(g_world.trackBundle)) - 1;
        entry = (TrackOverlayIdEntry *)(((s32 *)(*(void **)table)) + 2);
#line 134
        for (i = 0; i < n; i++, entry++) {
            if (entry->id4 == id4 && entry->id0 == idA) {
                found = i;
            }
        }
        if (found != -1) {
            ((((Shared_MenuContext *)(g_cinemaSequenceState))->target) = (owner));
#line 141
            ((Shared_MenuContext *)(g_cinemaSequenceState))->targetD8 = idA;
            ((Shared_MenuContext *)(g_cinemaSequenceState))->resourceDC = found;
            ((Shared_MenuContext *)(g_cinemaSequenceState))->pendingTrackId = 1;
        }
        Cache_UnlockResource(0, table);
    }
}

s32 Track_RequestTrackByKey(s32 key) {
    s32 size;
    s32 **table;
    s32 loaded;
    s32 i;
    s32 n;
    TrackResourceEntry *entries;

    if (g_cinemaPlaybackFlag == 0) {
        return 0;
    }
    loaded = LocatePackSection(((s32 *)(g_world.trackBundle)), g_world.trackLookup, 0, &size);
    if (loaded == 0) {
        table = 0;
    } else {
        table = Cache_RequestResource(0, loaded, loaded, size, 51, 0, 0, g_cinemaDirectoryText, 1);
    }
    if (table == 0) {
        G_Fatal("the cinema directory at %#x of %d bytes did not load", (unsigned)loaded, (int)size);
    }
    i = 0;
    entries = (TrackResourceEntry *)(((s32 *)(*(void **)table)) + 2);
#line 174
    n = *((s32 *)(g_world.trackBundle)) - 1;
    for (; i < n; i++) {
        if (entries[i].id8 == key) {
            if ((entries[i].flags & 3) == 0) {
                ((Shared_MenuContext *)(g_cinemaSequenceState))->targetD8 = entries[i].id0;
            }
            ((Shared_MenuContext *)(g_cinemaSequenceState))->requestE0 = key;
            ((Shared_MenuContext *)(g_cinemaSequenceState))->resourceDC = i;
            ((Shared_MenuContext *)(g_cinemaSequenceState))->pendingTrackId = 1;
            break;
        }
    }
    Cache_UnlockResource(0, table);
    Cinema_ClearMessageCount();
    return ((Shared_MenuContext *)(g_cinemaSequenceState))->targetD8;
}

void Track_RequestTrackByName(char *name) {
    s32 size;
    s32 **table;
    s32 loaded;
    s32 i;
    s32 id;
    s32 n;
    TrackOverlayNamedEntry *entries;

    if (g_cinemaPlaybackFlag != 0) {
        loaded = LocatePackSection(((s32 *)(g_world.trackBundle)), g_world.trackLookup, 0, &size);
        if (loaded == 0) {
            table = 0;
        } else {
            table = Cache_RequestResource(0, loaded, loaded, size, 51, 0, 0, g_cinemaDirectoryText, 1);
        }
        if (table == 0) {
            G_Fatal("the cinema directory at %#x of %d bytes did not load", (unsigned)loaded, (int)size);
        }
        i = 0;
        entries = (TrackOverlayNamedEntry *)(((s32 *)(*(void **)table)) + 2);
#line 209
        n = *((s32 *)(g_world.trackBundle)) - 1;
        for (; i < n; i++) {
            if (((s32 (*)(char *, char *))CompareByteStrings)(name, entries[i].name) == 0) {
                ((Shared_MenuContext *)(g_cinemaSequenceState))->requestE0 = entries[i].id8;
                id = entries[i].id0;
                ((Shared_MenuContext *)(g_cinemaSequenceState))->resourceDC = i;
                ((Shared_MenuContext *)(g_cinemaSequenceState))->pendingTrackId = 1;
                ((Shared_MenuContext *)(g_cinemaSequenceState))->targetD8 = id;
                break;
            }
        }
        Cache_UnlockResource(0, table);
    }
}

s32 Track_HasNoTrackRequestItems(void) {
    s32 found;
    s32 *track;
    Triple *refs;
    struct Record14 *item;
    s32 i;
    s32 n;
    s32 hit;

    Shared_World *tables;
    found = 0;
    track = GetPackSection(((void *)(((Shared_MenuContext *)(g_cinemaSequenceState))->resource)), 2);
#line 230
    n = track[1];
    refs = (Triple *)(track + 2);
    for (i = 0; i < n; i++) {
        tables = &g_world;
        if (refs[i].y == 0) {
            item = &(((struct Record14 *)(tables->recordArray)))[refs[i].z];
#line 236
        } else {
            item = &(((struct Record14 *)(tables->alternateRecordArray)))[refs[i].z];
#line 238
        }
        hit = 0;
        switch (item->active) {
            case 1:
                if (item->mode == 5) {
                    hit = 1;
                }
                break;
            case 9:
                if (item->mode == 4) {
                    hit = 1;
                }
                break;
            case 10:
                if (item->mode == 3) {
                    hit = 1;
                }
                break;
            default:
                hit = 0;
                break;
        }
        if (hit) {
            found = 1;
        }
    }
    return found ^ 1;
}

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/k_trackOverlayThresholdPool_us_rev1.c */
const float g_trackOverlayUnsignedThresholdsUsRev1[2] = {
    2147483648.0f, 2147483648.0f,
};
#endif
