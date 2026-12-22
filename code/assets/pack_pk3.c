/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Uncompressed STORE-mode .pk3 reader backed by mmap (POSIX) or pread/file I/O. */
#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#endif

#include "assets/pack_pk3.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#if defined(_WIN32)
#include <io.h>
#else
#include <sys/mman.h>
#include <unistd.h>
#endif

typedef struct {
    uint32_t name_off;
    uint32_t name_hash;
    uint32_t local_offset;
    uint32_t size;
    uint32_t crc;
} Pk3Entry;

struct Pack_Pk3 {
    int fd;
    uint8_t *mapped;
    uint64_t file_size;
    Pk3Entry *entries;
    size_t count;
    char *names;
    size_t names_size;
    uint32_t *hash_slots; /* 1-based index into entries[], 0 = empty */
    size_t hash_cap;
};

static void set_err(char *error, size_t cap, const char *msg)
{
    if (error && cap) snprintf(error, cap, "%s", msg);
}

static uint16_t read_le16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint32_t fnv1a(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; ++s) {
        h ^= (unsigned char)*s;
        h *= 16777619u;
    }
    return h;
}

static uint32_t pk3_crc32(const uint8_t *bytes, size_t size)
{
    static uint32_t table[256];
    if (!table[1]) {
        for (uint32_t n = 0; n < 256u; ++n) {
            uint32_t c = n;
            for (int k = 0; k < 8; ++k) c = (c & 1u) ? (0xedb88320u ^ (c >> 1)) : (c >> 1);
            table[n] = c;
        }
    }
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < size; ++i) crc = table[(crc ^ bytes[i]) & 0xffu] ^ (crc >> 8);
    return ~crc;
}

static bool read_at(const Pack_Pk3 *pk3, uint64_t offset, void *out, size_t size)
{
    if (offset > pk3->file_size || size > pk3->file_size - offset) return false;
    if (size == 0) return true;
    if (pk3->mapped) {
        memcpy(out, pk3->mapped + offset, size);
        return true;
    }
    uint8_t *dst = (uint8_t *)out;
    size_t done = 0;
    while (done < size) {
#if defined(_WIN32)
        if (_lseeki64(pk3->fd, (long long)(offset + done), SEEK_SET) < 0) return false;
        const unsigned chunk = (size - done) > 0x40000000u ? 0x40000000u : (unsigned)(size - done);
        const int n = _read(pk3->fd, dst + done, chunk);
        if (n <= 0) return false;
        done += (size_t)n;
#else
        const ssize_t n = pread(pk3->fd, dst + done, size - done, (off_t)(offset + done));
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        done += (size_t)n;
#endif
    }
    return true;
}

static const char *g_sort_names;

static int cmp_entry(const void *a, const void *b)
{
    const Pk3Entry *x = (const Pk3Entry *)a;
    const Pk3Entry *y = (const Pk3Entry *)b;
    return strcmp(g_sort_names + x->name_off, g_sort_names + y->name_off);
}

static bool safe_rel_path(const char *path, size_t len)
{
    if (!len || path[0] == '/' || path[len - 1] == '/') return false;
    size_t seg = 0;
    for (size_t i = 0; i <= len; ++i) {
        const char c = i < len ? path[i] : '/';
        if (c == '\\' || c == '\0') return false;
        if (c == '/') {
            if (seg == 0) return false;
            if (seg == 1 && path[i - 1] == '.') return false;
            if (seg == 2 && path[i - 2] == '.' && path[i - 1] == '.') return false;
            seg = 0;
        } else {
            ++seg;
        }
    }
    return true;
}

static Pack_Pk3 *open_impl(const char *path, bool allow_mmap, char *error, size_t error_cap)
{
    if (!path || !*path) {
        set_err(error, error_cap, "invalid pk3 path");
        return nullptr;
    }
    int flags = O_RDONLY;
#ifdef O_BINARY
    flags |= O_BINARY;
#endif
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
    int fd = open(path, flags);
    if (fd < 0) {
        set_err(error, error_cap, "cannot open pk3 file");
        return nullptr;
    }
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 22) {
        close(fd);
        set_err(error, error_cap, "not a valid pk3 file");
        return nullptr;
    }
    Pack_Pk3 *pk3 = calloc(1, sizeof *pk3);
    if (!pk3) {
        close(fd);
        set_err(error, error_cap, "out of memory");
        return nullptr;
    }
    pk3->fd = fd;
    pk3->file_size = (uint64_t)st.st_size;

#if !defined(_WIN32)
    if (allow_mmap && pk3->file_size <= (uint64_t)SIZE_MAX) {
        void *p = mmap(nullptr, (size_t)pk3->file_size, PROT_READ, MAP_PRIVATE, fd, 0);
        if (p != MAP_FAILED) pk3->mapped = (uint8_t *)p;
    }
#else
    (void)allow_mmap;
#endif

    const size_t tail = pk3->file_size < 65557u ? (size_t)pk3->file_size : 65557u;
    uint8_t *buf = malloc(tail);
    if (!buf || !read_at(pk3, pk3->file_size - tail, buf, tail)) {
        free(buf);
        Pack_Pk3Close(pk3);
        set_err(error, error_cap, "cannot read pk3 tail");
        return nullptr;
    }
    long eocd = -1;
    for (long i = (long)tail - 22; i >= 0; --i) {
        if (read_le32(buf + i) == 0x06054b50u && (size_t)i + 22u + read_le16(buf + i + 20) <= tail) {
            eocd = i;
            break;
        }
    }
    if (eocd < 0) {
        free(buf);
        Pack_Pk3Close(pk3);
        set_err(error, error_cap, "missing zip end of central directory");
        return nullptr;
    }
    const size_t total_entries = read_le16(buf + eocd + 10);
    const uint32_t cd_size = read_le32(buf + eocd + 12);
    const uint32_t cd_offset = read_le32(buf + eocd + 16);
    free(buf);

    if (total_entries == 0xffffu || cd_size == 0xffffffffu || cd_offset == 0xffffffffu) {
        Pack_Pk3Close(pk3);
        set_err(error, error_cap, "zip64 pk3 archives are not supported");
        return nullptr;
    }
    if ((uint64_t)cd_offset + cd_size > pk3->file_size || cd_size > (64u << 20)) {
        Pack_Pk3Close(pk3);
        set_err(error, error_cap, "damaged pk3 central directory");
        return nullptr;
    }
    uint8_t *cd = malloc(cd_size ? cd_size : 1u);
    if (!cd || !read_at(pk3, cd_offset, cd, cd_size)) {
        free(cd);
        Pack_Pk3Close(pk3);
        set_err(error, error_cap, "cannot read pk3 central directory");
        return nullptr;
    }

    /* Pass 1: validate entries and sum name arena size (skipping directory entries). */
    size_t file_count = 0;
    size_t names_bytes = 0;
    size_t at = 0;
    for (size_t i = 0; i < total_entries; ++i) {
        if (cd_size - at < 46u || read_le32(cd + at) != 0x02014b50u) {
            free(cd);
            Pack_Pk3Close(pk3);
            set_err(error, error_cap, "corrupt pk3 central directory entry");
            return nullptr;
        }
        const uint8_t *p = cd + at;
        const uint16_t flags_field = read_le16(p + 8);
        const uint16_t method = read_le16(p + 10);
        const uint32_t comp_size = read_le32(p + 20);
        const uint32_t uncomp_size = read_le32(p + 24);
        const uint16_t name_len = read_le16(p + 28);
        const uint16_t extra_len = read_le16(p + 30);
        const uint16_t comment_len = read_le16(p + 32);
        const uint32_t local_off = read_le32(p + 42);
        if (cd_size - at - 46u < (size_t)name_len + extra_len + comment_len) {
            free(cd);
            Pack_Pk3Close(pk3);
            set_err(error, error_cap, "truncated pk3 central directory entry");
            return nullptr;
        }
        const char *name = (const char *)(p + 46);
        at += 46u + name_len + extra_len + comment_len;
        if (name_len > 0 && name[name_len - 1] == '/') continue; /* skip directory stubs */
        if ((flags_field & 1u) != 0) {
            free(cd);
            Pack_Pk3Close(pk3);
            set_err(error, error_cap, "encrypted pk3 entries are not supported");
            return nullptr;
        }
        if (method != 0 || comp_size != uncomp_size) {
            free(cd);
            Pack_Pk3Close(pk3);
            set_err(error, error_cap, "pk3 must use uncompressed STORE mode (method 0)");
            return nullptr;
        }
        if (!safe_rel_path(name, name_len) || (uint64_t)local_off + 30u > pk3->file_size) {
            free(cd);
            Pack_Pk3Close(pk3);
            set_err(error, error_cap, "invalid pk3 entry path or offset");
            return nullptr;
        }
        ++file_count;
        names_bytes += (size_t)name_len + 1u;
    }

    pk3->entries = calloc(file_count ? file_count : 1u, sizeof *pk3->entries);
    pk3->names = malloc(names_bytes ? names_bytes : 1u);
    if (!pk3->entries || !pk3->names) {
        free(cd);
        Pack_Pk3Close(pk3);
        set_err(error, error_cap, "out of memory");
        return nullptr;
    }
    pk3->names_size = names_bytes;

    /* Pass 2: populate entries and name arena. */
    size_t idx = 0;
    size_t name_pos = 0;
    at = 0;
    for (size_t i = 0; i < total_entries; ++i) {
        const uint8_t *p = cd + at;
        const uint16_t name_len = read_le16(p + 28);
        const uint16_t extra_len = read_le16(p + 30);
        const uint16_t comment_len = read_le16(p + 32);
        const char *name = (const char *)(p + 46);
        at += 46u + name_len + extra_len + comment_len;
        if (name_len > 0 && name[name_len - 1] == '/') continue;
        memcpy(pk3->names + name_pos, name, name_len);
        pk3->names[name_pos + name_len] = '\0';
        pk3->entries[idx++] = (Pk3Entry){
            .name_off = (uint32_t)name_pos,
            .name_hash = fnv1a(pk3->names + name_pos),
            .local_offset = read_le32(p + 42),
            .size = read_le32(p + 24),
            .crc = read_le32(p + 16),
        };
        name_pos += (size_t)name_len + 1u;
    }
    free(cd);
    pk3->count = file_count;

    if (pk3->count > 1u) {
        g_sort_names = pk3->names;
        qsort(pk3->entries, pk3->count, sizeof *pk3->entries, cmp_entry);
    }

    /* Build O(1) hash table (load factor <= 0.5). */
    size_t hcap = 64u;
    while (hcap < pk3->count * 2u + 16u) hcap *= 2u;
    pk3->hash_slots = calloc(hcap, sizeof *pk3->hash_slots);
    if (!pk3->hash_slots) {
        Pack_Pk3Close(pk3);
        set_err(error, error_cap, "out of memory");
        return nullptr;
    }
    pk3->hash_cap = hcap;
    const size_t mask = hcap - 1u;
    for (size_t i = 0; i < pk3->count; ++i) {
        if (i > 0 && strcmp(pk3->names + pk3->entries[i - 1].name_off, pk3->names + pk3->entries[i].name_off) == 0) {
            Pack_Pk3Close(pk3);
            set_err(error, error_cap, "duplicate entry in pk3");
            return nullptr;
        }
        size_t pos = pk3->entries[i].name_hash & mask;
        while (pk3->hash_slots[pos]) pos = (pos + 1u) & mask;
        pk3->hash_slots[pos] = (uint32_t)(i + 1u);
    }
    return pk3;
}

Pack_Pk3 *Pack_Pk3Open(const char *path, char *error, size_t error_cap)
{
    return open_impl(path, true, error, error_cap);
}

Pack_Pk3 *Pack_Pk3OpenPread(const char *path, char *error, size_t error_cap)
{
    return open_impl(path, false, error, error_cap);
}

void Pack_Pk3Close(Pack_Pk3 *pk3)
{
    if (!pk3) return;
#if !defined(_WIN32)
    if (pk3->mapped) munmap(pk3->mapped, (size_t)pk3->file_size);
#endif
    if (pk3->fd >= 0) close(pk3->fd);
    free(pk3->entries);
    free(pk3->names);
    free(pk3->hash_slots);
    free(pk3);
}

bool Pack_Pk3IsMapped(const Pack_Pk3 *pk3)
{
    return pk3 && pk3->mapped != nullptr;
}

size_t Pack_Pk3Count(const Pack_Pk3 *pk3)
{
    return pk3 ? pk3->count : 0;
}

const char *Pack_Pk3Name(const Pack_Pk3 *pk3, size_t index)
{
    return pk3 && index < pk3->count ? pk3->names + pk3->entries[index].name_off : nullptr;
}

static const Pk3Entry *find_entry(const Pack_Pk3 *pk3, const char *rel_path)
{
    if (!pk3 || !rel_path || !*rel_path || !pk3->hash_cap) return nullptr;
    const uint32_t hash = fnv1a(rel_path);
    const size_t mask = pk3->hash_cap - 1u;
    size_t pos = hash & mask;
    while (pk3->hash_slots[pos]) {
        const Pk3Entry *e = &pk3->entries[pk3->hash_slots[pos] - 1u];
        if (e->name_hash == hash && strcmp(pk3->names + e->name_off, rel_path) == 0) return e;
        pos = (pos + 1u) & mask;
    }
    return nullptr;
}

bool Pack_Pk3Exists(const Pack_Pk3 *pk3, const char *rel_path)
{
    return find_entry(pk3, rel_path) != nullptr;
}

static size_t lower_bound(const Pack_Pk3 *pk3, const char *prefix)
{
    size_t lo = 0, hi = pk3->count;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2u;
        if (strcmp(pk3->names + pk3->entries[mid].name_off, prefix) < 0)
            lo = mid + 1u;
        else
            hi = mid;
    }
    return lo;
}

bool Pack_Pk3HasDir(const Pack_Pk3 *pk3, const char *rel_dir)
{
    if (!pk3) return false;
    if (!rel_dir || !*rel_dir) return true;
    char prefix[512];
    const int n = snprintf(prefix, sizeof prefix, "%s/", rel_dir);
    if (n <= 0 || (size_t)n >= sizeof prefix) return false;
    const size_t idx = lower_bound(pk3, prefix);
    return idx < pk3->count && strncmp(pk3->names + pk3->entries[idx].name_off, prefix, (size_t)n) == 0;
}

static int resolve_data_offset(const Pack_Pk3 *pk3, const Pk3Entry *e, uint64_t *data_offset)
{
    uint8_t hdr[30];
    if (!read_at(pk3, e->local_offset, hdr, sizeof hdr) || read_le32(hdr) != 0x04034b50u) return MOTECH_ERR_FORMAT;
    const uint64_t off = (uint64_t)e->local_offset + 30u + read_le16(hdr + 26) + read_le16(hdr + 28);
    if (off > pk3->file_size || e->size > pk3->file_size - off) return MOTECH_ERR_FORMAT;
    *data_offset = off;
    return MOTECH_OK;
}

int Pack_Pk3Read(const Pack_Pk3 *pk3, const char *rel_path, size_t max_bytes, void **data, size_t *size)
{
    if (!pk3 || !rel_path || !data || !size) return MOTECH_ERR_INVALID;
    *data = nullptr;
    *size = 0;
    const Pk3Entry *e = find_entry(pk3, rel_path);
    if (!e) return MOTECH_ERR_NOT_FOUND;
    if (e->size > max_bytes) return MOTECH_ERR_FORMAT;
    uint64_t data_offset = 0;
    const int rc = resolve_data_offset(pk3, e, &data_offset);
    if (rc != MOTECH_OK) return rc;
    uint8_t *out = malloc((size_t)e->size + 1u);
    if (!out) return MOTECH_ERR_NOMEM;
    if (!read_at(pk3, data_offset, out, e->size)) {
        free(out);
        return MOTECH_ERR_IO;
    }
    out[e->size] = '\0';
    *data = out;
    *size = e->size;
    return MOTECH_OK;
}

int Pack_Pk3ListDir(const Pack_Pk3 *pk3, const char *rel_dir, MoTechFsNameFn fn, void *user)
{
    if (!pk3 || !fn) return MOTECH_ERR_INVALID;
    char prefix[512] = "";
    size_t plen = 0;
    if (rel_dir && *rel_dir) {
        const int n = snprintf(prefix, sizeof prefix, "%s/", rel_dir);
        if (n <= 0 || (size_t)n >= sizeof prefix) return MOTECH_ERR_INVALID;
        plen = (size_t)n;
    }
    char last[256] = "";
    const size_t start = plen ? lower_bound(pk3, prefix) : 0u;
    for (size_t i = start; i < pk3->count; ++i) {
        const char *name = pk3->names + pk3->entries[i].name_off;
        if (plen && strncmp(name, prefix, plen) != 0) break;
        const char *rest = name + plen;
        const char *slash = strchr(rest, '/');
        const size_t seg = slash ? (size_t)(slash - rest) : strlen(rest);
        if (seg == 0 || seg >= sizeof last) continue;
        if (seg == strlen(last) && memcmp(last, rest, seg) == 0) continue;
        memcpy(last, rest, seg);
        last[seg] = '\0';
        const int rc = fn(user, last);
        if (rc != 0) return rc;
    }
    return MOTECH_OK;
}

int Pack_Pk3Verify(const Pack_Pk3 *pk3, char *error, size_t error_cap)
{
    if (!pk3) {
        set_err(error, error_cap, "null pk3");
        return MOTECH_ERR_INVALID;
    }
    uint8_t *scratch = nullptr;
    size_t scratch_cap = 0;
    for (size_t i = 0; i < pk3->count; ++i) {
        const Pk3Entry *e = &pk3->entries[i];
        uint64_t data_offset = 0;
        const int rc = resolve_data_offset(pk3, e, &data_offset);
        if (rc != MOTECH_OK) {
            free(scratch);
            if (error && error_cap)
                snprintf(error, error_cap, "corrupt entry header: %.200s", pk3->names + e->name_off);
            return rc;
        }
        uint32_t actual = 0;
        if (pk3->mapped) {
            actual = pk3_crc32(pk3->mapped + data_offset, e->size);
        } else {
            if (e->size > scratch_cap) {
                uint8_t *grown = realloc(scratch, e->size ? e->size : 1u);
                if (!grown) {
                    free(scratch);
                    set_err(error, error_cap, "out of memory verifying pk3");
                    return MOTECH_ERR_NOMEM;
                }
                scratch = grown;
                scratch_cap = e->size;
            }
            if (!read_at(pk3, data_offset, scratch, e->size)) {
                free(scratch);
                if (error && error_cap)
                    snprintf(error, error_cap, "cannot read entry: %.200s", pk3->names + e->name_off);
                return MOTECH_ERR_IO;
            }
            actual = pk3_crc32(scratch, e->size);
        }
        if (actual != e->crc) {
            free(scratch);
            if (error && error_cap)
                snprintf(error, error_cap, "checksum mismatch: %.200s", pk3->names + e->name_off);
            return MOTECH_ERR_FORMAT;
        }
    }
    free(scratch);
    return MOTECH_OK;
}
