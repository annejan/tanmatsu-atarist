// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The badge under the app: plat.h and tpk_menu_port.h for the Tanmatsu.
#pragma once

#include <stdbool.h>

#define BADGE_CARD "/sd"
#define BADGE_FOLDER BADGE_CARD "/atarist"  // (app.c's APP_FOLDER)

// The pictures and the panel. Then the sound, the keys and USB.
bool badge_screen(void);
bool badge_start(void);
