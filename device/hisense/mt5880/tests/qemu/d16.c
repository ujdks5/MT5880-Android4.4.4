// API 19 ARM runtime smoke test. Only public test vectors are used.
#include <stdio.h>
#include <string.h>
#include <openssl/evp.h>
#include <openssl/sha.h>
#include <unwind.h>

#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#error "The MT5880 C compiler must disable NEON"
#endif

static _Unwind_Reason_Code frame(struct _Unwind_Context *ctx, void *opaque) {
    (void)ctx;
    int *count = opaque;
    return ++*count >= 2 ? _URC_END_OF_STACK : _URC_NO_REASON;
}

__attribute__((noinline)) static void walk(int *count) {
    _Unwind_Backtrace(frame, count);
}

static int digests(void) {
    static const int lengths[] = {0, 1, 55, 56, 63, 64, 111, 112, 127, 128, 129, 255, 256, 4096};
    unsigned char data[4096+4], result[SHA512_DIGEST_LENGTH];
    for (unsigned i = 0; i < sizeof(lengths)/sizeof(*lengths); ++i) {
        int n = lengths[i];
        unsigned char *p = data + i%4;
        for (int j = 0; j < n; ++j) p[j] = (unsigned char)j;
        fwrite(SHA1(p, n, result), 1, SHA_DIGEST_LENGTH, stdout);
        fwrite(SHA256(p, n, result), 1, SHA256_DIGEST_LENGTH, stdout);
        fwrite(SHA384(p, n, result), 1, SHA384_DIGEST_LENGTH, stdout);
        fwrite(SHA512(p, n, result), 1, SHA512_DIGEST_LENGTH, stdout);
    }
    return ferror(stdout);
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "digest")) return digests();
    char text[] = "abcdef";
    memmove(text, text + 1, 5);
    if (memcmp(text, "bcdeff", 6)) return 1;
    int count = 0;
    walk(&count);
    if (count < 2) return 2;

    unsigned char hash[SHA512_DIGEST_LENGTH];
    SHA512((const unsigned char *)"abc", 3, hash);
    if (memcmp(hash, "\xdd\xaf\x35\xa1\x93\x61\x7a\xba", 8)) return 3;

    // AES-128-GCM, one zero block, 96-bit IV.
    unsigned char zero[16] = {0}, out[32], tag[16];
    EVP_CIPHER_CTX ctx;
    EVP_CIPHER_CTX_init(&ctx);
    int n, last;
    if (!EVP_EncryptInit_ex(&ctx, EVP_aes_128_gcm(), NULL, zero, zero) ||
        !EVP_EncryptUpdate(&ctx, out, &n, zero, 16) ||
        !EVP_EncryptFinal_ex(&ctx, out + n, &last) ||
        !EVP_CIPHER_CTX_ctrl(&ctx, EVP_CTRL_GCM_GET_TAG, sizeof(tag), tag)) return 4;
    EVP_CIPHER_CTX_cleanup(&ctx);
    if (memcmp(tag, "\xab\x6e\x47\xd4\x2c\xec\x13\xbd\xf5\x3a\x67\xb2\x12\x57\xbd\xdf", 16))
        return 5;
    puts("D16 memmove, ARM unwinding, SHA-512 and AES-GCM PASS");
    return 0;
}
