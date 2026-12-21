/* SPDX-License-Identifier: GPL-3.0-or-later */
/* RDRAM's KSEG0 and KSEG1 windows on Windows (os/os_win32.c, os/win_space.h). Run without the launcher, the windows are mapped
 * directly and leave nothing behind. Run through the launcher (n64c_host_process_start), the program finds both windows held
 * as 8 MiB placeholders from before its loader ran, memory opens over them for 8 and for 4 MiB of RDRAM, and every close gives
 * the one placeholder back. On x86_64 the same launch holds the guest stacks at 0x60000000, which the program takes over. Runs
 * under wine when cross built. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include "../core/n64c_memory.h"
#include "../core/n64c_internal.h"
#include "../os/n64c_host.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32) && (defined(__i386__) || defined(__x86_64__))
static int checks;
#define CHECK(value) do { checks++; if (!(value)) { fprintf(stderr,"FAIL kseg_win:%d: %s\n",__LINE__,#value); fflush(stderr); _Exit(1); } } while (0)
/* What the game links (boot/missing.c, boot/frame.c) and the shim names without a weak reference on Windows. */
long long n64c_boot_missing(const char *symbol)
{
    fprintf(stderr,"boot-missing: %s\n",symbol);
    fflush(stderr);
    _Exit(78);
}
void native_boot_run_ended(void) {}

#define K0 ((uintptr_t)0x80000000u)
#define K1 ((uintptr_t)0xA0000000u)
enum { KSEG=0x800000 };

static MEMORY_BASIC_INFORMATION query(uintptr_t at)
{
    MEMORY_BASIC_INFORMATION info;
    memset(&info,0,sizeof info);
    CHECK(VirtualQuery((void *)at,&info,sizeof info)==sizeof info);
    return info;
}
/* The window is one placeholder of 8 MiB: reserved, private, starting at its base. */
static int placeholder(uintptr_t at)
{
    const MEMORY_BASIC_INFORMATION info=query(at);
    return info.State==MEM_RESERVE && info.Type==MEM_PRIVATE && (uintptr_t)info.AllocationBase==at &&
           (uintptr_t)info.BaseAddress==at && info.RegionSize==KSEG;
}
static int mapped(uintptr_t at)
{
    const MEMORY_BASIC_INFORMATION info=query(at);
    return info.State==MEM_COMMIT && info.Type==MEM_MAPPED && (uintptr_t)info.AllocationBase==at;
}
static N64cMemoryConfig config(u32 rdram)
{
    return (N64cMemoryConfig){.rdram_bytes=rdram,.rom_bytes=4096,.video_clock_hz=48681812};
}
/* RDRAM is one store seen through both windows. */
static void check_alias(u32 rdram)
{
    u32 *ram=n64c_memory_ram(0x100,4);
    CHECK(ram==(u32 *)(K0+0x100));
    ram[0]=0x31415926u^rdram;
    CHECK(*(volatile u32 *)(K1+0x100)==(0x31415926u^rdram));
    *(volatile u32 *)(K1+rdram-4)=0x600DF00Du;
    CHECK(*(volatile u32 *)(K0+rdram-4)==0x600DF00Du);
    CHECK(mapped(K0) && mapped(K1));
}

/* No launcher: nothing is held, the windows are mapped directly, and a close leaves the range free. */
static void direct(void)
{
    CHECK(query(K0).State==MEM_FREE && query(K1).State==MEM_FREE);
    const N64cMemoryConfig eight=config(KSEG);
    CHECK(n64c_memory_open(&eight));
    check_alias(KSEG);
    n64c_memory_close();
    CHECK(query(K0).State==MEM_FREE && query(K1).State==MEM_FREE);
}

/* Launched: both windows were held before the loader ran, and memory opens over them. */
static void launched(void)
{
    CHECK(placeholder(K0) && placeholder(K1));
    const N64cMemoryConfig eight=config(KSEG),four=config(KSEG/2);
    CHECK(n64c_memory_open(&eight));
    CHECK(query(K0).RegionSize>=KSEG && query(K1).RegionSize>=KSEG);
    check_alias(KSEG);
    n64c_memory_close();
    CHECK(placeholder(K0) && placeholder(K1));
    /* 4 MiB of RDRAM: the view takes the low half and the high half stays held */
    CHECK(n64c_memory_open(&four));
    check_alias(KSEG/2);
    const MEMORY_BASIC_INFORMATION high=query(K0+KSEG/2);
    CHECK(high.State==MEM_RESERVE && high.Type==MEM_PRIVATE && high.RegionSize==KSEG/2);
    CHECK(VirtualAlloc((void *)(K1+KSEG/2),0x10000,MEM_RESERVE,PAGE_NOACCESS)==NULL); /* nobody else gets it */
    n64c_memory_close();
    CHECK(placeholder(K0) && placeholder(K1));
    /* and the windows open again after that */
    CHECK(n64c_memory_open(&eight));
    check_alias(KSEG);
    n64c_memory_close();
    CHECK(placeholder(K0) && placeholder(K1));
#if defined(__x86_64__)
    /* the guest stacks' range at 0x60000000 was held beside them, and the program takes it over */
    const MEMORY_BASIC_INFORMATION stacks=query(0x60000000u);
    CHECK(stacks.State==MEM_RESERVE && (uintptr_t)stacks.AllocationBase==0x60000000u &&
          stacks.RegionSize==N64C_GUEST_STACK_TOTAL);
    CHECK(n64c_host_guest_stack_reserve(N64C_GUEST_STACK_SLOT));
    unsigned char *stack=n64c_host_guest_stack(0,N64C_GUEST_STACK_BYTES,N64C_GUEST_STACK_SLOT,N64C_GUEST_STACK_GUARD);
    CHECK(stack==(unsigned char *)(uintptr_t)0x60000000u+N64C_GUEST_STACK_GUARD);
    stack[0]=1;
    stack[N64C_GUEST_STACK_BYTES-1]=2;
#endif
}

int main(int argc,char **argv)
{
    const char *path="n64c_kseg_win_test.rom";
    unsigned char image[4096];
    for (unsigned i=0;i<sizeof image;i++) image[i]=(unsigned char)i;
    const int launched_here=getenv("N64C_LAUNCHED")!=NULL;
    if (!launched_here) {
        FILE *file=fopen(path,"wb");
        CHECK(file && fwrite(image,1,sizeof image,file)==sizeof image && fclose(file)==0);
        N64cConfig console={.rom_path=path};
        n64c_init(&console);
        direct();
        printf("kseg_win direct: %d checks\n",checks);
        fflush(stdout);
    }
    const int elsewhere=n64c_host_process_start(argc,argv); /* the launcher: the checks below run in the program it starts */
    if (elsewhere>=0) {
        remove(path);
        if (elsewhere) fprintf(stderr,"FAIL kseg_win: the launched program exited %d\n",elsewhere);
        return elsewhere;
    }
    /* The game's main calls it again after the program's entry: the program carries on and the windows stay held. */
    CHECK(n64c_host_process_start(argc,argv)==-1);
    N64cConfig console={.rom_path=path};
    n64c_init(&console);
    launched();
    printf("kseg_win launched: %d checks\n",checks);
    return 0;
}
#else
int main(void)
{
    printf("kseg_win: the RDRAM window placeholders are a Windows matter\n");
    return 0;
}
#endif
