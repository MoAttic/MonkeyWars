/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Windows/i386 backend of the host seam (os/n64c_host.h), built with mingw-w64 (i686-w64-mingw32).
 *
 * Address windows: one pagefile-backed section (CreateFileMapping) holds RDRAM, the cartridge and the register
 * pages; every window is a view at its fixed address, never over an existing allocation. RDRAM's KSEG0 and KSEG1 windows
 * replace the placeholders the process start reserved (MapViewOfFile3); the others are a MapViewOfFileEx. Faults come
 * through a vectored exception handler. A fault on a register page is serviced like the Linux backend does it: the
 * handler copies the thread's CONTEXT, points the live one at the generic dispatch on a TLS stack, and the dispatch
 * ends in NtContinue of an OS-sized copy, including extended XState. The x87/SSE state is saved with fxsave when the handler is entered and
 * restored before NtContinue, so a fault between two floating point instructions of the game loses nothing.
 *
 * Granule: Windows maps views at 64 KiB addresses and offsets, but the guest TLB maps 4 KiB pages. A TLB page whose
 * address, physical offset and size are all multiples of 64 KiB is a second view of the section (a true alias). Any
 * other page is kept coherent in software: the virtual page is a private page and the RDRAM frame behind it
 * (through both KSEG0 and KSEG1) is protected whenever the virtual page holds the current bytes, and the other way
 * round. A touch of the side that does not hold them faults, the handler copies the page across and swaps the
 * protections, and the instruction runs again. Exactly one side of a frame is accessible at a time. This needs no
 * instruction decoding, so it works for every access the game or the shim makes, REP MOVS included; only a system
 * call that writes into a frame (ReadFile into RDRAM) cannot be faulted in, which n64c_host_ram_prepare covers. */
#if defined(_WIN32) && (defined(__i386__) || defined(__x86_64__))
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "win_context.h"
#include "n64c_host.h"
#include "win_space.h"
#include "stack_place.h"
#include "../core/n64c_memory.h"
#include "../../code/debug/native_diag.h"
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

_Static_assert(sizeof(CONTEXT)<=sizeof(N64cHostContext),"N64cHostContext holds a CONTEXT");
extern IMAGE_DOS_HEADER __ImageBase;
enum { PAGE=4096, GRANULE=65536, FRAMES=2048 /* 8 MiB of RDRAM */, KSEG0=0x80000000u, KSEG1=0xA0000000u };

/* The guest's virtual pages (osMapTLB) live below the image, in the zones of win_space.h. The process start reserves them as
 * placeholders before anything else allocates (n64c_host_process_start); a TLB mapping replaces the placeholders it covers
 * and gives them back when it ends. A range outside the zones, or one the start could not reserve, is mapped directly. */
static N64cSpace space;
/* RDRAM's KSEG0 and KSEG1 windows, held the same way from the process start (win_space.h). A test that runs without the
 * launcher holds none and maps them directly. */
static N64cKseg kseg;

static HANDLE section;
static PVOID veh_handle;
static DWORD context_slot=FLS_OUT_OF_INDEXES;
static VOID CALLBACK context_free(PVOID value)
{
    N64cWinContext *state=value;
    if (state) {
        n64c_win_context_destroy(state);
        HeapFree(GetProcessHeap(),0,state);
    }
}
static N64cWinContext *context_current(void)
{
    N64cWinContext *state=FlsGetValue(context_slot);
    if (!state) {
        state=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *state);
        if (!state) { SetLastError(ERROR_NOT_ENOUGH_MEMORY);return NULL; }
        if (!FlsSetValue(context_slot,state)) { HeapFree(GetProcessHeap(),0,state);return NULL; }
    }
    return state;
}
static _Noreturn void context_stop(const char *operation)
{
    const DWORD error=GetLastError();
    fprintf(stderr,"n64compat: %s Windows fault context failed: error %lu\n",operation,(unsigned long)error);
    _exit(78);
}
static CRITICAL_SECTION lock;
static int lock_ready;

size_t n64c_host_page_size(void)
{
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    return info.dwPageSize;
}
size_t n64c_host_granule(void) { return GRANULE; }
uintptr_t n64c_host_image_start(void) { return (uintptr_t)&__ImageBase; }
int n64c_host_in_code(uintptr_t addr)
{
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery((LPCVOID)addr,&mbi,sizeof mbi)) return 0;
    const DWORD exec=PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY;
    return mbi.State==MEM_COMMIT && (mbi.Protect&exec)!=0;
}

int n64c_host_store_create(size_t bytes)
{
    if (!lock_ready) { InitializeCriticalSection(&lock);lock_ready=1; }
    section=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE|SEC_COMMIT,
        (DWORD)((uint64_t)bytes>>32),(DWORD)bytes,NULL);
    return section!=NULL;
}
static void release_blocks(void);
void n64c_host_store_close(void)
{
    release_blocks();
    if (section) { CloseHandle(section);section=NULL; }
}
static DWORD native_protection(int protection)
{
    return protection==N64C_PROT_RW ? PAGE_READWRITE : protection==N64C_PROT_READ ? PAGE_READONLY : PAGE_NOACCESS;
}
static void unmap_view(void *view)
{
    if (!n64c_space_kseg_view_end(&kseg,(uintptr_t)view)) UnmapViewOfFile(view);
}
void *n64c_host_map(uintptr_t address,size_t bytes,size_t offset,int protection)
{
    void *view;
    const int held=offset<=UINT32_MAX ? n64c_space_kseg_view(&kseg,address,bytes,(uint32_t)offset) : 0;
    if (held<0) return NULL;
    if (held) view=(void *)address; /* the view replaced the window's placeholder */
    else {
        view=MapViewOfFileEx(section,FILE_MAP_WRITE,(DWORD)((uint64_t)offset>>32),(DWORD)offset,bytes,(void *)address);
        if (!view) return NULL;
        if (view!=(void *)address) { UnmapViewOfFile(view);return NULL; }
    }
    DWORD old;
    if (protection!=N64C_PROT_RW && !VirtualProtect(view,bytes,native_protection(protection),&old)) {
        unmap_view(view);
        return NULL;
    }
    return view;
}
int n64c_host_map_conflict(uintptr_t address,size_t bytes,char *text,size_t capacity)
{
    MEMORY_BASIC_INFORMATION info;
    for (uintptr_t at=address;at<address+bytes;at+=info.RegionSize) {
        if (!VirtualQuery((void *)at,&info,sizeof info)) break;
        if (info.State!=MEM_FREE) {
            snprintf(text,capacity,"%p-%p state 0x%lx type 0x%lx",info.BaseAddress,
                     (void *)((uintptr_t)info.BaseAddress+info.RegionSize),(unsigned long)info.State,(unsigned long)info.Type);
            return 1;
        }
    }
    snprintf(text,capacity,"no region overlaps it");
    return 0;
}
int n64c_host_protect(void *base,size_t bytes,int protection)
{
    DWORD old;
    return VirtualProtect(base,bytes,native_protection(protection),&old) ? 0 : -1;
}
int n64c_host_unmap(void *base,size_t bytes)
{
    (void)bytes;
    const int held=n64c_space_kseg_view_end(&kseg,(uintptr_t)base); /* a held window becomes its placeholder again */
    if (held) return held>0 ? 0 : -1;
    return UnmapViewOfFile(base) ? 0 : -1;
}

/* ---- software-coherent TLB pages ---- */
typedef struct DsmPage {
    uintptr_t v;               /* virtual page address */
    uint32_t frame;            /* RDRAM frame (physical >> 12) */
    struct DsmPage *next;      /* next virtual page of the same frame */
    struct DsmPage *hash_next; /* bucket chain */
} DsmPage;
typedef struct { DsmPage *pages; DsmPage *owner; } Frame; /* owner NULL: the RDRAM frame holds the bytes */
#define BUCKETS 4096
static Frame frames[FRAMES];
static DsmPage *buckets[BUCKETS];
typedef struct { uintptr_t base; unsigned pages; int held; } Block; /* held: a block of the guest zones, else reserved directly */
static Block blocks[1024];      /* 64 KiB blocks reserved for virtual pages */
static unsigned block_count;
typedef struct { uintptr_t base; size_t bytes; int held; } View;
static View views[64];          /* 64 KiB-aligned TLB pages mapped as true aliases; held: through the guest zones */

/* Placeholders (Windows 10 1803 and later): the Win32 calls behind the guest zones' ops (win_space.h). */
enum { MEM_RESERVE_PLACEHOLDER_=0x00040000, MEM_REPLACE_PLACEHOLDER_=0x00004000, MEM_COALESCE_PLACEHOLDERS_=0x1,
       MEM_PRESERVE_PLACEHOLDER_=0x2 };
typedef PVOID (WINAPI *VirtualAlloc2Fn)(HANDLE,PVOID,SIZE_T,ULONG,ULONG,void *,ULONG);
typedef PVOID (WINAPI *MapViewOfFile3Fn)(HANDLE,HANDLE,PVOID,ULONG64,SIZE_T,ULONG,ULONG,void *,ULONG);
typedef BOOL (WINAPI *UnmapViewOfFile2Fn)(HANDLE,PVOID,ULONG);
static VirtualAlloc2Fn virtual_alloc2;
static MapViewOfFile3Fn map_view_of_file3;
static UnmapViewOfFile2Fn unmap_view_of_file2;
static int placeholders_available(void)
{
    if (!virtual_alloc2) {
        HMODULE kernel=GetModuleHandleA("kernelbase.dll");
        if (kernel) {
            virtual_alloc2=(VirtualAlloc2Fn)(void *)GetProcAddress(kernel,"VirtualAlloc2");
            map_view_of_file3=(MapViewOfFile3Fn)(void *)GetProcAddress(kernel,"MapViewOfFile3");
            unmap_view_of_file2=(UnmapViewOfFile2Fn)(void *)GetProcAddress(kernel,"UnmapViewOfFile2");
        }
    }
    return virtual_alloc2 && map_view_of_file3 && unmap_view_of_file2;
}
static int ops_reserve(void *process,uintptr_t at,size_t bytes)
{
    return virtual_alloc2(process,(void *)at,bytes,MEM_RESERVE|MEM_RESERVE_PLACEHOLDER_,PAGE_NOACCESS,NULL,0)!=NULL;
}
static int ops_release(void *process,uintptr_t at,size_t bytes)
{
    return VirtualFreeEx(process,(void *)at,bytes,MEM_RELEASE|MEM_PRESERVE_PLACEHOLDER_);
}
static int ops_coalesce(void *process,uintptr_t at,size_t bytes)
{
    return VirtualFreeEx(process,(void *)at,bytes,MEM_RELEASE|MEM_COALESCE_PLACEHOLDERS_);
}
static int ops_map(void *process,uintptr_t at,size_t bytes,uint32_t physical)
{
    return map_view_of_file3(section,process,(void *)at,physical,bytes,MEM_REPLACE_PLACEHOLDER_,PAGE_READWRITE,NULL,0)!=NULL;
}
static int ops_unmap(void *process,uintptr_t at,size_t bytes)
{
    (void)bytes;
    return unmap_view_of_file2(process,(void *)at,MEM_PRESERVE_PLACEHOLDER_);
}
static int ops_alloc(void *process,uintptr_t at,size_t bytes)
{
    return virtual_alloc2(process,(void *)at,bytes,MEM_RESERVE|MEM_REPLACE_PLACEHOLDER_,PAGE_NOACCESS,NULL,0)!=NULL;
}
static int ops_query(void *process,uintptr_t at,N64cSpaceRegion *region)
{
    MEMORY_BASIC_INFORMATION m;
    if (!VirtualQueryEx(process,(void *)at,&m,sizeof m)) return 0;
    region->base=(uintptr_t)m.BaseAddress;
    region->allocation_base=(uintptr_t)m.AllocationBase;
    region->size=m.RegionSize;
    region->state=m.State;
    region->type=m.Type;
    if (m.State!=MEM_FREE && process==GetCurrentProcess()) {
        HMODULE module;
        if (m.AllocationBase==(void *)GetProcessHeap()) strcpy(region->module,"[process heap]");
        else if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                    (const char *)m.AllocationBase,&module))
            GetModuleFileNameA(module,region->module,sizeof region->module);
    }
    return 1;
}
static void ops_log(void *process,const char *line) { (void)process;fprintf(stderr,"%s\n",line); }
static N64cSpaceOps space_ops(HANDLE process)
{
    return (N64cSpaceOps){process,ops_reserve,ops_release,ops_coalesce,ops_map,ops_unmap,ops_alloc,ops_query,ops_log};
}
/* What occupies a range a direct mapping could not take. */
static void report_range(uintptr_t at,size_t bytes,const char *what)
{
    const N64cSpaceOps ops=space_ops(GetCurrentProcess());
    n64c_space_report(&ops,at,bytes,what);
}
static DsmPage *find_page(uintptr_t v)
{
    for (DsmPage *p=buckets[(v>>12)%BUCKETS];p;p=p->hash_next)
        if (p->v==v) return p;
    return NULL;
}
static Block *find_block(uintptr_t v)
{
    const uintptr_t base=v&~(uintptr_t)(GRANULE-1);
    for (unsigned i=0;i<block_count;i++)
        if (blocks[i].base==base) return &blocks[i];
    return NULL;
}
/* The 64 KiB block that holds v is reserved for virtual pages: a private reservation replacing the guest zone's placeholder, or
 * a direct reservation outside the zones. */
static Block *ensure_block(uintptr_t v)
{
    Block *block=find_block(v);
    if (block) return block;
    const uintptr_t base=v&~(uintptr_t)(GRANULE-1);
    if (block_count>=sizeof blocks/sizeof blocks[0]) { fprintf(stderr,"n64c: no free guest block slot for %p\n",(void *)v);return NULL; }
    const int held=n64c_space_block(&space,base);
    if (held<0) return NULL;
    if (!held) {
        void *got=VirtualAlloc((void *)base,GRANULE,MEM_RESERVE,PAGE_NOACCESS);
        if (got!=(void *)base) {
            if (got) VirtualFree(got,0,MEM_RELEASE);
            fprintf(stderr,"n64c: cannot reserve the guest block %p, error %lu\n",(void *)base,(unsigned long)GetLastError());
            report_range(base,GRANULE,"cannot reserve the guest block");
            return NULL;
        }
    }
    block=&blocks[block_count++];
    *block=(Block){base,0,held};
    return block;
}
static void drop_block(Block *block)
{
    if (!block->held || !n64c_space_block_end(&space,block->base)) VirtualFree((void *)block->base,0,MEM_RELEASE);
    *block=blocks[--block_count];
}
static void release_blocks(void)
{
    while (block_count) drop_block(&blocks[block_count-1]);
}
static void protect_frame(uint32_t frame,DWORD protection)
{
    DWORD old;
    VirtualProtect((void *)(uintptr_t)(KSEG0+frame*PAGE),PAGE,protection,&old);
    VirtualProtect((void *)(uintptr_t)(KSEG1+frame*PAGE),PAGE,protection,&old);
}
static void protect_page(DsmPage *page,DWORD protection)
{
    DWORD old;
    VirtualProtect((void *)page->v,PAGE,protection,&old);
}
/* The frame's current bytes move to `to` (NULL: the RDRAM frame) and that side becomes the only accessible one. */
static void transfer(uint32_t frame,DsmPage *to)
{
    Frame *f=&frames[frame];
    void *ram=(void *)(uintptr_t)(KSEG0+frame*PAGE);
    if (f->owner==to) return;
    if (to) {
        if (f->owner) {
            protect_page(to,PAGE_READWRITE);
            memcpy((void *)to->v,(void *)f->owner->v,PAGE);
            protect_page(f->owner,PAGE_NOACCESS);
        } else {
            protect_page(to,PAGE_READWRITE);
            memcpy((void *)to->v,ram,PAGE);
            protect_frame(frame,PAGE_NOACCESS);
        }
    } else {
        protect_frame(frame,PAGE_READWRITE);
        memcpy(ram,(void *)f->owner->v,PAGE);
        protect_page(f->owner,PAGE_NOACCESS);
    }
    f->owner=to;
}
static int dsm_map(uintptr_t v,uint32_t physical)
{
    const uint32_t frame=physical>>12;
    if (frame>=FRAMES) { fprintf(stderr,"n64c: guest page %p maps physical %#x beyond RDRAM\n",(void *)v,(unsigned)physical);return -1; }
    if (find_page(v)) { fprintf(stderr,"n64c: guest page %p is already mapped\n",(void *)v);return -1; }
    Block *block=ensure_block(v);
    if (!block) return -1;
    if (!VirtualAlloc((void *)v,PAGE,MEM_COMMIT,PAGE_NOACCESS)) {
        fprintf(stderr,"n64c: cannot commit the guest page %p, error %lu\n",(void *)v,(unsigned long)GetLastError());
        report_range(v,PAGE,"cannot commit the guest page");
        if (!block->pages) drop_block(block);
        return -1;
    }
    DsmPage *page=calloc(1,sizeof *page);
    if (!page) {
        VirtualFree((void *)v,PAGE,MEM_DECOMMIT);
        if (!block->pages) drop_block(block);
        return -1;
    }
    block->pages++;
    page->v=v;
    page->frame=frame;
    page->next=frames[frame].pages;
    frames[frame].pages=page;
    page->hash_next=buckets[(v>>12)%BUCKETS];
    buckets[(v>>12)%BUCKETS]=page;
    return 0;
}
static void dsm_unmap(DsmPage *page)
{
    Frame *f=&frames[page->frame];
    if (f->owner==page) transfer(page->frame,NULL);
    for (DsmPage **p=&f->pages;*p;p=&(*p)->next)
        if (*p==page) { *p=page->next;break; }
    for (DsmPage **p=&buckets[(page->v>>12)%BUCKETS];*p;p=&(*p)->hash_next)
        if (*p==page) { *p=page->hash_next;break; }
    VirtualFree((void *)page->v,PAGE,MEM_DECOMMIT);
    Block *block=find_block(page->v);
    if (block && !--block->pages) drop_block(block);
    free(page);
}
/* A fault inside a software-coherent frame: 1 when the swap was done and the instruction can run again. */
static int dsm_fault(uintptr_t address)
{
    int handled=0;
    if (!lock_ready) return 0;
    EnterCriticalSection(&lock);
    DsmPage *page=find_page(address&~(uintptr_t)(PAGE-1));
    if (page) {
        if (frames[page->frame].owner!=page) { transfer(page->frame,page);handled=1; }
    } else {
        uintptr_t physical=0;
        if (address>=KSEG0 && address<KSEG0+FRAMES*PAGE) physical=address-KSEG0;
        else if (address>=KSEG1 && address<KSEG1+FRAMES*PAGE) physical=address-KSEG1;
        else goto out;
        const uint32_t frame=(uint32_t)(physical>>12);
        if (frames[frame].pages && frames[frame].owner) { transfer(frame,NULL);handled=1; }
    }
out:
    LeaveCriticalSection(&lock);
    return handled;
}
/* Make [pointer, pointer+bytes) of guest memory (RDRAM through KSEG0/KSEG1, or a virtual page the guest mapped)
 * accessible to the caller: a system call cannot fault a protected frame in. A store runs the normal fault path. */
void n64c_host_ram_prepare(void *pointer,size_t bytes)
{
    const uintptr_t at=(uintptr_t)pointer;
    if (!bytes || !lock_ready) return;
    for (uintptr_t page=at&~(uintptr_t)(PAGE-1);page<at+bytes;page+=PAGE) {
        const int ram=(page>=KSEG0 && page<KSEG0+FRAMES*PAGE) || (page>=KSEG1 && page<KSEG1+FRAMES*PAGE);
        EnterCriticalSection(&lock);
        const int virt=find_page(page)!=NULL; /* a coherent virtual page; the 64 KiB aliases are always accessible */
        LeaveCriticalSection(&lock);
        if (!ram && !virt) continue;
        volatile unsigned char *byte=(volatile unsigned char *)page;
        *byte=*byte;
    }
}

int n64c_host_tlb_map(void *vaddr,size_t bytes,uint32_t physical)
{
    const uintptr_t v=(uintptr_t)vaddr;
    int rc=0;
    if (!lock_ready) return -1;
    EnterCriticalSection(&lock);
    if (!(v%GRANULE) && !(physical%GRANULE) && !(bytes%GRANULE)) {
        unsigned slot=0;
        while (slot<sizeof views/sizeof views[0] && views[slot].base) slot++;
        if (slot>=sizeof views/sizeof views[0]) {
            fprintf(stderr,"n64c: no free view slot for %p\n",(void *)v);
            rc=-1;
        } else {
            const int held=n64c_space_view(&space,v,bytes,physical); /* 1 mapped, 0 not a held range, -1 reported */
            if (held==0 && !n64c_host_map(v,bytes,physical,N64C_PROT_RW)) {
                fprintf(stderr,"n64c: map %p +%x failed, error %lu\n",(void *)v,(unsigned)bytes,(unsigned long)GetLastError());
                report_range(v,bytes,"cannot map the guest range");
                rc=-1;
            } else if (held<0) rc=-1;
            else views[slot]=(View){v,bytes,held};
        }
    } else {
        size_t mapped=0;
        for (;mapped<bytes;mapped+=PAGE)
            if (dsm_map(v+mapped,physical+(uint32_t)mapped)) { rc=-1;break; }
        if (rc)
            for (size_t d=0;d<mapped;d+=PAGE) {
                DsmPage *page=find_page(v+d);
                if (page) dsm_unmap(page);
            }
    }
    LeaveCriticalSection(&lock);
    return rc;
}
int n64c_host_tlb_unmap(void *vaddr,size_t bytes)
{
    const uintptr_t v=(uintptr_t)vaddr;
    if (!lock_ready) return -1;
    EnterCriticalSection(&lock);
    for (unsigned i=0;i<sizeof views/sizeof views[0];i++)
        if (views[i].base==v) {
            if (!views[i].held || !n64c_space_view_end(&space,v,views[i].bytes)) UnmapViewOfFile((void *)v);
            views[i]=(View){0};
            LeaveCriticalSection(&lock);
            return 0;
        }
    for (size_t done=0;done<bytes;done+=PAGE) {
        DsmPage *page=find_page(v+done);
        if (page) dsm_unmap(page);
    }
    LeaveCriticalSection(&lock);
    return 0;
}

/* The guest's address ranges are the game's memory map: a process that does not hold them cannot run it, so every way of
 * not holding them is a stop here, not a note and a start that fails later in osMapTLB. */
static _Noreturn void address_space_stop(const char *why)
{
    fprintf(stderr,"n64c: %s; the guest address ranges cannot be held (Windows 10 1803 and later is required)\n",why);
    fflush(stderr);
    _Exit(78);
}
/* The loader of the process creates its heap (and the system its mapped tables) in the lowest free address space, which is
 * where the game wants its virtual pages. So the program starts itself again suspended, reserves those ranges as placeholders in
 * the new process before its loader has run, and resumes it; the new process finds the placeholders and takes them over. */
static void adopt_zones(void)
{
    if (!placeholders_available()) /* the ops table needs the entry points to replace a placeholder */
        address_space_stop("placeholders are missing");
    const N64cSpaceOps ops=space_ops(GetCurrentProcess());
    const unsigned missing=n64c_space_adopt(&space,&ops);
    if (missing) {
        char why[64];
        snprintf(why,sizeof why,"%u guest address chunks were not reserved at start",missing);
        address_space_stop(why);
    }
    /* RDRAM's windows: one the start could not hold is mapped directly when memory opens, and named there if it is taken. */
    (void)n64c_space_kseg_adopt(&kseg,&ops);
}
static wchar_t *mb_to_wide_alloc(const char *src)
{
    if (!src) return NULL;
    int need=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,src,-1,NULL,0);
    UINT cp=CP_UTF8;
    DWORD flags=MB_ERR_INVALID_CHARS;
    if (need<=0) {
        cp=CP_ACP;
        flags=0;
        need=MultiByteToWideChar(cp,flags,src,-1,NULL,0);
    }
    if (need<=0) return NULL;
    wchar_t *out=calloc((size_t)need,sizeof *out);
    if (!out) return NULL;
    if (MultiByteToWideChar(cp,flags,src,-1,out,need)<=0) {
        free(out);
        return NULL;
    }
    return out;
}

static size_t append_wide_quoted(wchar_t *dst,const wchar_t *arg)
{
    size_t len=0;
    int needs_quotes=(arg[0]==0);
    for (const wchar_t *p=arg;!needs_quotes && *p;p++)
        if (*p==L' ' || *p==L'\t' || *p==L'"') needs_quotes=1;
    if (!needs_quotes) {
        for (const wchar_t *p=arg;*p;p++) {
            if (dst) dst[len]=*p;
            len++;
        }
        return len;
    }
    if (dst) dst[len]=L'"';
    len++;
    for (const wchar_t *p=arg;*p;) {
        size_t bs=0;
        while (*p==L'\\') { bs++; p++; }
        if (*p==0) {
            for (size_t k=0;k<bs*2;k++) { if (dst) dst[len]=L'\\'; len++; }
            break;
        }
        if (*p==L'"') {
            for (size_t k=0;k<bs*2+1;k++) { if (dst) dst[len]=L'\\'; len++; }
            if (dst) dst[len]=L'"';
            len++;
            p++;
        } else {
            for (size_t k=0;k<bs;k++) { if (dst) dst[len]=L'\\'; len++; }
            if (dst) dst[len]=*p;
            len++;
            p++;
        }
    }
    if (dst) dst[len]=L'"';
    len++;
    return len;
}

static wchar_t *build_relaunch_cmdline(int argc,char **argv)
{
    const wchar_t *base=GetCommandLineW();
    if (!base) return NULL;
    int has_play=0;
    const char *last_user_dir=NULL;
    if (argv && argc>1) {
        for (int i=1;i<argc;i++) {
            if (!argv[i]) continue;
            if (!strcmp(argv[i],"--play")) has_play=1;
            else if (!strcmp(argv[i],"--user-dir") && i+1<argc && argv[i+1] && argv[i+1][0])
                last_user_dir=argv[++i];
        }
    }
    const int need_play=has_play && wcsstr(base,L"--play")==NULL;
    wchar_t *wide_dir=last_user_dir ? mb_to_wide_alloc(last_user_dir) : NULL;
    const int need_user_dir=wide_dir &&
        (wcsstr(base,L"--user-dir")==NULL || wcsstr(base,wide_dir)==NULL);
    if (!need_play && !need_user_dir) {
        free(wide_dir);
        return _wcsdup(base);
    }
    const size_t base_len=wcslen(base);
    const size_t play_len=need_play ? wcslen(L" --play") : 0;
    const size_t dir_prefix_len=need_user_dir ? wcslen(L" --user-dir ") : 0;
    const size_t dir_len=need_user_dir ? append_wide_quoted(NULL,wide_dir) : 0;
    wchar_t *out=calloc(base_len+play_len+dir_prefix_len+dir_len+1,sizeof *out);
    if (!out) {
        free(wide_dir);
        return NULL;
    }
    size_t pos=0;
    wmemcpy(out+pos,base,base_len);
    pos+=base_len;
    if (need_play) {
        wmemcpy(out+pos,L" --play",play_len);
        pos+=play_len;
    }
    if (need_user_dir) {
        wmemcpy(out+pos,L" --user-dir ",dir_prefix_len);
        pos+=dir_prefix_len;
        pos+=append_wide_quoted(out+pos,wide_dir);
    }
    out[pos]=0;
    free(wide_dir);
    return out;
}

int n64c_host_process_start(int argc,char **argv)
{
    /* The started program takes the placeholders over once: a later call (the game's main after the program's entry)
     * carries on. */
    static int adopted;
    if (adopted) return -1;
    /* A crash ends with the fault record and the log, not with a system dialog nobody is there to close. */
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
    if (getenv("N64C_LAUNCHED")) {
        adopt_zones();
        adopted=1;
        return -1;
    }
    if (!placeholders_available()) address_space_stop("placeholders are missing");
    SetEnvironmentVariableA("N64C_LAUNCHED","1");
    STARTUPINFOW startup;
    PROCESS_INFORMATION child;
    memset(&startup,0,sizeof startup);
    startup.cb=sizeof startup;
    wchar_t *line=build_relaunch_cmdline(argc,argv);
    DWORD code=1;
    if (!line || !CreateProcessW(NULL,line,NULL,NULL,TRUE,CREATE_SUSPENDED,NULL,NULL,&startup,&child)) {
        char why[96];
        snprintf(why,sizeof why,"cannot start the program suspended (error %lu)",(unsigned long)GetLastError());
        address_space_stop(why);
    }
    free(line);
    const N64cSpaceOps ops=space_ops(child.hProcess);
    n64c_space_reserve(&ops);
    (void)n64c_space_kseg_reserve(&ops); /* KSEG0 and KSEG1, 8 MiB each, before any driver or overlay can take them */
#if defined(__x86_64__)
    /* The guest thread stacks' preferred range too, before the loader, an injected overlay or a driver can take it; the
     * program takes it over (os_win32_proc.c). Where it is held already, the program places its stacks in a free range. */
    (void)VirtualAllocEx(child.hProcess,(void *)N64C_STACK_PREFERRED,N64C_GUEST_STACK_TOTAL,MEM_RESERVE,PAGE_NOACCESS);
#endif
    ResumeThread(child.hThread);
    WaitForSingleObject(child.hProcess,INFINITE);
    GetExitCodeProcess(child.hProcess,&code);
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    return (int)(code & 0x7fffffffu); /* a crash status (0xC...) is not "carry on": it ends this process too */
}

/* ---- machine context ---- */
#if defined(__x86_64__)
uintptr_t n64c_host_pc(const void *ctx) { return (uintptr_t)((const CONTEXT *)ctx)->Rip; }
void n64c_host_set_pc(void *ctx,uintptr_t pc) { ((CONTEXT *)ctx)->Rip=(DWORD64)pc; }
static DWORD64 *reg_slot(CONTEXT *c,unsigned reg)
{
    switch (reg&15u) {
    case 0: return &c->Rax;
    case 1: return &c->Rcx;
    case 2: return &c->Rdx;
    case 3: return &c->Rbx;
    case 4: return &c->Rsp;
    case 5: return &c->Rbp;
    case 6: return &c->Rsi;
    case 7: return &c->Rdi;
    case 8: return &c->R8;
    case 9: return &c->R9;
    case 10: return &c->R10;
    case 11: return &c->R11;
    case 12: return &c->R12;
    case 13: return &c->R13;
    case 14: return &c->R14;
    default: return &c->R15;
    }
}
uint32_t n64c_host_reg(const void *ctx,unsigned reg) { return (uint32_t)*reg_slot((CONTEXT *)ctx,reg); }
void n64c_host_set_reg(void *ctx,unsigned reg,uint32_t value) { *reg_slot(ctx,reg)=(DWORD64)value; }
void n64c_host_ctx_copy(void *dst,const void *src) { memcpy(dst,src,sizeof(CONTEXT)); }
void n64c_host_redirect(void *ctx,uintptr_t stack_top,void (*fn)(void))
{
    CONTEXT *context=ctx;
    context->Rsp=(DWORD64)stack_top;
    context->Rip=(DWORD64)(uintptr_t)fn;
    context->EFlags&=~(DWORD)0x400;
}
#else
uintptr_t n64c_host_pc(const void *ctx) { return ((const CONTEXT *)ctx)->Eip; }
void n64c_host_set_pc(void *ctx,uintptr_t pc) { ((CONTEXT *)ctx)->Eip=(DWORD)pc; }
static DWORD *reg_slot(CONTEXT *c,unsigned reg)
{
    switch (reg) {
    case 0: return &c->Eax;
    case 1: return &c->Ecx;
    case 2: return &c->Edx;
    case 3: return &c->Ebx;
    case 4: return &c->Esp;
    case 5: return &c->Ebp;
    case 6: return &c->Esi;
    default: return &c->Edi;
    }
}
uint32_t n64c_host_reg(const void *ctx,unsigned reg) { return *reg_slot((CONTEXT *)ctx,reg); }
void n64c_host_set_reg(void *ctx,unsigned reg,uint32_t value) { *reg_slot(ctx,reg)=value; }
void n64c_host_ctx_copy(void *dst,const void *src) { memcpy(dst,src,sizeof(CONTEXT)); }
void n64c_host_redirect(void *ctx,uintptr_t stack_top,void (*fn)(void))
{
    CONTEXT *context=ctx;
    context->Esp=(DWORD)stack_top;
    context->Eip=(DWORD)(uintptr_t)fn;
    context->EFlags&=~(DWORD)0x400;
}
#endif
void n64c_host_describe(const char *what,const N64cHostFault *fault,int caller) { (void)what;(void)fault;(void)caller; }
int n64c_host_diag_tlb_miss(uintptr_t address,void *saved_context)
{
    (void)address;(void)saved_context;
    return 0; /* run-on is a Linux diagnostic build */
}

/* ---- faults ---- */
/* The x87/SSE state at the fault, kept per thread until the context is continued. */
static _Thread_local unsigned char fx_raw[512+16];
static unsigned char *fx_area(void) { return (unsigned char *)(((uintptr_t)fx_raw+15)&~(uintptr_t)15); }

typedef LONG (NTAPI *NtContinueFn)(PCONTEXT,BOOLEAN);
static NtContinueFn nt_continue;

/* Not instrumented: it never returns, so a hooked entry would leave a frame on the logical call stack. */
__attribute__((no_instrument_function)) _Noreturn void n64c_host_resume(void)
{
    CONTEXT context;
    if (!n64c_memory_on_resume(&context) || !nt_continue) {
        static const char message[]="n64compat: resume without a serviced fault\n";
        (void)!_write(2,message,sizeof message-1);
        _exit(78);
    }
    N64cWinContext *state=context_current();
    if (!state || !n64c_win_context_merge(state,&context)) context_stop("restore");
    __asm__ volatile("fxrstor %0"::"m"(*fx_area()):"memory");
    const LONG status=nt_continue(state->context,FALSE);
    fprintf(stderr,"n64compat: NtContinue returned status 0x%08lx (flags 0x%08lx)\n",
            (unsigned long)status,(unsigned long)state->context->ContextFlags);
    _exit(78);
}

/* Words at a host address, 1 when all were readable. */
#if defined(__x86_64__)
static int read_words64(uintptr_t at,DWORD64 *words,unsigned count)
{
    SIZE_T got=0;
    return ReadProcessMemory(GetCurrentProcess(),(const void *)at,words,count*sizeof *words,&got) &&
        got==count*sizeof *words;
}
int n64c_memory_fault_json(char *out,size_t cap,int signo,const void *given,const void *opaque,int tid)
{
    const EXCEPTION_RECORD *info=given;
    const CONTEXT *c=opaque;
    size_t used=0;
    DWORD64 words[8];
#define PUT(...) do { int n_=snprintf(out+used,cap-used,__VA_ARGS__); if (n_<0 || (size_t)n_>=cap-used) return 0; used+=(size_t)n_; } while (0)
    const unsigned long long kind=info->NumberParameters>0 ? info->ExceptionInformation[0] : 0;
    PUT("{\"signal\":%d,\"code\":%lu,\"si_addr\":\"0x%08llx\",\"access\":\"%s\",\"tid\":%d,\"rip\":\"0x%08llx\","
        "\"eflags\":\"0x%08x\",\"regs\":{",signo,(unsigned long)info->ExceptionCode,
        info->NumberParameters>1 ? (unsigned long long)info->ExceptionInformation[1] : 0ull,
        kind==8 ? "exec" : kind==1 ? "write" : "read",tid,(unsigned long long)c->Rip,(unsigned)c->EFlags);
    PUT("\"rax\":\"0x%08llx\",\"rcx\":\"0x%08llx\",\"rdx\":\"0x%08llx\",\"rbx\":\"0x%08llx\",\"rsp\":\"0x%08llx\","
        "\"rbp\":\"0x%08llx\",\"rsi\":\"0x%08llx\",\"rdi\":\"0x%08llx\"",(unsigned long long)c->Rax,
        (unsigned long long)c->Rcx,(unsigned long long)c->Rdx,(unsigned long long)c->Rbx,
        (unsigned long long)c->Rsp,(unsigned long long)c->Rbp,(unsigned long long)c->Rsi,(unsigned long long)c->Rdi);
    PUT("},\"stack\":[");
    const unsigned stack_words=read_words64((uintptr_t)c->Rsp,words,8) ? 8 : 0;
    for (unsigned i=0;i<stack_words;i++) PUT("%s\"0x%08llx\"",i ? "," : "",(unsigned long long)words[i]);
    PUT("],\"args\":[],\"frames\":[");
    uintptr_t frame=(uintptr_t)c->Rbp;
    for (unsigned depth=0;depth<8 && read_words64(frame,words,2);depth++) {
        PUT("%s\"0x%08llx\"",depth ? "," : "",(unsigned long long)words[1]);
        if (words[0]<=frame) break;
        frame=(uintptr_t)words[0];
    }
    PUT("]}\n");
#undef PUT
    return (int)used;
}
#else
static int read_words(uintptr_t at,DWORD *words,unsigned count)
{
    SIZE_T got=0;
    return ReadProcessMemory(GetCurrentProcess(),(const void *)at,words,count*sizeof *words,&got) &&
        got==count*sizeof *words;
}
/* The Windows fault record: info is an EXCEPTION_RECORD, context a CONTEXT (same fields as the Linux record). */
int n64c_memory_fault_json(char *out,size_t cap,int signo,const void *given,const void *opaque,int tid)
{
    const EXCEPTION_RECORD *info=given;
    const CONTEXT *c=opaque;
    size_t used=0;
    DWORD words[8];
#define PUT(...) do { int n_=snprintf(out+used,cap-used,__VA_ARGS__); if (n_<0 || (size_t)n_>=cap-used) return 0; used+=(size_t)n_; } while (0)
    const unsigned long long kind=info->NumberParameters>0 ? info->ExceptionInformation[0] : 0;
    PUT("{\"signal\":%d,\"code\":%lu,\"si_addr\":\"0x%08x\",\"access\":\"%s\",\"tid\":%d,\"eip\":\"0x%08x\","
        "\"eflags\":\"0x%08x\",\"regs\":{",signo,(unsigned long)info->ExceptionCode,
        info->NumberParameters>1 ? (unsigned)info->ExceptionInformation[1] : 0u,
        kind==8 ? "exec" : kind==1 ? "write" : "read",tid,(unsigned)c->Eip,(unsigned)c->EFlags);
    PUT("\"eax\":\"0x%08x\",\"ecx\":\"0x%08x\",\"edx\":\"0x%08x\",\"ebx\":\"0x%08x\",\"esp\":\"0x%08x\","
        "\"ebp\":\"0x%08x\",\"esi\":\"0x%08x\",\"edi\":\"0x%08x\"",(unsigned)c->Eax,(unsigned)c->Ecx,(unsigned)c->Edx,
        (unsigned)c->Ebx,(unsigned)c->Esp,(unsigned)c->Ebp,(unsigned)c->Esi,(unsigned)c->Edi);
    PUT("},\"stack\":[");
    const unsigned stack_words=read_words(c->Esp,words,8) ? 8 : 0;
    for (unsigned i=0;i<stack_words;i++) PUT("%s\"0x%08x\"",i ? "," : "",(unsigned)words[i]);
    PUT("],\"args\":[");
    if (read_words(c->Ebp+8,words,4))
        for (unsigned i=0;i<4;i++) PUT("%s\"0x%08x\"",i ? "," : "",(unsigned)words[i]);
    PUT("],\"frames\":[");
    uintptr_t frame=c->Ebp;
    for (unsigned depth=0;depth<8 && read_words(frame,words,2);depth++) {
        PUT("%s\"0x%08x\"",depth ? "," : "",(unsigned)words[1]);
        if (words[0]<=frame) break;
        frame=words[0];
    }
    PUT("]}\n");
#undef PUT
    return (int)used;
}
#endif
static void fault_record(const EXCEPTION_POINTERS *ep)
{
    n64c_fault_frame_record(ep->ExceptionRecord,ep->ContextRecord);
}
/* The handler proper. The FPU state was saved by the entry thunk below before any floating point code could run. */
static LONG veh_main(EXCEPTION_POINTERS *ep)
{
    const EXCEPTION_RECORD *record=ep->ExceptionRecord;
    if (record->ExceptionCode!=EXCEPTION_ACCESS_VIOLATION || record->NumberParameters<2) {
        /* Other errors (a floating point trap, an illegal instruction) end the process: leave the fault record first. */
        if ((record->ExceptionCode>>30)==3u && record->ExceptionCode!=0xC000013Au) fault_record(ep);
        return EXCEPTION_CONTINUE_SEARCH;
    }
    const ULONG_PTR kind=record->ExceptionInformation[0];
    const uintptr_t address=(uintptr_t)record->ExceptionInformation[1];
    if (dsm_fault(address)) return EXCEPTION_CONTINUE_EXECUTION;
    const N64cHostFault fault={address,n64c_host_pc(ep->ContextRecord),kind==1,ep->ContextRecord,(void *)record};
    N64cWinContext *state=context_current();
    if (!state || !n64c_win_context_save(state,ep->ContextRecord)) context_stop("save");
    if (n64c_memory_on_fault(&fault)) return EXCEPTION_CONTINUE_EXECUTION;
    fault_record(ep);
    return EXCEPTION_CONTINUE_SEARCH;
}
/* Entry: fxsave first (a normal function may use xmm registers before its first statement), then the work. A fault
 * fully handled here (a swap of a coherent page) resumes at the same instruction, so the saved state goes back now;
 * a redirected fault restores it when its dispatch continues the saved context. */
static LONG CALLBACK veh(EXCEPTION_POINTERS *ep) __attribute__((target("general-regs-only")));
static LONG CALLBACK veh(EXCEPTION_POINTERS *ep)
{
    unsigned char *area=fx_area();
    __asm__ volatile("fxsave %0":"=m"(*area)::"memory");
    const uintptr_t at=n64c_host_pc(ep->ContextRecord);
    LONG result=veh_main(ep);
    if (result==EXCEPTION_CONTINUE_EXECUTION && n64c_host_pc(ep->ContextRecord)==at)
        __asm__ volatile("fxrstor %0"::"m"(*area):"memory");
    return result;
}
int n64c_host_fault_install(void)
{
    if (!nt_continue) nt_continue=(NtContinueFn)(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"),"NtContinue");
    if (!nt_continue || veh_handle) return nt_continue && veh_handle ? 1 : 0;
    context_slot=FlsAlloc(context_free);
    if (context_slot==FLS_OUT_OF_INDEXES) return 0;
    veh_handle=AddVectoredExceptionHandler(1,veh);
    if (!veh_handle) { FlsFree(context_slot);context_slot=FLS_OUT_OF_INDEXES; }
    return veh_handle!=NULL;
}
void n64c_host_fault_uninstall(void)
{
    if (veh_handle) { RemoveVectoredExceptionHandler(veh_handle);veh_handle=NULL; }
    if (context_slot!=FLS_OUT_OF_INDEXES) { FlsFree(context_slot);context_slot=FLS_OUT_OF_INDEXES; }
}

#endif /* _WIN32 && (__i386__ || __x86_64__) */
