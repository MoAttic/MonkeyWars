#include "COMMON/WORLD.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "TYPES.H"
#include "MENU/MENU_PROCESSTRACKITEMEVENTS.H"
#include "RENDER/GETPACKSECTION.H"

/* Releases the current record's track-2 timed items whose time has come (or all live ones once the
   record's end time has passed): special items (kind and subkind 1 and 5, 9 and 4, 10 and 3) go to
   Track_RequestTrackByIds_MenuProcesstrackitemevents and clear the record's pending flag, others to Link_ActivateTrigger, then each entry is
   marked spent and its item is flagged and refreshed through Scene_SetTriggerStateBit. Adapted from Track_HasNoTrackRequestItems: indexed entry
   access and the table base taken inside the loop. */









#include "COMMON/SHARED_OPTIONSSCREEN.H"

extern s32 Cinema_IsSequenceActive(void);
extern void Track_RequestTrackByIds(LevelActor *owner, TrackRequestIds *obj);
extern void Link_ActivateTrigger(Record14 *item);
extern void Scene_SetTriggerStateBit(Shared_World *world, Record14 *item, s32 mode);

void Menu_ProcessTrackItemEvents(void) {
    Shared_MenuContext *context = g_cinemaSequenceState;
    f32 time;
    s32 late;
    s32 *track;
    TrackTimedItemEvent *entry;
    Shared_World *tables;
    Record14 *item;
    s32 n;
    s32 i;
    s32 hit;

    time = context->time;
    late = 0;
    /* A camera that flies over a paused match releases nothing of the match. */
    if (Cinema_IsSequenceActive() == 0 || g_gameSession.simFrozen != 0) {
        return;
    }
    if (context->sequenceAdvanceRequested == 0) {
        return;
    }
    track = GetPackSection(((void *)(context->resource)), 2);
#line 48
    n = track[1];
    entry = (TrackTimedItemEvent *)(track + 2);
    if (n == 0) {
        return;
    }
    if (context->end <= time) {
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
        /* An entry past the world's records is spent with nothing to release. */
        if (entry[i].index < 0 ||
            entry[i].index >= (entry[i].side == 0 ? tables->recordCount : tables->alternateRecordCount)) {
            entry[i].time = -20000.0f;
            continue;
        }
        if (entry[i].side == 0) {
            item = &(((Record14 *)(tables->recordArray)))[entry[i].index];
#line 66
        } else {
            item = &(((Record14 *)(tables->alternateRecordArray)))[entry[i].index];
#line 68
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
            Track_RequestTrackByIds(0, (TrackRequestIds *)item);
            context->pendingTrackId = 0;
        } else {
            Link_ActivateTrigger(item);
        }
        entry[i].time = -20000.0f;
        item->flags = (u8)(((u32)item->flags | 1u) & 0xEFu);
        Scene_SetTriggerStateBit(&g_world, item, 0);
    }
}
