#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "COMMON/TEXTURE_REQUEST.H"
#include "PORT/GAME_FAIL.H"
#include "MENU/TRACK_TABLES.H"
#include "COMMON/WORLD.H"
#include "COMMON/ACCESS_S8_10F.H"
#include "COMMON/LOCALDECODERANGE.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "MENU/TRACK_LOADTRACKSEQUENCE.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/GETPACKSECTION.H"
#include "MENU/TRACK_SEQUENCE.H"

extern struct CacheResourceBlockView *Cache_AllocResourceBlock(s32,void *,s32);

extern void Track_BuildWeightedSpline(s32,CVector3 *,f32 *,Spline *);

extern void Cache_ReplaceResourceBlock(s32,struct CacheResourceBlockView **,struct CacheResourceBlockView *);

/* A nonnull source is copied into the new pack section; null reserves it. */
static inline char *packAppend(Pack *pack,const void *source,s32 size) { return Polytrak2_AppendOutputPackSection(pack,source,size); }

static inline s32 splineRecordSize(s32 left,s32 right) { s32 a=left*9,b=right*9; return (b+a)*4+48; }

extern const char g_cinemaDirectoryText[];

extern s32 LocatePackSection(void *,s32,s32,s32 *);

extern void Cache_UnlockResource(void *,CacheResourceNode *);

static inline void minTime(f32 *dest,f32 *src) {
    if(*dest>*src)*dest=*src;
}

static inline void maxTime(f32 *dest,f32 *src) {
    if(*dest<*src)*dest=*src;
}

static inline void setTimes(f32 *a,f32 *b,f32 *c,f32 *t) {
    *a=*t;
    *b=*t;
    *c=*t;
}

static void track_build_resource_splines(uintptr_t unusedArgument, struct ResourceLoadRequest *loadRequest) {
    (void)unusedArgument;
    struct CacheResourceBlockView **handle = (struct CacheResourceBlockView **)loadRequest;
    struct CacheResourceBlockView *output;
    void *source, *a, *b, *c, *part, *extra;
    Pack *pack, *dest;
    SplineTable *parts;
    Pack *table;
    SplineSourceCursor p,q,r,s;
    s32 count, i, size, sa, sb, sc, np, nr, byteP, byteR;
    void *dp, *dr;
    if (!Ppdecom_UnpackResource((void ***)handle, 1)) return;
    source = ((void *)(((struct CacheResourceBlockView *)(*(void **)handle))->pack));
#line 63
    parts = GetPackSection(source, 0);
    a = GetPackSection(source, 1);
    b = GetPackSection(source, 2);
    c = GetPackSection(source, 3);
    count = parts->count;
    size = (s32)(((u32)count * 4u + 15u) & ~7u);
    for (i = 0; i < parts->count; i++) {
        SplineSource *firstP,*firstR;
        void *firstPart;
        firstPart = GetPackSection(parts, i);
        firstP = GetPackSection(firstPart, 0);
        firstR = GetPackSection(firstPart, 2);
        size += splineRecordSize(firstP->count,firstR->count);
    }
    sc = GetRecordBlockSize(c);
    sa = GetRecordBlockSize(a);
    sb = GetRecordBlockSize(b);
    output = Cache_AllocResourceBlock(0, (void *)handle, size + sa + sb + sc + 24);
    if (output == 0) return;
    pack = ((Pack *)(output->pack));
#line 84
    Polytrak2_InitializeOutputPack(pack, 4);
    table = (void *)packAppend(pack, 0, size);
    packAppend(pack, a, sa);
    packAppend(pack, b, sb);
    packAppend(pack, c, sc);
    Polytrak2_InitializeOutputPack(table, count);
    for (i = 0; i < count; i++) {
        SplineSource *sizeP,*sizeR;
        part = GetPackSection(parts, i);
        sizeP = GetPackSection(part, 0);
        sizeR = GetPackSection(part, 2);
        byteP = sizeP->count * 9;
        byteR = sizeR->count * 9;
        dest = (void *)packAppend(table, 0, (byteR + byteP)*4 + 48);
        Polytrak2_InitializeOutputPack(dest, 3);
        p.header = GetPackSection(part, 0);
        q.header = GetPackSection(part, 1);
        r.header = GetPackSection(part, 2);
        s.header = GetPackSection(part, 3);
        extra = GetPackSection(part, 4);
        np = p.header->count;
        nr = r.header->count;
        { s32 pointBytes,otherBytes;
        pointBytes = np * 36 + 8;
        otherBytes = nr * 36 + 8;
        dp = packAppend(dest, 0, pointBytes);
        dr = packAppend(dest, 0, otherBytes);
        }
        p.points = (CVector3 *)(void *)p.header->data;
        q.weights = (f32 *)(void *)q.header->data;
        r.points = (CVector3 *)(void *)r.header->data;
        s.weights = (f32 *)(void *)s.header->data;
        packAppend(dest, extra, 8);
        Track_BuildWeightedSpline(np, p.points, q.weights, dp);
        Track_BuildWeightedSpline(nr, r.points, s.weights, dr);
    }
    Cache_ReplaceResourceBlock(0, handle, output);
}

/* The time of the last key of the last clip, all clips of the eye track laid end to end. */
static f32 track_total_time(void) {
    f32 total = 0.0f;

    for (s32 i = 0; i < Menu_GetTrackClipCount(); i++) {
        const Shared_TrackClip *clip = Menu_GetTrackClip(i);
        if (clip->count > 0) {
            total += clip->keys[clip->count - 1].time;
        }
    }
    return total;
}

/* Widens the clip window of the sequence to hold every cue. */
static void track_window(Shared_MenuContext *context, f32 total) {
    Shared_TrackCues *cues = Menu_GetTrackCues();

    context->start = 0.0f;
    context->end = total;
    context->clipStart = 0.0f;
    context->clipEnd = total;
    for (s32 i = 0; i < cues->count; i++) {
        PositionKey *cue = &cues->cues[i];
        minTime(&context->clipStart, &cue->time);
        maxTime(&context->clipEnd, &cue->time);
    }
    setTimes(&context->time, &context->time20, &context->time24, &context->clipStart);
}

/* Takes the record of the sequence from the cinema directory and clears the progress of the one before. */
static void track_take_record(Shared_MenuContext *context, s32 index, s32 pending) {
    s32 size;
    const s32 loaded = LocatePackSection(((s32 *)(g_world.trackBundle)), g_world.trackLookup, 0, &size);
    void **table = 0;
    if (loaded != 0) {
        table = (void **)Cache_RequestResource(0, (u32)loaded, (u32)loaded, (u32)size, 51, 0, 0, g_cinemaDirectoryText, 1);
    }
    if (table == 0) {
        G_Fatal("the cinema directory at %#x of %d bytes did not load", (unsigned)loaded, (int)size);
    }
    Shared_TrackTable *entries = ((Shared_TrackTable *)(*(void **)table));
    TrackResourceEntry *base = entries->entries;
    context->pending = pending;
    context->active = 1;
    context->spec = base[index];
    context->sequenceAdvanceRequested = 0;
    context->sequenceStarted = 0;
    context->initialized44 = 0;
    context->closed = 0;
    context->requestE0 = context->spec.id8;
    Cache_UnlockResource(0, (void *)table);
}

/* A pending sequence keeps the callbacks that waited for it. Any other starts at its beginning. */
static void track_start(Shared_MenuContext *context, s32 pending, s32 previous) {
    if (!pending) {
        if (context->spec.id8 < 3) {
            context->requestE0 = previous;
        }
        context->pending = 0;
        context->time = context->start;
        return;
    }
    void (*first)() = ((void (*)())(context->callbackE4));
    Shared_MenuVoidCallback second = ((Shared_MenuVoidCallback)(context->callbackE8));
    context->pending = 1;
    context->pendingStartFlag = 0;
    context->callbackE4 = (void *)(0);
    context->callbackE8 = (void *)(0);
    context->mode = (s32)((u32)context->spec.flags & 8u);
    context->onClose = (void *)first;
    context->callback10 = (void *)second;
    if ((unsigned int)context->requestE0 - 10U < 71U) {
        context->mode = 0;
    }
    if ((unsigned int)context->requestE0 - 400U < 4U) {
        context->mode = 0;
    }
}

s32 Track_LoadTrackSequence(s32 index) {
    const LevelActor *captured = ((LevelActor *)(g_transientPlayerList));
    const s32 pending = ((Shared_MenuContext *)(g_cinemaSequenceState))->pendingTrackId;
    s32 size;

    if (g_world.trackLookup == 0 || ((uintptr_t)(g_world.trackBundle)) == 0) {
        return 0;
    }
    /* The first word of the bundle counts its sections: the directory and then one for each track. */
    if (index < 0 || index >= *((const s32 *)(g_world.trackBundle)) - 1) {
        return 0;
    }
    if (((Shared_MenuContext *)(g_cinemaSequenceState))->active != 0) {
        Cinema_ReleaseSequenceContext();
    }
    const s32 loaded =
        LocatePackSection(((void *)(g_world.trackBundle)), g_world.trackLookup, index + 1, &size);
    void **owner = (void **)Cache_RequestResource(0, (u32)loaded, (u32)loaded, (u32)size, 51, 0,
                                                  (void *)track_build_resource_splines, s_cinemaText, 1);
    if (owner == 0) {
        return 0;
    }
    Shared_MenuContext *context = (Shared_MenuContext *)(g_cinemaSequenceState);
    context->owner = (void *)(owner);
    context->resource = (void *)(((uintptr_t)(*(void **)owner)));
    track_window(context, track_total_time());
    const s32 previous = context->spec.id8;
    track_take_record(context, index, pending);
    Track_FollowActors(context, captured, g_trackInitialYawOffset);
    track_start(context, pending, previous);
    if (context->spec.id8 == 159) {
        context->mode = 0;
    }
    return 1;
}

/* Evaluates a spline built by Track_BuildWeightedSpline at weight w, returning the position: zero for no nodes, the first or last node's position outside the weight range, and otherwise locates the weight segment, eases the arc length across it with a cubic blend of the neighbouring arc-length spacings, locates the arc-length segment and interpolates the position with the stored second derivatives. */





/* The segment whose weights hold w, or the last node when none does. */
static s32 segment_by_weight(const SplineNode *nodes, s32 count, f32 w) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        if (nodes[i].w <= w && w < nodes[i + 1].w) {
            break;
        }
    }
    return i;
}

/* The segment whose arc lengths hold s, or the last node when none does. */
static s32 segment_by_arc(const SplineNode *nodes, s32 count, f32 s) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        if (nodes[i].s <= s && s < nodes[i + 1].s) {
            break;
        }
    }
    return i;
}

/* A segment past the last node reads the last pair. */
static const SplineNode *segment_start(const SplineNode *nodes, s32 count, s32 i) {
    return &nodes[i < count - 1 ? i : count - 2];
}

/* The arc length at weight w in segment i, eased with a cubic blend of the neighbouring spacings. */
static f32 eased_arc(const SplineNode *nodes, s32 count, s32 i, f32 w) {
    f32 across = 0.0f;
    f32 before = 0.0f;
    f32 after = 0.0f;

    if (i > 0) {
        before = nodes[i].s - nodes[i - 1].s;
    }
    if (i < count - 1) {
        across = nodes[i + 1].s - nodes[i].s;
    }
    if (i < count - 2) {
        after = nodes[i + 2].s - nodes[i + 1].s;
    }
    f32 inSlope = across;
    if (!(inSlope <= before)) {
        inSlope = before;
    }
    f32 outSlope = after;
    if (!(outSlope <= across)) {
        outSlope = across;
    }
    const SplineNode *a = segment_start(nodes, count, i);
    const SplineNode *b = a + 1;
    const f32 aw = a->w;
    const f32 bw = b->w;
    const f32 as = a->s;
    const f32 bs = b->s;
    f32 u = 0.0f;
    if (aw != bw) {
        u = (w - aw) / (bw - aw);
    }
    return as * (1.0f - u) + bs * u + (inSlope - (bs - as)) * (u - (u + u) * u + u * u * u) +
           (outSlope - (bs - as)) * (u * u * u - u * u);
}

/* The position at arc length s from the stored second derivatives. */
static CVector3 spline_point(const SplineNode *nodes, s32 count, f32 s) {
    CVector3 out;
    const SplineNode *a = segment_start(nodes, count, segment_by_arc(nodes, count, s));
    const SplineNode *b = a + 1;
    const f32 start = a->s;
    const f32 h = b->s - start;
    f32 hi = 0.0f;

    if (h != 0.0f) {
        hi = (s - start) / h;
    }
    const f32 h2 = h * h;
    const f32 lo = 1.0f - hi;
    out.x = a->p.x * lo + b->p.x * hi + (a->d2p.x * (lo * lo * lo - lo) + b->d2p.x * (hi * hi * hi - hi)) * h2 * 0.16666667f;
    out.y = a->p.y * lo + b->p.y * hi + (a->d2p.y * (lo * lo * lo - lo) + b->d2p.y * (hi * hi * hi - hi)) * h2 * 0.16666667f;
    out.z = a->p.z * lo + b->p.z * hi + (a->d2p.z * (lo * lo * lo - lo) + b->d2p.z * (hi * hi * hi - hi)) * h2 * 0.16666667f;
    return out;
}

static CVector3 node_position(const SplineNode *node) {
    CVector3 out;

    out.x = node->p.x;
    out.y = node->p.y;
    out.z = node->p.z;
    return out;
}

CVector3 Track_EvaluateCameraSpline(SplineNode *nodes, s32 count, f32 w) {
    if (count <= 0) {
        CVector3 zero;
        zero.x = 0.0f;
        zero.y = 0.0f;
        zero.z = 0.0f;
        return zero;
    }
    /* A weight that is no number takes the first node, like one before the path. */
    if (count == 1 || !(w > nodes[0].w)) {
        return node_position(&nodes[0]);
    }
    if (nodes[count - 1].w <= w) {
        return node_position(&nodes[count - 1]);
    }
    return spline_point(nodes, count, eased_arc(nodes, count, segment_by_weight(nodes, count, w), w));
}
