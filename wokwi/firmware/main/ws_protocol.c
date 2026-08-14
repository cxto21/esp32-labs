/**
 * WebSocket Protocol Implementation
 * Licencia: MIT - Uso comercial LIBRE
 */

#include "ws_protocol.h"
#include "rwv_client.h"
#include "esp_log.h"
#include "esp_websocket_client.h"
#include "esp_timer.h"
#include "string.h"
#include "stdlib.h"
#include "cJSON.h"

static const char *TAG = "ws_protocol";

static esp_websocket_client_handle_t s_ws_client = NULL;

// Magic bytes
static const uint8_t RWV_MAGIC[3] = {0x52, 0x57, 0x56};  // 'R', 'W', 'V'

// ─── Helpers ───
static inline uint32_t read_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline uint16_t read_le16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static inline void write_le32(uint8_t *p, uint32_t v) {
    p[0] = v & 0xFF;
    p[1] = (v >> 8) & 0xFF;
    p[2] = (v >> 16) & 0xFF;
    p[3] = (v >> 24) & 0xFF;
}

static inline void write_le16(uint8_t *p, uint16_t v) {
    p[0] = v & 0xFF;
    p[1] = (v >> 8) & 0xFF;
}

static bool check_magic(const uint8_t *data) {
    return data[0] == RWV_MAGIC[0] && data[1] == RWV_MAGIC[1] && data[2] == RWV_MAGIC[2];
}

// ─── Identificar frame ───
ws_frame_type_t ws_protocol_identify_frame(const uint8_t *data, size_t len) {
    if (len < sizeof(ws_common_header_t)) return WS_FRAME_COMMAND;
    if (!check_magic(data)) return WS_FRAME_COMMAND;
    return (ws_frame_type_t)data[3];
}

// ─── Parsear hello ───
esp_err_t ws_protocol_parse_hello(const uint8_t *data, size_t len, ws_hello_frame_t *out) {
    if (len < sizeof(ws_hello_frame_t)) return ESP_ERR_INVALID_SIZE;
    if (!check_magic(data) || data[3] != WS_FRAME_HELLO) return ESP_ERR_INVALID_ARG;

    memcpy(out, data, sizeof(ws_hello_frame_t));
    out->hdr.payload_len = read_le32(out->hdr.payload_len);  // ya está en LE
    out->width = read_le16(&out->width);
    out->height = read_le16(&out->height);
    out->tile_size = read_le16(&out->tile_size);
    out->max_bytes_per_msg = read_le32((uint8_t *)&out->max_bytes_per_msg);
    out->min_frame_interval_ms = read_le32((uint8_t *)&out->min_frame_interval_ms);
    return ESP_OK;
}

// ─── Parsear tile header ───
esp_err_t ws_protocol_parse_tile_header(const uint8_t *data, size_t len, ws_tile_header_t *out) {
    if (len < sizeof(ws_common_header_t) + sizeof(ws_tile_header_t)) return ESP_ERR_INVALID_SIZE;
    if (!check_magic(data) || data[3] != WS_FRAME_TILE) return ESP_ERR_INVALID_ARG;

    const uint8_t *tile_data = data + sizeof(ws_common_header_t);
    out->x = read_le16(tile_data);
    out->y = read_le16(tile_data + 2);
    out->w = read_le16(tile_data + 4);
    out->h = read_le16(tile_data + 6);
    out->payload_offset = read_le32(tile_data + 8);
    out->payload_len = read_le32(tile_data + 12);
    out->tile_index = read_le16(tile_data + 16);
    out->tiles_total = read_le16(tile_data + 18);
    return ESP_OK;
}

// ─── Parsear full frame header ───
esp_err_t ws_protocol_parse_full_frame_header(const uint8_t *data, size_t len, ws_full_frame_header_t *out) {
    if (len < sizeof(ws_common_header_t) + sizeof(ws_full_frame_header_t)) return ESP_ERR_INVALID_SIZE;
    if (!check_magic(data) || data[3] != WS_FRAME_FULL_FRAME) return ESP_ERR_INVALID_ARG;

    const uint8_t *ff_data = data + sizeof(ws_common_header_t);
    out->payload_offset = read_le32(ff_data);
    out->payload_len = read_le32(ff_data + 4);
    out->tiles_count = read_le16(ff_data + 8);
    out->frame_number = read_le32(ff_data + 10);
    return ESP_OK;
}

// ─── Parsear touch ───
esp_err_t ws_protocol_parse_touch(const uint8_t *data, size_t len, uint16_t *x, uint16_t *y, uint8_t *type) {
    if (len < sizeof(ws_touch_frame_t)) return ESP_ERR_INVALID_SIZE;
    if (!check_magic(data) || data[3] != WS_FRAME_TOUCH) return ESP_ERR_INVALID_ARG;

    const ws_touch_frame_t *touch = (const ws_touch_frame_t *)data;
    if (x) *x = read_le16(&touch->x);
    if (y) *y = read_le16(&touch->y);
    if (type) *type = touch->type;
    return ESP_OK;
}

// ─── Handler principal ───
void ws_protocol_handle_frame(uint8_t *data, size_t len, framebuffer_t *fb) {
    if (!data || len == 0) return;

    ws_frame_type_t type = ws_protocol_identify_frame(data, len);

    switch (type) {
        case WS_FRAME_TILE: {
            ws_tile_header_t tile;
            if (ws_protocol_parse_tile_header(data, len, &tile) == ESP_OK) {
                // El payload JPEG empieza en tile.payload_offset desde inicio del frame
                // Pero data ya apunta al inicio del frame WebSocket
                const uint8_t *jpeg_data = data + tile.payload_offset;
                // Delegar a rwv_client para decode + draw
                rwv_client_process_frame((uint8_t *)jpeg_data, tile.payload_len, fb);
            }
            break;
        }
        case WS_FRAME_FULL_FRAME: {
            ws_full_frame_header_t ff;
            if (ws_protocol_parse_full_frame_header(data, len, &ff) == ESP_OK) {
                const uint8_t *jpeg_data = data + ff.payload_offset;
                rwv_client_process_frame((uint8_t *)jpeg_data, ff.payload_len, fb);
            }
            break;
        }
        case WS_FRAME_COMMAND: {
            // Comando JSON del servidor
            cJSON *json = cJSON_ParseWithLength((const char *)data + sizeof(ws_common_header_t),
                                                 len - sizeof(ws_common_header_t));
            if (json) {
                cJSON *cmd = cJSON_GetObjectItem(json, "cmd");
                if (cmd && cmd->valuestring) {
                    ESP_LOGI(TAG, "Comando recibido: %s", cmd->valuestring);
                    // Manejar comandos: "navigate", "config", "reload", etc.
                }
                cJSON_Delete(json);
            }
            break;
        }
        case WS_FRAME_CONFIG: {
            // Configuración runtime del servidor
            ESP_LOGD(TAG, "Config update recibido");
            break;
        }
        case WS_FRAME_ACK: {
            ESP_LOGD(TAG, "ACK recibido");
            break;
        }
        default:
            ESP_LOGW(TAG, "Frame tipo no manejado: 0x%02X", type);
            break;
    }
}

// ─── Enviar hello ───
esp_err_t ws_protocol_send_hello(const char *device_id, uint16_t width, uint16_t height, uint16_t tile_size) {
    if (!s_ws_client) return ESP_ERR_INVALID_STATE;

    ws_hello_frame_t hello = {0};
    hello.hdr.magic[0] = RWV_MAGIC[0];
    hello.hdr.magic[1] = RWV_MAGIC[1];
    hello.hdr.magic[2] = RWV_MAGIC[2];
    hello.hdr.type = WS_FRAME_HELLO;
    hello.hdr.payload_len = sizeof(ws_hello_frame_t) - sizeof(ws_common_header_t);

    strncpy(hello.device_id, device_id ? device_id : "esp32-sim", sizeof(hello.device_id) - 1);
    hello.width = width;
    hello.height = height;
    hello.tile_size = tile_size;
    hello.jpeg_quality = 85;
    hello.max_bytes_per_msg = 61440;
    hello.min_frame_interval_ms = 80;

    // Convertir a little-endian para transmisión
    write_le32((uint8_t *)&hello.hdr.payload_len, hello.hdr.payload_len);
    write_le16((uint8_t *)&hello.width, hello.width);
    write_le16((uint8_t *)&hello.height, hello.height);
    write_le16((uint8_t *)&hello.tile_size, hello.tile_size);
    write_le32((uint8_t *)&hello.max_bytes_per_msg, hello.max_bytes_per_msg);
    write_le32((uint8_t *)&hello.min_frame_interval_ms, hello.min_frame_interval_ms);

    return esp_websocket_client_send_bin(s_ws_client, (const char *)&hello, sizeof(hello), portMAX_DELAY);
}

// ─── Enviar touch event ───
esp_err_t ws_protocol_send_touch(uint16_t x, uint16_t y, touch_type_t type, uint8_t pressure) {
    if (!s_ws_client) return ESP_ERR_INVALID_STATE;

    ws_touch_frame_t touch = {0};
    touch.hdr.magic[0] = RWV_MAGIC[0];
    touch.hdr.magic[1] = RWV_MAGIC[1];
    touch.hdr.magic[2] = RWV_MAGIC[2];
    touch.hdr.type = WS_FRAME_TOUCH;
    touch.hdr.payload_len = sizeof(ws_touch_frame_t) - sizeof(ws_common_header_t);

    write_le16((uint8_t *)&touch.x, x);
    write_le16((uint8_t *)&touch.y, y);
    touch.type = type;
    touch.pressure = pressure;
    touch.timestamp_ms = (uint32_t)(esp_timer_get_time() / 1000);

    write_le32((uint8_t *)&touch.hdr.payload_len, touch.hdr.payload_len);

    return esp_websocket_client_send_bin(s_ws_client, (const char *)&touch, sizeof(touch), portMAX_DELAY);
}

// Wrapper para touch_event_t de touch_mock
esp_err_t ws_protocol_send_touch_event(const touch_event_t *evt) {
    return ws_protocol_send_touch(evt->x, evt->y, evt->type, evt->pressure);
}

// ─── Enviar ACK ───
esp_err_t ws_protocol_send_ack(uint32_t frame_number) {
    if (!s_ws_client) return ESP_ERR_INVALID_STATE;

    uint8_t ack[12] = {0};
    ack[0] = RWV_MAGIC[0];
    ack[1] = RWV_MAGIC[1];
    ack[2] = RWV_MAGIC[2];
    ack[3] = WS_FRAME_ACK;
    write_le32(ack + 4, sizeof(uint32_t));  // payload_len
    write_le32(ack + 8, frame_number);

    return esp_websocket_client_send_bin(s_ws_client, (const char *)ack, sizeof(ack), portMAX_DELAY);
}

// ─── Enviar navigate ───
esp_err_t ws_protocol_send_navigate(const char *url) {
    if (!s_ws_client || !url) return ESP_ERR_INVALID_ARG;

    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "cmd", "navigate");
    cJSON_AddStringToObject(json, "url", url);

    char *json_str = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);

    if (!json_str) return ESP_ERR_NO_MEM;

    // Wrap en frame COMMAND
    size_t payload_len = strlen(json_str);
    size_t frame_len = sizeof(ws_common_header_t) + payload_len;
    uint8_t *frame = malloc(frame_len);
    if (!frame) {
        free(json_str);
        return ESP_ERR_NO_MEM;
    }

    frame[0] = RWV_MAGIC[0];
    frame[1] = RWV_MAGIC[1];
    frame[2] = RWV_MAGIC[2];
    frame[3] = WS_FRAME_COMMAND;
    write_le32(frame + 4, payload_len);
    memcpy(frame + sizeof(ws_common_header_t), json_str, payload_len);

    free(json_str);

    esp_err_t err = esp_websocket_client_send_bin(s_ws_client, (const char *)frame, frame_len, portMAX_DELAY);
    free(frame);
    return err;
}

// Setter para handle WebSocket (llamado desde rwv_client)
void ws_protocol_set_client(esp_websocket_client_handle_t client) {
    s_ws_client = client;
}