// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Linked into the app for test_keyboard.py: the engine then prints each byte
// between the ST and its keyboard processor.
#include <stdbool.h>

extern bool st_debug_ikbd;  // the engine's acia.c

__attribute__((constructor)) static void log_ikbd(void) {
    st_debug_ikbd = true;
}
