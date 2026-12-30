// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// See start.h.

#include "start.h"

#include <stdio.h>
#include <string.h>

#include "bsp/device.h"
#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_memory_utils.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "riscv/rvruntime-frames.h"

#define STEP_SECONDS 20
#define SCAN_WORDS   1024

static const char TAG[] = "start";

RTC_NOINIT_ATTR start_mark_t start_mark;  // entry.c writes it first

static start_mark_t         last;  // what the last start left
static TaskHandle_t       main_task;
static esp_timer_handle_t timer;
static volatile uint32_t  steps;
static volatile bool      reporting;

// On the timer's task, which has a higher priority than the main task: also
// when that one never gives up its core. With interrupts off ESP-IDF's
// interrupt watchdog makes a panic of it, which tpk_crashlog records.
static void look(void* arg) {
    (void)arg;
    static uint32_t seen;
    static int      seconds;
    if (steps != seen) {
        seen    = steps;
        seconds = 0;
        return;
    }
    if (++seconds < STEP_SECONDS) {
        return;
    }
    if (reporting) {
        bsp_device_restart_to_launcher();
    }
    start_mark.state = eTaskGetState(main_task);
    // The first word of a task's control block points at its saved context.
    const RvExcFrame* frame = *(const RvExcFrame* const*)main_task;
    if (esp_ptr_byte_accessible(frame)) {
        start_mark.mepc         = frame->mepc;
        start_mark.ra           = frame->ra;
        const uint32_t* words = (const uint32_t*)(frame + 1);
        int             found = 0;
        for (int i = 0; i < SCAN_WORDS && found < 16 && esp_ptr_byte_accessible(words + i); i++) {
            if (words[i] >= SOC_IROM_LOW && words[i] < SOC_IROM_LOW + 0x4000000) {
                start_mark.code[found++] = words[i];
            }
        }
    }
    start_mark.hung = START_HUNG;
    esp_restart();  // into this app: its next start reports it
}

bool start_begin(void) {
    last               = start_mark;
    const uint8_t* sha = esp_app_get_description()->app_elf_sha256;
    memset(&start_mark, 0, sizeof(start_mark));
    start_mark.app   = (uint32_t)sha[0] << 24 | (uint32_t)sha[1] << 16 | (uint32_t)sha[2] << 8 | sha[3];
    start_mark.step  = START_STEP_MAIN;
    start_mark.magic = START_MAGIC;
    main_task      = xTaskGetCurrentTaskHandle();
    const esp_timer_create_args_t args = {.callback = look, .name = "bs-start"};
    if (esp_timer_create(&args, &timer) == ESP_OK) {
        esp_timer_start_periodic(timer, 1000000);
    }
    return last.magic == START_MAGIC && last.hung == START_HUNG;
}

void start_step(uint32_t step) {
    start_mark.step = step;
    steps++;
    if (step == START_STEP_RUNNING && timer != NULL) {
        esp_timer_stop(timer);
        esp_timer_delete(timer);
        timer = NULL;
    }
}

void start_reporting(void) { reporting = true; }

void start_report(void) {
    if (last.magic != START_MAGIC || last.hung != START_HUNG) {
        return;
    }
    static const char* const names[] = {"?",      "entry",  "app_main", "settings", "badge",
                                        "card",   "report", "screen",   "tasks",    "running"};
    ESP_LOGW(TAG, "The last start (%08lx) hung for %d s in step %lu, %s; main task: state %lu, MEPC 0x%08lx RA 0x%08lx",
             (unsigned long)last.app, STEP_SECONDS, (unsigned long)last.step,
             names[last.step < sizeof(names) / sizeof(names[0]) ? last.step : 0], (unsigned long)last.state,
             (unsigned long)last.mepc, (unsigned long)last.ra);
    char line[16 * 11 + 1] = "";
    int  len               = 0;
    for (int i = 0; i < 16 && last.code[i] != 0; i++) {
        len += snprintf(line + len, sizeof(line) - (size_t)len, " 0x%08lx", (unsigned long)last.code[i]);
    }
    ESP_LOGW(TAG, "Code addresses on its stack:%s", line);
}
