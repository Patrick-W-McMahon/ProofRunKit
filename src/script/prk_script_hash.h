/** Shared incremental SHA-256 helpers for script APIs. */
#ifndef PRK_SCRIPT_HASH_H
#define PRK_SCRIPT_HASH_H

#include "proofrunkit/prk_sha256.h"

static void prk_script_hash_receive(void* sink, const char* bytes, size_t length) {
    prk_update_sha256((PrkSha256*)sink, bytes, length);
}

static void prk_script_hash_finish(PrkSha256* hash, char output[PRK_SHA256_HEX_LENGTH + 1]) {
    static const char digits[] = "0123456789abcdef";
    unsigned char digest[PRK_SHA256_DIGEST_SIZE];
    prk_finish_sha256(hash, digest);
    for (size_t index = 0; index < PRK_SHA256_DIGEST_SIZE; ++index) {
        output[index * 2] = digits[digest[index] >> 4];
        output[index * 2 + 1] = digits[digest[index] & 15];
    }
    output[PRK_SHA256_HEX_LENGTH] = '\0';
}
#endif
