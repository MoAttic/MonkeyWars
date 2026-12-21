// SPDX-License-Identifier: GPL-3.0-or-later
// Compile ROM byte layouts into the checked byte-order programs consumed by pack_cart.
#include <stdint.h>
static const char *symbol_name(const char *s) {
    if (!identifier(s))
        fail("invalid C symbol", s);
    return s;
}
static unsigned integer(Json *v) {
    long long n = NativeJson_GetInteger(v);
    if (!NativeJson_IsInteger(v) || n < 0 || n > UINT32_MAX)
        fail("invalid 32-bit integer", "manifest");
    return (unsigned)n;
}
static unsigned number(Json *v) {
    if (!NativeJson_IsString(v))
        return integer(v);
    const char *s = str(v);
    char *e;
    errno = 0;
    unsigned long n = strtoul(s, &e, 0);
    if (errno || *e || n > UINT32_MAX)
        fail("invalid 32-bit value", s);
    return (unsigned)n;
}
static unsigned scalar_width(Json *v) {
    unsigned n = integer(v);
    if (n != 1 && n != 2 && n != 4)
        fail("invalid scalar width", "layout");
    return n;
}
static const char *layout_key(const char *s) {
    if (!*s || (*s == '0' && s[1]) || strspn(s, "0123456789") != strlen(s) ||
        strtoul(s, NULL, 10) > UINT32_MAX)
        fail("invalid layout tag", s);
    return s;
}
static unsigned field_size(const char *s, bool limited) {
    unsigned width = 0, n = 0;
    for (const char *p = s; *p; p++) {
        if (*p == ' ' && p != s && p[1] && p[1] != ' ')
            continue;
        if (*p < '1' || *p > '8' || (limited && ++n > 63))
            fail("invalid field widths", s);
        width += *p - '0';
    }
    if (!width)
        fail("missing field widths", s);
    return width;
}
typedef struct {
    Json *types;
    const char *root;
} Graph;
static const char *type_name(Graph g, size_t i) {
    if (!i)
        return g.root;
    const char *s = keyof(g.types, i - 1);
    return strcmp(s, g.root) < 0 ? s : keyof(g.types, i);
}
static size_t reference(Graph g, const char *name) {
    each(i, g.types) if (!strcmp(name, type_name(g, i))) return i;
    fail("graph names no such type", name);
    return 0;
}
static const char *record_fields(Graph g, const char *name) {
    return str(member(member(g.types, name), "fields"));
}
static void graph_fields(FILE *f, Graph g, const char *fields) {
    char *text = strdup(fields), *save;
    bool first = true;
    for (char *s = strtok_r(text, " \t\n\r", &save); s; s = strtok_r(NULL, " \t\n\r", &save)) {
        if (!first)
            fputc(' ', f);
        first = false;
        if (*s == '@') {
            char *e;
            unsigned long section = strtoul(s + 1, &e, 10);
            if (!isdigit((unsigned char)s[1]) || *e != ':' || section > UINT32_MAX)
                fail("invalid graph reference", s);
            fprintf(f, "@%lu:%zu", section, reference(g, symbol_name(e + 1)));
        } else {
            field_size(s, false);
            fputs(s, f);
        }
    }
    if (first)
        fail("empty graph record", fields);
    free(text);
}
static void graph_expr(FILE *f, Json *expr, const char *header) {
    unsigned mul = integer(member(expr, "multiply")), divisor = integer(member(expr, "divide"));
    Json *fields = array(expr, "fields");
    if (!mul || !divisor || countof(expr) != 3 || !countof(fields) || countof(fields) > 8)
        fail("invalid count expression", header);
    fprintf(f, ":%u/%u:", mul, divisor);
    each(i, fields) {
        Json *field = at(fields, i);
        if (!NativeJson_IsArray(field) || countof(field) != 2)
            fail("invalid count field", header);
        unsigned offset = integer(at(field, 0)), width = scalar_width(at(field, 1)), pos = 0;
        bool match = false;
        for (const char *p = header; *p; p++) {
            if (isspace((unsigned char)*p))
                continue;
            if (*p == '@') {
                pos += 4;
                p += strcspn(p, " \t\n\r") - 1;
                continue;
            }
            if (pos == offset && *p == '0' + (int)width)
                match = true;
            pos += *p - '0';
        }
        if (!match)
            fail("count must read a scalar field", header);
        fprintf(f, "%s%u/%u", i ? "," : "", offset, width);
    }
}
static void graph_selection(FILE *f, Graph g, Json *v, bool slots, bool variants) {
    Json *layouts = member(v, "layouts");
    if (!NativeJson_IsObject(layouts) || !countof(layouts))
        fail("empty layouts", g.root);
    Json *tag = member(v, slots ? "select" : "tag");
    unsigned off = integer(member(tag, "offset")), width = scalar_width(member(tag, "width")),
             stride = 0;
    if (slots) {
        unsigned n = integer(member(v, "count")), step = integer(member(tag, "step"));
        stride = integer(member(v, "stride"));
        const char *rest = str(member(v, "rest"));
        unsigned size = field_size(record_fields(g, rest), false);
        if (countof(v) != 5 || countof(tag) != 3 || !n || n > 65535 || !stride || stride > 65535 ||
            off < n * stride ||
            (uint64_t)off + (uint64_t)(n - 1) * step + width > (uint64_t)n * stride + size)
            fail("invalid slot selector", rest);
        fprintf(f, "%zu,%u,%u:%u/%u/%u:", reference(g, rest), n, stride, off, width, step);
    } else {
        if (countof(v) != 2 || countof(tag) != 2)
            fail("invalid selection", g.root);
        fprintf(f, "%u/%u:", off, width);
    }
    each(i, layouts) {
        const char *part = str(at(layouts, i));
        if (slots && field_size(record_fields(g, part), false) != stride)
            fail("invalid slot size", part);
        if (variants)
            record_fields(g, part);
        fprintf(f, "%s%s=%zu", i ? "," : "", layout_key(keyof(layouts, i)), reference(g, part));
    }
}
static void graph_program(FILE *f, Json *item) {
    Graph g = {member(item, "types"), str(member(item, "root"))};
    if (!member(g.types, g.root) || !NativeJson_IsNull(member(item, "fields")))
        fail("invalid graph", g.root);
    each(i, g.types) {
        const char *name = type_name(g, i);
        Json *body = member(g.types, name);
        if (!NativeJson_IsObject(body) || countof(body) != 1)
            fail("invalid graph body", name);
        const char *shape = keyof(body, 0);
        Json *v = at(body, 0);
        if (i)
            fputc(';', f);
        if (!strcmp(shape, "fields")) {
            fputs("F:", f);
            graph_fields(f, g, str(v));
        } else if (!strcmp(shape, "leaf") || !strcmp(shape, "planes")) {
            bool planes = *shape == 'p';
            if (planes) {
                if (strchr(record_fields(g, str(v)), '@'))
                    fail("planes with references", name);
            } else if (!member(member(g.types, str(v)), "variants"))
                record_fields(g, str(v));
            fprintf(f, "%c:%zu", planes ? 'X' : 'L', reference(g, str(v)));
        } else if (!strcmp(shape, "counted") || !strcmp(shape, "chain")) {
            bool chain = !strcmp(shape, "chain");
            const char *head = str(member(v, "head")), *elem = str(member(v, "element"));
            if (countof(v) != (chain ? 4u : 3u))
                fail("invalid counted type", name);
            fprintf(f, "%c:%zu,%zu", chain ? 'C' : 'A', reference(g, head), reference(g, elem));
            graph_expr(f, member(v, "count"), record_fields(g, head));
            if (chain)
                graph_expr(f, member(v, "payload"), record_fields(g, elem));
            else if (!member(member(g.types, elem), "variants"))
                record_fields(g, elem);
        } else if (!strcmp(shape, "packed")) {
            if (NativeJson_IsNull(v))
                fputs("P:-", f);
            else
                fprintf(f, "P:%zu", reference(g, str(v)));
        } else if (!strcmp(shape, "head_then")) {
            if (!NativeJson_IsArray(v) || countof(v) != 2)
                fail("invalid record pair", name);
            each(j, v) record_fields(g, str(at(v, j)));
            fprintf(f, "R:%zu,%zu", reference(g, str(at(v, 0))), reference(g, str(at(v, 1))));
        } else if (!strcmp(shape, "variants") || !strcmp(shape, "slots")) {
            fputs(*shape == 's' ? "S:" : "T:", f);
            graph_selection(f, g, v, *shape == 's', *shape == 'v');
        } else if (!strcmp(shape, "directory")) {
            if (NativeJson_IsArray(v) && countof(v)) {
                fputs("D:", f);
                each(j, v) {
                    if (j)
                        fputc(',', f);
                    if (NativeJson_IsNull(at(v, j)))
                        fputc('-', f);
                    else
                        fprintf(f, "%zu", reference(g, str(at(v, j))));
                }
            } else if (countof(v) == 1 && member(v, "each"))
                fprintf(f, "E:%zu", reference(g, str(member(v, "each"))));
            else {
                fputs("G:", f);
                graph_selection(f, g, v, false, false);
            }
        } else
            fail("invalid graph type", shape);
    }
}
typedef struct {
    const char *kind;
    char *fields;
    unsigned width;
} Descriptor;
static Descriptor descriptor(Json *row, bool unpacked, bool boot) {
    const char *kind = str(member(row, "kind"));
    if (!boot && member(row, "raw_prefix_bytes"))
        fail("raw prefix outside resident load", kind);
    Json *fields = member(row, "fields"), *tag = member(row, "tag"),
         *layouts = member(row, "layouts");
    if (!strcmp(kind, "graph") && unpacked) {
        char *text = NULL;
        size_t n = 0;
        FILE *f = open_memstream(&text, &n);
        if (!f)
            fail("cannot allocate", kind);
        graph_program(f, row);
        if (fclose(f))
            fail("cannot generate", kind);
        return (Descriptor){"GRAPH", text, 1};
    }
    if (!NativeJson_IsNull(member(row, "root")) || !NativeJson_IsNull(member(row, "types")))
        fail("unexpected graph", kind);
    if (!strcmp(kind, "tagged")) {
        if (!NativeJson_IsNull(fields) || countof(tag) != 2 || !NativeJson_IsObject(layouts) ||
            !countof(layouts) || countof(layouts) > 16)
            fail("invalid tagged layout", kind);
        unsigned off = integer(member(tag, "offset")), width = scalar_width(member(tag, "width"));
        char *text = format_text("%u/%u", off, width);
        each(i, layouts) {
            const char *s = str(at(layouts, i));
            if (field_size(s, true) < (uint64_t)off + width)
                fail("record shorter than tag", s);
            char *next = format_text("%s;%s=%s", text, layout_key(keyof(layouts, i)), s);
            free(text);
            text = next;
        }
        return (Descriptor){"TAGGED", text, 1};
    }
    if (!NativeJson_IsNull(tag) || !NativeJson_IsNull(layouts))
        fail("unexpected tag", kind);
    if (!strcmp(kind, "fields"))
        return (Descriptor){"STRUCT", strdup(str(fields)), field_size(str(fields), true)};
    if (!NativeJson_IsNull(fields))
        fail("unexpected fields", kind);
    if (!strcmp(kind, "raw"))
        return (Descriptor){"RAW", NULL, 1};
    if (!strcmp(kind, "swap16") || (!unpacked && !strcmp(kind, "u16")))
        return (Descriptor){"SWAP16", NULL, 2};
    if (!strcmp(kind, "swap32") || (!unpacked && !strcmp(kind, "u32")))
        return (Descriptor){"SWAP32", NULL, 4};
    if (!unpacked && !strcmp(kind, "alctl"))
        return (Descriptor){"ALCTL", NULL, 1};
    fail("invalid descriptor", kind);
    return (Descriptor){0};
}
