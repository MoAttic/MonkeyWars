// SPDX-License-Identifier: GPL-3.0-or-later
// Read little-endian object records explicitly. Host and target pointer widths may differ.
#include <elf.h>
#include <limits.h>
#include <stdint.h>
typedef unsigned char Byte;
typedef struct {
    Byte *data;
    size_t size;
} Bytes;
typedef struct {
    uint64_t offset;
    unsigned symbol, kind, width;
    int64_t addend;
} Rel;
typedef struct {
    Bytes bytes;
    bool data;
    const char *label;
    size_t used;
    Rel *rel;
    size_t count;
} Section;
typedef struct {
    const char *name;
    size_t value, size;
    unsigned type, index;
    bool global;
} Symbol;
typedef struct {
    Bytes file;
    const char *path;
    Section *sections;
    size_t count;
    Symbol *symbols;
    size_t n;
    bool wide, coff;
} Object;
static const char *prefix;
static void *resize(void *p, size_t count, size_t width) {
    if (count > SIZE_MAX / width || !(p = realloc(p, (count ? count : 1) * width)))
        fail("allocation failed", "image");
    return p;
}
static void *allocate(size_t n, size_t width) {
    void *p = resize(NULL, n, width);
    memset(p, 0, n * width);
    return p;
}
static Bytes read_binary(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f || fseek(f, 0, SEEK_END))
        fail("cannot open", path);
    long size = ftell(f);
    if (size < 0 || fseek(f, 0, SEEK_SET))
        fail("cannot size", path);
    Bytes b = {resize(NULL, size, 1), size};
    if (fread(b.data, 1, b.size, f) != b.size || fclose(f))
        fail("cannot read", path);
    return b;
}
static Byte *span(Bytes b, size_t at, size_t length) {
    if (at > b.size || length > b.size - at || !b.data)
        fail("invalid object range", "object");
    return b.data + at;
}
static const char *cstring(Bytes b, size_t index) {
    Byte *p = span(b, index, 1);
    if (!memchr(p, 0, b.size - index))
        fail("unterminated name", "object");
    return (const char *)p;
}
static unsigned u16(const Byte *p) {
    return p[0] + 256u * p[1];
}
static unsigned u32(const Byte *p) {
    return u16(p) + (u16(p + 2) << 16);
}
static uint64_t u64(const Byte *p) {
    return u32(p) + ((uint64_t)u32(p + 4) << 32);
}
static Section *section(Object *o, size_t idx) {
    if (idx >= o->count)
        fail("invalid section", o->path);
    return &o->sections[idx];
}
static void read_elf(Object *o, bool image) {
    Bytes b = o->file;
    Byte *head = span(b, 0, 52);
    if (head[5] != 1 || (head[4] != 1 && head[4] != 2))
        fail("not a little-endian ELF32 or ELF64 object", o->path);
    bool w = o->wide = head[4] == 2;
    unsigned machine = u16(head + 18);
    if (w && machine != EM_X86_64 && machine != EM_AARCH64)
        fail("not an x86_64 or aarch64 ELF64 object", o->path);
    if (w)
        span(b, 0, 64);
    size_t off = w ? u64(head + 40) : u32(head + 32);
    unsigned stride = u16(head + (w ? 58 : 46));
    o->count = u16(head + (w ? 60 : 48));
    if (stride < (w ? 64 : 40))
        fail("invalid ELF section size", o->path);
    Byte *headers = span(b, off, stride * o->count);
    o->sections = allocate(o->count, sizeof(Section));
    for (size_t i = 0; i < o->count; i++) {
        Byte *p = headers + i * stride;
        Section *s = section(o, i);
        size_t start = w ? u64(p + 24) : u32(p + 16);
        s->bytes.size = w ? u64(p + 32) : u32(p + 20);
        if (u32(p + 4) != SHT_NOBITS)
            s->bytes.data = span(b, start, s->bytes.size);
        s->data = (u32(p + 8) & (SHF_ALLOC | SHF_EXECINSTR)) == SHF_ALLOC;
    }
    for (size_t i = 0; i < o->count; i++) {
        Byte *p = headers + i * stride;
        unsigned kind = u32(p + 4);
        Bytes body = section(o, i)->bytes;
        if (kind == SHT_SYMTAB) {
            unsigned step = w ? 24 : 16;
            if (o->symbols || body.size % step)
                fail("invalid symbol table", o->path);
            Bytes names = section(o, u32(p + (w ? 40 : 24)))->bytes;
            o->n = body.size / step;
            o->symbols = allocate(o->n, sizeof(Symbol));
            for (size_t j = 0; j < o->n; j++) {
                Byte *r = body.data + j * step;
                unsigned info = r[w ? 4 : 12], bind = info >> 4;
                o->symbols[j] = (Symbol){cstring(names, u32(r)),       w ? u64(r + 8) : u32(r + 4),
                                         w ? u64(r + 16) : u32(r + 8), info & 15,
                                         u16(r + (w ? 6 : 14)),        bind == 1 || bind == 2};
            }
        } else if (image && (kind == SHT_RELA || kind == SHT_REL)) {
            unsigned step = w ? 24 : 8;
            if ((kind == SHT_RELA) != w || body.size % step)
                fail("invalid ELF relocation table", o->path);
            Section *s = section(o, u32(p + (w ? 44 : 28)));
            if (!s->data)
                continue;
            s->rel = resize(s->rel, s->count + body.size / step, sizeof(Rel));
            for (size_t j = 0; j < body.size; j += step) {
                Byte *r = body.data + j;
                unsigned k = w ? u32(r + 8) : r[4];
                unsigned width = !w ? (k == R_386_32 ? 4 : 0)
                                 : machine == EM_AARCH64
                                     ? (k == R_AARCH64_ABS64   ? 8
                                        : k == R_AARCH64_ABS32 ? 4
                                                               : 0)
                                     : (k == R_X86_64_64                        ? 8
                                        : k == R_X86_64_32 || k == R_X86_64_32S ? 4
                                                                                : 0);
                s->rel[s->count++] = (Rel){w ? u64(r) : u32(r), w ? u32(r + 12) : u32(r + 4) >> 8,
                                           k, width, w ? (int64_t)u64(r + 16) : 0};
            }
        }
    }
}
static const char *coff_name(Byte *r, Bytes strings, bool label) {
    if (!label && !u32(r))
        return cstring(strings, u32(r + 4));
    char text[9] = {0};
    memcpy(text, r, 8);
    if (label && *text == '/')
        return cstring(strings, strtoul(text + 1, NULL, 10));
    char *name = strdup(text);
    if (!name)
        fail("allocation failed", "COFF");
    return name;
}
static void read_coff(Object *o, bool image) {
    Bytes b = o->file;
    Byte *head = span(b, 0, 20);
    unsigned machine = u16(head);
    bool w = o->wide = machine == 0x8664;
    if (!w && machine != 0x14c)
        fail("not a Windows i386 or x86_64 COFF object", o->path);
    o->coff = true;
    o->count = u16(head + 2) + 1;
    size_t offset = u32(head + 8);
    o->n = u32(head + 12);
    Byte *table = span(b, offset, 18 * o->n);
    offset += 18 * o->n;
    Bytes strings = {b.data + offset, b.size - offset};
    o->sections = allocate(o->count, sizeof(Section));
    o->symbols = allocate(o->n, sizeof(Symbol));
    for (size_t i = 1; i < o->count; i++) {
        Section *s = section(o, i);
        Byte *p = span(b, 20 + u16(head + 16) + 40 * (i - 1), 40);
        unsigned flags = u32(p + 36), at = u32(p + 20), size = u32(p + 16);
        s->label = coff_name(p, strings, true);
        s->data = !(flags & 0x20000820);
        s->used = s->bytes.size = size ? size : u32(p + 8);
        if (at && size)
            s->bytes.data = span(b, at, size);
        if (!image || !s->data)
            continue;
        s->count = u16(p + 32);
        if (!s->count)
            continue;
        s->rel = allocate(s->count, sizeof(Rel));
        Byte *records = span(b, u32(p + 24), 10 * s->count);
        for (size_t j = 0; j < s->count; j++) {
            Byte *r = records + j * 10;
            unsigned k = u16(r + 8);
            unsigned mapped = w ? (k == 1 ? 1 : k == 2 ? 10 : 256 + k) : (k == 6 ? 1 : 256 + k);
            s->rel[j] = (Rel){u32(r), u32(r + 4), mapped,
                              mapped >= 256      ? 0
                              : w && mapped == 1 ? 8
                                                 : 4,
                              0};
        }
    }
    for (size_t i = 0; i < o->n;) {
        Byte *r = table + i * 18;
        int index = (int16_t)u16(r + 12);
        unsigned cls = r[16], aux = r[17], value = u32(r + 8);
        if (i + aux >= o->n)
            fail("invalid auxiliary record", o->path);
        Section *s = index > 0 ? section(o, index) : NULL;
        const char *name = coff_name(r, strings, false);
        unsigned type = 0;
        if (s && cls == 3 && !value && !strcmp(name, s->label)) {
            type = STT_SECTION;
            if (aux && u32(r + 18) && u32(r + 18) < s->used)
                s->used = u32(r + 18);
        } else if (s && (r[14] & 240) == 32)
            type = STT_FUNC;
        else if (s && (cls == 2 || cls == 3))
            type = STT_OBJECT;
        if (*name != '.' && !strncmp(name, prefix, strlen(prefix)))
            name += strlen(prefix);
        o->symbols[i] = (Symbol){name, value, 0, type, s ? index : 0, cls == 2 || cls == 105};
        i += 1 + aux;
    }
    // COFF does not store symbol sizes. Stop at the next symbol or the unpadded section length.
    if (image)
        for (size_t i = 0; i < o->n; i++) {
            Symbol *a = o->symbols + i;
            if (a->type != STT_OBJECT)
                continue;
            size_t end = section(o, a->index)->used;
            for (size_t j = 0; j < o->n; j++) {
                Symbol *z = o->symbols + j;
                if (z->index == a->index && (z->type == STT_OBJECT || z->type == STT_FUNC) &&
                    (z->value > a->value || (z->value == a->value && j > i)) && z->value < end)
                    end = z->value;
            }
            if (end > a->value)
                a->size = end - a->value;
        }
}
