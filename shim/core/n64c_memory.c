/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Address facts: https://n64.readthedocs.io/#memory-map
 * Native adapter (Linux/i386 and Windows/i386, through the host seam os/n64c_host.h): a protected register page lets
 * the CPU execute one native access to a protected register page faults; the handler decodes that one native mov, and the component call
 * runs on a separate TLS stack after the fault handler returned, with the result written into the saved context. A resume
 * restores it past the instruction. No single-step (so the same under a debugger), guest CPU, ptrace or callbacks
 * in signal context. The decoder knows only the 32-bit mov forms; any other access stops by name. */
#include "../../code/debug/native_probe.h"
#include "n64c_memory.h"
#include "../../code/assets/asset_handle.h"
#include "n64c_internal.h"
#include "n64c_mmio.h"
#include "../../code/debug/native_diag.h"
#include "../os/n64c_host.h"
#include <stdio.h>
#include <stdlib.h>

/* The ARM word of an A32 single data transfer (LDR/STR, word): what the CPU executed when it faulted on a register
 * page. Pure, so the decoder runs in the host test. Refused (0): other encodings (halfword, byte, doubleword,
 * multiple, VFP, Thumb), condition 1111, a base or transfer register that is the PC. */
int n64c_memory_decode_arm(u32 insn,N64cArmTransfer *out)
{
    if (((insn>>26)&3u)!=1u || (insn>>28)==0xFu) return 0;       /* load/store word or byte, not the NV space */
    const unsigned I=(insn>>25)&1u,P=(insn>>24)&1u,U=(insn>>23)&1u,B=(insn>>22)&1u,W=(insn>>21)&1u,L=(insn>>20)&1u;
    const unsigned rn=(insn>>16)&15u,rt=(insn>>12)&15u;
    if (B || rn==15u || rt==15u) return 0;
    out->load=(int)L;
    out->rt=rt;
    out->rn=rn;
    out->up=(int)U;
    out->pre=(int)P;
    out->writeback=(int)(!P || W);
    out->register_offset=(int)I;
    out->immediate=insn&0xFFFu;
    out->rm=insn&15u;
    out->shift_type=(insn>>5)&3u;
    out->shift_amount=(insn>>7)&31u;
    if (I && (out->rm==15u || (insn&0x10u))) return 0;            /* register-shifted register forms do not exist here */
    if (!P && W) return 0;                                       /* LDRT/STRT: unprivileged transfer */
    if (out->writeback && (rn==rt)) return 0;                    /* unpredictable */
    return 1;
}
/* The offset the instruction added to (or subtracted from) the base: an immediate, or Rm shifted by an immediate. */
u32 n64c_memory_arm_offset(const N64cArmTransfer *t,const u32 regs[16])
{
    if (!t->register_offset) return t->immediate;
    u32 v=regs[t->rm];
    const unsigned n=t->shift_amount;
    switch (t->shift_type) {
    case 0: return v<<n;                                          /* LSL */
    case 1: return n ? v>>n : 0;                                  /* LSR #32 is 0 */
    case 2: return n ? (u32)((int32_t)v>>n) : (u32)((int32_t)v>>31); /* ASR #32 is the sign */
    default: return n ? (v>>n)|(v<<(32-n)) : v;                   /* ROR (RRX with carry is never emitted for MMIO) */
    }
}
/* A64 32-bit word load/store (LDR/STR/LDUR/STUR Wt, [Xn, ...]): size=10, V=0, opc in {0 (STR), 1 (LDR)}. */
int n64c_memory_decode_arm64(u32 insn,N64cArm64Transfer *out)
{
    if ((insn&0xFE000000u)!=0xB8000000u) return 0;
    const unsigned opc=(insn>>22)&3u;
    if (opc>1u) return 0;
    out->load=(int)opc;
    out->rt=insn&31u;
    out->rn=(insn>>5)&31u;
    out->writeback=0;
    out->imm=0;
    if ((insn&0xFF000000u)==0xB9000000u) return 1;               /* unsigned immediate offset */
    if (insn&(1u<<21)) return ((insn&0x00000C00u)==0x00000800u); /* register offset */
    const unsigned mode=(insn>>10)&3u;
    if (mode==0u) return 1;                                      /* unscaled LDUR/STUR */
    if (mode==2u) return 0;                                      /* unprivileged LDTR/STTR */
    out->writeback=1;                                            /* post-index (1) or pre-index (3) */
    out->imm=((int32_t)((insn>>12)&0x1FFu)<<23)>>23;
    if (out->rn==31u || (out->load && out->rn==out->rt)) return 0;
    return 1;
}
#ifdef N64C_HOST_NATIVE
#include <errno.h>
#include <signal.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

enum { PAGE_BYTES=4096, MAX_MAPS=12, TLB_ENTRIES=32 };
static const u32 devices[]={0x04400000,0x04500000,0x04600000,0x04800000};
typedef struct { void *base; size_t bytes; } Mapping;
static Mapping maps[MAX_MAPS];
static unsigned map_count;
static u32 ram_size;
static int store_open;                 /* the backing store behind every window, kept for TLB mappings */
typedef struct { void *base; size_t bytes; u32 physical; } TlbMapping;
static TlbMapping tlb[TLB_ENTRIES][2];
static _Thread_local struct {
    N64cHostContext saved;
    u32 physical, value;
    unsigned length, reg;
    int stage, write, error;
    unsigned char stack[65536]; /* its top is aligned by hand (redirect): thread-local storage promises no more than 4 */
} transaction;

static _Noreturn void fault_stop_at(int line)
{
    static const char message[]="n64compat: invalid MMIO fault\n";
#ifdef _WIN32
    char where[48];
    const int n=snprintf(where,sizeof where,"n64compat: fault stop at n64c_memory.c:%d\n",line);
    if (n>0) {
        if (write(STDERR_FILENO,where,(size_t)n)<0) {}
    }
#else
    (void)line;
#endif
    if (write(STDERR_FILENO,message,sizeof message-1)<0) {}
    _Exit(78);
}
#define fault_stop() fault_stop_at(__LINE__)
/* A miss waits here from the host fault until its guest thread is restarted, one slot per stopped thread: a thread the
 * guest never restarts holds its slot to exit, and a second thread's miss meanwhile does not displace it. */
typedef struct { u32 address; int write; uintptr_t pc; int open; } UnservedMiss;
enum { MAX_UNSERVED=32 };
static UnservedMiss unserved[MAX_UNSERVED];
static int tlb_mapped(u32 address)
{
    for (unsigned i=0;i<TLB_ENTRIES;i++)
        for (unsigned j=0;j<2;j++) {
            const TlbMapping *page=&tlb[i][j];
            uintptr_t base=(uintptr_t)page->base;
            if (page->base && address>=base && address-base<page->bytes) return 1;
        }
    return 0;
}
int n64c_memory_miss_line(char *out,size_t cap,u32 address,int write,uintptr_t pc)
{
    /* unsigned long is 4 bytes on LLP64: the pc is printed at its own width on every host */
    return snprintf(out,cap,"n64c-fault: TLB-miss-%08x %s at host pc %#llx",(unsigned)address,write ? "store" : "load",
                    (unsigned long long)pc);
}
static void report_miss(UnservedMiss *miss)
{
    if (!miss->open) return;
    char line[96];
    n64c_memory_miss_line(line,sizeof line,miss->address,miss->write,miss->pc);
    fprintf(stderr,"%s\n",line);
    fflush(stderr);
    miss->open=0;
}
static void report_unserved(void)
{
    for (unsigned i=0;i<MAX_UNSERVED;i++) report_miss(&unserved[i]);
}
static UnservedMiss *open_miss(u32 address,int write,uintptr_t pc)
{
    UnservedMiss *slot=NULL;
    for (unsigned i=0;i<MAX_UNSERVED && !slot;i++) if (!unserved[i].open) slot=&unserved[i];
    UnservedMiss miss={address,write,pc,1};
    if (!slot) { report_miss(&miss); return NULL; } /* more stopped threads than slots: logged now, never silent */
    *slot=miss;
    return slot;
}
/* Not instrumented: it runs on the transaction stack and never returns (n64c_host_resume's signal return resumes the
 * guest instruction), so a hooked entry would leave a frame on the thread's logical stack at every device access. */
static _Noreturn __attribute__((no_instrument_function)) void dispatch(void);

static void redirect(void *context)
{
    uintptr_t top=(uintptr_t)(transaction.stack+sizeof transaction.stack);
    top=(top & ~(uintptr_t)15)-sizeof(uintptr_t);
    *(uintptr_t *)top=0; /* dispatch never returns */
    n64c_host_redirect(context,top,(void (*)(void))dispatch);
}
static int device_page(uintptr_t address,u32 *physical)
{
    if (address<0x80000000u || address>=0xC0000000u) return 0;
    *physical=(u32)address & 0x1FFFFFFFu;
    for (unsigned i=0;i<sizeof devices/sizeof devices[0];i++)
        if (*physical>=devices[i] && *physical<devices[i]+PAGE_BYTES) return 1;
    return 0;
}
/* A guest KUSEG address the guest maps through the TLB (osMapTLB): below the host image, where the host itself
 * maps nothing, and above the lowest 64 KiB that the host never maps (Linux vm.mmap_min_addr, the Windows null
 * region), so a null-pointer access stays a host fault. */
static int guest_virtual(uintptr_t address)
{
    return ram_size && address>=0x10000u && address<n64c_host_image_start();
}
/* Every named stop ends the same way: under a debugger through the stop function it breaks on, so the stop is
 * held with its stacks; otherwise the line is written and the process exits 78. `line` is "boot-missing: S\n". */
static _Noreturn void named_stop(const char *line,size_t length)
{
    if (NATIVE_LINKED(n64c_boot_missing) && n64c_host_traced()) {
        char subject[64];
        size_t start=sizeof "boot-missing: "-1,n=length-start-1;
        if (n>=sizeof subject) n=sizeof subject-1;
        memcpy(subject,line+start,n);
        subject[n]=0;
        n64c_boot_missing(subject); /* prints the line itself; the process ends there */
    }
    if (write(STDERR_FILENO,line,length)<0) {}
    _Exit(78);
}
/* A guest access to a virtual page no TLB entry maps when nothing services it (off a guest thread, or no
 * OS_EVENT_FAULT queue): the boot stops here by name instead of crashing. */
static _Noreturn void tlb_miss_stop(u32 address)
{
    char line[]="boot-missing: TLB-miss-00000000\n";
    static const char hex[]="0123456789abcdef";
    for (int i=0;i<8;i++) line[sizeof line-3-i]=hex[(address>>(4*i))&15u];
    named_stop(line,sizeof line-1);
}
/* The CPU jumped to a guest address: a call through a code pointer the data holds as the original's raw value
 * (KSEG0 0x80xxxxxx or a KUSEG alias), which is no native function. Native code never runs from guest memory, so
 * the boot stops by name instead of the fault reaching the guest's own fault service. */
static _Noreturn void code_pointer_stop(u32 address)
{
    char line[]="boot-missing: code-pointer-00000000\n";
    static const char hex[]="0123456789abcdef";
    for (int i=0;i<8;i++) line[sizeof line-3-i]=hex[(address>>(4*i))&15u];
    named_stop(line,sizeof line-1);
}
static int guest_code_fetch(const N64cHostFault *fault)
{
    if (fault->pc!=fault->address || !ram_size) return 0;
    return guest_virtual(fault->address) || (fault->address>=0x80000000u && fault->address<0xC0000000u);
}
/* Decode the one native mov that faulted on a register page: 8B/89 mov r32,r/m32 and r/m32,r32, C7 /0 mov
 * r/m32,imm32, A1/A3 mov eax,moffs32 and moffs32,eax. The address is the fault's, so only the length, the direction
 * and the register are read; anything else (prefixes, byte or 16-bit access, read-modify-write) is refused. */
int n64c_memory_decode_mov(const unsigned char *code,unsigned *length,unsigned *reg,unsigned *write,u32 *immediate)
{
    unsigned n=0;
    unsigned rex=0,addr32=0;
#if defined(__x86_64__)
    if (code[n]==0x67) { addr32=1; n++; }
    if ((code[n]&0xF0u)==0x40u) { rex=code[n++]; if (rex&8u) return 0; }
#else
    (void)rex; (void)addr32;
#endif
    const unsigned char op=code[n++];
    *immediate=0;
    if (op==0xA1 || op==0xA3) {
#if defined(__x86_64__)
        *length=n+(addr32 ? 4u : 8u);
#else
        *length=n+4u;
#endif
        *reg=0; *write=op==0xA3;
        return 1;
    }
    if (op!=0x8B && op!=0x89 && op!=0xC7) return 0;
    const unsigned char modrm=code[n++];
    const unsigned mod=modrm>>6,rm=modrm&7;
    if (mod==3) return 0;
    if (rm==4) {
        const unsigned char sib=code[n++];
        if (mod==0 && (sib&7)==5) n+=4;
    } else if (mod==0 && rm==5) n+=4;
    if (mod==1) n+=1;
    else if (mod==2) n+=4;
    *reg=((modrm>>3)&7u)|((rex&4u) ? 8u : 0u);
    *write=op!=0x8B;
    if (op==0xC7) {
        if (((modrm>>3)&7u)!=0) return 0;
        memcpy(immediate,code+n,4);
        n+=4;
    }
    *length=n;
    return 1;
}
#if defined(__arm__)
/* The decoded ARM transfer of the faulting instruction, kept for mmio_finish. */
static _Thread_local N64cArmTransfer arm_transfer;
static int decode_mov(const N64cHostFault *fault,unsigned *length,unsigned *reg,unsigned *write,u32 *value)
{
    N64cArmTransfer t;
    if (!n64c_memory_decode_arm(*(const u32 *)fault->pc,&t)) return 0; /* the decoded instruction says whether it stores */
    arm_transfer=t;
    *length=4;
    *reg=t.rt;
    *write=(unsigned)!t.load;
    if (*write) *value=n64c_host_reg(fault->context,t.rt);
    return 1;
}
#elif defined(__aarch64__)
static _Thread_local N64cArm64Transfer arm64_transfer;
static int decode_mov(const N64cHostFault *fault,unsigned *length,unsigned *reg,unsigned *write,u32 *value)
{
    N64cArm64Transfer t;
    if (!n64c_memory_decode_arm64(*(const u32 *)fault->pc,&t)) return 0;
    arm64_transfer=t;
    *length=4;
    *reg=t.rt;
    *write=(unsigned)!t.load;
    if (*write) *value=n64c_host_reg(fault->context,t.rt);
    return 1;
}
#else
static int decode_mov(const N64cHostFault *fault,unsigned *length,unsigned *reg,unsigned *write,u32 *value)
{
    const unsigned char *code=(const unsigned char *)fault->pc;
    u32 immediate;
    if (!n64c_memory_decode_mov(code,length,reg,write,&immediate) || (int)*write!=fault->write) return 0;
    unsigned off=0;
#if defined(__x86_64__)
    if (code[off]==0x67) off++;
    if ((code[off]&0xF0u)==0x40u) off++;
#endif
    if (*write) *value=code[off]==0xC7 ? immediate : n64c_host_reg(fault->context,*reg);
    return 1;
}
#endif
static _Noreturn void mmio_decode_stop(const N64cHostFault *fault)
{
    const unsigned char *code=(const unsigned char *)fault->pc;
    static const char hex[]="0123456789abcdef";
    char line[]="boot-missing: MMIO-instruction 000000000000\n";
    for (int i=0;i<6;i++) {
        line[sizeof line-14+2*i]=hex[code[i]>>4];
        line[sizeof line-13+2*i]=hex[code[i]&15];
    }
    named_stop(line,sizeof line-1);
}
/* The component call is done: a read lands in the register, and the saved context moves past the instruction. */
static void mmio_finish(u32 value)
{
#if defined(__arm__)
    const N64cArmTransfer *t=&arm_transfer;
    if (t->writeback) { /* pre-indexed with writeback: the base becomes the address; post-indexed: the offset is added */
        u32 snapshot[16];
        for (unsigned i=0;i<16;i++) snapshot[i]=n64c_host_reg(&transaction.saved,i);
        const u32 offset=n64c_memory_arm_offset(t,snapshot);
        const u32 base=snapshot[t->rn];
        n64c_host_set_reg(&transaction.saved,t->rn,t->up ? base+offset : base-offset);
    }
    if (!transaction.write) n64c_host_set_reg(&transaction.saved,t->rt,value);
#elif defined(__aarch64__)
    const N64cArm64Transfer *t=&arm64_transfer;
    if (t->writeback && t->rn<31u) {
        const u32 base=n64c_host_reg(&transaction.saved,t->rn);
        n64c_host_set_reg(&transaction.saved,t->rn,(u32)(base+(u32)t->imm));
    }
    if (!transaction.write && t->rt<31u) n64c_host_set_reg(&transaction.saved,t->rt,value);
#else
    if (!transaction.write) {
        n64c_host_set_reg(&transaction.saved,transaction.reg,value);
    }
#endif
    n64c_host_set_pc(&transaction.saved,n64c_host_pc(&transaction.saved)+transaction.length);
}
/* A debugger holds the process (the tile runs under gdb). It stops on every signal the handlers below take
 * on purpose, so the supervisor passes SIGSEGV and SIGUSR2 through; a genuine host fault then dies in
 * the default action with no stop. Traced runs name that fault at the stop function instead. */
int n64c_memory_tracer_in_status(const char *text)
{
    return n64c_host_tracer_in_status(text);
}
/* The module's part of a fault: the OS backend calls this first and chains to the OS default when it returns 0. */
int n64c_memory_on_fault(const N64cHostFault *fault)
{
    void *context=fault->context;
    if (guest_code_fetch(fault)) {
        n64c_host_describe("code-pointer call from",fault,1);
        if (native_diag_code_pointer && native_diag_code_pointer((u32)fault->address,context)) return 1;
        code_pointer_stop((u32)fault->address);
    }
    u32 physical;
    if (transaction.stage==0 && device_page(fault->address,&physical)) {
        unsigned length,reg,write;
        u32 value=0;
        if ((physical & 3u) || !decode_mov(fault,&length,&reg,&write,&value)) mmio_decode_stop(fault);
        transaction.error=errno;
        transaction.physical=physical;
        transaction.write=(int)write;
        transaction.length=length;
        transaction.reg=reg;
        transaction.value=value;
        n64c_host_ctx_copy(&transaction.saved,context);
        transaction.stage=5;
        redirect(context);
        return 1;
    }
    if (transaction.stage==0 && guest_virtual(fault->address)) {
        if (!n64c_sched_on_guest()) {
            if (n64c_diag_fault &&
                n64c_diag_fault(SIGSEGV,fault->info,context)) return 1;
            n64c_host_describe("host thread TLB-miss at",fault,0); /* a host thread, not a guest thread */
            tlb_miss_stop((u32)fault->address);
        }
        transaction.error=errno;
        transaction.physical=(u32)fault->address; /* the guest virtual address (badvaddr) */
        transaction.write=fault->write;
        n64c_host_ctx_copy(&transaction.saved,context);
        transaction.stage=6;
        redirect(context);
        return 1;
    }
    /* Run-on (the walk's diagnostic boot) records a host fault and returns from the faulting original function. */
    if (transaction.stage==0 && n64c_diag_fault && n64c_diag_fault(SIGSEGV,fault->info,context)) return 1;
    return 0;
}
int n64c_memory_on_resume(void *context)
{
    if (transaction.stage!=3) return 0;
    n64c_host_ctx_copy(context,&transaction.saved);
    transaction.stage=0;
    errno=transaction.error;
    return 1;
}
static _Noreturn __attribute__((no_instrument_function)) void dispatch(void)
{
    int ok;
    if (transaction.stage==5) {
        u32 value=transaction.value;
        ok=transaction.write ? n64c_mmio_write(transaction.physical,value) : n64c_mmio_read(transaction.physical,&value);
        if (ok) {
            mmio_finish(value);
            transaction.stage=3;
        }
    } else if (transaction.stage==6) {
        /* TLB miss: MIPS exception code TLBL (2) for a load, TLBS (3) for a store, in Cause bits 2..6. The guest's
         * fault service maps the page (osMapTLB) and restarts the thread; the access then runs again. A pager
         * does this on purpose (the audio control bank is demand-paged at 0x00800000), so a miss the guest maps
         * is silent. One the guest restarts without mapping, or never restarts (its crash path for a wild
         * pointer), is logged with the host instruction that took it, so it names its code in the boot log. */
        const u32 address=transaction.physical;
        const int write=transaction.write;
        const uintptr_t pc=n64c_host_pc(&transaction.saved);
        UnservedMiss *miss=open_miss(address,write,pc);
        if (!n64c_sched_fault((write ? 3u : 2u)<<2,address)) {
            /* Run-on: the saved context returns from the faulting original function instead. */
            if (miss) report_miss(miss);
            if (!n64c_host_diag_tlb_miss(address,&transaction.saved))
                tlb_miss_stop(address);
        } else if (miss) {
            if (!tlb_mapped(address)) report_miss(miss);
            miss->open=0;
        }
        transaction.stage=3;
        ok=1;
    } else ok=0;
    if (!ok) {
        char subject[32];
        snprintf(subject,sizeof subject,"MMIO-%08x",transaction.physical);
        if (!native_diag_stop || !native_diag_stop(subject,transaction.stage==5)) {
            fprintf(stderr,"boot-missing: %s\n",subject);
            fflush(stderr);
            _Exit(78);
        }
        /* Run-on: a register read the model refuses reads 0, a refused write is dropped. */
        if (transaction.stage==5) {
            mmio_finish(0);
            transaction.stage=3;
        } else fault_stop();
    }
    n64c_host_resume(); /* the resume restores the saved context: the original native instruction is past */
}
static int map_at(u32 address,size_t bytes,int protection,size_t offset)
{
    if (map_count>=MAX_MAPS) return 0;
    void *result=n64c_host_map((uintptr_t)address,bytes,offset,protection);
    if (!result) { /* a named stop: what stands on the window is the one thing the player or a port author needs to know */
        char conflict[256];
        (void)n64c_host_map_conflict((uintptr_t)address,bytes,conflict,sizeof conflict);
        fprintf(stderr,"n64c: the guest window 0x%08x, %zu bytes, cannot be mapped: %s\n",address,bytes,conflict);
        return 0;
    }
    maps[map_count++]=(Mapping){result,bytes};
    return 1;
}
static int map_pair(u32 physical,size_t bytes,int protection,size_t offset)
{
    return map_at(0x80000000u+physical,bytes,protection,offset) &&
           map_at(0xA0000000u+physical,bytes,protection,offset);
}
void osUnmapTLB(s32 index)
{
    NATIVE_TLB_PROBE(0,(int)index,0,NULL,0,0);
    if (index<0 || index>=TLB_ENTRIES) {
        fprintf(stderr,"n64c: osUnmapTLB index %d outside the native TLB model\n",(int)index);
        fault_stop();
    }
    for (unsigned j=0;j<2;j++) {
        TlbMapping *page=&tlb[index][j];
        if (page->base && n64c_host_tlb_unmap(page->base,page->bytes)!=0) fault_stop();
        *page=(TlbMapping){0};
    }
}
void osUnmapTLBAll(void)
{
    for (s32 i=0;i<TLB_ENTRIES;i++) osUnmapTLB(i);
}
void osMapTLB(s32 index,u32 pm,void *vaddr,u32 evenpaddr,u32 oddpaddr,s32 asid)
{
    (void)asid;
    NATIVE_TLB_PROBE(1,(int)index,(unsigned)pm,vaddr,(unsigned)evenpaddr,(unsigned)oddpaddr);
    const size_t page=(((size_t)pm|0x1FFFu)+1u)/2u;
    if (index<0 || index>=TLB_ENTRIES || !store_open || (uintptr_t)vaddr%(2*page)) {
        fprintf(stderr,"n64c: osMapTLB index %d vaddr %p outside the native TLB model\n",(int)index,vaddr);
        fault_stop();
    }
    osUnmapTLB(index);
    const u32 pages[2]={evenpaddr,oddpaddr};
    for (unsigned j=0;j<2;j++) {
        if (pages[j]==0xFFFFFFFFu) continue;
        const u32 physical=pages[j]&0x1FFFFFFFu;
        void *target=(char *)vaddr+j*page;
        int failed=physical%PAGE_BYTES || physical>ram_size || page>ram_size-physical ||
            n64c_host_tlb_map(target,page,physical)!=0;
        if (failed) {
            fprintf(stderr,"n64c: osMapTLB page 0x%08x -> %p not mappable\n",physical,target);
            fault_stop();
        }
        tlb[index][j]=(TlbMapping){target,page,physical};
    }
}
void n64c_memory_close(void)
{
    osUnmapTLBAll();
    if (store_open) { n64c_host_store_close();store_open=0; }
    n64c_host_fault_uninstall();
    while (map_count) {
        --map_count;
        n64c_host_unmap(maps[map_count].base,maps[map_count].bytes);
    }
    ram_size=0;
    transaction.stage=0;
}
void n64c_memory_thread_arm(void)
{
    /* Touch thread-local fault storage outside signal context so emulated TLS never allocates inside SIGSEGV. */
    volatile int *stage=&transaction.stage;
    *stage=0;
#if defined(__arm__)
    volatile int *arm_load=&arm_transfer.load;
    *arm_load=0;
#elif defined(__aarch64__)
    volatile int *arm64_load=&arm64_transfer.load;
    *arm64_load=0;
#endif
}
int n64c_memory_open(const N64cMemoryConfig *config)
{
    if (!config || map_count || (config->rdram_bytes!=0x400000u &&
        config->rdram_bytes!=0x800000u) || !config->rom_bytes ||
        config->rom_bytes>0x0FC00000u || !config->video_clock_hz ||
        n64c_host_page_size()!=PAGE_BYTES) return 0;
    const size_t granule=n64c_host_granule();
    size_t cart_bytes=((size_t)config->rom_bytes+granule-1u)&~(granule-1u);
    size_t total=(size_t)config->rdram_bytes+cart_bytes+sizeof devices/sizeof devices[0]*granule;
    if (!n64c_host_fault_install()) return 0;
    if (!n64c_host_store_create(total)) { n64c_host_fault_uninstall();return 0; }
    store_open=1;
    int ok=map_pair(0,config->rdram_bytes,N64C_PROT_RW,0) &&
        map_pair(0x10000000u,cart_bytes,N64C_PROT_RW,(size_t)config->rdram_bytes);
    if (ok) {
        ok=n64c_pi_seed_window((void *)(uintptr_t)0x90000000u,config->rom_bytes)==0;
        ok=ok && n64c_host_protect((void *)(uintptr_t)0x90000000u,cart_bytes,N64C_PROT_READ)==0 &&
            n64c_host_protect((void *)(uintptr_t)0xB0000000u,cart_bytes,N64C_PROT_READ)==0;
    }
    for (unsigned i=0;ok && i<sizeof devices/sizeof devices[0];i++)
        ok=map_pair(devices[i],granule,N64C_PROT_NONE,(size_t)config->rdram_bytes+cart_bytes+i*granule);
    if (!ok) { n64c_memory_close(); return 0; }
    ram_size=config->rdram_bytes;
    n64c_mmio_reset(config->video_clock_hz);
    static int exit_hook;
    if (!exit_hook) exit_hook=atexit(report_unserved)==0; /* a thread the guest never restarts: its miss is named at exit */
    n64c_memory_thread_arm();
    return 1;
}
void *n64c_memory_ram(u32 physical,u32 bytes)
{
    if (physical>ram_size || bytes>ram_size-physical || !ram_size) return NULL;
    return (void *)(uintptr_t)(0x80000000u+physical);
}
u32 n64c_memory_ram_size(void) { return ram_size; }
u32 n64c_probe_tlb(const void *pointer)
{
    uintptr_t value=(uintptr_t)pointer;
    for (unsigned i=0;i<TLB_ENTRIES;i++)
        for (unsigned j=0;j<2;j++) {
            const TlbMapping *page=&tlb[i][j];
            uintptr_t base=(uintptr_t)page->base;
            if (page->base && value>=base && value-base<page->bytes)
                return page->physical+(u32)(value-base);
        }
    return UINT32_MAX;
}
u32 n64c_memory_physical(const void *pointer)
{
    uintptr_t value=(uintptr_t)pointer;
    if ((value>=0x80000000u && value<0x80000000u+ram_size) ||
        (value>=0xA0000000u && value<0xA0000000u+ram_size)) return (u32)value&0x1FFFFFFFu;
    u32 physical=n64c_probe_tlb(pointer);
    if (physical!=UINT32_MAX) return physical;
    /* A guest virtual address is the pointer itself, so a pointer that fits a word is its own answer. A host pointer past
     * 32 bits is no guest address: cutting it down would alias an unrelated one. */
    return (uintptr_t)(u32)value==value ? (u32)value : N64C_PHYSICAL_NONE;
}
#else
#ifdef N64C_HOST_ARENA
/* The 64-bit backend (x86_64, AArch64; LP64 and LLP64): guest RDRAM is one zeroed block of 4 or 8 MiB, page aligned, the
 * physical offset 0 at its start. A guest address, a physical address and a host pointer are three different things here,
 * and each crosses only through n64c_guest_physical, n64c_memory_ram and the conversions below. Nothing is mapped at a
 * fixed address, so there are no device pages, no fault handlers and no guest TLB: a device register is reached through the
 * component calls, never a host fault. */
#include <stdlib.h>
enum { ARENA_ALIGN=4096 };
static unsigned char *arena_block;     /* the allocation, kept to free it */
static unsigned char *arena_ram;       /* its first aligned byte: physical 0 */
static u32 arena_size;
int n64c_memory_open(const N64cMemoryConfig *config)
{
    if (!config || arena_size || (config->rdram_bytes!=0x400000u && config->rdram_bytes!=0x800000u) ||
        !config->rom_bytes || config->rom_bytes>0x0FC00000u || !config->video_clock_hz) return 0;
    arena_block=calloc(1,(size_t)config->rdram_bytes+ARENA_ALIGN);
    if (!arena_block) return 0;
    arena_ram=(unsigned char *)(((uintptr_t)arena_block+ARENA_ALIGN-1u)&~(uintptr_t)(ARENA_ALIGN-1u));
    arena_size=config->rdram_bytes;
    n64c_mmio_reset(config->video_clock_hz);
    return 1;
}
void n64c_memory_close(void)
{
    free(arena_block);
    arena_block=arena_ram=NULL;
    arena_size=0;
}
void *n64c_memory_ram(u32 physical,u32 bytes)
{
    if (!arena_size || physical>arena_size || bytes>arena_size-physical) return NULL;
    return arena_ram+physical;
}
u32 n64c_memory_ram_size(void) { return arena_size; }
/* The physical offset of a host pointer into the arena: 0 for NULL (no buffer), N64C_PHYSICAL_NONE for any pointer
 * outside it. A host address is never cut down to a word. */
u32 n64c_memory_physical(const void *pointer)
{
    if (!pointer) return 0;
    const uintptr_t at=(uintptr_t)pointer,origin=(uintptr_t)arena_ram;
    if (!arena_size || at<origin || at-origin>=arena_size) return N64C_PHYSICAL_NONE;
    return (u32)(at-origin);
}
#else
int n64c_memory_open(const N64cMemoryConfig *config) { (void)config; return 0; }
void n64c_memory_close(void) {}
void *n64c_memory_ram(u32 physical,u32 bytes) { (void)physical; (void)bytes; return NULL; }
u32 n64c_memory_ram_size(void) { return 0; }
u32 n64c_memory_physical(const void *pointer) { return (u32)(uintptr_t)pointer; }
#endif
u32 n64c_probe_tlb(const void *pointer) { (void)pointer; return UINT32_MAX; }
void osUnmapTLB(s32 index) { (void)index; }
void osUnmapTLBAll(void) {}
void osMapTLB(s32 index,u32 pm,void *vaddr,u32 evenpaddr,u32 oddpaddr,s32 asid)
{
    (void)index;(void)pm;(void)vaddr;(void)evenpaddr;(void)oddpaddr;(void)asid;
}
void n64c_memory_thread_arm(void) {}
#endif

/* ---- the guest address domain (every backend) ---- */
int n64c_guest_physical(u32 guest,u32 *physical)
{
    if (guest<N64C_GUEST_KSEG0 || guest>=N64C_GUEST_KSEG_END) return 0;
    *physical=guest&N64C_GUEST_PHYSICAL_MASK;
    return 1;
}
void *n64c_guest_to_host(u32 guest,u32 bytes)
{
    u32 physical;
    return n64c_guest_physical(guest,&physical) ? n64c_memory_ram(physical,bytes) : NULL;
}
int n64c_host_to_guest(const void *host,u32 bytes,u32 *guest)
{
    const u32 size=n64c_memory_ram_size();
    const void *base=size ? n64c_memory_ram(0,size) : NULL;
    if (!host || !guest || !base) return 0;
    const uintptr_t at=(uintptr_t)host,origin=(uintptr_t)base;
    if (at<origin || at-origin>size || bytes>size-(u32)(at-origin)) return 0;
    *guest=N64C_GUEST_KSEG0+(u32)(at-origin);
    return 1;
}
_Noreturn void n64c_memory_stop(const char *subject)
{
    if (NATIVE_LINKED(n64c_boot_missing) && n64c_host_traced()) n64c_boot_missing(subject); /* prints the line itself; the process ends there */
    fprintf(stderr,"boot-missing: %s\n",subject);
    fflush(stderr);
    _Exit(78);
}
size_t n64c_memory_region(const void *host,N64cRegion *region)
{
    *region=N64C_REGION_NONE;
    const u32 size=n64c_memory_ram_size();
    u32 guest;
    if (!host || !size) return 0;
    if (n64c_host_to_guest(host,1,&guest)) {
        *region=N64C_REGION_RDRAM;
        return size-(guest-N64C_GUEST_KSEG0);
    }
#ifdef N64C_HOST_NATIVE /* only the native host maps guest virtual pages; a sanitizer build has no window */
    if (guest_virtual((uintptr_t)host)) {
        *region=N64C_REGION_WINDOW;
        return (size_t)(n64c_host_image_start()-(uintptr_t)host);
    }
#endif
    return 0;
}
#if __SIZEOF_POINTER__ != 4
#define N64C_PIN_TAG 0xCE000000u
#define N64C_PIN_MASK 0x00FFFFFFu
enum { N64C_PIN_CAP = 2048 };
static void *pin_slots[N64C_PIN_CAP];
u32 guest_pin(void *host)
{
    if (!host) return 0;
    u32 word;
    if (n64c_host_to_guest(host,0,&word)) return word;
    for (u32 i=0;i<N64C_PIN_CAP;i++)
        if (pin_slots[i]==host) return N64C_PIN_TAG|(i+1u);
    for (u32 i=0;i<N64C_PIN_CAP;i++)
        if (!pin_slots[i]) { pin_slots[i]=host; return N64C_PIN_TAG|(i+1u); }
    n64c_memory_stop("guest-pin-table-full"); /* a null word here would hand the game NULL for a live object */
}
void n64c_guest_unpin(u32 token)
{
    if ((token&~N64C_PIN_MASK)!=N64C_PIN_TAG) return;
    u32 idx=token&N64C_PIN_MASK;
    if (idx>=1u && idx<=N64C_PIN_CAP) pin_slots[idx-1u]=NULL;
}
void *guest_pointer(u32 word)
{
    if ((word&~N64C_PIN_MASK)==N64C_PIN_TAG) {
        u32 idx=word&N64C_PIN_MASK;
        return (idx>=1u && idx<=N64C_PIN_CAP) ? pin_slots[idx-1u] : NULL;
    }
    if (n64c_asset_handle_is_word(word)) return native_assets_resolve(word); /* a native asset section, NULL when stale */
    if (n64c_callback_is_token(word))
        return (void *)(uintptr_t)n64c_callback_resolve(word);
#ifdef N64C_HOST_NATIVE
    if (guest_virtual((uintptr_t)word) || n64c_host_in_guest_stack((uintptr_t)word))
        return (void *)(uintptr_t)word;
#endif
    return n64c_guest_to_host(word,0);
}
u32 n64c_guest_word(const void *host)
{
    u32 word;
    if (n64c_host_to_guest(host,0,&word)) return word;
#ifdef N64C_HOST_NATIVE
    if (guest_virtual((uintptr_t)host) || n64c_host_in_guest_stack((uintptr_t)host))
        return (u32)(uintptr_t)host;
    if (ram_size && (uintptr_t)host >= 0xA0000000u && (uintptr_t)host < 0xA0000000u + ram_size)
        return (u32)(uintptr_t)host;
#endif
    for (u32 i=0;host && i<N64C_PIN_CAP;i++)
        if (pin_slots[i]==host) return N64C_PIN_TAG|(i+1u);
    if (host) {
        u32 cb=n64c_callback_token((N64cCallbackFn)(uintptr_t)host);
        if (cb) return cb;
#ifdef N64C_HOST_NATIVE
        /* A function the game stores is named where it is stored (GUEST_SET_CB, n64c_callback_register) or bound in the boot
         * table. Taking a host code address for a callback by where it points is the guess this stop replaces. */
        if (n64c_host_in_code((uintptr_t)host)) n64c_memory_stop("callback-unregistered");
#endif
    }
    return 0;
}
/* ---- the layout of a record (OSSched, OSScTask, OSTask) ----
 * The game's records are the 32-bit guest layout and lie in guest memory. A record the shim builds itself (and a unit test's)
 * is the host layout and is tagged here when it is made. Untagged and outside guest memory is neither: named. */
enum { N64C_HOST_RECORD_CAP = 256 };
static const void *host_records[N64C_HOST_RECORD_CAP];
void n64c_host_record(const void *record)
{
    if (!record) return;
    int free_slot=-1;
    for (int i=0;i<N64C_HOST_RECORD_CAP;i++) {
        const void *held=__atomic_load_n(&host_records[i],__ATOMIC_ACQUIRE);
        if (held==record) return;
        if (!held && free_slot<0) free_slot=i;
    }
    if (free_slot<0) n64c_memory_stop("host-record-table-full");
    __atomic_store_n(&host_records[free_slot],record,__ATOMIC_RELEASE);
}
void n64c_host_record_release(const void *record)
{
    for (int i=0;record && i<N64C_HOST_RECORD_CAP;i++)
        if (__atomic_load_n(&host_records[i],__ATOMIC_ACQUIRE)==record) __atomic_store_n(&host_records[i],NULL,__ATOMIC_RELEASE);
}
int n64c_guest_memory_contains(const void *host)
{
    N64cRegion region;
    (void)n64c_memory_region(host,&region);
    if (region!=N64C_REGION_NONE) return 1;
#ifdef N64C_HOST_NATIVE
    if (n64c_host_in_guest_stack((uintptr_t)host)) return 1;
    if (ram_size && (uintptr_t)host>=0xA0000000u && (uintptr_t)host<0xA0000000u+ram_size) return 1;
#endif
    return 0;
}
int n64c_record_is_host(const void *record)
{
    if (!record) return 0;
    for (int i=0;i<N64C_HOST_RECORD_CAP;i++)
        if (__atomic_load_n(&host_records[i],__ATOMIC_ACQUIRE)==record) return 1;
    if (!n64c_guest_memory_contains(record)) n64c_memory_stop("record-layout-untagged");
    return 0;
}
#endif

/* ---- the typed callback map (every backend) ---- */
static const N64cCallbackEntry *callback_table;
static size_t callback_count;
#define N64C_DYN_CB_BIT 0x00800000u
#define N64C_DYN_CB_CAP 4096u
static N64cCallbackFn dyn_callbacks[N64C_DYN_CB_CAP];
static size_t dyn_callback_count;
int n64c_callback_install(const N64cCallbackEntry *table,size_t count)
{
    if (count>N64C_CALLBACK_MASK || (count && !table)) return 0;
    for (size_t i=0;i<count;i++)
        if (table[i].token!=(N64C_CALLBACK_TAG|(u32)(i+1)) || !table[i].function) return 0;
    callback_table=count ? table : NULL;
    callback_count=count;
    if (!count) dyn_callback_count=0;
    return 1;
}
int n64c_callback_is_token(u32 word) { return (word&~N64C_CALLBACK_MASK)==N64C_CALLBACK_TAG; }
N64cCallbackFn n64c_callback_resolve(u32 token)
{
    if (!n64c_callback_is_token(token)) return NULL;
    const u32 index=token&N64C_CALLBACK_MASK;
    if (index&N64C_DYN_CB_BIT) {
        const u32 dyn_idx=index&~N64C_DYN_CB_BIT;
        if (!dyn_idx || dyn_idx>dyn_callback_count) return NULL;
        return dyn_callbacks[dyn_idx-1];
    }
    if (!index || index>callback_count) return NULL;
    return callback_table[index-1].function;
}
u32 n64c_callback_token(N64cCallbackFn function)
{
    for (size_t i=0;function && i<callback_count;i++)
        if (callback_table[i].function==function) return callback_table[i].token;
    for (size_t i=0;function && i<dyn_callback_count;i++)
        if (dyn_callbacks[i]==function) return N64C_CALLBACK_TAG|N64C_DYN_CB_BIT|(u32)(i+1);
    return 0;
}
u32 n64c_callback_register(N64cCallbackFn function)
{
    if (!function) return 0;
    u32 existing=n64c_callback_token(function);
    if (existing) return existing;
    if (dyn_callback_count<N64C_DYN_CB_CAP) {
        dyn_callbacks[dyn_callback_count++]=function;
        return N64C_CALLBACK_TAG|N64C_DYN_CB_BIT|(u32)dyn_callback_count;
    }
    n64c_memory_stop("callback-table-full"); /* a null token here would hand the game NULL for a live function */
}
