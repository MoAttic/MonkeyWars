// SPDX-License-Identifier: GPL-3.0-or-later
// Build a resident image and ROM overlays from the target compiler's objects.
// All pointers in the binary image are guest addresses or stable callback tokens.
#define _GNU_SOURCE
#include "image_layout.h"
#include "image_object.h"
#include "qcommon/com_sha256.h"
#include <stdarg.h>
#include <sys/stat.h>

typedef NativeJson Json;
#define member NativeJson_Member
#define item NativeJson_At
#define length NativeJson_Size
#define string NativeJson_String
#define integer NativeJson_Integer
#define each(i, array) for (size_t i = 0; i < length(array); i++)
#define push(list, count, value)                                                                   \
    do {                                                                                           \
        if ((count) % 256 == 0)                                                                    \
            (list) = resize((list), (count) + 256, sizeof(*(list)));                               \
        (list)[(count)++] = (value);                                                               \
    } while (0)
#define BASE 0x80000000u
#define UNKNOWN UINT64_MAX
static char *format(const char *fmt, ...) {
    char *out;
    va_list args;
    va_start(args, fmt);
    if (vasprintf(&out, fmt, args) < 0)
        fail("cannot format", fmt);
    va_end(args);
    return out;
}
typedef struct Name Name;
struct Name {
    const char *text;
    Name *next, *replacement;
    bool pinned, function, defined, referenced, native_data, claimed, resolved, removed, stop, weak,
        bind, overlay;
    unsigned address, token;
    uint64_t rom;
    const char *refused;
};
typedef struct Target Target;
struct Target {
    Target *next;
    unsigned address;
    Name *function;
    uint64_t rom;
    bool record, removed;
};
enum { BUCKETS = 65536 };
static Name *hash[BUCKETS], **names;
static Target *targets[BUCKETS];
static size_t nnames;
static Name *lookup(const char *key) {
    unsigned h = 0;
    for (const unsigned char *p = (const unsigned char *)key; *p; p++)
        h = h * 31 + *p;
    Name **bucket = &hash[h % BUCKETS];
    for (Name *n = *bucket; n; n = n->next)
        if (!strcmp(n->text, key))
            return n;
    Name *n = allocate(1, sizeof(Name));
    if (!(n->text = strdup(key)))
        fail("allocation failed", key);
    n->rom = UNKNOWN;
    n->next = *bucket;
    *bucket = n;
    push(names, nnames, n);
    return n;
}
static int order_name(const void *a, const void *b) {
    return strcmp((*(Name *const *)a)->text, (*(Name *const *)b)->text);
}
static Target *target(unsigned addr, bool create) {
    Target **slot = &targets[(addr >> 2) % BUCKETS];
    for (Target *t = *slot; t; t = t->next)
        if (t->address == addr)
            return t;
    if (!create)
        return NULL;
    Target *t = allocate(1, sizeof(Target));
    *t = (Target){.next = *slot, .address = addr, .rom = UNKNOWN};
    *slot = t;
    return t;
}
static Json *project, *report, *code_words, *failed, *mixed;
static Placement *layout;
static size_t nlayout;
static Bytes cart, blob;
static bool wide, coff, has_class;
static unsigned ram;
static bool kuseg(unsigned v) {
    return v >= 0x10000 && v < 0x800000;
}
static void facts(const char *source, const char *version) {
    for (int alias = 0; alias < 2; alias++) {
        char *path =
            format("%s/versions/%s/%s.txt", source, version, alias ? "aliases" : "symbol_addrs");
        char *text = read_text(path, true);
        if (!text)
            continue;
        for (char *line = strtok(text, "\n"); line; line = strtok(NULL, "\n")) {
            char *key = line + strspn(line, " \t"), *end = key;
            while (isalnum((unsigned char)*end) || *end == '_')
                end++;
            char *eq = end + strspn(end, " \t");
            if (end == key || *eq != '=')
                continue;
            char *start = eq + 1 + strspn(eq + 1, " \t"), *after;
            if (strncmp(start, "0x", 2))
                continue;
            unsigned long addr = strtoul(start, &after, 16);
            if (*after != ';' || addr > UINT32_MAX)
                continue;
            *end = 0;
            Name *n = lookup(key);
            if (n->pinned && n->address != addr)
                fail("conflicting pinned address", key);
            n->pinned = true;
            n->address = addr;
            n->function = strstr(after, "type:func") != NULL;
            char *rom = strstr(after, "rom:0x");
            if (rom)
                n->rom = strtoul(rom + 4, NULL, 16);
        }
        free(path);
        free(text);
    }
    const char *groups[] = {"data", "bindings", "stops"};
    for (size_t k = 0; k < 3; k++) {
        Json *group = member(project, groups[k]);
        each(i, group) {
            Name *n = lookup(NativeJson_KeyAt(group, i, NULL));
            n->claimed = true;
            if (k)
                n->resolved = true;
        }
    }
    Json *removed = member(project, "audio_release_excluded"),
         *repl = member(project, "audio_release_replacements");
    each(i, removed) lookup(str(item(removed, i)))->removed = true;
    each(i, repl) {
        Name *n = lookup(NativeJson_KeyAt(repl, i, NULL));
        n->replacement = lookup(str(item(repl, i)));
        n->replacement->resolved = true;
    }
}
static void index_targets(void) {
    qsort(names, nnames, sizeof(Name *), order_name);
    for (size_t i = 0; i < nnames; i++) {
        Name *n = names[i];
        if (!n->function)
            continue;
        Target *t = target(n->address, true);
        t->removed |= n->removed;
        if (n->address < BASE)
            continue;
        if (!t->function || (!t->function->resolved && n->resolved))
            t->function = n;
        if (n->rom != UNKNOWN)
            t->rom = n->rom;
    }
    for (size_t i = 0; i < nnames; i++) {
        Name *n = names[i];
        if (n->function || !kuseg(n->address))
            continue;
        Target *t = target(n->address | BASE, false);
        if (t && t->function)
            n->function = true;
        else
            target(n->address, true)->record = true;
    }
}
static Name *audio_target(Name *n) {
    if (n->replacement)
        return n->replacement;
    Target *t = target(n->address, false);
    if (n->removed || (t && t->removed))
        fail("SDK-free image retains an unsupported audio reference", n->text);
    return n;
}
static unsigned be32(Byte *p) {
    return ((unsigned)p[0] << 24) + (p[1] << 16) + (p[2] << 8) + p[3];
}
static bool alu(unsigned word) {
    unsigned op = word >> 26, f = word & 63;
    if (op)
        return (8 <= op && op <= 15) || op == 24 || op == 25;
    return f == 0 || f == 2 || f == 3 || f == 4 || f == 6 || f == 7 || (16 <= f && f <= 19) ||
           (24 <= f && f <= 39) || (42 <= f && f <= 47) || f == 56 || f == 58 || f == 59 ||
           f == 60 || f == 62 || f == 63;
}
// A scheduled entry may skip up to four register-only instructions.
static Name *entry(unsigned word) {
    if (!cart.data || !kuseg(word) || word % 4)
        return NULL;
    for (unsigned d = 0; d <= 16; d += 4) {
        Target *t = target((word | BASE) - d, false);
        if (!t || t->rom == UNKNOWN)
            continue;
        if (!d || t->rom > cart.size || d > cart.size - t->rom)
            return NULL;
        for (unsigned k = 0; k < d; k += 4)
            if (!alu(be32(cart.data + t->rom + k)))
                return NULL;
        return t->function;
    }
    return NULL;
}
static Name *code_at(size_t at, const char **kind) {
    if (at > cart.size || cart.size - at < 4)
        return NULL;
    unsigned word = be32(cart.data + at);
    if (word < BASE && !kuseg(word))
        return NULL;
    if (at >= 4) {
        Byte head = cart.data[at - 4];
        if ((head >= 1 && head <= 7) || head >= 0xd3)
            return NULL;
    }
    Target *t = target(word | BASE, false);
    if (t && t->function) {
        *kind = "exact";
        return t->function;
    }
    t = target(word, false);
    if (t && t->record)
        return NULL;
    *kind = "entry";
    return entry(word);
}
static bool near_pointer(size_t at) {
    for (int d = -24; d <= 24; d += 4) {
        size_t p = at + d;
        if (!d || p > cart.size || cart.size - p < 4)
            continue;
        unsigned w = be32(cart.data + p);
        const char *kind;
        if ((w >= BASE && w < 0x80800000) || code_at(p, &kind))
            return true;
    }
    return false;
}
typedef struct {
    Name *name;
    Json *row;
    size_t bytes;
    uint64_t rom, guest;
    Byte *data;
    bool raw;
} Load;
static Load *loads;
static size_t nloads;
static int order_load(const void *a, const void *b) {
    return strcmp(((const Load *)a)->name->text, ((const Load *)b)->name->text);
}
static void verify(Bytes b, const char *expected, const char *what) {
    char digest[65];
    Com_SHA256(b.data, b.size, digest);
    if (strcmp(digest, expected))
        fail(what, expected);
}
static void read_loads(const char *version) {
    Json *rows = member(project, "loads");
    bool typed = false;
    each(i, rows) {
        Json *r = item(rows, i);
        if (!NativeJson_GetBool(member(r, "replaces_image")))
            continue;
        const char *key = str(member(r, "symbol"));
        Name *n = lookup(key);
        bool overlay = member(r, "guest") != NULL;
        unsigned guest =
                     address(overlay ? member(r, "guest") : member(member(project, "data"), key)),
                 rom = address(member(r, "rom"));
        long long size = NativeJson_GetInteger(member(r, "bytes"));
        bool raw = !strcmp(str(member(r, "kind")), "raw");
        if ((raw && !NativeJson_GetBool(member(r, "verified_cart")) && !member(r, "recipe")) ||
            size <= 0 || size > UINT32_MAX || !n->pinned || n->function || n->address != guest ||
            (n->rom != UNKNOWN && n->rom != rom) || n->defined)
            fail("invalid cartridge image replacement", key);
        typed |= !raw;
        Load l = {n, r, size, rom, overlay ? UNKNOWN : guest, NULL, raw};
        push(loads, nloads, l);
    }
    if (nloads)
        qsort(loads, nloads, sizeof(Load), order_load);
    for (size_t i = 1; i < nloads; i++)
        if (loads[i - 1].name == loads[i].name)
            fail("duplicate cartridge image replacement", loads[i].name->text);
    if (typed && cart.data) {
        Json *dumps = array(project, "dumps");
        each(i, dumps) {
            Json *d = item(dumps, i);
            if (!strcmp(version, str(member(d, "id")))) {
                verify(cart, str(member(d, "sha256")),
                       "typed image replacements require the verified base cartridge");
                return;
            }
        }
        fail("missing cartridge hash", version);
    }
}
static void check_replacement(Load *l, Byte *data) {
    const char *name = l->name->text;
    Json *r = l->row;
    size_t prefix_size = 0;
    const char *kind = str(member(r, "kind"));
    bool five = !strcmp(name, "g_huffmanFiveZeroRuns"),
         nine = !strcmp(name, "g_huffmanNineZeroRuns");
    if (member(r, "raw_prefix_bytes") || five || nine) {
        if (!(five || nine) || NativeJson_GetInteger(member(r, "raw_prefix_bytes")) != 16 ||
            strcmp(kind, "u32") || member(r, "fields") ||
            !NativeJson_GetBool(member(r, "verified_cart")) || member(r, "recipe") ||
            strcmp(str(member(project, "version")), "us-rev1") ||
            !length(member(project, "audio_release_replacements")) ||
            l->guest != (five ? 0x800d9fa8 : 0x800db06c) || l->rom != (five ? 0xdaba8 : 0xdbc6c) ||
            l->bytes != (five ? 2200 : 3960) ||
            strcmp(str(member(r, "typed_sha256")),
                   five ? "414461a57a8dfa92ac1a55fcd46e3daa8cf58d2dcef65ff9fa35c04d15b4db16"
                        : "4bacaac479a40af8b396141d75a5891775536c856718eadf43fc04451565a11c"))
            fail("invalid raw prefix replacement", name);
        prefix_size = 16;
    }
    l->data = data;
    Byte *source = cart.data ? span(cart, l->rom, l->bytes) : NULL;
    if (source && memcmp(source, data, l->raw ? l->bytes : prefix_size))
        fail("cartridge image replacement changed", name);
    if (l->raw)
        return;
    if (!NativeJson_GetBool(member(r, "verified_cart")) || member(r, "recipe"))
        fail("invalid typed cartridge replacement", name);
    const char *fields = !strcmp(kind, "u16")      ? "2"
                         : !strcmp(kind, "u32")    ? "4"
                         : !strcmp(kind, "fields") ? str(member(r, "fields"))
                                                   : NULL;
    char pattern[64] = {0};
    size_t count = 0, stride = 0;
    if (!fields)
        fail("invalid typed cartridge replacement", name);
    for (; *fields; fields++) {
        if (*fields == ' ')
            continue;
        if (*fields < '1' || *fields > '8' || count >= 63)
            fail("invalid layout", name);
        pattern[count++] = *fields;
        stride += *fields - '0';
    }
    if (!stride || l->bytes <= prefix_size || (l->bytes - prefix_size) % stride)
        fail("partial typed cartridge replacement", name);
    char *header =
        format("%s:%s:%s%s:", name, str(member(r, "rom")), prefix_size ? "raw16+" : "", pattern);
    size_t n = strlen(header);
    Byte *bytes = resize(header, n + l->bytes, 1);
    memcpy(bytes + n, data, l->bytes);
    verify((Bytes){bytes, n + l->bytes}, str(member(r, "typed_sha256")),
           "typed cartridge initializer changed");
    free(bytes);
    if (source)
        for (size_t i = prefix_size; i < l->bytes;) {
            for (size_t j = 0; j < count; j++) {
                unsigned width = pattern[j] - '0';
                for (unsigned k = 0; k < width; k++)
                    if (source[i + width - 1 - k] != data[i + k])
                        fail("typed cartridge conversion differs", name);
                i += width;
            }
        }
}
static void finish_loads(void) {
    if (!nloads)
        return;
    Bytes all = {0};
    for (size_t i = 0; i < nloads; i++) {
        Load *l = loads + i;
        if (!l->data)
            fail("missing cartridge image replacement", l->name->text);
        if (!l->raw)
            continue;
        all.data = resize(all.data, all.size + l->bytes, 1);
        memcpy(all.data + all.size, l->data, l->bytes);
        all.size += l->bytes;
    }
    verify(all, str(member(project, "release_image_sha256")),
           "reviewed cartridge image bytes changed");
    free(all.data);
}

typedef struct {
    Name *name;
    Object *object;
    Symbol *symbol;
    uint64_t start, rom;
    bool overlay, placeholder;
} Data;
static Data *objects;
static size_t nobjects;
static regex_t placeholder;
static void place(Object *o) {
    size_t len = strlen(o->path);
    Placement *row = NULL;
    for (size_t i = 0; i < nlayout; i++) {
        if (!layout[i].initialized)
            continue;
        size_t size = strlen(layout[i].name);
        if (len >= size + 3 && o->path[len - size - 3] == '/' &&
            !memcmp(o->path + len - size - 2, layout[i].name, size) &&
            !strcmp(o->path + len - 2, ".o")) {
            row = layout + i;
            break;
        }
    }
    bool code = false;
    for (size_t i = 0; i < o->n; i++) {
        Symbol *s = o->symbols + i;
        if (s->type == STT_FUNC && s->index)
            code = true;
        if (s->type != STT_OBJECT || !s->index || s->index >= o->count || !s->size)
            continue;
        Section *sec = section(o, s->index);
        if (!sec->data)
            continue;
        Name *n = lookup(s->name);
        Data obj = {n,
                    o,
                    s,
                    n->address,
                    n->rom,
                    row && row->overlay,
                    !regexec(&placeholder, s->name, 0, NULL, 0)};
        if (!n->pinned || n->function)
            n->refused = "no pinned original data address";
        else if (obj.overlay) {
            uint64_t expected = row->lma + n->address - row->vma;
            if (!sec->bytes.data)
                n->refused = "overlay bss has no ROM bytes";
            else if (obj.placeholder)
                n->refused = "untyped emitter placeholder: the overlay keeps its ROM bytes";
            else if (n->address < row->vma)
                n->refused = "pinned below its overlay section";
            else if (n->rom != UNKNOWN && n->rom != expected)
                n->refused = "overlay ROM offset differs from its rom fact";
            else {
                obj.start = obj.rom = expected;
                push(objects, nobjects, obj);
            }
        } else if (n->address < BASE || s->size > ram || n->address - BASE > ram - s->size)
            n->refused = "outside mapped RDRAM";
        else {
            if (obj.rom == UNKNOWN && row && n->address >= row->vma)
                obj.rom = row->lma + n->address - row->vma;
            push(objects, nobjects, obj);
        }
    }
    if (code)
        append(mixed, string(o->path));
}
static void read_objects(const char *list, bool image) {
    char *paths = read_text(list, false);
    for (char *path = strtok(paths, "\r\n"); path; path = strtok(NULL, "\r\n")) {
        Object *o = allocate(1, sizeof(Object));
        o->path = path;
        o->file = read_binary(path);
        if (image && !o->file.size) {
            append(failed, string(path));
            free(o->file.data);
            free(o);
            continue;
        }
        if (!memcmp(span(o->file, 0, 4), ELFMAG, 4))
            read_elf(o, image);
        else
            read_coff(o, image);
        if (has_class && wide != o->wide)
            fail("ELF32 and ELF64 objects cannot share one image", path);
        has_class = true;
        wide = o->wide;
        if (image) {
            place(o);
            continue;
        }
        for (size_t i = 0; i < o->n; i++) {
            Symbol *s = o->symbols + i;
            if (!s->global || !s->name || !*s->name)
                continue;
            Name *n = lookup(s->name);
            if (!s->index)
                n->referenced = true;
            else {
                n->defined = n->resolved = true;
                n->native_data |= s->type == STT_OBJECT;
            }
        }
        free(o->file.data);
        free(o->symbols);
        free(o->sections);
        free(o);
    }
    if (!image)
        free(paths);
}
static int order_data(const void *a, const void *b) {
    const Data *x = a, *y = b;
    if (x->overlay != y->overlay)
        return x->overlay ? 1 : -1;
    if (x->start != y->start)
        return x->start < y->start ? -1 : 1;
    return strcmp(x->name->text, y->name->text);
}
static void reject_overlap(void) {
    if (nobjects)
        qsort(objects, nobjects, sizeof(Data), order_data);
    for (size_t i = 0; i < nobjects; i++) {
        Data *a = objects + i;
        for (size_t j = i + 1; j < nobjects; j++) {
            Data *b = objects + j;
            if (a->overlay != b->overlay || a->start + a->symbol->size <= b->start)
                break;
            a->name->refused = format("native extent overlaps %s", b->name->text);
            if ((!wide || a->start == b->start) && !b->name->refused)
                b->name->refused = format("native extent overlapped by %s", a->name->text);
        }
    }
}
typedef struct {
    size_t at;
    unsigned width;
    Name *name;
    int64_t addend;
} Patch;
typedef struct {
    uint64_t start;
    size_t offset, size;
} Extent;
typedef struct {
    Extent *rows;
    size_t count;
} Runs;
static Runs resident, rom_runs;
static Patch *patches;
static size_t npatches, imaged, callbacks;
static void extend(Runs *r, uint64_t start, size_t size) {
    if (r->count) {
        Extent *last = r->rows + r->count - 1;
        if (last->start + last->size == start && last->offset + last->size == blob.size) {
            last->size += size;
            return;
        }
    }
    Extent row = {start, blob.size, size};
    push(r->rows, r->count, row);
}
static bool covered(uint64_t addr) {
    for (size_t i = 0; i < resident.count; i++) {
        Extent e = resident.rows[i];
        if (addr >= e.start && addr - e.start < e.size)
            return true;
    }
    for (size_t i = 0; i < nloads; i++)
        if (addr >= loads[i].guest && addr - loads[i].guest < loads[i].bytes)
            return true;
    return false;
}
static void put(Byte *dest, unsigned value, unsigned width) {
    for (unsigned i = 0; i < width; i++) {
        dest[i] = value & 255;
        value >>= 8;
    }
}
static const char *apply(Object *o, Rel r, Byte *p, size_t at) {
    if (r.symbol >= o->n || !o->symbols[r.symbol].name)
        fail("invalid relocation index", o->path);
    Symbol *s = o->symbols + r.symbol;
    int64_t addend = o->wide && !o->coff ? r.addend
                     : r.width == 8      ? (int64_t)u64(p)
                                         : (int32_t)u32(p);
    const char *missing = "pointer to a name without a pinned address or native definition";
    if (s->type == STT_SECTION) {
        for (size_t i = 0; i < o->n; i++) {
            Symbol *v = o->symbols + i;
            if (v->type != STT_OBJECT || v->index != s->index || addend < 0 ||
                (uint64_t)addend < v->value ||
                (uint64_t)addend - v->value >= (v->size ? v->size : 1))
                continue;
            Name *n = lookup(v->name);
            if (!n->pinned || n->function)
                continue;
            put(p, n->address + (uint64_t)addend - v->value, r.width);
            return NULL;
        }
        return missing;
    }
    Name *n = audio_target(lookup(s->name));
    if ((addend && n->address >= 0x10000 && n->address < 0x08000000) ||
        (!n->resolved && n->pinned && !n->function)) {
        put(p, n->address + (uint64_t)addend, r.width);
        return NULL;
    }
    if (!n->resolved) {
        if (!n->function)
            return missing;
        if (n->address < BASE) {
            Target *t = target(n->address | BASE, false);
            Name *fn = t && t->function ? t->function : entry(n->address);
            if (fn)
                n = audio_target(fn);
        }
        n->stop = !n->resolved;
    }
    if (wide && addend)
        return "callback word with a code offset";
    if (wide && n->native_data)
        return "pointer to a native data object has no guest address";
    Patch patch = {at, r.width, n, addend};
    push(patches, npatches, patch);
    return NULL;
}
static void raw_code(Data *obj, Byte *data, Byte *taken) {
    if (!cart.data || obj->rom >= cart.size)
        return;
    for (size_t off = (-obj->start) & 3; off + 4 <= obj->symbol->size; off += 4) {
        size_t at = obj->rom + off;
        if (taken[off] || at + 4 > cart.size)
            continue;
        unsigned word = u32(data + off);
        if (word != be32(cart.data + at))
            continue;
        const char *kind;
        Name *n = code_at(at, &kind);
        if (!n || (word < BASE && !(word & 4095) && !near_pointer(at)))
            continue;
        n = audio_target(n);
        n->stop = !n->resolved;
        Patch p = {blob.size + off, 4, n, 0};
        push(patches, npatches, p);
        Json *row = NativeJson_Object();
        set(row, "symbol", string(obj->name->text));
        set(row, "address", string(format("0x%08lx", (unsigned long)(obj->start + off))));
        set(row, "rom", string(format("0x%zx", at)));
        set(row, "word", string(format("0x%08x", word)));
        set(row, "function", string(n->text));
        set(row, "class", string(kind));
        append(code_words, row);
    }
}
static void include(Data *obj) {
    Name *n = obj->name;
    if (n->refused)
        return;
    Symbol *s = obj->symbol;
    Section *sec = section(obj->object, s->index);
    size_t size = s->size;
    if (size > UINT32_MAX || s->value > sec->bytes.size || size > sec->bytes.size - s->value)
        fail("object symbol outside section", n->text);
    Byte *data = allocate(size, 1), *taken = allocate(size, 1);
    if (sec->bytes.data)
        memcpy(data, sec->bytes.data + s->value, size);
    size_t first = npatches;
    Load *load = NULL;
    for (size_t i = 0; i < nloads; i++)
        if (loads[i].name == n) {
            load = loads + i;
            break;
        }
    n->overlay = obj->overlay;
    if (!load)
        for (size_t i = 0; i < nloads; i++) {
            Load *l = loads + i;
            if ((!obj->overlay && l->guest != UNKNOWN && obj->start < l->guest + l->bytes &&
                 l->guest < obj->start + size) ||
                (obj->rom != UNKNOWN && obj->rom < l->rom + l->bytes && l->rom < obj->rom + size))
                fail("image overlaps a cartridge load", n->text);
        }
    for (size_t i = 0; i < sec->count; i++) {
        Rel r = sec->rel[i];
        if (r.offset < s->value || r.offset - s->value >= size)
            continue;
        if (load)
            fail("cartridge image replacement changed", n->text);
        size_t off = r.offset - s->value;
        if (!r.width || r.width > size - off)
            n->refused = format("unsupported relocation kind %u", r.kind);
        else {
            taken[off] = 1;
            if (r.width == 8)
                taken[off + 4] = 1;
            n->refused = apply(obj->object, r, data + off, blob.size + off);
        }
        if (n->refused) {
            npatches = first;
            free(data);
            free(taken);
            return;
        }
    }
    raw_code(obj, data, taken);
    free(taken);
    if (load) {
        if (load->bytes != size || load->rom != obj->rom ||
            load->guest != (obj->overlay ? UNKNOWN : obj->start) || !sec->bytes.data ||
            first != npatches)
            fail("cartridge image replacement changed", n->text);
        check_replacement(load, data);
        return;
    }
    if (!obj->overlay)
        extend(&resident, obj->start, size);
    if (obj->rom != UNKNOWN && !obj->placeholder)
        extend(&rom_runs, obj->rom, size);
    blob.data = resize(blob.data, blob.size + size, 1);
    memcpy(blob.data + blob.size, data, size);
    blob.size += size;
    free(data);
    imaged++;
}
static int order_patch(const void *a, const void *b) {
    const Patch *x = a, *y = b;
    return (x->at > y->at) - (x->at < y->at);
}
static void bind_names(void) {
    if (npatches)
        qsort(patches, npatches, sizeof(Patch), order_patch);
    if (wide)
        for (size_t i = 0; i < npatches; i++)
            patches[i].name->token = 1;
    qsort(names, nnames, sizeof(Name *), order_name);
    for (size_t i = 0; i < nnames; i++) {
        Name *n = names[i];
        if (n->token) {
            if (++callbacks > 0xffffff)
                fail("too many callback targets", n->text);
            n->token = 0xcb000000 | callbacks;
        }
        if (n->referenced && !n->defined && !n->claimed && !n->stop) {
            n->bind = n->pinned && !n->function && covered(n->address);
            n->weak = !n->removed && !strncmp(n->text, "func_", 5) && n->function;
        }
    }
    if (wide)
        for (size_t i = 0; i < npatches; i++) {
            Patch p = patches[i];
            put(span(blob, p.at, p.width), p.name->token, p.width);
        }
}
static FILE *output(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f)
        fail("cannot create", path);
    return f;
}
static void finish(FILE *f) {
    if (ferror(f) || fclose(f))
        fail("cannot write", "image output");
}
static void emit_asm(FILE *c, const char *binary, bool android) {
    fprintf(c, "__asm__(\n");
    if (coff)
        fprintf(c, "    \".section .rdata$native_boot_image,\\\"dr\\\"\\n\"\n");
    else if (android)
        fprintf(c, "    \".section .data.rel.ro.native_boot_image,\\\"aw\\\"\\n\"\n");
    else
        fprintf(c, "    \".section .rodata.native_boot_image,\\\"a\\\"\\n\"\n");
    const char *p = coff ? prefix : "";
    fprintf(c,
            "    \".globl %snative_boot_image_bytes\\n\"\n    \".balign 4\\n\"\n    "
            "\"%snative_boot_image_bytes:\\n\"\n",
            p, p);
    size_t cursor = 0;
    for (size_t i = 0; i <= (wide ? 0 : npatches); i++) {
        size_t off = (wide || i == npatches) ? blob.size : patches[i].at;
        if (off > cursor)
            fprintf(c, "    \".incbin \\\"%s\\\", %zu, %zu\\n\"\n", binary, cursor, off - cursor);
        if (wide || i == npatches)
            break;
        Patch a = patches[i];
        fprintf(c, "    \".long %s%s", prefix, a.name->text);
        if (a.addend)
            fprintf(c, "%+lld", (long long)a.addend);
        fprintf(c, "\\n\"\n");
        cursor = off + 4;
    }
    fprintf(c, "    \"%s\\n\"\n);\n", coff ? ".text" : ".previous");
}
static void emit(const char *directory) {
    if (mkdir(directory, 0777) && errno != EEXIST)
        fail("cannot create", directory);
    if (chdir(directory))
        fail("cannot enter", directory);
    FILE *bin = output("image.bin");
    if (blob.size && fwrite(blob.data, 1, blob.size, bin) != blob.size)
        fail("cannot write", "image.bin");
    finish(bin);
    char *binary = realpath("image.bin", NULL);
    if (!binary || strpbrk(binary, "\"\\\r\n"))
        fail("unsupported image path", directory);
    FILE *c = output("image.c"), *ld = output("image.ld");
    fprintf(c, "/* Generated original data image: bytes and pointer words of the fetched source "
               "objects. */\n#include \"boot.h\"\n");
    if (wide)
        fprintf(c, "#include \"core/n64c_memory.h\"\n");
    fprintf(c, "extern long long n64c_boot_missing(const char *);\n");
    if (!coff) {
        if (!wide) {
            fprintf(c, "#ifdef __ANDROID__\n/* The image holds pointer words: in a shared library "
                       "they are relocated, so the section is writable\n   (bionic refuses a "
                       "library with text relocations). */\n");
            emit_asm(c, binary, true);
            fprintf(c, "#else\n");
        }
        emit_asm(c, binary, false);
        if (!wide)
            fprintf(c, "#endif\n");
    }
    Json *overlay = NativeJson_Array(), *rom = NativeJson_Array(), *stops = NativeJson_Array(),
         *bound = NativeJson_Array(), *refused = NativeJson_Object(), *weak = NativeJson_Array(),
         *tokens = NativeJson_Object();
    for (size_t i = 0; i < nnames; i++) {
        Name *n = names[i];
        if (n->refused)
            set(refused, n->text, string(n->refused));
        else if (n->overlay)
            append(overlay, string(n->text));
        if (n->bind) {
            append(bound, string(n->text));
            fprintf(ld, "%s%s = 0x%08x;\n", prefix, n->text, n->address);
        }
        if (n->token) {
            set(tokens, n->text, string(format("0x%08x", n->token)));
            fprintf(c, "extern long long %s(void);\n", n->text);
        }
        if (n->stop)
            append(stops, string(n->text));
        if (n->weak)
            append(weak, string(n->text));
    }
    fprintf(ld, "SECTIONS {} INSERT AFTER .text;\n");
    finish(ld);
    each(i, stops) {
        const char *name = str(item(stops, i));
        fprintf(c, "long long %s(void) { return n64c_boot_missing(\"%s\"); }\n", name, name);
    }
    if (!coff)
        each(i, weak) {
            const char *name = str(item(weak, i));
            fprintf(
                c,
                "__attribute__((weak)) long long %s(void) { return n64c_boot_missing(\"%s\"); }\n",
                name, name);
        }
    fprintf(c, "const NativeBootImage native_boot_image[] = {\n");
    for (size_t i = 0; i < resident.count; i++) {
        Extent e = resident.rows[i];
        fprintf(c, "    {%uu, %zuu, %zuu},\n", (unsigned)(e.start - BASE), e.offset, e.size);
    }
    fprintf(c, "    {0u, 0u, 0u}\n};\nconst size_t native_boot_image_count = %zu;\n", resident.count);
    fprintf(c, "const NativeBootRomImage n64c_boot_rom_image[] = {\n");
    for (size_t i = 0; i < rom_runs.count; i++) {
        Extent e = rom_runs.rows[i];
        fprintf(c, "    {0x%lxu, %zuu, %zuu},\n", (unsigned long)e.start, e.offset, e.size);
        Json *row = NativeJson_Array();
        append(row, string(format("0x%lx", (unsigned long)e.start)));
        append(row, integer(e.size));
        append(rom, row);
    }
    fprintf(c, "    {0u, 0u, 0u}\n};\nconst size_t native_boot_rom_image_count = %zu;\n",
            rom_runs.count);
    if (wide) {
        fprintf(c, "const N64cCallbackEntry n64c_boot_callbacks[] = {\n");
        for (size_t i = 0; i < nnames; i++)
            if (names[i]->token)
                fprintf(c, "    {0x%08Xu, (N64cCallbackFn)%s},\n", names[i]->token, names[i]->text);
        fprintf(c, "    {0u, 0},\n};\nconst size_t n64c_boot_callback_count = %zu;\n", callbacks);
        fprintf(c, "const N64cCallbackSlot n64c_boot_callback_slots[] = {\n");
        for (size_t i = 0; i < npatches; i++) {
            Patch p = patches[i];
            fprintf(c, "    {%zuu, %uu, 0x%08Xu},\n", p.at, p.width, p.name->token);
        }
        fprintf(c, "    {0u, 0u, 0u}\n};\nconst size_t n64c_boot_callback_slot_count = %zu;\n",
                npatches);
        set(report, "elf_class", integer(64));
        set(report, "callbacks", tokens);
        set(report, "callback_slots", integer(npatches));
    }
    if (coff)
        emit_asm(c, binary, false);
    finish(c);
    set(report, "symbols", integer(imaged));
    set(report, "bytes", integer(blob.size));
    set(report, "extents", integer(resident.count));
    set(report, "relocated_words", integer(wide ? 0 : npatches));
    set(report, "overlay_symbols", overlay);
    set(report, "rom_extents", rom);
    set(report, "failed_units", failed);
    set(report, "code_units", mixed);
    set(report, "function_stops", stops);
    set(report, "bound", bound);
    set(report, "refused", refused);
    set(report, "rom_checked", NativeJson_Bool(cart.data != NULL));
    set(report, "code_words", code_words);
    set(report, "weak_stops", weak);
    FILE *out = output("image.json");
    char *text = NativeJson_Dump(report, 1, NULL);
    if (!text)
        fail("cannot serialize", "image.json");
    fprintf(out, "%s\n", text);
    finish(out);
}
int main(int argc, char **argv) {
    const char *manifest = NULL, *source = NULL, *inputs = NULL, *linked = NULL, *directory = NULL;
    for (int i = 1; i < argc; i += 2) {
        if (i + 1 == argc)
            fail("missing value", argv[i]);
        const char *v = argv[i + 1];
        if (!strcmp(argv[i], "--source"))
            source = v;
        else if (!strcmp(argv[i], "--manifest"))
            manifest = v;
        else if (!strcmp(argv[i], "--objects"))
            inputs = v;
        else if (!strcmp(argv[i], "--linked"))
            linked = v;
        else if (!strcmp(argv[i], "--output"))
            directory = v;
        else if (!strcmp(argv[i], "--rom"))
            cart = read_binary(v);
        else
            fail("unknown option", argv[i]);
    }
    if (!manifest || !source || !inputs || !linked || !directory)
        fail("missing argument", "expected source, manifest, objects, linked and output");
    prefix = getenv("N64C_SYMBOL_PREFIX");
    if (!prefix)
        prefix = "";
    const char *flag = getenv("N64C_COFF");
    coff = *prefix || (flag && *flag && strcmp(flag, "0"));
    if (regcomp(&placeholder,
                "^(D_(blob|auto)_[[:alnum:]_]+|D_d[0-9]+_[0-9a-f]+|func_[[:alnum:]_]+)$",
                REG_EXTENDED | REG_NOSUB))
        fail("cannot compile", "placeholder pattern");
    project = document(manifest);
    report = NativeJson_Object();
    failed = NativeJson_Array();
    mixed = NativeJson_Array();
    code_words = NativeJson_Array();
    ram = address(member(project, "rdram_bytes"));
    const char *version = str(member(project, "version"));
    nlayout = placements(document(format("%s/layout.json", source)), version, &layout);
    facts(source, version);
    read_objects(linked, false);
    read_loads(version);
    read_objects(inputs, true);
    index_targets();
    reject_overlap();
    for (size_t i = 0; i < nobjects; i++)
        include(objects + i);
    finish_loads();
    bind_names();
    emit(directory);
    return 0;
}
