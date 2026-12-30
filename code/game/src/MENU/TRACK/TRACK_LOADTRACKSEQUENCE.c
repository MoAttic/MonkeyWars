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

s32 Track_LoadTrackSequence(s32 index) {
    s32 size,size2,i,count,previous,pending,loaded;
    LevelActor *captured;
    Shared_World *resources;
    void **owner,**table;
    Shared_TrackCues *cues;
    PositionKey *cue;
    Shared_TrackClip *clip;
    Shared_MenuContext *context,*scanContext;
    f32 total;
    captured=((LevelActor *)(g_transientPlayerList));
#line 135
    pending=((Shared_MenuContext *)(g_cinemaSequenceState))->pendingTrackId;
    resources=&g_world;
    if(resources->trackLookup==0 || ((uintptr_t)(resources->trackBundle))==0) {
#line 138
        failed:
        return 0;
    }
    else {
        /* The first word of the bundle counts its sections: the directory and then one for each track. */
        if(index<0 || index>=*((const s32 *)(resources->trackBundle))-1)goto failed;
        if(((Shared_MenuContext *)(g_cinemaSequenceState))->active!=0)Cinema_ReleaseSequenceContext();
        loaded=LocatePackSection(((void *)(resources->trackBundle)),resources->trackLookup,index+1,&size);
#line 144
        owner=(void **)Cache_RequestResource(0,(u32)loaded,(u32)loaded,(u32)size,51,0,(void *)track_build_resource_splines,s_cinemaText,1);
        if(owner==0)goto failed;
        ((((Shared_MenuContext *)(g_cinemaSequenceState))->owner) = (void *)(owner));
#line 147
        ((((Shared_MenuContext *)(g_cinemaSequenceState))->resource) = (void *)(((uintptr_t)(*(void **)owner))));
#line 148
        cues=Menu_GetTrackCues();
        cue=cues->cues;
        count=cues->count;
        total=0.0f;
        for(i=0;i<Menu_GetTrackClipCount();i++) {
            clip=Menu_GetTrackClip(i);
             {
                s32 n=clip->count;
                TrackTransformKey *base=clip->keys;
                if(n>0) {
                    total+=base[n-1].time;
                }
            }
        }
        ((Shared_MenuContext *)(g_cinemaSequenceState))->start=0.0f;
        ((Shared_MenuContext *)(g_cinemaSequenceState))->end=total;
        ((Shared_MenuContext *)(g_cinemaSequenceState))->clipStart=0.0f;
        ((Shared_MenuContext *)(g_cinemaSequenceState))->clipEnd=total;
        i=0;
        if(count>0) {
            scanContext=((Shared_MenuContext *)(g_cinemaSequenceState));
            do {
                PositionKey *c=&cue[i];
                minTime(&scanContext->clipStart,&c->time);
                maxTime(&scanContext->clipEnd,&c->time);
                i++;
            }
            while(i<count);
        }
        setTimes(&((Shared_MenuContext *)(g_cinemaSequenceState))->time,&((Shared_MenuContext *)(g_cinemaSequenceState))->time20,&((Shared_MenuContext *)(g_cinemaSequenceState))->time24,&((Shared_MenuContext *)(g_cinemaSequenceState))->clipStart);
        previous=((Shared_MenuContext *)(g_cinemaSequenceState))->spec.id8;
        loaded=LocatePackSection(((s32 *)(g_world.trackBundle)),g_world.trackLookup,0,&size2);
        if(loaded==0)table=0;
        else table=(void **)Cache_RequestResource(0,(u32)loaded,(u32)loaded,(u32)size2,51,0,0,g_cinemaDirectoryText,1);
        if(table==0)G_Fatal("the cinema directory at %#x of %d bytes did not load",(unsigned)loaded,(int)size2);
         {
            Shared_TrackTable *entries=((Shared_TrackTable *)(*(void **)table));
#line 184
            TrackResourceEntry *base=entries->entries;
            ((Shared_MenuContext *)(g_cinemaSequenceState))->pending=pending;
            ((Shared_MenuContext *)(g_cinemaSequenceState))->active=1;
            ((Shared_MenuContext *)(g_cinemaSequenceState))->spec=base[index];
        }
        ((Shared_MenuContext *)(g_cinemaSequenceState))->sequenceAdvanceRequested=0;
        ((Shared_MenuContext *)(g_cinemaSequenceState))->sequenceStarted=0;
        ((Shared_MenuContext *)(g_cinemaSequenceState))->initialized44=0;
        ((Shared_MenuContext *)(g_cinemaSequenceState))->closed=0;
        ((Shared_MenuContext *)(g_cinemaSequenceState))->requestE0=((Shared_MenuContext *)(g_cinemaSequenceState))->spec.id8;
        if(((u32)((Shared_MenuContext *)(g_cinemaSequenceState))->spec.flags&1u) &&((uintptr_t)(((Shared_MenuContext *)(g_cinemaSequenceState))->target))!=0) {
#line 195
            ((Shared_MenuContext *)(g_cinemaSequenceState))->position=((LevelActor *)(((Shared_MenuContext *)(g_cinemaSequenceState))->target))->position0;
#line 196
            ((Shared_MenuContext *)(g_cinemaSequenceState))->yaw=((LevelActor *)(((Shared_MenuContext *)(g_cinemaSequenceState))->target))->yaw+g_trackInitialYawOffset;
#line 197
        }
        if((u32)((Shared_MenuContext *)(g_cinemaSequenceState))->spec.flags&2u) {
            if(captured!=0) {
                ((Shared_MenuContext *)(g_cinemaSequenceState))->position=captured->position0;
                ((Shared_MenuContext *)(g_cinemaSequenceState))->yaw=captured->yaw;
            }
            else {
                ((Shared_MenuContext *)(g_cinemaSequenceState))->position.x=0.0f;
                ((Shared_MenuContext *)(g_cinemaSequenceState))->position.y=0.0f;
                ((Shared_MenuContext *)(g_cinemaSequenceState))->position.z=0.0f;
                ((Shared_MenuContext *)(g_cinemaSequenceState))->yaw=0.0f;
            }
        }
        Cache_UnlockResource(0,(void *)table);
        if(pending) {
            void (*first)();
            Shared_MenuVoidCallback second;
            context=((Shared_MenuContext *)(g_cinemaSequenceState));
            first=((void (*)())(context->callbackE4));
#line 216
            second=((Shared_MenuVoidCallback)(context->callbackE8));
#line 217
            context->pending=1;
            context->pendingStartFlag=0;
            ((context->callbackE4) = (void *)(0));
#line 220
            ((context->callbackE8) = (void *)(0));
#line 221
            context->mode=(s32)((u32)context->spec.flags&8u);
            ((context->onClose) = (void *)first);
#line 223
            ((context->callback10) = (void *)second);
#line 224
            if((unsigned int)context->requestE0-10U<71U)context->mode=0;
            if((unsigned int)((Shared_MenuContext *)(g_cinemaSequenceState))->requestE0-400U<4U)((Shared_MenuContext *)(g_cinemaSequenceState))->mode=0;
        }
        else {
            if(((Shared_MenuContext *)(g_cinemaSequenceState))->spec.id8<3)((Shared_MenuContext *)(g_cinemaSequenceState))->requestE0=previous;
            ((Shared_MenuContext *)(g_cinemaSequenceState))->pending=0;
            ((Shared_MenuContext *)(g_cinemaSequenceState))->time=((Shared_MenuContext *)(g_cinemaSequenceState))->start;
        }
        if(((Shared_MenuContext *)(g_cinemaSequenceState))->spec.id8==159)((Shared_MenuContext *)(g_cinemaSequenceState))->mode=0;
        return 1;
    }
}

/* Evaluates a spline built by Track_BuildWeightedSpline at weight w, returning the position: zero for no nodes, the first or last node's position outside the weight range, and otherwise locates the weight segment, eases the arc length across it with a cubic blend of the neighbouring arc-length spacings, locates the arc-length segment and interpolates the position with the stored second derivatives. */





CVector3 Track_EvaluateCameraSpline(SplineNode *nodes, s32 count, f32 w) {
    CVector3 out;
    SplineNode *a;
    SplineNode *b;
    s32 i;
    f32 before;
    f32 across;
    f32 after;
    f32 inSlope;
    f32 outSlope;
    f32 u;
    f32 aw;
    f32 bw;
    f32 as;
    f32 bs;
    f32 s;
    f32 start;
    f32 h;
    f32 hi;
    f32 lo;
    f32 h2;

    a = 0;
    b = 0;
    if (count <= 0) {
        out.x = 0.0f;
        out.y = 0.0f;
        out.z = 0.0f;
    } else if (count == 1 || !(w > nodes[0].w)) {
        /* A weight that is no number takes the first node, like one before the path. */
        out.x = nodes[0].p.x;
        out.y = nodes[0].p.y;
        out.z = nodes[0].p.z;
    } else if (nodes[count - 1].w <= w) {
        out.x = nodes[count - 1].p.x;
        out.y = nodes[count - 1].p.y;
        out.z = nodes[count - 1].p.z;
    } else {
        for (i = 0; i < count - 1; i++) {
            a = &nodes[i];
            b = &nodes[i + 1];
            if (a->w <= w && w < b->w) {
                break;
            }
        }
        across = 0.0f;
        before = 0.0f;
        after = 0.0f;
        if (i > 0) {
            before = nodes[i].s - nodes[i - 1].s;
        }
        if (i < count - 1) {
            across = nodes[i + 1].s - nodes[i].s;
        }
        if (i < count - 2) {
            after = nodes[i + 2].s - nodes[i + 1].s;
        }
        inSlope = across;
        if (!(inSlope <= before)) {
            inSlope = before;
        }
        outSlope = after;
        if (!(outSlope <= across)) {
            outSlope = across;
        }
        aw = a->w;
        bw = b->w;
        as = a->s;
        bs = b->s;
        if (aw != bw) {
            u = (w - aw) / (bw - aw);
        } else {
            u = 0.0f;
        }
        s = as * (1.0f - u) + bs * u + (inSlope - (bs - as)) * (u - (u + u) * u + u * u * u) + (outSlope - (bs - as)) * (u * u * u - u * u);
        for (i = 0; i < count - 1; i++) {
            a = &nodes[i];
            b = &nodes[i + 1];
            if (a->s <= s && s < b->s) {
                break;
            }
        }
        start = a->s;
        h = b->s - start;
        hi = 0.0f;
        if (h != 0.0f) {
            hi = (s - start) / h;
        }
        h2 = h * h;
        lo = 1.0f - hi;
        out.x = a->p.x * lo + b->p.x * hi + (a->d2p.x * (lo * lo * lo - lo) + b->d2p.x * (hi * hi * hi - hi)) * h2 * 0.16666667f;
        out.y = a->p.y * lo + b->p.y * hi + (a->d2p.y * (lo * lo * lo - lo) + b->d2p.y * (hi * hi * hi - hi)) * h2 * 0.16666667f;
        out.z = a->p.z * lo + b->p.z * hi + (a->d2p.z * (lo * lo * lo - lo) + b->d2p.z * (hi * hi * hi - hi)) * h2 * 0.16666667f;
    }
    return out;
}
