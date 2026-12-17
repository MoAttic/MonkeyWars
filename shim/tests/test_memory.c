/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE
#include "../core/n64c_memory.h"
#include "../core/n64c_pi.h"
#include "../input/n64c_cont.h"
#include "../audio/n64c_audio.h"
#include "../core/n64c_internal.h"
#include "../os/n64c_host.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
static int checks;
#define CHECK(value) do { checks++; if (!(value)) {     fprintf(stderr,"FAIL memory:%d: %s\n",__LINE__,#value); exit(1); } } while (0)
#if defined(__linux__) && (defined(__i386__) || (defined(__x86_64__) && !defined(__SANITIZE_ADDRESS__)))
#include <signal.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile u32 *const pi=(volatile u32 *)(uintptr_t)0xA4600000u;
static volatile u32 *const vi=(volatile u32 *)(uintptr_t)0xA4400000u;
#ifndef RAGE_NO_SDK_AUDIO
static volatile u32 *const ai=(volatile u32 *)(uintptr_t)0xA4500000u;
#endif
static volatile u32 *const si=(volatile u32 *)(uintptr_t)0xA4800000u;
static OSMesgQueue events;
static OSMesg slots[8];
static unsigned input_reads,order;
#ifndef RAGE_NO_SDK_AUDIO
static unsigned samples;
static u32 sample_rate;
#endif

static void input(int port,OSContPad *pad,void *user)
{
    (void)user;
    CHECK(port==0);
    input_reads++;
    pad->button=0x8000;
    pad->stick_x=-5;
    pad->stick_y=7;
}
#ifndef RAGE_NO_SDK_AUDIO
static void audio(void *user,const int16_t *frames,size_t count,u32 rate)
{
    (void)user;
    CHECK(frames!=NULL);
    sigset_t mask;
    CHECK(sigprocmask(SIG_SETMASK,NULL,&mask)==0);
    CHECK(!sigismember(&mask,SIGSEGV) && !sigismember(&mask,SIGTRAP) &&
        !sigismember(&mask,SIGUSR2));
    samples+=(unsigned)count;
    sample_rate=rate;
}
#endif
static void expect_event(u32 expected)
{
    OSMesg message;
    CHECK(osRecvMesg(&events,&message,OS_MESG_NOBLOCK)==0);
    CHECK(message.data32==expected);
}
static void reader(void *argument)
{
    (void)argument;
    OSMesg message;
    CHECK(osRecvMesg(&events,&message,OS_MESG_BLOCK)==0 && message.data32==11);
    CHECK(order==0);
    CHECK(*(u32 *)n64c_memory_ram(0x200,4)==0x20212223u);
    CHECK(pi[3]==15); /* register state is published before its completion event */
    vi[1]=0x800;
    order=1;
}
/* TLB miss service as a pager does it: the fault event names the stopped thread, its context the cause and
 * address; the pager maps the page and restarts the thread, whose load then completes. */
static OSMesgQueue faults;
static OSMesg fault_slots[2];
static OSThread faulting;
static u32 fault_value;
static unsigned fault_done;
static void faulter(void *argument)
{
    (void)argument;
    fault_value=*(volatile u32 *)(uintptr_t)0x00A00004u;
    fault_done=1;
}
static void pager(void *argument)
{
    (void)argument;
    OSMesg message;
    CHECK(osRecvMesg(&faults,&message,OS_MESG_BLOCK)==0 && message.data32==21);
    OSThread *thread=osGetCurrFaultedThread();
    u32 cause,address;
    memcpy(&cause,thread->context+0x100,sizeof cause);
    memcpy(&address,thread->context+0x104,sizeof address);
    CHECK(thread==&faulting && thread->state==OS_STATE_STOPPED && (thread->flags&2) && !fault_done);
    CHECK((cause&0x7C)==8 && address==0x00A00004u); /* TLBL: a load miss */
    *(u32 *)n64c_memory_ram(0x3004,4)=0xFEEDBEEFu;
    osMapTLB(5,0,(void *)(uintptr_t)0x00A00000u,0x3000u,0xFFFFFFFFu,-1);
    osStartThread(thread);
}
static void writer(void *argument)
{
    (void)argument;
    errno=73;
    pi[0]=0x200;
    pi[1]=0x10000020u;
    pi[3]=15;
    CHECK(order==1 && errno==73);
    order=2;
}
static void child_failure(int kind,int expected)
{
    pid_t child=fork();
    CHECK(child>=0);
    if (child==0) {
        if (kind==0) (void)pi[200]; /* unknown register */
        else if (kind==2) osUnmapTLB(32);
        else if (kind==3) (void)*(volatile u32 *)(uintptr_t)0x00800000u; /* unmapped guest virtual page */
        else if (kind==4) { volatile u32 *volatile host=(volatile u32 *)(uintptr_t)0x10u; (void)*host; } /* host null page */
        else if (kind==5) ((void (*)(void))(uintptr_t)0x00239FBCu)(); /* call through a raw KUSEG code word */
        else if (kind==6) ((void (*)(void))(uintptr_t)0x80001000u)(); /* call through a raw KSEG0 code word */
        else if (kind==7) (void)kill(getpid(),SIGSEGV); /* a sent signal keeps the default action */
        else *(volatile u32 *)(uintptr_t)0xB0000000u=0; /* immutable ROM */
        _Exit(99);
    }
    int status;
    CHECK(waitpid(child,&status,0)==child);
    if (expected==78) CHECK(WIFEXITED(status) && WEXITSTATUS(status)==78);
    else CHECK(WIFSIGNALED(status) && WTERMSIG(status)==expected);
}
/* Logged cases of a guest TLB miss at 0x00800004 (the boot path's audio control bank page), each in a child process
 * with stderr captured. The pager maps it (silent: the bank is demand-paged on purpose), restarts without mapping
 * (logged), or never restarts the thread (logged at normal exit). */
static unsigned miss_mode,miss_service;
static void miss_faulter(void *argument)
{
    (void)argument;
    fault_value=*(volatile u32 *)(uintptr_t)0x00800004u;
    fault_done=1;
}
static void miss_pager(void *argument)
{
    (void)argument;
    OSMesg message;
    for (;;) {
        CHECK(osRecvMesg(&faults,&message,OS_MESG_BLOCK)==0 && message.data32==21);
        OSThread *thread=osGetCurrFaultedThread();
        u32 address;
        memcpy(&address,thread->context+0x104,sizeof address);
        CHECK(thread==&faulting && address==0x00800004u);
        miss_service++;
        if (miss_mode==2) return; /* never restarted */
        if (miss_mode==0 || miss_service==2) {
            *(u32 *)n64c_memory_ram(0x4004,4)=0xCAFEF00Du;
            osMapTLB(6,0,(void *)(uintptr_t)0x00800000u,0x4000u,0xFFFFFFFFu,-1);
        }
        osStartThread(thread);
        if (miss_mode==0 || miss_service==2) return;
    }
}
/* Runs one case in a child; returns the number of lines naming the miss (stderr text goes to out). */
static unsigned miss_case(unsigned mode,char *out,size_t cap)
{
    char path[]="n64c_miss_XXXXXX";
    int log=mkstemp(path);
    CHECK(log>=0);
    fflush(stderr);
    pid_t child=fork();
    CHECK(child>=0);
    if (child==0) {
        CHECK(dup2(log,2)>=0);
        miss_mode=mode;
        miss_service=0;
        fault_done=0;
        fault_value=0;
        OSThread service;
        osCreateThread(&faulting,3,miss_faulter,NULL,NULL,10);
        osCreateThread(&service,4,miss_pager,NULL,NULL,30);
        osStartThread(&service);
        osStartThread(&faulting);
        n64c_run_idle();
        CHECK(fault_done==(mode!=2));
        exit(0); /* normal exit: the atexit report runs */
    }
    int status;
    CHECK(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==0);
    ssize_t got=pread(log,out,cap-1,0);
    CHECK(got>=0);
    out[got]=0;
    close(log);
    unlink(path);
    unsigned lines=0;
    for (const char *at=out;(at=strstr(at,"n64c-fault: TLB-miss-00800004"));at++) lines++;
    return lines;
}
/* A crash handler installed before the windows open (AddressSanitizer's, debuggerd's) stays the previous action: the
 * open succeeds, the windows still work, and a fault outside them reaches that handler. An ignored SIGSEGV refuses. */
static void crash_reporter(int signal_number) { (void)signal_number; _Exit(42); }
static void chained_crash_handler(const N64cConfig *console,const N64cMemoryConfig *config,int sent)
{
    pid_t child=fork();
    if (child==0) {
        if (signal(SIGSEGV,SIG_IGN)==SIG_ERR) _Exit(2);
        n64c_init(console);
        if (n64c_memory_open(config)) _Exit(3);
        n64c_shutdown();
        if (signal(SIGSEGV,crash_reporter)==SIG_ERR) _Exit(4);
        n64c_init(console);
        if (!n64c_memory_open(config)) _Exit(5);
        *(volatile u32 *)n64c_memory_ram(0x200,4)=7;
        if (*(volatile u32 *)(uintptr_t)0xA0000200u!=7) _Exit(6);
        if (sent) (void)kill(getpid(),SIGSEGV);
        else *(volatile u32 *)(uintptr_t)0x1000u=1;
        _Exit(7);
    }
    int status=0;
    CHECK(child>0 && waitpid(child,&status,0)==child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status)==42);
}
int main(void)
{
    struct rlimit no_core={0,0};
    CHECK(setrlimit(RLIMIT_CORE,&no_core)==0);
    const char *path="n64c_memory_test.rom";
    u8 image[4096];
    for (unsigned i=0;i<sizeof image;i++) image[i]=(u8)i;
    FILE *file=fopen(path,"wb");
    CHECK(file && fwrite(image,1,sizeof image,file)==sizeof image && fclose(file)==0);
    N64cConfig console={.rom_path=path};
    N64cMemoryConfig config={.rdram_bytes=0x800000,.rom_bytes=sizeof image,
        .video_clock_hz=48681812};
    n64c_init(&console);
    CHECK(n64c_pi_register(0x20,0x30,N64C_RES_SWAP32,NULL)==0);
    CHECK(!n64c_memory_open(NULL));
    N64cMemoryConfig invalid=config;
    invalid.rdram_bytes=0x1000;
    CHECK(!n64c_memory_open(&invalid));
    CHECK(signal(SIGUSR2,SIG_IGN)!=SIG_ERR);
    CHECK(!n64c_memory_open(&config));
    CHECK(signal(SIGUSR2,SIG_DFL)!=SIG_ERR);
    /* a mapping that stands on a window is named, the open refuses and keeps none of the windows it had mapped, and the
     * open works once the window is free: nothing is held ahead of the open */
    void *blocker=mmap((void *)(uintptr_t)0xA0000000u,4096,PROT_READ|PROT_WRITE,
        MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
    CHECK(blocker==(void *)(uintptr_t)0xA0000000u);
    char conflict[256];
    CHECK(n64c_host_map_conflict(0xA0000000u,0x800000,conflict,sizeof conflict) && strstr(conflict,"a0000000-a0001000"));
    CHECK(n64c_host_map_conflict(0xA0100000u,4096,conflict,sizeof conflict)==0 && strstr(conflict,"no mapping"));
    CHECK(!n64c_memory_open(&config));
    CHECK(n64c_memory_ram_size()==0 && mmap((void *)(uintptr_t)0x80000000u,4096,PROT_NONE,
        MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0)==(void *)(uintptr_t)0x80000000u);
    CHECK(munmap((void *)(uintptr_t)0x80000000u,4096)==0 && munmap(blocker,4096)==0);
    CHECK(n64c_memory_open(&config));
    n64c_memory_thread_arm();
    CHECK(!n64c_memory_open(&config)); /* no replacement of live state */
    u32 *ram=n64c_memory_ram(0x100,32);
    CHECK(ram && n64c_memory_ram(0x7FFFFF,2)==NULL);
    ram[0]=0x31415926;
    CHECK(*(u32 *)(uintptr_t)0xA0000100u==0x31415926);
    CHECK(n64c_memory_physical((void *)(uintptr_t)0xA0000100u)==0x100);
    CHECK(osVirtualToPhysical(ram)==0x100);
#if UINTPTR_MAX > 0xFFFFFFFFu
    /* a host pointer past 32 bits is no guest address: it is no physical address either, and aliases none */
    CHECK(n64c_memory_physical((void *)(uintptr_t)0x7F0000000100ull)==N64C_PHYSICAL_NONE);
    CHECK(n64c_memory_physical((void *)(uintptr_t)0x100000000ull)==N64C_PHYSICAL_NONE);
    CHECK(n64c_memory_physical((void *)(uintptr_t)0x08049000u)==0x08049000u); /* a word-sized address is its own answer */
#endif
    /* the region of an address is named: RDRAM, the guest virtual window below the image, or none */
    N64cRegion region;
#if __SIZEOF_POINTER__ != 4
    CHECK(n64c_record_is_host(ram)==0 && n64c_guest_memory_contains(ram) && !n64c_guest_memory_contains(&config)); /* a record in RDRAM is the guest layout */
#endif
    CHECK(n64c_memory_region(ram,&region)==n64c_memory_ram_size()-0x100u && region==N64C_REGION_RDRAM);
    CHECK(n64c_memory_region((void *)(uintptr_t)0xA0000100u,&region)==0 && region==N64C_REGION_NONE); /* KSEG1 is no readable region here */
    CHECK(n64c_memory_region((void *)(uintptr_t)0x00400123u,&region)==n64c_host_image_start()-0x00400123u &&
          region==N64C_REGION_WINDOW);
    CHECK(n64c_memory_region((void *)(uintptr_t)0x8000u,&region)==0 && region==N64C_REGION_NONE); /* below the guest window */
    CHECK(n64c_memory_region((void *)n64c_host_image_start(),&region)==0 && region==N64C_REGION_NONE);
    CHECK(n64c_memory_region(NULL,&region)==0 && region==N64C_REGION_NONE);
    /* a TLB entry aliases RDRAM: 1 MB even page at 0x00400000 onto physical 0x100000, odd page invalid */
    osMapTLB(0,0x1FE000,(void *)(uintptr_t)0x00400000u,0x80100000u,0xFFFFFFFFu,7);
    CHECK(n64c_probe_tlb((void *)(uintptr_t)0x00400123u)==0x100123u);
    CHECK(osVirtualToPhysical((void *)(uintptr_t)0x00400123u)==0x100123u);
    CHECK(n64c_probe_tlb((void *)(uintptr_t)0x00500000u)==UINT32_MAX);
    u32 *tlb_ram=n64c_memory_ram(0x100000,4);
    tlb_ram[0]=0x600DF00D;
    CHECK(*(volatile u32 *)(uintptr_t)0x00400000u==0x600DF00D);
    *(volatile u32 *)(uintptr_t)0x00400004u=0x12345678;
    CHECK(tlb_ram[1]==0x12345678);
    /* An indexed unmap releases both pages and leaves other entries intact. */
    osMapTLB(3,0,(void *)(uintptr_t)0x00600000u,0x100000u,0x101000u,-1);
    *(volatile u32 *)(uintptr_t)0x00601000u=0xAABBCCDD;
    CHECK(*(u32 *)n64c_memory_ram(0x101000,4)==0xAABBCCDD);
    CHECK(n64c_probe_tlb((void *)(uintptr_t)0x00600123u)==0x100123u);
    CHECK(n64c_probe_tlb((void *)(uintptr_t)0x00601123u)==0x101123u);
    CHECK(osVirtualToPhysical((void *)(uintptr_t)0x00601123u)==0x101123u);
    osUnmapTLB(3);
    CHECK(n64c_probe_tlb((void *)(uintptr_t)0x00600000u)==UINT32_MAX);
    CHECK(n64c_probe_tlb((void *)(uintptr_t)0x00601000u)==UINT32_MAX);
    unsigned char residency;
    errno=0;
    CHECK(mincore((void *)(uintptr_t)0x00600000u,4096,&residency)==-1 && errno==ENOMEM);
    errno=0;
    CHECK(mincore((void *)(uintptr_t)0x00601000u,4096,&residency)==-1 && errno==ENOMEM);
    CHECK(*(volatile u32 *)(uintptr_t)0x00400000u==0x600DF00D);
    osUnmapTLB(3); /* empty entry is harmless */
    osMapTLB(3,0,(void *)(uintptr_t)0x00600000u,0x100000u,0x101000u,-1);
    CHECK(*(volatile u32 *)(uintptr_t)0x00601000u==0xAABBCCDD);
    osMapTLB(3,0,(void *)(uintptr_t)0x00602000u,0x101000u,0xFFFFFFFFu,-1);
    errno=0;
    CHECK(mincore((void *)(uintptr_t)0x00600000u,4096,&residency)==-1 && errno==ENOMEM);
    CHECK(*(volatile u32 *)(uintptr_t)0x00602000u==0xAABBCCDD);
    CHECK(n64c_probe_tlb((void *)(uintptr_t)0x00600000u)==UINT32_MAX);
    CHECK(n64c_probe_tlb((void *)(uintptr_t)0x00602004u)==0x101004u);
    osUnmapTLBAll();
    errno=0;
    CHECK(mincore((void *)(uintptr_t)0x00602000u,4096,&residency)==-1 && errno==ENOMEM);
    CHECK(n64c_probe_tlb((void *)(uintptr_t)0x00400000u)==UINT32_MAX);
    CHECK(n64c_probe_tlb((void *)(uintptr_t)0x00602000u)==UINT32_MAX);
    child_failure(2,78);
    osMapTLB(0,0x1FE000,(void *)(uintptr_t)0x00400000u,0x80100000u,0xFFFFFFFFu,7); /* remap after unmap */
    CHECK(*(volatile u32 *)(uintptr_t)0x00400004u==0x12345678);
    osUnmapTLBAll();
    CHECK(*(const u32 *)(uintptr_t)0xB0000020u==0x20212223);
    CHECK(!memcmp((void *)(uintptr_t)0x90000000u,(void *)(uintptr_t)0xB0000000u,4096));
    memcpy(ram,(void *)(uintptr_t)0xB0000020u,16);
    CHECK(ram[0]==0x20212223);
    errno=61;
    volatile double seed=7.25;
    volatile unsigned iterations=8;
    double held=seed;
    for (unsigned i=0;i<iterations;i++) {
        held=held*1.5+0.25;
        CHECK(pi[4]==0);
    }
    CHECK(held==198.1240234375 && errno==61);

    osCreateMesgQueue(&events,slots,8);
    OSMesg message;
    message.data32=11;
    osSetEventMesg(OS_EVENT_PI,&events,message);
    OSThread high,low;
    osCreateThread(&high,1,reader,NULL,NULL,20);
    osCreateThread(&low,2,writer,NULL,NULL,10);
    osStartThread(&high);
    osStartThread(&low);
    n64c_run_idle();
    CHECK(order==2 && n64c_thread_count()==0);
    CHECK(osGetCurrFaultedThread()==NULL);
    osCreateMesgQueue(&faults,fault_slots,2);
    message.data32=21;
    osSetEventMesg(OS_EVENT_FAULT,&faults,message);
    OSThread service;
    osCreateThread(&faulting,3,faulter,NULL,NULL,10);
    osCreateThread(&service,4,pager,NULL,NULL,30);
    osStartThread(&service);
    osStartThread(&faulting);
    fflush(stderr);
    FILE *captured=tmpfile();
    int saved_stderr=dup(2);
    CHECK(captured && saved_stderr>=0 && dup2(fileno(captured),2)>=0);
    n64c_run_idle();
    fflush(stderr);
    dup2(saved_stderr,2);
    close(saved_stderr);
    CHECK(ftell(captured)==0); /* a miss the pager maps is serviced, not a fault: nothing is logged */
    fclose(captured);
    CHECK(fault_done && fault_value==0xFEEDBEEFu && osGetCurrFaultedThread()==&faulting);
    {
        /* The record every movie logged before the fix (shim/tests/data) is this
         * miss with the host instruction that took it: the shim must print exactly that text for it. */
        char want[160],line[160];
        FILE *record=fopen(BOOT_RECORD,"r");
        CHECK(record);
        do CHECK(fgets(want,sizeof want,record)); while (want[0]=='#');
        fclose(record);
        want[strcspn(want,"\n")]=0;
        CHECK(n64c_memory_miss_line(line,sizeof line,0x00800004u,0,0x80ffe57ul)>0 && !strcmp(line,want));
        char text[1024];
        CHECK(miss_case(0,text,sizeof text)==0 && !strstr(text,"n64c-fault")); /* pager maps the bank: silent */
        CHECK(miss_case(1,text,sizeof text)==1); /* restarted still unmapped: logged once, then served */
        CHECK(strstr(text,"n64c-fault: TLB-miss-00800004 load at host pc 0x"));
        CHECK(miss_case(2,text,sizeof text)==1); /* never restarted: logged at exit */
        CHECK(strstr(text,"n64c-fault: TLB-miss-00800004 load at host pc 0x"));
    }
    osUnmapTLB(5);
    osSetEventMesg(OS_EVENT_FAULT,NULL,message);
    vi[0]=3;
    CHECK(osViGetNextFramebuffer()==n64c_memory_ram(0x800,1));
    CHECK(n64c_frame()==0 && osViGetCurrentFramebuffer()==n64c_memory_ram(0x800,1));
    CHECK(vi[1]==0x800);

#ifndef RAGE_NO_SDK_AUDIO
    n64c_set_audio_sink(audio,NULL);
    message.data32=12;
    osSetEventMesg(OS_EVENT_AI,&events,message);
    ai[0]=0x100;
    ai[4]=1520;
    ai[1]=16;
    /* The submitted buffer plays on the virtual clock: AI_STATUS reads DMA busy (one of two FIFO entries held). */
    CHECK(samples==4 && sample_rate==48681812u/1521u && ai[1]==0 && ai[3]==AI_STATUS_DMA_BUSY);
    n64c_clock_advance_to(n64c_clock_now()+100000); /* the AI interrupt follows the buffer's playing time */
    expect_event(12);
#endif
    n64c_cont_set_input(input,NULL);
    message.data32=13;
    osSetEventMesg(OS_EVENT_SI,&events,message);
    u8 *packet=n64c_memory_ram(0x300,64);
    memset(packet,0,64);
    packet[0]=1; packet[1]=3; packet[2]=0; packet[6]=0xFE; packet[63]=1;
    si[0]=0x300;
    si[4]=0x1FC007C0;
    expect_event(13);
    si[1]=0x1FC007C0;
    expect_event(13);
    CHECK(packet[3]==5 && packet[4]==0 && packet[5]==2 && packet[63]==0 && input_reads==0);
    memset(packet,0,64);
    packet[0]=1; packet[1]=4; packet[2]=1; packet[7]=0xFE; packet[63]=1;
    si[4]=0x1FC007C0;
    expect_event(13);
    si[1]=0x1FC007C0;
    expect_event(13);
    CHECK(packet[3]==0x80 && packet[4]==0 && packet[5]==0xFB && packet[6]==7 && input_reads==1);
    memset(packet,0,64);
    packet[1]=1; packet[2]=3; packet[3]=0; packet[7]=0xFE; packet[63]=1;
    si[4]=0x1FC007C0;
    expect_event(13);
    si[1]=0x1FC007C0;
    expect_event(13);
    CHECK(packet[2]==0x83 && si[6]==0);
    {   /* the register-page decoder: lengths, direction, register, immediate */
        unsigned length,reg,write; u32 imm;
        const unsigned char load[]={0x8B,0x15,0x78,0x56,0x34,0x12};      /* mov edx,[abs32] */
        const unsigned char store[]={0x89,0x4B,0x10};                    /* mov [ebx+16],ecx */
        const unsigned char sib[]={0x8B,0x44,0x91,0x08};                 /* mov eax,[ecx+edx*4+8] */
        const unsigned char immed[]={0xC7,0x00,0x44,0x33,0x22,0x11};     /* mov dword [eax],0x11223344 */
        const unsigned char moffs[]={0xA3,0,0,0,0,0,0,0,0};
        const unsigned char bad[]={0x8A,0x00};
        const unsigned char alu[]={0x01,0x03};
        CHECK(n64c_memory_decode_mov(load,&length,&reg,&write,&imm) && length==6 && reg==2 && !write);
        CHECK(n64c_memory_decode_mov(store,&length,&reg,&write,&imm) && length==3 && reg==1 && write);
        CHECK(n64c_memory_decode_mov(sib,&length,&reg,&write,&imm) && length==4 && reg==0 && !write);
        CHECK(n64c_memory_decode_mov(immed,&length,&reg,&write,&imm) && length==6 && write && imm==0x11223344u);
#if defined(__x86_64__)
        const unsigned char rex_load[]={0x44,0x8B,0x00};                 /* mov r8d,[rax] */
        const unsigned char rex_store[]={0x45,0x89,0x49,0x10};           /* mov [r9+16],r9d */
        const unsigned char rex_w_bad[]={0x48,0x8B,0x00};                /* mov rax,[rax] (64-bit rejected) */
        CHECK(n64c_memory_decode_mov(moffs,&length,&reg,&write,&imm) && length==9 && write);
        CHECK(n64c_memory_decode_mov(rex_load,&length,&reg,&write,&imm) && length==3 && reg==8 && !write);
        CHECK(n64c_memory_decode_mov(rex_store,&length,&reg,&write,&imm) && length==4 && reg==9 && write);
        CHECK(!n64c_memory_decode_mov(rex_w_bad,&length,&reg,&write,&imm));
#else
        CHECK(n64c_memory_decode_mov(moffs,&length,&reg,&write,&imm) && length==5 && write);
#endif
        CHECK(!n64c_memory_decode_mov(bad,&length,&reg,&write,&imm) && !n64c_memory_decode_mov(alu,&length,&reg,&write,&imm));
    }
    {   /* the ARM (A32) register-page decoder: word LDR/STR in every addressing form, everything else refused */
        N64cArmTransfer t;
        u32 regs[16]={0};
        CHECK(n64c_memory_decode_arm(0xE5910000u,&t) && t.load && t.rt==0 && t.rn==1 && !t.writeback);  /* ldr r0,[r1] */
        CHECK(n64c_memory_decode_arm(0xE5832010u,&t) && !t.load && t.rt==2 && t.rn==3 && t.immediate==16 && t.up);
        CHECK(n64c_memory_decode_arm(0xE4910004u,&t) && t.load && t.writeback && !t.pre && t.immediate==4);     /* ldr r0,[r1],#4 */
        CHECK(n64c_memory_decode_arm(0xE5210008u,&t) && !t.load && t.writeback && t.pre && !t.up && t.immediate==8);  /* str r0,[r1,#-8]! */
        CHECK(n64c_memory_decode_arm(0xE7910102u,&t) && t.load && t.register_offset && t.rm==2 && t.shift_amount==2);  /* ldr r0,[r1,r2,lsl #2] */
        regs[2]=3;
        CHECK(n64c_memory_arm_offset(&t,regs)==12);
        regs[2]=0x80000000u;
        t.shift_type=2; t.shift_amount=0;                       /* asr #32 */
        CHECK(n64c_memory_arm_offset(&t,regs)==0xFFFFFFFFu);
        CHECK(!n64c_memory_decode_arm(0xE5D10000u,&t));        /* ldrb */
        CHECK(!n64c_memory_decode_arm(0xE1D100B0u,&t));        /* ldrh */
        CHECK(!n64c_memory_decode_arm(0xE59FF000u,&t));        /* ldr pc,[pc] */
        CHECK(!n64c_memory_decode_arm(0xE8910003u,&t));        /* ldm r1,{r0,r1} */
        CHECK(!n64c_memory_decode_arm(0xF5910000u,&t));        /* unconditional space */
        CHECK(!n64c_memory_decode_arm(0xE4B10004u,&t));        /* ldrt */
    }
    {   /* the AArch64 (A64) register-page decoder: 32-bit word LDR/STR forms, everything else refused */
        N64cArm64Transfer t;
        CHECK(n64c_memory_decode_arm64(0xB9401020u,&t) && t.load && t.rt==0 && t.rn==1 && !t.writeback);
        CHECK(n64c_memory_decode_arm64(0xB9000462u,&t) && !t.load && t.rt==2 && t.rn==3 && !t.writeback);
        CHECK(n64c_memory_decode_arm64(0xB8404420u,&t) && t.load && t.writeback && t.imm==4);
        CHECK(n64c_memory_decode_arm64(0xB81F8C20u,&t) && !t.load && t.writeback && t.imm==-8);
        CHECK(n64c_memory_decode_arm64(0xB8626820u,&t) && t.load && !t.writeback);
        CHECK(!n64c_memory_decode_arm64(0x39400020u,&t));      /* ldrb */
        CHECK(!n64c_memory_decode_arm64(0xF9400020u,&t));      /* ldr x0 */
        CHECK(!n64c_memory_decode_arm64(0xB9800020u,&t));      /* ldrsw */
        CHECK(!n64c_memory_decode_arm64(0xB8400820u,&t));      /* ldtr */
    }
    CHECK(!n64c_memory_tracer_in_status("Name:\tx\nTracerPid:\t0\nUid:\t1\n"));
    CHECK(n64c_memory_tracer_in_status("Name:\tx\nTracerPid:\t4242\nUid:\t1\n"));
    CHECK(!n64c_memory_tracer_in_status("Name:\tx\nPid:\t7\n"));
    {
#if defined(__x86_64__)
        uint64_t frame[8]={0,0x08002222,0,0,0,0,0,0x08001111};
        frame[0]=(uint64_t)(uintptr_t)(frame+6);
        ucontext_t context;
        siginfo_t info;
        char text[2048];
        memset(&context,0,sizeof context);
        memset(&info,0,sizeof info);
        info.si_code=1;
        info.si_addr=(void *)(uintptr_t)0x10;
        context.uc_mcontext.gregs[REG_RIP]=0x0812f313;
        context.uc_mcontext.gregs[REG_RSP]=(greg_t)(uintptr_t)frame;
        context.uc_mcontext.gregs[REG_RBP]=(greg_t)(uintptr_t)frame;
        context.uc_mcontext.gregs[REG_RSI]=0x08124630;
        context.uc_mcontext.gregs[REG_ERR]=6;
        CHECK(n64c_memory_fault_json(text,sizeof text,SIGSEGV,&info,&context,4242)>0);
        CHECK(strstr(text,"\"si_addr\":\"0x00000010\"") && strstr(text,"\"access\":\"write\"") && strstr(text,"\"tid\":4242"));
        CHECK(strstr(text,"\"rip\":\"0x0812f313\"") && strstr(text,"\"rsi\":\"0x08124630\""));
        CHECK(strstr(text,"\"frames\":[\"0x08002222\",\"0x08001111\"]"));
        context.uc_mcontext.gregs[REG_ERR]=4;
        context.uc_mcontext.gregs[REG_RBP]=8;
        CHECK(n64c_memory_fault_json(text,sizeof text,SIGSEGV,&info,&context,1)>0 && strstr(text,"\"access\":\"read\""));
        CHECK(strstr(text,"\"frames\":[]"));
        CHECK(n64c_memory_fault_json(text,40,SIGSEGV,&info,&context,1)==0);
#else
        /* a fault record names the signal frame: eip, registers, the address and direction, the argument words and
         * the return addresses up the ebp chain (the frame below is read through a real stack, a bad one is skipped) */
        u32 frame[12]={0,0x08002222,7,8,9,10,0,0x08001111};
        frame[0]=(u32)(uintptr_t)(frame+6);
        ucontext_t context;
        siginfo_t info;
        char text[2048];
        memset(&context,0,sizeof context);
        memset(&info,0,sizeof info);
        info.si_code=1;
        info.si_addr=(void *)(uintptr_t)0x10;
        context.uc_mcontext.gregs[REG_EIP]=0x0812f313;
        context.uc_mcontext.gregs[REG_ESP]=(greg_t)(uintptr_t)frame;
        context.uc_mcontext.gregs[REG_EBP]=(greg_t)(uintptr_t)frame;
        context.uc_mcontext.gregs[REG_ESI]=0x08124630;
        context.uc_mcontext.gregs[REG_ERR]=6;
        CHECK(n64c_memory_fault_json(text,sizeof text,SIGSEGV,&info,&context,4242)>0);
        CHECK(strstr(text,"\"si_addr\":\"0x00000010\"") && strstr(text,"\"access\":\"write\"") && strstr(text,"\"tid\":4242"));
        CHECK(strstr(text,"\"eip\":\"0x0812f313\"") && strstr(text,"\"esi\":\"0x08124630\""));
        CHECK(strstr(text,"\"args\":[\"0x00000007\",\"0x00000008\",\"0x00000009\",\"0x0000000a\"]"));
        CHECK(strstr(text,"\"frames\":[\"0x08002222\",\"0x08001111\"]"));
        context.uc_mcontext.gregs[REG_ERR]=4;
        context.uc_mcontext.gregs[REG_EBP]=8; /* an unreadable frame pointer: no args, no frames, no second fault */
        CHECK(n64c_memory_fault_json(text,sizeof text,SIGSEGV,&info,&context,1)>0 && strstr(text,"\"access\":\"read\""));
        CHECK(strstr(text,"\"args\":[]") && strstr(text,"\"frames\":[]"));
        CHECK(n64c_memory_fault_json(text,40,SIGSEGV,&info,&context,1)==0); /* too small: refused, not truncated */
#endif
    }
    child_failure(0,78);
    child_failure(1,SIGSEGV);
    child_failure(3,78); /* a TLB miss is a named boot stop */
    child_failure(4,SIGSEGV); /* a host fault stays a crash */
    child_failure(5,78); /* a call into guest memory is a named boot stop (code-pointer-<address>) */
    child_failure(6,78);
    child_failure(7,SIGSEGV);
    n64c_shutdown();
    CHECK(n64c_memory_ram(0,1)==NULL);
    struct sigaction action;
    CHECK(sigaction(SIGSEGV,NULL,&action)==0 && action.sa_handler==SIG_DFL);
    n64c_init(&console);
    CHECK(n64c_memory_open(&config));
    CHECK(*(u32 *)n64c_memory_ram(0x100,4)==0);
    n64c_shutdown();
    chained_crash_handler(&console,&config,0);
    chained_crash_handler(&console,&config,1);
    CHECK(remove(path)==0);
    printf("native memory: %d checks; aliases, typed PI, signal context, PI/VI/AI/SI, lifecycle\n",checks);
    return 0;
}
#else
int main(void)
{
    N64cMemoryConfig config={0x800000,4096,48681812};
#ifdef N64C_HOST_ARENA
    /* x86_64 and AArch64 open the checked RDRAM arena (tests/test_memory64.c covers it); it has no register pages */
    CHECK(n64c_memory_open(&config) && n64c_memory_ram_size()==0x800000);
    n64c_memory_close();
    CHECK(n64c_memory_ram_size()==0);
    puts("native memory: 64-bit host opens the checked arena");
#else
    CHECK(!n64c_memory_open(&config));
    puts("native memory: unsupported host refuses");
#endif
    return 0;
}
#endif
