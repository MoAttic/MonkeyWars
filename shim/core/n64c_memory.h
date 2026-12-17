/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_MEMORY_H
#define N64C_MEMORY_H
#include "../n64c_os.h"
/* Native i386 address windows, or the checked 64-bit RDRAM arena on x86_64 and AArch64. Register typed PI resources
 * before opening. On the windows the ROM and RAM aliases share backing pages; the arena holds RDRAM only (the cartridge
 * reaches guest memory through the PI layer, never a mapped window). No guest instruction is executed.
 * Close only after guest threads have stopped. Unsupported platforms refuse. */
typedef struct {
    u32 rdram_bytes, rom_bytes, video_clock_hz;
} N64cMemoryConfig;
int n64c_memory_open(const N64cMemoryConfig *config);
void n64c_memory_close(void);
/* Eagerly initialize thread-local fault storage on the calling thread outside signal context. */
void n64c_memory_thread_arm(void);
#ifndef _WIN32
void n64c_memory_thread_arm(void) __attribute__((weak));
#endif
void *n64c_memory_ram(u32 physical, u32 bytes);
/* Bytes of guest RDRAM, 0 before open or where unsupported. */
u32 n64c_memory_ram_size(void);
u32 n64c_memory_physical(const void *pointer);
/* ---- The guest address domain ----
 * A guest address is a 32-bit word: KSEG0 (0x80000000, cached) or KSEG1 (0xA0000000, uncached) over the physical RDRAM
 * offset below the window. On i386 and A32 the host pointer is that same number (the native windows). On x86_64 and
 * AArch64 the guest RDRAM is one arena (os/n64c_host.h N64C_HOST_ARENA): 4 MiB or 8 MiB, opened by n64c_memory_open, and a
 * guest address reaches it only through the checked conversions below. Every conversion rejects what lies outside RDRAM
 * (NULL, 0 or UINT32_MAX) and never truncates a host pointer into a word. */
#define N64C_GUEST_KSEG0 0x80000000u
#define N64C_GUEST_KSEG1 0xA0000000u
#define N64C_GUEST_KSEG_END 0xC0000000u
#define N64C_GUEST_PHYSICAL_MASK 0x1FFFFFFFu
#define N64C_PHYSICAL_NONE UINT32_MAX
/* The physical address a KSEG0 or KSEG1 guest address names: 1 and *physical set, or 0 for any other segment. It does not
 * look at the RDRAM size. */
int n64c_guest_physical(u32 guest,u32 *physical);
/* The host address of [guest, guest+bytes) when that range lies wholly inside the open RDRAM, else NULL. */
void *n64c_guest_to_host(u32 guest,u32 bytes);
/* The KSEG0 guest address of [host, host+bytes) when that range lies wholly inside the open RDRAM: 1 and *guest set, else 0
 * and *guest untouched. */
int n64c_host_to_guest(const void *host,u32 bytes,u32 *guest);
/* A table of the shim is full, or a value has no kind: the boot stops here by name ("boot-missing: <subject>", exit 78, or
 * the debugger's stop function when traced) and never answers with a null word. */
_Noreturn void n64c_memory_stop(const char *subject);
/* The regions of memory the game reads by its own addresses: guest RDRAM, and the guest virtual window below the program
 * image where the native host maps the game's own tables (the window exists only on the native host). */
typedef enum { N64C_REGION_NONE, N64C_REGION_RDRAM, N64C_REGION_WINDOW } N64cRegion;
/* The region host lies in, set in *region, and the bytes readable from host to the end of that region. N64C_REGION_NONE and
 * 0 for NULL, for any other address and before the memory is open. */
size_t n64c_memory_region(const void *host,N64cRegion *region);
/* The two conversions of a guest record field (a 32-bit word the game keeps for a host object). Where the pointer is 32
 * bits wide the word is the pointer. On a 64-bit host they are the checked conversions: a word outside RDRAM gives NULL,
 * and a host object outside RDRAM gives the null word 0. */
#if __SIZEOF_POINTER__ == 4
static inline void *n64c_guest_pointer(u32 word) { return (void *)(uintptr_t)word; }
static inline u32 n64c_guest_word(const void *host) { return (u32)(uintptr_t)host; }
static inline u32 n64c_guest_pin(void *host) { return (u32)(uintptr_t)host; }
static inline void n64c_guest_unpin(u32 token) { (void)token; }
static inline void n64c_host_record(const void *record) { (void)record; }
static inline void n64c_host_record_release(const void *record) { (void)record; }
#else
/* The layout of a scheduler record (OSSched, OSScTask, OSTask): the game's are the guest layout and lie in guest memory. A
 * record the shim or a test builds itself is the host layout and is tagged with n64c_host_record when it is made (a table
 * of 256: a full table is the named stop host-record-table-full), and released before its storage goes. Nothing is
 * inferred from where a record lies. n64c_record_is_host: 1 for a tagged record, 0 for a guest one, and the named stop
 * record-layout-untagged for an untagged record outside guest memory. NULL is 0. */
void n64c_host_record(const void *record);
void n64c_host_record_release(const void *record);
int n64c_record_is_host(const void *record);
/* 1 when host lies in guest memory: RDRAM, the guest virtual window, a guest thread stack (the native host) or KSEG1. A
 * pinned object and a function are not in guest memory. */
int n64c_guest_memory_contains(const void *host);
void *n64c_guest_pointer(u32 word);
u32 n64c_guest_word(const void *host);
u32 n64c_guest_pin(void *host);
void n64c_guest_unpin(u32 token);
#endif
/* ---- The typed callback map ----
 * Native code never lives in guest memory, and a host function address does not fit a guest word on a 64-bit host. A guest
 * data word that names a native function holds a callback token instead: N64C_CALLBACK_TAG in the top byte, the table index
 * plus one below it. A token lies in no RDRAM, KUSEG or window range, so it can never be taken for a guest address, and a
 * guest address can never be taken for a token. The boot image (shim/boot/image.py on a 64-bit object set) emits the table
 * and the slots that hold tokens; the table is installed once and dense: entry i holds token TAG|(i+1) and a function. */
#define N64C_CALLBACK_TAG 0xCB000000u
#define N64C_CALLBACK_MASK 0x00FFFFFFu
typedef void (*N64cCallbackFn)(void);
typedef struct {
    u32 token;
    N64cCallbackFn function;
} N64cCallbackEntry;
/* A word of the image that holds a token: its byte offset in the image, its width (4, or 8 zero-extended), its token. */
typedef struct {
    u32 offset, width, token;
} N64cCallbackSlot;
/* Defined by a boot image built from a 64-bit object set (shim/boot/image.py), absent from a 32-bit one: the dense table
 * (n64c_callback_install takes it) and the image words that hold tokens. */
extern const N64cCallbackEntry n64c_boot_callbacks[];
extern const size_t n64c_boot_callback_count;
extern const N64cCallbackSlot n64c_boot_callback_slots[];
extern const size_t n64c_boot_callback_slot_count;
/* Install table (count entries) as the map: 1, or 0 and the old map kept when an entry breaks the dense order, holds a NULL
 * function, or count is over the 24-bit index. count 0 clears the map. */
int n64c_callback_install(const N64cCallbackEntry *table,size_t count);
/* 1 when word carries the callback tag (whatever its index). */
int n64c_callback_is_token(u32 word);
/* The function a token names, or NULL for an untagged word, an index outside the map, or no map. */
N64cCallbackFn n64c_callback_resolve(u32 token);
/* The token of a function in the map, or 0 when the map does not hold it. */
u32 n64c_callback_token(N64cCallbackFn function);
/* Return the token of a function, registering it dynamically if not in the static table. */
u32 n64c_callback_register(N64cCallbackFn function);
/* Nonzero when a /proc/<pid>/status text names a tracer (TracerPid not 0). */
int n64c_memory_tracer_in_status(const char *text);
/* The boot-log line for a guest TLB miss the guest left unserved (address, access, host instruction). */
int n64c_memory_miss_line(char *out,size_t cap,u32 address,int write,uintptr_t pc);
/* A host fault as one JSON object in out (cap bytes): signal, si_code, si_addr, access (read, write or exec), thread
 * id, eip, eflags, the general registers, 8 words at esp, the 4 words above the faulting function's return address
 * (its arguments when it keeps a frame pointer) and the return addresses up its ebp chain. Returns the length, 0
 * when it does not fit. info is a siginfo_t, context a ucontext_t. */
int n64c_memory_fault_json(char *out,size_t cap,int signo,const void *info,const void *context,int tid);
/* An A32 word load or store as the ARM port decodes it from the faulting instruction (n64c_memory_decode_arm). */
typedef struct {
    int load, up, pre, writeback, register_offset;
    unsigned rt, rn, rm, shift_type, shift_amount;
    u32 immediate;
} N64cArmTransfer;
/* Decodes the A32 LDR/STR word instruction insn, or returns 0 for any other encoding. */
int n64c_memory_decode_arm(u32 insn,N64cArmTransfer *out);
/* The offset that instruction applies to its base register; regs are r0..r15. */
u32 n64c_memory_arm_offset(const N64cArmTransfer *t,const u32 regs[16]);
/* An A64 32-bit word load or store (LDR/STR/LDUR/STUR Wt). */
typedef struct {
    int load, writeback;
    unsigned rt, rn;
    int32_t imm;
} N64cArm64Transfer;
int n64c_memory_decode_arm64(u32 insn,N64cArm64Transfer *out);
/* Length, register, direction and immediate of the 32-bit mov at code, or 0 for any other instruction. */
int n64c_memory_decode_mov(const unsigned char *code,unsigned *length,unsigned *reg,unsigned *write,u32 *immediate);
#endif
