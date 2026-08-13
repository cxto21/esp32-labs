/**
 * JPEG Decode Wrapper - bitbank2/JPEGDEC (sin SIMD en simulación)
 * Licencia: MIT (JPEGDEC) + MIT (wrapper) - Uso comercial LIBRE
 *
 * JPEGDEC original: https://github.com/bitbank2/JPEGDEC
 * Fork ESPHome: https://github.com/strange-v/jpegdec-esphome
 *
 * En ESP32-S3 real: usa SIMD (instrucciones vectoriales) para ~2x speedup
 * En simulación (x86_64): compila sin SIMD, usa implementación C portable
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "framebuffer.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t decode_time_us;
    uint16_t width;
    uint16_t height;
    uint8_t components;  // 1=grayscale, 3=RGB, 4=RGBA
} jpeg_decode_result_t;

// Inicializar decoder (alloc buffers internos)
esp_err_t jpeg_decode_init(void);

// Decodificar JPEG a RGB565 directamente en framebuffer
// dst_x, dst_y: posición destino en framebuffer
// dst_w, dst_h: tamaño esperado (para validación)
esp_err_t jpeg_decode_to_rgb565(const uint8_t *jpeg_data, size_t jpeg_len,
                                 framebuffer_t *fb,
                                 uint16_t dst_x, uint16_t dst_y,
                                 uint16_t dst_w, uint16_t dst_h,
                                 jpeg_decode_result_t *result);

// Decodificar JPEG a buffer RGB888 temporal (para testing)
esp_err_t jpeg_decode_to_rgb888(const uint8_t *jpeg_data, size_t jpeg_len,
                                 uint8_t **rgb888_out, size_t *rgb888_len,
                                 uint16_t *width, uint16_t *height,
                                 jpeg_decode_result_t *result);

// Obtener info de JPEG sin decodificar completo
esp_err_t jpeg_get_info(const uint8_t *jpeg_data, size_t jpeg_len,
                         uint16_t *width, uint16_t *height, uint8_t *components);

// Deinicializar decoder
void jpeg_decode_deinit(void);

#ifdef __cplusplus
}
#endif