// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Taps on the gamepad while the app does not look (padqueue.h), counted the way
// tpk_menu.c counts presses: a button that was not down at the look before, and
// at a look more than 250 ms after the one before it nothing is a press.

#include "padqueue.h"

#include <stdio.h>
#include <string.h>

static padqueue_t queue;
static uint32_t   ms;
static int        failed, checks;

static gamepad_report_t pad(const char* buttons) {
    gamepad_report_t r = {.lx = 128, .ly = 128, .rx = 128, .ry = 128, .valid = true};
    if (strchr(buttons, 'a')) r.buttons.a = 1;
    if (strchr(buttons, 'b')) r.buttons.b = 1;
    r.buttons.up = r.dpad_up = strchr(buttons, 'u') != NULL;
    r.buttons.down = r.dpad_down = strchr(buttons, 'd') != NULL;
    if (strchr(buttons, 'S')) r.ly = 255;  // the stick down
    return r;
}

// The player: at `at` this is what is down, sampled every 5 ms
typedef struct {
    int         at;
    const char* down;
} move_t;

// The menu looks every `busy` ms from 0 on, but not between hole and hole + length.
// Returns what it took for presses.
static const char* menu(const move_t* moves, int count, int busy, int hole, int length, bool queued) {
    static char took[80];
    int         n = 0, next = 0, look = 0, looked = -1000;
    memset(&queue, 0, sizeof(queue));
    gamepad_report_t now = pad(""), before = pad("");
    padqueue_sample(&queue, &now);
    for (ms = 0; ms < 3000; ms++) {
        while (next < count && moves[next].at <= (int)ms) now = pad(moves[next++].down);
        if (ms % 5 == 0) padqueue_sample(&queue, &now);
        if ((int)ms < look || ((int)ms >= hole && (int)ms < hole + length)) continue;
        const gamepad_report_t r     = queued ? padqueue_look(&queue, ms) : now;
        const bool             fresh = (int)ms - looked > 250;
        if (!fresh) {
            if (r.buttons.a && !before.buttons.a) took[n++] = 'a';
            if (r.buttons.b && !before.buttons.b) took[n++] = 'b';
            if (r.dpad_up && !before.dpad_up) took[n++] = 'u';
            if (r.dpad_down && !before.dpad_down) took[n++] = 'd';
            if (r.ly > 192 && before.ly <= 192) took[n++] = 'S';
        }
        before = r;
        looked = (int)ms;
        look   = (int)ms + busy;
    }
    took[n] = '\0';
    return took;
}

static void check(const char* what, const char* got, const char* want) {
    checks++;
    if (strcmp(got, want) == 0) return;
    failed++;
    printf("FAIL %s: \"%s\", not \"%s\"\n", what, got, want);
}

#define PLAY(moves, ...) menu(moves, sizeof(moves) / sizeof(moves[0]), __VA_ARGS__)

int main(void) {
    static const move_t taps[] = {{500, "d"}, {530, ""}, {560, "d"}, {590, ""}, {620, "a"}, {650, ""}};
    static const move_t held[] = {{400, "a"}, {1500, ""}, {1600, "S"}, {1620, ""}, {1700, "u"}, {2500, ""}};
    check("taps, a look every 10 ms", PLAY(taps, 10, 0, 0, true), "dda");
    check("without the queue", PLAY(taps, 10, 0, 0, false), "dda");
    // A page that takes 100 ms to draw, 180 ms, and a folder that takes 700 ms to read
    check("a look every 100 ms", PLAY(taps, 100, 0, 0, true), "dda");
    check("three taps while a page is drawn", PLAY(taps, 10, 480, 180, true), "dda");
    check("the same without the queue", PLAY(taps, 10, 480, 180, false), "");
    check("three taps while a folder is read", PLAY(taps, 10, 480, 700, true), "dda");
    check("the same without the queue", PLAY(taps, 10, 480, 700, false), "");
    check("a button held over a long pause is one press", PLAY(held, 10, 450, 700, true), "aSu");
    check("a button pressed in a long pause and held", PLAY(held, 10, 350, 700, true), "aSu");

    // Held from before the first look (the launcher's button): no press
    memset(&queue, 0, sizeof(queue));
    gamepad_report_t r = pad("a");
    padqueue_sample(&queue, &r);
    check("the first look has the pad as it is", padqueue_look(&queue, 10).buttons.a ? "a" : "", "a");
    // More taps than there is room for: in the end the pad is as it is
    for (int i = 0; i < 41; i++) r = pad(i & 1 ? "b" : ""), padqueue_sample(&queue, &r);
    bool down = true;
    for (int i = 0; i < 20; i++) down = padqueue_look(&queue, 20 + (uint32_t)i * 10).buttons.val != 0;
    check("after too many taps no button stays down", down ? "b" : "", "");
    r = pad("b"), padqueue_sample(&queue, &r);
    r = pad(""), padqueue_sample(&queue, &r);
    padqueue_forget(&queue);
    check("forgotten", padqueue_look(&queue, 230).buttons.b ? "b" : "", "");
    // A stick between two directions moves at once
    r = pad(""), r.lx = 150, padqueue_sample(&queue, &r);
    check("a stick that is moved a little", padqueue_look(&queue, 240).lx == 150 ? "150" : "", "150");

    printf("gamepad: %d of %d checks passed\n", checks - failed, checks);
    return failed != 0;
}
