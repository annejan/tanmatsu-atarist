// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// An Atari ST for the Tanmatsu: brings up the badge, reports a crash of the
// previous run, mounts the SD card and hands over to the app (app.c). After
// main.c of tanmatsu-blakestone.
//
// The order is the port kit's: the crash record first, then the SD log, the
// build stamp and the report. A run after a crash only reports it and goes
// back to the launcher. A release build has no log: there only the report
// goes to the card, to a file of its own.

#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>

#include "app.h"
#include "badge.h"
#include "bsp/device.h"
#include "bsp/display.h"
#include "bsp/rtc.h"
#include "bsp/storage.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "plat.h"
#include "start.h"
#include "tpk_crashlog.h"
#include "tpk_sdlog.h"

static const char TAG[] = "main";

// A card that was busy in the launcher a moment ago can need a second try
static bool mount_sd_card(void) {
    for (int attempt = 0; attempt < 3; attempt++) {
        ast_start_step(AST_STEP_CARD);
        const esp_err_t err = bsp_storage_mount(BSP_STORAGE_TYPE_SDCARD, BADGE_CARD);
        if (err == ESP_OK) return true;
        ESP_LOGW(TAG, "SD mount attempt %d failed: %s", attempt + 1, esp_err_to_name(err));
        vTaskDelay(pdMS_TO_TICKS(300));
    }
    return false;
}

// The ST has no clock of its own: it gets the badge's, in the time zone that
// the launcher keeps
static void set_time_zone(void) {
    char         zone[64];
    size_t       size = sizeof(zone);
    nvs_handle_t nvs;
    if (nvs_open("system", NVS_READONLY, &nvs) != ESP_OK) return;
    if (nvs_get_str(nvs, "tz", zone, &size) == ESP_OK && zone[0] != '\0') {
        setenv("TZ", zone, 1);
        tzset();
    }
    nvs_close(nvs);
}

static void to_launcher(void) {
    tpk_sdlog_stop();
    bsp_device_restart_to_launcher();
}

void app_main(void) {
    const bool hung    = ast_start_begin();
    const bool crashed = tpk_crashlog_pending() || hung;
    if (crashed) ast_start_reporting();
    ast_start_step(AST_STEP_SETTINGS);

    // Never erase NVS here: the launcher's settings (WiFi) live in it
    nvs_flash_init();
    set_time_zone();

    const bsp_configuration_t bsp_configuration = {
        .display =
            {
                .requested_color_format = BSP_DISPLAY_COLOR_FORMAT_16_565RGB,
                .num_fbs                = 2,  // the PPA draws into one while the other is on screen
            },
    };
    ast_start_step(AST_STEP_BADGE);
    if (bsp_device_initialize(&bsp_configuration) != ESP_OK) {
        bsp_device_restart_to_launcher();
        return;
    }
    const bool card = mount_sd_card();
    // An app that is installed inside has its own files here (plat_app_folder())
    if (bsp_storage_mount(BSP_STORAGE_TYPE_INTERNAL, "/int") != ESP_OK) ESP_LOGW(TAG, "No internal storage");
    if (card) {
        mkdir(BADGE_FOLDER, 0777);
#ifdef AST_RELEASE
        if (crashed) {
            tpk_sdlog_start(BADGE_FOLDER "/crash.txt", BADGE_FOLDER "/crash.old.txt");
            esp_log_level_set("*", ESP_LOG_WARN);
        }
#else
        // No serial console while a USB device is in: the log goes to the card
        tpk_sdlog_start(BADGE_FOLDER "/log.txt", BADGE_FOLDER "/log.old.txt");
#endif
    }
#ifdef AST_TEST
    esp_log_level_set("*", ESP_LOG_INFO);
#endif
    esp_log_level_set("BADGE_HID_HOST", ESP_LOG_WARN);

    ast_start_step(AST_STEP_REPORT);
    const esp_app_desc_t* app = esp_app_get_description();
    char                  elf[17];
    esp_app_get_elf_sha256(elf, sizeof(elf));
    ESP_LOGI(TAG, "Atari ST for Tanmatsu %s, ELF %s, %d ms after the start", app->version, elf,
             (int)(esp_timer_get_time() / 1000));
    if (crashed) {
        ESP_LOGW(TAG, "Atari ST for Tanmatsu %s, ELF %s, reports what ended its last start:", app->version, elf);
    }
    tpk_crashlog_report();
    tpk_crashlog_report_stall();
    ast_start_report();
    tpk_sdlog_flush();
    if (crashed) {
        to_launcher();
        return;
    }

    ast_start_step(AST_STEP_SCREEN);
    if (!badge_screen()) {
        ESP_LOGE(TAG, "The display did not start");
        to_launcher();
        return;
    }
    ast_start_step(AST_STEP_TASKS);
    bsp_rtc_update_time();
    if (!badge_start()) {
        ESP_LOGE(TAG, "The sound did not start");
        to_launcher();
        return;
    }
    ast_start_step(AST_STEP_RUNNING);
    tpk_crashlog_watch();
    app_run(card);
    plat_leave();
}
