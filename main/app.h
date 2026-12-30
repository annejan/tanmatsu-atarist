// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
#pragma once

#include <stdbool.h>

// The app from its first page to the player's "Leave". The picture, the sound
// and USB are up already (plat.h). It returns when the player leaves.
void app_run(bool card);

typedef struct {
    unsigned frames, drawn;  // since the start
    int      machine;        // MACHINE_*, -1: none runs
    int      w, h, hz;
    int      arrows;  // what the arrow keys are now
    int      drive[2];
} app_status_t;
void app_status(app_status_t* status);
