// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The sound's pace (soundpace.h) with a model of the badge: a machine that needs
// so many microseconds for a frame, the sound task, the ring and the codec, as in
// badge.c and tpk_audio_ring.c.

#include "soundpace.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

enum { IN = 25033, OUT = 34133, HIGH = 1600, LOW = 700, LEAST = 350, BLOCK = 256, CHUNK = 256 };

typedef struct {
    int      dry;               // blocks that the codec did not get in full
    uint32_t least, most, end;  // the pace
    uint32_t step;              // its largest change between two chunks
} result_t;

// cost(ms): how long a frame that begins then takes, in microseconds
static result_t run(int (*cost)(int ms), int hz, int seconds, bool paced) {
    result_t r    = {.least = SOUNDPACE_ONE};
    const int ahead = IN * 3 / (2 * hz);
    // waiting: frames of sound out of the machine
    uint32_t pace = SOUNDPACE_ONE, ring = HIGH - BLOCK, waiting = (uint32_t)ahead;
    double   out_time = 0, busy_until = 0;
    bool     busy = false;
    for (int us = 0; us < seconds * 1000000; us += 100) {
        if (busy && us >= busy_until) {
            waiting += (uint32_t)(IN / hz);
            busy     = false;
        }
        if (!busy && waiting <= (uint32_t)ahead) {
            busy       = true;
            busy_until = us + cost(us / 1000);
        }
        // The sound task: a chunk when there is one, and room for it
        if (waiting > 0 && ring + BLOCK <= HIGH) {
            const uint32_t n    = waiting < CHUNK ? waiting : CHUNK;
            const uint32_t next = paced ? soundpace_next(pace, ring, LOW, LEAST) : SOUNDPACE_ONE;
            const uint32_t by   = next > pace ? next - pace : pace - next;
            if (by > r.step) r.step = by;
            pace = next;
            if (pace < r.least) r.least = pace;
            waiting -= n;
            ring    += (uint32_t)((uint64_t)n * OUT * SOUNDPACE_ONE / ((uint64_t)IN * pace));
        }
        if (us >= out_time) {
            out_time += 1e6 * BLOCK / OUT;
            if (ring < BLOCK) {
                r.dry++;
                ring = 0;
            } else {
                ring -= BLOCK;
            }
        }
    }
    r.end = pace;
    return r;
}

static int game(int ms) {
    return ms % 1000 < 20 ? 15800 : 12500;
}
static int slow(int ms) {  // 6% too slow at 60 Hz for five seconds, as SaboTagE was
    return ms > 2000 && ms < 7000 ? 17700 : 10000;
}
static int very_slow(int ms) {
    return ms > 2000 && ms < 7000 ? 20000 : 10000;
}
static int single(int ms) {  // one long frame every two seconds
    static int last;
    if (ms / 2000 != last) {
        last = ms / 2000;
        return 30000;
    }
    return 9000;
}

static int failed;
static void check(bool good, const char* what) {
    if (!good) failed++;
    printf("%s %s\n", good ? "ok  " : "FAIL", what);
}

int main(void) {
    result_t r = run(game, 50, 20, true);
    check(r.dry == 0 && r.least == SOUNDPACE_ONE, "a game with time to spare keeps its true speed");
    r = run(single, 50, 20, true);
    check(r.dry == 0 && r.least == SOUNDPACE_ONE, "a single frame of 30 ms does not touch the sound");
    const result_t before = run(slow, 60, 12, false);
    r                     = run(slow, 60, 12, true);
    printf("     6%% too slow: ran dry %d times, with the pace %d; slowest %.1f%%\n", before.dry, r.dry, r.least / 655.36);
    check(before.dry > 0 && r.dry == 0, "a machine that is 6% too slow gives no gaps");
    check(r.least > SOUNDPACE_ONE * 85 / 100 && r.end == SOUNDPACE_ONE, "its sound gets a little slower and comes back");
    const result_t worse = run(very_slow, 60, 12, false);
    r                    = run(very_slow, 60, 12, true);
    printf("     20%% too slow: ran dry %d times, with the pace %d; slowest %.1f%%\n", worse.dry, r.dry, r.least / 655.36);
    check(r.dry == 0 && r.end == SOUNDPACE_ONE, "one that is 20% too slow neither");
    check(r.step <= SOUNDPACE_STEP, "the speed never jumps");
    printf("soundpace: %d failed\n", failed);
    return failed != 0;
}
