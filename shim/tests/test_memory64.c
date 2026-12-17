/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The guest address domain (n64c_memory.h) on every host, and the checked 64-bit RDRAM arena where the host is x86_64 or
 * AArch64 (os/n64c_host.h N64C_HOST_ARENA): open in the 4 MiB and 8 MiB modes, KSEG0 and KSEG1 translation, the checked
 * guest-to-host and host-to-guest conversions, rejection of every address outside RDRAM, and the typed callback map that
 * stands in for a host function address inside a guest data word. The i386 windows are tested by test_memory.c; here
 * they only give the segment arithmetic and the callback map. */
#include "../core/n64c_memory.h"
#include "../core/n64c_internal.h"
#include "../os/n64c_host.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks;
#define CHECK(value) do { checks++; if (!(value)) { fprintf(stderr,"FAIL memory64:%d: %s\n",__LINE__,#value); exit(1); } } while (0)

static int calls[3];
static void first(void) { calls[0]++; }
static void second(void) { calls[1]++; }
static void third(void) { calls[2]++; }

static void segments(void)
{
    u32 physical=0xFFFFFFFFu;
    CHECK(n64c_guest_physical(0x80000000u,&physical) && physical==0);
    CHECK(n64c_guest_physical(0xA0001234u,&physical) && physical==0x1234u);
    CHECK(n64c_guest_physical(0xBFFFFFFFu,&physical) && physical==0x1FFFFFFFu);
    physical=0x55555555u;
    CHECK(!n64c_guest_physical(0x7FFFFFFFu,&physical) && physical==0x55555555u); /* KUSEG: only the TLB maps it */
    CHECK(!n64c_guest_physical(0x00000100u,&physical));
    CHECK(!n64c_guest_physical(0xC0000000u,&physical)); /* KSEG2 */
    CHECK(!n64c_guest_physical(0xFFFFFFFFu,&physical));
    CHECK(!n64c_guest_physical(0,&physical) && physical==0x55555555u);
}

static void callbacks(void)
{
    const N64cCallbackEntry table[3]={
        {N64C_CALLBACK_TAG|1u,first},{N64C_CALLBACK_TAG|2u,second},{N64C_CALLBACK_TAG|3u,third}};
    CHECK(n64c_callback_resolve(N64C_CALLBACK_TAG|1u)==NULL); /* no map yet */
    CHECK(n64c_callback_install(table,3));
    CHECK(n64c_callback_resolve(N64C_CALLBACK_TAG|1u)==first);
    CHECK(n64c_callback_resolve(N64C_CALLBACK_TAG|2u)==second);
    CHECK(n64c_callback_resolve(N64C_CALLBACK_TAG|3u)==third);
    n64c_callback_resolve(N64C_CALLBACK_TAG|2u)();
    n64c_callback_resolve(N64C_CALLBACK_TAG|2u)();
    n64c_callback_resolve(N64C_CALLBACK_TAG|3u)();
    CHECK(calls[0]==0 && calls[1]==2 && calls[2]==1);
    /* a word that is no token of this map resolves to nothing: index 0, one past the end, an untagged word, a guest address */
    CHECK(n64c_callback_resolve(N64C_CALLBACK_TAG)==NULL);
    CHECK(n64c_callback_resolve(N64C_CALLBACK_TAG|4u)==NULL);
    CHECK(n64c_callback_resolve(N64C_CALLBACK_TAG|N64C_CALLBACK_MASK)==NULL);
    CHECK(n64c_callback_resolve(0x00000001u)==NULL);
    CHECK(n64c_callback_resolve(0x80000001u)==NULL);
    CHECK(n64c_callback_resolve(0xCC000001u)==NULL);
    CHECK(n64c_callback_resolve(0)==NULL);
    CHECK(n64c_callback_is_token(N64C_CALLBACK_TAG|7u) && n64c_callback_is_token(N64C_CALLBACK_TAG));
    CHECK(!n64c_callback_is_token(0x80000100u) && !n64c_callback_is_token(0xA0000000u) && !n64c_callback_is_token(0));
    /* no token is a guest address: the tag lies in KSEG2, which the guest address domain rejects */
    u32 physical;
    CHECK(!n64c_guest_physical(N64C_CALLBACK_TAG|1u,&physical));
    CHECK(n64c_callback_token(first)==(N64C_CALLBACK_TAG|1u) && n64c_callback_token(third)==(N64C_CALLBACK_TAG|3u));
    CHECK(n64c_callback_token(NULL)==0 && n64c_callback_token(segments)==0);
    /* a refused table keeps the map it replaces */
    const N64cCallbackEntry swapped[2]={{N64C_CALLBACK_TAG|2u,first},{N64C_CALLBACK_TAG|1u,second}};
    const N64cCallbackEntry untagged[1]={{0x80000001u,first}};
    const N64cCallbackEntry blank[1]={{N64C_CALLBACK_TAG|1u,NULL}};
    CHECK(!n64c_callback_install(swapped,2) && !n64c_callback_install(untagged,1) && !n64c_callback_install(blank,1));
    CHECK(!n64c_callback_install(NULL,1) && !n64c_callback_install(table,(size_t)N64C_CALLBACK_MASK+1u));
    CHECK(n64c_callback_resolve(N64C_CALLBACK_TAG|1u)==first && n64c_callback_resolve(N64C_CALLBACK_TAG|3u)==third);
    CHECK(n64c_callback_install(NULL,0)); /* clears */
    CHECK(n64c_callback_resolve(N64C_CALLBACK_TAG|1u)==NULL && n64c_callback_token(first)==0);
}

#ifdef N64C_HOST_ARENA
static void refused_configs(void)
{
    const N64cMemoryConfig good={.rdram_bytes=0x400000u,.rom_bytes=0x1000u,.video_clock_hz=48681812u};
    N64cMemoryConfig bad;
    CHECK(!n64c_memory_open(NULL));
    bad=good; bad.rdram_bytes=0x1000u;   CHECK(!n64c_memory_open(&bad));
    bad=good; bad.rdram_bytes=0x600000u; CHECK(!n64c_memory_open(&bad));
    bad=good; bad.rdram_bytes=0;         CHECK(!n64c_memory_open(&bad));
    bad=good; bad.rdram_bytes=0x1000000u; CHECK(!n64c_memory_open(&bad));
    bad=good; bad.rom_bytes=0;           CHECK(!n64c_memory_open(&bad));
    bad=good; bad.rom_bytes=0x0FC00001u; CHECK(!n64c_memory_open(&bad));
    bad=good; bad.video_clock_hz=0;      CHECK(!n64c_memory_open(&bad));
    CHECK(n64c_memory_ram_size()==0);    /* a refusal opens nothing */
}

static void closed(void)
{
    u32 guest=0x1234u;
    char local;
    CHECK(n64c_memory_ram_size()==0 && n64c_memory_ram(0,1)==NULL && n64c_memory_ram(0,0)==NULL);
    CHECK(n64c_guest_to_host(0x80000000u,0)==NULL && n64c_guest_to_host(0xA0000000u,4)==NULL);
    CHECK(!n64c_host_to_guest(&local,0,&guest) && guest==0x1234u);
    CHECK(n64c_guest_pointer(0x80000100u)==NULL && n64c_guest_word(&local)==0);
    CHECK(n64c_memory_physical(&local)==N64C_PHYSICAL_NONE);
}

/* One open arena of `bytes` (0x400000 or 0x800000): every boundary, both segments, both directions. */
static void arena(u32 bytes)
{
    const N64cMemoryConfig config={.rdram_bytes=bytes,.rom_bytes=0x2000u,.video_clock_hz=48681812u};
    char local;
    u32 guest;
    CHECK(n64c_memory_open(&config));
    CHECK(!n64c_memory_open(&config));   /* no replacement of a live arena */
    CHECK(n64c_memory_ram_size()==bytes);
    u8 *ram=n64c_memory_ram(0,bytes);
    CHECK(ram && ((uintptr_t)ram&4095u)==0);
    for (u32 i=0;i<4096u;i+=4) CHECK(*(u32 *)(ram+i)==0); /* zeroed */
    /* physical offsets: the whole of RDRAM, the empty range at its end, nothing past it */
    CHECK(n64c_memory_ram(bytes-1u,1)==ram+bytes-1u && n64c_memory_ram(bytes-4u,4)==ram+bytes-4u);
    CHECK(n64c_memory_ram(bytes,0)==ram+bytes);
    CHECK(n64c_memory_ram(bytes-1u,2)==NULL && n64c_memory_ram(bytes,1)==NULL && n64c_memory_ram(bytes+1u,0)==NULL);
    CHECK(n64c_memory_ram(0,bytes+1u)==NULL && n64c_memory_ram(0xFFFFFFFFu,1)==NULL && n64c_memory_ram(1,0xFFFFFFFFu)==NULL);
    /* guest to host: KSEG0 and KSEG1 name one byte */
    u32 *word=n64c_guest_to_host(0xA0000200u,4);
    CHECK(word==(u32 *)(ram+0x200) && n64c_guest_to_host(0x80000200u,4)==(void *)word);
    *word=0xDEADBEEFu;
    CHECK(*(u32 *)n64c_guest_to_host(0x80000200u,4)==0xDEADBEEFu && *(u32 *)n64c_memory_ram(0x200,4)==0xDEADBEEFu);
    CHECK(n64c_guest_to_host(0x80000000u+bytes-4u,4)==ram+bytes-4u && n64c_guest_to_host(0xA0000000u+bytes-4u,4)==ram+bytes-4u);
    CHECK(n64c_guest_to_host(0x80000000u+bytes-4u,5)==NULL && n64c_guest_to_host(0x80000000u+bytes,1)==NULL);
    CHECK(n64c_guest_to_host(0xA0000000u+bytes,4)==NULL && n64c_guest_to_host(0x80000000u+bytes+4096u,0)==NULL);
    CHECK(n64c_guest_to_host(0x80000000u,bytes)==ram && n64c_guest_to_host(0x80000000u,bytes+1u)==NULL);
    CHECK(n64c_guest_to_host(0x7FFFFFFFu,1)==NULL && n64c_guest_to_host(0x00000200u,4)==NULL);   /* KUSEG */
    CHECK(n64c_guest_to_host(0xC0000200u,4)==NULL && n64c_guest_to_host(0xFFFFFFFCu,4)==NULL);    /* KSEG2 */
    CHECK(n64c_guest_to_host(0x90000000u,4)==NULL);               /* the cartridge window is no RDRAM */
    CHECK(n64c_guest_to_host(0x84000000u,4)==NULL && n64c_guest_to_host(0x9FFFFFFCu,4)==NULL);    /* past RDRAM, inside KSEG0 */
    /* host to guest: the KSEG0 address, only for a range wholly inside the arena */
    guest=0x77777777u;
    CHECK(n64c_host_to_guest(ram+0x200,4,&guest) && guest==0x80000200u);
    CHECK(n64c_host_to_guest(ram,bytes,&guest) && guest==0x80000000u);
    CHECK(n64c_host_to_guest(ram+bytes-4u,4,&guest) && guest==0x80000000u+bytes-4u);
    CHECK(n64c_host_to_guest(ram+bytes,0,&guest) && guest==0x80000000u+bytes);
    guest=0x77777777u;
    CHECK(!n64c_host_to_guest(ram+bytes-4u,5,&guest) && guest==0x77777777u);   /* a failure leaves *guest alone */
    CHECK(!n64c_host_to_guest(ram+bytes,1,&guest) && !n64c_host_to_guest(ram+bytes+1u,0,&guest));
    CHECK(!n64c_host_to_guest(ram-1,1,&guest) && !n64c_host_to_guest(ram,bytes+1u,&guest));
    CHECK(!n64c_host_to_guest(&local,1,&guest) && !n64c_host_to_guest(&config,0,&guest));
    CHECK(!n64c_host_to_guest(NULL,0,&guest) && !n64c_host_to_guest(ram,4,NULL));
    CHECK(guest==0x77777777u);
    /* the round trip, for every offset the checks above touched */
    for (u32 offset=0;offset<bytes;offset+=bytes/8u+4u) {
        CHECK(n64c_host_to_guest(ram+offset,0,&guest) && guest==0x80000000u+offset);
        CHECK(n64c_guest_to_host(guest,0)==ram+offset);
        CHECK(n64c_guest_to_host(0x20000000u+guest,0)==ram+offset);     /* the KSEG1 alias of the same word */
        CHECK(n64c_guest_pointer(guest)==ram+offset && n64c_guest_word(ram+offset)==guest);
        CHECK(n64c_memory_physical(ram+offset)==offset);
    }
    /* the region of an address: RDRAM up to its last byte, nothing past it, and no window on the arena */
    N64cRegion region;
    CHECK(n64c_memory_region(ram+0x200,&region)==bytes-0x200u && region==N64C_REGION_RDRAM);
    CHECK(n64c_memory_region(ram+bytes-1u,&region)==1u && region==N64C_REGION_RDRAM);
    CHECK(n64c_memory_region(ram+bytes,&region)==0 && region==N64C_REGION_NONE);
    CHECK(n64c_memory_region(&local,&region)==0 && region==N64C_REGION_NONE);
    CHECK(n64c_memory_region(NULL,&region)==0 && region==N64C_REGION_NONE);
    /* a record in RDRAM is the guest layout, and a host object is not in guest memory */
    CHECK(n64c_record_is_host(ram+0x200)==0 && n64c_guest_memory_contains(ram+0x200) && !n64c_guest_memory_contains(&local));
    /* a record field is the null word for a host object outside RDRAM, and a word outside RDRAM is the null pointer */
    CHECK(n64c_guest_word(&local)==0 && n64c_guest_word(NULL)==0 && n64c_guest_word(ram+bytes+8u)==0);
    CHECK(n64c_guest_pointer(0)==NULL && n64c_guest_pointer(0x80000000u+bytes+4u)==NULL && n64c_guest_pointer(0x1000u)==NULL);
    CHECK(n64c_memory_physical(&local)==N64C_PHYSICAL_NONE && n64c_memory_physical(NULL)==0);
    CHECK(n64c_memory_physical(ram+bytes)==N64C_PHYSICAL_NONE);
    n64c_memory_close();
    closed();
}
#endif

#if defined(__linux__) && __SIZEOF_POINTER__ != 4
#include <sys/wait.h>
#include <unistd.h>
/* A full table is a named stop, never a null word: each case runs in a child, which the stop ends with status 78. */
enum { PINS=2048, CALLBACKS=4096 };
static char host_objects[2*CALLBACKS+8];
static void pin_until_full(void)
{
    u32 tokens[PINS];
    for (unsigned i=0;i<PINS;i++) {
        tokens[i]=n64c_guest_pin(host_objects+i);
        if (!tokens[i] || (i && tokens[i]==tokens[i-1])) _exit(1);
    }
    if (n64c_guest_pin(host_objects+7)!=tokens[7]) _exit(2);   /* a pinned object keeps its token and takes no slot */
    n64c_guest_unpin(tokens[9]);
    if (n64c_guest_pin(host_objects+PINS+1)==0) _exit(3);      /* the freed slot is reused */
    (void)n64c_guest_pin(host_objects+PINS+2);                 /* the table is full: this stops */
    _exit(0);
}
static void register_until_full(void)
{
    for (unsigned i=0;i<CALLBACKS;i++)
        if (!n64c_callback_register((N64cCallbackFn)(uintptr_t)(host_objects+i))) _exit(1);
    if (!n64c_callback_register((N64cCallbackFn)(uintptr_t)(host_objects+3))) _exit(2); /* a known function takes no slot */
    (void)n64c_callback_register((N64cCallbackFn)(uintptr_t)(host_objects+CALLBACKS+1)); /* full: this stops */
    _exit(0);
}
/* A host function is a callback word only where the game names it. Taking it for one by where it points was a guess: it stops. */
static void word_of_registered_function(void)
{
    const u32 token=n64c_callback_register(first);
    if (!token || n64c_guest_word((const void *)(uintptr_t)first)!=token) _exit(1);
    _exit(0);
}
static void word_of_unregistered_function(void)
{
    (void)n64c_guest_word((const void *)(uintptr_t)second); /* in the program's code, never registered: this stops */
    _exit(0);
}
static int run_child(void (*body)(void),char *text,size_t cap)
{
    int fds[2];
    if (pipe(fds)!=0) return -1;
    const pid_t pid=fork();
    if (pid==0) { close(fds[0]); dup2(fds[1],STDERR_FILENO); body(); _exit(0); }
    close(fds[1]);
    size_t used=0;
    ssize_t got;
    while (used+1<cap && (got=read(fds[0],text+used,cap-1-used))>0) used+=(size_t)got;
    text[used]=0;
    close(fds[0]);
    int status=0;
    if (waitpid(pid,&status,0)!=pid) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128+WTERMSIG(status);
}
static void table_stops(void)
{
    char text[256];
    CHECK(run_child(pin_until_full,text,sizeof text)==78 && strstr(text,"boot-missing: guest-pin-table-full"));
    CHECK(run_child(register_until_full,text,sizeof text)==78 && strstr(text,"boot-missing: callback-table-full"));
    CHECK(run_child(word_of_registered_function,text,sizeof text)==0);
    CHECK(run_child(word_of_unregistered_function,text,sizeof text)==78 && strstr(text,"boot-missing: callback-unregistered"));
}
#else
static void table_stops(void) {}
#endif

int main(void)
{
    segments();
    callbacks();
    table_stops();
#ifdef N64C_HOST_ARENA
    refused_configs();
    closed();
    arena(0x400000u);
    arena(0x800000u);
    arena(0x400000u);   /* closed state reopens, in either mode */
    printf("memory64: %d checks, 64-bit arena\n",checks);
#else
    printf("memory64: %d checks, no 64-bit arena on this host\n",checks);
#endif
    return 0;
}
