/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Uncompressed STORE-mode .pk3 reader backed by mmap (POSIX) or file I/O. */
#include "assets/pack_pk3.h"
#include "qcommon/com_crc32.h"
#include "qcommon/com_hash.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#if defined(_WIN32)
#include <io.h>
#else
#include <pthread.h>
#include <sys/mman.h>
#include <unistd.h>
#endif

#if !defined(_WIN32)
/* Ownership of the descriptor offset across one seek and its reads. The mutex only guards busy, so no thread blocks in
 * a read while holding it. */
typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t idle;
    bool busy;
} Pk3Lock;
#endif

typedef struct {
    const char *name; /* into Pack_Pk3.names */
    uint32_t name_hash;
    uint32_t local_offset;
    uint32_t size;
    uint32_t crc;
} Pk3Entry;

/* The most bytes of a folder and of a name in it that a listing takes, each with its end. */
enum { LIST_PREFIX = 512, LIST_NAME = 256 };

/* Where the central directory of an archive stands. */
typedef struct {
    size_t entries;
    uint32_t size;
    uint32_t offset;
} Directory;

struct Pack_Pk3 {
    int fd;
    uint8_t *mapped;
    uint64_t file_size;
    Pk3Entry *entries;
    size_t count;
    char *names;
#if !defined(_WIN32)
    Pk3Lock *io_lock;
#endif
    uint32_t *hash_slots; /* 1-based index into entries[], 0 = empty */
    size_t hash_cap;
};

static void set_err(char *error, size_t cap, const char *msg)
{
    if (error && cap && snprintf(error, cap, "%s", msg) < 0) error[0] = '\0';
}

static void set_entry_err(char *error, size_t cap, const char *what, const char *name)
{
    if (error && cap && snprintf(error, cap, "%s: %.200s", what, name) < 0) error[0] = '\0';
}

static uint16_t read_le16(const uint8_t *p)
{
    return (uint16_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8u));
}

static uint32_t read_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8u) | ((uint32_t)p[2] << 16u) | ((uint32_t)p[3] << 24u);
}

/* Seeks and fills dst from the descriptor. The caller owns the descriptor offset for the whole call. */
static bool seek_read(int fd, uint64_t offset, uint8_t *dst, size_t size)
{
#if defined(_WIN32)
    if (_lseeki64(fd, (long long)offset, SEEK_SET) < 0) return false;
#else
    if (lseek(fd, (off_t)offset, SEEK_SET) < 0) return false;
#endif
    size_t done = 0;
    while (done < size) {
#if defined(_WIN32)
        const unsigned chunk = (size - done) > 0x40000000u ? 0x40000000u : (unsigned)(size - done);
        const int n = _read(fd, dst + done, chunk);
#else
        const ssize_t n = read(fd, dst + done, size - done);
        if (n < 0 && errno == EINTR) continue;
#endif
        if (n <= 0) return false;
        done += (size_t)n;
    }
    return true;
}

#if !defined(_WIN32)
static Pk3Lock *lock_create(void)
{
    Pk3Lock *lock = calloc(1, sizeof *lock);
    if (!lock) return nullptr;
    if (pthread_mutex_init(&lock->mutex, nullptr) != 0) {
        free(lock);
        return nullptr;
    }
    if (pthread_cond_init(&lock->idle, nullptr) != 0) {
        pthread_mutex_destroy(&lock->mutex);
        free(lock);
        return nullptr;
    }
    return lock;
}

static void lock_destroy(Pk3Lock *lock)
{
    if (!lock) return;
    pthread_cond_destroy(&lock->idle);
    pthread_mutex_destroy(&lock->mutex);
    free(lock);
}

static bool lock_acquire(Pk3Lock *lock)
{
    if (pthread_mutex_lock(&lock->mutex) != 0) return false;
    bool ok = true;
    while (ok && lock->busy) ok = pthread_cond_wait(&lock->idle, &lock->mutex) == 0;
    if (ok) lock->busy = true;
    return pthread_mutex_unlock(&lock->mutex) == 0 && ok;
}

static bool lock_release(Pk3Lock *lock)
{
    if (pthread_mutex_lock(&lock->mutex) != 0) return false;
    lock->busy = false;
    const bool ok = pthread_cond_signal(&lock->idle) == 0;
    return pthread_mutex_unlock(&lock->mutex) == 0 && ok;
}
#endif

static bool read_at(const Pack_Pk3 *pk3, uint64_t offset, void *out, size_t size)
{
    if (offset > pk3->file_size || size > pk3->file_size - offset) return false;
    if (size == 0) return true;
    if (pk3->mapped) {
        memcpy(out, pk3->mapped + offset, size);
        return true;
    }
#if defined(_WIN32)
    return seek_read(pk3->fd, offset, out, size);
#else
    if (!lock_acquire(pk3->io_lock)) return false;
    const bool ok = seek_read(pk3->fd, offset, out, size);
    return lock_release(pk3->io_lock) && ok;
#endif
}

static int cmp_entry(const void *a, const void *b)
{
    const Pk3Entry *x = (const Pk3Entry *)a;
    const Pk3Entry *y = (const Pk3Entry *)b;
    return strcmp(x->name, y->name);
}

static bool safe_rel_path(const char *path, size_t len)
{
    if (!len || path[0] == '/' || path[len - 1] == '/') return false;
    size_t start = 0;
    for (size_t i = 0; i <= len; ++i) {
        const char c = i < len ? path[i] : '/';
        if (c == '\\' || c == '\0') return false;
        if (c != '/') continue;
        const size_t seg = i - start;
        if (seg == 0) return false;
        const bool here = seg == 1 && path[start] == '.';
        const bool above = seg == 2 && path[start] == '.' && path[start + 1] == '.';
        if (here || above) return false;
        start = i + 1;
    }
    return true;
}

/* What is wrong with the storage of an entry, or nullptr. */
static const char *storage_fault(const uint8_t *record)
{
    const uint32_t comp_size = read_le32(record + 20);
    const uint32_t uncomp_size = read_le32(record + 24);
    if (((uint32_t)read_le16(record + 8) & 1u) != 0) return "encrypted pk3 entries are not supported";
    if (read_le16(record + 10) != 0 || comp_size != uncomp_size) return "pk3 must use uncompressed STORE mode (method 0)";
    if (uncomp_size == UINT32_MAX) return "zip64 pk3 archives are not supported";
    return nullptr;
}

/* Reads the central directory records into pk3->entries and pk3->names. nullptr, or what is wrong with them. */
static const char *index_entries(Pack_Pk3 *pk3, const uint8_t *cd, size_t cd_size, size_t total_entries)
{
    if (total_entries > cd_size / 46u) return "corrupt pk3 central directory entry";
    /* Every record is 46 bytes or more before its name, so the directory size bounds the names and their ends. */
    pk3->entries = calloc(total_entries + 1u, sizeof *pk3->entries);
    pk3->names = malloc(cd_size + 1u);
    if (!pk3->entries || !pk3->names) return "out of memory";
    size_t at = 0;
    size_t name_pos = 0;
    for (size_t i = 0; i < total_entries; ++i) {
        if (cd_size - at < 46u || read_le32(cd + at) != 0x02014b50u) return "corrupt pk3 central directory entry";
        const uint8_t *p = cd + at;
        const size_t name_len = read_le16(p + 28);
        const size_t tail_len = (size_t)read_le16(p + 30) + read_le16(p + 32);
        const uint32_t local_off = read_le32(p + 42);
        if (cd_size - at - 46u < name_len + tail_len) return "truncated pk3 central directory entry";
        const char *name = (const char *)(p + 46);
        at += 46u + name_len + tail_len;
        if (name_len > 0 && name[name_len - 1] == '/') continue; /* skip directory stubs */
        const char *fault = storage_fault(p);
        if (fault) return fault;
        if (!safe_rel_path(name, name_len) || (uint64_t)local_off + 30u > pk3->file_size)
            return "invalid pk3 entry path or offset";
        char *stored = pk3->names + name_pos;
        memcpy(stored, name, name_len);
        stored[name_len] = '\0';
        name_pos += name_len + 1u;
        pk3->entries[pk3->count++] = (Pk3Entry){
            .name = stored,
            .name_hash = Com_Fnv32Bytes(COM_FNV32_OFFSET, stored, strlen(stored)),
            .local_offset = local_off,
            .size = read_le32(p + 24),
            .crc = read_le32(p + 16),
        };
    }
    return nullptr;
}

/* Opens a file for reading that no child process inherits. The descriptor, or -1. */
static int open_file(const char *path)
{
#if defined(_WIN32)
    return open(path, (int)((unsigned)O_RDONLY | (unsigned)O_BINARY));
#else
    const int fd = open(path, O_RDONLY);
    if (fd >= 0 && fcntl(fd, F_SETFD, FD_CLOEXEC) != 0) {
        close(fd);
        return -1;
    }
    return fd;
#endif
}

/* Readies the reads of the file: a mapping where allow_mmap asks for one and the system gives it, and the lock of the
 * descriptor. nullptr, or what is wrong. */
static const char *ready_reads(Pack_Pk3 *pk3, bool allow_mmap)
{
#if !defined(_WIN32)
    pk3->io_lock = lock_create();
    if (!pk3->io_lock) return "out of memory";
    if (allow_mmap && pk3->file_size <= (uint64_t)SIZE_MAX) {
        void *p = mmap(nullptr, (size_t)pk3->file_size, PROT_READ, MAP_PRIVATE, pk3->fd, 0);
        if (p != MAP_FAILED) pk3->mapped = (uint8_t *)p;
    }
#else
    (void)pk3;
    (void)allow_mmap;
#endif
    return nullptr;
}

/* Finds the end record of the central directory in the last bytes of the file, or nullptr. */
static const uint8_t *find_end(const uint8_t *tail, size_t size)
{
    for (size_t i = size - 22u + 1u; i-- > 0;)
        if (read_le32(tail + i) == 0x06054b50u && i + 22u + read_le16(tail + i + 20) <= size) return tail + i;
    return nullptr;
}

/* Reads where the central directory stands from the last bytes of the file. nullptr, or what is wrong. */
static const char *read_end(const Pack_Pk3 *pk3, Directory *out)
{
    const size_t size = pk3->file_size < 65557u ? (size_t)pk3->file_size : 65557u;
    uint8_t *tail = malloc(size);
    if (!tail || !read_at(pk3, pk3->file_size - size, tail, size)) {
        free(tail);
        return "cannot read pk3 tail";
    }
    const uint8_t *end = find_end(tail, size);
    if (end) *out = (Directory){.entries = read_le16(end + 10), .size = read_le32(end + 12), .offset = read_le32(end + 16)};
    free(tail);
    if (!end) return "missing zip end of central directory";
    if (out->entries == 0xffffu || out->size == 0xffffffffu || out->offset == 0xffffffffu)
        return "zip64 pk3 archives are not supported";
    if ((uint64_t)out->offset + out->size > pk3->file_size || out->size > (64u << 20u))
        return "damaged pk3 central directory";
    return nullptr;
}

/* Reads the entries of the central directory in the order of their names. nullptr, or what is wrong. */
static const char *read_directory(Pack_Pk3 *pk3)
{
    Directory at = {0};
    const char *fault = read_end(pk3, &at);
    if (fault) return fault;
    uint8_t *cd = malloc(at.size ? at.size : 1u);
    if (!cd || !read_at(pk3, at.offset, cd, at.size)) {
        free(cd);
        return "cannot read pk3 central directory";
    }
    fault = index_entries(pk3, cd, at.size, at.entries);
    free(cd);
    if (!fault && pk3->count > 1u) qsort(pk3->entries, pk3->count, sizeof *pk3->entries, cmp_entry);
    return fault;
}

/* Build O(1) hash table (load factor <= 0.5). nullptr, or what is wrong. */
static const char *hash_entries(Pack_Pk3 *pk3)
{
    size_t hcap = 64u;
    while (hcap < pk3->count * 2u + 16u) hcap *= 2u;
    pk3->hash_slots = calloc(hcap, sizeof *pk3->hash_slots);
    if (!pk3->hash_slots) return "out of memory";
    pk3->hash_cap = hcap;
    const size_t mask = hcap - 1u;
    for (size_t i = 0; i < pk3->count; ++i) {
        if (i > 0 && strcmp(pk3->entries[i - 1].name, pk3->entries[i].name) == 0) return "duplicate entry in pk3";
        size_t pos = pk3->entries[i].name_hash & mask;
        while (pk3->hash_slots[pos]) pos = (pos + 1u) & mask;
        pk3->hash_slots[pos] = (uint32_t)(i + 1u);
    }
    return nullptr;
}

/* Opens the file and gives it an archive that holds no entries yet. nullptr with *fault set on failure. */
static Pack_Pk3 *open_archive(const char *path, const char **fault)
{
    const int fd = open_file(path);
    if (fd < 0) {
        *fault = "cannot open pk3 file";
        return nullptr;
    }
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 22) {
        close(fd);
        *fault = "not a valid pk3 file";
        return nullptr;
    }
    Pack_Pk3 *pk3 = calloc(1, sizeof *pk3);
    if (!pk3) {
        close(fd);
        *fault = "out of memory";
        return nullptr;
    }
    pk3->fd = fd;
    pk3->file_size = (uint64_t)st.st_size;
    return pk3;
}

static Pack_Pk3 *open_impl(const char *path, bool allow_mmap, char *error, size_t error_cap)
{
    if (!path || !*path) {
        set_err(error, error_cap, "invalid pk3 path");
        return nullptr;
    }
    const char *fault = nullptr;
    Pack_Pk3 *pk3 = open_archive(path, &fault);
    if (pk3) fault = ready_reads(pk3, allow_mmap);
    if (!fault) fault = read_directory(pk3);
    if (!fault) fault = hash_entries(pk3);
    if (!fault) return pk3;
    Pack_Pk3Close(pk3);
    set_err(error, error_cap, fault);
    return nullptr;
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
    lock_destroy(pk3->io_lock);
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
    return pk3 && index < pk3->count ? pk3->entries[index].name : nullptr;
}

static const Pk3Entry *find_entry(const Pack_Pk3 *pk3, const char *rel_path)
{
    const bool asked = pk3 && rel_path && *rel_path;
    if (!asked || !pk3->hash_cap) return nullptr;
    const uint32_t hash = Com_Fnv32Bytes(COM_FNV32_OFFSET, rel_path, strlen(rel_path));
    const size_t mask = pk3->hash_cap - 1u;
    size_t pos = hash & mask;
    while (pk3->hash_slots[pos]) {
        const Pk3Entry *e = &pk3->entries[pk3->hash_slots[pos] - 1u];
        if (e->name_hash == hash && strcmp(e->name, rel_path) == 0) return e;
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
        if (strcmp(pk3->entries[mid].name, prefix) < 0)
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
    return idx < pk3->count && strncmp(pk3->entries[idx].name, prefix, (size_t)n) == 0;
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
    const bool asked = rel_path && data && size;
    if (!pk3 || !asked) return MOTECH_ERR_INVALID;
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

/* Tells whether the archive holds a file of the first length bytes of a name. Names such as name-x may sort between the
 * file and the folder of one name. */
static bool file_of(const Pack_Pk3 *pk3, const char *name, size_t length)
{
    char file[LIST_PREFIX + LIST_NAME];
    memcpy(file, name, length);
    file[length] = '\0';
    return find_entry(pk3, file) != nullptr;
}

/* The bytes of the name of a file or folder that a listing gives for the rest of a path, 0 for one that was given last,
 * is empty or is too long. */
static size_t listed_length(const char *rest, const char *last)
{
    const size_t seg = strcspn(rest, "/");
    if (seg >= LIST_NAME) return 0;
    return seg == strlen(last) && memcmp(last, rest, seg) == 0 ? 0 : seg;
}

int Pack_Pk3ListDir(const Pack_Pk3 *pk3, const char *rel_dir, MoTechFsNameFn fn, void *user)
{
    if (!pk3 || !fn) return MOTECH_ERR_INVALID;
    char prefix[LIST_PREFIX] = "";
    size_t plen = 0;
    if (rel_dir && *rel_dir) {
        const int n = snprintf(prefix, sizeof prefix, "%s/", rel_dir);
        if (n <= 0 || (size_t)n >= sizeof prefix) return MOTECH_ERR_INVALID;
        plen = (size_t)n;
    }
    char last[LIST_NAME] = "";
    const size_t start = plen ? lower_bound(pk3, prefix) : 0u;
    for (size_t i = start; i < pk3->count; ++i) {
        const char *name = pk3->entries[i].name;
        if (plen && strncmp(name, prefix, plen) != 0) break;
        const char *rest = name + plen;
        const size_t seg = listed_length(rest, last);
        if (seg == 0) continue;
        if (rest[seg] == '/' && file_of(pk3, name, plen + seg)) continue; /* a file of this name was already listed */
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
            set_entry_err(error, error_cap, "corrupt entry header", e->name);
            return rc;
        }
        uint32_t actual = 0;
        if (pk3->mapped) {
            actual = Com_Crc32(0, pk3->mapped + data_offset, e->size);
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
                set_entry_err(error, error_cap, "cannot read entry", e->name);
                return MOTECH_ERR_IO;
            }
            actual = Com_Crc32(0, scratch, e->size);
        }
        if (actual != e->crc) {
            free(scratch);
            set_entry_err(error, error_cap, "checksum mismatch", e->name);
            return MOTECH_ERR_FORMAT;
        }
    }
    free(scratch);
    return MOTECH_OK;
}
