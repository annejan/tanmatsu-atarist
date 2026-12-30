// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// (By way of tanmatsu-outlaws and tanmatsu-blakestone.)
//
// The app's entry point, ahead of ESP-IDF's call_start_cpu0.
//
// Before it starts an app, the AppFS bootloader maps the app's file at
// 0x40000000 to read the segment headers, then maps the segments where they
// belong (badgeteam/appfs 2.1.0, bootloader_main/appfs_flashfunctions_wrapper.c,
// mmap_and_start_app). The cache lines it read through that first mapping
// can stay valid, and the app then reads the wrong bytes there. Which line
// goes stale, and what the app keeps there, changes with every build.
//
// Here every cached line of the flash window is dropped before ESP-IDF
// starts. Lines of flash are never dirty, so nothing is lost.
#include <stdint.h>

#include "esp32p4/rom/cache.h"
#include "esp_attr.h"
#include "soc/soc.h"
#include "start.h"

// The app's file and its code and read-only data are both below 4 MB.
#define FLASH_WINDOW (4u * 1024u * 1024u)

extern void call_start_cpu0(void);

void IRAM_ATTR __attribute__((noreturn)) frame_call_start_cpu0(void) {
    Cache_Invalidate_Addr(CACHE_MAP_MASK, SOC_IROM_LOW, FLASH_WINDOW);
    // The first mark of the start (start.h). What a start that hung left stays
    // for start_begin().
    if (start_mark.magic != START_MAGIC || start_mark.hung != START_HUNG) {
        start_mark.magic = START_MAGIC;
        start_mark.step  = START_STEP_ENTRY;
        start_mark.hung  = 0;
    }
    call_start_cpu0();
    __builtin_unreachable();
}

// tools/check-page-tail.py: an app whose code or constants end just past a
// 64 KB page does not start. The Makefile's PAD makes both that many bytes longer.
#if defined(APP_PAD) && APP_PAD > 0
__asm__(".section .text.app_pad,\"ax\"\n.global app_pad\napp_pad: .space " APP_PAD_TEXT
        "\n.section .rodata.app_pad,\"a\"\n.global app_pad_data\napp_pad_data: .space " APP_PAD_TEXT "\n.previous");
#endif
