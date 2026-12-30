// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// How fast the machine's sound is played while the machine is too slow. In place
// of gaps the sound gets slower and lower, in small steps, as far as the machine
// falls behind, and the machine, which waits for its sound, gets more time for a
// frame. While the ring is well filled this does nothing: the sound's delay stays
// as it was.
#pragma once

#include <stdint.h>

#define SOUNDPACE_ONE  65536  // the true speed
#define SOUNDPACE_MOST 16384  // the most that is taken off: a quarter
#define SOUNDPACE_STEP 2048   // the most that it changes from one chunk (10 ms) to the next

// The speed for the next chunk: `pace` is the one before, `level` what waits in
// the ring. Under `low` the sound gets slower, at `least` it is at its slowest:
// a little more than the codec takes at once.
static inline uint32_t soundpace_next(uint32_t pace, uint32_t level, uint32_t low, uint32_t least) {
    const uint32_t behind = level >= low ? 0 : level > least ? low - level : low - least;
    const uint32_t want   = SOUNDPACE_ONE - behind * SOUNDPACE_MOST / (low - least);
    if (want + SOUNDPACE_STEP < pace) return pace - SOUNDPACE_STEP;
    if (want > pace + SOUNDPACE_STEP) return pace + SOUNDPACE_STEP;
    return want;
}
