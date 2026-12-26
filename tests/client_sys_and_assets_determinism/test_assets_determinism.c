/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Repeat runs of the asset units give bit identical digests: the layered .pk3 and mod mount (its
 * files written in a different order each run), directory listings, and the model event and
 * particle sound repairs of built packs. */
#include "assets/model_events.h"
#include "assets/pack_pk3.h"
#include "assets/pack_plugin.h"
#include "assets/particle_sounds.h"
#include "digest.h"
#include "motech/pack.h"
#include "motech/status.h"
#include "packaging/native/inst_zip.h"
#include "../test_text.h"

#include <ftw.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct {
    const char *path;    /* below the user folder */
    const char *entries; /* blank separated archive entries, nullptr for a loose file */
} FileSpec;

static const FileSpec tree[] = {
    {"games/ragewars/us-rev1.pk3", "data/shared.txt data/us1.txt textures/b.png textures/a.png"},
    {"games/ragewars/us.pk3", "data/shared.txt data/us.txt"},
    {"games/ragewars/eu.pk3", "data/shared.txt data/eu.txt"},
    {"games/ragewars/de.pk3", "data/shared.txt data/de.txt"},
    {"games/ragewars/zz.pk3", "data/shared.txt data/custom.txt data/zz.txt"},
    {"games/ragewars/aa.pk3", "data/custom.txt data/aa.txt"},
    {"overrides/ragewars/data/us.txt", nullptr},
    {"overrides/ragewars/data/override.txt", nullptr},
    {"mods/arena/b.pk3", "data/mod.txt data/eu.txt"},
    {"mods/arena/a.pk3", "data/mod.txt data/de.txt"},
    {"mods/arena/data/loose.txt", nullptr},
    {"mods/arena/data/aa.txt", nullptr},
};
enum { FILES = sizeof tree / sizeof tree[0] };

/* The bytes of each archive, built by the first run. Later runs copy them: the writer syncs every
 * archive it makes to disk, which would take most of the test's time. */
static struct {
    unsigned char bytes[2048];
    size_t size;
} archives[FILES];

static void write_bytes(const char *path, const void *data, size_t size) {
    FILE *file = fopen(path, "wb");
    Test_Check(file && fwrite(data, 1, size, file) == size && fclose(file) == 0, "a fixture file");
}

/* Writes one file whose bytes name it, creating its folders. */
static void write_file(const char *root, size_t index) {
    const FileSpec *spec = &tree[index];
    char path[512];
    const int length = snprintf(path, sizeof path, "%s/%s", root, spec->path);
    Test_Check(length > 0 && (size_t)length < sizeof path, "a fixture path");
    for (char *slash = path + strlen(root) + 1; (slash = strchr(slash, '/')); ++slash) {
        *slash = '\0';
        (void)mkdir(path, 0700);
        *slash = '/';
    }
    if (!spec->entries) {
        write_bytes(path, spec->path, strlen(spec->path));
        return;
    }
    if (archives[index].size) {
        write_bytes(path, archives[index].bytes, archives[index].size);
        return;
    }
    char error[256] = "";
    InstZipWriter *writer = inst_zip_writer_create(path, error, sizeof error);
    Test_Check(writer != nullptr, "an archive");
    char names[256];
    Test_Text(names, sizeof names, "%s", spec->entries);
    for (char *name = names; name;) {
        char *blank = strchr(name, ' ');
        if (blank)
            *blank++ = '\0';
        char body[256];
        const int size = snprintf(body, sizeof body, "%s:%s", spec->path, name);
        Test_Check(inst_zip_writer_add(writer, name, body, (size_t)size) == 0, "an entry");
        name = blank;
    }
    Test_Check(inst_zip_writer_finish(writer, error, sizeof error) == 0, "finish the archive");
    FILE *file = fopen(path, "rb");
    Test_Check(file != nullptr, "read the archive back");
    const size_t got = fread(archives[index].bytes, 1, sizeof archives[index].bytes, file);
    Test_Check(got > 0 && got < sizeof archives[index].bytes && fclose(file) == 0,
               "the whole archive");
    archives[index].size = got;
}

static int remove_entry(const char *path, const struct stat *info, int flag, struct FTW *walk) {
    (void)info;
    (void)flag;
    (void)walk;
    return remove(path);
}

static int digest_name(void *user, const char *name) {
    digest_str(user, name);
    return MOTECH_OK;
}

static void digest_listed(void *user, const char *name, size_t size) {
    digest_str(user, name);
    digest_u64(user, size);
}

static void digest_mount(Digest *d, MoTechVfs *vfs) {
    static const char *const reads[] = {
        "data/shared.txt", "data/custom.txt", "data/us.txt",       "data/eu.txt",  "data/de.txt",
        "data/aa.txt",     "data/zz.txt",     "data/override.txt", "data/mod.txt", "data/loose.txt",
        "data/us1.txt",    "textures/a.png",  "data/absent.txt"};
    static const char *const folders[] = {"", "data", "data/", "textures", "textures/"};
    for (size_t i = 0; i < sizeof reads / sizeof reads[0]; ++i) {
        void *data = nullptr;
        size_t size = 0;
        const int rc = motech_vfs_read(vfs, reads[i], &data, &size);
        digest_u64(d, (uint64_t)rc);
        if (rc == MOTECH_OK) {
            digest_u64(d, size);
            digest_bytes(d, data, size);
        }
        motech_vfs_free(data);
        digest_u64(d, motech_vfs_exists(vfs, reads[i]));
    }
    for (size_t i = 0; i < sizeof folders / sizeof folders[0]; ++i)
        digest_u64(d, (uint64_t)motech_vfs_list(vfs, folders[i], digest_listed, d));
    char editions[8][64];
    const size_t count = Pack_MountedEditions(vfs, editions, 8);
    Test_Check(count == 6, "six game packs");
    for (size_t i = 0; i < count; ++i)
        digest_str(d, editions[i]);
}

static void mount_scenario(Digest *d, unsigned run) {
    char root[] = "determinism_tree_XXXXXX";
    Test_Check(mkdtemp(root) != nullptr, "a temporary folder");
    static const unsigned steps[] = {1, 5, 7, 11}; /* each is coprime to FILES */
    static_assert(FILES == 12, "the write orders visit every file");
    for (unsigned n = 0; n < FILES; ++n)
        write_file(root, (n * steps[run % 4] + run) % FILES);

    MoTechVfs *vfs = motech_vfs_create();
    Test_Check(vfs != nullptr, "a vfs");
    Test_Check(Pack_MountGame(vfs, root, "ragewars", "arena") == MOTECH_OK, "mount with the mod");
    digest_mount(d, vfs);
    Test_Check(Pack_Reload(vfs, root, "ragewars", nullptr) == MOTECH_OK, "reload without it");
    digest_mount(d, vfs);
    digest_u64(d, Pack_OverrideFileCount(root, "ragewars"));
    Pack_Unmount(vfs);
    motech_vfs_destroy(vfs);

    char path[512], error[256] = "";
    Test_Text(path, sizeof path, "%s/games/ragewars/us-rev1.pk3", root);
    Pack_Pk3 *mapped = Pack_Pk3Open(path, error, sizeof error);
    Pack_Pk3 *pread = Pack_Pk3OpenPread(path, error, sizeof error);
    Test_Check(mapped && pread, "open both ways");
    Pack_Pk3 *const both[] = {mapped, pread};
    for (size_t b = 0; b < 2; ++b) {
        digest_u64(d, (uint64_t)Pack_Pk3Verify(both[b], error, sizeof error));
        for (size_t i = 0; i < Pack_Pk3Count(both[b]); ++i)
            digest_str(d, Pack_Pk3Name(both[b], i));
        digest_u64(d, (uint64_t)Pack_Pk3ListDir(both[b], "textures", digest_name, d));
        Pack_Pk3Close(both[b]);
    }
    Test_Check(nftw(root, remove_entry, 8, FTW_DEPTH | FTW_PHYS) == 0, "remove the folder");
}

static void put16(uint8_t *at, uint16_t value) {
    memcpy(at, &value, sizeof value);
}

static void put32(uint8_t *at, uint32_t value) {
    memcpy(at, &value, sizeof value);
}

static size_t align8(size_t value) {
    return (value + 7) & ~(size_t)7;
}

typedef struct {
    uint8_t *bytes;
    size_t size;
} Blob;

/* A directory of the parts: a count, count + 1 offsets and the parts at 8 byte steps. */
static Blob directory(const Blob *parts, size_t count) {
    size_t size = align8(4 * (count + 2));
    for (size_t i = 0; i < count; ++i)
        size = align8(size + parts[i].size);
    const Blob out = {calloc(1, size), size};
    Test_Check(out.bytes != nullptr, "a directory");
    put32(out.bytes, (uint32_t)count);
    size_t at = align8(4 * (count + 2));
    for (size_t i = 0; i < count; ++i) {
        put32(out.bytes + 4 + 4 * i, (uint32_t)at);
        memcpy(out.bytes + at, parts[i].bytes, parts[i].size);
        at = align8(at + parts[i].size);
    }
    put32(out.bytes + 4 + 4 * count, (uint32_t)at);
    return out;
}

enum { EVENT_STRIDE = 28, ANIMATIONS = 7 };

/* A model bundle of count animations. Animation `with` holds one play clip event, the others none.
 */
static Blob bundle(size_t count, size_t with, uint16_t frame, uint16_t sound) {
    static uint8_t zero[8];
    uint8_t one[8 + EVENT_STRIDE + 4] = {0};
    put32(one, EVENT_STRIDE);
    put32(one + 4, 1);
    put16(one + 8, frame);
    put16(one + 8 + 22, sound);
    const Blob empty = {zero, sizeof zero};
    Blob animations[ANIMATIONS];
    for (size_t a = 0; a < count; ++a) {
        const Blob table = a == with ? (Blob){one, sizeof one} : empty;
        const Blob sections[] = {empty, empty, empty, empty, table, empty};
        animations[a] = directory(sections, 6);
    }
    const Blob held = directory(animations, count);
    const Blob sections[] = {empty, empty, held, empty};
    const Blob out = directory(sections, 4);
    for (size_t a = 0; a < count; ++a)
        free(animations[a].bytes);
    free(held.bytes);
    return out;
}

static void model_event_scenario(Digest *d, unsigned run) {
    (void)run;
    static const size_t fillers[] = {0, 1, 37, 60, 984};
    for (size_t f = 0; f < sizeof fillers / sizeof fillers[0]; ++f) {
        for (int target_first = 0; target_first < 2; ++target_first) {
            const size_t count = fillers[f] + 2;
            Blob *bundles = calloc(count, sizeof *bundles);
            Test_Check(bundles != nullptr, "the bundle list");
            for (size_t i = 0; i < fillers[f]; ++i)
                bundles[i] = bundle(3, 0, (uint16_t)i, 3400);
            /* The target plays 2521 on animation 6, the source 2510 on animation 1. */
            bundles[count - 2 + !target_first] = bundle(ANIMATIONS, 6, 5, 2521);
            bundles[count - 2 + target_first] = bundle(ANIMATIONS, 1, 0, 2510);
            const Blob pack = directory(bundles, count);

            void *out = nullptr, *again = nullptr;
            size_t out_size = 0, again_size = 0;
            Pack_ModelEventReport report;
            memset(&report, 0xC3, sizeof report);
            const char *why = "";
            Test_Check(pack_model_events_repair(pack.bytes, pack.size, &out, &out_size, &report,
                                                &why) == 0 &&
                           report.status[0] == PACK_MEVENT_APPLIED,
                       "the event is repaired");
            digest_bytes(d, out, out_size);
            digest_u64(d, report.status[0]);
            Test_Check(
                pack_model_events_repair(out, out_size, &again, &again_size, &report, &why) == 0 &&
                    report.status[0] == PACK_MEVENT_ALREADY,
                "a second pass changes nothing");
            digest_bytes(d, again, again_size);
            digest_u64(d, report.status[0]);
            free(again);
            free(out);
            free(pack.bytes);
            for (size_t i = 0; i < count; ++i)
                free(bundles[i].bytes);
            free(bundles);
        }
    }
}

typedef struct {
    uint32_t key;
    int16_t life;
    uint16_t sound3, sound4;
} Effect;

enum { RECORD = 0xC4, SOUNDS = 0xA8, SOUND_SLOTS = 14, TEMPLATE = 60, NO_SOUND = 0xFFFF };

/* The effects of every repair rule in their shipped shape. */
static const Effect effects[] = {
    {1029, 3, 2630, 2650},
    {1029, 200, NO_SOUND, NO_SOUND},
    {1051, 200, NO_SOUND, NO_SOUND},
    {1051, 3, 2680, 2650},
    {1004, 70, NO_SOUND, 3302},
    {1204, 70, 3302, 3302},
    {1023, 4000, 2860, 2860},
    {1049, 4000, 2860, 2880},
    {1233, 4000, NO_SOUND, NO_SOUND},
    {1235, 4000, NO_SOUND, NO_SOUND},
    {1081, 90, 1623, NO_SOUND},
    {1220, 90, 1623, NO_SOUND},
    {1219, 90, NO_SOUND, 1623},
};
enum { EFFECTS = sizeof effects / sizeof effects[0] };

/* The effects pack with extra unrelated templates behind the ones the rules name. */
static Blob effects_pack(size_t extra) {
    const size_t count = EFFECTS + extra;
    const size_t params = 8 * count, records = (RECORD + 4) * (size_t)EFFECTS;
    const size_t pool = 24, keys = align8(pool + params + records);
    const size_t templates = align8(keys + 8 + 4 * count);
    const size_t end = align8(templates + 8 + TEMPLATE * count);
    const Blob out = {calloc(1, end), end};
    Test_Check(out.bytes != nullptr, "an effects pack");
    uint8_t *b = out.bytes;
    const uint32_t header[] = {3, (uint32_t)pool, (uint32_t)keys, (uint32_t)templates,
                               (uint32_t)end};
    for (size_t i = 0; i < 5; ++i)
        put32(b + 4 * i, header[i]);
    put32(b + keys, 4);
    put32(b + keys + 4, (uint32_t)count);
    put32(b + templates, TEMPLATE);
    put32(b + templates + 4, (uint32_t)count);
    for (size_t i = 0; i < count; ++i) {
        const bool named = i < EFFECTS;
        const size_t life_at = 8 * i + 4; /* never 0, which is the null record */
        put32(b + keys + 8 + 4 * i, named ? effects[i].key : (uint32_t)(5000 + i));
        put16(b + pool + life_at, (uint16_t)(named ? effects[i].life : 37));
        uint8_t *entry = b + templates + 8 + TEMPLATE * i;
        put32(entry + 0x38, (uint32_t)life_at);
        if (!named)
            continue;
        const size_t record = params + (RECORD + 4) * i + 4;
        put32(entry + 0x18, (uint32_t)record);
        memset(b + pool + record, 0xFF, RECORD);
        put16(b + pool + record + SOUNDS + 6, effects[i].sound3);
        put16(b + pool + record + SOUNDS + 8, effects[i].sound4);
    }
    return out;
}

static void particle_scenario(Digest *d, unsigned run) {
    (void)run;
    static const size_t extras[] = {0, 1, 37, 60, 984};
    for (size_t e = 0; e < sizeof extras / sizeof extras[0]; ++e) {
        const Blob pack = effects_pack(extras[e]);
        for (int pass = 0; pass < 2; ++pass) {
            Pack_ParticleSoundReport report;
            memset(&report, 0xC3, sizeof report);
            const char *why = "";
            Test_Check(pack_particle_sounds_repair(pack.bytes, pack.size, &report, &why) == 0,
                       "the sounds are repaired");
            for (unsigned i = 0; i < PACK_PSOUND_RULES; ++i) {
                Test_Check(report.status[i] == (pass ? PACK_PSOUND_ALREADY : PACK_PSOUND_APPLIED),
                           "each rule once");
                digest_u64(d, report.key[i]);
                digest_u64(d, report.status[i]);
            }
            digest_bytes(d, pack.bytes, pack.size);
        }
        free(pack.bytes);
    }
}

int main(void) {
    require_repeatable("layered mount", mount_scenario);
    require_repeatable("model event repair", model_event_scenario);
    require_repeatable("particle sound repair", particle_scenario);
    return 0;
}
