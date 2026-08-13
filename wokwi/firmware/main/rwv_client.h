/**
 * Remote WebView Client - Header
 * Licencia: MIT - Uso comercial LIBRE
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_websocket_client.h"
#include "framebuffer.h"

#ifdef __cplusplus
extern "C" {
#endif

// Configuración del cliente
typedef struct {
    const char *server_uri;
    const char *device_id;
    uint16_t width;
    uint16_t height;
    uint16_t tile_size;
    uint8_t jpeg_quality;
    uint32_t max_bytes_per_msg;
    uint32_t min_frame_interval_ms;
} rwv_client_config_t;

// Estadísticas del cliente
typedef struct {
    uint32_t frames_received;
    uint32_t tiles_received;
    uint32_t bytes_received;
    uint32_t decode_errors;
    uint32_t ws_errors;
    uint64_t last_frame_time_us;
    uint32_t avg_decode_time_us;
} rwv_client_stats_t;

// Inicializar cliente con configuración
esp_err_t rwv_client_init(const rwv_client_config_t *config);

// Establecer handle WebSocket (llamado desde main tras conexión)
void rwv_client_set_websocket(esp_websocket_client_handle_t client);

// Procesar frame WebSocket recibido
void rwv_client_process_frame(uint8_t *data, size_t len, framebuffer_t *fb);

// Enviar comando al servidor
esp_err_t rwv_client_send_command(const char *cmd, const char *params);

// Imprimir estadísticas
void rwv_client_print_stats(void);

// Obtener estadísticas
const rwv_client_stats_t *rwv_client_get_stats(void);

// Deinicializar
void rwv_client_deinit(void);

#ifdef __cplusplus
}
#endif