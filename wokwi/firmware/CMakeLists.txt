# ESP-IDF Firmware para Remote WebView Client en Wokwi
# Licencia: Apache-2.0 (ESP-IDF) + MIT (código propio)
# Uso comercial: LIBRE

cmake_minimum_required(VERSION 3.16)

# Proyecto
set(PROJECT_NAME "esp32s3_rwv_client")
project(${PROJECT_NAME} VERSION 1.0.0)

# Requerir ESP-IDF
set(EXTRA_COMPONENT_DIRS
    ${CMAKE_SOURCE_DIR}/components
)

# Incluir ESP-IDF build system
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Configuración para Wokwi: generar .bin y .elf unificados
# Wokwi recomienda single .bin con bootloader + partition table + app
# Usar: idf.py merge_bin -o build/esp32s3_rwv_merged.bin