// SPDX-License-Identifier: Apache-2.0
#include "Compiler/graph_predecessor.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __APPLE__
#include <CommonCrypto/CommonDigest.h>
#else
#include <openssl/sha.h>
#endif

static void digest_hex(const void *bytes, size_t length, char hex[65]) {
    unsigned char digest[32];
#ifdef __APPLE__
    /* Both graph inputs and canonical paths are bounded below 4 GiB. */
    CC_SHA256(bytes, (CC_LONG)length, digest);
#else
    SHA256(bytes, length, digest);
#endif
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < sizeof(digest); ++i) {
        hex[2*i] = digits[digest[i] >> 4];
        hex[2*i+1] = digits[digest[i] & 15];
    }
    hex[64] = 0;
}

bool fisics_graph_predecessor(const char *path, const void *bytes, size_t length,
                             bool *verified, FisicsSemanticProjectDiagnostic *d) {
    *verified = false;
    const char *root = getenv("FISICS_GRAPH_TRUST_DIR");
    if (!root) return true;
    char key[65], file[PATH_MAX], expected[66], actual[65];
    digest_hex(path, strlen(path), key);
    int n = snprintf(file, sizeof(file), "%s/%s", root, key);
    if (*root != '/' || n < 0 || (size_t)n >= sizeof(file)) goto invalid;
    FILE *f = fopen(file, "rb");
    if (!f) {
        if (errno == ENOENT) return true;
        goto invalid;
    }
    size_t used = fread(expected, 1, sizeof(expected), f);
    bool ok = !ferror(f) && (used == 64 || (used == 65 && expected[64] == '\n'));
    if (fclose(f) != 0 || !ok) goto invalid;
    digest_hex(bytes, length, actual);
    if (memcmp(actual, expected, 64) != 0) goto invalid;
    *verified = true;
    return true;
invalid:
    if (d) snprintf(d->message, sizeof(d->message), "invalid or mismatched independent predecessor digest: %s", path);
    return false;
}
