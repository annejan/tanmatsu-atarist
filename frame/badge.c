// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// See badge.h. After tanmatsu-picodrive's main.c, and the port kit's
// tpk_menu_badge.c for the input.
//
// Core 0 has the machine (the main task); core 1 has the picture (tpk_display),
// the sound (the task below and tpk_audio's) and USB.

#include "badge.h"

#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "badge_hid_host.h"
#include "bsp/audio.h"
#include "bsp/device.h"
#include "bsp/input.h"
#include "bsp/power.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "padqueue.h"
#include "plat.h"
#include "script.h"
#include "sdkconfig.h"
#include "soundpace.h"
#include "tpk_audio.h"
#include "tpk_audio_ring.h"
#include "tpk_crashlog.h"
#include "tpk_display.h"
#include "tpk_heartbeat.h"
#include "tpk_menu.h"
#include "tpk_menu_port.h"
#include "tpk_sdlog.h"

static const char TAG[] = "app";

static QueueHandle_t input_queue;

// ---- The picture ------------------------------------------------------------------

static uint16_t*       pictures[3];
static const uint16_t* offered[3];  // where the part of it began that the panel was given
static uint16_t* pages[2];

bool badge_screen(void) {
    for (int i = 0; i < 3; i++) pictures[i] = tpk_display_alloc_buffer(PLAT_PIC_W, PLAT_PIC_H);
    for (int i = 0; i < 2; i++) pages[i] = tpk_display_alloc_buffer(TPK_MENU_W, TPK_MENU_H);
    if (pictures[0] == NULL || pictures[1] == NULL || pictures[2] == NULL || pages[0] == NULL || pages[1] == NULL ||
        tpk_display_init(TPK_MENU_W, TPK_MENU_H) != ESP_OK) {
        return false;
    }
    tpk_display_present_async_sized(pages[0], TPK_MENU_W, TPK_MENU_H, TPK_MENU_W);  // black, not the launcher's page
    return true;
}

uint16_t* plat_picture(void) {
    for (;; vTaskDelay(1)) {
        for (int i = 0; i < 3; i++) {
            // (one that was never offered is free: the kit calls NULL busy while nothing waits)
            if (offered[i] == NULL || !tpk_display_picture_busy(offered[i])) return pictures[i];
        }
    }
}

// line: pixels from one line of the picture to the next. A page of the menu has
// lines of its own length, not the machine's.
static void show(const uint16_t* from, int w, int h, int line, float aspect, float max_scale) {
    tpk_display_set_pixel_aspect(aspect);
    tpk_display_set_max_scale(max_scale);
    tpk_display_present_async_sized(from, (size_t)w, (size_t)h, (size_t)line);
}

void plat_show(const uint16_t* from, int w, int h, float aspect, float max_scale) {
    for (int i = 0; i < 3; i++) {
        if (from >= pictures[i] && from < pictures[i] + PLAT_PIC_W * PLAT_PIC_H) offered[i] = from;
    }
    show(from, w, h, PLAT_PIC_W, aspect, max_scale);
}

uint16_t* plat_page(void) {
    for (;; vTaskDelay(1)) {
        for (int i = 0; i < 2; i++) {
            if (!tpk_display_picture_busy(pages[i])) return pages[i];
        }
    }
}

void plat_page_show(const uint16_t* page) {
    show(page, TPK_MENU_W, TPK_MENU_H, TPK_MENU_W, 1.0f, 0);
}

// ---- The sound --------------------------------------------------------------------

// The machine's sound chips run in a task of their own, behind it, at
// APP_SOUND_HZ. This task brings it to the codec's rate and is the
// only one that writes the ring; the ring's high mark holds it back, and the
// machine waits for it (plat_frame()): the codec keeps the time.
#define CHUNK 256

// A machine that is too slow for a moment: below the mark where pictures are left
// out the sound gets slower in place of gaps (soundpace.h)
#define PACE_LOW   CONFIG_TPK_AUDIO_RING_LOW
#define PACE_LEAST (CONFIG_TPK_AUDIO_BLOCK_FRAMES + 94)
_Static_assert(PACE_LOW > PACE_LEAST, "no room for the sound's pace");

static struct {
    TaskHandle_t task;
    atomic_bool  on, running;
    uint32_t     step;  // frames in for a codec frame, 16.16
    uint32_t     pace;  // of it, SOUNDPACE_ONE: all
    uint32_t     slowest;  // since the heartbeat before
} sound = {.pace = SOUNDPACE_ONE, .slowest = SOUNDPACE_ONE};

static void sound_task(void* arg) {
    (void)arg;
    static int16_t in[2 * (CHUNK + 1)];  // the first frame is the last of the chunk before
    static int16_t out[2 * 2 * CHUNK];
    uint32_t       at = 0;
    for (;;) {
        // First "running", then the question: plat_sound(false) does it the
        // other way round, so one of the two sees the other
        sound.running = true;
        if (!sound.on) {
            sound.running = false;
            // From the last sample to silence without a step
            const int l = in[0], r = in[1];
            for (int i = 0; i < CHUNK; i++) {
                out[2 * i]     = (int16_t)(l * (CHUNK - 1 - i) / CHUNK);
                out[2 * i + 1] = (int16_t)(r * (CHUNK - 1 - i) / CHUNK);
            }
            in[0] = in[1] = 0;
            tpk_audio_ring_write(out, CHUNK);
            continue;
        }
        const int n = app_sound_render(in + 2, CHUNK);
        if (n <= 0) {
            vTaskDelay(1);
            continue;
        }
        sound.pace = soundpace_next(sound.pace, tpk_audio_ring_level(), PACE_LOW, PACE_LEAST);
        if (sound.pace < sound.slowest) sound.slowest = sound.pace;
        const uint32_t step  = (uint32_t)((uint64_t)sound.step * sound.pace / SOUNDPACE_ONE);
        const uint32_t end   = (uint32_t)n << 16;
        uint32_t       count = 0;
        for (; at < end; at += step) {
            const int16_t* p    = in + 2 * (at >> 16);
            const int32_t  part = (int32_t)(at & 0xFFFF);
            out[2 * count]      = (int16_t)(p[0] + (((int32_t)p[2] - p[0]) * (part >> 1) >> 15));
            out[2 * count + 1]  = (int16_t)(p[1] + (((int32_t)p[3] - p[1]) * (part >> 1) >> 15));
            if (++count == 2 * CHUNK) {
                tpk_audio_ring_write(out, count);
                count = 0;
            }
        }
        at    -= end;
        in[0]  = in[2 * n];
        in[1]  = in[2 * n + 1];
        if (count > 0) tpk_audio_ring_write(out, count);
    }
}

void plat_volume(int percent) {
    tpk_audio_set_volume(percent);
}

int plat_launcher_volume(void) {
    return tpk_audio_launcher_volume();
}

bool plat_late(void) {
    return tpk_audio_ring_low();
}

// ---- Time -------------------------------------------------------------------------

// For the heartbeat's line: how long the machine and its picture took, without the
// waits
static struct {
    int64_t  from;
    uint32_t frames, drawn, us, longest;
} work;

#ifdef APP_TEST
// The same since the script's last mark (script.h)
static struct {
    uint32_t frames, drawn, longest, late, dry, slowest;
    uint64_t us;
} span = {.slowest = SOUNDPACE_ONE};
#endif

void plat_sound(bool on) {
    sound.on = on;
    if (!on) {
        while (sound.running) vTaskDelay(1);
    }
    work.from = 0;
}

void plat_frame(int hz, bool drawn) {
    const int64_t now = esp_timer_get_time();
    if (work.from != 0) {
        const uint32_t us  = (uint32_t)(now - work.from);
        work.us           += us;
        if (us > work.longest) work.longest = us;
        work.frames++;
        if (drawn) work.drawn++;
#ifdef APP_TEST
        span.frames++;
        span.us += us;
        if (drawn) span.drawn++;
        if (us > span.longest) span.longest = us;
        if (us > 1000000u / (unsigned)hz) span.late++;
        if (sound.pace < span.slowest) span.slowest = sound.pace;
#endif
    }
    // One frame and a half ahead of the sound task, no more
    const int ahead = APP_SOUND_HZ * 3 / (2 * hz);
    while (app_sound_pending() > ahead) {
        vTaskDelay(1);
        if (esp_timer_get_time() - now > 200000) break;  // (the codec stands still: go on without it)
    }
    tpk_crashlog_progress();
    tpk_heartbeat_frame();
    work.from = esp_timer_get_time();
}

// Blocks that the codec did not get in full, up to the heartbeat before
static uint32_t underruns;

static void beat(char* text, size_t size) {
    static uint32_t frames, drawn, us;
    uint32_t        under, consumed;
    tpk_audio_ring_stats(&under, &consumed);
    tpk_display_stats_t shown;
    tpk_display_get_stats(&shown);
    const uint32_t n = work.frames - frames;
    snprintf(text, size, APP_MACHINE " %u frames, %u drawn, %u us each, longest %u us; sound ring %u, ran dry %u, slowest %u%%; pictures %u",
             (unsigned)n, (unsigned)(work.drawn - drawn), n > 0 ? (unsigned)((work.us - us) / n) : 0,
             (unsigned)work.longest, (unsigned)tpk_audio_ring_level(), (unsigned)(under - underruns),
             (unsigned)(sound.slowest * 100 / SOUNDPACE_ONE), (unsigned)shown.presented);
    sound.slowest = SOUNDPACE_ONE;
    frames       = work.frames;
    drawn        = work.drawn;
    us           = work.us;
    underruns    = under;
    work.longest = 0;
}

// ---- Input ------------------------------------------------------------------------

uint32_t tpk_menu_port_ms(void) {
    return (uint32_t)(esp_timer_get_time() / 1000);
}

#ifdef APP_TEST
static uint32_t script_from;
static void     script_go(void) {
    if (script_running()) script_due(tpk_menu_port_ms() - script_from);
}
#endif

bool tpk_menu_port_event(bsp_input_event_t* event) {
#ifdef APP_TEST
    script_go();
    if (script_event(event)) return true;
#endif
    return input_queue != NULL && xQueueReceive(input_queue, event, 0) == pdTRUE;
}

// The gamepad beside the app, every 5 ms: padqueue.h
static struct {
    padqueue_t   queue;
    portMUX_TYPE lock;
} pad = {.lock = portMUX_INITIALIZER_UNLOCKED};

static void pad_look(void* arg) {
    (void)arg;
    badge_hid_state_t state;
    badge_hid_take_state(&state, false, false);
    portENTER_CRITICAL(&pad.lock);
    padqueue_sample(&pad.queue, &state.gamepad);
    portEXIT_CRITICAL(&pad.lock);
}

static void pad_start(void) {
    const esp_timer_create_args_t args = {.callback = pad_look, .name = "gamepad", .skip_unhandled_events = true};
    esp_timer_handle_t            timer;
    if (esp_timer_create(&args, &timer) != ESP_OK || esp_timer_start_periodic(timer, 5000) != ESP_OK) {
        ESP_LOGW(TAG, "No timer for the gamepad");
    }
}

void plat_forget_pad(void) {
    pad_look(NULL);
    portENTER_CRITICAL(&pad.lock);
    padqueue_forget(&pad.queue);
    portEXIT_CRITICAL(&pad.lock);
}

void tpk_menu_port_usb(tpk_menu_usb_t* usb) {
    // badge_hid counts how far the mouse went since the start; here it is how
    // far since the call before
    static int        x, y, scroll;
    badge_hid_state_t state;
    badge_hid_take_state(&state, true, true);
    memset(usb, 0, sizeof(*usb));
    usb->pad = state.gamepad_seen;
    portENTER_CRITICAL(&pad.lock);
    padqueue_sample(&pad.queue, &state.gamepad);  // (also without the timer)
    usb->report = padqueue_look(&pad.queue, tpk_menu_port_ms());
    portEXIT_CRITICAL(&pad.lock);
    if (state.mouse_seen) {
        usb->dx      = state.mouse_x - x;
        usb->dy      = state.mouse_y - y;
        usb->wheel   = state.mouse_scroll - scroll;
        usb->buttons = state.mouse.buttons.val & 3;
        usb->pressed = state.mouse_pressed & 3;
    }
    x      = state.mouse_x;
    y      = state.mouse_y;
    scroll = state.mouse_scroll;
#ifdef APP_TEST
    script_usb(usb);
#endif
}

void tpk_menu_port_wait(void) {
    vTaskDelay(pdMS_TO_TICKS(10));
    tpk_crashlog_progress();  // (the menu waits for the player: no stall)
}

// The BSP reads the keyboard in a task without priority: beside an emulator
// it would not run and no key would arrive. The volume-down key comes by way
// of the timer task. Both go above the machine, the picture and the sound.
static void raise_key_tasks(void) {
    char name[configMAX_TASK_NAME_LEN];  // FreeRTOS cuts the name to this
    strlcpy(name, "Tanmatsu coprocessor interrupt task", sizeof(name));
    const TaskHandle_t reader = xTaskGetHandle(name);
    if (reader != NULL) vTaskPrioritySet(reader, 7);
    ESP_LOGI(TAG, "Keyboard task: %s", reader != NULL ? "raised" : "NOT FOUND");
    vTaskPrioritySet(xTimerGetTimerDaemonTaskHandle(), 7);
}

// ---- The rest ---------------------------------------------------------------------

const char* plat_card(void) {
    return BADGE_CARD;
}

const char* plat_app_folder(int index) {
    static const char* const folders[] = {BADGE_CARD "/apps/" APP_SLUG "", "/int/apps/" APP_SLUG ""};
    return index < 2 ? folders[index] : NULL;
}

void plat_log(const char* format, ...) {
    char    line[200];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    ESP_LOGI(TAG, "%s", line);
}

bool badge_start(void) {
    bsp_input_get_queue(&input_queue);
    raise_key_tasks();
    if (tpk_audio_ring_start() != ESP_OK) return false;
    const uint32_t rate = tpk_audio_ring_measure_rate();
    // The ring was empty for the 1.2 s of the measurement, because there is nothing to
    // play yet: those 150 blocks are no gaps
    uint32_t consumed;
    tpk_audio_ring_stats(&underruns, &consumed);
#ifdef APP_TEST
    span.dry = underruns;
#endif
    sound.step          = (uint32_t)(((uint64_t)APP_SOUND_HZ << 16) / rate);
    ESP_LOGI(TAG, "Sound at %u Hz", (unsigned)rate);
    if (xTaskCreatePinnedToCore(sound_task, "app-sound", 4096, NULL, 6, &sound.task, 1) != pdPASS) return false;

    tpk_heartbeat_watch_stack(xTaskGetCurrentTaskHandle());
    tpk_heartbeat_watch_stack(sound.task);
    tpk_heartbeat_set_extra(beat);
#ifndef APP_RELEASE
    tpk_heartbeat_start(5);
#endif

    if (bsp_power_set_usb_host_boost_enabled(true) == ESP_OK && badge_hid_init(input_queue) != ESP_OK) {
        ESP_LOGW(TAG, "No USB host");
        bsp_power_set_usb_host_boost_enabled(false);
    }
    pad_start();
#ifdef APP_TEST
    // Read once: the start after the test is a player's
    if (script_load(BADGE_FOLDER "/autorun.txt")) {
        remove(BADGE_FOLDER "/autorun.txt");
        tpk_heartbeat_record(BADGE_FOLDER "/record.txt");
        ESP_LOGI(TAG, "A test runs");
    }
    script_from = tpk_menu_port_ms();
#endif
    ESP_LOGI(TAG, "Free: PSRAM %u, internal %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    return true;
}

void plat_leave(void) {
    tpk_crashlog_pause(true);
    ESP_LOGI(TAG, "Leaving");
    tpk_heartbeat_quit();
    tpk_sdlog_flush();
    tpk_audio_stop();
    if (!tpk_display_present_wait_ms(500)) ESP_LOGW(TAG, "The last picture did not finish in 500 ms");
    // With a device in, badge_hid_deinit() refuses and the power stays on: the
    // restart takes it down
    if (badge_hid_deinit() == ESP_OK) bsp_power_set_usb_host_boost_enabled(false);
    tpk_sdlog_flush();
    tpk_sdlog_stop();
    bsp_device_restart_to_launcher();
    for (;;) vTaskDelay(portMAX_DELAY);
}

#ifdef APP_TEST
// The script's lines go to the card in a task of their own: written by the machine's
// task they were its longest frames (38 to 138 ms), and the sound ran dry with them
static QueueHandle_t notes;
static atomic_int    notes_left;

static void notes_task(void* arg) {
    (void)arg;
    char line[200];
    for (;;) {
        if (xQueueReceive(notes, line, portMAX_DELAY) != pdTRUE) continue;
        tpk_heartbeat_note("%s", line);
        notes_left--;
    }
}

static void note(const char* line) {
    char copy[200];
    strlcpy(copy, line, sizeof(copy));
    if (notes == NULL) {
        notes = xQueueCreate(16, sizeof(copy));
        if (notes == NULL || xTaskCreatePinnedToCore(notes_task, "app-notes", 6144, NULL, 1, NULL, 1) != pdPASS) return;
    }
    notes_left++;
    if (xQueueSend(notes, copy, 0) != pdTRUE) notes_left--;
}

void script_shot(const char* name) {
    char path[120];
    snprintf(path, sizeof(path), BADGE_FOLDER "/%s.shot", name);
    const esp_err_t err = tpk_display_dump(path, false);
    char line[80];
    snprintf(line, sizeof(line), "shot %s: %s", name, esp_err_to_name(err));
    note(line);
    work.from = 0;  // (the write is no work of the machine)
}

void script_log(const char* line) {
    ESP_LOGI(TAG, "%s", line);
    note(line);
}

void script_mark(const char* name) {
    uint32_t dry, consumed;
    tpk_audio_ring_stats(&dry, &consumed);
    char line[200];
    snprintf(line, sizeof(line),
             "mark %s: %u frames, %u drawn, %u us each, longest %u us, %u longer than a frame lasts; sound ran dry %u, "
             "slowest %u%%",
             name, (unsigned)span.frames, (unsigned)span.drawn,
             span.frames > 0 ? (unsigned)(span.us / span.frames) : 0, (unsigned)span.longest, (unsigned)span.late,
             (unsigned)(dry - span.dry), (unsigned)(span.slowest * 100 / SOUNDPACE_ONE));
    note(line);
    ESP_LOGI(TAG, "%s", line);
    memset(&span, 0, sizeof(span));
    span.dry     = dry;
    span.slowest = SOUNDPACE_ONE;
}

void script_end(bool passed) {
    script_log(passed ? "The test has ended" : "The test FAILED");
    plat_sound(false);
    for (int i = 0; notes_left > 0 && i < 300; i++) vTaskDelay(pdMS_TO_TICKS(10));
    plat_leave();
}
#endif
