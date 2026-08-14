# ESP-IDF Firmware para Remote WebView Client en Wokwi
# Licencia: Apache-2.0 (ESP-IDF) + MIT (código propio)
# Uso comercial: LIBRE

# The following lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

set(EXTRA_COMPONENT_DIRS
    ${CMAKE_SOURCE_DIR}/components
)

project(esp32s3_rwv_client VERSION 1.0.0)

# Configuración para Wokwi: generar .bin y .elf unificados
# Wokwi recomienda single .bin con bootloader + partition table + app
# Usar: idf.py merge_bin -o build/esp32s3_rwv_merged.bin