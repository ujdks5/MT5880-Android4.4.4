/* Minimal compiler-rt helper for clang ARM signed 64-bit multiply with overflow. */
#include <stdint.h>

int64_t __mulodi4(int64_t a, int64_t b, int *overflow)
{
    uint64_t ua = (uint64_t)a;
    uint64_t ub = (uint64_t)b;
    uint64_t lo = (uint64_t)(uint32_t)ua * (uint32_t)ub;
    uint64_t mid1 = (uint64_t)(uint32_t)(ua >> 32) * (uint32_t)ub;
    uint64_t mid2 = (uint64_t)(uint32_t)(ub >> 32) * (uint32_t)ua;
    uint64_t hi = (uint64_t)(uint32_t)(ua >> 32) * (uint32_t)(ub >> 32);
    uint64_t mid = (lo >> 32) + (uint32_t)mid1 + (uint32_t)mid2;
    uint64_t res = (mid << 32) | (uint32_t)lo;
    int neg = (a < 0) ^ (b < 0);
    uint64_t limit = neg ? (1ULL << 63) : ((1ULL << 63) - 1);

    hi += (mid1 >> 32) + (mid2 >> 32) + (mid >> 32);
    *overflow = (hi != 0 || res > limit);
    return (int64_t)res;
}
