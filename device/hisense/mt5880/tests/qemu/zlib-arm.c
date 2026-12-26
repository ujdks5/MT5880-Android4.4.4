// Check the installed libz as well as the hidden ARM routines directly.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>

extern unsigned zng_match_arm(const unsigned char *, const unsigned char *);
extern void zng_slide_arm(uint16_t *, unsigned, uint16_t);
extern uint64_t zng_adler_arm(unsigned, unsigned, const unsigned char *, unsigned);
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static unsigned char input[160004] __attribute__((aligned(8)));
static unsigned char plain[160004] __attribute__((aligned(8)));
static unsigned char encoded[170000];
static uint16_t table[65536];

static unsigned reference(unsigned seed, const unsigned char *p, unsigned n) {
    unsigned a = seed & 65535, b = seed >> 16;
    while (n--) {
        a = (a + *p++) % 65521;
        b = (b + a) % 65521;
    }
    return a | (b << 16);
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "transcode")) {
        uLongf size = sizeof(plain), compressed = sizeof(encoded);
        size_t got = fread(encoded, 1, sizeof(encoded), stdin);
        CHECK(!ferror(stdin) && got > 0);
        CHECK(uncompress(plain, &size, encoded, got) == Z_OK);
        CHECK(compress2(encoded, &compressed, plain, size, 9) == Z_OK);
        CHECK(fwrite(encoded, 1, compressed, stdout) == compressed);
        return 0;
    }
    const unsigned sizes[] = {0, 1, 15, 16, 63, 64, 65, 255, 256, 5551, 5552, 5553, 11104, 160000};
    CHECK(crc32(0, (const Bytef *)"123456789", 9) == 0xcbf43926);
    CHECK(adler32(0, NULL, 0) == 1 && adler32(0, NULL, 1) == 1);
    for (unsigned w = 512; w <= 32768; w *= 2) {
        for (unsigned i = 0; i < 65536; ++i) table[i] = i;
        zng_slide_arm(table, 65536, w);
        for (unsigned i = 0; i < 65536; ++i)
            CHECK(table[i] == (i < w ? 0 : i-w));
    }
    for (unsigned i = 0; i <= 256; ++i) {
        plain[i] = 0xff;
        CHECK(zng_match_arm(input, plain) == i);
        plain[i] = 0;
    }
    unsigned state = 9;
    for (int mode = 0; mode < 3; ++mode) {
        for (unsigned i = 0; i < sizeof(input); ++i) {
            state = state*1664525u + 1013904223u;
            input[i] = mode == 0 ? 255 : mode == 1 ? i%251 : state >> 24;
        }
        unsigned seed = 0xfff0fff0u;
        for (unsigned n = 16; n <= 5552; n *= 2) {
            uint64_t pair = zng_adler_arm(seed & 65535, seed >> 16, input, n);
            CHECK(((uint32_t)pair % 65521 | (unsigned)((pair >> 32) % 65521) << 16)
                  == reference(seed, input, n));
        }
        for (unsigned j = 0; j < 4; ++j)
            for (unsigned i = 0; i < sizeof(sizes)/sizeof(*sizes); ++i)
                CHECK(adler32(seed, input+j, sizes[i]) == reference(seed, input+j, sizes[i]));
        for (int level = 1; level <= 9; ++level) {
            uLongf enc = sizeof(encoded), len = sizeof(plain);
            CHECK(compress2(encoded, &enc, input+1, 160000, level) == Z_OK);
            CHECK(uncompress(plain, &len, encoded, enc) == Z_OK);
            CHECK(len == 160000 && !memcmp(input+1, plain, len));
        }
    }
    puts("ARM zlib slide, match, Adler-32, CRC-32 and 27 long round trips PASS");
    return 0;
}
