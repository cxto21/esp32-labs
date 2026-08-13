/**
 * Touch Mock Implementation
 * Licencia: MIT - Uso comercial LIBRE
 */

#include "touch_mock.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "string.h"

static const char *TAG = "touch_mock";

static touch_mock_config_t s_config = {
    .pattern = TOUCH_PATTERN_RANDOM,
    .screen_w = 480,
    .screen_h = 480,
    .interval_ms = 2000,
    .custom_cb = NULL,
    .custom_data = NULL,
};

static uint32_t s_grid_index = 0;
static uint32_t s_swipe_step = 0;
static uint16_t s_swipe_x1 = 0, s_swipe_y1 = 0, s_swipe_x2 = 0, s_swipe_y2 = 0;
static uint8_t s_swipe_steps = 0;

esp_err_t touch_mock_init(void) {
    return touch_mock_init_config(NULL);
}

esp_err_t touch_mock_init_config(const touch_mock_config_t *config) {
    if (config) {
        s_config = *config;
    } else {
        s_config.pattern = TOUCH_PATTERN_RANDOM;
        s_config.screen_w = 480;
        s_config.screen_h = 480;
        s_config.interval_ms = 2000;
        s_config.custom_cb = NULL;
        s_config.custom_data = NULL;
    }

    s_grid_index = 0;
    s_swipe_step = 0;

    ESP_LOGI(TAG, "Touch mock inicializado: pattern=%d, screen=%dx%d, interval=%" PRIu32 "ms",
             s_config.pattern, s_config.screen_w, s_config.screen_h, s_config.interval_ms);
    return ESP_OK;
}

touch_event_t touch_mock_generate_event(void) {
    touch_event_t evt = {0};
    evt.timestamp_ms = (uint32_t)(esp_timer_get_time() / 1000);
    evt.pressure = 128 + (esp_random() % 128);  // 128-255

    switch (s_config.pattern) {
        case TOUCH_PATTERN_RANDOM: {
            evt.x = esp_random() % s_config.screen_w;
            evt.y = esp_random() % s_config.screen_h;
            evt.type = (touch_type_t)(esp_random() % 3);
            break;
        }
        case TOUCH_PATTERN_TAP_CENTER: {
            evt.x = s_config.screen_w / 2;
            evt.y = s_config.screen_h / 2;
            evt.type = TOUCH_TYPE_DOWN;
            break;
        }
        case TOUCH_PATTERN_GRID: {
            // Grid 3x3: 9 posiciones
            static const uint16_t grid_x[9] = {80, 240, 400, 80, 240, 400, 80, 240, 400};
            static const uint16_t grid_y[9] = {80, 80, 80, 240, 240, 240, 400, 400, 400};

            uint32_t idx = s_grid_index % 9;
            evt.x = grid_x[idx];
            evt.y = grid_y[idx];
            evt.type = (s_grid_index % 3 == 0) ? TOUCH_TYPE_DOWN : TOUCH_TYPE_UP;
            s_grid_index++;
            break;
        }
        case TOUCH_PATTERN_SWIPE_H: {
            if (s_swipe_step == 0) {
                // Iniciar nuevo swipe
                s_swipe_x1 = 50;
                s_swipe_y1 = s_config.screen_h / 2 + (esp_random() % 100) - 50;
                s_swipe_x2 = s_config.screen_w - 50;
                s_swipe_y2 = s_swipe_y1;
                s_swipe_steps = 10;
            }

            float t = (float)s_swipe_step / (float)s_swipe_steps;
            evt.x = s_swipe_x1 + (uint16_t)(t * (s_swipe_x2 - s_swipe_x1));
            evt.y = s_swipe_y1;
            evt.type = (s_swipe_step == 0) ? TOUCH_TYPE_DOWN :
                       (s_swipe_step == s_swipe_steps - 1) ? TOUCH_TYPE_UP : TOUCH_TYPE_MOVE;

            s_swipe_step++;
            if (s_swipe_step >= s_swipe_steps) s_swipe_step = 0;
            break;
        }
        case TOUCH_PATTERN_SWIPE_V: {
            if (s_swipe_step == 0) {
                s_swipe_x1 = s_config.screen_w / 2 + (esp_random() % 100) - 50;
                s_swipe_y1 = 50;
                s_swipe_x2 = s_swipe_x1;
                s_swipe_y2 = s_config.screen_h - 50;
                s_swipe_steps = 10;
            }

            float t = (float)s_swipe_step / (float)s_swipe_steps;
            evt.x = s_swipe_x1;
            evt.y = s_swipe_y1 + (uint16_t)(t * (s_swipe_y2 - s_swipe_y1));
            evt.type = (s_swipe_step == 0) ? TOUCH_TYPE_DOWN :
                       (s_swipe_step == s_swipe_steps - 1) ? TOUCH_TYPE_UP : TOUCH_TYPE_MOVE;

            s_swipe_step++;
            if (s_swipe_step >= s_swipe_steps) s_swipe_step = 0;
            break;
        }
        case TOUCH_PATTERN_CUSTOM: {
            if (s_config.custom_cb) {
                s_config.custom_cb(&evt, s_config.custom_data);
            } else {
                // Fallback a random
                evt.x = esp_random() % s_config.screen_w;
                evt.y = esp_random() % s_config.screen_h;
                evt.type = TOUCH_TYPE_DOWN;
            }
            break;
        }
        default:
            evt.x = esp_random() % s_config.screen_w;
            evt.y = esp_random() % s_config.screen_h;
            evt.type = TOUCH_TYPE_DOWN;
            break;
    }

    // Clamping por seguridad
    if (evt.x >= s_config.screen_w) evt.x = s_config.screen_w - 1;
    if (evt.y >= s_config.screen_h) evt.y = s_config.screen_h - 1;

    ESP_LOGD(TAG, "Touch event: x=%d y=%d type=%d pressure=%d", evt.x, evt.y, evt.type, evt.pressure);
    return evt;
}

touch_event_t touch_mock_generate_tap(uint16_t x, uint16_t y) {
    touch_event_t evt = {0};
    evt.x = x;
    evt.y = y;
    evt.type = TOUCH_TYPE_DOWN;
    evt.pressure = 200;
    evt.timestamp_ms = (uint32_t)(esp_timer_get_time() / 1000);
    return evt;
}

touch_event_t touch_mock_generate_swipe(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint8_t steps) {
    touch_event_t evt = {0};
    float t = (float)s_swipe_step / (float)steps;
    evt.x = x1 + (uint16_t)(t * (x2 - x1));
    evt.y = y1 + (uint16_t)(t * (y2 - y1));
    evt.type = (s_swipe_step == 0) ? TOUCH_TYPE_DOWN :
               (s_swipe_step == steps - 1) ? TOUCH_TYPE_UP : TOUCH_TYPE_MOVE;
    evt.pressure = 180;
    evt.timestamp_ms = (uint32_t)(esp_timer_get_time() / 1000);
    s_swipe_step++;
    return evt;
}

void touch_mock_set_pattern(touch_pattern_t pattern) {
    s_config.pattern = pattern;
    s_grid_index = 0;
    s_swipe_step = 0;
    ESP_LOGI(TAG, "Touch pattern cambiado a: %d", pattern);
}

touch_pattern_t touch_mock_get_pattern(void) {
    return s_config.pattern;
}

void touch_mock_deinit(void) {
    memset(&s_config, 0, sizeof(s_config));
}