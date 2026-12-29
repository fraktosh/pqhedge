/*
 * Routes the XMSS Keccak entry points to XKCP's single-state permutation.
 *
 * Used only by the accelerated preflight/replay CI paths; the repository
 * itself keeps its self-contained scalar fips202.c. Call contract is
 * identical to fips202.h, so no call site changes.
 */
#include <stddef.h>
#include "fips202.h"
#include "SimpleFIPS202.h"

void shake128(unsigned char *out, unsigned long long outlen,
              const unsigned char *in, unsigned long long inlen)
{
    SHAKE128(out, (size_t)outlen, in, (size_t)inlen);
}

void shake256(unsigned char *out, unsigned long long outlen,
              const unsigned char *in, unsigned long long inlen)
{
    SHAKE256(out, (size_t)outlen, in, (size_t)inlen);
}
