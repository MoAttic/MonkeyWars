/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Node_OpenResourceArchive on 64 bit takes and frees the font CLUT offset block of the 32 bit build, so the guest heap
   places every block after it where the 32 bit build does. Skipping it moved every later block by the size of that block. */
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/MEMORY_STREAM_BUFFER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FRONTEND/ARCHIVEDATA.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void Node_OpenResourceArchive(u8 *name);

#define CLUT_LEN 104
#define FONT_LEN ((int)sizeof(ArchiveFontRecord))

static struct {
    char low[0x100];
    char heap[0x2000];
} arena;
#define GUEST_BASE 0x1000u
static unsigned int heap_used;
static int sizes[64];
static int alloc_count;
static void *freed[8];
static int free_count;
static void *clut_block;
static int header_reads;
static jmp_buf done;

t_resource g_frontendResourceState;
MemoryStreamBuffer g_stdioResourceStream;

void *guest_pointer(unsigned int word) {
    if (word == 0) return 0;
    assert(word >= GUEST_BASE && word - GUEST_BASE < sizeof arena);
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    assert((const char *)host >= (const char *)&arena && (const char *)host < (const char *)&arena + sizeof arena);
    return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
}

void *Cache_AllocateMemory(s32 size) {
    void *block = arena.heap + heap_used;
    sizes[alloc_count++] = size;
    if (size == CLUT_LEN) clut_block = block;
    heap_used += ((unsigned int)size + 15u) & ~15u;
    assert(heap_used <= sizeof arena.heap);
    /* The font table is the block after the CLUT block: the run past it needs no more stubs. */
    if (size == FONT_LEN && alloc_count > 1 && sizes[alloc_count - 2] == CLUT_LEN) longjmp(done, 1);
    return block;
}

void Cache_FreeMemory(void *block) { freed[free_count++] = block; }

int XStdio_OpenStream(u8 *name, void *mode) {
    (void)name;
    (void)mode;
    return 7;
}

void XStdio_ReadStream(void *buffer, s32 size, s32 count, s32 handle) {
    (void)handle;
    if (size == (s32)sizeof(t_res_header) && header_reads++ == 0) {
        t_res_header *h = buffer;
        memset(h, 0, sizeof *h);
        h->FontTableLen = FONT_LEN;
        h->FontClutTableLen = CLUT_LEN;
    }
    (void)count;
}

void XStdio_SeekStream(s32 handle, s32 offset, s32 mode) {
    (void)handle;
    (void)offset;
    (void)mode;
}

void XStdio_CloseStream(void) {}
int native_ui_open(unsigned int a, unsigned int b) {
    (void)a;
    (void)b;
    return 1;
}
void native_ui_close(void) {}
void XPlus_FillBytes(void *p, int v, s32 n) { memset(p, v, (size_t)n); }
void XPlus_CopyString(char *to, const char *from) { (void)to; (void)from; }
char s_frontendResourceOpenMode;
int native_ui_language(int language, const char **text, int *length, int *count) {
    (void)language; (void)text; (void)length; (void)count;
    return 0;
}
void XPlus_CopyBytes(void *to, const void *from, s32 length) { memcpy(to, from, (size_t)length); }
void Image_ResetImage(void *image) { (void)image; }
int native_ui_screen_extent(int a, int b, int c) { (void)a; (void)b; (void)c; return 0; }
void native_ui_font_glyphs(int n, u8 *out) { (void)n; (void)out; }
const u8 *native_ui_font_clut(int n, int *stride, int *count) { (void)n; *stride = 0; *count = 0; return 0; }

int main(void) {
    static u8 name[8] = "x";
    if (setjmp(done) == 0) {
        Node_OpenResourceArchive(name);
        assert(0 && "the font table block must follow the CLUT offset block");
    }
    assert(clut_block != 0 && "the 64 bit build takes the font CLUT offset block of the 32 bit build");
    assert(sizes[alloc_count - 2] == CLUT_LEN);
    puts("frontend_archive_clut64 ok");
    return 0;
}
