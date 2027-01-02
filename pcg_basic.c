/*
 * PCG Random Number Generation for C.
 *
 * Copyright 2014 Melissa O'Neill <oneill@pcg-random.org>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 * For additional information about the PCG random number generation scheme,
 * including its license and other licensing options, visit
 *
 *       http://www.pcg-random.org
 */

/*
 * This code is derived from the full C implementation, which is in turn
 * derived from the canonical C++ PCG implementation. The C++ version
 * has many additional features and is preferable if you can use C++ in
 * your project.
 */

#include "pcg_basic.h"

// state for global RNGs

static pcg32_random_t pcg32_global = PCG32_INITIALIZER;

#if defined(__GNUC__) || defined(__clang__)
#define PCG_NOINLINE __attribute__((noinline))
#elif defined(_MSC_VER)
#define PCG_NOINLINE __declspec(noinline)
#else
#define PCG_NOINLINE
#endif

// Internal step helper so internal callers can inline the LCG update even
// under -fPIC without changing the public ABI.

static uint32_t pcg32_random_step(pcg32_random_t* rng)
{
    uint64_t oldstate = rng->state;
    rng->state = oldstate * 6364136223846793005ULL + rng->inc;
    uint32_t xorshifted = ((oldstate >> 18u) ^ oldstate) >> 27u;
    uint32_t rot = oldstate >> 59u;
    return (xorshifted >> rot) | (xorshifted << ((-rot) & 31));
}

// pcg32_srandom(initstate, initseq)
// pcg32_srandom_r(rng, initstate, initseq):
//     Seed the rng.  Specified in two parts, state initializer and a
//     sequence selection constant (a.k.a. stream id)

void pcg32_srandom_r(pcg32_random_t* rng, uint64_t initstate, uint64_t initseq)
{
    rng->state = 0U;
    rng->inc = (initseq << 1u) | 1u;
    pcg32_random_step(rng);
    rng->state += initstate;
    pcg32_random_step(rng);
}

void pcg32_srandom(uint64_t seed, uint64_t seq)
{
    pcg32_srandom_r(&pcg32_global, seed, seq);
}

// pcg32_random()
// pcg32_random_r(rng)
//     Generate a uniformly distributed 32-bit random number

uint32_t pcg32_random_r(pcg32_random_t* rng)
{
    return pcg32_random_step(rng);
}

uint32_t pcg32_random()
{
    return pcg32_random_step(&pcg32_global);
}


// Cold rejection helper for small bounds when the first draw falls below bound.
// Preserves the exact low-end rejection threshold (-bound % bound).

static PCG_NOINLINE uint32_t pcg32_boundedrand_reject(pcg32_random_t* rng,
                                                      uint32_t bound,
                                                      uint32_t r)
{
    uint32_t threshold = -bound % bound;
    if (r >= threshold)
        return r;
    for (;;) {
        r = pcg32_random_step(rng);
        if (r >= threshold)
            return r % bound;
    }
}

// Large-bound helper (bound >= 2^25). For bound > 2^31, 2^32 - bound < bound,
// so threshold == -bound and any accepted r < 2 * bound needs at most one
// subtraction instead of division.

static PCG_NOINLINE uint32_t pcg32_boundedrand_large(pcg32_random_t* rng,
                                                     uint32_t bound)
{
    if (bound > 0x80000000u) {
        uint32_t threshold = -bound;
        for (;;) {
            uint32_t r = pcg32_random_step(rng);
            if (r >= threshold)
                return r >= bound ? r - bound : r;
        }
    }

    uint32_t threshold = -bound % bound;
    for (;;) {
        uint32_t r = pcg32_random_step(rng);
        if (r >= threshold)
            return r % bound;
    }
}


// pcg32_boundedrand(bound):
// pcg32_boundedrand_r(rng, bound):
//     Generate a uniformly distributed number, r, where 0 <= r < bound

uint32_t pcg32_boundedrand_r(pcg32_random_t* rng, uint32_t bound)
{
    // Because threshold = (-bound) % bound < bound, any draw r >= bound is
    // guaranteed to satisfy r >= threshold without computing threshold first.
    // Restricting this fast path to bound < 2^25 (33,554,432) keeps
    // P(r < bound) < 1/128 (< 0.78%), avoiding branch mispredictions on
    // mid-range bounds near 2^30 where r < bound occurs up to 50% of the time.
    if (bound < 0x02000000u) {
        uint32_t r = pcg32_random_step(rng);
        if (r >= bound)
            return r % bound;
        return pcg32_boundedrand_reject(rng, bound, r);
    }
    return pcg32_boundedrand_large(rng, bound);
}


uint32_t pcg32_boundedrand(uint32_t bound)
{
    return pcg32_boundedrand_r(&pcg32_global, bound);
}

