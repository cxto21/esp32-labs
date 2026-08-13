/**
 * Unit Tests - Framebuffer
 * Licencia: MIT - Uso comercial LIBRE
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <assert.h>
#include "framebuffer.h"

int main() {
    printf("=== Framebuffer Unit Tests ===\n");

    // Test 1: Init en DRAM
    printf("\nTest 1: framebuffer_init(480, 480)...");
    framebuffer_t fb;
    esp_err_t err = framebuffer_init(&fb, 480, 480);
    assert(err == ESP_OK);
    assert(fb.width == 480);
    assert(fb.height == 480);
    assert(fb.stride == 960);
    assert(fb.buffer != NULL);
    printf(" PASS (memoria: %s)\n", fb.in_psram ? "PSRAM" : "DRAM");

    // Test 2: Clear
    printf("Test 2: framebuffer_clear(0xFFFF - blanco)...");
    framebuffer_clear(&fb, 0xFFFF);
    uint16_t *p = (uint16_t *)fb.buffer;
    for (int i = 0; i < 10; i++) assert(p[i] == 0xFFFF);
    printf(" PASS\n");

    // Test 3: Draw tile
    printf("Test 3: framebuffer_draw_tile(10, 20, 32, 32)...");
    uint16_t tile[32 * 32];
    for (int i = 0; i < 32 * 32; i++) tile[i] = 0xF800;  // Rojo
    err = framebuffer_draw_tile(&fb, 10, 20, 32, 32, tile, 32);
    assert(err == ESP_OK);

    // Verificar esquina del tile
    uint16_t *px = framebuffer_get_pixel(&fb, 10, 20);
    assert(px != NULL && *px == 0xF800);
    px = framebuffer_get_pixel(&fb, 41, 51);  // 10+31, 20+31
    assert(px != NULL && *px == 0xF800);
    // Fuera del tile
    px = framebuffer_get_pixel(&fb, 9, 20);
    assert(px != NULL && *px == 0xFFFF);
    printf(" PASS\n");

    // Test 4: Bounds checking
    printf("Test 4: Bounds checking (tile fuera de límites)...");
    err = framebuffer_draw_tile(&fb, 460, 460, 32, 32, tile, 32);
    assert(err == ESP_ERR_INVALID_SIZE);
    printf(" PASS\n");

    // Test 5: Stats
    printf("Test 5: framebuffer_print_stats()...");
    framebuffer_print_stats(&fb);
    assert(fb.tiles_drawn == 1);
    assert(fb.partial_updates == 1);
    printf(" PASS\n");

    // Test 6: PPM save
    printf("Test 6: framebuffer_save_ppm()...");
    err = framebuffer_save_ppm(&fb, "/tmp/test_framebuffer.ppm");
    assert(err == ESP_OK);
    // Verificar archivo
    FILE *f = fopen("/tmp/test_framebuffer.ppm", "rb");
    assert(f != NULL);
    char header[64];
    fgets(header, sizeof(header), f);
    assert(strncmp(header, "P6", 2) == 0);
    fclose(f);
    remove("/tmp/test_framebuffer.ppm");
    printf(" PASS\n");

    // Test 7: RGB565 to RGB888 conversion
    printf("Test 7: framebuffer_rgb565_to_rgb888()...");
    uint16_t src[4] = {0xFFFF, 0xF800, 0x07E0, 0x001F};  // Blanco, Rojo, Verde, Azul
    uint8_t dst[12];
    framebuffer_rgb565_to_rgb888(src, dst, 4);
    assert(dst[0] == 255 && dst[1] == 255 && dst[2] == 255);  // Blanco
    assert(dst[3] > 240 && dst[4] < 16 && dst[5] < 16);        // Rojo
    assert(dst[6] < 16 && dst[7] > 240 && dst[8] < 16);        // Verde
    assert(dst[9] < 16 && dst[10] < 16 && dst[11] > 240);      // Azul
    printf(" PASS\n");

    // Cleanup
    framebuffer_deinit(&fb);
    assert(fb.buffer == NULL);

    printf("\n=== All Framebuffer Tests PASSED ===\n");
    return 0;
}