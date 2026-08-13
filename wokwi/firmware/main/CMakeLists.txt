# Main component CMakeLists.txt
# Licencia: Apache-2.0 (ESP-IDF) + MIT (código propio)
# Uso comercial: LIBRE

idf_component_register(
    SRCS
        "main.c"
        "rwv_client.c"
        "jpeg_decode.c"
        "framebuffer.c"
        "touch_mock.c"
        "ws_protocol.c"
    INCLUDE_DIRS
        "."
        "components/jpegdec/include"
    REQUIRES
        esp_wifi
        esp_event
        esp_netif
        esp_http_client
        esp_websocket_client
        esp_timer
        driver
        spi_flash
        nvs_flash
        mbedtls
        json
        freertos
        heap
        log
        esp_psram
)

# Flags de compilación para simulación (sin optimizaciones agresivas)
target_compile_options(${COMPONENT_LIB} PRIVATE
    -Og
    -ggdb
    -Wno-unused-variable
    -Wno-unused-parameter
)

# Defines para simulación
target_compile_definitions(${COMPONENT_LIB} PRIVATE
    CONFIG_WOKWI_SIMULATOR=1
    CONFIG_RWV_SIMULATION_MODE=1
    CONFIG_LOG_DEFAULT_LEVEL=3
)