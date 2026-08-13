/**
 * WebSocket Protocol - Remote WebView Protocol Parsing
 * Licencia: MIT - Uso comercial LIBRE
 *
 * Protocolo RWV (basado en strange-v/RemoteWebViewClient):
 * - Frames binarios WebSocket
 * - Tipos: Tile, Full Frame, Command, ACK, Hello
 * - Headers con magic bytes + longitud + metadatos
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "framebuffer.h"

#ifdef __cplusplus
extern "C" {
#endif

// Tipos de frame RWV
typedef enum {
    WS_FRAME_HELLO       = 0x01,  // Cliente → Server: identificación
    WS_FRAME_TILE        = 0x02,  // Server → Cliente: tile JPEG
    WS_FRAME_FULL_FRAME  = 0x03,  // Server → Cliente: frame completo
    WS_FRAME_COMMAND     = 0x04,  // Bidireccional: comandos JSON
    WS_FRAME_TOUCH       = 0x05,  // Cliente → Server: evento touch
    WS_FRAME_ACK         = 0x06,  // Bidireccional: confirmación
    WS_FRAME_PING        = 0x07,  // Keep-alive
    WS_FRAME_PONG        = 0x08,
    WS_FRAME_CONFIG      = 0x09,  // Server → Cliente: config runtime
    WS_FRAME_NAVIGATE    = 0x0A,  // Cliente → Server: navegar URL
} ws_frame_type_t;

// Magic bytes para identificar frames RWV
#define RWV_MAGIC_0  0x52  // 'R'
#define RWV_Magic_1  0x57  // 'W'
#define RWV_Magic_2  0x56  // 'V'

// Header común (3 bytes magic + 1 byte type + 4 bytes length = 8 bytes)
typedef struct __attribute__((packed)) {
    uint8_t magic[3];
    uint8_t type;
    uint32_t payload_len;  // Little-endian
} ws_common_header_t;

// Hello frame (cliente → server)
typedef struct __attribute__((packed)) {
    ws_common_header_t hdr;
    char device_id[32];
    uint16_t width;
    uint16_t height;
    uint16_t tile_size;
    uint8_t jpeg_quality;
    uint32_t max_bytes_per_msg;
    uint32_t min_frame_interval_ms;
} ws_hello_frame_t;

// Tile header (después de common header)
typedef struct __attribute__((packed)) {
    uint16_t x;
    uint16_t y;
    uint16_t w;
    uint16_t h;
    uint32_t payload_offset;  // Offset desde inicio del frame WebSocket
    uint32_t payload_len;
    uint16_t tile_index;
    uint16_t tiles_total;
} ws_tile_header_t;

// Full frame header
typedef struct __attribute__((packed)) {
    uint32_t payload_offset;
    uint32_t payload_len;
    uint16_t tiles_count;
    uint32_t frame_number;
} ws_full_frame_header_t;

// Touch event
typedef enum {
    TOUCH_TYPE_DOWN = 0,
    TOUCH_TYPE_MOVE = 1,
    TOUCH_TYPE_UP   = 2,
} touch_type_t;

typedef struct __attribute__((packed)) {
    ws_common_header_t hdr;
    uint16_t x;
    uint16_t y;
    uint8_t type;  // touch_type_t
    uint8_t pressure;
    uint32_t timestamp_ms;
} ws_touch_frame_t;

// Identificar tipo de frame
ws_frame_type_t ws_protocol_identify_frame(const uint8_t *data, size_t len);

// Parsear hello frame
esp_err_t ws_protocol_parse_hello(const uint8_t *data, size_t len, ws_hello_frame_t *out);

// Parsear tile header
esp_err_t ws_protocol_parse_tile_header(const uint8_t *data, size_t len, ws_tile_header_t *out);

// Parsear full frame header
esp_err_t ws_protocol_parse_full_frame_header(const uint8_t *data, size_t len, ws_full_frame_header_t *out);

// Parsear touch frame
esp_err_t ws_protocol_parse_touch(const uint8_t *data, size_t len, uint16_t *x, uint16_t *y, uint8_t *type);

// Manejar frame completo (dispatcher)
void ws_protocol_handle_frame(uint8_t *data, size_t len, framebuffer_t *fb);

// Enviar hello
esp_err_t ws_protocol_send_hello(const char *device_id, uint16_t width, uint16_t height, uint16_t tile_size);

// Enviar touch event
esp_err_t ws_protocol_send_touch(uint16_t x, uint16_t y, touch_type_t type, uint8_t pressure);

// Enviar ACK
esp_err_t ws_protocol_send_ack(uint32_t frame_number);

// Enviar comando navigate
esp_err_t ws_protocol_send_navigate(const char *url);

#ifdef __cplusplus
}
#endif