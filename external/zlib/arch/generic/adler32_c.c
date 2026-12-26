/* adler32.c -- compute the Adler-32 checksum of a data stream
 * Copyright (C) 1995-2011, 2016 Mark Adler
 * For conditions of distribution and use, see copyright notice in zlib.h
 */

#include "zbuild.h"
#include "functable.h"
#include "adler32_p.h"

/* ========================================================================= */
Z_INTERNAL uint32_t adler32_c(uint32_t adler, const uint8_t *buf, size_t len) {
    uint32_t sum2;
#ifdef ZNG_MT5880_ARM
    Z_INTERNAL uint64_t zng_adler_arm(uint32_t, uint32_t, const uint8_t *, unsigned);
#else
    unsigned n;
#endif

    /* split Adler-32 into component sums */
    sum2 = (adler >> 16) & 0xffff;
    adler &= 0xffff;

    /* A null buffer requests the initial value, regardless of length. */
    if (UNLIKELY(buf == NULL))
        return 1L;

    if (UNLIKELY(len == 1))
        return adler32_len_1(adler, buf, sum2);

    /* in case short lengths are provided, keep it somewhat fast */
    if (UNLIKELY(len < 16))
        return adler32_len_16(adler, buf, len, sum2);

#ifdef ZNG_MT5880_ARM
    if (len >= 64) {
        while ((uintptr_t)buf & 3) {
            adler += *buf++;
            sum2 += adler;
            len--;
        }
        adler %= BASE;
        sum2 %= BASE;
        while (len >= 16) {
            unsigned n = len >= NMAX ? NMAX : (unsigned)len & ~15U;
            uint64_t pair = zng_adler_arm(adler, sum2, buf, n);
            adler = (uint32_t)pair % BASE;
            sum2 = (uint32_t)(pair >> 32) % BASE;
            buf += n;
            len -= n;
        }
    }
#else
    /* do length NMAX blocks -- requires just one modulo operation */
    while (len >= NMAX) {
        len -= NMAX;
#ifdef UNROLL_MORE
        n = NMAX / 16;          /* NMAX is divisible by 16 */
#else
        n = NMAX / 8;           /* NMAX is divisible by 8 */
#endif
        do {
#ifdef UNROLL_MORE
            ADLER_DO16(adler, sum2, buf);          /* 16 sums unrolled */
            buf += 16;
#else
            ADLER_DO8(adler, sum2, buf, 0);         /* 8 sums unrolled */
            buf += 8;
#endif
        } while (--n);
        adler %= BASE;
        sum2 %= BASE;
    }

#endif
    /* do remaining bytes (less than NMAX, still just one modulo) */
    return adler32_len_64(adler, buf, len, sum2);
}
