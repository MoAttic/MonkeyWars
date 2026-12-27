/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The content header: which program, which rules and which packs a match is played with. A server sends it before a
 * join and a recorded match starts with it. Com_ContentCompare is the one check of both, and its answer names the cause.
 * No function here touches a file or the network.
 */
#ifndef COM_CONTENT_H
#define COM_CONTENT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** The schema that the JSON text of a header names. No other one is read. */
#define COM_CONTENT_SCHEMA "monkeywars.content/1"
/** The digest of a pack part that has no file: the SHA-256 of nothing. */
#define COM_CONTENT_NO_FILES "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"

enum {
    COM_CONTENT_VERSION_BYTES = 32,
    COM_CONTENT_DIGEST_BYTES = 65, /* 64 lowercase hex digits and the NUL */
    COM_CONTENT_ID_BYTES = 65,
    COM_CONTENT_TITLE_BYTES = 72,
    COM_CONTENT_MESSAGE_BYTES = 512
};

/** What a pack of the header is. */
typedef enum Com_ContentKind {
    COM_CONTENT_GAME,      /* the editions in games/<id>/ as one */
    COM_CONTENT_ROMPACK,   /* packs/<id>/<id>.rompack, made from a cartridge of the player */
    COM_CONTENT_MODPAK,    /* packs/<id>/<id>.modpak, original work */
    COM_CONTENT_OVERRIDES, /* the loose files in overrides/<id>/ */
    COM_CONTENT_MOD,       /* mods/<id>/, the one that fs_game names */
    COM_CONTENT_KIND_COUNT
} Com_ContentKind;

/** One pack with the digests of its two parts. */
typedef struct Com_ContentPack {
    Com_ContentKind kind;
    char id[COM_CONTENT_ID_BYTES];
    char title[COM_CONTENT_TITLE_BYTES];     /* for the player, never compared */
    char gameplay[COM_CONTENT_DIGEST_BYTES]; /* levels, collision, navigation, hit boxes, models, weapons and rules */
    char cosmetic[COM_CONTENT_DIGEST_BYTES]; /* textures, interface and sound */
} Com_ContentPack;

/** The header. Com_ContentFree releases its packs. A header of zeroes is empty and may be freed. */
typedef struct Com_ContentManifest {
    char engine_version[COM_CONTENT_VERSION_BYTES];
    uint32_t net_protocol;
    char sim_abi[COM_CONTENT_DIGEST_BYTES];
    char fs_game[COM_CONTENT_ID_BYTES]; /* empty without a mod */
    bool strict;                        /* the cosmetic digests must match too */
    Com_ContentPack *packs;             /* one game, at most one mod and one overrides, each additive id once */
    size_t pack_count;
} Com_ContentManifest;

/** The answer of a comparison. The numbers are fixed, because a refusal is sent as one. */
typedef enum Com_ContentVerdict {
    COM_CONTENT_MATCH = 0,
    COM_CONTENT_PROTOCOL_MISMATCH = 1, /* another net_protocol or sim_abi */
    COM_CONTENT_MISSING_ROMPACK = 2,   /* the player makes it from an own ROM, no server may send it */
    COM_CONTENT_MISSING_MODPAK = 3,    /* a server may offer it */
    COM_CONTENT_CONTENT_MISMATCH = 4   /* the pack is there and differs, or another mod is active */
} Com_ContentVerdict;

/** Why a player cannot take part. */
typedef struct Com_ContentAnswer {
    Com_ContentVerdict verdict;
    Com_ContentKind kind;                    /* of the pack that is missing or differs */
    char id[COM_CONTENT_ID_BYTES];           /* its id, empty when no pack is the cause */
    char message[COM_CONTENT_MESSAGE_BYTES]; /* for the player, empty for a match */
} Com_ContentAnswer;

/**
 * Compares what a match needs with what this program has mounted. The first cause in this order is the answer: the protocol,
 * a missing pack, the active mod, a pack that differs, the overrides. Additive packs that only the player has are no cause,
 * since a match mounts only the packs that it names. A gameplay file in the overrides of the player is one.
 * @param wanted The header of the server or of the recorded match. Its strict flag counts, the one of mine does not.
 * @param mine The header of this program.
 * @param answer Receives the answer, the cause and a message for the player.
 * @return The verdict of the answer.
 */
Com_ContentVerdict Com_ContentCompare(const Com_ContentManifest *wanted, const Com_ContentManifest *mine,
                                      Com_ContentAnswer *answer);

/**
 * Names a verdict for logs, such as "MISSING_ROMPACK".
 * @param verdict The verdict.
 * @return The name, nullptr for a number that is none.
 */
const char *Com_ContentVerdictName(Com_ContentVerdict verdict);

/**
 * Names a kind as the header writes it, such as "rompack".
 * @param kind The kind.
 * @return The name, nullptr for a number that is none.
 */
const char *Com_ContentKindName(Com_ContentKind kind);

/**
 * Tells whether a server may send a pack. Only a modpak may travel. A rompack holds the files of a cartridge.
 * @param kind The kind of the pack.
 * @return true for a modpak.
 */
bool Com_ContentMayTransfer(Com_ContentKind kind);

/**
 * Checks a header: the version, the numbers, the ids, the digests and which packs stand beside each other.
 * @param manifest The header.
 * @param why Receives the first fault.
 * @param capacity Size of why.
 * @return true when the header is whole.
 */
bool Com_ContentValid(const Com_ContentManifest *manifest, char *why, size_t capacity);

/**
 * Writes a header as compact JSON text. Equal headers give equal bytes.
 * @param manifest The header.
 * @param length Receives the length of the text.
 * @return The text, freed with free. nullptr when the header is not valid or memory is gone.
 */
char *Com_ContentWrite(const Com_ContentManifest *manifest, size_t *length);

/**
 * Reads the JSON text of a header. The text may come from a stranger: every member is checked and none may be missing or
 * unknown.
 * @param text The text.
 * @param length Its length.
 * @param out Receives the header, which the caller frees. It is empty after a refusal.
 * @param why Receives the reason of a refusal.
 * @param capacity Size of why.
 * @return true when the header was read.
 */
bool Com_ContentRead(const char *text, size_t length, Com_ContentManifest *out, char *why, size_t capacity);

/**
 * Releases the packs of a header and empties it.
 * @param manifest The header.
 */
void Com_ContentFree(Com_ContentManifest *manifest);

#ifdef __cplusplus
}
#endif

#endif
