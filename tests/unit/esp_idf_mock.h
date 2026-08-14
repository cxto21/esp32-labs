// ESP-IDF Mock for Native Unit Tests
// Licencia: MIT - Uso comercial LIBRE

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#ifdef __cplusplus
extern "C" {
#endif

// Error codes
#define ESP_OK                    0
#define ESP_FAIL                 -1
#define ESP_ERR_NO_MEM           0x101
#define ESP_ERR_INVALID_ARG      0x102
#define ESP_ERR_INVALID_STATE    0x103
#define ESP_ERR_INVALID_SIZE     0x104
#define ESP_ERR_NOT_FOUND        0x105
#define ESP_ERR_NOT_SUPPORTED    0x106
#define ESP_ERR_TIMEOUT          0x107

typedef int32_t esp_err_t;

// Error checking macro
#define ESP_ERROR_CHECK(x) do { \
    esp_err_t err_rc_ = (x); \
    if (err_rc_ != ESP_OK) { \
        fprintf(stderr, "ESP_ERROR_CHECK failed: %s:%d: %s = %d\n", \
                __FILE__, __LINE__, #x, err_rc_); \
        exit(1); \
    } \
} while(0)

#define ESP_LOGI(tag, format, ...) printf("[I][" tag "] " format "\n", ##__VA_ARGS__)
#define ESP_LOGW(tag, format, ...) printf("[W][" tag "] " format "\n", ##__VA_ARGS__)
#define ESP_LOGE(tag, format, ...) printf("[E][" tag "] " format "\n", ##__VA_ARGS__)
#define ESP_LOGD(tag, format, ...) printf("[D][" tag "] " format "\n", ##__VA_ARGS__)

#define ESP_LOGI(TAG, ...) printf("[I][" TAG "] " __VA_ARGS__)
#define ESP_LOGW(TAG, ...) printf("[W][" TAG "] " __VA_ARGS__)
#define ESP_LOGE(TAG, ...) printf("[E][" TAG "] " __VA_ARGS__)
#define ESP_LOGD(TAG, ...) printf("[D][" TAG "] " __VA_ARGS__)

// Macros for printf format
#define PRIu32 "u"
#define PRIu64 "lu"

// Memory capabilities
#define MALLOC_CAP_INTERNAL  0
#define MALLOC_CAP_SPIRAM    1
#define MALLOC_CAP_8BIT      2

void *heap_caps_malloc(size_t size, uint32_t caps);
void *heap_caps_calloc(size_t n, size_t size, uint32_t caps);
void *heap_caps_realloc(void *ptr, size_t size, uint32_t caps);
void heap_caps_free(void *ptr);
size_t heap_caps_get_free_size(uint32_t caps);
size_t heap_caps_get_minimum_free_size(uint32_t caps);

// Timer
int64_t esp_timer_get_time(void);

// Event groups (simplified)
typedef uint32_t EventBits_t;
typedef void *EventGroupHandle_t;
#define BIT0 (1U << 0)
#define BIT1 (1U << 1)
#define pdFALSE 0
#define pdTRUE 1
#define portMAX_DELAY 0xFFFFFFFF

EventGroupHandle_t xEventGroupCreate(void);
EventBits_t xEventGroupWaitBits(EventGroupHandle_t group, EventBits_t bits, 
                                 int clear_on_exit, int wait_for_all_bits, uint32_t timeout);
EventBits_t xEventGroupSetBits(EventGroupHandle_t group, EventBits_t bits);
EventBits_t xEventGroupClearBits(EventGroupHandle_t group, EventBits_t bits);
void vEventGroupDelete(EventGroupHandle_t group);

// Tasks
typedef void *TaskHandle_t;
#define pdMS_TO_TICKS(ms) (ms)
BaseType_t xTaskCreate(void (*task)(void *), const char *name, uint32_t stack, void *param, int priority, TaskHandle_t *handle);
void vTaskDelay(uint32_t ticks);
void vTaskDelete(TaskHandle_t handle);

// Semaphores
typedef void *SemaphoreHandle_t;
SemaphoreHandle_t xSemaphoreCreateMutex(void);
BaseType_t xSemaphoreTake(SemaphoreHandle_t sem, uint32_t timeout);
BaseType_t xSemaphoreGive(SemaphoreHandle_t sem);
void vSemaphoreDelete(SemaphoreHandle_t sem);

// Random
uint32_t esp_random(void);

// MAC
void esp_read_mac(uint8_t *mac, int type);
#define ESP_MAC_WIFI_STA 0

// IDF target
#define CONFIG_IDF_TARGET "esp32s3"

#ifdef __cplusplus
}
#endif