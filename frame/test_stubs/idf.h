// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// As much of ESP-IDF as frame/badge.c needs to compile on a PC, for
// test_badge.c. Only the picture's functions are called there: the linker drops
// the others (--gc-sections), so nothing here needs a body.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#define ESP_LOGI(tag, ...) ((void)(tag))
#define ESP_LOGW(tag, ...) ((void)(tag))

typedef void* TaskHandle_t;
typedef void* TimerHandle_t;
#ifndef pdTRUE
#define pdTRUE 1
#endif
#ifndef pdPASS
#define pdPASS 1
#endif
#define portMAX_DELAY           0xFFFFFFFFu
#define pdMS_TO_TICKS(ms)       (ms)
#define configMAX_TASK_NAME_LEN 16
void         vTaskDelay(uint32_t ticks);
void         vTaskPrioritySet(TaskHandle_t task, unsigned priority);
TaskHandle_t xTaskGetHandle(const char* name);
TaskHandle_t xTaskGetCurrentTaskHandle(void);
TaskHandle_t xTimerGetTimerDaemonTaskHandle(void);
int          xTaskCreatePinnedToCore(void (*code)(void*), const char* name, uint32_t stack, void* arg, unsigned priority,
                                     TaskHandle_t* task, int core);
BaseType_t   xQueueReceive(QueueHandle_t queue, void* item, TickType_t wait);

int64_t     esp_timer_get_time(void);
typedef struct {
    void (*callback)(void*);
    void*       arg;
    const char* name;
    bool        skip_unhandled_events;
} esp_timer_create_args_t;
typedef void* esp_timer_handle_t;
esp_err_t   esp_timer_create(const esp_timer_create_args_t* args, esp_timer_handle_t* timer);
esp_err_t   esp_timer_start_periodic(esp_timer_handle_t timer, uint64_t us);
#define portMUX_TYPE                 int
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(lock)     ((void)(lock))
#define portEXIT_CRITICAL(lock)      ((void)(lock))
#define MALLOC_CAP_SPIRAM   1
#define MALLOC_CAP_INTERNAL 2
size_t      heap_caps_get_free_size(uint32_t caps);
