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

/* True for a record whose release flies the camera. */
static bool moves_camera(const Record14 *item) {
    switch (item->active) {
    case 1:
        return item->mode == 5;
    case 9:
        return item->mode == 4;
    case 10:
        return item->mode == 3;
    default:
        return false;
    }
}

/* Releases the world record an event names and spends the event. */
static void release_record(Shared_MenuContext *context, TrackTimedItemEvent *event) {
    Shared_World *tables = &g_world;
    /* An entry past the world's records is spent with nothing to release. */
    if (event->index < 0 ||
        event->index >= (event->side == 0 ? tables->recordCount : tables->alternateRecordCount)) {
        event->time = -20000.0f;
        return;
    }
    Record14 *records = (Record14 *)(event->side == 0 ? tables->recordArray : tables->alternateRecordArray);
    Record14 *item = &records[event->index];
    if (moves_camera(item)) {
        Track_RequestTrackByIds(0, (TrackRequestIds *)item);
        context->pendingTrackId = 0;
    } else {
        Link_ActivateTrigger(item);
    }
    event->time = -20000.0f;
    item->flags = (u8)(((u32)item->flags | 1u) & 0xEFu);
    Scene_SetTriggerStateBit(&g_world, item, 0);
}

void Menu_ProcessTrackItemEvents(void) {
    Shared_MenuContext *context = g_cinemaSequenceState;
    const f32 time = context->time;

    /* A camera that flies over a paused match releases nothing of the match. */
    if (Cinema_IsSequenceActive() == 0 || g_gameSession.simFrozen != 0) {
        return;
    }
    if (context->sequenceAdvanceRequested == 0) {
        return;
    }
    s32 *track = GetPackSection(((void *)(context->resource)), 2);
    const s32 n = track[1];
    TrackTimedItemEvent *entry = (TrackTimedItemEvent *)(track + 2);
    const bool late = context->end <= time;
    for (s32 i = 0; i < n; i++) {
        if (entry[i].time <= -10000.0f) {
            continue;
        }
        if (time < entry[i].time && !late) {
            continue;
        }
        release_record(context, &entry[i]);
    }
}
