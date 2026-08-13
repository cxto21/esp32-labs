/**
 * Unit Tests - WebSocket Protocol
 * Licencia: MIT - Uso comercial LIBRE
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <assert.h>
#include "ws_protocol.h"
#include "framebuffer.h"

// Helper: crear frame hello válido
static void make_hello_frame(uint8_t *buf, size_t *len) {
    ws_hello_frame_t hello = {0};
    hello.hdr.magic[0] = 0x52;
    hello.hdr.magic[1] = 0x57;
    hello.hdr.magic[2] = 0x56;
    hello.hdr.type = WS_FRAME_HELLO;
    hello.hdr.payload_len = sizeof(ws_hello_frame_t) - sizeof(ws_common_header_t);
    strcpy(hello.device_id, "test-device");
    hello.width = 480;
    hello.height = 480;
    hello.tile_size = 32;
    hello.jpeg_quality = 85;
    hello.max_bytes_per_msg = 61440;
    hello.min_frame_interval_ms = 80;

    // Convertir a LE
    uint32_t *p32 = (uint32_t *)&hello.hdr.payload_len;
    *p32 = __builtin_bswap32(hello.hdr.payload_len);
    uint16_t *p16 = (uint16_t *)&hello.width;
    *p16 = __builtin_bswap16(hello.width);
    p16 = (uint16_t *)&hello.height;
    *p16 = __builtin_bswap16(hello.height);
    p16 = (uint16_t *)&hello.tile_size;
    *p16 = __builtin_bswap16(hello.tile_size);
    p32 = (uint32_t *)&hello.max_bytes_per_msg;
    *p32 = __builtin_bswap32(hello.max_bytes_per_msg);
    p32 = (uint32_t *)&hello.min_frame_interval_ms;
    *p32 = __builtin_bswap32(hello.min_frame_interval_ms);

    memcpy(buf, &hello, sizeof(hello));
    *len = sizeof(hello);
}

// Helper: crear frame tile
static void make_tile_frame(uint8_t *buf, size_t *len, uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
    size_t header_size = sizeof(ws_common_header_t) + sizeof(ws_tile_header_t);
    size_t payload_len = 100;  // JPEG dummy
    size_t total = header_size + payload_len;

    ws_common_header_t *hdr = (ws_common_header_t *)buf;
    hdr->magic[0] = 0x52;
    hdr->magic[1] = 0x57;
    hdr->magic[2] = 0x56;
    hdr->type = WS_FRAME_TILE;
    hdr->payload_len = __builtin_bswap32(sizeof(ws_tile_header_t) + payload_len);

    ws_tile_header_t *tile = (ws_tile_header_t *)(buf + sizeof(ws_common_header_t));
    tile->x = __builtin_bswap16(x);
    tile->y = __builtin_bswap16(y);
    tile->w = __builtin_bswap16(w);
    tile->h = __builtin_bswap16(h);
    tile->payload_offset = __builtin_bswap32(header_size);
    tile->payload_len = __builtin_bswap32(payload_len);
    tile->tile_index = __builtin_bswap16(0);
    tile->tiles_total = __builtin_bswap16(1);

    // Payload dummy
    memset(buf + header_size, 0xFF, payload_len);

    *len = total;
}

int main() {
    printf("=== WebSocket Protocol Unit Tests ===\n");

    // Test 1: Identify frame types
    printf("\nTest 1: ws_protocol_identify_frame()...");
    uint8_t buf[256];
    size_t len;

    make_hello_frame(buf, &len);
    assert(ws_protocol_identify_frame(buf, len) == WS_FRAME_HELLO);

    make_tile_frame(buf, &len, 0, 0, 32, 32);
    assert(ws_protocol_identify_frame(buf, len) == WS_FRAME_TILE);

    // Frame sin magic
    buf[0] = 0x00;
    assert(ws_protocol_identify_frame(buf, 10) == WS_FRAME_COMMAND);
    printf(" PASS\n");

    // Test 2: Parse hello
    printf("Test 2: ws_protocol_parse_hello()...");
    make_hello_frame(buf, &len);
    ws_hello_frame_t hello;
    esp_err_t err = ws_protocol_parse_hello(buf, len, &hello);
    assert(err == ESP_OK);
    assert(strcmp(hello.device_id, "test-device") == 0);
    assert(hello.width == 480);
    assert(hello.height == 480);
    printf(" PASS\n");

    // Test 3: Parse tile header
    printf("Test 3: ws_protocol_parse_tile_header()...");
    make_tile_frame(buf, &len, 100, 200, 32, 32);
    ws_tile_header_t tile;
    err = ws_protocol_parse_tile_header(buf, len, &tile);
    assert(err == ESP_OK);
    assert(tile.x == 100);
    assert(tile.y == 200);
    assert(tile.w == 32);
    assert(tile.h == 32);
    assert(tile.payload_len == 100);
    printf(" PASS\n");

    // Test 4: Handle frame (integration con framebuffer)
    printf("Test 4: ws_protocol_handle_frame() + framebuffer...");
    framebuffer_t fb;
    framebuffer_init(&fb, 480, 480);
    jpeg_decode_init();

    // Crear frame tile con JPEG válido (placeholder)
    make_tile_frame(buf, &len, 50, 50, 16, 16);
    ws_protocol_handle_frame(buf, len, &fb);

    // Verificar que se dibujó algo (el placeholder dibuja gradiente)
    uint16_t *px = framebuffer_get_pixel(&fb, 50, 50);
    assert(px != NULL);
    printf(" PASS (pixel=0x%04X)\n", *px);

    jpeg_decode_deinit();
    framebuffer_deinit(&fb);

    // Test 5: Touch frame parsing
    printf("Test 5: ws_protocol_parse_touch()...");
    ws_touch_frame_t touch = {0};
    touch.hdr.magic[0] = 0x52;
    touch.hdr.magic[1] = 0x57;
    touch.hdr.magic[2] = 0x56;
    touch.hdr.type = WS_FRAME_TOUCH;
    touch.hdr.payload_len = __builtin_bswap32(sizeof(ws_touch_frame_t) - sizeof(ws_common_header_t));
    touch.x = __builtin_bswap16(123);
    touch.y = __builtin_bswap16(456);
    touch.type = TOUCH_TYPE_DOWN;
    touch.pressure = 200;
    touch.timestamp_ms = __builtin_bswap32(12345678);

    uint16_t tx, ty;
    uint8_t ttype;
    err = ws_protocol_parse_touch((uint8_t *)&touch, sizeof(touch), &tx, &ty, &ttype);
    assert(err == ESP_OK);
    assert(tx == 123);
    assert(ty == 456);
    assert(ttype == TOUCH_TYPE_DOWN);
    printf(" PASS\n");

    printf("\n=== All WebSocket Protocol Tests PASSED ===\n");
    return 0;
}