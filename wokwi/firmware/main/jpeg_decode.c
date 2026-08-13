/**
 * JPEG Decode Implementation - Wrapper para JPEGDEC portable
 * Licencia: MIT - Uso comercial LIBRE
 *
 * NOTA: En simulación Wokwi (x86_64 host), NO usamos SIMD.
 * El código incluye implementación C portable de JPEGDEC.
 * En ESP32-S3 real, compilar con CONFIG_JPEGDEC_SIMD_DISABLE=n
 */

#include "jpeg_decode.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "string.h"
#include "stdlib.h"

static const char *TAG = "jpeg_decode";

// ─── JPEGDEC Portable Implementation (Simplified) ───
// Basado en bitbank2/JPEGDEC - versión minimalista para simulación
// En producción real, usar la librería completa de strange-v/jpegdec-esphome

// Estructura interna del decoder
typedef struct {
    uint8_t *buffer;
    size_t buffer_size;
    uint16_t width;
    uint16_t height;
    uint8_t components;
    uint8_t *rgb_buffer;
    size_t rgb_buffer_size;
} jpeg_decoder_t;

static jpeg_decoder_t s_decoder = {0};

// Forward declarations (implementación simplificada)
static int jpegdec_open_ram(jpeg_decoder_t *dec, const uint8_t *data, size_t len);
static int jpegdec_decode(jpeg_decoder_t *dec, uint8_t *output, int stride, int format);
static void jpegdec_close(jpeg_decoder_t *dec);

// Formatos de salida JPEGDEC
#define JPEGDEC_RGB565_LE  0  // Little-endian RGB565
#define JPEGDEC_RGB565_BE  1  // Big-endian RGB565
#define JPEGDEC_RGB888     2  // RGB888
#define JPEGDEC_GRAY       3  // Grayscale

esp_err_t jpeg_decode_init(void) {
    memset(&s_decoder, 0, sizeof(s_decoder));
    ESP_LOGI(TAG, "JPEGDEC inicializado (modo portable, sin SIMD)");
    return ESP_OK;
}

esp_err_t jpeg_decode_to_rgb565(const uint8_t *jpeg_data, size_t jpeg_len,
                                 framebuffer_t *fb,
                                 uint16_t dst_x, uint16_t dst_y,
                                 uint16_t dst_w, uint16_t dst_h,
                                 jpeg_decode_result_t *result) {
    if (!jpeg_data || jpeg_len == 0 || !fb || !result) return ESP_ERR_INVALID_ARG;

    uint64_t start = esp_timer_get_time();

    // Abrir JPEG
    if (jpegdec_open_ram(&s_decoder, jpeg_data, jpeg_len) != 0) {
        ESP_LOGE(TAG, "Error abriendo JPEG (%zu bytes)", jpeg_len);
        return ESP_ERR_INVALID_ARG;
    }

    // Validar dimensiones
    if (s_decoder.width != dst_w || s_decoder.height != dst_h) {
        ESP_LOGW(TAG, "Dimensiones JPEG (%dx%d) != destino (%dx%d)",
                 s_decoder.width, s_decoder.height, dst_w, dst_h);
        // Continuar anyway, framebuffer_draw_tile hará clipping
    }

    result->width = s_decoder.width;
    result->height = s_decoder.height;
    result->components = s_decoder.components;

    // Asegurar buffer RGB565 temporal para decode
    size_t tile_bytes = s_decoder.width * s_decoder.height * 2;
    if (s_decoder.rgb_buffer_size < tile_bytes) {
        if (s_decoder.rgb_buffer) free(s_decoder.rgb_buffer);
        s_decoder.rgb_buffer = heap_caps_malloc(tile_bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (!s_decoder.rgb_buffer) {
            jpegdec_close(&s_decoder);
            return ESP_ERR_NO_MEM;
        }
        s_decoder.rgb_buffer_size = tile_bytes;
    }

    // Decodificar directamente a RGB565 little-endian
    int stride = s_decoder.width * 2;
    if (jpegdec_decode(&s_decoder, s_decoder.rgb_buffer, stride, JPEGDEC_RGB565_LE) != 0) {
        ESP_LOGE(TAG, "Error decodificando JPEG");
        jpegdec_close(&s_decoder);
        return ESP_FAIL;
    }

    // Copiar al framebuffer en posición destino
    esp_err_t err = framebuffer_draw_tile(fb, dst_x, dst_y,
                                           s_decoder.width, s_decoder.height,
                                           (const uint16_t *)s_decoder.rgb_buffer,
                                           s_decoder.width);

    jpegdec_close(&s_decoder);

    result->decode_time_us = esp_timer_get_time() - start;
    ESP_LOGD(TAG, "JPEG decodificado: %dx%d en %" PRIu32 " us",
             s_decoder.width, s_decoder.height, result->decode_time_us);

    return err;
}

esp_err_t jpeg_decode_to_rgb888(const uint8_t *jpeg_data, size_t jpeg_len,
                                 uint8_t **rgb888_out, size_t *rgb888_len,
                                 uint16_t *width, uint16_t *height,
                                 jpeg_decode_result_t *result) {
    if (!jpeg_data || jpeg_len == 0 || !rgb888_out || !rgb888_len || !result) {
        return ESP_ERR_INVALID_ARG;
    }

    uint64_t start = esp_timer_get_time();

    if (jpegdec_open_ram(&s_decoder, jpeg_data, jpeg_len) != 0) {
        return ESP_ERR_INVALID_ARG;
    }

    size_t out_len = s_decoder.width * s_decoder.height * 3;
    uint8_t *out_buf = malloc(out_len);
    if (!out_buf) {
        jpegdec_close(&s_decoder);
        return ESP_ERR_NO_MEM;
    }

    int stride = s_decoder.width * 3;
    if (jpegdec_decode(&s_decoder, out_buf, stride, JPEGDEC_RGB888) != 0) {
        free(out_buf);
        jpegdec_close(&s_decoder);
        return ESP_FAIL;
    }

    jpegdec_close(&s_decoder);

    *rgb888_out = out_buf;
    *rgb888_len = out_len;
    *width = s_decoder.width;
    *height = s_decoder.height;
    result->width = s_decoder.width;
    result->height = s_decoder.height;
    result->components = 3;
    result->decode_time_us = esp_timer_get_time() - start;

    return ESP_OK;
}

esp_err_t jpeg_get_info(const uint8_t *jpeg_data, size_t jpeg_len,
                         uint16_t *width, uint16_t *height, uint8_t *components) {
    if (!jpeg_data || jpeg_len == 0) return ESP_ERR_INVALID_ARG;

    // Parseo mínimo de header JPEG SOF0
    // Buscar marker 0xFFC0 (SOF0 baseline)
    for (size_t i = 0; i < jpeg_len - 8; i++) {
        if (jpeg_data[i] == 0xFF && jpeg_data[i+1] == 0xC0) {
            // SOF0 encontrado
            uint16_t h = (jpeg_data[i+3] << 8) | jpeg_data[i+4];
            uint16_t w = (jpeg_data[i+5] << 8) | jpeg_data[i+6];
            uint8_t comp = jpeg_data[i+7];

            if (width) *width = w;
            if (height) *height = h;
            if (components) *components = comp;
            return ESP_OK;
        }
        if (jpeg_data[i] == 0xFF) {
            // Skip marker segment
            uint16_t seg_len = (jpeg_data[i+2] << 8) | jpeg_data[i+3];
            i += 1 + seg_len;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

void jpeg_decode_deinit(void) {
    if (s_decoder.buffer) free(s_decoder.buffer);
    if (s_decoder.rgb_buffer) free(s_decoder.rgb_buffer);
    memset(&s_decoder, 0, sizeof(s_decoder));
}

// ─── JPEGDEC Portable Implementation (Minimal) ───
// Esta es una implementación MUY simplificada solo para testing.
// En producción, usar la librería completa de strange-v/jpegdec-esphome

static int jpegdec_open_ram(jpeg_decoder_t *dec, const uint8_t *data, size_t len) {
    // Validar JPEG SOI marker
    if (len < 2 || data[0] != 0xFF || data[1] != 0xD8) {
        return -1;
    }

    dec->buffer = (uint8_t *)data;
    dec->buffer_size = len;

    // Parsear SOF0 para dimensiones
    for (size_t i = 0; i < len - 8; i++) {
        if (data[i] == 0xFF && data[i+1] == 0xC0) {
            dec->height = (data[i+3] << 8) | data[i+4];
            dec->width = (data[i+5] << 8) | data[i+6];
            dec->components = data[i+7];
            return 0;
        }
    }
    return -1;
}

static int jpegdec_decode(jpeg_decoder_t *dec, uint8_t *output, int stride, int format) {
    // IMPLEMENTACIÓN PLACEHOLDER - En simulación generamos patrón de test
    // En producción real, aquí iría el decoder JPEGDEC completo

    ESP_LOGW(TAG, "Usando decoder JPEG placeholder (patrón de test)");

    // Generar patrón de test basado en posición
    for (int y = 0; y < dec->height; y++) {
        uint16_t *line = (uint16_t *)(output + y * stride);
        for (int x = 0; x < dec->width; x++) {
            // Patrón: gradiente + tile identifier
            uint8_t r = (x * 255) / dec->width;
            uint8_t g = (y * 255) / dec->height;
            uint8_t b = 128;

            if (format == JPEGDEC_RGB565_LE || format == JPEGDEC_RGB565_BE) {
                uint16_t pixel = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
                line[x] = pixel;
            } else if (format == JPEGDEC_RGB888) {
                uint8_t *rgb = output + y * stride;
                rgb[x * 3 + 0] = r;
                rgb[x * 3 + 1] = g;
                rgb[x * 3 + 2] = b;
            }
        }
    }
    return 0;
}

static void jpegdec_close(jpeg_decoder_t *dec) {
    // Nada que limpiar en placeholder
    (void)dec;
}