/* SPDX-License-Identifier: GPL-3.0-or-later */
/* n64c_pi: cartridge DMA served from the ROM file (.z64, big-endian).
 * After the copy the destination is fixed up to host byte order according to the resource type that owns the
 * ROM range. The descriptors are port data registered at start-up (n64c_pi_register), never generated code:
 *   RAW      bytes stay as in the ROM (code blobs, texels, TLUTs, audio sample data)
 *   SWAP16   array of 16-bit values
 *   SWAP32   array of 32-bit values (also display lists, which are 32-bit word pairs)
 *   STRUCT   repeated record described by a field string, e.g. "2222 4 11" (digits are field widths in bytes)
 *   TAGGED   records of different sizes laid back to back; a tag (1, 2 or 4 bytes, big-endian, at a fixed offset of
 *            each record) selects the record's field string and so its size (widget pages)
 *   IMAGE    data the source types: the range's bytes come from its native compile (overlay data units), not the ROM
 *   PACKED   one RNC stream: header fields in host order, packed bytes raw; its unpacked bytes are typed by a layout
 *            (any kind above, or GRAPH: a typed record graph of directories, leaves and records with offset
 *            references) applied after the game unpacks it
 *   UNTYPED  a blob of the decomp's blob facts that nothing types yet (the byte-order gate): a DMA that starts in it
 *            stops the boot naming the blob (the untyped probe, n64c_probe.h, may serve it raw)
 * A DMA may cover any sub-range of a resource; alignment is taken relative to the resource start. Every DMA also
 * records where its bytes came from (RAM range -> cartridge offset), so an unpack call can name its stream. */
#include "../debug/n64c_probe.h"
#include "n64c_internal.h"
#include "n64c_pi.h"
#include "../audio/n64c_alctl.h"
#include "n64c_rnc.h"
#include "../debug/n64c_diag.h"
#include "../os/n64c_host.h"
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { u32 tag, stride; char fields[64]; } TagLayout;
typedef struct { u32 offset, width, count; TagLayout layout[16]; } Tagged;
/* GRAPH types (n64c_pi.h): kind F/L/X/D/E/G/T/S/R/P/A/C; items: F widths (1-8) or references (REF | section << 16 | type),
 * L, X and E [type], D section types (NONE: untyped), G/T tag/type pairs; size: F record bytes; tag offset/width:
 * G/T. */
/* A size is floor(scale * product(unsigned header fields) / divisor). */
typedef struct { u32 scale, divisor, n, fields[16]; } GExpr;
typedef struct { char kind; u32 size, offset, width, n; u32 *items; GExpr count, payload; } GType;
typedef struct { u32 count; GType *types; } Graph;
#define GRAPH_REF 0x80000000u
#define GRAPH_NONE 0xFFFFFFFFu
/* How bytes are typed: kind, the field string of SWAP16/SWAP32/STRUCT records (stride bytes each), the tag layouts of
 * TAGGED, the program of GRAPH. */
typedef struct { N64cResKind kind; char fields[64]; u32 stride; const Tagged *tagged; Graph *graph; u32 root; } Layout;
#define RNC_HEADER 18u
static const u8 rnc_header_widths[]={4,4,4,2,2,1,1}; /* the RNC header's fields, big-endian on the cartridge */
typedef struct {
    u32 lo, hi; N64cResKind kind; char fields[64]; u32 stride; const Tagged *tagged; u8 *widths; const u8 *image;
    u8 header[RNC_HEADER]; u32 unpacked_bytes; Layout unpacked; /* PACKED: host-order header, unpacked layout */
} Res;
static Res *res;
static size_t n_res, cap_res;
static size_t n_fixup;
static int ranges_sorted;
/* RNC streams nested in a GRAPH-typed ROM range (P types): found when the range's graph is walked at registration;
 * their headers are typed by that range's width map, their unpacked bytes by the graph from the P type's target. */
static Res *nested;
static int n_nested, cap_nested;
static Tagged tagged_pool[8];
static int n_tagged;
typedef struct { uintptr_t lo, hi; u32 dev; } Origin; /* RAM [lo, hi) holds the cartridge bytes from dev */
/* The provenance of every RAM span a DMA filled: one entry per live span, so it is bounded by how fragmented RAM is,
 * and an entry leaves only when its bytes are overwritten or forgotten, never to make room. */
static Origin *origin, *origin_scratch;
static size_t n_origin, cap_origin;
static pthread_mutex_t origin_lock=PTHREAD_MUTEX_INITIALIZER; /* DMAs and unpacks run on different game threads */
static FILE *rom;
static N64cPiReader cart_reader;
static N64cPiRange cart_range;
static void *cart_context;
static N64cRelocateFn relocate;
static void *relocate_user;

static void free_graph(Graph *graph)
{
    if (!graph) return;
    for (u32 t=0;t<graph->count;t++) free(graph->types[t].items);
    free(graph->types);
    free(graph);
}
void n64c_pi_set_relocator(N64cRelocateFn resolve,void *user)
{
    relocate=resolve;
    relocate_user=user;
}

int n64c_pi_open(const char *path)
{
    if (rom)
        fclose(rom);
    rom = path ? fopen(path, "rb") : NULL;
    cart_reader = NULL;
    cart_range = NULL;
    cart_context = NULL;
    return rom != NULL;
}

void n64c_pi_set_reader(N64cPiReader reader, N64cPiRange range, void *context)
{
    n64c_pi_open(NULL);
    cart_reader = reader;
    cart_range = range;
    cart_context = context;
}

static u32 cart_menu_bytes, cart_audio_table;

void n64c_pi_set_cart_layout(u32 menu_bytes, u32 audio_table)
{
    cart_menu_bytes = menu_bytes;
    cart_audio_table = audio_table;
}

u32 n64c_pi_cart_menu_bytes(u32 compiled)
{
    return cart_menu_bytes ? cart_menu_bytes : compiled;
}

u32 n64c_pi_cart_audio_table(u32 compiled)
{
    return cart_audio_table ? cart_audio_table : compiled;
}

#if RAGE_NATIVE_SETTINGS
static N64cPiOverlay cart_overlay;

void n64c_pi_set_overlay(N64cPiOverlay overlay)
{
    cart_overlay = overlay;
}

static int read_cartridge(u32 offset, void *out, u32 bytes)
#else
static int cart_read(u32 offset, void *out, u32 bytes)
#endif
{
    if (cart_reader)
        return cart_reader(cart_context, offset, out, bytes);
    if (!rom || fseek(rom, (long)offset, SEEK_SET))
        return -1;
    /* Nothing past the end of the image is cartridge data: a short read is a failed read. */
    return fread(out, 1, bytes, rom) == bytes ? 0 : -1;
}

#if RAGE_NATIVE_SETTINGS
static int cart_read(u32 offset, void *out, u32 bytes)
{
    const int result = read_cartridge(offset, out, bytes);
    if (!result && cart_overlay) cart_overlay(offset, out, bytes);
    return result;
}
#endif

void n64c_pi_close(void)
{
#if RAGE_NATIVE_SETTINGS
    cart_overlay = NULL;
#endif
    n64c_pi_open(NULL);
    n64c_pi_set_cart_layout(0, 0);
    free(nested);
    nested = NULL;
    n_nested = cap_nested = 0;
    for (size_t i = 0; i < n_res; i++) {
        free(res[i].widths);
        free_graph(res[i].unpacked.graph);
    }
    free(res);
    res = NULL;
    n_res = cap_res = 0;
    n_fixup = 0;
    ranges_sorted = 0;
    n_tagged = 0;
    pthread_mutex_lock(&origin_lock);
    free(origin);
    free(origin_scratch);
    origin = origin_scratch = NULL;
    n_origin = cap_origin = 0;
    pthread_mutex_unlock(&origin_lock);
    n64c_pi_set_relocator(NULL,NULL);
}
static u32 field_width(char field)
{
    if (field=='p') return 4;
    return field>='1' && field<='8' ? (u32)(field-'0') : 0;
}
/* "offset/width;tag=fields;tag=fields..." (decimal numbers), each fields string as for STRUCT. */
static int parse_tagged(Tagged *out,const char *spec)
{
    char *end;
    unsigned long offset=strtoul(spec,&end,10);
    if (end==spec || *end!='/') return 0;
    spec=end+1;
    unsigned long width=strtoul(spec,&end,10);
    if (end==spec || (width!=1 && width!=2 && width!=4) || *end!=';') return 0;
    out->offset=(u32)offset;
    out->width=(u32)width;
    while (*end==';') {
        spec=end+1;
        unsigned long tag=strtoul(spec,&end,10);
        if (end==spec || *end!='=' || out->count>=16) return 0;
        TagLayout *layout=&out->layout[out->count];
        for (unsigned i=0;i<out->count;i++)
            if (out->layout[i].tag==tag) return 0;
        layout->tag=(u32)tag;
        unsigned count=0;
        for (spec=end+1;*spec && *spec!=';';spec++) {
            if (*spec==' ') continue;
            u32 w=field_width(*spec);
            if (!w || count>=sizeof layout->fields-1) return 0;
            layout->fields[count++]=*spec;
            layout->stride+=w;
        }
        if (!count || layout->stride<out->offset+out->width) return 0;
        out->count++;
        end=(char *)spec;
    }
    return *end==0 && out->count>0;
}
static int parse_u32(const char **text,u32 *value)
{
    char *end;
    if (**text<'0' || **text>'9') return 0;
    unsigned long parsed=strtoul(*text,&end,10);
    if (parsed>0xFFFFFFFFul) return 0;
    *value=(u32)parsed;
    *text=end;
    return 1;
}
static int parse_gexpr(GExpr *expr,const char **text)
{
    const char *p=*text;
    if (!parse_u32(&p,&expr->scale) || !expr->scale || *p++!='/' ||
        !parse_u32(&p,&expr->divisor) || !expr->divisor || *p++!=':') return 0;
    do {
        u32 offset,width;
        if (expr->n==8 || !parse_u32(&p,&offset) || *p++!='/' || !parse_u32(&p,&width) ||
            (width!=1 && width!=2 && width!=4)) return 0;
        expr->fields[2*expr->n]=offset;
        expr->fields[2*expr->n+1]=width;
        expr->n++;
        if (*p!=',') break;
        p++;
    } while (1);
    *text=p;
    return 1;
}
/* Expressions must read complete scalar fields of their F header, never padding inside a wider field or refs. */
static int gexpr_fits(const GExpr *expr,const GType *head)
{
    for (u32 i=0;i<expr->n;i++) {
        u32 at=0;
        int found=0;
        for (u32 j=0;j<head->n;j++) {
            u32 item=head->items[j], width=item&GRAPH_REF ? 4 : item;
            if (at==expr->fields[2*i] && item==expr->fields[2*i+1]) found=1;
            at+=width;
        }
        if (!found) return 0;
    }
    return 1;
}
/* One GRAPH type (n64c_pi.h) from text up to ';' or the end; references are checked once all types are known. */
static int parse_gtype(GType *type,const char **text)
{
    const char *p=*text;
    u32 cap=8;
    if (!p[0] || !strchr("FLXDEGTRPACS",p[0]) || p[1]!=':') return 0;
    type->kind=p[0];
    p+=2;
    if (type->kind=='S') { /* S:<rest>,<count>,<stride>:<offset>/<width>/<step>:<tag>=<t>,... */
        cap=8;
        type->items=malloc(cap*sizeof *type->items);
        if (!type->items) return 0;
        type->n=4;
        if (!parse_u32(&p,&type->items[0]) || *p++!=',' || !parse_u32(&p,&type->items[1]) || *p++!=',' ||
            !parse_u32(&p,&type->items[2]) || *p++!=':' || !parse_u32(&p,&type->offset) || *p++!='/' ||
            !parse_u32(&p,&type->width) || *p++!='/' || !parse_u32(&p,&type->items[3]) || *p++!=':' ||
            (type->width!=1 && type->width!=2 && type->width!=4) || !type->items[1] || !type->items[2] ||
            type->items[1]>0xFFFF || type->items[2]>0xFFFF || type->items[3]>0xFFFF) return 0;
        while (*p && *p!=';') {
            u32 a,b;
            if (type->n+2>cap) {
                u32 *grown=realloc(type->items,(cap*=2)*sizeof *type->items);
                if (!grown) return 0;
                type->items=grown;
            }
            if (!parse_u32(&p,&a) || *p++!='=' || !parse_u32(&p,&b)) return 0;
            type->items[type->n++]=a;
            type->items[type->n++]=b;
            if (*p==',') p++;
            else if (*p && *p!=';') return 0;
        }
        *text=p;
        return type->n>4;
    }
    if (type->kind=='G' || type->kind=='T') {
        if (!parse_u32(&p,&type->offset) || *p++!='/' || !parse_u32(&p,&type->width) || *p++!=':' ||
            (type->width!=1 && type->width!=2 && type->width!=4)) return 0;
    }
    type->items=malloc(cap*sizeof *type->items);
    if (!type->items) return 0;
    if (type->kind=='A' || type->kind=='C') {
        type->n=2;
        if (!parse_u32(&p,&type->items[0]) || *p++!=',' || !parse_u32(&p,&type->items[1]) || *p++!=':' ||
            !parse_gexpr(&type->count,&p)) return 0;
        if (type->kind=='C' && (*p++!=':' || !parse_gexpr(&type->payload,&p))) return 0;
        if (*p && *p!=';') return 0;
        *text=p;
        return 1;
    }
    while (*p && *p!=';') {
        if (type->n+2>cap) {
            u32 *grown=realloc(type->items,(cap*=2)*sizeof *type->items);
            if (!grown) return 0;
            type->items=grown;
        }
        u32 a,b;
        if (type->kind=='F') {
            if (*p==' ') { p++; continue; }
            if (*p=='@') {
                p++;
                if (!parse_u32(&p,&a) || *p++!=':' || !parse_u32(&p,&b) || a>0x7FFF || b>0xFFFF) return 0;
                type->items[type->n++]=GRAPH_REF|a<<16|b;
                type->size+=4;
            } else {
                char c=*p++;
                u32 w=c=='p' ? 0 : field_width(c); /* no relocated pointers in a graph */
                if (!w) return 0;
                type->items[type->n++]=w;
                type->size+=w;
            }
        } else if (type->kind=='G' || type->kind=='T') {
            if (!parse_u32(&p,&a) || *p++!='=' || !parse_u32(&p,&b)) return 0;
            type->items[type->n++]=a;
            type->items[type->n++]=b;
            if (*p==',') p++;
        } else {
            if (*p=='-') { p++; a=GRAPH_NONE; }
            else if (!parse_u32(&p,&a)) return 0;
            type->items[type->n++]=a;
            if (*p==',') p++;
            else if (*p && *p!=';') return 0;
            if (((type->kind=='L' || type->kind=='X' || type->kind=='E' || type->kind=='P') && type->n>1) ||
                (type->kind=='R' && type->n>2))
                return 0;
        }
    }
    *text=p;
    return type->n>(type->kind=='R' ? 1u : 0u) && (type->kind!='F' || type->size>0);
}
static Graph *parse_graph(const char *text)
{
    Graph *graph=calloc(1,sizeof *graph);
    u32 cap=0;
    if (!graph || !text) { free(graph); return NULL; }
    int ok=1;
    for (const char *p=text;ok;) {
        if (graph->count==cap) {
            GType *grown=realloc(graph->types,(cap=cap ? cap*2 : 8)*sizeof *grown);
            if (!grown) { ok=0; break; }
            graph->types=grown;
        }
        GType *type=&graph->types[graph->count++];
        memset(type,0,sizeof *type);
        ok=parse_gtype(type,&p);
        if (!ok || !*p) break;
        p++; /* ';' */
    }
    /* every referenced type exists; a leaf holds F or T records, T variants, R parts and plane leaves F records (a
     * plane leaf's records hold no references: an offset cut into planes is not readable) */
    for (u32 t=0;ok && t<graph->count;t++) {
        GType *type=&graph->types[t];
        if (type->kind=='S') {
            /* the rest is an F record after the slots and holds the selectors; each slot type is an F record of the
             * slot stride without references (a slot is a value, never a container) */
            u32 slots=type->items[1]*type->items[2];
            const GType *rest=type->items[0]<graph->count ? &graph->types[type->items[0]] : NULL;
            ok=rest && rest->kind=='F';
            if (ok) {
                type->size=slots+rest->size;
                ok=type->offset>=slots && type->offset+(type->items[1]-1)*type->items[3]+type->width<=type->size;
            }
            for (u32 i=4;ok && i+1<type->n;i+=2) {
                const GType *slot=type->items[i+1]<graph->count ? &graph->types[type->items[i+1]] : NULL;
                ok=slot && slot->kind=='F' && slot->size==type->items[2];
                for (u32 k=0;ok && k<slot->n;k++) ok=!(slot->items[k]&GRAPH_REF);
            }
            continue;
        }
        for (u32 i=0;ok && i<type->n;i++) {
            u32 item=type->items[i], target=type->kind=='F' ? (item&GRAPH_REF ? item&0xFFFF : 0) :
                type->kind=='G' || type->kind=='T' ? (i%2 ? item : 0) : item;
            if ((type->kind=='F' && !(item&GRAPH_REF)) || ((type->kind=='G' || type->kind=='T') && !(i%2))) continue;
            if (target==GRAPH_NONE) { ok=type->kind=='D' || type->kind=='P'; continue; } /* untyped: a section, or
                                                                                        a stream that unpacks raw */
            ok=target<graph->count;
            if (!ok) break;
            char kind=graph->types[target].kind;
            if (type->kind=='L') ok=kind=='F' || kind=='T';
            if (type->kind=='A') ok=kind=='F' || (i==1 && kind=='T');
            if (type->kind=='C') ok=kind=='F';
            if (type->kind=='T' || type->kind=='R') ok=kind=='F';
            if (type->kind=='X') {
                const GType *record=&graph->types[target];
                ok=kind=='F';
                for (u32 k=0;ok && k<record->n;k++) ok=!(record->items[k]&GRAPH_REF);
            }
            if (type->kind=='T' && graph->types[target].size>type->size) type->size=graph->types[target].size;
        }
    }
    for (u32 t=0;ok && t<graph->count;t++) {
        GType *type=&graph->types[t];
        if (type->kind=='A' || type->kind=='C') {
            ok=gexpr_fits(&type->count,&graph->types[type->items[0]]);
            if (ok && type->kind=='C') ok=gexpr_fits(&type->payload,&graph->types[type->items[1]]);
        }
    }
    if (!ok) {
        free_graph(graph);
        return NULL;
    }
    return graph;
}
/* Parse kind + fields into layout (SWAP16, SWAP32, STRUCT, TAGGED, GRAPH, RAW); 0 on a malformed one. */
static int parse_layout(Layout *layout,N64cResKind kind,const char *fields)
{
    memset(layout,0,sizeof *layout);
    layout->kind=kind;
    if (kind==N64C_RES_GRAPH) {
        layout->graph=parse_graph(fields);
        layout->stride=1;
        return layout->graph!=NULL;
    }
    if (kind==N64C_RES_TAGGED) {
        if (!fields || n_tagged>=(int)(sizeof tagged_pool/sizeof tagged_pool[0])) return 0;
        Tagged *tagged=&tagged_pool[n_tagged];
        memset(tagged,0,sizeof *tagged);
        if (!parse_tagged(tagged,fields)) return 0;
        layout->tagged=tagged;
        layout->stride=1;
        n_tagged++;
    } else if (kind==N64C_RES_STRUCT) {
        unsigned count=0;
        if (!fields) return 0;
        for (const char *p=fields;*p;p++) {
            if (*p==' ') continue;
            u32 width=field_width(*p);
            if (!width || count>=sizeof layout->fields-1) return 0;
            layout->fields[count++]=*p;
            layout->stride+=width;
        }
        if (!count) return 0;
    } else if (kind==N64C_RES_RAW || kind==N64C_RES_SWAP16 || kind==N64C_RES_SWAP32) {
        if (fields) return 0;
        layout->stride=kind==N64C_RES_SWAP16 ? 2 : kind==N64C_RES_SWAP32 ? 4 : 1;
        layout->fields[0]=(char)('0'+layout->stride);
    } else {
        return 0;
    }
    return 1;
}
typedef struct { u32 at, unpacked, type; } Stream; /* a P node met by a walk: offset, unpacked bytes, type */
typedef u32 Planes[3]; /* an X node: records offset, count, F type */
static u8 *graph_widths(const Graph *graph,u32 root,const u8 *data,u32 bytes,Stream **streams,u32 *n_streams,
                       Planes **planes,u32 *n_planes);
int n64c_pi_reserve(size_t count)
{
    if (count>SIZE_MAX/sizeof *res) return -1;
    if (count<=cap_res) return 0;
    Res *grown=realloc(res,count*sizeof *grown);
    if (!grown) return -1;
    res=grown;
    cap_res=count;
    return 0;
}
/* Validate a disjoint extent and reserve its slot before allocating any layout-owned data. The boot reserves
 * its generated descriptor count once; individual callers use the same allocator for their next slot. */
static int reserve_range(u32 lo,u32 hi,N64cResKind kind)
{
    if (hi<=lo) return 0;
    for (size_t i=0;i<n_res;i++)
        if (lo<res[i].hi && hi>res[i].lo && kind!=N64C_RES_BYTE_STREAM &&
            res[i].kind!=N64C_RES_BYTE_STREAM) return 0;
    return n64c_pi_reserve(n_res+1)==0;
}
int n64c_pi_register(u32 lo,u32 hi,N64cResKind kind,const char *fields)
{
    if (!reserve_range(lo,hi,kind) || ((unsigned)kind>N64C_RES_ALCTL && kind!=N64C_RES_GRAPH &&
                                  kind!=N64C_RES_UNTYPED && kind!=N64C_RES_BYTE_STREAM))
        return -1; /* IMAGE, PACKED: own calls */
    Res entry={.lo=lo,.hi=hi,.kind=kind};
    if (kind==N64C_RES_BYTE_STREAM) {
        if (fields) return -1;
        entry.stride=1;
    } else if (kind==N64C_RES_UNTYPED) {
        if (!fields || !*fields) return -1;
        snprintf(entry.fields,sizeof entry.fields,"%s",fields);
        entry.stride=1;
    } else if (kind==N64C_RES_GRAPH) { /* the graph is walked over the ROM bytes once, into a per-byte width map */
        Graph *graph=parse_graph(fields);
        u8 *bytes=graph && (rom || cart_reader) && hi-lo<=0x01000000u ? malloc(hi-lo) : NULL;
        Stream *streams=NULL;
        u32 n_streams=0;
        int ok=bytes && cart_read(lo,bytes,hi-lo)==0 &&
            (entry.widths=graph_widths(graph,0,bytes,hi-lo,&streams,&n_streams,NULL,NULL))!=NULL;
        free(bytes);
        if (ok && n_nested+(int)n_streams>cap_nested) {
            int cap=cap_nested ? cap_nested : 64;
            while (cap<n_nested+(int)n_streams) cap*=2;
            Res *grown=realloc(nested,(size_t)cap*sizeof *grown);
            ok=grown!=NULL;
            if (ok) { nested=grown; cap_nested=cap; }
        }
        for (u32 i=0;ok && i<n_streams;i++) {
            Res stream={.lo=lo+streams[i].at,.hi=lo+streams[i].at+RNC_HEADER,.kind=N64C_RES_PACKED,.stride=1,
                        .unpacked_bytes=streams[i].unpacked};
            stream.unpacked.kind=streams[i].type==GRAPH_NONE ? N64C_RES_RAW : N64C_RES_GRAPH;
            stream.unpacked.graph=streams[i].type==GRAPH_NONE ? NULL : graph; /* owned by this range's entry */
            stream.unpacked.root=streams[i].type;
            nested[n_nested++]=stream;
        }
        free(streams);
        if (!ok) { free(entry.widths); free_graph(graph); return -1; }
        entry.unpacked.graph=graph; /* kept for the nested streams; freed with the entry */
        entry.stride=1;
    } else if (kind==N64C_RES_ALCTL) {
#if defined(RAGE_NO_SDK_AUDIO) && __SIZEOF_POINTER__ > 4
        /* Native 64 bit audio decodes the container from the ROM through its own bounded reader and answers the game's
         * bank queries natively (audio_game_players.c), so no guest code reads the bytes the pager maps: they arrive
         * as stored and no width map is built. */
        if (fields || hi-lo>0x01000000u) return -1;
        entry.kind=N64C_RES_BYTE_STREAM;
        entry.stride=1;
#else
        if (fields || (!rom && !cart_reader) || hi-lo>0x01000000u) return -1;
        u8 *bytes=malloc(hi-lo), *widths=malloc(hi-lo);
        int ok=bytes && widths && cart_read(lo,bytes,hi-lo)==0 &&
            n64c_al_ctl_widths(bytes,(s32)(hi-lo),widths);
        free(bytes);
        if (!ok) { free(widths); return -1; }
        entry.widths=widths;
        entry.stride=1;
#endif
    } else {
        Layout layout;
        if (!parse_layout(&layout,kind,fields)) return -1;
        memcpy(entry.fields,layout.fields,sizeof entry.fields);
        entry.stride=layout.stride;
        entry.tagged=layout.tagged;
    }
    if ((hi-lo)%entry.stride) return -1;
    res[n_res++]=entry;
    ranges_sorted=0;
    return 0;
}
int n64c_pi_layout_fits(N64cResKind kind,const char *fields,const u8 *bytes,u32 size)
{
    if (kind==N64C_RES_GRAPH) {
        Graph *graph=parse_graph(fields);
        Stream *streams=NULL;
        u32 n_streams=0;
        u8 *widths=graph && bytes && size<=0x01000000u ? graph_widths(graph,0,bytes,size,&streams,&n_streams,NULL,NULL) : NULL;
        free(streams);
        free(widths);
        free_graph(graph);
        return widths!=NULL;
    }
#if !(defined(RAGE_NO_SDK_AUDIO) && __SIZEOF_POINTER__ > 4)
    if (kind==N64C_RES_ALCTL) {
        u8 *widths=bytes && !fields && size<=0x01000000u ? malloc(size) : NULL;
        const int ok=widths && n64c_al_ctl_widths(bytes,(s32)size,widths);
        free(widths);
        return ok;
    }
#endif
    return 1;
}
int n64c_pi_register_image(u32 lo,u32 hi,const u8 *image)
{
    if (!reserve_range(lo,hi,N64C_RES_IMAGE) || !image) return -1;
    res[n_res++]=(Res){.lo=lo,.hi=hi,.kind=N64C_RES_IMAGE,.stride=1,.image=image};
    ranges_sorted=0;
    return 0;
}
static u32 be_value(const u8 *bytes,u32 width)
{
    u32 value=0;
    for (u32 i=0;i<width;i++) value=value<<8|bytes[i];
    return value;
}
int n64c_pi_register_packed(u32 lo,u32 hi,N64cResKind kind,const char *fields)
{
    u8 raw[RNC_HEADER];
    if (!reserve_range(lo,hi,N64C_RES_PACKED) || hi-lo<RNC_HEADER || kind==N64C_RES_ALCTL || kind==N64C_RES_IMAGE ||
        kind==N64C_RES_PACKED || kind==N64C_RES_BYTE_STREAM) return -1;
    if (cart_read(lo,raw,RNC_HEADER)!=0) return -1;
    if (raw[0]!='R' || raw[1]!='N' || raw[2]!='C' || (raw[3]!=1 && raw[3]!=2) ||
        be_value(raw+8,4)>hi-lo-RNC_HEADER) return -1;
    Res entry={.lo=lo,.hi=hi,.kind=N64C_RES_PACKED,.stride=1,.unpacked_bytes=be_value(raw+4,4)};
    for (u32 at=0,i=0;i<sizeof rnc_header_widths;at+=rnc_header_widths[i++])
        for (u32 b=0;b<rnc_header_widths[i];b++) entry.header[at+b]=raw[at+rnc_header_widths[i]-1-b];
    if (kind==N64C_RES_UNTYPED) {
        if (!fields || !*fields) return -1;
        snprintf(entry.fields,sizeof entry.fields,"%s",fields);
        entry.unpacked.kind=N64C_RES_UNTYPED;
    } else if (!parse_layout(&entry.unpacked,kind,fields)) return -1;
    res[n_res++]=entry;
    ranges_sorted=0;
    return 0;
}
static int convert_field(u8 *bytes,char field)
{
    u32 width=field_width(field);
    if (field=='p') {
        u32 original=(u32)bytes[0]<<24 | (u32)bytes[1]<<16 |
            (u32)bytes[2]<<8 | bytes[3];
        u32 native=0;
        if (original && (!relocate || !relocate(original,&native,relocate_user) || !native)) return 0;
        memcpy(bytes,&native,4);
    } else {
        for (u32 a=0,b=width-1;a<b;a++,b--) {
            u8 value=bytes[a];bytes[a]=bytes[b];bytes[b]=value;
        }
    }
    return 1;
}
/* A DMA that cuts a typed field tells the cut probe (n64c_probe.h): the wave-5 cut table. */
/* The destination's bytes before this thread's DMA overwrote them, at both ends (a cut field reaches at most 7 bytes
 * into the DMA): a host byte of a cut field the DMA delivers no guest byte to keeps this value. */
typedef struct { const u8 *ram; u32 bytes; u8 head[8], tail[8]; } Prior;
static void prior_take(Prior *prior,const u8 *ram,u32 bytes)
{
    prior->ram=ram;prior->bytes=bytes;
    const u32 n=bytes<8 ? bytes : 8;
    memcpy(prior->head,ram,n);
    memcpy(prior->tail+8-n,ram+bytes-n,n);
}
/* The value host byte at had before the DMA (at lies in the DMA's range, within 8 bytes of one end). */
static u8 prior_byte(const Prior *prior,const u8 *at)
{
    const size_t from=(size_t)(at-prior->ram);
    return from<8 ? prior->head[from] : prior->tail[8-(prior->bytes-from)];
}
/* A transport boundary may cut a typed field. Whole fields convert in the DMA buffer. A cut field is materialized
 * from the cartridge and converted once; each guest byte the DMA delivers then goes to its mirrored host byte inside
 * the field (a converted field holds guest byte g at host byte width-1-g: every conversion reverses the bytes, a
 * relocated pointer is stored little-endian). That is the cartridge's behaviour: the field holds the guest bytes
 * delivered so far and keeps its other bytes, and a later DMA of the rest completes the native value. The mirrored
 * bytes may lie outside the DMA's host range but never outside the field, which is guest RAM of the same DMA's
 * destination record. */
/* Host byte h of a cut field (first host byte host) holds guest byte width-1-h: delivered (guest in [glo, ghi)) it
 * takes the converted value's byte; not delivered, it keeps its value from before the DMA (the read already wrote raw
 * bytes over the part of the field inside the DMA's host range [dlo, dhi) of destination). */
static void cut_bytes(u8 *host,u32 width,uint64_t glo,uint64_t ghi,const u8 *native,u8 *destination,uint64_t dlo,
                      uint64_t dhi,const Prior *prior)
{
    for (u32 h=0;h<width;h++) {
        const u32 guest=width-1-h;
        u8 *const at=host+h;
        const int inside=at>=destination+dlo && at<destination+dhi;
        if (guest>=glo && guest<ghi) *at=native[h];
        else if (inside) *at=prior_byte(prior,at);
    }
}
static int fix_field(char field,uint64_t position,uint64_t start,uint64_t finish,u32 dev,u8 *destination,
                     const Prior *prior)
{
    const u32 width=field_width(field);
    const uint64_t next=position+width;
    if (!width || position>=finish || next<=start) return 1;
    if (position>=start && next<=finish)
        return convert_field(destination+(size_t)(position-dev),field);
    u8 native[8];
    if (cart_read(position,native,width)!=0 ||
        !convert_field(native,field)) return 0;
    const uint64_t lo=position>start ? position : start;
    const uint64_t hi=next<finish ? next : finish;
    u8 *const host=destination-(ptrdiff_t)((int64_t)dev-(int64_t)position); /* the field's first host byte */
    cut_bytes(host,width,lo-position,hi-position,native,destination,start-dev,finish-dev,prior);
    if (n64c_pi_cut_probe) {
        const char name[2]={field,0};
        n64c_pi_cut_probe(name,(u32)position,width,(u32)(lo-position),(u32)(hi-position),dev,(u32)(uintptr_t)host);
    }
    return 1;
}
/* Convert the intersection of a typed record and the requested DMA. */
static int fix_record(const char *fields,uint64_t record,uint64_t start,uint64_t finish,u32 dev,u8 *destination,
                      const Prior *prior)
{
    uint64_t position=record;
    for (const char *field=fields;*field;field++) {
        if (!fix_field(*field,position,start,finish,dev,destination,prior)) return 0;
        position+=field_width(*field);
    }
    return 1;
}
/* The tag of the record at ROM address at, read from the file (big-endian); -1 when it is not readable. */
static int64_t record_tag(const Tagged *tagged,uint64_t at)
{
    u8 raw[4];
    if (cart_read(at+tagged->offset,raw,tagged->width)!=0) return -1;
    int64_t value=0;
    for (u32 i=0;i<tagged->width;i++) value=value<<8|raw[i];
    return value;
}
static int fix_tagged(const Res *entry,uint64_t start,uint64_t finish,u32 dev,u8 *destination,const Prior *prior)
{
    const Tagged *tagged=entry->tagged;
    for (uint64_t record=entry->lo;record<finish;) {
        int64_t tag=record_tag(tagged,record);
        const TagLayout *layout=NULL;
        for (u32 i=0;tag>=0 && i<tagged->count;i++)
            if (tagged->layout[i].tag==(u32)tag) layout=&tagged->layout[i];
        if (!layout || record+layout->stride>entry->hi) return 0;
        uint64_t next=record+layout->stride;
        if (next>start && !fix_record(layout->fields,record,start,finish,dev,destination,prior)) return 0;
        record=next;
    }
    return 1;
}
/* Width maps mark a field's first byte. Include fields that start up to seven
 * bytes before the DMA, since graph scalar widths can be as large as eight. */
static int fix_widths(const Res *entry,uint64_t start,uint64_t finish,u32 dev,u8 *destination,const Prior *prior)
{
    for (uint64_t at=start>entry->lo+7 ? start-7 : entry->lo;at<finish;at++) {
        u32 width=entry->widths[at-entry->lo];
        if (width && !fix_field((char)('0'+width),at,start,finish,dev,destination,prior)) return 0;
    }
    return 1;
}
/* The byte-order gate: a DMA reached a blob nothing types. Stop naming it (exit 78, like a misfit layout), or with
 * the untyped probe (n64c_probe.h) answer to serve its bytes raw (a diagnostic run that lists every untyped blob). */
static void untyped(Res *entry,u32 dev)
{
    if (n64c_untyped_probe && n64c_untyped_probe(entry->fields,entry->lo)) return;
    fprintf(stderr,"boot-input: DMA of ROM 0x%08x reads blob %s (ROM 0x%08x-0x%08x), which has no byte-order layout: "
            "add a blob_layouts row or a byte_streams declaration to the manifest\n",dev,entry->fields,entry->lo,
            entry->hi);
    fflush(stderr);
    _Exit(78);
}
/* Typed ranges are disjoint; BYTE_STREAM rows only supply coverage and may overlap
 * them. Keep coverage rows at the end, so both lo and hi are ordered in the typed
 * prefix. Registration can resume after a DMA; the next lookup sorts it once. */
static int compare_ranges(const void *left,const void *right)
{
    const Res *a=left,*b=right;
    int a_coverage=a->kind==N64C_RES_BYTE_STREAM;
    int b_coverage=b->kind==N64C_RES_BYTE_STREAM;
    if (a_coverage!=b_coverage) return a_coverage-b_coverage;
    return (a->lo>b->lo)-(a->lo<b->lo);
}
static size_t first_fixup(u32 dev)
{
    if (!ranges_sorted) {
        if (n_res>1) qsort(res,n_res,sizeof *res,compare_ranges);
        n_fixup=n_res;
        while (n_fixup && res[n_fixup-1].kind==N64C_RES_BYTE_STREAM) n_fixup--;
        ranges_sorted=1;
    }
    size_t lo=0,hi=n_fixup;
    while (lo<hi) {
        size_t mid=lo+(hi-lo)/2;
        if (res[mid].hi<=dev) lo=mid+1;
        else hi=mid;
    }
    return lo;
}
static int fixup(u32 dev,u8 *destination,u32 bytes,const Prior *prior)
{
    uint64_t end=(uint64_t)dev+bytes;
    if (!bytes) return 1;
    for (size_t i=first_fixup(dev);i<n_fixup && res[i].lo<end;i++) {
        Res *entry=&res[i];
        uint64_t start=dev>entry->lo ? dev : entry->lo;
        uint64_t finish=end<entry->hi ? end : entry->hi;
        if (start>=finish || entry->kind==N64C_RES_RAW) continue;
        /* a read of the blob starts inside it; a bulk copy that only passes over it (a whole-cartridge DMA) is not */
        if ((entry->kind==N64C_RES_UNTYPED || (entry->kind==N64C_RES_PACKED && entry->unpacked.kind==N64C_RES_UNTYPED))
            && dev>=entry->lo)
            untyped(entry,dev);
        if (entry->kind==N64C_RES_UNTYPED) continue;
        if (entry->kind==N64C_RES_TAGGED) {
            if (!fix_tagged(entry,start,finish,dev,destination,prior)) return 0;
            continue;
        }
        if (entry->kind==N64C_RES_ALCTL || entry->kind==N64C_RES_GRAPH) {
            if (!fix_widths(entry,start,finish,dev,destination,prior)) return 0;
            continue;
        }
        if (entry->kind==N64C_RES_PACKED) {
            /* the host-order header, field by field; a cut field gets its delivered guest bytes mirrored (fix_field) */
            for (u32 at=0,i=0;i<sizeof rnc_header_widths;at+=rnc_header_widths[i++]) {
                const uint64_t position=entry->lo+at,next=position+rnc_header_widths[i];
                if (position>=finish || next<=start) continue;
                const u32 width=rnc_header_widths[i];
                const uint64_t lo=position>start ? position : start,hi=next<finish ? next : finish;
                u8 *const host=destination-(ptrdiff_t)((int64_t)dev-(int64_t)position);
                if (position>=start && next<=finish) memcpy(host,entry->header+at,width);
                else {
                    cut_bytes(host,width,lo-position,hi-position,entry->header+at,destination,start-dev,finish-dev,prior);
                    if (n64c_pi_cut_probe)
                        n64c_pi_cut_probe("rnc",(u32)position,width,(u32)(lo-position),(u32)(hi-position),dev,
                                          (u32)(uintptr_t)host);
                }
            }
            continue;
        }
        if (entry->kind==N64C_RES_IMAGE) {
            /* a native data image has no field map: a DMA edge off a word boundary would cut a field unmirrored.
             * The guest's image DMAs (pager pages, boot loads) are word-aligned; the diagnostic names any that is not */
            if (n64c_pi_cut_probe && (((start-entry->lo)&3) || ((finish-entry->lo)&3)))
                n64c_pi_cut_probe("image",entry->lo,0,(u32)(start-entry->lo),(u32)(finish-entry->lo),dev,
                                  (u32)(uintptr_t)destination);
            memcpy(destination+(size_t)(start-dev),entry->image+(size_t)(start-entry->lo),(size_t)(finish-start));
            continue;
        }
        uint64_t record=entry->lo+(start-entry->lo)/entry->stride*entry->stride;
        for (;record<finish;record+=entry->stride) {
            if (!fix_record(entry->fields,record,start,finish,dev,destination,prior)) return 0;
        }
    }
    return 1;
}
/* Room for one more entry in both arrays (a drop can split one entry in two). Out of memory is a named stop: a lost
 * origin would leave the unpacked bytes of a stream in the wrong byte order with nothing said. */
static void reserve_origin(void)
{
    if (n_origin+2<=cap_origin) return;
    const size_t cap=cap_origin ? cap_origin*2 : 256;
    Origin *grown=realloc(origin,cap*sizeof *grown), *scratch=realloc(origin_scratch,cap*sizeof *scratch);
    if (grown) origin=grown;
    if (scratch) origin_scratch=scratch;
    if (!grown || !scratch) {
        fprintf(stderr,"boot-input: out of memory growing the ROM provenance table\n");
        fflush(stderr);
        _Exit(78);
    }
    cap_origin=cap;
}
/* Drop the origins of RAM [lo, hi): entries it covers go, entries it cuts keep their outside parts. */
static void drop_origins(uintptr_t lo,uintptr_t hi)
{
    reserve_origin();
    size_t n=0;
    for (size_t i=0;i<n_origin;i++) {
        Origin o=origin[i];
        if (o.hi<=lo || o.lo>=hi) { origin_scratch[n++]=o; continue; }
        if (o.lo<lo) origin_scratch[n++]=(Origin){o.lo,lo,o.dev};
        if (o.hi>hi) origin_scratch[n++]=(Origin){hi,o.hi,o.dev+(u32)(hi-o.lo)};
    }
    memcpy(origin,origin_scratch,n*sizeof origin[0]);
    n_origin=n;
}
static void remember(const void *ram,u32 bytes,u32 dev)
{
    uintptr_t lo=(uintptr_t)ram;
    if (!bytes) return;
    pthread_mutex_lock(&origin_lock);
    drop_origins(lo,lo+bytes);
    origin[n_origin++]=(Origin){lo,lo+bytes,dev};
    pthread_mutex_unlock(&origin_lock);
}
int n64c_pi_origin(const void *ram,u32 *dev)
{
    uintptr_t at=(uintptr_t)ram;
    int found=0;
    pthread_mutex_lock(&origin_lock);
    for (size_t i=n_origin;i-- && !found;)
        if (origin[i].lo<=at && at<origin[i].hi) {
            if (dev) *dev=origin[i].dev+(u32)(at-origin[i].lo);
            found=1;
        }
    pthread_mutex_unlock(&origin_lock);
    return found;
}
int n64c_pi_transport(const void *ram)
{
    u32 dev;
    if (!n64c_pi_origin(ram,&dev)) return 0;
    for (size_t i=0;i<n_res;i++)
        if (res[i].lo<=dev && dev<res[i].hi && res[i].kind!=N64C_RES_RAW && res[i].kind!=N64C_RES_BYTE_STREAM &&
            res[i].kind!=N64C_RES_UNTYPED)
            return 0;
    return 1;
}
void n64c_pi_forget(const void *ram,u32 bytes)
{
    if (!bytes) return;
    pthread_mutex_lock(&origin_lock);
    drop_origins((uintptr_t)ram,(uintptr_t)ram+bytes);
    pthread_mutex_unlock(&origin_lock);
}
/* A cartridge read the game cannot do without stops by name: the bytes are not zeros the game may carry on with, and the
 * failure would surface much later at an unrelated place. */
static _Noreturn void cart_stop(const char *what,u32 rom_offset,u32 bytes)
{
    fprintf(stderr,"boot-input: cannot read %u bytes of the cartridge at ROM 0x%08x for %s: the image is damaged or "
            "truncated\n",bytes,rom_offset,what);
    fflush(stderr);
    _Exit(78);
}
/* The read of a DMA. guest: the game started it, so a read the image cannot serve is a stop and not a return code. */
static int pi_read(u32 address,void *destination,u32 bytes,int guest)
{
    if ((!rom && !cart_reader) || !destination) return -1;
#ifdef N64C_HOST_NATIVE
    n64c_host_ram_prepare(destination, bytes); /* the read below is a system call: guest pages must be accessible */
#endif
    Prior prior;
    prior_take(&prior,destination,bytes);
    if (cart_read(address & 0x0FFFFFFF,destination,bytes)!=0) {
        if (guest) cart_stop("a DMA",address & 0x0FFFFFFF,bytes);
        return -1;
    }
    if (!fixup(address & 0x0FFFFFFF,destination,bytes,&prior)) return -1;
    remember(destination,bytes,address & 0x0FFFFFFF);
    return 0;
}

int n64c_pi_read(u32 address,void *destination,u32 bytes)
{
    return pi_read(address,destination,bytes,0);
}

int n64c_pi_read_from(const char *path,u32 address,void *destination,u32 bytes)
{
    FILE *other=path ? fopen(path,"rb") : NULL;
    if (!other) return -1;
    /* The read goes through the same layout conversion as every other, over this file instead of the cartridge. The
     * cartridge's own file and reader are put aside and come back as they were, so nothing is reopened. */
    FILE *held=rom;
    const N64cPiReader held_reader=cart_reader;
    rom=other;
    cart_reader=NULL;
    const int result=n64c_pi_read(address,destination,bytes);
    rom=held;
    cart_reader=held_reader;
    fclose(other);
    return result;
}

int n64c_pi_read_raw(u32 address,void *destination,u32 bytes)
{
    if ((!rom && !cart_reader) || !destination) return -1;
    return cart_read(address & 0x0FFFFFFF,destination,bytes);
}

int n64c_pi_seed_window(void *destination,u32 bytes)
{
    if (!cart_range)
        return n64c_pi_read(0,destination,bytes);
#ifdef N64C_HOST_NATIVE
    n64c_host_ram_prepare(destination,bytes);
#endif
    Prior prior;
    prior_take(&prior,destination,bytes);
    for (size_t i=0;;i++) {
        u32 offset, size;
        if (!cart_range(cart_context,i,&offset,&size))
            break;
        if (!size || offset>bytes || size>bytes-offset ||
            cart_read(offset,(u8 *)destination+offset,size))
            return -1;
    }
    /* Type the complete address window once, as for a cartridge snapshot.
     * Extent boundaries in the pack are storage boundaries, not DMA starts. */
    if (!fixup(0,destination,bytes,&prior))
        return -1;
    remember(destination,bytes,0);
    return 0;
}
/* Run-on diagnostics: the parts of a guest DMA no byte-order row (resources, loads, packed streams, overlay image)
 * covers. Those bytes reach the game big-endian; the first reader decides whether that is right (texels, ADPCM). */
static void layout_misses(u32 dev,const void *ram,u32 bytes)
{
    if (!n64c_diag_layout || !bytes) return;
    const uint64_t end=(uint64_t)dev+bytes;
    for (uint64_t cursor=dev;cursor<end;) {
        const Res *next=NULL;
        for (size_t i=0;i<n_res;i++)
            if (res[i].hi>cursor && res[i].lo<end && (!next || res[i].lo<next->lo)) next=&res[i];
        if (!next) {
            n64c_diag_layout("dma",(u32)cursor,(u32)(end-cursor),(const u8 *)ram+(cursor-dev));
            return;
        }
        if (next->lo>cursor)
            n64c_diag_layout("dma",(u32)cursor,(u32)(next->lo-cursor),(const u8 *)ram+(cursor-dev));
        if (next->hi>cursor) cursor=next->hi;
    }
}
/* An RNC stream outside every registered range: its blob fact is missing, so link.py registered nothing (not even
 * UNTYPED) and the bytes reach the game big-endian. The game's own magic test (the word 'RNC' then the method) then
 * fails on the raw header, and it copies the packed bytes as if they were the unpacked resource (resource bank children
 * 6 and 7 at boot 231). A guest DMA that starts on such a header stops naming the ROM offset (run-on: logged, raw). */
void n64c_pi_stop_unfacted_stream(u32 dev,unsigned method)
{
    fprintf(stderr,"boot-input: ROM 0x%08x starts an RNC%u stream no blob fact names (so it has no byte-order "
            "layout): add its blob fact to the source's blobs.toml and a blob_layouts row to the manifest\n",dev,method);
    fflush(stderr);
    _Exit(78);
}
static void unfacted_stream(u32 dev,const void *ram,u32 bytes)
{
    const u8 *b=ram;
    if (bytes<4 || b[0]!='R' || b[1]!='N' || b[2]!='C' || (b[3]!=1 && b[3]!=2)) return;
    for (size_t i=0;i<n_res;i++)
        if (res[i].lo<=dev && dev<res[i].hi) return;
    char subject[48];
    snprintf(subject,sizeof subject,"unfacted-rnc-0x%08x",dev);
    if (n64c_diag_stop && n64c_diag_stop(subject,1)) return; /* run-on: served raw */
    n64c_pi_stop_unfacted_stream(dev,b[3]);
}
/* A DMA the guest starts (osPiStartDma, osPiRawStartDma, the PI registers): the read, then the run-on check. */
int n64c_pi_dma(u32 address,void *destination,u32 bytes)
{
    if (pi_read(address,destination,bytes,1)!=0) return -1;
    unfacted_stream(address & 0x0FFFFFFF,destination,bytes);
    layout_misses(address & 0x0FFFFFFF,destination,bytes);
    return 0;
}
s32 osPiStartDma(OSIoMesg *io, s32 pri, s32 dir, u32 devAddr, void *dram, size_t n, OSMesgQueue *mq)
{
    (void)pri;
    if (dir != OS_READ || !dram)
        return -1;
    if (n>UINT32_MAX || n64c_pi_dma(devAddr,dram,(u32)n)!=0) return -1;
    if (n64c_trace_event) n64c_trace_event("first PI DMA");
    if (io)
        io->status = 0;
    OSMesg m;
    m.ptr = io;
    osSendMesg(mq ? mq : (io ? io->retQueue : NULL), m, OS_MESG_NOBLOCK);
    return 0;
}
/* The original programs the PI registers itself (dram, cart address, length) and learns completion
 * from the PI interrupt it registered with osSetEventMesg; the native read completes in the call. */
s32 osPiRawStartDma(s32 dir, u32 devAddr, void *dram, u32 n)
{
    if (dir != OS_READ || !dram || n64c_pi_dma(devAddr,dram,n)!=0)
        return -1;
    n64c_event_post(OS_EVENT_PI);
    return 0;
}
s32 osPiReadIo(u32 devAddr, u32 *data)
{
    u8 b[4];
    if (cart_read(devAddr & 0x0FFFFFFF,b,4)!=0)
        return -1;
    *data = (u32)b[0] << 24 | (u32)b[1] << 16 | (u32)b[2] << 8 | b[3];
    return 0;
}
/* Unpacked bytes (big-endian, in a buffer) to host order by layout. 0 when the layout does not fit them. */
static int convert_run(const char *fields,u8 *data,u32 at,u32 end)
{
    for (const char *field=fields;*field;field++) {
        u32 width=field_width(*field);
        if (at+width>end || !convert_field(data+at,*field)) return 0;
        at+=width;
    }
    return 1;
}
static const TagLayout *tag_layout(const Tagged *tagged,const u8 *record,u32 room)
{
    if (tagged->offset+tagged->width>room) return NULL;
    u32 tag=be_value(record+tagged->offset,tagged->width);
    for (u32 i=0;i<tagged->count;i++)
        if (tagged->layout[i].tag==tag) return &tagged->layout[i];
    return NULL;
}
/* GRAPH walk: mark each typed byte's width in map (first byte w, the others 9), then convert by the map. */
typedef struct {
    const Graph *graph; const u8 *data; u8 *map; u32 bytes; u32 (*seen)[2]; u32 n_seen, cap_seen;
    Stream *streams; u32 n_streams, cap_streams; /* the P nodes met */
    Planes *planes; u32 n_planes, cap_planes; int planes_ok; /* the X nodes met; 0: a ROM range, X does not fit */
} Walk;
static int same_swapped(const u8 *bytes,u32 width)
{
    for (u32 a=0,b=width-1;a<b;a++,b--)
        if (bytes[a]!=bytes[b]) return 0;
    return 1;
}
/* Records may share bytes (the build tools reuse equal byte runs); two widths for one byte are only a conflict when
 * the order matters, i.e. unless both fields read the same swapped or not. */
static int mark(Walk *walk,u32 at,u32 width)
{
    if (at+width>walk->bytes) return 0;
    for (u32 i=0;i<width;i++) {
        u8 value=i ? 9 : (u8)width;
        if (walk->map[at+i] && walk->map[at+i]!=value) {
            u32 other=at+i;
            while (other>0 && walk->map[other]==9) other--;
            return same_swapped(walk->data+at,width) && walk->map[other]<=8 &&
                same_swapped(walk->data+other,walk->map[other]);
        }
    }
    memset(walk->map+at,9,width);
    walk->map[at]=(u8)width;
    return 1;
}
/* The section starts of the directory at [at, limit): the u32 count n, n section offsets and the end offset (every
 * directory of the five cartridges carries one, even an empty one), all from at; the table runs to the first section.
 * NULL when the table does not fit, an offset is out of order or the end offset is not inside the extent. */
static u32 *sections(const Walk *walk,u32 at,u32 limit,u32 *count,u32 *table)
{
    if (at+4>limit) return NULL;
    u32 n=be_value(walk->data+at,4);
    if (n>=(limit-at-4)/4) return NULL;
    const u32 words=4u+4u*(n+1);
    const u32 first=n ? be_value(walk->data+at+4,4) : words;
    if (first<words || first>limit-at || first%4) return NULL;
    const u32 end=be_value(walk->data+at+4+4*n,4);
    if (end<first || end>limit-at) return NULL;
    u32 *starts=malloc(((size_t)n+1)*sizeof *starts);
    if (!starts) return NULL;
    for (u32 i=0;i<n;i++) starts[i]=at+be_value(walk->data+at+4+4*i,4);
    starts[n]=at+end;
    for (u32 i=0;i<n;i++)
        if (starts[i]<at+first || starts[i]>starts[i+1]) { free(starts); return NULL; }
    *count=n;
    *table=first;
    return starts;
}
static int graph_value(const Walk *walk,const GExpr *expr,u32 at,u32 limit,u32 *out)
{
    uint64_t value=expr->scale;
    for (u32 i=0;i<expr->n;i++) {
        u32 offset=expr->fields[2*i], width=expr->fields[2*i+1];
        if (at>limit || offset>limit-at || width>limit-at-offset) return 0;
        u32 factor=be_value(walk->data+at+offset,width);
        if (factor && value>UINT64_MAX/factor) return 0;
        value*=factor;
    }
    value/=expr->divisor;
    if (value>UINT32_MAX) return 0;
    *out=(u32)value;
    return 1;
}
static int walk_type(Walk *walk,u32 type,u32 at,u32 limit,const u32 *bases,u32 n_bases,int depth)
{
    const GType *t=&walk->graph->types[type];
    if (depth>64 || at>limit || limit>walk->bytes) return 0;
    for (u32 i=0;i<walk->n_seen;i++)
        if (walk->seen[i][0]==type && walk->seen[i][1]==at) return 1; /* shared record, typed once */
    if (walk->n_seen==walk->cap_seen) {
        u32 (*grown)[2]=realloc(walk->seen,(walk->cap_seen=walk->cap_seen ? walk->cap_seen*2 : 64)*sizeof *grown);
        if (!grown) return 0;
        walk->seen=grown;
    }
    walk->seen[walk->n_seen][0]=type;
    walk->seen[walk->n_seen++][1]=at;
    if (t->kind=='F') {
        if (at+t->size>limit) return 0;
        for (u32 i=0;i<t->n;i++) {
            u32 item=t->items[i];
            if (!(item&GRAPH_REF)) {
                if (!mark(walk,at,item)) return 0;
                at+=item;
                continue;
            }
            if (!mark(walk,at,4)) return 0;
            u32 offset=be_value(walk->data+at,4), section=(item>>16)&0x7FFF;
            at+=4;
            if (!offset || offset==0xFFFFFFFFu) continue;
            if (section>=n_bases) return 0;
            u32 target=bases[section]+offset, end=bases[section+1];
            if (offset>=end-bases[section] || !walk_type(walk,item&0xFFFF,target,end,bases,n_bases,depth+1))
                return 0;
        }
        return 1;
    }
    if (t->kind=='P') { /* a nested RNC stream: its header fields, the packed bytes raw */
        static const u8 header_widths[]={4,4,4,2,2,1,1};
        const u8 *h=walk->data+at;
        if (at+RNC_HEADER>limit || h[0]!='R' || h[1]!='N' || h[2]!='C' || (h[3]!=1 && h[3]!=2) ||
            be_value(h+8,4)>limit-at-RNC_HEADER) return 0;
        for (u32 i=0,p=at;i<sizeof header_widths;p+=header_widths[i++])
            if (!mark(walk,p,header_widths[i])) return 0;
        if (walk->n_streams==walk->cap_streams) {
            Stream *grown=realloc(walk->streams,(walk->cap_streams=walk->cap_streams ? walk->cap_streams*2 : 16)*
                                  sizeof *grown);
            if (!grown) return 0;
            walk->streams=grown;
        }
        walk->streams[walk->n_streams++]=(Stream){at,be_value(h+4,4),t->items[0]};
        return 1;
    }
    if (t->kind=='T') { /* the tag picks the record's variant */
        if (at+t->offset+t->width>limit) return 0;
        u32 tag=be_value(walk->data+at+t->offset,t->width);
        for (u32 k=0;k+1<t->n;k+=2)
            if (t->items[k]==tag) return walk_type(walk,t->items[k+1],at,limit,bases,n_bases,depth+1);
        return 0;
    }
    if (t->kind=='S') { /* value slots, each typed by its own selector in the rest record that follows them */
        u32 count=t->items[1], stride=t->items[2], step=t->items[3];
        if (t->size>limit-at || !walk_type(walk,t->items[0],at+count*stride,at+t->size,bases,n_bases,depth+1))
            return 0;
        for (u32 i=0;i<count;i++) {
            u32 tag=be_value(walk->data+at+t->offset+i*step,t->width), slot=GRAPH_NONE;
            for (u32 k=4;k+1<t->n;k+=2)
                if (t->items[k]==tag) slot=t->items[k+1];
            if (slot==GRAPH_NONE ||
                !walk_type(walk,slot,at+i*stride,at+(i+1)*stride,bases,n_bases,depth+1)) return 0;
        }
        return 1;
    }
    if (t->kind=='R') { /* a head record, then its element records to the end of the extent */
        const GType *head=&walk->graph->types[t->items[0]], *element=&walk->graph->types[t->items[1]];
        if (!walk_type(walk,t->items[0],at,limit,bases,n_bases,depth+1)) return 0;
        for (u32 p=at+head->size;p+element->size<=limit;p+=element->size)
            if (!walk_type(walk,t->items[1],p,limit,bases,n_bases,depth+1)) return 0;
        return 1;
    }
    if (t->kind=='A' || t->kind=='C') {
        const GType *head=&walk->graph->types[t->items[0]], *element=&walk->graph->types[t->items[1]];
        u32 count, local[2]={at,limit};
        if (head->size>limit-at || !graph_value(walk,&t->count,at,at+head->size,&count) ||
            !element->size || count>(limit-at-head->size)/element->size) return 0;
        /* A owns its reference base: section 0 is the whole array, including its head. C inherits its context. */
        if (t->kind=='A') { bases=local; n_bases=1; }
        if (!walk_type(walk,t->items[0],at,at+head->size,bases,n_bases,depth+1)) return 0;
        u32 p=at+head->size;
        for (u32 i=0;i<count;i++) {
            if (element->size>limit-p) return 0;
            u32 payload=0;
            if (t->kind=='C' && (!graph_value(walk,&t->payload,p,p+element->size,&payload) ||
                                payload>limit-p-element->size)) return 0;
            if (!walk_type(walk,t->items[1],p,p+element->size,bases,n_bases,depth+1)) return 0;
            p+=element->size+payload; /* payload bytes stay in the order consumed by their byte reader */
        }
        return 1;
    }
    if (t->kind=='X') { /* a leaf stored as byte planes: plane k holds byte k of every record */
        const GType *record=&walk->graph->types[t->items[0]];
        if (!walk->planes_ok || at+8>limit) return 0;
        u32 stride=be_value(walk->data+at,4), count=be_value(walk->data+at+4,4);
        if ((count && (stride!=record->size || count>(limit-at-8)/stride)) || !mark(walk,at,4) || !mark(walk,at+4,4))
            return 0;
        for (u32 p=at+8;p<at+8+stride*count;p++)
            if (!mark(walk,p,1)) return 0; /* claimed: the planes are reordered, never swapped in place */
        if (!count) return 1;
        if (walk->n_planes==walk->cap_planes) {
            Planes *grown=realloc(walk->planes,(walk->cap_planes=walk->cap_planes ? walk->cap_planes*2 : 8)*
                                    sizeof *grown);
            if (!grown) return 0;
            walk->planes=grown;
        }
        walk->planes[walk->n_planes][0]=at+8;
        walk->planes[walk->n_planes][1]=count;
        walk->planes[walk->n_planes++][2]=t->items[0];
        return 1;
    }
    if (t->kind=='L') {
        const GType *record=&walk->graph->types[t->items[0]];
        if (at+8>limit) return 0;
        u32 stride=be_value(walk->data+at,4), count=be_value(walk->data+at+4,4);
        if ((count && (stride!=record->size || count>(limit-at-8)/stride)) || !mark(walk,at,4) || !mark(walk,at+4,4))
            return 0;
        for (u32 i=0;i<count;i++)
            if (!walk_type(walk,t->items[0],at+8+i*stride,at+8+(i+1)*stride,bases,n_bases,depth+1)) return 0;
        return 1;
    }
    u32 count,table;
    u32 *starts=sections(walk,at,limit,&count,&table);
    if (!starts) return 0;
    int ok=1;
    for (u32 i=0;ok && i<table;i+=4) ok=mark(walk,at+i,4);
    for (u32 i=0;ok && i<count;i++) {
        u32 sub=GRAPH_NONE;
        if (t->kind=='D') {
            if (i<t->n) sub=t->items[i];
        } else if (t->kind=='E') {
            sub=t->items[0];
        } else if (starts[i]+t->offset+t->width<=starts[i+1]) {
            u32 tag=be_value(walk->data+starts[i]+t->offset,t->width);
            for (u32 k=0;k+1<t->n;k+=2)
                if (t->items[k]==tag) sub=t->items[k+1];
            ok=sub!=GRAPH_NONE; /* every tagged record has a type */
        } else {
            ok=0;
        }
        if (ok && sub!=GRAPH_NONE) ok=walk_type(walk,sub,starts[i],starts[i+1],starts,count,depth+1);
    }
    free(starts);
    return ok;
}
/* The width map of bytes typed by graph (each multi-byte field's width at its first byte, 0 elsewhere); NULL when
 * the graph does not fit the bytes. The plane leaves met go to planes; without planes (a ROM range, converted per DMA
 * piece) a plane leaf does not fit. */
static u8 *graph_widths(const Graph *graph,u32 root,const u8 *data,u32 bytes,Stream **streams,u32 *n_streams,
                       Planes **planes,u32 *n_planes)
{
    Walk walk={.graph=graph,.data=data,.bytes=bytes,.map=calloc(bytes ? bytes : 1,1),.planes_ok=planes!=NULL};
    if (!walk.map) return NULL;
    int ok=root<graph->count && walk_type(&walk,root,0,bytes,NULL,0,0);
    free(walk.seen);
    if (planes && ok) { *planes=walk.planes; *n_planes=walk.n_planes; }
    else free(walk.planes);
    if (streams) { *streams=walk.streams; *n_streams=walk.n_streams; }
    else free(walk.streams); /* streams nested in unpacked bytes are not DMA'd: only their headers are typed */
    if (!ok) { free(walk.map); if (streams) { free(*streams); *streams=NULL; *n_streams=0; } return NULL; }
    for (u32 at=0;at<bytes;at++)
        if (walk.map[at]==1 || walk.map[at]==9) walk.map[at]=0;
    return walk.map;
}
/* A plane leaf's records come back from the game's transpose (record byte k = plane k): a field of width w at offset
 * o is in host order when its planes o .. o+w-1 are reversed, so the transpose builds host-order records. */
static void reverse_planes(const GType *record,u8 *planes,u32 count)
{
    u32 offset=0;
    for (u32 i=0;i<record->n;offset+=record->items[i++])
        for (u32 a=offset,b=offset+record->items[i]-1;a<b;a++,b--)
            for (u32 k=0;k<count;k++) {
                u8 value=planes[a*count+k];planes[a*count+k]=planes[b*count+k];planes[b*count+k]=value;
            }
}
static int apply_graph(const Graph *graph,u32 root,u8 *data,u32 bytes)
{
    Planes *planes=NULL;
    u32 n_planes=0;
    u8 *widths=graph_widths(graph,root,data,bytes,NULL,NULL,&planes,&n_planes);
    if (!widths) return 0;
    for (u32 at=0;at<bytes;at++)
        if (widths[at]) convert_field(data+at,(char)('0'+widths[at]));
    for (u32 i=0;i<n_planes;i++) reverse_planes(&graph->types[planes[i][2]],data+planes[i][0],planes[i][1]);
    free(widths);
    free(planes);
    return 1;
}
static int apply_layout(const Layout *layout,u8 *data,u32 bytes)
{
    switch (layout->kind) {
    case N64C_RES_RAW: case N64C_RES_UNTYPED: /* UNTYPED: only after the untyped probe served it raw */
        return 1;
    case N64C_RES_SWAP16: case N64C_RES_SWAP32: case N64C_RES_STRUCT:
        if (bytes%layout->stride) return 0;
        for (u32 at=0;at<bytes;at+=layout->stride)
            if (!convert_run(layout->fields,data,at,at+layout->stride)) return 0;
        return 1;
    case N64C_RES_TAGGED:
        for (u32 at=0;at<bytes;) {
            const TagLayout *record=tag_layout(layout->tagged,data+at,bytes-at);
            if (!record || !convert_run(record->fields,data,at,bytes)) return 0;
            at+=record->stride;
        }
        return 1;
    case N64C_RES_GRAPH:
        return apply_graph(layout->graph,layout->root,data,bytes);
    default:
        return 0;
    }
}
#ifdef RAGE_NO_SDK_AUDIO
int n64c_pi_convert_boot_image(N64cResKind kind,const char *fields,u8 *data,u32 bytes)
{
    Layout layout;
    if (kind!=N64C_RES_SWAP16 && kind!=N64C_RES_SWAP32 && kind!=N64C_RES_STRUCT) return -1;
    if (fields && strchr(fields,'p')) return -1;
    return parse_layout(&layout,kind,fields) && apply_layout(&layout,data,bytes) ? 0 : -1;
}
#endif
#define NO_ORIGIN 0xFFFFFFFFu
/* The ROM offset of the RNC stream whose bytes (skip bytes into it) are at ram, NO_ORIGIN when no DMA wrote them. */
static u32 stream_origin(const void *ram,u32 skip)
{
    u32 dev;
    return n64c_pi_origin(ram,&dev) && dev>=skip ? dev-skip : NO_ORIGIN;
}
static const Res *packed_stream(u32 rom)
{
    if (rom==NO_ORIGIN) return NULL;
    for (size_t i=0;i<n_res;i++)
        if (res[i].kind==N64C_RES_PACKED && res[i].lo==rom) return &res[i];
    for (int i=0;i<n_nested;i++)
        if (nested[i].lo==rom) return &nested[i];
    return NULL;
}
static void stop_unpacked_layout(const Res *stream,s32 unpacked_size)
{
    char subject[48];
    snprintf(subject,sizeof subject,"rnc-layout-0x%08x",stream->lo);
    if (n64c_diag_stop && n64c_diag_stop(subject,1)) return; /* run-on: the bytes stay as unpacked */
    fprintf(stderr,"boot-input: unpacked layout of the RNC stream at ROM 0x%08x does not fit its %d bytes\n",
            stream->lo,(int)unpacked_size);
    fflush(stderr);
    _Exit(78);
}
/* The blob fact of the stream at ROM offset rom (NO_ORIGIN: bytes no cartridge DMA wrote) that unpacks to unpacked_size
 * bytes. A stream no blob fact names, or one whose fact gives another unpacked size, stops the boot (exit 78) naming the
 * stream: NULL only from a run-on diagnostic boot. */
static const Res *unpacked_fact(u32 rom,s32 unpacked_size)
{
    const Res *stream=packed_stream(rom);
    if (!stream) {
        char subject[48];
        snprintf(subject,sizeof subject,"rnc-unpack-0x%08x",rom);
        if (n64c_diag_stop && n64c_diag_stop(subject,1)) return NULL; /* run-on: the bytes stay as unpacked */
        if (rom==NO_ORIGIN)
            fprintf(stderr,"boot-input: an RNC stream is unpacked from bytes no cartridge DMA wrote (so no blob fact "
                    "can name it): unpack only streams read from the cartridge\n");
        else
            fprintf(stderr,"boot-input: the RNC stream at ROM 0x%08x is unpacked but no blob fact names it (so it has "
                    "no unpacked byte-order layout): add its blob fact to the source's blobs.toml and a "
                    "blob_layouts row to the manifest\n",rom);
        fflush(stderr);
        _Exit(78);
    }
    if ((u32)unpacked_size!=stream->unpacked_bytes) {
        stop_unpacked_layout(stream,unpacked_size);
        return NULL;
    }
    return stream;
}
/* The unpacked bytes of the stream at ROM offset rom to host order by its blob fact's layout (unpacked_fact). */
static void unpacked_layout(u32 rom,void *dst,s32 unpacked_size)
{
    n64c_pi_forget(dst,(u32)unpacked_size);
    const Res *stream=unpacked_fact(rom,unpacked_size);
    if (stream && !apply_layout(&stream->unpacked,dst,(u32)unpacked_size)) stop_unpacked_layout(stream,unpacked_size);
}
void n64c_pi_rnc1_unpack(const void *src,void *dst,s32 packed_size,s32 unpacked_size)
{
    const u32 rom=stream_origin(src,RNC_HEADER);
    n64c_rnc1_unpack(src,dst,packed_size,unpacked_size);
    unpacked_layout(rom,dst,unpacked_size);
}
void n64c_pi_rnc2_unpack(const void *header,void *dst,s32 packed_size,s32 unpacked_size)
{
    const u32 rom=stream_origin(header,0);
    const Res *stream=packed_stream(rom);
    u8 raw[RNC_HEADER];
    if (!stream) {
        n64c_rnc2_unpack(header,dst,packed_size,unpacked_size);
    } else {
        /* the header in RAM is in host order: unpack with the ROM's big-endian one */
        if (cart_read(stream->lo,raw,RNC_HEADER)!=0) cart_stop("an RNC stream header",stream->lo,RNC_HEADER);
        n64c_rnc2_unpack_parts(raw,(const u8 *)header+RNC_HEADER,dst,packed_size,unpacked_size);
    }
    unpacked_layout(rom,dst,unpacked_size);
}
/* A host-order word of the PI layer's RNC header. */
static u32 host_word(const u8 *p)
{
    u32 value;
    memcpy(&value,p,4);
    return value;
}
u8 *n64c_pi_unpack_stream(u32 dev,const void *ram,u32 bytes,u32 *unpacked)
{
    const u8 *in=ram;
    *unpacked=0;
    if (!in || bytes<RNC_HEADER || (host_word(in)&~0xFFu)!=0x524E4300u) return NULL;
    const u32 method=host_word(in)&0xFFu, decoded=host_word(in+4), packed=host_word(in+8);
    if ((method!=1 && method!=2) || packed>bytes-RNC_HEADER) return NULL;
    /* The PI layer turned this header to host order, so a blob fact names the stream: its unpacked size is the one
     * the header may give, and any other is a stop before anything is allocated. */
    if (!unpacked_fact(dev,(s32)decoded)) return NULL;
    /* the packed bytes with the header's first 16 bytes turned big-endian */
    u8 *copy=malloc((size_t)RNC_HEADER+packed);
    u8 *out=malloc(decoded);
    if (!copy || !out) {
        free(copy);
        free(out);
        return NULL;
    }
    memcpy(copy,in,(size_t)RNC_HEADER+packed);
    for (u32 word=0;word<16;word+=4)
        for (u32 i=0;i<4;i++) copy[word+i]=in[word+3-i];
    if (method==1) n64c_rnc1_unpack(copy+RNC_HEADER,out,(s32)packed,(s32)decoded);
    else n64c_rnc2_unpack_parts(copy,copy+RNC_HEADER,out,(s32)packed,(s32)decoded);
    free(copy);
    unpacked_layout(dev,out,(s32)decoded);
    *unpacked=decoded;
    return out;
}
