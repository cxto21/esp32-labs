/**
 * Remote WebView Client - Main Entry Point (ESP32-S3 / Wokwi Simulation)
 * Licencia: MIT - Uso comercial LIBRE
 *
 * Arquitectura:
 *   main() → WiFi init → WebSocket connect → RWV Client loop
 *   RWV Client: recibe tiles JPEG → decodifica → framebuffer → display mock
 *   Touch Mock: genera eventos touch sintéticos → WebSocket → Server
 */

#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_websocket_client.h"
#include "driver/gpio.h"

#include "rwv_client.h"
#include "framebuffer.h"
#include "touch_mock.h"
#include "ws_protocol.h"
#include "jpeg_decode.h"
#include "st7789.h"
#include "driver/spi_common.h"

static const char *TAG = "rwv_main";

// ─── Configuración ───
#define WIFI_SSID           "Wokwi-GUEST"   // WiFi abierto en Wokwi
#define WIFI_PASS           ""
#define RWV_SERVER_URI      "ws://host.docker.internal:8081"
#define DEVICE_ID           "esp32-sim-" CONFIG_IDF_TARGET
#define TOUCH_TASK_INTERVAL_MS  2000  // Touch sintético cada 2s

// Display config para Wokwi ST7789 (240x240)
#define DISPLAY_WIDTH       240
#define DISPLAY_HEIGHT      240
#define DISPLAY_SPI_HOST    SPI2_HOST
#define DISPLAY_PIN_CS      10
#define DISPLAY_PIN_DC      9
#define DISPLAY_PIN_RST     8
#define DISPLAY_PIN_BLK     13
#define DISPLAY_SPI_FREQ    20000000  // 20 MHz

// ─── Event Groups ───
#define WIFI_CONNECTED_BIT  BIT0
#define WS_CONNECTED_BIT    BIT1
static EventGroupHandle_t s_event_group;

// ─── Framebuffer Global ───
static framebuffer_t g_framebuffer;

// ─── Forward Declarations ───
static void wifi_init_sta(void);
static void websocket_init(void);
static void touch_task(void *arg);
static void stats_task(void *arg);
static void display_task(void *arg);
static void on_ws_data(uint8_t *data, size_t len);
static void on_ws_connected(void);
static void on_ws_disconnected(void);

// ─── WiFi Event Handler ───
static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                                int32_t event_id, void *event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGI(TAG, "WiFi desconectado, reintentando...");
        xEventGroupClearBits(s_event_group, WIFI_CONNECTED_BIT);
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *) event_data;
        ESP_LOGI(TAG, "IP obtenida: " IPSTR, IP2STR(&event->ip_info.ip));
        xEventGroupSetBits(s_event_group, WIFI_CONNECTED_BIT);
    }
}

// ─── WebSocket Event Handler ───
static void websocket_event_handler(void *handler_args, esp_event_base_t base,
                                     int32_t event_id, void *event_data) {
    esp_websocket_event_data_t *data = (esp_websocket_event_data_t *) event_data;
    switch (event_id) {
        case WEBSOCKET_EVENT_CONNECTED:
            ESP_LOGI(TAG, "WebSocket conectado a %s", RWV_SERVER_URI);
            xEventGroupSetBits(s_event_group, WS_CONNECTED_BIT);
            on_ws_connected();
            break;
        case WEBSOCKET_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "WebSocket desconectado");
            xEventGroupClearBits(s_event_group, WS_CONNECTED_BIT);
            on_ws_disconnected();
            break;
        case WEBSOCKET_EVENT_DATA:
            if (data->op_code == 0x2) { // Binary frame
                on_ws_data(data->data_ptr, data->data_len);
            }
            break;
        case WEBSOCKET_EVENT_ERROR:
            ESP_LOGE(TAG, "WebSocket error: %s", strerror(errno));
            break;
        default:
            break;
    }
}

// ─── Inicialización WiFi ───
static void wifi_init_sta(void) {
    s_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                                &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                                &wifi_event_handler, NULL));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASS,
            .threshold.authmode = WIFI_AUTH_OPEN,
            .pmf_cfg = { .capable = true, .required = false },
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "WiFi iniciado, conectando a %s...", WIFI_SSID);
}

// ─── Inicialización WebSocket ───
static void websocket_init(void) {
    esp_websocket_client_config_t ws_cfg = {
        .uri = RWV_SERVER_URI,
        .buffer_size = 16384,
        .task_stack = 8192,
        .task_prio = 5,
        .disable_auto_reconnect = false,
        .reconnect_timeout_ms = 5000,
        .network_timeout_ms = 10000,
    };

    esp_websocket_client_handle_t client = esp_websocket_client_init(&ws_cfg);
    ESP_ERROR_CHECK(esp_websocket_register_events(client, WEBSOCKET_EVENT_ANY,
                                                   &websocket_event_handler, NULL));
    ESP_ERROR_CHECK(esp_websocket_client_start(client));

    // Guardar handle global
    rwv_client_set_websocket(client);
}

// ─── WebSocket Callbacks ───
static void on_ws_connected(void) {
    // Enviar hello / device_id
    ws_protocol_send_hello(DEVICE_ID, 480, 480, 32);
}

static void on_ws_disconnected(void) {
    // Reconexión automática manejada por esp_websocket_client
}

static void on_ws_data(uint8_t *data, size_t len) {
    // Procesar frame WebSocket (tiles JPEG, comandos)
    ws_protocol_handle_frame(data, len, &g_framebuffer);
}

// ─── Touch Task (Eventos Sintéticos) ───
static void touch_task(void *arg) {
    ESP_LOGI(TAG, "Touch mock task iniciado (intervalo %d ms)", TOUCH_TASK_INTERVAL_MS);
    touch_mock_init();

    while (1) {
        EventBits_t bits = xEventGroupWaitBits(s_event_group, WS_CONNECTED_BIT,
                                                pdFALSE, pdTRUE, pdMS_TO_TICKS(1000));
        if (bits & WS_CONNECTED_BIT) {
            // Generar evento touch sintético
            touch_event_t evt = touch_mock_generate_event();
            ws_protocol_send_touch(evt.x, evt.y, evt.type, evt.pressure);
            ESP_LOGD(TAG, "Touch sintético: x=%d y=%d type=%d", evt.x, evt.y, evt.type);
        }
        vTaskDelay(pdMS_TO_TICKS(TOUCH_TASK_INTERVAL_MS));
    }
}

// ─── Display Flush Task (Envía framebuffer a ST7789) ───
static void display_task(void *arg) {
    ESP_LOGI(TAG, "Display task iniciado (flush cada ~50ms = ~20 FPS)");

    while (1) {
        EventBits_t bits = xEventGroupWaitBits(s_event_group, WS_CONNECTED_BIT,
                                                pdFALSE, pdTRUE, pdMS_TO_TICKS(50));
        // Flush framebuffer to display even without WS connection (shows test pattern)
        esp_err_t err = st7789_flush();
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Display flush error: %s", esp_err_to_name(err));
        }
        // Rate limit to ~20 FPS
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

// ─── Stats Task (Métricas) ───
static void stats_task(void *arg) {
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10000));
        ESP_LOGI(TAG, "=== Stats ===");
        ESP_LOGI(TAG, "  Free heap: %lu bytes", (unsigned long)esp_get_free_heap_size());
        ESP_LOGI(TAG, "  Min free heap: %lu bytes", (unsigned long)esp_get_minimum_free_heap_size());
        ESP_LOGI(TAG, "  PSRAM free: %lu bytes", (unsigned long)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
        framebuffer_print_stats(&g_framebuffer);
        rwv_client_print_stats();
    }
}

// ─── Main ───
void app_main(void) {
    ESP_LOGI(TAG, "=== Remote WebView Client (Simulación) ===");
    ESP_LOGI(TAG, "Target: %s", CONFIG_IDF_TARGET);
    ESP_LOGI(TAG, "Device ID: %s", DEVICE_ID);
    ESP_LOGI(TAG, "Server: %s", RWV_SERVER_URI);

    // Inicializar NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Inicializar framebuffer (en PSRAM si disponible) - 240x240 para ST7789
    framebuffer_init(&g_framebuffer, DISPLAY_WIDTH, DISPLAY_HEIGHT);

    // Inicializar JPEG decoder
    jpeg_decode_init();

    // Inicializar display ST7789
    st7789_config_t disp_cfg = {
        .spi_host = DISPLAY_SPI_HOST,
        .pin_cs = DISPLAY_PIN_CS,
        .pin_dc = DISPLAY_PIN_DC,
        .pin_rst = DISPLAY_PIN_RST,
        .pin_blk = DISPLAY_PIN_BLK,
        .width = DISPLAY_WIDTH,
        .height = DISPLAY_HEIGHT,
        .offset_x = 0,
        .offset_y = 0,
        .bgr = false,
        .invert = false,
        .spi_freq = DISPLAY_SPI_FREQ,
        .fb = &g_framebuffer,
    };
    ESP_ERROR_CHECK(st7789_init(&disp_cfg));
    ESP_LOGI(TAG, "Display ST7789 inicializado: %dx%d", DISPLAY_WIDTH, DISPLAY_HEIGHT);

    // Iniciar WiFi
    wifi_init_sta();

    // Esperar conexión WiFi
    xEventGroupWaitBits(s_event_group, WIFI_CONNECTED_BIT, pdFALSE, pdTRUE, portMAX_DELAY);

    // Iniciar WebSocket
    websocket_init();

    // Crear tasks
    xTaskCreate(display_task, "display", 4096, NULL, 4, NULL);
    xTaskCreate(touch_task, "touch_mock", 4096, NULL, 5, NULL);
    xTaskCreate(stats_task, "stats", 4096, NULL, 3, NULL);

    ESP_LOGI(TAG, "Sistema iniciado. Esperando frames...");
}