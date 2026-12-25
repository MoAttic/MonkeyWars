/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: SHA-256 (com_sha256.h) against the FIPS 180-4 example messages, and in parts of odd sizes. */
#include "qcommon/com_sha256.h"
#include "test_check.h"

#include <string.h>

enum { MESSAGE = 20000 };

static void known(const char *message, const char *digest) {
    char out[65];
    Com_SHA256(message, strlen(message), out);
    Test_Check(strcmp(out, digest) == 0, "a published digest");
}

static void parts(void) {
    static uint8_t message[MESSAGE];
    for (size_t i = 0; i < MESSAGE; ++i)
        message[i] = (uint8_t)(i % 251U);
    char whole[65];
    Com_SHA256(message, MESSAGE, whole);
    static const size_t sizes[] = {1, 37, 55, 56, 63, 64, 65, 419, 777, 984, 1337, 1999, 10984};
    for (size_t s = 0; s < sizeof sizes / sizeof *sizes; ++s) {
        ComSHA256 state;
        Com_SHA256Begin(&state);
        for (size_t at = 0; at < MESSAGE; at += sizes[s]) {
            Com_SHA256Update(&state, NULL, 0);
            Com_SHA256Update(&state, message + at, MESSAGE - at < sizes[s] ? MESSAGE - at : sizes[s]);
        }
        char out[65];
        Com_SHA256End(&state, out);
        Test_Check(strcmp(out, whole) == 0, "parts of any size give the digest of the whole");
    }
}

int main(void) {
    char empty[65];
    Com_SHA256(NULL, 0, empty);
    Test_Check(strcmp(empty, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") == 0,
               "the digest of nothing");
    known("abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    known("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    parts();
    return 0;
}
