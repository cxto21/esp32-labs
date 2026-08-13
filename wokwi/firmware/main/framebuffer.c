/**
 * Framebuffer Mock - Implementation
 * Licencia: MIT - Uso comercial LIBRE
 */

#include "framebuffer.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "string.h"
#include "stdio.h"

static const char *TAG = "framebuffer";

esp_err_t framebuffer_init(framebuffer_t *fb, uint16_t width, uint16_t height) {
    if (!fb || width == 0 || height == 0) return ESP_ERR_INVALID_ARG;

    fb->width = width;
    fb->height = height;
    fb->stride = width * 2;  // RGB565 = 2 bytes/pixel
    fb->tiles_drawn = 0;
    fb->full_frames = 0;
    fb->partial_updates = 0;
    fb->last_update_us = 0;

    size_t buffer_size = fb->stride * height;

    // Intentar asignar en PSRAM primero (simula hardware real)
    fb->buffer = heap_caps_malloc(buffer_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (fb->buffer) {
        fb->in_psram = true;
        ESP_LOGI(TAG, "Framebuffer asignado en PSRAM: %dx%d = %zu KB",
                 width, height, buffer_size / 1024);
    } else {
        // Fallback a DRAM interna
        fb->buffer = heap_caps_malloc(buffer_size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        fb->in_psram = false;
        if (!fb->buffer) {
            ESP_LOGE(TAG, "No hay memoria para framebuffer (%zu KB)", buffer_size / 1024);
            return ESP_ERR_NO_MEM;
        }
        ESP_LOGW(TAG, "Framebuffer asignado en DRAM interna: %dx%d = %zu KB",
                 width, height, buffer_size / 1024);
    }

    // Limpiar a negro
    framebuffer_clear(fb, 0x0000);

    return ESP_OK;
}

void framebuffer_deinit(framebuffer_t *fb) {
    if (fb && fb->buffer) {
        free(fb->buffer);
        fb->buffer = NULL;
    }
}

void framebuffer_clear(framebuffer_t *fb, uint16_t color_rgb565) {
    if (!fb || !fb->buffer) return;

    uint16_t *ptr = (uint16_t *)fb->buffer;
    uint32_t pixel_count = fb->width * fb->height;
    for (uint32_t i = 0; i < pixel_count; i++) {
        ptr[i] = color_rgb565;
    }
}

esp_err_t framebuffer_draw_tile(framebuffer_t *fb,
                                 uint16_t x, uint16_t y,
                                 uint16_t w, uint16_t h,
                                 const uint16_t *src_rgb565,
                                 uint16_t src_stride) {
    if (!fb || !fb->buffer || !src_rgb565) return ESP_ERR_INVALID_ARG;
    if (x + w > fb->width || y + h > fb->height) return ESP_ERR_INVALID_SIZE;

    uint16_t *dst = (uint16_t *)fb->buffer;
    dst += y * fb->width + x;

    // Copiar línea por línea (manejar stride diferente)
    for (uint16_t row = 0; row < h; row++) {
        memcpy(dst, src_rgb565, w * 2);
        dst += fb->width;
        src_rgb565 += src_stride;
    }

    fb->tiles_drawn++;
    fb->partial_updates++;
    fb->last_update_us = esp_timer_get_time();

    return ESP_OK;
}

void framebuffer_print_stats(const framebuffer_t *fb) {
    if (!fb) return;

    ESP_LOGI(TAG, "=== Framebuffer Stats ===");
    ESP_LOGI(TAG, "  Resolución: %dx%d", fb->width, fb->height);
    ESP_LOGI(TAG, "  Stride: %d bytes", fb->stride);
    ESP_LOGI(TAG, "  Memoria: %s", fb->in_psram ? "PSRAM" : "DRAM interna");
    ESP_LOGI(TAG, "  Tiles dibujados: %" PRIu32, fb->tiles_drawn);
    ESP_LOGI(TAG, "  Frames completos: %" PRIu32, fb->full_frames);
    ESP_LOGI(TAG, "  Updates parciales: %" PRIu32, fb->partial_updates);
    ESP_LOGI(TAG,  "  Último update: %" PRIu64 " us atrás",
             esp_timer_get_time() - fb->last_update_us);
}

esp_err_t framebuffer_save_ppm(const framebuffer_t *fb, const char *path) {
    if (!fb || !fb->buffer || !path) return ESP_ERR_INVALID_ARG;

    FILE *f = fopen(path, "wb");
    if (!f) return ESP_ERR_NOT_FOUND;

    // PPM header
    fprintf(f, "P6\n%d %d\n255\n", fb->width, fb->height);

    // Convertir RGB565 a RGB888 y escribir
    const uint16_t *src = (const uint16_t *)fb->buffer;
    uint8_t rgb[3];
    for (uint32_t i = 0; i < fb->width * fb->height; i++) {
        uint16_t pixel = src[i];
        rgb[0] = (pixel >> 11) & 0x1F;  // R 5 bits
        rgb[1] = (pixel >> 5) & 0x3F;   // G 6 bits
        rgb[2] = pixel & 0x1F;           // B 5 bits

        // Expandir a 8 bits
        rgb[0] = (rgb[0] << 3) | (rgb[0] >> 2);
        rgb[1] = (rgb[1] << 2) | (rgb[1] >> 4);
        rgb[2] = (rgb[2] << 3) | (rgb[2] >> 2);

        fwrite(rgb, 1, 3, f);
    }

    fclose(f);
    ESP_LOGI(TAG, "Screenshot guardado: %s (%dx%d)", path, fb->width, fb->height);
    return ESP_OK;
}

void framebuffer_rgb565_to_rgb888(const uint16_t *src, uint8_t *dst, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        uint16_t pixel = src[i];
        uint8_t r = (pixel >> 11) & 0x1F;
        uint8_t g = (pixel >> 5) & 0x3F;
        uint8_t b = pixel & 0x1F;

        dst[i * 3 + 0] = (r << 3) | (r >> 2);
        dst[i * 3 + 1] = (g << 2) | (g >> 4);
        dst[i * 3 + 2] = (b << 3) | (b >> 2);
    }
}