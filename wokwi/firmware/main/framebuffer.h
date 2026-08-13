/**
 * Framebuffer Mock - Display en RAM (480x480 RGB565)
 * Licencia: MIT - Uso comercial LIBRE
 *
 * En hardware real: ST7701S RGB interface + DMA
 * En simulación: Buffer en PSRAM/DRAM + screenshot para CI
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FRAMEBUFFER_WIDTH   480
#define FRAMEBUFFER_HEIGHT  480
#define FRAMEBUFFER_BPP     2  // RGB565 = 2 bytes/pixel

typedef struct {
    uint16_t width;
    uint16_t height;
    uint16_t stride;  // bytes per line (width * 2)
    uint8_t *buffer;  // Puntero a datos RGB565
    bool in_psram;    // True si buffer en PSRAM
    // Stats
    uint32_t tiles_drawn;
    uint32_t full_frames;
    uint32_t partial_updates;
    uint64_t last_update_us;
} framebuffer_t;

// Inicializar framebuffer (asigna memoria en PSRAM si disponible)
esp_err_t framebuffer_init(framebuffer_t *fb, uint16_t width, uint16_t height);

// Liberar framebuffer
void framebuffer_deinit(framebuffer_t *fb);

// Limpiar framebuffer (color sólido)
void framebuffer_clear(framebuffer_t *fb, uint16_t color_rgb565);

// Dibujar tile decodificado en posición (x, y)
esp_err_t framebuffer_draw_tile(framebuffer_t *fb,
                                 uint16_t x, uint16_t y,
                                 uint16_t w, uint16_t h,
                                 const uint16_t *src_rgb565,
                                 uint16_t src_stride);

// Obtener puntero a pixel para acceso directo
static inline uint16_t *framebuffer_get_pixel(framebuffer_t *fb, uint16_t x, uint16_t y) {
    if (x >= fb->width || y >= fb->height) return NULL;
    return (uint16_t *)(fb->buffer + y * fb->stride + x * 2);
}

// Imprimir estadísticas
void framebuffer_print_stats(const framebuffer_t *fb);

// Generar screenshot para Wokwi CI (formato PPM simple)
esp_err_t framebuffer_save_ppm(const framebuffer_t *fb, const char *path);

// Convertir RGB565 a RGB888 (para debug/visualización)
void framebuffer_rgb565_to_rgb888(const uint16_t *src, uint8_t *dst, uint32_t count);

#ifdef __cplusplus
}
#endif