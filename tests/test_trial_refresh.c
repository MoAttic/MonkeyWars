/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Results_RefreshTrialCatalogueWidgets (src/FRONTEND/RESULTS/RESULTS_REFRESHTRIALCATALOGUEWIDGETS.c,
 * compiled with the game's flags) keeps the unlocks of the picked character in a local bit array. A preset byte is an
 * index plus one and 0xFF is a valid byte, which sets bit 254. The array held 8 bytes, so a 64 bit frame took that bit
 * write in the saved rbp, and the next widget search of Results_CreateResultsOptionsScreen ran with a root that had
 * bit 62 set. Every callee saved register must come back unchanged from the call. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#if defined(__x86_64__)
typedef struct Preset Preset;
extern void Results_RefreshTrialCatalogueWidgets(void);
extern int call_checked(void (*function)(void));

/* A guest word for the records the unit reaches through one. The host stack gets words above 0x90000000. */
enum { SCREEN_WORD = 0x200, STACK_WORD = 0x90000000u };
_Alignas(8) unsigned char g_gameSettings[0x2000];
_Alignas(8) static unsigned char screen_block[0xB00];
_Alignas(8) static unsigned char widget_block[0x100];
struct { unsigned int gword; } g_trialCatalogueScreen = { SCREEN_WORD };
unsigned int g_arenaCompatibilityTable[192];
unsigned int g_trialCatalogueStages[36 * 7];
static uintptr_t stack_low, stack_high;

unsigned int n64c_guest_word(const void *host)
{
    uintptr_t a = (uintptr_t)host;
    if (a >= (uintptr_t)screen_block && a < (uintptr_t)screen_block + sizeof screen_block)
        return SCREEN_WORD + (unsigned int)(a - (uintptr_t)screen_block); /* the whole record: its bit arrays too */
    if (a >= stack_low && a < stack_high) return STACK_WORD + (unsigned int)(a - stack_low);
    return 0;
}
void *n64c_guest_pointer(unsigned int word)
{
    if (word >= SCREEN_WORD && word < SCREEN_WORD + sizeof screen_block) return screen_block + (word - SCREEN_WORD);
    if (word >= STACK_WORD) return (void *)(stack_low + (word - STACK_WORD));
    return 0;
}

static unsigned char preset_row[64];
static int preset_calls;
Preset *Achieve_CopyPreset(int key, int row, int column)
{
    (void)key, (void)row, (void)column;
    preset_calls++;
    return (Preset *)preset_row;
}
void *Node_FindWidgetByResourceId(void *root, int id) { (void)root, (void)id; return widget_block; }
void Widget_SetWidgetFlag08(void *widget, int on) { (void)widget, (void)on; }
void Results_MarkLinkedTrialsAvailable(void *entry) { (void)entry; }
int Defs_TestBit(void *bits, int index) { return (((unsigned char *)bits)[index / 8] >> (index % 8)) & 1; }
void Defs_SetBitValue(unsigned char *bits, int index, int found)
{
    if (found) bits[index / 8] |= (unsigned char)(1u << (index % 8));
    else bits[index / 8] &= (unsigned char)~(1u << (index % 8));
}
__attribute__((no_instrument_function)) void __cyg_profile_func_enter(void *fn, void *site) { (void)fn, (void)site; }
__attribute__((no_instrument_function)) void __cyg_profile_func_exit(void *fn, void *site) { (void)fn, (void)site; }

/* Loads a marker into each callee saved register, calls the function and returns 1 when any marker changed. */
__asm__(".text\n"
        ".globl call_checked\n"
        "call_checked:\n"
        "    push %rbx\n    push %rbp\n    push %r12\n    push %r13\n    push %r14\n    push %r15\n"
        "    sub $8, %rsp\n"
        "    movabs $0x1111111111111111, %rbx\n"
        "    movabs $0x2222222222222222, %rbp\n"
        "    movabs $0x3333333333333333, %r12\n"
        "    movabs $0x4444444444444444, %r13\n"
        "    movabs $0x5555555555555555, %r14\n"
        "    movabs $0x6666666666666666, %r15\n"
        "    call *%rdi\n"
        "    movabs $0x1111111111111111, %rcx\n    cmp %rcx, %rbx\n    jne 1f\n"
        "    movabs $0x2222222222222222, %rcx\n    cmp %rcx, %rbp\n    jne 1f\n"
        "    movabs $0x3333333333333333, %rcx\n    cmp %rcx, %r12\n    jne 1f\n"
        "    movabs $0x4444444444444444, %rcx\n    cmp %rcx, %r13\n    jne 1f\n"
        "    movabs $0x5555555555555555, %rcx\n    cmp %rcx, %r14\n    jne 1f\n"
        "    movabs $0x6666666666666666, %rcx\n    cmp %rcx, %r15\n    jne 1f\n"
        "    xor %eax, %eax\n    jmp 2f\n"
        "1:  mov $1, %eax\n"
        "2:  add $8, %rsp\n"
        "    pop %r15\n    pop %r14\n    pop %r13\n    pop %r12\n    pop %rbp\n    pop %rbx\n"
        "    ret\n");

static int failed;
static void check(const char *name, int ok)
{
    printf("%s: %s\n", name, ok ? "passed" : "FAILED");
    failed |= !ok;
}

int main(void)
{
    int i;
    char here;
    stack_low = (uintptr_t)&here - 0x100000;
    stack_high = (uintptr_t)&here + 0x1000;
    g_gameSettings[0xD] = 1; /* controllerMode 1: the unlocks of the picked character */
    for (i = 0; i < 36; i++) {
        g_trialCatalogueStages[i * 7] = 100 + i;
        g_arenaCompatibilityTable[i * 3] = 100 + i;
        g_arenaCompatibilityTable[i * 3 + 1] = 100 + (i + 1) % 36;
        g_arenaCompatibilityTable[i * 3 + 2] = 0xFFFFFFFFu;
    }
    memset(preset_row, 0xFF, sizeof preset_row); /* every unlock byte 0xFF, bit 254 */
    check("callee_saved_registers_survive_the_largest_preset_byte", call_checked(Results_RefreshTrialCatalogueWidgets) == 0);
    check("the_unlock_loop_ran", preset_calls == 36);
    memset(preset_row, 0, sizeof preset_row);
    preset_row[1] = 36;
    check("callee_saved_registers_survive_an_ordinary_preset", call_checked(Results_RefreshTrialCatalogueWidgets) == 0);
    return failed;
}
#else
int main(void)
{
    printf("skipped: the frame in question is the 64 bit host's\n");
    return 0;
}
#endif
