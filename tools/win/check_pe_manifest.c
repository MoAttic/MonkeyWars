/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Inspects Windows PE/PE32+ RT_MANIFEST (type 24) and RT_GROUP_ICON (type 14) resources. */
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RT_GROUP_ICON 14u
#define RT_MANIFEST 24u

typedef struct {
    uint32_t vaddr;
    uint32_t vsize;
    uint32_t raw_ptr;
    uint32_t raw_size;
} Section;

/* What the command line asks of the image. */
typedef struct {
    const char *path;
    const char *level;
    const char *version;
    bool icon;
} Options;

/* The image and its resource section. */
typedef struct {
    const char *path;
    uint8_t *data;
    size_t len;
    Section *secs;
    uint16_t nsec;
    size_t rsrc_base;
} Image;

/* One entry of a resource directory. The high bit of the target marks a directory, that of the id a name. */
typedef struct {
    uint32_t id;
    uint32_t target;
} Entry;

/* The resources of the two types the check asks about. */
typedef struct {
    int manifests;
    uint32_t manifest_id;
    uint32_t manifest_lang;
    const uint8_t *manifest;
    size_t manifest_len;
    bool icon1;
} Found;

static uint16_t u16le(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t u32le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int rva_to_offset(const Section *secs, uint16_t nsec, uint32_t rva, size_t file_len, size_t *out) {
    for (uint16_t i = 0; i < nsec; i++) {
        uint32_t span = secs[i].vsize > secs[i].raw_size ? secs[i].vsize : secs[i].raw_size;
        if (rva >= secs[i].vaddr && (uint64_t)(rva - secs[i].vaddr) < (uint64_t)span) {
            uint64_t off = (uint64_t)secs[i].raw_ptr + (uint64_t)(rva - secs[i].vaddr);
            if (off <= file_len) {
                *out = (size_t)off;
                return 1;
            }
        }
    }
    return 0;
}

static int mem_contains(const uint8_t *hay, size_t hlen, const char *needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0) return 1;
    if (nlen > hlen) return 0;
    for (size_t i = 0; i + nlen <= hlen; i++) {
        if (memcmp(hay + i, needle, nlen) == 0) return 1;
    }
    return 0;
}

/* The version attribute of the Shimmy.* assemblyIdentity, which carries the exe's four part version. */
static int identity_version_is(const uint8_t *hay, size_t hlen, const char *want) {
    static const char key[] = "name=\"Shimmy.";
    static const char attr[] = "version=\"";
    size_t klen = sizeof key - 1, alen = sizeof attr - 1, wlen = strlen(want);
    for (size_t i = 0; i + klen <= hlen; i++) {
        if (memcmp(hay + i, key, klen) != 0) continue;
        for (size_t j = i + klen; j + alen + wlen + 1 <= hlen; j++) {
            if (hay[j] == '>') return 0;
            if (memcmp(hay + j, attr, alen) == 0) {
                return memcmp(hay + j + alen, want, wlen) == 0 && hay[j + alen + wlen] == '"';
            }
        }
    }
    return 0;
}

static const char *base_name(const char *path) {
    const char *slash = strrchr(path, '/');
    const char *bslash = strrchr(path, '\\');
    /* Pointers are ordered only when both point into the path. */
    bool later = slash && bslash && bslash > slash;
    const char *p = !slash || later ? bslash : slash;
    return p ? p + 1 : path;
}

/* Reports what is wrong with the image. */
static bool fail(const char *path, const char *format, ...) {
    va_list args;
    fprintf(stderr, "FAIL: %s ", path);
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
    return false;
}

static bool truncated(const char *path) {
    return fail(path, "has truncated PE headers");
}

static bool high(uint32_t word) {
    return (word & 0x80000000u) != 0;
}

/* Reads the whole file into the image. */
static bool read_file(Image *image) {
    FILE *f = fopen(image->path, "rb");
    if (!f) {
        fprintf(stderr, "FAIL: cannot open %s\n", image->path);
        return false;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return false;
    }
    long fsize = ftell(f);
    if (fsize < 0x40) {
        fclose(f);
        return fail(image->path, "is not a DOS/PE image");
    }
    rewind(f);
    image->len = (size_t)fsize;
    image->data = (uint8_t *)malloc(image->len);
    bool whole = image->data && fread(image->data, 1, image->len, f) == image->len;
    fclose(f);
    if (!whole) fprintf(stderr, "FAIL: read error on %s\n", image->path);
    return whole;
}

/* Finds the optional header and the number of bytes before its data directories. */
static bool find_headers(const Image *image, size_t *opt_off, size_t *directories) {
    const uint8_t *data = image->data;
    if (data[0] != 'M' || data[1] != 'Z') return fail(image->path, "is not a DOS/PE image");
    uint32_t pe_off = u32le(data + 0x3C);
    if ((uint64_t)pe_off + 24 > image->len || memcmp(data + pe_off, "PE\0\0", 4) != 0)
        return fail(image->path, "missing PE signature");
    *opt_off = pe_off + 24;
    if (*opt_off + 2 > image->len) return truncated(image->path);
    uint16_t magic = u16le(data + *opt_off);
    if (magic != 0x10Bu && magic != 0x20Bu) return fail(image->path, "unknown PE optional header magic 0x%x", magic);
    *directories = *opt_off + (magic == 0x10Bu ? 96 : 112);
    return *directories + 24 <= image->len || truncated(image->path);
}

/* Reads the section table. */
static bool read_sections(Image *image, size_t opt_off) {
    const uint8_t *coff = image->data + opt_off - 20;
    image->nsec = u16le(coff + 2);
    size_t sec_off = opt_off + u16le(coff + 16);
    if (sec_off + (size_t)image->nsec * 40 > image->len) return truncated(image->path);
    image->secs = (Section *)malloc(sizeof(Section) * (image->nsec ? image->nsec : 1));
    if (!image->secs) {
        fprintf(stderr, "FAIL: out of memory on %s\n", image->path);
        return false;
    }
    for (uint16_t i = 0; i < image->nsec; i++) {
        const uint8_t *e = image->data + sec_off + (size_t)i * 40;
        image->secs[i].vsize = u32le(e + 8);
        image->secs[i].vaddr = u32le(e + 12);
        image->secs[i].raw_size = u32le(e + 16);
        image->secs[i].raw_ptr = u32le(e + 20);
    }
    return true;
}

/* Reads the headers of the image and finds its resource section. */
static bool open_image(Image *image) {
    size_t opt_off, directories;
    if (!read_file(image) || !find_headers(image, &opt_off, &directories)) return false;
    uint32_t rva = u32le(image->data + directories + 16);
    uint32_t size = u32le(image->data + directories + 20);
    if (rva == 0 || size == 0) return fail(image->path, "expected exactly 1 RT_MANIFEST resource, found 0");
    if (!read_sections(image, opt_off)) return false;
    if (!rva_to_offset(image->secs, image->nsec, rva, image->len, &image->rsrc_base) ||
        image->rsrc_base + 16 > image->len)
        return fail(image->path, "resource RVA 0x%x does not map to any PE section", rva);
    return true;
}

/* The number of entries of a resource directory, those with a name first. */
static uint32_t entry_count(const Image *image, size_t dir) {
    return (uint32_t)u16le(image->data + dir + 12) + (uint32_t)u16le(image->data + dir + 14);
}

/* Reads one entry of a resource directory. False past the end of the file. */
static bool read_entry(const Image *image, size_t dir, uint32_t index, Entry *entry) {
    size_t at = dir + 16 + (size_t)index * 8;
    if (at + 8 > image->len) return false;
    entry->id = u32le(image->data + at);
    entry->target = u32le(image->data + at + 4);
    return true;
}

/* The directory an entry leads to. False for an entry of data and for a directory outside the file. */
static bool subdirectory(const Image *image, const Entry *entry, size_t *dir) {
    *dir = image->rsrc_base + (entry->target & 0x7FFFFFFFu);
    return high(entry->target) && *dir + 16 <= image->len;
}

/* Finds the bytes of one resource in the file. */
static bool resource_data(const Image *image, const Entry *lang, size_t *raw, uint32_t *size) {
    if (high(lang->id) || high(lang->target)) return false;
    size_t at = image->rsrc_base + lang->target;
    if (at + 8 > image->len) return false;
    *size = u32le(image->data + at + 4);
    return rva_to_offset(image->secs, image->nsec, u32le(image->data + at), image->len, raw) && *size <= image->len - *raw;
}

/* Notes each language of one resource. */
static void find_languages(const Image *image, uint32_t type, const Entry *resource, Found *found) {
    size_t dir;
    Entry lang;
    if (!subdirectory(image, resource, &dir)) return;
    uint32_t count = entry_count(image, dir);
    for (uint32_t i = 0; i < count && read_entry(image, dir, i, &lang); i++) {
        size_t raw = 0;
        uint32_t size = 0;
        if (!resource_data(image, &lang, &raw, &size)) continue;
        if (type == RT_MANIFEST) {
            found->manifests++;
            found->manifest_id = resource->id;
            found->manifest_lang = lang.id;
            found->manifest = image->data + raw;
            found->manifest_len = size;
        } else if (resource->id == 1u) {
            found->icon1 = true;
        }
    }
}

/* Walks the resource tree: the types, then their resources, then the languages. */
static void find_resources(const Image *image, Found *found) {
    Entry type, resource;
    uint32_t types = entry_count(image, image->rsrc_base);
    for (uint32_t i = 0; i < types && read_entry(image, image->rsrc_base, i, &type); i++) {
        size_t dir;
        if (type.id != RT_MANIFEST && type.id != RT_GROUP_ICON) continue;
        if (!subdirectory(image, &type, &dir)) continue;
        uint32_t resources = entry_count(image, dir);
        for (uint32_t k = 0; k < resources && read_entry(image, dir, k, &resource); k++)
            find_languages(image, type.id, &resource, found);
    }
}

/* Checks the text of the manifest against the options. */
static bool check_text(const Options *options, const Found *found) {
    static const char *const tokens[] = {"Microsoft.Windows.Common-Controls", "6.0.0.0", "dpiAware"};
    const uint8_t *text = found->manifest;
    size_t len = found->manifest_len;
    char wanted[64];
    if (snprintf(wanted, sizeof(wanted), "level=\"%s\"", options->level) >= (int)sizeof(wanted)) return false;
    const char *other = strcmp(options->level, "asInvoker") == 0 ? "requireAdministrator" : "asInvoker";
    if (!mem_contains(text, len, wanted)) return fail(options->path, "manifest missing %s", wanted);
    if (mem_contains(text, len, other)) return fail(options->path, "manifest unexpectedly contains %s", other);
    for (size_t i = 0; i < sizeof tokens / sizeof tokens[0]; i++)
        if (!mem_contains(text, len, tokens[i]))
            return fail(options->path, "manifest missing required Common-Controls / dpiAware tokens");
    if (options->version && !identity_version_is(text, len, options->version))
        return fail(options->path, "manifest assemblyIdentity version is not %s", options->version);
    return true;
}

/* Checks the resources the image holds against the options. */
static bool check_resources(const Options *options, const Found *found) {
    if (found->manifests != 1)
        return fail(options->path, "expected exactly 1 RT_MANIFEST resource, found %d", found->manifests);
    if (found->manifest_id != 1u)
        return fail(options->path, "expected RT_MANIFEST id=1, got id=%u lang=0x%x", found->manifest_id,
                    found->manifest_lang);
    if (!check_text(options, found)) return false;
    return !options->icon || found->icon1 || fail(options->path, "missing RT_GROUP_ICON id=1");
}

static bool usage(void) {
    fprintf(stderr, "usage: check_pe_manifest --expect-level asInvoker|requireAdministrator [--expect-version A.B.C.D] [--expect-icon] PE\n");
    return false;
}

static bool parse_options(int argc, char **argv, Options *options) {
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        bool followed = i + 1 < argc;
        if (followed && strcmp(arg, "--expect-level") == 0) {
            options->level = argv[++i];
        } else if (followed && strcmp(arg, "--expect-version") == 0) {
            options->version = argv[++i];
        } else if (strcmp(arg, "--expect-icon") == 0) {
            options->icon = true;
        } else if (arg[0] == '-') {
            return usage();
        } else if (!options->path) {
            options->path = arg;
        } else {
            fprintf(stderr, "unexpected argument: %s\n", arg);
            return false;
        }
    }
    if (!options->path || !options->level) return usage();
    bool known = strcmp(options->level, "asInvoker") == 0 || strcmp(options->level, "requireAdministrator") == 0;
    return known || usage();
}

int main(int argc, char **argv) {
    Options options = {0};
    if (!parse_options(argc, argv, &options)) return 2;
    Image image = {.path = options.path};
    Found found = {0};
    bool ok = open_image(&image);
    if (ok) {
        find_resources(&image, &found);
        ok = check_resources(&options, &found);
    }
    if (ok)
        printf("pe manifest ok: %s (%s, id=1, lang=0x%x)\n", base_name(options.path), options.level, found.manifest_lang);
    free(image.secs);
    free(image.data);
    return ok ? 0 : 1;
}
