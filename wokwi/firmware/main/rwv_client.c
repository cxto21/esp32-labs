/**
 * Remote WebView Client - Implementation
 * Licencia: MIT - Uso comercial LIBRE
 */

#include "rwv_client.h"
#include "ws_protocol.h"
#include "jpeg_decode.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static const char *TAG = "rwv_client";

static rwv_client_config_t s_config = {0};
static esp_websocket_client_handle_t s_ws_client = NULL;
static rwv_client_stats_t s_stats = {0};
static SemaphoreHandle_t s_stats_mutex = NULL;

esp_err_t rwv_client_init(const rwv_client_config_t *config) {
    if (!config) return ESP_ERR_INVALID_ARG;

    s_config = *config;
    s_stats_mutex = xSemaphoreCreateMutex();
    if (!s_stats_mutex) return ESP_ERR_NO_MEM;

    ESP_LOGI(TAG, "Cliente RWV inicializado: %s:%u", config->server_uri, config->width);
    return ESP_OK;
}

void rwv_client_set_websocket(esp_websocket_client_handle_t client) {
    s_ws_client = client;
}

void rwv_client_process_frame(uint8_t *data, size_t len, framebuffer_t *fb) {
    if (!data || len == 0 || !fb) return;

    uint64_t start = esp_timer_get_time();

    // Parsear frame WebSocket (protocolo RWV)
    ws_frame_type_t frame_type = ws_protocol_identify_frame(data, len);

    switch (frame_type) {
        case WS_FRAME_TILE: {
            // Tile JPEG individual
            ws_tile_header_t header;
            if (ws_protocol_parse_tile_header(data, len, &header) == ESP_OK) {
                // Decodificar JPEG
                jpeg_decode_result_t result;
                esp_err_t err = jpeg_decode_to_rgb565(data + header.payload_offset,
                                                        header.payload_len,
                                                        fb,
                                                        header.x, header.y,
                                                        header.w, header.h,
                                                        &result);
                if (err == ESP_OK) {
                    xSemaphoreTake(s_stats_mutex, portMAX_DELAY);
                    s_stats.tiles_received++;
                    s_stats.bytes_received += header.payload_len;
                    s_stats.avg_decode_time_us = (s_stats.avg_decode_time_us + result.decode_time_us) / 2;
                    xSemaphoreGive(s_stats_mutex);
                } else {
                    xSemaphoreTake(s_stats_mutex, portMAX_DELAY);
                    s_stats.decode_errors++;
                    xSemaphoreGive(s_stats_mutex);
                    ESP_LOGE(TAG, "Error decodificando tile: %s", esp_err_to_name(err));
                }
            }
            break;
        }
        case WS_FRAME_FULL_FRAME: {
            // Frame completo (múltiples tiles o frame único)
            ws_full_frame_header_t header;
            if (ws_protocol_parse_full_frame_header(data, len, &header) == ESP_OK) {
                // Frame completo puede ser un solo JPEG grande
                jpeg_decode_result_t result;
                esp_err_t err = jpeg_decode_to_rgb565(data + header.payload_offset,
                                                        header.payload_len,
                                                        fb,
                                                        0, 0,
                                                        fb->width, fb->height,
                                                        &result);
                if (err == ESP_OK) {
                    xSemaphoreTake(s_stats_mutex, portMAX_DELAY);
                    s_stats.frames_received++;
                    s_stats.bytes_received += header.payload_len;
                    s_stats.avg_decode_time_us = (s_stats.avg_decode_time_us + result.decode_time_us) / 2;
                    s_stats.last_frame_time_us = esp_timer_get_time();
                    xSemaphoreGive(s_stats_mutex);
                } else {
                    xSemaphoreTake(s_stats_mutex, portMAX_DELAY);
                    s_stats.decode_errors++;
                    xSemaphoreGive(s_stats_mutex);
                }
            }
            break;
        }
        case WS_FRAME_COMMAND: {
            // Comando del servidor (nav, config, etc.)
            ESP_LOGD(TAG, "Comando recibido: %.*s", (int)len, (char *)data);
            break;
        }
        case WS_FRAME_ACK: {
            // ACK de frame enviado
            break;
        }
        default:
            ESP_LOGW(TAG, "Tipo de frame desconocido: %d", frame_type);
            break;
    }
}

esp_err_t rwv_client_send_command(const char *cmd, const char *params) {
    if (!s_ws_client || !cmd) return ESP_ERR_INVALID_STATE;

    char buffer[512];
    int len = snprintf(buffer, sizeof(buffer), "{\"cmd\":\"%s\"", cmd);
    if (params) {
        len += snprintf(buffer + len, sizeof(buffer) - len, ",\"params\":%s", params);
    }
    len += snprintf(buffer + len, sizeof(buffer) - len, "}");

    return esp_websocket_client_send_text(s_ws_client, buffer, len, portMAX_DELAY);
}

void rwv_client_print_stats(void) {
    xSemaphoreTake(s_stats_mutex, portMAX_DELAY);
    ESP_LOGI(TAG, "=== RWV Client Stats ===");
    ESP_LOGI(TAG, "  Frames recibidos: %" PRIu32, s_stats.frames_received);
    ESP_LOGI(TAG, "  Tiles recibidos: %" PRIu32, s_stats.tiles_received);
    ESP_LOGI(TAG, "  Bytes recibidos: %" PRIu32, s_stats.bytes_received);
    ESP_LOGI(TAG, "  Errores decode: %" PRIu32, s_stats.decode_errors);
    ESP_LOGI(TAG, "  Errores WS: %" PRIu32, s_stats.ws_errors);
    ESP_LOGI(TAG, "  Avg decode time: %" PRIu32 " us", s_stats.avg_decode_time_us);
    xSemaphoreGive(s_stats_mutex);
}

const rwv_client_stats_t *rwv_client_get_stats(void) {
    return &s_stats;
}

void rwv_client_deinit(void) {
    if (s_stats_mutex) {
        vSemaphoreDelete(s_stats_mutex);
        s_stats_mutex = NULL;
    }
    s_ws_client = NULL;
}