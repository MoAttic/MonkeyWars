/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Inspects Windows PE/PE32+ RT_MANIFEST (type 24) and RT_GROUP_ICON (type 14) resources. */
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
    const char *p = !slash || (bslash && bslash > slash) ? bslash : slash;
    return p ? p + 1 : path;
}

static int truncated(const char *path, void *data) {
    fprintf(stderr, "FAIL: %s has truncated PE headers\n", path);
    free(data);
    return 1;
}

int main(int argc, char **argv) {
    const char *pe_path = NULL;
    const char *expect_level = NULL;
    const char *expect_version = NULL;
    int expect_icon = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--expect-level") == 0 && i + 1 < argc) {
            expect_level = argv[++i];
        } else if (strcmp(argv[i], "--expect-version") == 0 && i + 1 < argc) {
            expect_version = argv[++i];
        } else if (strcmp(argv[i], "--expect-icon") == 0) {
            expect_icon = 1;
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "usage: check_pe_manifest --expect-level asInvoker|requireAdministrator [--expect-version A.B.C.D] [--expect-icon] PE\n");
            return 2;
        } else if (!pe_path) {
            pe_path = argv[i];
        } else {
            fprintf(stderr, "unexpected argument: %s\n", argv[i]);
            return 2;
        }
    }
    if (!pe_path || !expect_level ||
        (strcmp(expect_level, "asInvoker") != 0 && strcmp(expect_level, "requireAdministrator") != 0)) {
        fprintf(stderr, "usage: check_pe_manifest --expect-level asInvoker|requireAdministrator [--expect-version A.B.C.D] [--expect-icon] PE\n");
        return 2;
    }

    FILE *f = fopen(pe_path, "rb");
    if (!f) {
        fprintf(stderr, "FAIL: cannot open %s\n", pe_path);
        return 1;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return 1;
    }
    long fsize = ftell(f);
    if (fsize < 0x40) {
        fclose(f);
        fprintf(stderr, "FAIL: %s is not a DOS/PE image\n", pe_path);
        return 1;
    }
    rewind(f);
    size_t len = (size_t)fsize;
    uint8_t *data = (uint8_t *)malloc(len);
    if (!data || fread(data, 1, len, f) != len) {
        free(data);
        fclose(f);
        fprintf(stderr, "FAIL: read error on %s\n", pe_path);
        return 1;
    }
    fclose(f);

    if (data[0] != 'M' || data[1] != 'Z') {
        fprintf(stderr, "FAIL: %s is not a DOS/PE image\n", pe_path);
        free(data);
        return 1;
    }
    uint32_t pe_off = u32le(data + 0x3C);
    if ((uint64_t)pe_off + 24 > len || memcmp(data + pe_off, "PE\0\0", 4) != 0) {
        fprintf(stderr, "FAIL: %s missing PE signature\n", pe_path);
        free(data);
        return 1;
    }
    uint16_t num_sections = u16le(data + pe_off + 6);
    uint16_t opt_size = u16le(data + pe_off + 20);
    size_t opt_off = pe_off + 24;
    if (opt_off + 2 > len) return truncated(pe_path, data);
    uint16_t magic = u16le(data + opt_off);
    size_t dd_off;
    if (magic == 0x10Bu) {
        dd_off = opt_off + 96;
    } else if (magic == 0x20Bu) {
        dd_off = opt_off + 112;
    } else {
        fprintf(stderr, "FAIL: %s unknown PE optional header magic 0x%x\n", pe_path, magic);
        free(data);
        return 1;
    }
    if (dd_off + 24 > len) return truncated(pe_path, data);
    uint32_t rsrc_rva = u32le(data + dd_off + 16);
    uint32_t rsrc_size = u32le(data + dd_off + 20);
    if (rsrc_rva == 0 || rsrc_size == 0) {
        fprintf(stderr, "FAIL: %s expected exactly 1 RT_MANIFEST resource, found 0\n", pe_path);
        free(data);
        return 1;
    }

    size_t sec_off = opt_off + opt_size;
    if (sec_off + (size_t)num_sections * 40 > len) return truncated(pe_path, data);
    Section *secs = (Section *)malloc(sizeof(Section) * (num_sections ? num_sections : 1));
    if (!secs) {
        fprintf(stderr, "FAIL: out of memory on %s\n", pe_path);
        free(data);
        return 1;
    }
    for (uint16_t i = 0; i < num_sections; i++) {
        const uint8_t *e = data + sec_off + (size_t)i * 40;
        secs[i].vsize = u32le(e + 8);
        secs[i].vaddr = u32le(e + 12);
        secs[i].raw_size = u32le(e + 16);
        secs[i].raw_ptr = u32le(e + 20);
    }

    size_t rsrc_base = 0;
    if (!rva_to_offset(secs, num_sections, rsrc_rva, len, &rsrc_base) || rsrc_base + 16 > len) {
        fprintf(stderr, "FAIL: %s resource RVA 0x%x does not map to any PE section\n", pe_path, rsrc_rva);
        free(secs);
        free(data);
        return 1;
    }

    int manifest_count = 0;
    uint32_t manifest_id = 0, manifest_lang = 0;
    const uint8_t *manifest_data = NULL;
    size_t manifest_len = 0;
    int has_icon1 = 0;

    uint32_t root_count = (uint32_t)u16le(data + rsrc_base + 12) + (uint32_t)u16le(data + rsrc_base + 14);
    for (uint32_t ti = 0; ti < root_count; ti++) {
        size_t te = rsrc_base + 16 + (size_t)ti * 8;
        if (te + 8 > len) break;
        uint32_t type_id = u32le(data + te);
        uint32_t type_tgt = u32le(data + te + 4);
        if ((type_id & 0x80000000u) || !(type_tgt & 0x80000000u)) continue;
        if (type_id != RT_MANIFEST && type_id != RT_GROUP_ICON) continue;

        size_t id_dir = rsrc_base + (type_tgt & 0x7FFFFFFFu);
        if (id_dir + 16 > len) continue;
        uint32_t id_count = (uint32_t)u16le(data + id_dir + 12) + (uint32_t)u16le(data + id_dir + 14);
        for (uint32_t ii = 0; ii < id_count; ii++) {
            size_t ie = id_dir + 16 + (size_t)ii * 8;
            if (ie + 8 > len) break;
            uint32_t res_id = u32le(data + ie);
            uint32_t res_tgt = u32le(data + ie + 4);
            if (!(res_tgt & 0x80000000u)) continue;

            size_t lang_dir = rsrc_base + (res_tgt & 0x7FFFFFFFu);
            if (lang_dir + 16 > len) continue;
            uint32_t lang_count = (uint32_t)u16le(data + lang_dir + 12) + (uint32_t)u16le(data + lang_dir + 14);
            for (uint32_t li = 0; li < lang_count; li++) {
                size_t le = lang_dir + 16 + (size_t)li * 8;
                if (le + 8 > len) break;
                uint32_t lang_id = u32le(data + le);
                uint32_t data_tgt = u32le(data + le + 4);
                if ((lang_id & 0x80000000u) || (data_tgt & 0x80000000u)) continue;
                size_t de = rsrc_base + (data_tgt & 0x7FFFFFFFu);
                if (de + 8 > len) continue;
                uint32_t data_rva = u32le(data + de);
                uint32_t data_size = u32le(data + de + 4);
                size_t raw = 0;
                if (!rva_to_offset(secs, num_sections, data_rva, len, &raw) || data_size > len - raw) continue;

                if (type_id == RT_MANIFEST) {
                    manifest_count++;
                    manifest_id = res_id;
                    manifest_lang = lang_id;
                    manifest_data = data + raw;
                    manifest_len = data_size;
                } else if (type_id == RT_GROUP_ICON) {
                    if (!(res_id & 0x80000000u) && res_id == 1u) {
                        has_icon1 = 1;
                    }
                }
            }
        }
    }

    int rc = 0;
    if (manifest_count != 1) {
        fprintf(stderr, "FAIL: %s expected exactly 1 RT_MANIFEST resource, found %d\n", pe_path, manifest_count);
        rc = 1;
    } else if ((manifest_id & 0x80000000u) || manifest_id != 1u) {
        fprintf(stderr, "FAIL: %s expected RT_MANIFEST id=1, got id=%u lang=0x%x\n",
                pe_path, manifest_id, manifest_lang);
        rc = 1;
    } else {
        char wanted[64];
        snprintf(wanted, sizeof(wanted), "level=\"%s\"", expect_level);
        const char *other = strcmp(expect_level, "asInvoker") == 0 ? "requireAdministrator" : "asInvoker";
        if (!mem_contains(manifest_data, manifest_len, wanted)) {
            fprintf(stderr, "FAIL: %s manifest missing %s\n", pe_path, wanted);
            rc = 1;
        } else if (mem_contains(manifest_data, manifest_len, other)) {
            fprintf(stderr, "FAIL: %s manifest unexpectedly contains %s\n", pe_path, other);
            rc = 1;
        } else if (!mem_contains(manifest_data, manifest_len, "Microsoft.Windows.Common-Controls") ||
                   !mem_contains(manifest_data, manifest_len, "6.0.0.0") ||
                   !mem_contains(manifest_data, manifest_len, "dpiAware")) {
            fprintf(stderr, "FAIL: %s manifest missing required Common-Controls / dpiAware tokens\n", pe_path);
            rc = 1;
        } else if (expect_version && !identity_version_is(manifest_data, manifest_len, expect_version)) {
            fprintf(stderr, "FAIL: %s manifest assemblyIdentity version is not %s\n", pe_path, expect_version);
            rc = 1;
        }
    }

    if (rc == 0 && expect_icon && !has_icon1) {
        fprintf(stderr, "FAIL: %s missing RT_GROUP_ICON id=1\n", pe_path);
        rc = 1;
    }

    if (rc == 0) {
        printf("pe manifest ok: %s (%s, id=1, lang=0x%x)\n", base_name(pe_path), expect_level, manifest_lang);
    }
    free(secs);
    free(data);
    return rc;
}
