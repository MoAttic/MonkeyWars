/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "blob_audit.h"

#include <stdint.h>
#include <string.h>

static bool starts(const uint8_t *data, size_t size, const char *magic, size_t length)
{
    return size >= length && !memcmp(data, magic, length);
}

static bool png(const uint8_t *data, size_t size)
{
    return starts(data, size, "\x89PNG\r\n\x1a\n", 8);
}

static bool wav(const uint8_t *data, size_t size)
{
    return size >= 12 && starts(data, size, "RIFF", 4) && !memcmp(data + 8, "WAVE", 4);
}

static bool midi(const uint8_t *data, size_t size)
{
    return starts(data, size, "MThd\0\0\0\6", 8);
}

static uint32_t little32(const uint8_t *data)
{
    return (uint32_t)data[0] | (uint32_t)data[1] << 8 | (uint32_t)data[2] << 16 | (uint32_t)data[3] << 24;
}

/* glTF 2 binary: the header states the length of the whole file. */
static bool glb(const uint8_t *data, size_t size)
{
    return size >= 12 && starts(data, size, "glTF", 4) && little32(data + 4) == 2 && little32(data + 8) == size;
}

static bool text(const uint8_t *data, size_t size)
{
    return size && !memchr(data, '\0', size);
}

static bool json(const uint8_t *data, size_t size)
{
    size_t at = 0;
    while (at < size && data[at] && strchr(" \t\r\n", data[at])) ++at;
    return at < size && (data[at] == '{' || data[at] == '[') && text(data, size);
}

static bool filled(const uint8_t *data, size_t size)
{
    (void)data;
    return size > 0;
}

typedef struct {
    const char *ending;
    bool (*fits)(const uint8_t *data, size_t size);
    const char *fault;
} Kind;

static const Kind k_kinds[] = {
    {".png", png, "not a PNG picture"},     {".wav", wav, "not a WAVE sound"},
    {".mid", midi, "not a MIDI song"},      {".glb", glb, "not a whole glTF 2 binary model"},
    {".json", json, "not a JSON document"}, {".txt", text, "not a text"},
    {".bin", filled, "an empty binary blob"},
};

const char *blob_audit(const char *name, const void *data, size_t size)
{
    const char *ending = strrchr(name, '.');
    for (size_t i = 0; ending && i < sizeof k_kinds / sizeof k_kinds[0]; ++i) {
        if (strcmp(ending, k_kinds[i].ending) != 0) continue;
        if (k_kinds[i].fits(data, size)) return nullptr;
        return k_kinds[i].fault;
    }
    return "an ending of no known kind";
}
