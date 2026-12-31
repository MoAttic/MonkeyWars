/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The content header: its rules, its JSON text and the comparison that a join and a recorded match share. */
#include "qcommon/com_content.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "motech/pack.h"
#include "qcommon/com_format.h"
#include "qcommon/com_json.h"

enum { DIGEST_DIGITS = COM_CONTENT_DIGEST_BYTES - 1, VERSION_PARTS = 3 };

static const char *const kind_names[COM_CONTENT_KIND_COUNT] = {
    [COM_CONTENT_GAME] = "game",
    [COM_CONTENT_ROMPACK] = "rompack",
    [COM_CONTENT_MODPAK] = "modpak",
    [COM_CONTENT_OVERRIDES] = "overrides",
    [COM_CONTENT_MOD] = "mod",
};

/**
 * Names a verdict for logs.
 * @param verdict The verdict.
 * @return The name, nullptr for a number that is none.
 */
const char *Com_ContentVerdictName(Com_ContentVerdict verdict)
{
    static const char *const names[] = {
        [COM_CONTENT_MATCH] = "MATCH",
        [COM_CONTENT_PROTOCOL_MISMATCH] = "PROTOCOL_MISMATCH",
        [COM_CONTENT_MISSING_ROMPACK] = "MISSING_ROMPACK",
        [COM_CONTENT_MISSING_MODPAK] = "MISSING_MODPAK",
        [COM_CONTENT_CONTENT_MISMATCH] = "CONTENT_MISMATCH",
    };
    return (size_t)verdict < sizeof names / sizeof names[0] ? names[verdict] : nullptr;
}

/**
 * Names a kind as the header writes it.
 * @param kind The kind.
 * @return The name, nullptr for a number that is none.
 */
const char *Com_ContentKindName(Com_ContentKind kind)
{
    return (size_t)kind < COM_CONTENT_KIND_COUNT ? kind_names[kind] : nullptr;
}

/**
 * Tells whether a server may send a pack.
 * @param kind The kind of the pack.
 * @return true for a modpak.
 */
bool Com_ContentMayTransfer(Com_ContentKind kind)
{
    return kind == COM_CONTENT_MODPAK;
}

/* ---- the rules of a header ---- */

/**
 * Tells whether a kind is an additive pack, which lives in packs/.
 * @param kind The kind.
 * @return true for a rompack and a modpak.
 */
static bool additive(Com_ContentKind kind)
{
    return kind == COM_CONTENT_ROMPACK || kind == COM_CONTENT_MODPAK;
}

/**
 * Tells whether the text of a buffer ends inside it.
 * @param text The buffer.
 * @param capacity Its size.
 * @return true when it holds a NUL.
 */
static bool ends(const char *text, size_t capacity)
{
    return memchr(text, '\0', capacity) != nullptr;
}

/**
 * Tells whether a buffer holds the text of a SHA-256.
 * @param text The buffer of COM_CONTENT_DIGEST_BYTES.
 * @return true for 64 lowercase hex digits.
 */
static bool digest_valid(const char *text)
{
    return ends(text, COM_CONTENT_DIGEST_BYTES) && strlen(text) == DIGEST_DIGITS &&
           strspn(text, "0123456789abcdef") == DIGEST_DIGITS;
}

/**
 * Tells whether a buffer holds a SemVer: three whole numbers with dots, then nothing or a tail after '-' or '+'.
 * @param text The buffer of COM_CONTENT_VERSION_BYTES.
 * @return true for a version.
 */
static bool version_valid(const char *text)
{
    static const char digits[] = "0123456789";
    static const char tail[] = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ.-+";
    if (!ends(text, COM_CONTENT_VERSION_BYTES)) return false;
    for (int part = 0; part < VERSION_PARTS; ++part) {
        const size_t length = strspn(text, digits);
        if (!length) return false;
        text += length;
        if (part + 1 < VERSION_PARTS && *text++ != '.') return false;
    }
    if (!*text) return true;
    if (*text != '-' && *text != '+') return false;
    ++text;
    return *text && strspn(text, tail) == strlen(text);
}

/**
 * Tells whether a buffer holds text for a player, without control characters.
 * @param text The buffer of COM_CONTENT_TITLE_BYTES.
 * @return true for nonempty text that ends in the buffer.
 */
static bool title_valid(const char *text)
{
    if (!ends(text, COM_CONTENT_TITLE_BYTES)) return false;
    for (size_t i = 0; text[i]; ++i)
        if ((unsigned char)text[i] < ' ' || text[i] == 127) return false;
    return text[0] != '\0';
}

/**
 * Tells whether a buffer holds a pack id.
 * @param text The buffer of COM_CONTENT_ID_BYTES.
 * @return true for a valid pack name that ends in the buffer.
 */
static bool id_valid(const char *text)
{
    return ends(text, COM_CONTENT_ID_BYTES) && motech_pack_name_valid(text);
}

/**
 * Tells whether two packs cannot stand in one header. Only additive packs come in any number, each id once.
 * @param a A pack.
 * @param b Another pack.
 * @return true when they clash.
 */
static bool clash(const Com_ContentPack *a, const Com_ContentPack *b)
{
    if (additive(a->kind) && additive(b->kind)) return !strcmp(a->id, b->id);
    return a->kind == b->kind;
}

/**
 * Checks one pack of a header against its own rules and the packs before it.
 * @param manifest The header.
 * @param index The place of the pack.
 * @return The fault, nullptr for a good pack.
 */
static const char *pack_fault(const Com_ContentManifest *manifest, size_t index)
{
    const Com_ContentPack *pack = &manifest->packs[index];
    if (!Com_ContentKindName(pack->kind)) return "a pack has no kind";
    if (!id_valid(pack->id)) return "a pack has no valid id";
    if (!title_valid(pack->title)) return "a pack has no valid title";
    if (!digest_valid(pack->gameplay) || !digest_valid(pack->cosmetic)) return "a pack has no valid digest";
    for (size_t i = 0; i < index; ++i)
        if (clash(&manifest->packs[i], pack)) return "a pack is named twice";
    return nullptr;
}

/**
 * Finds the one pack of a kind.
 * @param manifest A header.
 * @param kind A kind that a header holds at most once.
 * @return The pack, nullptr when there is none.
 */
static const Com_ContentPack *only(const Com_ContentManifest *manifest, Com_ContentKind kind)
{
    for (size_t i = 0; i < manifest->pack_count; ++i)
        if (manifest->packs[i].kind == kind) return &manifest->packs[i];
    return nullptr;
}

/**
 * Finds the first fault of a header.
 * @param manifest The header.
 * @return The fault, nullptr for a whole header.
 */
static const char *fault(const Com_ContentManifest *manifest)
{
    if (!version_valid(manifest->engine_version)) return "engine_version is no version";
    if (!manifest->net_protocol || manifest->net_protocol > INT32_MAX) return "net_protocol is out of range";
    if (!digest_valid(manifest->sim_abi)) return "sim_abi is no SHA-256";
    if (manifest->fs_game[0] && !id_valid(manifest->fs_game)) return "fs_game is no mod name";
    if (manifest->pack_count && !manifest->packs) return "the packs are missing";
    for (size_t i = 0; i < manifest->pack_count; ++i) {
        const char *bad = pack_fault(manifest, i);
        if (bad) return bad;
    }
    if (!only(manifest, COM_CONTENT_GAME)) return "no game is named";
    const Com_ContentPack *mod = only(manifest, COM_CONTENT_MOD);
    if (strcmp(mod ? mod->id : "", manifest->fs_game) != 0) return "fs_game and the mod do not agree";
    return nullptr;
}

/**
 * Checks a header.
 * @param manifest The header.
 * @param why Receives the first fault.
 * @param capacity Size of why.
 * @return true when the header is whole.
 */
bool Com_ContentValid(const Com_ContentManifest *manifest, char *why, size_t capacity)
{
    const char *bad = fault(manifest);
    if (!bad) return true;
    (void)Com_Format(why, capacity, "%s", bad);
    return false;
}

/* ---- the comparison ---- */

/**
 * Fills an answer.
 * @param answer The answer.
 * @param verdict Its verdict.
 * @param kind The kind of the pack that is the cause.
 * @param id The id of that pack, empty for none.
 * @param format The message for the player, a printf format.
 * @return The verdict.
 */
[[gnu::format(printf, 5, 6)]] static Com_ContentVerdict say(Com_ContentAnswer *answer, Com_ContentVerdict verdict,
                                                            Com_ContentKind kind, const char *id, const char *format, ...)
{
    answer->verdict = verdict;
    answer->kind = kind;
    (void)Com_Format(answer->id, sizeof answer->id, "%s", id);
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(answer->message, sizeof answer->message, format, args);
    va_end(args);
    if (length < 0) answer->message[0] = '\0'; /* a long message is cut, a failed one is empty */
    return verdict;
}

/**
 * Finds the pack that a header has under the kind and id of another pack.
 * @param manifest The header to search.
 * @param like The pack to find.
 * @return The pack, nullptr when there is none.
 */
static const Com_ContentPack *same_pack(const Com_ContentManifest *manifest, const Com_ContentPack *like)
{
    for (size_t i = 0; i < manifest->pack_count; ++i)
        if (manifest->packs[i].kind == like->kind && !strcmp(manifest->packs[i].id, like->id)) return &manifest->packs[i];
    return nullptr;
}

/**
 * Tells how two packs differ.
 * @param a The pack of one side, nullptr for none.
 * @param b The pack of the other side, nullptr for none.
 * @param strict The cosmetic part counts too.
 * @param looks Receives true when the gameplay part is equal, so that only the cosmetic part can differ.
 * @return true when they differ.
 */
static bool differ(const Com_ContentPack *a, const Com_ContentPack *b, bool strict, bool *looks)
{
    static const Com_ContentPack no_files = {.gameplay = COM_CONTENT_NO_FILES, .cosmetic = COM_CONTENT_NO_FILES};
    if (!a) a = &no_files;
    if (!b) b = &no_files;
    *looks = !strcmp(a->gameplay, b->gameplay);
    const bool cosmetic = strict && strcmp(a->cosmetic, b->cosmetic) != 0;
    return !*looks || cosmetic;
}

/**
 * Compares the protocol and the simulation of two builds.
 * @param wanted The header of the match.
 * @param mine The header of this program.
 * @param answer Receives the answer of a difference.
 * @return COM_CONTENT_MATCH or COM_CONTENT_PROTOCOL_MISMATCH.
 */
static Com_ContentVerdict compare_builds(const Com_ContentManifest *wanted, const Com_ContentManifest *mine,
                                         Com_ContentAnswer *answer)
{
    if (wanted->net_protocol == mine->net_protocol && !strcmp(wanted->sim_abi, mine->sim_abi)) return COM_CONTENT_MATCH;
    if (strcmp(wanted->engine_version, mine->engine_version) != 0)
        return say(answer, COM_CONTENT_PROTOCOL_MISMATCH, COM_CONTENT_GAME, "",
                   "This match runs on MonkeyWars %s and you have %s. Install the same version.", wanted->engine_version,
                   mine->engine_version);
    return say(answer, COM_CONTENT_PROTOCOL_MISMATCH, COM_CONTENT_GAME, "",
               "This match runs on another build of MonkeyWars %s. Install the same build.", wanted->engine_version);
}

/**
 * Looks for an additive pack that this program lacks.
 * @param wanted The header of the match.
 * @param mine The header of this program.
 * @param answer Receives the answer for the first missing pack.
 * @return COM_CONTENT_MATCH, COM_CONTENT_MISSING_ROMPACK or COM_CONTENT_MISSING_MODPAK.
 */
static Com_ContentVerdict compare_presence(const Com_ContentManifest *wanted, const Com_ContentManifest *mine,
                                           Com_ContentAnswer *answer)
{
    for (size_t i = 0; i < wanted->pack_count; ++i) {
        const Com_ContentPack *pack = &wanted->packs[i];
        if (!additive(pack->kind) || same_pack(mine, pack)) continue;
        if (pack->kind == COM_CONTENT_ROMPACK)
            return say(answer, COM_CONTENT_MISSING_ROMPACK, pack->kind, pack->id,
                       "This match needs %s. It comes from a game cartridge, so nobody can send it to you. Put your own ROM "
                       "of that game in the roms folder.",
                       pack->title);
        return say(answer, COM_CONTENT_MISSING_MODPAK, pack->kind, pack->id,
                   "This match needs the pack %s. Put it at packs/%s/%s.modpak and start the game again.", pack->title,
                   pack->id, pack->id);
    }
    return COM_CONTENT_MATCH;
}

/**
 * Compares the active mods.
 * @param wanted The header of the match.
 * @param mine The header of this program.
 * @param answer Receives the answer of a difference.
 * @return COM_CONTENT_MATCH or COM_CONTENT_CONTENT_MISMATCH.
 */
static Com_ContentVerdict compare_mods(const Com_ContentManifest *wanted, const Com_ContentManifest *mine,
                                       Com_ContentAnswer *answer)
{
    if (!strcmp(wanted->fs_game, mine->fs_game)) return COM_CONTENT_MATCH;
    if (!wanted->fs_game[0])
        return say(answer, COM_CONTENT_CONTENT_MISMATCH, COM_CONTENT_MOD, mine->fs_game,
                   "This match uses no mod and you play with %s. Choose Vanilla under Options, Mods.", mine->fs_game);
    return say(answer, COM_CONTENT_CONTENT_MISMATCH, COM_CONTENT_MOD, wanted->fs_game,
               "This match uses the mod %s. Install it in mods/%s and choose it under Options, Mods.", wanted->fs_game,
               wanted->fs_game);
}

/**
 * Compares the packs that the match names, the overrides aside.
 * @param wanted The header of the match.
 * @param mine The header of this program.
 * @param answer Receives the answer for the first pack that differs.
 * @return COM_CONTENT_MATCH or COM_CONTENT_CONTENT_MISMATCH.
 */
static Com_ContentVerdict compare_packs(const Com_ContentManifest *wanted, const Com_ContentManifest *mine,
                                        Com_ContentAnswer *answer)
{
    for (size_t i = 0; i < wanted->pack_count; ++i) {
        const Com_ContentPack *pack = &wanted->packs[i], *own = same_pack(mine, pack);
        if (pack->kind == COM_CONTENT_OVERRIDES) continue;
        bool looks = false;
        if (own && !differ(pack, own, wanted->strict, &looks)) continue;
        if (looks)
            return say(answer, COM_CONTENT_CONTENT_MISMATCH, pack->kind, pack->id,
                       "This match allows no changes, and the pictures or sounds of your %s differ from its files.",
                       pack->title);
        if (pack->kind == COM_CONTENT_GAME)
            return say(answer, COM_CONTENT_CONTENT_MISMATCH, pack->kind, pack->id,
                       "Your game files in games/%s differ from those of this match. Both sides need the same cartridge "
                       "versions.",
                       pack->id);
        return say(answer, COM_CONTENT_CONTENT_MISMATCH, pack->kind, pack->id,
                   "Your copy of %s differs from the one of this match. Both sides need the same version of it.",
                   pack->title);
    }
    return COM_CONTENT_MATCH;
}

/**
 * Compares the overrides, which either side may lack.
 * @param wanted The header of the match.
 * @param mine The header of this program.
 * @param answer Receives the answer of a difference.
 * @return COM_CONTENT_MATCH or COM_CONTENT_CONTENT_MISMATCH.
 */
static Com_ContentVerdict compare_overrides(const Com_ContentManifest *wanted, const Com_ContentManifest *mine,
                                            Com_ContentAnswer *answer)
{
    const Com_ContentPack *theirs = only(wanted, COM_CONTENT_OVERRIDES), *own = only(mine, COM_CONTENT_OVERRIDES);
    const Com_ContentPack *named = own ? own : theirs;
    bool looks = false;
    if (!named || !differ(theirs, own, wanted->strict, &looks)) return COM_CONTENT_MATCH;
    if (looks)
        return say(answer, COM_CONTENT_CONTENT_MISMATCH, COM_CONTENT_OVERRIDES, named->id,
                   "This match allows no changes of your own, and the files in overrides/%s differ from its files.",
                   named->id);
    return say(answer, COM_CONTENT_CONTENT_MISMATCH, COM_CONTENT_OVERRIDES, named->id,
               "The levels, models or rules in overrides/%s differ from those of this match.", named->id);
}

/**
 * Compares what a match needs with what this program has mounted.
 * @param wanted The header of the server or of the recorded match.
 * @param mine The header of this program.
 * @param answer Receives the answer, the cause and a message for the player.
 * @return The verdict of the answer.
 */
Com_ContentVerdict Com_ContentCompare(const Com_ContentManifest *wanted, const Com_ContentManifest *mine,
                                      Com_ContentAnswer *answer)
{
    typedef Com_ContentVerdict (*Step)(const Com_ContentManifest *, const Com_ContentManifest *, Com_ContentAnswer *);
    static const Step steps[] = {compare_builds, compare_presence, compare_mods, compare_packs, compare_overrides};
    *answer = (Com_ContentAnswer){0};
    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; ++i)
        if (steps[i](wanted, mine, answer) != COM_CONTENT_MATCH) break;
    return answer->verdict;
}

/* ---- the JSON text ---- */

/**
 * Sets a string member.
 * @param object The object.
 * @param key The name of the member.
 * @param text Its value.
 * @return false when memory is gone.
 */
static bool set_text(Com_Json *object, const char *key, const char *text)
{
    Com_Json *value = Com_JsonString(text);
    return value && Com_JsonSet(object, key, value);
}

/**
 * Builds the JSON object of one pack.
 * @param pack The pack.
 * @return The object, nullptr when memory is gone.
 */
static Com_Json *pack_object(const Com_ContentPack *pack)
{
    Com_Json *object = Com_JsonObject();
    const bool named = object && set_text(object, "kind", Com_ContentKindName(pack->kind)) &&
                       set_text(object, "id", pack->id);
    const bool titled = named && set_text(object, "title", pack->title) &&
                        set_text(object, "gameplay_sha256", pack->gameplay);
    if (titled && set_text(object, "cosmetic_sha256", pack->cosmetic))
        return object;
    Com_JsonFree(object);
    return nullptr;
}

/**
 * Builds the JSON array of the packs.
 * @param manifest The header.
 * @return The array, nullptr when memory is gone.
 */
static Com_Json *pack_array(const Com_ContentManifest *manifest)
{
    Com_Json *array = Com_JsonArray();
    for (size_t i = 0; array && i < manifest->pack_count; ++i) {
        Com_Json *object = pack_object(&manifest->packs[i]);
        if (object && Com_JsonAppend(array, object)) continue;
        Com_JsonFree(array);
        array = nullptr;
    }
    return array;
}

/**
 * Sets a member to a new value.
 * @param object The object.
 * @param key The name of the member.
 * @param value The value, taken in any case. nullptr when memory was gone for it.
 * @return false when memory is gone.
 */
static bool set_value(Com_Json *object, const char *key, Com_Json *value)
{
    return value && Com_JsonSet(object, key, value);
}

/**
 * Writes a header as compact JSON text.
 * @param manifest The header.
 * @param length Receives the length of the text.
 * @return The text, freed with free. nullptr when the header is not valid or memory is gone.
 */
char *Com_ContentWrite(const Com_ContentManifest *manifest, size_t *length)
{
    if (fault(manifest)) return nullptr;
    Com_Json *root = Com_JsonObject();
    if (!root) return nullptr;
    char *text = nullptr;
    const bool headed = set_text(root, "schema", COM_CONTENT_SCHEMA) &&
                        set_text(root, "engine_version", manifest->engine_version);
    const bool numbered = headed && set_value(root, "net_protocol", Com_JsonInteger(manifest->net_protocol)) &&
                          set_text(root, "sim_abi", manifest->sim_abi);
    const bool ruled = numbered && set_text(root, "fs_game", manifest->fs_game) &&
                       set_value(root, "strict", Com_JsonBool(manifest->strict));
    if (ruled && set_value(root, "packs", pack_array(manifest)))
        text = Com_JsonDump(root, -1, length);
    Com_JsonFree(root);
    return text;
}

/**
 * Copies a string member that fits its buffer and holds no NUL.
 * @param object The object.
 * @param key The name of the member.
 * @param out Receives the text.
 * @param capacity Size of out.
 * @return false for a missing member, another type and text that does not fit.
 */
static bool get_text(const Com_Json *object, const char *key, char *out, size_t capacity)
{
    size_t length = 0;
    const char *text = Com_JsonGetString(Com_JsonMember(object, key), &length);
    if (!text || length >= capacity || strlen(text) != length) return false;
    memcpy(out, text, length + 1);
    return true;
}

/**
 * Reads one pack.
 * @param object The JSON value of the pack.
 * @param pack Receives it.
 * @return false when a member is missing, unknown or malformed.
 */
static bool read_pack(const Com_Json *object, Com_ContentPack *pack)
{
    enum { MEMBERS = 5 };
    char kind[16];
    if (!Com_JsonIsObject(object) || Com_JsonSize(object) != MEMBERS)
        return false;
    if (!get_text(object, "kind", kind, sizeof kind) || !get_text(object, "id", pack->id, sizeof pack->id) ||
        !get_text(object, "title", pack->title, sizeof pack->title))
        return false;
    if (!get_text(object, "gameplay_sha256", pack->gameplay, sizeof pack->gameplay) ||
        !get_text(object, "cosmetic_sha256", pack->cosmetic, sizeof pack->cosmetic))
        return false;
    for (int i = 0; i < COM_CONTENT_KIND_COUNT; ++i)
        if (!strcmp(kind, kind_names[i])) {
            pack->kind = (Com_ContentKind)i;
            return true;
        }
    return false;
}

/**
 * Reads the packs.
 * @param array The JSON value of the packs.
 * @param out The header that receives them.
 * @return The fault, nullptr when every pack was read.
 */
static const char *read_packs(const Com_Json *array, Com_ContentManifest *out)
{
    const size_t count = Com_JsonSize(array);
    if (!Com_JsonIsArray(array) || !count) return "it names no packs";
    out->packs = calloc(count, sizeof *out->packs);
    if (!out->packs) return "no memory for its packs";
    out->pack_count = count;
    for (size_t i = 0; i < count; ++i)
        if (!read_pack(Com_JsonAt(array, i), &out->packs[i])) return "a pack is malformed";
    return nullptr;
}

/**
 * Reads the members of a header.
 * @param root The parsed text.
 * @param out The header to fill.
 * @return The fault, nullptr for a whole header.
 */
static const char *read_root(const Com_Json *root, Com_ContentManifest *out)
{
    enum { MEMBERS = 7 };
    char schema[sizeof COM_CONTENT_SCHEMA];
    if (!get_text(root, "schema", schema, sizeof schema) || strcmp(schema, COM_CONTENT_SCHEMA) != 0)
        return "it is no " COM_CONTENT_SCHEMA;
    const Com_Json *protocol = Com_JsonMember(root, "net_protocol"), *strict = Com_JsonMember(root, "strict");
    static const char broken[] = "a member is missing, unknown or malformed";
    if (Com_JsonSize(root) != MEMBERS || !Com_JsonIsInteger(protocol) || !Com_JsonIsBool(strict))
        return broken;
    if (!get_text(root, "engine_version", out->engine_version, sizeof out->engine_version) ||
        !get_text(root, "sim_abi", out->sim_abi, sizeof out->sim_abi) ||
        !get_text(root, "fs_game", out->fs_game, sizeof out->fs_game))
        return broken;
    const long long number = Com_JsonGetInteger(protocol);
    if (number < 1 || number > INT32_MAX) return "net_protocol is out of range";
    out->net_protocol = (uint32_t)number;
    out->strict = Com_JsonGetBool(strict);
    const char *bad = read_packs(Com_JsonMember(root, "packs"), out);
    return bad ? bad : fault(out);
}

/**
 * Reads the JSON text of a header.
 * @param text The text.
 * @param length Its length.
 * @param out Receives the header, which the caller frees.
 * @param why Receives the reason of a refusal.
 * @param capacity Size of why.
 * @return true when the header was read.
 */
bool Com_ContentRead(const char *text, size_t length, Com_ContentManifest *out, char *why, size_t capacity)
{
    *out = (Com_ContentManifest){0};
    const char *bad = "it is too long";
    if (length <= COM_JSON_MAX_DOCUMENT_BYTES) {
        Com_Json *root = Com_JsonParse(text, length);
        bad = root ? read_root(root, out) : "it is no JSON text";
        Com_JsonFree(root);
    }
    if (!bad) return true;
    Com_ContentFree(out);
    (void)Com_Format(why, capacity, "the content header is refused: %s", bad);
    return false;
}

/**
 * Releases the packs of a header and empties it.
 * @param manifest The header.
 */
void Com_ContentFree(Com_ContentManifest *manifest)
{
    free(manifest->packs);
    *manifest = (Com_ContentManifest){0};
}
