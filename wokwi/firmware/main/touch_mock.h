/**
 * Touch Mock - Generador de eventos touch sintéticos
 * Licencia: MIT - Uso comercial LIBRE
 *
 * En hardware real: GT911 I2C touch controller
 * En simulación: Genera coordenadas aleatorias/patrones para testing
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    TOUCH_TYPE_DOWN = 0,
    TOUCH_TYPE_MOVE = 1,
    TOUCH_TYPE_UP   = 2,
} touch_type_t;

typedef struct {
    uint16_t x;
    uint16_t y;
    touch_type_t type;
    uint8_t pressure;  // 0-255
    uint32_t timestamp_ms;
} touch_event_t;

// Patrones de touch sintético
typedef enum {
    TOUCH_PATTERN_RANDOM      = 0,  // Coordenadas aleatorias
    TOUCH_PATTERN_SWIPE_H     = 1,  // Swipe horizontal
    TOUCH_PATTERN_SWIPE_V     = 2,  // Swipe vertical
    TOUCH_PATTERN_TAP_CENTER  = 3,  // Tap en centro
    TOUCH_PATTERN_GRID        = 4,  // Recorrido grid 3x3
    TOUCH_PATTERN_CUSTOM      = 5,  // Callback personalizado
} touch_pattern_t;

typedef void (*touch_custom_cb_t)(touch_event_t *evt, void *user_data);

// Configuración touch mock
typedef struct {
    touch_pattern_t pattern;
    uint16_t screen_w;
    uint16_t screen_h;
    uint32_t interval_ms;
    touch_custom_cb_t custom_cb;
    void *custom_data;
} touch_mock_config_t;

// Inicializar touch mock
esp_err_t touch_mock_init(void);

// Inicializar con configuración
esp_err_t touch_mock_init_config(const touch_mock_config_t *config);

// Generar siguiente evento touch
touch_event_t touch_mock_generate_event(void);

// Generar evento específico
touch_event_t touch_mock_generate_tap(uint16_t x, uint16_t y);
touch_event_t touch_mock_generate_swipe(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint8_t steps);

// Establecer patrón
void touch_mock_set_pattern(touch_pattern_t pattern);

// Obtener patrón actual
touch_pattern_t touch_mock_get_pattern(void);

// Deinicializar
void touch_mock_deinit(void);

#ifdef __cplusplus
}
#endif