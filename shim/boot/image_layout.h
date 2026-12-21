// SPDX-License-Identifier: GPL-3.0-or-later
#include "../../code/qcommon/com_json.h"
#include <ctype.h>
#include <errno.h>
#include <regex.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

typedef struct {
    const char *name;
    bool current, any_overlay, initialized, overlay;
    unsigned long vma, lma;
    bool data_only;
    size_t ordinal;
    // The same source can supply resident and overlay sections. Retain both placements.
    bool resident;
    unsigned long resident_vma, resident_lma;
} Placement;

static void fail(const char *what, const char *name) {
    fprintf(stderr, "boot image: %s: %s\n", what, name);
    exit(2);
}
static char *read_text(const char *path, bool optional) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        if (optional && errno == ENOENT)
            return NULL;
        fail("cannot open", path);
    }
    if (fseek(f, 0, SEEK_END))
        fail("cannot seek", path);
    long size = ftell(f);
    if (size < 0 || fseek(f, 0, SEEK_SET))
        fail("cannot size", path);
    char *data = malloc((size_t)size + 1);
    if (!data || fread(data, 1, size, f) != (size_t)size || fclose(f))
        fail("cannot read", path);
    data[size] = 0;
    return data;
}
static Com_Json *document(const char *path) {
    char *data = read_text(path, false);
    Com_Json *doc = Com_JsonParse(data, strlen(data));
    free(data);
    if (!Com_JsonIsObject(doc))
        fail("invalid JSON object", path);
    return doc;
}
static Com_Json *array(Com_Json *obj, const char *name) {
    Com_Json *a = Com_JsonMember(obj, name);
    if (!Com_JsonIsArray(a))
        fail("expected array", name);
    return a;
}
static const char *str(Com_Json *node) {
    const char *s = Com_JsonGetString(node, NULL);
    if (!s || !*s)
        fail("expected string", "layout or manifest");
    return s;
}
static unsigned long address(Com_Json *node) {
    const char *s = str(node);
    char *end;
    errno = 0;
    unsigned long value = strtoul(s, &end, 16);
    if (errno || *end || value > 0xffffffffUL)
        fail("invalid address", s);
    return value;
}
static bool initialized(const char *spec) {
    if (strstr(spec, "bss") || strstr(spec, "COMMON"))
        return false;
    for (const char *p = spec; (p = strchr(p, '.')); p++) {
        size_t n = !strncmp(p, ".data", 5)     ? 5
                   : !strncmp(p, ".sdata", 6)  ? 6
                   : !strncmp(p, ".rodata", 7) ? 7
                                               : 0;
        if (n && !isalnum((unsigned char)p[n]) && p[n] != '_')
            return true;
    }
    return false;
}
static bool overlay_key(Com_Json *overlays, const char *section, unsigned long vma) {
    for (size_t i = 0; i < Com_JsonSize(overlays); i++) {
        Com_Json *key = Com_JsonAt(overlays, i);
        if (!strcmp(str(Com_JsonAt(key, 0)), section) && address(Com_JsonAt(key, 1)) == vma)
            return true;
    }
    return false;
}
static int compare_layout(const void *a, const void *b) {
    const Placement *x = a, *y = b;
    int order = strcmp(x->name, y->name);
    return order ? order : (x->ordinal > y->ordinal) - (x->ordinal < y->ordinal);
}
static size_t placements(Com_Json *layout, const char *version, Placement **out) {
    Com_Json *versions = Com_JsonMember(layout, "versions"),
               *overlays = array(layout, "overlays");
    if (!Com_JsonIsArray(Com_JsonMember(versions, version)))
        fail("unknown version", version);
    size_t count = 0, cap = 0;
    Placement *rows = NULL;
    for (size_t v = 0; v < Com_JsonSize(versions); v++) {
        const char *name = Com_JsonKeyAt(versions, v, NULL);
        Com_Json *sections = array(versions, name);
        bool current = !strcmp(name, version);
        for (size_t i = 0; i < Com_JsonSize(sections); i++) {
            Com_Json *section = Com_JsonAt(sections, i), *units = array(section, "units");
            unsigned long vma = address(Com_JsonMember(section, "vma")),
                          lma = address(Com_JsonMember(section, "lma"));
            bool overlay = overlay_key(overlays, str(Com_JsonMember(section, "section")), vma);
            for (size_t j = 0; j < Com_JsonSize(units); j++) {
                Com_Json *pair = Com_JsonAt(units, j);
                if (count == cap) {
                    cap = cap ? cap * 2 : 256;
                    rows = realloc(rows, cap * sizeof(*rows));
                    if (!rows)
                        fail("allocation failed", "layout");
                }
                bool holds = current && initialized(str(Com_JsonAt(pair, 1)));
                rows[count] = (Placement){str(Com_JsonAt(pair, 0)),
                                          current,
                                          overlay,
                                          holds,
                                          overlay && holds,
                                          vma,
                                          lma,
                                          false,
                                          count,
                                          holds && !overlay,
                                          vma,
                                          lma};
                count++;
            }
        }
    }
    if (count)
        qsort(rows, count, sizeof(*rows), compare_layout);
    size_t n = 0;
    for (size_t i = 0; i < count; i++) {
        Placement r = rows[i];
        if (!n || strcmp(rows[n - 1].name, r.name)) {
            rows[n++] = r;
            continue;
        }
        Placement *p = &rows[n - 1];
        p->current |= r.current;
        if (r.resident && !p->resident) {
            p->resident = true;
            p->resident_vma = r.resident_vma;
            p->resident_lma = r.resident_lma;
        }
        p->any_overlay |= r.any_overlay;
        if (r.initialized && !p->initialized) {
            p->vma = r.vma;
            p->lma = r.lma;
        }
        p->initialized |= r.initialized;
        if (r.overlay) {
            if (p->overlay && (p->vma != r.vma || p->lma != r.lma))
                fail("overlay data unit in two sections", r.name);
            p->overlay = true;
            p->vma = r.vma;
            p->lma = r.lma;
        }
    }
    *out = rows;
    return n;
}
static inline void set(Com_Json *obj, const char *key, Com_Json *value) {
    if (!value || !Com_JsonSet(obj, key, value))
        fail("cannot set", key);
}
static inline void append(Com_Json *arr, Com_Json *value) {
    if (!value || !Com_JsonAppend(arr, value))
        fail("cannot append", "release manifest");
}
