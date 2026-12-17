/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE
#include "../core/n64c_system.h"
#include "../core/n64c_internal.h"
#include <fenv.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <xmmintrin.h>
static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr,"FAIL:%d:%s\n",__LINE__,#x); exit(1); } } while (0)
/* The real osPiReadIo (libn64compat's n64c_pi.c) reads the ROM clock word at 4 from a ROM file, so the test
 * defines no osPiReadIo of its own: a duplicate definition breaks the link whenever the library's n64c_pi
 * object is pulled in (the TAS flavour). rom_header(0) leaves no ROM open, the read-failure case. */
static void rom_header(u32 value)
{
    n64c_pi_close();
    if (!value) return;
    char path[]="/tmp/n64c_system_rom_XXXXXX";
    int fd=mkstemp(path);CHECK(fd>=0);
    u8 bytes[8]={0,0,0,0,(u8)(value>>24),(u8)(value>>16),(u8)(value>>8),(u8)value};
    CHECK(write(fd,bytes,sizeof bytes)==(ssize_t)sizeof bytes);close(fd);
    CHECK(n64c_pi_open(path));
    unlink(path);
}
static u32 initialized,tv,reset,mem,video,rom;
static u64 rate;
static u8 buffer[66];
static const N64cSystemGlobals globals={&initialized,&tv,&reset,&mem,&video,&rate,buffer+1,&rom};

static void failure(int kind,const char *message,int signal_number)
{
    int fd[2];CHECK(pipe(fd)==0);
    pid_t pid=fork();CHECK(pid>=0);
    if (!pid) {
        close(fd[0]);dup2(fd[1],2);close(fd[1]);
        if (kind==1) n64c_system_reset();
        if (kind==2) rom_header(50000000);
        if (kind==3) rom_header(0);
        if (kind==4) tv=3;
        n64c_system_initialize();
        if (kind==5) { volatile float zero=0; volatile float invalid=zero/zero;(void)invalid; }
        _Exit(1);
    }
    close(fd[1]);char text[160]={0};ssize_t bytes=read(fd[0],text,sizeof text-1);close(fd[0]);CHECK(bytes>=0);
    int status;CHECK(waitpid(pid,&status,0)==pid);
    if (signal_number) CHECK(WIFSIGNALED(status) && WTERMSIG(status)==signal_number);
    else { CHECK(WIFEXITED(status) && WEXITSTATUS(status)==78);CHECK(strcmp(text,message)==0); }
}
static void *refuse(void *target, const void *text, s32 count) { (void)target; (void)text; (void)count; return NULL; }
static s32 call_printf(void *(*emit)(void *, const void *, s32), void *target, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    s32 count = n64c_printf(emit, target, format, args);
    va_end(args);
    return count;
}
static void bind_failure(const N64cSystemGlobals *binding, u32 tv_type,
                         u32 reset_type, u32 memory_size, const char *expected)
{
    int fd[2];
    int status;
    char diagnostic[160] = {0};

    CHECK(pipe(fd) == 0);
    pid_t child = fork();
    CHECK(child >= 0);
    if (!child) {
        close(fd[0]);
        CHECK(dup2(fd[1], STDERR_FILENO) >= 0);
        close(fd[1]);
        n64c_system_bind(binding, tv_type, reset_type, memory_size);
        _Exit(1);
    }
    close(fd[1]);
    CHECK(read(fd[0], diagnostic, sizeof diagnostic - 1) >= 0);
    close(fd[0]);
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 78);
    CHECK(strcmp(diagnostic, expected) == 0);
}

static void test_boot_globals(void)
{
    /* 0x80000300..0x8000035F of the oracle's page 0 at poll 1 of boot-idle (page hash 4ea2f16bbb853fb6), word for word:
     * the recomp's IPL3 seeding (osTvType 1, osRomBase B0000000, osResetType 0, osMemSize 8 MiB), the rest zero. */
    static const u32 expected[24] = {1, 0, 0xB0000000u, 0, 0, 0, 0x800000u};
    u32 boot[24] = {0};
    u64 boot_rate = 0;
    const N64cSystemGlobals bound = {
        .initialized = &initialized,
        .tv_type = &boot[0],
        .reset_type = &boot[3],
        .memory_size = &boot[6],
        .video_clock = &video,
        .clock_rate = &boot_rate,
        .nmi_buffer = (u8 *)&boot[7],
        .rom_base = &boot[2],
    };
    N64cSystemGlobals incomplete = bound;

    /* Missing ROM binding refuses by name before any guest state is seeded. */
    incomplete.rom_base = NULL;
    bind_failure(&incomplete, 1, 0, 0x800000u, "boot-missing: system-global-rom_base\n");
    for (u32 i = 0; i < 24; i++) {
        CHECK(boot[i] == 0);
    }
    n64c_system_bind(&bound, 1, 0, 0x800000u);
    CHECK(memcmp(boot, expected, sizeof boot) == 0);
    n64c_system_reset();
    n64c_system_bind(&bound, 2, 1, 0x400000u);
    CHECK(boot[0] == 2 && boot[2] == 0xB0000000u);
    CHECK(boot[3] == 1 && boot[6] == 0x400000u);
    n64c_system_reset();
}

static void test_ipl3_copy(void)
{
    /* The oracle's pages 0 and 1 at poll 1 of boot-idle (page 0 hash 4ea2f16bbb853fb6, page 1 153bd3359ba87852) hold the IPL3
     * copy of the ROM from 0x1000 at the header entry 0x80000400: these are the real ROM words at RAM 0x400 and 0x1000. */
    static const u8 head[16] = {0x80, 0x37, 0x12, 0x40, 0, 0, 0, 0x0f, 0x80, 0, 0x04, 0};
    static u8 rom[N64C_IPL3_ROM_START + N64C_IPL3_COPY_BYTES + 64];
    static u8 ram[0x800000];
    static const u8 page0[16] = {0x3c, 0x1d, 0x80, 0x3f, 0x37, 0xbd, 0xff, 0xc0, 0x24, 0x04, 0x00, 0x1e, 0x40, 0x08, 0x50, 0x00};
    static const u8 page1[16] = {0x00, 0x43, 0x10, 0x25, 0x00, 0x44, 0x90, 0x25, 0x02, 0x20, 0x20, 0x21, 0x0c, 0x08, 0x01, 0x5a};
    u32 word;

    memcpy(rom, head, sizeof head);
    memcpy(rom + N64C_IPL3_ROM_START, page0, sizeof page0);
    memcpy(rom + N64C_IPL3_ROM_START + 0xC00, page1, sizeof page1);
    rom[N64C_IPL3_ROM_START + N64C_IPL3_COPY_BYTES] = 0xEE; /* past the 1 MiB: not copied */
    CHECK(n64c_system_ipl3_copy(ram, sizeof ram, rom, sizeof rom) == 0);
    memcpy(&word, ram + 0x400, 4);
    CHECK(word == 0x3c1d803fu);
    memcpy(&word, ram + 0x40c, 4);
    CHECK(word == 0x40085000u);
    memcpy(&word, ram + 0x1000, 4);
    CHECK(word == 0x00431025u);
    memcpy(&word, ram + 0x100400 - 4, 4);
    CHECK(word == 0 && ram[0x100400] == 0);
    for (u32 i = 0; i < 0x400; i++) {
        CHECK(ram[i] == 0); /* the boot globals and vectors below the entry are not IPL3's copy */
    }
    /* A header entry outside KSEG0/1 or a RAM that cannot hold 1 MiB at it refuses; so does a ROM shorter than IPL3's start. */
    CHECK(n64c_system_ipl3_copy(ram, 0x100000, rom, sizeof rom) == -1);
    CHECK(n64c_system_ipl3_copy(ram, sizeof ram, rom, N64C_IPL3_ROM_START - 1) == -1);
    rom[8] = 0x10;
    CHECK(n64c_system_ipl3_copy(ram, sizeof ram, rom, sizeof rom) == -1);
    CHECK(n64c_system_ipl3_copy(NULL, sizeof ram, rom, sizeof rom) == -1);
}

/* Original pp-1p-match formatter bytes, eight tuples from 703 paired observations.
 * Plain receipt SHA-256: ffdbc24a40f152fd6c4b2bea320f699f2195a9fd42869929cd6006667b421952
 * Export SHA-256: 3367be4f9a93f52b0994dbf82cbaba3a4b1510a3f366b0dcee3355fe6dfcd866 */
static void check_original_formatter_cases(void)
{
    static const struct {
        const char *format;
        const char *first;
        const char *second;
        const char *expected;
    } cases[] = {
        {"%s %s", "Oct 13 1999", "14:57:39", "Oct 13 1999 14:57:39"},
        {"%s butchered you.", "MITES", NULL, "MITES butchered you."},
        {"%s crushed you.", "MITES", NULL, "MITES crushed you."},
        {"%s obliterated you.", "MITES", NULL, "MITES obliterated you."},
        {"Fragged by %s.", "MITES", NULL, "Fragged by MITES."},
        {"Mangled by %s.", "MITES", NULL, "Mangled by MITES."},
        {"Pounded by %s.", "MITES", NULL, "Pounded by MITES."},
        {"Smacked  by %s.", "MITES", NULL, "Smacked  by MITES."},
    };

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        char out[80];
        const size_t size = strlen(cases[i].expected) + 1;
        CHECK(size < sizeof out - 1);
        memset(out, 0x5a, sizeof out);
        s32 count = cases[i].second
            ? n64c_sprintf(out + 1, cases[i].format, cases[i].first, cases[i].second)
            : n64c_sprintf(out + 1, cases[i].format, cases[i].first);
        CHECK(count == (s32)size - 1);
        CHECK(memcmp(out + 1, cases[i].expected, size) == 0);
        CHECK(out[0] == 0x5a);
        for (size_t byte = 1 + size; byte < sizeof out; byte++)
            CHECK(out[byte] == 0x5a);
    }
}

/* A failed game assert writes one line (expression, file, line) to the log and returns, as the cartridge's empty body does. */
static void test_assert_logs_and_returns(void)
{
    int fd[2];CHECK(pipe(fd)==0);
    const int saved=dup(2);CHECK(saved>=0);
    fflush(stderr);
    CHECK(dup2(fd[1],2)>=0);
    n64c_assert("count < limit","libaudio/seqplayer.c",296);
    fflush(stderr);
    CHECK(dup2(saved,2)>=0);close(saved);close(fd[1]);
    char text[160];
    const ssize_t length=read(fd[0],text,sizeof text-1);close(fd[0]);
    CHECK(length>0);
    text[length]=0;
    CHECK(strcmp(text,"assert: count < limit, file libaudio/seqplayer.c, line 296\n")==0);
}

int main(void)
{
    rom_header(15);
    check_original_formatter_cases();
    char formatted[160];
    memset(formatted, 0x5A, sizeof formatted);
    const char *expected = "port / -17 / 002a / 4294967298 / 1.25 / %";
    s32 written = n64c_sprintf(formatted, "%s / %d / %04x / %lld / %.2f / %%",
        "port", -17, 42u, 4294967298LL, 1.25);
    CHECK(written == (s32)strlen(expected));
    CHECK(strcmp(formatted, expected) == 0 && formatted[written + 1] == 0x5A);
    CHECK(n64c_sprintf(formatted, "%.*s", 0, "unused") == 0 && formatted[0] == 0);

    {
        char out[600], big[1200];
        memset(out, 0x5A, sizeof out);
        va_list none;
        (void)none;
        CHECK(call_printf(n64c_printf_copy, out, "%s=%d", "k", 7) == 3 && memcmp(out, "k=7", 3) == 0 && out[3] == 0x5A);
        CHECK(call_printf(n64c_printf_copy, big, "%1000d", 5) == 1000 && big[999] == '5' && big[0] == ' ');
        CHECK(call_printf(refuse, out, "x") == -1);
        CHECK(call_printf(refuse, out, "") == 0);
        CHECK(strcmp((char *)n64c_string_find((u8 *)"a b", ' '), " b") == 0 && n64c_string_find((u8 *)"ab", 'z') == NULL);
        u8 word[] = "ab";
        CHECK(n64c_string_find(word, 0) == word + 2);
    }
    CHECK(n64c_floatdidf(-4294967298LL)==-4294967298.0 && n64c_floatdidf(0)==0.0 && n64c_floatdidf(INT64_MIN)==-9223372036854775808.0);
    CHECK(n64c_floatdidf(4294967295LL)==4294967295.0 && n64c_floatdidf(1LL<<40)==1099511627776.0);
    {
        u8 source[5]={1,2,3,4,5},target[7];
        memset(target,0xEE,sizeof target);
        CHECK(n64c_copy_bytes(target+1,source,5)==target+1 && memcmp(target+1,source,5)==0 && target[0]==0xEE && target[6]==0xEE);
        CHECK(n64c_copy_bytes(target,source,0)==target && target[0]==0xEE);
        CHECK(n64c_string_length((const u8 *)"")==0 && n64c_string_length((const u8 *)"abc")==3);
        int token;
        CHECK(n64c_dev_handler()==NULL);
        n64c_dev_handler_set(&token);
        CHECK(n64c_dev_handler()==&token);
    }
    CHECK(fesetround(FE_DOWNWARD)==0);
    unsigned host_csr=_mm_getcsr();int host_excepts=fegetexcept();
    memset(buffer,0xA5,sizeof buffer);
    bind_failure(NULL,1,0,0x800000, "boot-missing: system-globals\n");
    bind_failure(&globals,3,0,0x800000, "boot-missing: system-tv-type\n");
    bind_failure(&globals,1,2,0x800000, "boot-missing: system-reset-type\n");
    bind_failure(&globals,1,0,0x100000, "boot-missing: system-memory-size\n");
    n64c_system_bind(&globals,1,0,0x800000);
    bind_failure(&globals,0,1,0x400000, "boot-missing: system-already-bound\n");
    CHECK(tv==1 && reset==0 && mem==0x800000 && rom==0xB0000000u);
    n64c_system_initialize();
    CHECK(initialized==1 && rate==46875000 && video==48681812);
    CHECK(buffer[0]==0xA5 && buffer[65]==0xA5);
    for (int i=1;i<65;i++) CHECK(buffer[i]==0);
    CHECK(fegetround()==FE_TONEAREST && fegetexcept()==FE_INVALID);
    CHECK((_mm_getcsr() & ((1u<<15)|(1u<<6)))==((1u<<15)|(1u<<6)));
    volatile float tiny=1.0e-40f,one=1.0f,left=1.0e-30f,right=1.0e-10f;
    volatile float input=tiny*one,output=left*right;
    CHECK(input==0 && output==0);
    failure(1,"boot-missing: system-globals\n",0);
    failure(2,"boot-missing: system-counter-rate\n",0);
    failure(3,"boot-missing: system-ROM-clock\n",0);
    failure(4,"boot-missing: system-boot-values\n",0);
    failure(5,"",SIGFPE);
    n64c_system_reset();
    CHECK(_mm_getcsr()==host_csr && fegetround()==FE_DOWNWARD && fegetexcept()==host_excepts);
    const u32 clocks[]={49656530,48681812,48628316};
    for (u32 type=0;type<3;type++) {
        memset(buffer,0x5A,sizeof buffer);initialized=0;rom_header(62500015);
        n64c_system_bind(&globals,type,1,0x400000);
        n64c_system_initialize();
        CHECK(initialized==1 && video==clocks[type] && rate==OS_CPU_COUNTER && mem==0x400000);
        for (int i=0;i<66;i++) CHECK(buffer[i]==0x5A);
        n64c_system_initialize();CHECK(rate==OS_CPU_COUNTER);
        n64c_system_reset();
        CHECK(_mm_getcsr()==host_csr);
    }
    test_boot_globals();
    test_ipl3_copy();
    test_assert_logs_and_returns();
    printf("system checks=%u\n",checks);
    return 0;
}
