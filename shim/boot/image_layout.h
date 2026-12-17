// SPDX-License-Identifier: GPL-3.0-or-later
#include "native_json.h"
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
static NativeJson *document(const char *path) {
    char *data = read_text(path, false);
    NativeJson *doc = NativeJson_Parse(data, strlen(data));
    free(data);
    if (!NativeJson_IsObject(doc))
        fail("invalid JSON object", path);
    return doc;
}
static NativeJson *array(NativeJson *obj, const char *name) {
    NativeJson *a = NativeJson_Member(obj, name);
    if (!NativeJson_IsArray(a))
        fail("expected array", name);
    return a;
}
static const char *str(NativeJson *node) {
    const char *s = NativeJson_GetString(node, NULL);
    if (!s || !*s)
        fail("expected string", "layout or manifest");
    return s;
}
static unsigned long address(NativeJson *node) {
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
static bool overlay_key(NativeJson *overlays, const char *section, unsigned long vma) {
    for (size_t i = 0; i < NativeJson_Size(overlays); i++) {
        NativeJson *key = NativeJson_At(overlays, i);
        if (!strcmp(str(NativeJson_At(key, 0)), section) && address(NativeJson_At(key, 1)) == vma)
            return true;
    }
    return false;
}
static int compare_layout(const void *a, const void *b) {
    const Placement *x = a, *y = b;
    int order = strcmp(x->name, y->name);
    return order ? order : (x->ordinal > y->ordinal) - (x->ordinal < y->ordinal);
}
static size_t placements(NativeJson *layout, const char *version, Placement **out) {
    NativeJson *versions = NativeJson_Member(layout, "versions"),
               *overlays = array(layout, "overlays");
    if (!NativeJson_IsArray(NativeJson_Member(versions, version)))
        fail("unknown version", version);
    size_t count = 0, cap = 0;
    Placement *rows = NULL;
    for (size_t v = 0; v < NativeJson_Size(versions); v++) {
        const char *name = NativeJson_KeyAt(versions, v, NULL);
        NativeJson *sections = array(versions, name);
        bool current = !strcmp(name, version);
        for (size_t i = 0; i < NativeJson_Size(sections); i++) {
            NativeJson *section = NativeJson_At(sections, i), *units = array(section, "units");
            unsigned long vma = address(NativeJson_Member(section, "vma")),
                          lma = address(NativeJson_Member(section, "lma"));
            bool overlay = overlay_key(overlays, str(NativeJson_Member(section, "section")), vma);
            for (size_t j = 0; j < NativeJson_Size(units); j++) {
                NativeJson *pair = NativeJson_At(units, j);
                if (count == cap) {
                    cap = cap ? cap * 2 : 256;
                    rows = realloc(rows, cap * sizeof(*rows));
                    if (!rows)
                        fail("allocation failed", "layout");
                }
                bool holds = current && initialized(str(NativeJson_At(pair, 1)));
                rows[count] = (Placement){str(NativeJson_At(pair, 0)),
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
static inline void set(NativeJson *obj, const char *key, NativeJson *value) {
    if (!value || !NativeJson_Set(obj, key, value))
        fail("cannot set", key);
}
static inline void append(NativeJson *arr, NativeJson *value) {
    if (!value || !NativeJson_Append(arr, value))
        fail("cannot append", "release manifest");
}
