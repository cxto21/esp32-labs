/**
 * ST7789 Display Driver Implementation for Wokwi Simulation
 * Licencia: MIT - Uso comercial LIBRE
 */

#include "st7789.h"
#include "esp_log.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "string.h"
#include "inttypes.h"

static const char *TAG = "st7789";

static st7789_config_t s_config = {0};
static spi_device_handle_t s_spi = NULL;

// ─── Low-level SPI ───
static inline esp_err_t st7789_send_cmd(uint8_t cmd) {
    spi_transaction_t t = {
        .length = 8,
        .tx_buffer = &cmd,
        .user = (void *)0,  // DC=0 for command
    };
    return spi_device_polling_transmit(s_spi, &t);
}

static inline esp_err_t st7789_send_data(const uint8_t *data, size_t len) {
    spi_transaction_t t = {
        .length = len * 8,
        .tx_buffer = data,
        .user = (void *)1,  // DC=1 for data
    };
    return spi_device_polling_transmit(s_spi, &t);
}

static inline esp_err_t st7789_send_data16(const uint16_t *data, size_t count) {
    // Convert to big-endian for ST7789
    static uint8_t buf[512];
    size_t bytes = count * 2;
    if (bytes > sizeof(buf)) bytes = sizeof(buf);
    for (size_t i = 0; i < bytes / 2; i++) {
        buf[i * 2] = data[i] >> 8;
        buf[i * 2 + 1] = data[i] & 0xFF;
    }
    return st7789_send_data(buf, bytes);
}

// ─── GPIO control ───
static inline void st7789_set_dc(int level) {
    gpio_set_level(s_config.pin_dc, level);
}

static inline void st7789_set_rst(int level) {
    gpio_set_level(s_config.pin_rst, level);
}

static inline void st7789_set_blk(int level) {
    if (s_config.pin_blk >= 0) {
        gpio_set_level(s_config.pin_blk, level);
    }
}

// ─── Hardware reset ───
static void st7789_hard_reset(void) {
    st7789_set_rst(1);
    vTaskDelay(pdMS_TO_TICKS(10));
    st7789_set_rst(0);
    vTaskDelay(pdMS_TO_TICKS(10));
    st7789_set_rst(1);
    vTaskDelay(pdMS_TO_TICKS(120));
}

// ─── Initialization sequence ───
static const uint8_t init_cmds[] = {
    // Sleep out
    0, ST7789_SLPOUT, 0,
    // Wait 120ms
    0xFF, 120, 0,

    // Memory access control: RGB, normal orientation
    1, ST7789_MADCTL, ST7789_MADCTL_RGB, 0,

    // Pixel format: 16-bit RGB565
    1, ST7789_COLMOD, 0x55, 0,

    // Display on
    0, ST7789_DISPON, 0,
    0
};

// ─── Public API ───
esp_err_t st7789_init(const st7789_config_t *config) {
    if (!config || !config->fb) return ESP_ERR_INVALID_ARG;

    s_config = *config;

    // Configure GPIO
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << s_config.pin_dc) | (1ULL << s_config.pin_rst),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    if (s_config.pin_blk >= 0) {
        io_conf.pin_bit_mask |= (1ULL << s_config.pin_blk);
    }
    ESP_ERROR_CHECK(gpio_config(&io_conf));

    // Configure SPI
    spi_bus_config_t bus_cfg = {
        .mosi_io_num = -1,  // Will use default for SPI2
        .miso_io_num = -1,
        .sclk_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = s_config.width * s_config.height * 2,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(s_config.spi_host, &bus_cfg, SPI_DMA_CH_AUTO));

    spi_device_interface_config_t dev_cfg = {
        .command_bits = 0,
        .address_bits = 0,
        .dummy_bits = 0,
        .mode = 0,
        .duty_cycle_pos = 128,
        .cs_ena_pretrans = 0,
        .cs_ena_posttrans = 0,
        .clock_speed_hz = s_config.spi_freq,
        .spics_io_num = s_config.pin_cs,
        .flags = SPI_DEVICE_HALFDUPLEX,
        .queue_size = 7,
        .pre_cb = NULL,
        .post_cb = NULL,
    };
    ESP_ERROR_CHECK(spi_bus_add_device(s_config.spi_host, &dev_cfg, &s_spi));

    // Hardware reset
    st7789_hard_reset();

    // Send init sequence
    for (size_t i = 0; init_cmds[i] != 0 || init_cmds[i+1] != 0;) {
        uint8_t type = init_cmds[i++];
        uint8_t cmd = init_cmds[i++];
        if (type == 0) {
            // Command only
            ESP_ERROR_CHECK(st7789_send_cmd(cmd));
        } else if (type == 0xFF) {
            // Delay
            vTaskDelay(pdMS_TO_TICKS(cmd));
        } else {
            // Command + data
            uint8_t data = init_cmds[i++];
            ESP_ERROR_CHECK(st7789_send_cmd(cmd));
            ESP_ERROR_CHECK(st7789_send_data(&data, 1));
        }
    }

    // Enable backlight
    st7789_set_blk(1);
    vTaskDelay(pdMS_TO_TICKS(10));

    ESP_LOGI(TAG, "ST7789 initialized: %dx%d @ %" PRIu32 " Hz", s_config.width, s_config.height, s_config.spi_freq);
    return ESP_OK;
}

esp_err_t st7789_flush(void) {
    if (!s_config.fb || !s_config.fb->buffer) return ESP_ERR_INVALID_STATE;

    // Set column address
    uint8_t caset[4] = {
        (s_config.offset_x >> 8) & 0xFF, s_config.offset_x & 0xFF,
        ((s_config.offset_x + s_config.width - 1) >> 8) & 0xFF, (s_config.offset_x + s_config.width - 1) & 0xFF
    };
    ESP_ERROR_CHECK(st7789_send_cmd(ST7789_CASET));
    ESP_ERROR_CHECK(st7789_send_data(caset, 4));

    // Set row address
    uint8_t raset[4] = {
        (s_config.offset_y >> 8) & 0xFF, s_config.offset_y & 0xFF,
        ((s_config.offset_y + s_config.height - 1) >> 8) & 0xFF, (s_config.offset_y + s_config.height - 1) & 0xFF
    };
    ESP_ERROR_CHECK(st7789_send_cmd(ST7789_RASET));
    ESP_ERROR_CHECK(st7789_send_data(raset, 4));

    // Write memory
    ESP_ERROR_CHECK(st7789_send_cmd(ST7789_RAMWR));

    // Send framebuffer in chunks (SPI max transfer)
    size_t total_pixels = s_config.width * s_config.height;
    const uint16_t *src = (const uint16_t *)s_config.fb->buffer;
    size_t chunk_pixels = 2048;  // 4KB chunks
    size_t chunks = (total_pixels + chunk_pixels - 1) / chunk_pixels;

    for (size_t i = 0; i < chunks; i++) {
        size_t offset = i * chunk_pixels;
        size_t len = (offset + chunk_pixels < total_pixels) ? chunk_pixels : total_pixels - offset;
        ESP_ERROR_CHECK(st7789_send_data16(src + offset, len));
    }

    return ESP_OK;
}

esp_err_t st7789_draw_region(uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
    if (!s_config.fb || !s_config.fb->buffer) return ESP_ERR_INVALID_STATE;

    // Set column address
    uint8_t caset[4] = {
        ((s_config.offset_x + x) >> 8) & 0xFF, (s_config.offset_x + x) & 0xFF,
        ((s_config.offset_x + x + w - 1) >> 8) & 0xFF, (s_config.offset_x + x + w - 1) & 0xFF
    };
    ESP_ERROR_CHECK(st7789_send_cmd(ST7789_CASET));
    ESP_ERROR_CHECK(st7789_send_data(caset, 4));

    // Set row address
    uint8_t raset[4] = {
        ((s_config.offset_y + y) >> 8) & 0xFF, (s_config.offset_y + y) & 0xFF,
        ((s_config.offset_y + y + h - 1) >> 8) & 0xFF, (s_config.offset_y + y + h - 1) & 0xFF
    };
    ESP_ERROR_CHECK(st7789_send_cmd(ST7789_RASET));
    ESP_ERROR_CHECK(st7789_send_data(raset, 4));

    // Write memory
    ESP_ERROR_CHECK(st7789_send_cmd(ST7789_RAMWR));

    // Send region data
    const uint16_t *src = (const uint16_t *)s_config.fb->buffer;
    src += y * s_config.fb->width + x;

    for (uint16_t row = 0; row < h; row++) {
        ESP_ERROR_CHECK(st7789_send_data16(src, w));
        src += s_config.fb->width;
    }

    return ESP_OK;
}

esp_err_t st7789_set_backlight(uint8_t level) {
    // Simple on/off for now (could use PWM for real brightness)
    st7789_set_blk(level > 128 ? 1 : 0);
    return ESP_OK;
}

void st7789_deinit(void) {
    if (s_spi) {
        spi_bus_remove_device(s_spi);
        s_spi = NULL;
    }
    spi_bus_free(s_config.spi_host);
}