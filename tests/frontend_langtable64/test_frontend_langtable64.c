/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Node_OpenResourceArchive on 64 bit fills the language table block the 32 bit build reads from the archive file: for each
   language where its text starts in the string section and how many strings it holds. An empty block left the 64 bit guest
   heap with a table of zeros where the 32 bit one holds the string count of each language. */
#include <assert.h>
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

#define LANG_LEN ((int)(3 * sizeof(ArchiveTextIndexEntry)))

static struct {
    char low[0x100];
    char heap[0x2000];
} arena;
#define GUEST_BASE 0x1000u
static unsigned int heap_used;
static int header_reads;
static int language_block_seen;

t_resource g_frontendResourceState;
MemoryStreamBuffer g_stdioResourceStream;
char s_frontendResourceOpenMode;

void *n64c_guest_pointer(unsigned int word) {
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
    heap_used += ((unsigned int)size + 15u) & ~15u;
    assert(heap_used <= sizeof arena.heap);
    if (size == LANG_LEN) language_block_seen = 1;
    return block;
}

void Cache_FreeMemory(void *block) { (void)block; }
int XStdio_OpenStream(u8 *name, void *mode) { (void)name; (void)mode; return 7; }
void XStdio_ReadStream(void *buffer, s32 size, s32 count, s32 handle) {
    (void)handle;
    (void)count;
    if (size == (s32)sizeof(t_res_header) && header_reads++ == 0) {
        t_res_header *h = buffer;
        memset(h, 0, sizeof *h);
        h->LanguageTableLen = LANG_LEN;
    }
}
void XStdio_SeekStream(s32 handle, s32 offset, s32 mode) { (void)handle; (void)offset; (void)mode; }
void XStdio_CloseStream(void) {}
int n64c_ui_open(unsigned int a, unsigned int b) { (void)a; (void)b; return 1; }
void n64c_ui_close(void) {}
void XPlus_FillBytes(void *p, int v, s32 n) { memset(p, v, (size_t)n); }
void XPlus_CopyString(char *to, const char *from) { (void)to; (void)from; }
void XPlus_CopyBytes(void *to, const void *from, s32 length) { memcpy(to, from, (size_t)length); }
void Image_ResetImage(void *image) { (void)image; }
int n64c_ui_screen_extent(int a, int b, int c) { (void)a; (void)b; (void)c; return 0; }
void n64c_ui_font_glyphs(int n, u8 *out) { (void)n; (void)out; }
const u8 *n64c_ui_font_clut(int n, int *stride, int *count) { (void)n; *stride = 0; *count = 0; return 0; }

static const char k_text[] = "ab\0cd\0efg\0";

int n64c_ui_language(int language, const char **text, int *length, int *count) {
    if (language != 0 && language != 1) return 0; /* two languages of three entries */
    *text = k_text;
    *length = (int)sizeof k_text;
    *count = language == 0 ? 3 : 5;
    return 1;
}

const char *n64c_frontend_translation(int id) { (void)id; return 0; }

int main(void) {
    static u8 name[8] = "x";
    const ArchiveTextIndexEntry *entries;
    Node_OpenResourceArchive(name);
    assert(language_block_seen);
    entries = (const ArchiveTextIndexEntry *)n64c_guest_pointer(n64c_gp_word(g_frontendResourceState.LangTable));
    assert(entries[0].start == 0 && entries[0].count == 3);
    assert(entries[1].start == (int)sizeof k_text && entries[1].count == 5);
    assert(entries[2].start == 0 && entries[2].count == 0 && "a language the descriptors lack stays empty");
    puts("frontend_langtable64 ok");
    return 0;
}
