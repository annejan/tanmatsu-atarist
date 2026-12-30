// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// No press of the gamepad gets lost while the app does not look: it draws a page,
// reads a folder or unpacks a disk. The pad's state is sampled beside the app every
// few milliseconds; each change of a button or of a stick's direction waits here until
// a look has seen it, one change a look, in the order in which they came.
//
// The menu takes what is down at its first look after 250 ms for held, not for
// pressed (tpk_menu.c: a button held from the game is not a press). So a look
// that comes late gets the state of the look before it, and the changes follow.
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "badge_hid_drivers.h"

#define PADQUEUE_LONG 16   // changes: eight taps
#define PADQUEUE_LATE 200  // ms, less than the menu's 250

typedef struct {
    gamepad_report_t wait[PADQUEUE_LONG];
    unsigned         in, out;
    gamepad_report_t now;    // the last sample
    gamepad_report_t given;  // what the last look got
    uint32_t         looked;
    bool             any;  // there was a look
} padqueue_t;

// All that is pressed or pushed far enough for a direction, as in tpk_menu.c
static inline uint32_t padqueue_pressed(const gamepad_report_t* r) {
    if (!r->valid) return 0;
    uint32_t dirs = 0;
    dirs = dirs << 1 | r->dpad_up, dirs = dirs << 1 | r->dpad_down;
    dirs = dirs << 1 | r->dpad_left, dirs = dirs << 1 | r->dpad_right;
    dirs = dirs << 1 | (r->lx < 64), dirs = dirs << 1 | (r->lx > 192);
    dirs = dirs << 1 | (r->ly < 64), dirs = dirs << 1 | (r->ly > 192);
    return r->buttons.val ^ dirs << 24;  // (19 buttons have a name)
}

static inline void padqueue_sample(padqueue_t* q, const gamepad_report_t* r) {
    if (padqueue_pressed(r) != padqueue_pressed(&q->now)) {
        // Full: the last place gets the newest state, so that no button stays down
        if (q->in - q->out == PADQUEUE_LONG) q->in--;
        q->wait[q->in++ % PADQUEUE_LONG] = *r;
    }
    q->now = *r;
}

// What waits is nobody's: the next look gets the pad as it is
static inline void padqueue_forget(padqueue_t* q) {
    q->out   = q->in;
    q->given = q->now;
}

static inline gamepad_report_t padqueue_look(padqueue_t* q, uint32_t ms) {
    const bool late = q->any && ms - q->looked > PADQUEUE_LATE;
    if (!q->any) padqueue_forget(q);
    q->any    = true;
    q->looked = ms;
    if (q->in == q->out) {
        q->given = q->now;
    } else if (!late) {
        q->given = q->wait[q->out++ % PADQUEUE_LONG];
    }
    return q->given;
}
