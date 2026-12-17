// SPDX-License-Identifier: GPL-3.0-or-later
// Validate explicit boot bindings before publishing either generated file.
#include "link_layout.h"
typedef struct {
    unsigned lo, hi;
} Span;
typedef struct {
    Span *rows;
    size_t n;
} Ranges;
static unsigned rom_size, ram_size;
static Ranges occupied, opaque, physical;
static bool overlaps(Ranges r, Span a) {
    for (size_t i = 0; i < r.n; i++)
        if (a.lo < r.rows[i].hi && a.hi > r.rows[i].lo)
            return true;
    return false;
}
static void add_range(Ranges *ranges, Span a) {
    if (!(ranges->n % 16)) {
        ranges->rows = realloc(ranges->rows, (ranges->n + 16) * sizeof(a));
        if (!ranges->rows)
            fail("cannot allocate", "range");
    }
    ranges->rows[ranges->n++] = a;
}
static void reserve_range(Ranges *ranges, Span a, unsigned limit, const char *label) {
    if (a.lo >= a.hi || a.hi > limit || overlaps(*ranges, a))
        fail("invalid or overlapping range", label);
    add_range(ranges, a);
}
static Span row_range(Json *row) {
    unsigned lo = number(member(row, "rom"));
    return (Span){lo, lo + number(member(row, "bytes"))};
}
static void require_note(Json *row, const char *key) {
    const char *s = str(member(row, key));
    if (!s[strspn(s, " \t\r\n")])
        fail("missing evidence", key);
}
static void emit_description(FILE *c, Descriptor d) {
    fprintf(c, "N64C_RES_%s, ", d.kind);
    if (d.fields)
        fprintf(c, "\"%s\"", d.fields);
    else
        fputc('0', c);
}
static void resource(FILE *c, const char *name, Span span, Descriptor d) {
    if (span.lo >= span.hi || span.hi > rom_size || (span.hi - span.lo) % d.width)
        fail("invalid resource range", name);
    fprintf(c, "    {\"%s\", %uu, 0u, %uu, ", name, span.lo, span.hi - span.lo);
    emit_description(c, d);
    fputs(", false, NULL, N64C_BOOT_NO_RECIPE, 0u},\n", c);
}
static bool yes(Json *row, const char *key) {
    return NativeJson_GetBool(member(row, key));
}
static unsigned raw_prefix(Json *row, const char *name, unsigned addr) {
    static const struct {
        const char *name, *rom, *hash;
        unsigned addr, size;
    } specs[] = {
        {"g_huffmanFiveZeroRuns", "0xdaba8",
         "414461a57a8dfa92ac1a55fcd46e3daa8cf58d2dcef65ff9fa35c04d15b4db16", 0x800d9fa8, 2200},
        {"g_huffmanNineZeroRuns", "0xdbc6c",
         "4bacaac479a40af8b396141d75a5891775536c856718eadf43fc04451565a11c", 0x800db06c, 3960}};
    Json *prefix_bytes = member(row, "raw_prefix_bytes");
    for (size_t i = 0; i < 2; i++)
        if (!strcmp(name, specs[i].name) && (prefix_bytes || yes(row, "replaces_image"))) {
            if (integer(prefix_bytes) != 16 || !yes(row, "replaces_image") ||
                !yes(row, "verified_cart") || member(row, "guest") ||
                !NativeJson_IsNull(member(row, "recipe")) ||
                strcmp(str(member(row, "kind")), "u32") || addr != specs[i].addr ||
                strcmp(str(member(row, "rom")), specs[i].rom) ||
                integer(member(row, "bytes")) != specs[i].size ||
                strcmp(str(member(row, "typed_sha256")), specs[i].hash) ||
                strcmp(str(member(project, "version")), "us-rev1") ||
                !countof(member(project, "audio_release_replacements")))
                fail("invalid raw prefix", name);
            return 16;
        }
    if (prefix_bytes)
        fail("unexpected raw prefix", name);
    return 0;
}
static const char *recipe_name(Json *row, unsigned size) {
    static const char *names[] = {"menu_digits", "format_padding", "pak_sentinel", "hex_lower",
                                  "hex_upper"};
    static const unsigned lengths[] = {44, 33, 32, 17, 17};
    static const char *constants[] = {"MENU_DIGITS", "FORMAT_PADDING", "PAK_SENTINEL", "HEX_LOWER",
                                      "HEX_UPPER"};
    if (NativeJson_IsNull(member(row, "recipe")))
        return "NO_RECIPE";
    const char *s = str(member(row, "recipe"));
    for (int i = 0; i < 5; i++)
        if (!strcmp(s, names[i]) && size == lengths[i] &&
            !strcmp(str(member(row, "kind")), "raw") && yes(row, "replaces_image") &&
            !yes(row, "verified_cart"))
            return constants[i];
    fail("invalid startup recipe", s);
    return NULL;
}
static void loads(FILE *c) {
    Json *list = array(project, "loads");
    size_t total = 0, offset = 0;
    if (!countof(list))
        fail("empty boot image", "loads");
    each(i, list) if (yes(at(list, i), "replaces_image")) total +=
        number(member(at(list, i), "bytes"));
    if (total)
        fprintf(c, "static u8 cartridge_image[%zu];\n", total);
    fputs("const N64cBootLoad n64c_boot_loads[] = {\n", c);
    each(i, list) {
        Json *row = at(list, i);
        const char *name = symbol_name(str(member(row, "symbol")));
        Json *data = member(member(project, "data"), name);
        bool rom_only = member(row, "guest") != NULL, replace = yes(row, "replaces_image");
        if (rom_only ? (data || !replace) : !data)
            fail("invalid load destination", name);
        Span span = row_range(row);
        unsigned size = span.hi - span.lo;
        reserve_range(&occupied, span, rom_size, name);
        unsigned addr = rom_only ? 0 : number(data), ram = addr - 0x80000000u;
        if (!rom_only)
            reserve_range(&physical, (Span){ram, ram + size}, ram_size, name);
        require_note(row, "evidence");
        Descriptor d = descriptor(row, false, true);
        if (size % d.width)
            fail("partial load field", name);
        fprintf(c, "    {\"%s\", %uu, ", name, span.lo);
        if (rom_only)
            fputs("N64C_BOOT_ROM_ONLY", c);
        else
            fprintf(c, "%uu", ram);
        fprintf(c, ", %uu, ", size);
        emit_description(c, d);
        free(d.fields);
        fprintf(c, ", %s, ", yes(row, "verified_cart") ? "true" : "false");
        if (replace) {
            fprintf(c, "cartridge_image + %zuu", offset);
            offset += size;
        } else
            fputs("NULL", c);
        fprintf(c, ", N64C_BOOT_%s, %uu},\n", recipe_name(row, size), raw_prefix(row, name, addr));
    }
    fputs("};\nconst size_t n64c_boot_load_count = sizeof n64c_boot_loads / sizeof "
          "n64c_boot_loads[0];\n",
          c);
}
typedef struct {
    char *name, *format;
    Ranges ranges;
    bool packed, bytes, untyped;
    Descriptor *layout;
    size_t ordinal;
} Blob;
static Blob *blobs;
static size_t nblobs;
static const char *blob_name(const char *s) {
    if (!*s ||
        strspn(s, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-") != strlen(s))
        fail("invalid blob name", s);
    return s;
}
static char *spaces(char *s) {
    return s + strspn(s, " \t\r\n");
}
static char *expect_char(char *s, char c) {
    s = spaces(s);
    if (*s != c)
        fail("malformed blob fact", s);
    return spaces(s + 1);
}
static char *quoted(char **p) {
    char *s = expect_char(*p, '"'), *end = strchr(s, '"');
    if (!end)
        fail("unclosed blob string", s);
    *p = end + 1;
    return strndup(s, end - s);
}
static unsigned range_value(char **p) {
    char *end;
    errno = 0;
    unsigned long n = strtoul(*p, &end, 0);
    if (end == *p || errno || n > UINT32_MAX)
        fail("invalid blob address", *p);
    *p = end;
    return n;
}
// The owned table uses one [blob."name"] per record and one rom."version"
// line per list of [start,end) ranges. Reject unsupported range syntax.
static void read_blobs(const char *version) {
    char *buf = read_text("blobs.toml", true);
    if (!buf)
        return;
    Blob *b = NULL;
    char *save;
    for (char *line = strtok_r(buf, "\r\n", &save); line; line = strtok_r(NULL, "\r\n", &save)) {
        char *p = spaces(line);
        if (!strncmp(p, "[blob.", 6)) {
            p += 6;
            char *name = quoted(&p);
            expect_char(p, ']');
            if (!(nblobs % 256)) {
                blobs = realloc(blobs, (nblobs + 256) * sizeof(*blobs));
                if (!blobs)
                    fail("cannot allocate", "blobs");
            }
            b = blobs + nblobs;
            *b = (Blob){.name = name, .ordinal = nblobs};
            nblobs++;
        } else if (*p == '[')
            b = NULL;
        else if (b && !strncmp(p, "format ", 7)) {
            p = expect_char(p + 6, '=');
            b->format = quoted(&p);
        } else if (b && !strncmp(p, "codec ", 6)) {
            p = expect_char(p + 5, '=');
            char *codec = quoted(&p);
            b->packed = !strcmp(codec, "rnc1") || !strcmp(codec, "rnc2");
            free(codec);
        } else if (b && !strncmp(p, "rom.", 4)) {
            p += 4;
            char *id = quoted(&p);
            bool match = !strcmp(id, version);
            free(id);
            if (!match)
                continue;
            p = expect_char(expect_char(p, '='), '[');
            while (*p != ']') {
                p = expect_char(p, '[');
                unsigned lo = range_value(&p);
                p = expect_char(p, ',');
                unsigned hi = range_value(&p);
                p = expect_char(p, ']');
                add_range(&b->ranges, (Span){lo, hi});
                if (*p != ']')
                    p = expect_char(p, ',');
            }
        }
    }
    free(buf);
    size_t kept = 0;
    for (size_t i = 0; i < nblobs; i++) {
        Blob b = blobs[i];
        if (!b.ranges.n) {
            free(b.name);
            free(b.format);
            continue;
        }
        Span a = b.ranges.rows[0];
        if (b.packed && (b.ranges.n != 1 || a.hi < a.lo || a.hi - a.lo < 18))
            fail("invalid packed blob", b.name);
        blob_name(b.name);
        blobs[kept++] = b;
    }
    nblobs = kept;
}
static int by_range(const void *x, const void *y) {
    const Blob *a = x, *b = y;
    Span r = a->ranges.rows[0], s = b->ranges.rows[0];
    if (r.lo != s.lo)
        return r.lo < s.lo ? -1 : 1;
    if (r.hi != s.hi)
        return r.hi < s.hi ? -1 : 1;
    return (a->ordinal > b->ordinal) - (a->ordinal < b->ordinal);
}
static void transport(FILE *c) {
    Json *rows = member(project, "byte_streams"), *names = object(), *formats = object();
    each(i, rows) {
        Json *item = at(rows, i);
        require_note(item, "evidence");
        if (countof(item) == 2 && member(item, "format")) {
            const char *fmt = str(member(item, "format"));
            bool found = false;
            if (member(formats, fmt))
                fail("duplicate byte stream format", fmt);
            mark(formats, fmt);
            for (size_t j = 0; j < nblobs; j++) {
                Blob *b = blobs + j;
                if (!b->format || strcmp(fmt, b->format))
                    continue;
                if (b->layout)
                    fail("byte stream has a layout", fmt);
                found = true;
                for (size_t k = 0; k < b->ranges.n; k++) {
                    Span span = b->ranges.rows[k];
                    add_range(&opaque, span);
                    resource(c, b->name, span, (Descriptor){"BYTE_STREAM", NULL, 1});
                }
            }
            if (!found)
                fail("unknown byte stream format", fmt);
        } else if (countof(item) == 4 && member(item, "name")) {
            const char *name = symbol_name(str(member(item, "name")));
            if (member(names, name))
                fail("duplicate byte stream", name);
            mark(names, name);
            Span span = row_range(item);
            add_range(&opaque, span);
            resource(c, name, span, (Descriptor){"BYTE_STREAM", NULL, 1});
        } else
            fail("invalid byte stream", "expected format or range");
    }
    NativeJson_Free(names);
    NativeJson_Free(formats);
}
static bool covered(Span span) {
    for (size_t i = 0; i < opaque.n; i++)
        if (opaque.rows[i].lo <= span.lo && span.hi <= opaque.rows[i].hi)
            return true;
    return false;
}
static void end_resources(FILE *c, const char *group) {
    const char *name = !strcmp(group, "resource") ? "resources" : group;
    fputs("    {0},  /* keeps the array non-empty; the count below excludes it */\n};\n", c);
    fprintf(c,
            "const size_t n64c_boot_%s_count = sizeof n64c_boot_%s / sizeof n64c_boot_%s[0] - 1;\n",
            group, name, name);
}
static void resources(FILE *c) {
    fputs("const N64cBootLoad n64c_boot_resources[] = {\n", c);
    Json *rows = member(project, "resources");
    each(i, rows) {
        Json *row = at(rows, i);
        const char *name = symbol_name(str(member(row, "name")));
        require_note(row, "evidence");
        Span span = row_range(row);
        reserve_range(&occupied, span, rom_size, name);
        Descriptor d = descriptor(row, false, false);
        resource(c, name, span, d);
        free(d.fields);
    }
    size_t explicit_ranges = occupied.n;
    read_blobs(str(member(project, "version")));
    Json *layouts = member(project, "blob_layouts");
    Descriptor *desc = calloc(countof(layouts) + 1, sizeof(*desc));
    if (!desc)
        fail("cannot allocate", "layouts");
    each(i, layouts) {
        Json *item = at(layouts, i);
        bool named = member(item, "blob") != NULL;
        if (named == (member(item, "format") != NULL))
            fail("need one of blob or format", "layout");
        const char *label = str(member(item, named ? "blob" : "format"));
        require_note(item, "evidence");
        desc[i] = descriptor(item, true, false);
        bool found = false;
        for (size_t j = 0; j < nblobs; j++) {
            Blob *b = blobs + j;
            const char *test = named ? b->name : b->format;
            if (b->ranges.n != 1 || !test || strcmp(test, label))
                continue;
            if (b->layout)
                fail("duplicate blob layout", label);
            b->layout = desc + i;
            found = true;
        }
        if (!found)
            fail("unknown blob layout", label);
    }
    char *text = NULL;
    size_t len = 0;
    FILE *stream = open_memstream(&text, &len);
    if (!stream)
        fail("cannot allocate", "streams");
    transport(stream);
    if (fclose(stream))
        fail("cannot emit", "streams");
    if (nblobs)
        qsort(blobs, nblobs, sizeof(*blobs), by_range);
    for (size_t j = 0; j < nblobs; j++) {
        Blob *b = blobs + j;
        Span span = b->ranges.rows[0];
        if (b->layout && !b->packed) {
            reserve_range(&occupied, span, rom_size, b->name);
            resource(c, b->name, span, *b->layout);
        }
    }
    fputs(text, c);
    free(text);
    for (size_t j = 0; j < nblobs; j++) {
        Blob *b = blobs + j;
        if (b->layout)
            continue;
        bool any = false, all = true;
        for (size_t k = 0; k < b->ranges.n; k++) {
            Span span = b->ranges.rows[k];
            any |= overlaps((Ranges){occupied.rows, explicit_ranges}, span);
            all &= covered(span);
        }
        b->untyped = !any && !all;
        if (!b->untyped || b->packed)
            continue;
        for (size_t k = 0; k < b->ranges.n; k++) {
            Span span = b->ranges.rows[k];
            if (span.lo >= span.hi || span.hi > rom_size || overlaps(occupied, span))
                continue;
            add_range(&occupied, span);
            resource(c, b->name, span, (Descriptor){"UNTYPED", b->name, 1});
        }
    }
    end_resources(c, "resource");
    fputs("const N64cBootLoad n64c_boot_packed[] = {\n", c);
    for (size_t j = 0; j < nblobs; j++) {
        Blob *b = blobs + j;
        if (b->packed) {
            Span span = b->ranges.rows[0];
            reserve_range(&occupied, span, rom_size, b->name);
            Descriptor d = b->layout    ? *b->layout
                           : b->untyped ? (Descriptor){"UNTYPED", b->name, 1}
                                        : (Descriptor){"RAW", NULL, 1};
            resource(c, b->name, span, d);
        }
        free(b->name);
        free(b->format);
        free(b->ranges.rows);
    }
    end_resources(c, "packed");
    free(blobs);
    each(i, layouts) free(desc[i].fields);
    free(desc);
}

static void system_fields(FILE *c) {
    Json *system = member(project, "system");
    if (!countof(system)) {
        fputs("const N64cSystemGlobals n64c_boot_system = {0};\nconst u32 n64c_boot_tv_type = 0, "
              "n64c_boot_reset_type = 0;\n",
              c);
    } else {
        const char *names[] = {"initialized", "tv_type",    "reset_type", "memory_size",
                               "video_clock", "clock_rate", "nmi_buffer", "rom_base"};
        Json *globals = member(system, "globals");
        unsigned tv = number(member(system, "tv_type")),
                 reset = number(member(system, "reset_type"));
        if (countof(globals) != 8 || tv > 2 || reset > 1)
            fail("invalid system fields", "boot");
        Ranges used = {0};
        fputs("const N64cSystemGlobals n64c_boot_system = {\n", c);
        for (int i = 0; i < 8; i++) {
            const char *sym = symbol_name(str(member(globals, names[i])));
            unsigned addr = number(member(member(project, "data"), sym)), size = i == 5   ? 8
                                                                                 : i == 6 ? 64
                                                                                          : 4;
            if (addr % 4)
                fail("unaligned system global", sym);
            reserve_range(&used, (Span){addr, addr + size}, 0x80000000u + ram_size, sym);
            fprintf(c, "    .%s = (%s *)0x%08xu,\n", names[i],
                    i == 5   ? "u64"
                    : i == 6 ? "u8"
                             : "u32",
                    addr);
        }
        free(used.rows);
        fprintf(c,
                "};\nconst u32 n64c_boot_tv_type = %uu;\nconst u32 n64c_boot_reset_type = %uu;\n",
                tv, reset);
    }
    Json *audio = member(project, "audio_abi");
    int abi = -1;
    if (!NativeJson_IsNull(audio)) {
        require_note(audio, "evidence");
        const char *flavour = str(member(audio, "flavour"));
        const char *names[] = {"audio", "audio_ge", "audio_bc", "naudio"};
        for (int i = 0; i < 4; i++)
            if (!strcmp(names[i], flavour))
                abi = i;
        if (abi < 0)
            fail("unknown audio ABI", flavour);
    }
    fprintf(c, "const int n64c_boot_audio_abi = %d;\n", abi);
}
static void sanitize_sources(void) {
    Json *list = member(project, "sources"), *stops = member(project, "stops"),
         *bindings = member(project, "bindings");
    each(i, list) {
        const char *path = str(at(list, i));
        if (!sdk_unit(&policy, path))
            continue;
        char *text = read_text(path, false);
        strip_comments(text);
        for (int pass = 0; pass < 2; pass++) {
            regmatch_t m[3];
            char *cursor = text;
            while (!regexec(pass ? &policy.assembly : &policy.body, cursor, 3, m, 0)) {
                regmatch_t match = m[pass ? 1 : 2];
                char *sym = strndup(cursor + match.rm_so, match.rm_eo - match.rm_so);
                const char *target = NativeJson_GetString(member(shim_map, sym), NULL);
                if (target && member(shim_calls, target)) {
                    NativeJson_Erase(stops, sym);
                    putstr(bindings, sym, target);
                } else if (!member(bindings, sym)) {
                    char *reason = format_text(
                        "original SDK unit %s; clean shim required (SDK: shim binding decision)",
                        path);
                    putstr(stops, sym, reason);
                    free(reason);
                }
                free(sym);
                cursor += m[0].rm_eo;
            }
        }
        free(text);
    }
}
static void claim(Json *owners, const char *sym) {
    symbol_name(sym);
    if (member(owners, sym))
        fail("duplicate symbol owner", sym);
    mark(owners, sym);
}
static void addresses(FILE *ld) {
    Json *owners = object();
    const char *groups[] = {"data", "rom_offsets", "bindings", "stops"};
    for (int g = 0; g < 4; g++) {
        Json *rows = member(project, groups[g]);
        if ((g != 1 || rows) && !NativeJson_IsObject(rows))
            fail("missing binding group", groups[g]);
        each(i, rows) {
            const char *sym = keyof(rows, i);
            claim(owners, sym);
            if (g == 3) {
                require_note(rows, sym);
                continue;
            }
            if (g == 2) {
                const char *to = symbol_name(str(at(rows, i)));
                fprintf(ld, "EXTERN(%s%s)", prefix, to);
                if (strcmp(sym, to))
                    fprintf(ld, " %s%s = %s%s;", prefix, sym, prefix, to);
                fputc('\n', ld);
                continue;
            }
            unsigned value = number(at(rows, i));
            Pin *pin = lookup(sym);
            bool auto_addr = !g && !strncmp(sym, "D_auto_8", 8) && strlen(sym) == 15 &&
                             strspn(sym + 7, "0123456789ABCDEF") == 8;
            if (pin ? value != pin->value : (!auto_addr || value != strtoul(sym + 7, NULL, 16)))
                fail("address differs from pinned facts", sym);
            if (g ? value >= rom_size
                  : !((value >= 0x10000 && value < 0x08000000) ||
                      (value >= 0x80000000 && value <= 0x80000000 + ram_size)))
                fail("invalid pinned range", sym);
            fprintf(ld, "%s%s = 0x%08x;\n", prefix, sym, value);
        }
    }
    if (!countof(owners))
        fputc('\n', ld);
    fputs("SECTIONS {} INSERT AFTER .text;\n", ld);
    NativeJson_Free(owners);
}
static bool hex_string(const char *s, size_t n) {
    return strlen(s) == n && strspn(s, "abcdef0123456789") == n;
}
static void validate_dump(const char *version) {
    Json *dumps = array(project, "dumps");
    size_t found = 0;
    each(i, dumps) {
        Json *row = at(dumps, i);
        const char *id = NativeJson_GetString(member(row, "id"), NULL);
        if (!id || strcmp(id, version))
            continue;
        found++;
        if (!yes(row, "supported") || integer(member(row, "size")) != rom_size ||
            !hex_string(str(member(row, "sha256")), 64))
            fail("invalid ROM identity", version);
    }
    if (found != 1 || !rom_size || rom_size > 0x0fc00000)
        fail("invalid ROM identity", version);
}
static void write_text(const char *dir, const char *file, const char *text) {
    char *path = format_text("%s/%s", dir, file);
    FILE *f = fopen(path, "w");
    if (!f || fputs(text, f) < 0 || fclose(f))
        fail("cannot write", path);
    free(path);
}
static int generate_bindings(char **args) {
    prefix = getenv("N64C_SYMBOL_PREFIX");
    if (!prefix)
        prefix = "";
    const char *source = option(args, "--source", true), *out = option(args, "--output", true);
    project = document(option(args, "--manifest", true));
    read_shim(option(args, "--shim", true));
    int cwd = open(".", O_RDONLY);
    if (cwd < 0 || chdir(source))
        fail("cannot enter", source);
    const char *version = str(member(project, "version"));
    load_policy(&policy, project, version);
    sanitize_sources();
    if (!hex_string(str(member(project, "source_pin")), 40))
        fail("invalid source pin", version);
    ram_size = number(member(project, "rdram_bytes"));
    rom_size = number(member(project, "rom_bytes"));
    unsigned clock = number(member(project, "video_clock_hz"));
    if (!clock || (ram_size != 0x400000 && ram_size != 0x800000))
        fail("invalid memory configuration", version);
    validate_dump(version);
    char *script = NULL, *code = NULL;
    size_t script_size = 0, code_size = 0;
    FILE *ld = open_memstream(&script, &script_size), *c = open_memstream(&code, &code_size);
    if (!ld || !c)
        fail("cannot open output streams", out);
    addresses(ld);
    fputs("/* Generated explicit bindings; no original game code. */\n#include \"boot.h\"\nextern "
          "long long n64c_boot_missing(const char *);\n",
          c);
    Json *stops = member(project, "stops");
    each(i, stops) {
        const char *s = keyof(stops, i);
        fprintf(c, "long long %s(void) { return n64c_boot_missing(\"%s\"); }\n", s, s);
    }
    const char *entry = symbol_name(str(member(project, "entry")));
    fprintf(c, "extern int %s(void);\nint n64c_boot_entry(void) { return %s(); }\n", entry, entry);
    fprintf(c,
            "const u32 n64c_boot_ram_bytes = %uu;\nconst u32 n64c_boot_video_clock = %uu;\nconst "
            "u32 n64c_boot_rom_bytes = %uu;\n",
            ram_size, clock, rom_size);
    loads(c);
    resources(c);
    system_fields(c);
    if (fclose(c) || fclose(ld))
        fail("cannot generate bindings", out);
    if (fchdir(cwd) || close(cwd))
        fail("cannot restore directory", source);
    if (mkdir(out, 0777) && errno != EEXIST)
        fail("cannot create", out);
    write_text(out, "bindings.ld", script);
    write_text(out, "bindings.c", code);
    free(code);
    free(script);
    free_policy(&policy);
    free(occupied.rows);
    free(physical.rows);
    free(opaque.rows);
    NativeJson_Free(project);
    NativeJson_Free(shim_map);
    NativeJson_Free(shim_calls);
    NativeJson_Free(evidence);
    return 0;
}
