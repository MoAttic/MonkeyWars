#include "PORT/STORAGE_VIEW.H"
#include "COMMON/WORLD.H"
#include "COMMON/ENTRYRECAT8V4.H"
#include "TYPES.H"
#include "MENU/MENU_PROCESSTRACKITEMEVENTS.H"
#include "RENDER/SETN64_GETPACKSECTION.H"

/* Releases the current record's track-2 timed items whose time has come (or all live ones once the
   record's end time has passed): special items (kind and subkind 1 and 5, 9 and 4, 10 and 3) go to
   Track_RequestTrackByIds_MenuProcesstrackitemevents and clear the record's pending flag, others to Link_ActivateTrigger, then each entry is
   marked spent and its item is flagged and refreshed through Scene_SetTriggerStateBit. Adapted from Track_HasNoTrackRequestItems: indexed entry
   access and the table base taken inside the loop. */









#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_cinemaSequenceState;
#else
#line 21
extern GUEST_PTR_FIELD(void *) g_cinemaSequenceState;
#define g_cinemaSequenceState STORAGE_VIEW(g_cinemaSequenceState, RecordMenuProcessTrackItemEvents *)
#endif

extern s32 Cinema_IsSequenceActive(void);
extern void Track_RequestTrackByIds(struct SharedTrackObject *owner, TrackRequestIds *obj);
extern void Link_ActivateTrigger(TriggerStateBitDescriptor *item);
extern void Scene_SetTriggerStateBit(Shared_World *world, TriggerStateBitDescriptor *item, s32 mode);

void Menu_ProcessTrackItemEvents(void) {
    f32 time;
    s32 late;
    s32 *track;
    TrackTimedItemEvent *entry;
    Shared_World *tables;
    TriggerStateBitDescriptor *item;
    s32 n;
    s32 i;
    s32 hit;

#if __SIZEOF_POINTER__ > 4
    time = GUEST_GET(g_cinemaSequenceState, RecordMenuProcessTrackItemEvents *)->time;
#else
#line 39
    time = g_cinemaSequenceState->time;
#endif
    late = 0;
    if (Cinema_IsSequenceActive() == 0) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, RecordMenuProcessTrackItemEvents *)->active == 0) {
#else
#line 44
    if (g_cinemaSequenceState->active == 0) {
#endif
        return;
    }
#if __SIZEOF_POINTER__ > 4
    track = SetN64_GetPackSection(GUEST_PTR(GUEST_GET(g_cinemaSequenceState, RecordMenuProcessTrackItemEvents *)->resource, void *), 2);
#else
#line 47
    track = SetN64_GetPackSection(GUEST_PTR(g_cinemaSequenceState->resource, void *), 2);
#endif
#line 48
    n = track[1];
    entry = (TrackTimedItemEvent *)(track + 2);
    if (n == 0) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, RecordMenuProcessTrackItemEvents *)->endTime <= time) {
#else
#line 53
    if (g_cinemaSequenceState->endTime <= time) {
#endif
        late = 1;
    }
    for (i = 0; i < n; i++) {
        tables = &g_world;
        if (entry[i].time <= -10000.0f) {
            continue;
        }
        if (time < entry[i].time && late == 0) {
            continue;
        }
        if (entry[i].side == 0) {
#if __SIZEOF_POINTER__ > 4
            item = &(GUEST_GET(tables->recordArray, TriggerStateBitDescriptor *))[entry[i].index];
#else
#line 65
            item = &((TriggerStateBitDescriptor *)tables->recordArray)[entry[i].index];
#endif
#line 66
        } else {
#if __SIZEOF_POINTER__ > 4
            item = &(GUEST_GET(tables->alternateRecordArray, TriggerStateBitDescriptor *))[entry[i].index];
#else
#line 67
            item = &((TriggerStateBitDescriptor *)tables->alternateRecordArray)[entry[i].index];
#endif
#line 68
        }
        hit = 0;
        switch (item->kind) {
            case 1:
                if (item->subkind == 5) {
                    hit = 1;
                }
                break;
            case 9:
                if (item->subkind == 4) {
                    hit = 1;
                }
                break;
            case 10:
                if (item->subkind == 3) {
                    hit = 1;
                }
                break;
            default:
                hit = 0;
                break;
        }
        if (hit) {
            Track_RequestTrackByIds(0, item);
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_cinemaSequenceState, RecordMenuProcessTrackItemEvents *)->pending = 0;
#else
#line 92
            g_cinemaSequenceState->pending = 0;
#endif
        } else {
            Link_ActivateTrigger(item);
        }
        entry[i].time = -20000.0f;
        item->flags = (item->flags | 1) & 0xEF;
        Scene_SetTriggerStateBit(&g_world, item, 0);
    }
}
