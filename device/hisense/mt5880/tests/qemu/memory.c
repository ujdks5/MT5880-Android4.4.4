// Exercise the actual Bionic entry points with -fno-builtin.
#include <stdio.h>
#include <string.h>
#include <strings.h>

extern int __memcmp16(const unsigned short *, const unsigned short *, size_t);
#define CHECK(x) do { if (!(x)) { \
    fprintf(stderr, "line %d, offsets %d/%d, length %d: %s\n", \
            __LINE__, i, j, n, #x); return 1; } } while (0)

int main(void) {
    unsigned char a[320] __attribute__((aligned(8)));
    unsigned char b[320] __attribute__((aligned(8)));
    unsigned short x[160] __attribute__((aligned(8)));
    unsigned short y[160] __attribute__((aligned(8)));
    int i, j, n, k;
    for (i = 0; i < 16; ++i) for (j = 0; j < 16; ++j) {
        for (n = 0; n <= 260; ++n) {
            for (k = 0; k < 320; ++k) a[k] = b[k] = (unsigned char)(k * 17);
            for (k = 0; k < n; ++k) b[j+k] = a[i+k];
            CHECK(memmove(a+j, a+i, n) == a+j);
            CHECK(memcmp(a, b, 320) == 0);
            for (k = 0; k < 320; ++k) a[k] = (unsigned char)(k * 17);
            bcopy(a+i, a+j, n);
            CHECK(memcmp(a, b, 320) == 0);
        }
    }
    for (i = 0; i < 8; ++i) for (j = 0; j < 8; ++j) {
        unsigned char *src = a + i + 8, *dst = b + j + 8;
        for (n = 0; n <= 292; ++n) {
            dst[-1] = dst[n] = 0x55;
            CHECK(memset(dst, 0x1ab, n) == dst);
            CHECK(dst[-1] == 0x55 && dst[n] == 0x55);
            for (k = 0; k < n; ++k) {
                CHECK(dst[k] == 0xab);
                src[k] = k % 255 + 1;
            }
            src[n] = 0;
            CHECK(memcpy(dst, src, n) == dst);
            CHECK(dst[-1] == 0x55 && dst[n] == 0x55);
            CHECK(memcmp(src, dst, n) == 0);
            for (k = 0; k < n; ++k) CHECK(src[k] == dst[k]);
            if (n <= 32) for (k = 0; k < n; ++k) {
                dst[k] = 255;
                CHECK(memcmp(src, dst, n) == src[k] - 255);
                CHECK(memcmp(dst, src, n) == 255 - src[k]);
                dst[k] = src[k];
            }
            if (n) {
                dst[n-1] = 0;
                CHECK(memcmp(src, dst, n) > 0 && memcmp(dst, src, n) < 0);
            }
            CHECK(strlen((char *)src) == (size_t)n);
            dst[n+1] = 0x55;
            CHECK(strcpy((char *)dst, (char *)src) == (char *)dst);
            CHECK(dst[n+1] == 0x55 && dst[n] == 0);
            CHECK(strcmp((char *)dst, (char *)src) == 0);
        }
    }
    for (i = 0; i < 4; ++i) for (j = 0; j < 4; ++j) {
        for (n = 0; n <= 128; ++n) {
            for (k = 0; k < n; ++k) x[i+k] = y[j+k] = 0x8000 + k;
            x[i+n] = 1;
            y[j+n] = 2;
            CHECK(__memcmp16(x+i, y+j, n) == 0);
            if (n <= 32) for (k = 0; k < n; ++k) {
                y[j+k] = 65535;
                CHECK(__memcmp16(x+i, y+j, n) == x[i+k] - 65535);
                CHECK(__memcmp16(y+j, x+i, n) == 65535 - x[i+k]);
                y[j+k] = x[i+k];
            }
            if (n) {
                y[j+n-1] = 0;
                CHECK(__memcmp16(x+i, y+j, n) > 0);
                CHECK(__memcmp16(y+j, x+i, n) < 0);
            }
        }
    }
    puts("Bionic memory and string alignment tests PASS");
    return 0;
}
