/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Native C11 cartridge code-word and native-data gate for the built boot image. */
#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TOKEN_TAG 0xCB000000u

typedef struct {
    uint32_t start;
    uint32_t offset;
    uint32_t size;
} Extent;

typedef struct {
    uint32_t offset;
    char *symbol;
} Reloc;

typedef struct {
    char *rom;
    char *rom_key;
    int has_addr;
    uint32_t addr;
    uint32_t word;
    char *target;
    char *container;
} Row;

typedef struct {
    char *name;
    uint32_t addr;
    int is_func;
} Pin;

typedef struct {
    char *name;
    uint32_t size;
} NativeSym;

static void *xmalloc(size_t n) {
    void *p = malloc(n ? n : 1);
    if (!p) { fprintf(stderr, "codewords: out of memory\n"); exit(2); }
    return p;
}

static void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n ? n : 1);
    if (!q) { fprintf(stderr, "codewords: out of memory\n"); exit(2); }
    return q;
}

static char *xstrdup(const char *s) {
    size_t n = strlen(s) + 1;
    char *p = (char *)xmalloc(n);
    memcpy(p, s, n);
    return p;
}

static char *read_file_all(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "codewords: cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    rewind(f);
    if (sz < 0) { fclose(f); exit(2); }
    char *buf = (char *)xmalloc((size_t)sz + 1);
    if (sz > 0 && fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
        fclose(f);
        fprintf(stderr, "codewords: read error on %s\n", path);
        exit(2);
    }
    buf[sz] = '\0';
    fclose(f);
    if (out_len) *out_len = (size_t)sz;
    return buf;
}

static char *canonical_key(const char *text) {
    char buf[128];
    size_t pos = 0;
    const char *p = text;
    while (*p && isspace((unsigned char)*p)) p++;
    while (*p) {
        char *end = NULL;
        unsigned long v = strtoul(p, &end, 16);
        if (end == p) break;
        if (pos > 0 && pos + 1 < sizeof(buf)) buf[pos++] = '+';
        pos += (size_t)snprintf(buf + pos, sizeof(buf) - pos, "0x%lx", v);
        p = end;
        if (*p == '+') p++;
        else break;
    }
    return xstrdup(buf);
}

static int cmp_extent(const void *a, const void *b) {
    uint32_t sa = ((const Extent *)a)->start;
    uint32_t sb = ((const Extent *)b)->start;
    return (sa > sb) - (sa < sb);
}

static int cmp_reloc(const void *a, const void *b) {
    uint32_t oa = ((const Reloc *)a)->offset;
    uint32_t ob = ((const Reloc *)b)->offset;
    return (oa > ob) - (oa < ob);
}

static int cmp_pin_addr(const void *a, const void *b) {
    uint32_t aa = ((const Pin *)a)->addr;
    uint32_t ab = ((const Pin *)b)->addr;
    if (aa != ab) return (aa > ab) - (aa < ab);
    return strcmp(((const Pin *)a)->name, ((const Pin *)b)->name);
}

static int cmp_native_sym(const void *a, const void *b) {
    return strcmp(((const NativeSym *)a)->name, ((const NativeSym *)b)->name);
}

static const char *find_reloc(const Reloc *rels, size_t n, uint32_t off) {
    size_t lo = 0, hi = n;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (rels[mid].offset < off) lo = mid + 1;
        else if (rels[mid].offset > off) hi = mid;
        else return rels[mid].symbol;
    }
    return NULL;
}

static int locate_extent(uint32_t key, const Extent *exts, size_t n, uint32_t *out_off) {
    size_t lo = 0, hi = n;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (exts[mid].start <= key) lo = mid + 1;
        else hi = mid;
    }
    if (lo == 0) return 0;
    const Extent *e = &exts[lo - 1];
    if (key >= e->start && (uint64_t)key + 4 <= (uint64_t)e->start + (uint64_t)e->size) {
        *out_off = e->offset + (key - e->start);
        return 1;
    }
    return 0;
}

static int is_placed_addr(uint32_t addr, const Extent *ram, size_t n) {
    uint32_t key = addr & 0x1FFFFFFFu;
    size_t lo = 0, hi = n;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (ram[mid].start <= key) lo = mid + 1;
        else hi = mid;
    }
    if (lo == 0) return 0;
    const Extent *e = &ram[lo - 1];
    return key >= e->start && key < e->start + e->size;
}

static void parse_extents(const char *text, const char *array_name, Extent **out, size_t *out_n) {
    char marker[128];
    snprintf(marker, sizeof(marker), "%s[] = {", array_name);
    const char *p = strstr(text, marker);
    *out = NULL;
    *out_n = 0;
    if (!p) return;
    p += strlen(marker);
    const char *end = strstr(p, "};");
    if (!end) return;
    size_t cap = 0;
    while (p < end) {
        const char *lb = strchr(p, '{');
        if (!lb || lb >= end) break;
        char *e1 = NULL, *e2 = NULL, *e3 = NULL;
        unsigned long a = strtoul(lb + 1, &e1, 0);
        if (!e1 || *e1 != 'u') { p = lb + 1; continue; }
        const char *c1 = strchr(e1, ',');
        if (!c1 || c1 >= end) break;
        unsigned long b = strtoul(c1 + 1, &e2, 0);
        const char *c2 = strchr(e2, ',');
        if (!c2 || c2 >= end) break;
        unsigned long c = strtoul(c2 + 1, &e3, 0);
        if (c > 0) {
            if (*out_n == cap) {
                cap = cap ? cap * 2 : 32;
                *out = (Extent *)xrealloc(*out, cap * sizeof(Extent));
            }
            (*out)[(*out_n)++] = (Extent){(uint32_t)a, (uint32_t)b, (uint32_t)c};
        }
        p = e3;
    }
    qsort(*out, *out_n, sizeof(Extent), cmp_extent);
}

static void add_reloc(Reloc **rels, size_t *n, size_t *cap, uint32_t off, const char *sym) {
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 64;
        *rels = (Reloc *)xrealloc(*rels, *cap * sizeof(Reloc));
    }
    (*rels)[(*n)++] = (Reloc){off, xstrdup(sym)};
}

static void parse_image_c(const char *text, Reloc **rels_out, size_t *rels_n,
                          Extent **ram_out, size_t *ram_n, Extent **rom_out, size_t *rom_n) {
    Reloc *rels = NULL;
    size_t rn = 0, rcap = 0;

    const char *blk = strstr(text, "#else\n__asm__(");
    if (blk) blk += strlen("#else\n__asm__(");
    else blk = text;
    const char *blk_end = strstr(blk, "#endif");
    if (!blk_end) blk_end = blk + strlen(blk);

    uint32_t at = 0;
    const char *p = blk;
    while (p < blk_end) {
        const char *nl = strchr(p, '\n');
        if (!nl || nl > blk_end) nl = blk_end;
        size_t llen = (size_t)(nl - p);
        char *line = (char *)xmalloc(llen + 1);
        memcpy(line, p, llen);
        line[llen] = '\0';

        char *inc = strstr(line, ".incbin");
        if (inc) {
            char *comma1 = strchr(inc, ',');
            if (comma1) {
                char *e1 = NULL, *e2 = NULL;
                unsigned long off = strtoul(comma1 + 1, &e1, 10);
                char *comma2 = e1 ? strchr(e1, ',') : NULL;
                if (comma2) {
                    unsigned long sz = strtoul(comma2 + 1, &e2, 10);
                    if (off != at) {
                        fprintf(stderr, "codewords: image.c byte run at %lu where %u was expected\n", off, at);
                        exit(2);
                    }
                    at += (uint32_t)sz;
                }
            }
        } else {
            char *lng = strstr(line, ".long ");
            if (lng) {
                lng += 6;
                char *end = strstr(lng, "\\n");
                if (end) {
                    *end = '\0';
                    add_reloc(&rels, &rn, &rcap, at, lng);
                    at += 4;
                }
            }
        }
        free(line);
        p = nl < blk_end ? nl + 1 : blk_end;
    }

    /* 64-bit callback token table + slot list */
    const char *cb_tbl = strstr(text, "n64c_boot_callbacks[] = {");
    if (cb_tbl) {
        cb_tbl += strlen("n64c_boot_callbacks[] = {");
        const char *cb_end = strstr(cb_tbl, "};");
        char **cb_names = NULL;
        size_t cb_n = 0, cb_cap = 0;
        const char *cp = cb_tbl;
        while (cb_end && cp < cb_end) {
            const char *lb = strstr(cp, "{0x");
            if (!lb || lb >= cb_end) break;
            char *e1 = NULL;
            unsigned long tok = strtoul(lb + 1, &e1, 16);
            if (tok != (TOKEN_TAG | (cb_n + 1))) {
                fprintf(stderr, "codewords: image.c callback entry %zu holds token 0x%lx, not dense\n", cb_n, tok);
                exit(2);
            }
            const char *cast = strstr(e1, "(N64cCallbackFn)");
            if (!cast || cast >= cb_end) break;
            cast += strlen("(N64cCallbackFn)");
            const char *rb = strchr(cast, '}');
            if (!rb || rb > cb_end) break;
            size_t nlen = (size_t)(rb - cast);
            char *nm = (char *)xmalloc(nlen + 1);
            memcpy(nm, cast, nlen);
            nm[nlen] = '\0';
            if (cb_n == cb_cap) {
                cb_cap = cb_cap ? cb_cap * 2 : 64;
                cb_names = (char **)xrealloc(cb_names, cb_cap * sizeof(char *));
            }
            cb_names[cb_n++] = nm;
            cp = rb + 1;
        }

        const char *sl = strstr(text, "n64c_boot_callback_slots[] = {");
        if (sl) {
            sl += strlen("n64c_boot_callback_slots[] = {");
            const char *sl_end = strstr(sl, "};");
            const char *sp = sl;
            while (sl_end && sp < sl_end) {
                const char *lb = strchr(sp, '{');
                if (!lb || lb >= sl_end) break;
                char *e1 = NULL, *e2 = NULL, *e3 = NULL;
                unsigned long off = strtoul(lb + 1, &e1, 10);
                const char *c1 = strchr(e1, ',');
                if (!c1 || c1 >= sl_end) break;
                unsigned long w = strtoul(c1 + 1, &e2, 10);
                const char *c2 = strchr(e2, ',');
                if (!c2 || c2 >= sl_end) break;
                unsigned long tok = strtoul(c2 + 1, &e3, 16);
                if (off == 0 && w == 0 && tok == 0) break;
                if ((w != 4 && w != 8) || (tok & 0xFF000000u) != TOKEN_TAG) {
                    fprintf(stderr, "codewords: invalid callback slot at %lu width %lu token 0x%lx\n", off, w, tok);
                    exit(2);
                }
                size_t idx = (size_t)(tok & 0x00FFFFFFu);
                if (idx == 0 || idx > cb_n) {
                    fprintf(stderr, "codewords: callback slot token 0x%lx not in table\n", tok);
                    exit(2);
                }
                add_reloc(&rels, &rn, &rcap, (uint32_t)off, cb_names[idx - 1]);
                sp = e3;
            }
        }
        for (size_t i = 0; i < cb_n; i++) free(cb_names[i]);
        free(cb_names);
    }

    qsort(rels, rn, sizeof(Reloc), cmp_reloc);
    *rels_out = rels;
    *rels_n = rn;
    parse_extents(text, "native_boot_image", ram_out, ram_n);
    parse_extents(text, "n64c_boot_rom_image", rom_out, rom_n);
}

static void load_pins(const char *source_dir, const char *version, Pin **pins_out, size_t *n_out) {
    Pin *pins = NULL;
    size_t n = 0, cap = 0;
    const char *files[2] = {"symbol_addrs.txt", "aliases.txt"};
    for (int fi = 0; fi < 2; fi++) {
        char path[1024];
        snprintf(path, sizeof(path), "%s/versions/%s/%s", source_dir, version, files[fi]);
        FILE *f = fopen(path, "r");
        if (!f) continue;
        char line[1024];
        while (fgets(line, sizeof(line), f)) {
            char *p = line;
            while (*p && isspace((unsigned char)*p)) p++;
            if (!*p || *p == '/' || *p == '#') continue;
            char *ns = p;
            while (*p && (isalnum((unsigned char)*p) || *p == '_')) p++;
            size_t nlen = (size_t)(p - ns);
            if (nlen == 0) continue;
            while (*p && isspace((unsigned char)*p)) p++;
            if (*p != '=') continue;
            p++;
            while (*p && isspace((unsigned char)*p)) p++;
            if (p[0] != '0' || (p[1] != 'x' && p[1] != 'X')) continue;
            char *end = NULL;
            unsigned long addr = strtoul(p, &end, 16);
            while (*end && isspace((unsigned char)*end)) end++;
            if (*end != ';') continue;
            int is_func = strstr(end, "type:func") != NULL;
            char *nm = (char *)xmalloc(nlen + 1);
            memcpy(nm, ns, nlen);
            nm[nlen] = '\0';
            if (n == cap) {
                cap = cap ? cap * 2 : 256;
                pins = (Pin *)xrealloc(pins, cap * sizeof(Pin));
            }
            pins[n++] = (Pin){nm, (uint32_t)addr, is_func};
        }
        fclose(f);
    }
    *pins_out = pins;
    *n_out = n;
}

static const char *resolve_alias_func(const char *sym, const Pin *pins, size_t npins) {
    /* Find pin with name == sym, then find first func pin at addr | 0x80000000. */
    uint32_t target_addr = 0;
    int found = 0;
    for (size_t i = 0; i < npins; i++) {
        if (strcmp(pins[i].name, sym) == 0) {
            target_addr = pins[i].addr | 0x80000000u;
            found = 1;
            break;
        }
    }
    if (!found) return NULL;
    for (size_t i = 0; i < npins; i++) {
        if (pins[i].is_func && pins[i].addr == target_addr) {
            return pins[i].name;
        }
    }
    return NULL;
}

static uint32_t read_u32_le(const uint8_t *b, size_t off) {
    return (uint32_t)b[off] | ((uint32_t)b[off + 1] << 8) |
           ((uint32_t)b[off + 2] << 16) | ((uint32_t)b[off + 3] << 24);
}

int main(int argc, char **argv) {
    if (argc < 2 || strcmp(argv[1], "check") != 0) {
        fprintf(stderr, "usage: codewords check --table FILE --image DIR [--source DIR] [--version VER] [--port-exe EXE] [--exempt FILE] [--absent-container NAME]\n");
        return 2;
    }
    const char *table_path = NULL;
    const char *image_dir = NULL;
    const char *source_dir = NULL;
    const char *version = "us-rev1";
    const char *port_exe = NULL;
    const char *exempt_path = NULL;
    const char *absent_container = NULL;

    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--table") == 0 && i + 1 < argc) table_path = argv[++i];
        else if (strcmp(argv[i], "--image") == 0 && i + 1 < argc) image_dir = argv[++i];
        else if (strcmp(argv[i], "--source") == 0 && i + 1 < argc) source_dir = argv[++i];
        else if (strcmp(argv[i], "--version") == 0 && i + 1 < argc) version = argv[++i];
        else if (strcmp(argv[i], "--port-exe") == 0 && i + 1 < argc) port_exe = argv[++i];
        else if (strcmp(argv[i], "--exempt") == 0 && i + 1 < argc) exempt_path = argv[++i];
        else if (strcmp(argv[i], "--absent-container") == 0 && i + 1 < argc) absent_container = argv[++i];
        else { fprintf(stderr, "codewords: unknown option %s\n", argv[i]); return 2; }
    }
    if (!table_path || !image_dir) {
        fprintf(stderr, "codewords: --table and --image are required\n");
        return 2;
    }

    /* Read table */
    Row *rows = NULL;
    size_t nrows = 0, rcap = 0;
    {
        FILE *f = fopen(table_path, "r");
        if (!f) { fprintf(stderr, "codewords: cannot open %s\n", table_path); return 2; }
        char line[1024];
        while (fgets(line, sizeof(line), f)) {
            size_t len = strlen(line);
            while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
            if (len == 0 || strcmp(line, "rom\taddress\tword\ttarget\tcontainer") == 0) continue;
            char *t1 = strchr(line, '\t'); if (!t1) continue; *t1++ = '\0';
            char *t2 = strchr(t1, '\t'); if (!t2) continue; *t2++ = '\0';
            char *t3 = strchr(t2, '\t'); if (!t3) continue; *t3++ = '\0';
            char *t4 = strchr(t3, '\t'); if (!t4) continue; *t4++ = '\0';
            if (nrows == rcap) {
                rcap = rcap ? rcap * 2 : 128;
                rows = (Row *)xrealloc(rows, rcap * sizeof(Row));
            }
            Row r;
            r.rom = xstrdup(line);
            r.rom_key = canonical_key(line);
            if (strcmp(t1, "-") == 0) { r.has_addr = 0; r.addr = 0; }
            else { r.has_addr = 1; r.addr = (uint32_t)strtoul(t1, NULL, 16); }
            r.word = (uint32_t)strtoul(t2, NULL, 16);
            r.target = xstrdup(t3);
            r.container = xstrdup(t4);
            rows[nrows++] = r;
        }
        fclose(f);
    }

    /* Read exemptions */
    char **exempt_keys = NULL;
    int *exempt_used = NULL;
    size_t nexempt = 0, ecap = 0;
    if (exempt_path) {
        FILE *f = fopen(exempt_path, "r");
        if (!f) { fprintf(stderr, "codewords: cannot open %s\n", exempt_path); return 2; }
        char line[1024];
        while (fgets(line, sizeof(line), f)) {
            size_t len = strlen(line);
            while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
            if (len == 0 || line[0] == '#') continue;
            char *tab = strchr(line, '\t');
            if (!tab) { printf("codewords: exemption %s has no reason\n", line); fclose(f); return 2; }
            *tab++ = '\0';
            const char *rp = tab;
            while (*rp && isspace((unsigned char)*rp)) rp++;
            if (*rp == '\0') { printf("codewords: exemption %s has no reason\n", line); fclose(f); return 2; }
            if (nexempt == ecap) {
                ecap = ecap ? ecap * 2 : 32;
                exempt_keys = (char **)xrealloc(exempt_keys, ecap * sizeof(char *));
                exempt_used = (int *)xrealloc(exempt_used, ecap * sizeof(int));
            }
            exempt_keys[nexempt] = canonical_key(line);
            exempt_used[nexempt] = 0;
            nexempt++;
        }
        fclose(f);
    }

    /* Filter exempt rows and track stale exemptions */
    size_t kept_n = 0;
    for (size_t i = 0; i < nrows; i++) {
        int is_ex = 0;
        for (size_t j = 0; j < nexempt; j++) {
            if (strcmp(rows[i].rom_key, exempt_keys[j]) == 0) {
                exempt_used[j] = 1;
                is_ex = 1;
            }
        }
        if (!is_ex) rows[kept_n++] = rows[i];
    }
    nrows = kept_n;

    int stale_count = 0;
    for (size_t j = 0; j < nexempt; j++) {
        if (!exempt_used[j]) {
            printf("codewords: stale exemption rom %s: the table lists no code word there\n", exempt_keys[j]);
            stale_count++;
        }
    }

    size_t absent_count = 0;
    if (absent_container) {
        for (size_t i = 0; i < nrows; i++) {
            if (strcmp(rows[i].container, absent_container) == 0) absent_count++;
        }
        if (absent_count == 0) {
            printf("codewords: no listed words in absent container %s\n", absent_container);
            return 1;
        }
    }

    char img_c_path[1024], img_bin_path[1024];
    snprintf(img_c_path, sizeof(img_c_path), "%s/image.c", image_dir);
    snprintf(img_bin_path, sizeof(img_bin_path), "%s/image.bin", image_dir);
    char *img_c = read_file_all(img_c_path, NULL);
    size_t blob_len = 0;
    uint8_t *blob = (uint8_t *)read_file_all(img_bin_path, &blob_len);

    Reloc *rels = NULL; size_t nrels = 0;
    Extent *ram = NULL; size_t nram = 0;
    Extent *rom = NULL; size_t nrom = 0;
    parse_image_c(img_c, &rels, &nrels, &ram, &nram, &rom, &nrom);

    Pin *pins = NULL; size_t npins = 0;
    if (source_dir) load_pins(source_dir, version, &pins, &npins);

    size_t bad_total = 0, active_bad = 0;
    for (size_t i = 0; i < nrows; i++) {
        const Row *r = &rows[i];
        int is_abs = absent_container && strcmp(r->container, absent_container) == 0;
        if (!r->has_addr) {
            printf("codewords: packed rom %s ram - word 0x%08x -> %s in %s (image -)\n",
                   r->rom, r->word, r->target, r->container);
            bad_total++; if (!is_abs) active_bad++;
            continue;
        }
        uint32_t off = 0;
        int found = locate_extent(r->addr & 0x1FFFFFFFu, ram, nram, &off);
        if (!found) {
            uint32_t rom_off = (uint32_t)strtoul(r->rom, NULL, 16);
            found = locate_extent(rom_off, rom, nrom, &off);
        }
        if (is_abs) {
            if (found) {
                printf("codewords: unexpectedly-placed rom %s ram 0x%08x word 0x%08x -> %s in %s (image -)\n",
                       r->rom, r->addr, r->word, r->target, r->container);
                bad_total++;
            }
            continue;
        }
        if (!found) {
            printf("codewords: unplaced rom %s ram 0x%08x word 0x%08x -> %s in %s (image -)\n",
                   r->rom, r->addr, r->word, r->target, r->container);
            bad_total++; active_bad++;
            continue;
        }
        const char *sym = find_reloc(rels, nrels, off);
        if (!sym) {
            uint32_t native = (off + 4 <= blob_len) ? read_u32_le(blob, off) : 0;
            printf("codewords: %s rom %s ram 0x%08x word 0x%08x -> %s in %s (image 0x%08x)\n",
                   native == 0 ? "zero" : "raw", r->rom, r->addr, r->word, r->target, r->container, native);
            bad_total++; active_bad++;
            continue;
        }
        if (strcmp(sym, r->target) != 0) {
            const char *alias_fn = source_dir ? resolve_alias_func(sym, pins, npins) : NULL;
            if (!alias_fn || strcmp(alias_fn, r->target) != 0) {
                printf("codewords: wrong rom %s ram 0x%08x word 0x%08x -> %s in %s (image %s)\n",
                       r->rom, r->addr, r->word, r->target, r->container, sym);
                bad_total++; active_bad++;
            }
        }
    }

    size_t active_count = nrows - absent_count;
    printf("codewords: %zu of %zu code words are relocations to their function\n",
           active_count - active_bad, active_count);
    if (absent_container) {
        size_t absent_bad = bad_total - active_bad;
        printf("codewords: %zu of %zu retired code words are absent\n",
               absent_count - absent_bad, absent_count);
    }

    /* Native data word check */
    size_t native_data_bad = 0;
    if (port_exe) {
        if (!source_dir) {
            printf("codewords: --port-exe needs --source\n");
            return 2;
        }
        const char *nm_bin = getenv("N64C_NM");
        if (!nm_bin || !*nm_bin) nm_bin = "nm";
        char cmd[2048];
        snprintf(cmd, sizeof(cmd), "%s -S '%s'", nm_bin, port_exe);
        FILE *pipe = popen(cmd, "r");
        if (!pipe) { fprintf(stderr, "codewords: nm failed\n"); return 2; }
        NativeSym *nsyms = NULL;
        size_t nsn = 0, nscap = 0;
        char line[1024];
        while (fgets(line, sizeof(line), pipe)) {
            char a[64], b[64], t[8], nm[512];
            if (sscanf(line, "%63s %63s %7s %511s", a, b, t, nm) == 4 && strlen(t) == 1 &&
                strchr("DdBbRr", t[0]) != NULL) {
                if (nsn == nscap) {
                    nscap = nscap ? nscap * 2 : 256;
                    nsyms = (NativeSym *)xrealloc(nsyms, nscap * sizeof(NativeSym));
                }
                nsyms[nsn++] = (NativeSym){xstrdup(nm), (uint32_t)strtoul(b, NULL, 16)};
            }
        }
        if (pclose(pipe) != 0) { fprintf(stderr, "codewords: nm exited non-zero\n"); return 2; }
        qsort(nsyms, nsn, sizeof(NativeSym), cmp_native_sym);

        /* Collect data pins sorted by address */
        Pin *dpins = NULL;
        size_t ndpins = 0, dpcap = 0;
        for (size_t i = 0; i < npins; i++) {
            if (!pins[i].is_func && pins[i].addr >= 0x80000400u && pins[i].addr < 0x80800000u) {
                if (ndpins == dpcap) {
                    dpcap = dpcap ? dpcap * 2 : 256;
                    dpins = (Pin *)xrealloc(dpins, dpcap * sizeof(Pin));
                }
                dpins[ndpins++] = pins[i];
            }
        }
        qsort(dpins, ndpins, sizeof(Pin), cmp_pin_addr);

        for (size_t ei = 0; ei < nram; ei++) {
            for (uint32_t k = 0; k + 4 <= ram[ei].size; k += 4) {
                uint32_t off = ram[ei].offset + k;
                if (find_reloc(rels, nrels, off) != NULL) continue;
                if (off + 4 > blob_len) continue;
                uint32_t word = read_u32_le(blob, off);
                if (word < 0x80000400u || word >= 0x80800000u || is_placed_addr(word, ram, nram)) continue;
                /* upper_bound - 1 in dpins */
                size_t lo = 0, hi = ndpins;
                while (lo < hi) {
                    size_t mid = lo + (hi - lo) / 2;
                    if (dpins[mid].addr <= word) lo = mid + 1;
                    else hi = mid;
                }
                if (lo > 0) {
                    const Pin *dp = &dpins[lo - 1];
                    NativeSym key = {dp->name, 0};
                    NativeSym *hit = (NativeSym *)bsearch(&key, nsyms, nsn, sizeof(NativeSym), cmp_native_sym);
                    if (hit && word < dp->addr + (hit->size ? hit->size : 1u)) {
                        printf("codewords: native-data ram 0x%08x word 0x%08x -> %s, which the port keeps natively\n",
                               0x80000000u + ram[ei].start + k, word, dp->name);
                        native_data_bad++;
                    }
                }
            }
        }
        printf("codewords: %zu data words name an object the port keeps natively\n", native_data_bad);
        free(dpins);
        for (size_t i = 0; i < nsn; i++) free(nsyms[i].name);
        free(nsyms);
    }

    return (bad_total > 0 || stale_count > 0 || native_data_bad > 0) ? 1 : 0;
}
