/**
 * ST7789 Display Driver for Wokwi Simulation
 * Licencia: MIT - Uso comercial LIBRE
 *
 * En Wokwi: Usa el display wokwi-st7789 conectado via SPI
 * En hardware real: Reemplazar por driver ST7701S RGB
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "framebuffer.h"

#ifdef __cplusplus
extern "C" {
#endif

// ST7789 Commands
#define ST7789_NOP        0x00
#define ST7789_SWRESET    0x01
#define ST7789_RDDID      0x04
#define ST7789_RDDST      0x09
#define ST7789_SLPIN      0x10
#define ST7789_SLPOUT     0x11
#define ST7789_PTLON      0x12
#define ST7789_NORON      0x13
#define ST7789_INVOFF     0x20
#define ST7789_INVON      0x21
#define ST7789_GAMSET     0x26
#define ST7789_DISPOFF    0x28
#define ST7789_DISPON     0x29
#define ST7789_CASET      0x2A
#define ST7789_RASET      0x2B
#define ST7789_RAMWR      0x2C
#define ST7789_RAMRD      0x2E
#define ST7789_PTLAR      0x30
#define ST7789_TEOFF      0x34
#define ST7789_TEON       0x35
#define ST7789_MADCTL     0x36
#define ST7789_COLMOD     0x3A
#define ST7789_RAMWRC     0x3C
#define ST7789_RAMRDC     0x3E

// MADCTL bits
#define ST7789_MADCTL_MY  0x80  // Row address order
#define ST7789_MADCTL_MX  0x40  // Column address order
#define ST7789_MADCTL_MV  0x20  // Row/Column exchange
#define ST7789_MADCTL_ML  0x10  // Vertical refresh order
#define ST7789_MADCTL_RGB 0x00  // RGB order
#define ST7789_MADCTL_BGR 0x08  // BGR order
#define ST7789_MADCTL_MH  0x04  // Horizontal refresh order

typedef struct {
    // SPI config
    int spi_host;       // SPI2_HOST or SPI3_HOST
    int pin_cs;
    int pin_dc;
    int pin_rst;
    int pin_blk;
    int width;
    int height;
    int offset_x;
    int offset_y;
    bool bgr;
    bool invert;
    uint32_t spi_freq;
    // Framebuffer reference
    framebuffer_t *fb;
} st7789_config_t;

// Inicializar display ST7789
esp_err_t st7789_init(const st7789_config_t *config);

// Enviar framebuffer completo al display (flush)
esp_err_t st7789_flush(void);

// Enviar región parcial (para tiles)
esp_err_t st7789_draw_region(uint16_t x, uint16_t y, uint16_t w, uint16_t h);

// Control backlight
esp_err_t st7789_set_backlight(uint8_t level);  // 0-255

// Deinicializar
void st7789_deinit(void);

#ifdef __cplusplus
}
#endif