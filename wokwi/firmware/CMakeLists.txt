# ESP-IDF Firmware para Remote WebView Client en Wokwi
# Licencia: Apache-2.0 (ESP-IDF) + MIT (código propio)
# Uso comercial: LIBRE

cmake_minimum_required(VERSION 3.16)

# Proyecto
set(PROJECT_NAME "esp32s3_rwv_client")
project(${PROJECT_NAME})

# Requerir ESP-IDF
set(EXTRA_COMPONENT_DIRS
    ${CMAKE_SOURCE_DIR}/components
    ${CMAKE_SOURCE_DIR}/../esphome/components/remote_webview
)

# Incluir ESP-IDF build system
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Configuración del target
idf_component_register(
    SRCS
        "main/main.c"
        "main/rwv_client.c"
        "main/jpeg_decode.c"
        "main/framebuffer.c"
        "main/touch_mock.c"
        "main/ws_protocol.c"
    INCLUDE_DIRS
        "."
        "main"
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

# Configuración para Wokwi: generar .bin y .elf unificados
# Wokwi recomienda single .bin con bootloader + partition table + app
# Usar: idf.py merge_bin -o build/esp32s3_rwv_merged.bin

# Flags de compilación para simulación (sin optimizaciones agresivas)
target_compile_options(${PROJECT_NAME}.elf PRIVATE
    -Og
    -ggdb
    -Wno-unused-variable
    -Wno-unused-parameter
)

# Defines para simulación
target_compile_definitions(${PROJECT_NAME}.elf PRIVATE
    CONFIG_WOKWI_SIMULATOR=1
    CONFIG_RWV_SIMULATION_MODE=1
    CONFIG_LOG_DEFAULT_LEVEL=3
)