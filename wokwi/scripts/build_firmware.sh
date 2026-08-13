#!/bin/bash
# Build Firmware for Wokwi Simulation
# Licencia: MIT - Uso comercial LIBRE
#
# Uso: ./build_firmware.sh
# Requiere: ESP-IDF v5.x instalado y en PATH (. ./export.sh)

set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
FIRMWARE_DIR="${PROJECT_DIR}/firmware"
BUILD_DIR="${FIRMWARE_DIR}/build"

echo "=== Building Remote WebView Client Firmware for Wokwi ==="
echo "Project: ${FIRMWARE_DIR}"
echo "Build dir: ${BUILD_DIR}"

# Verificar ESP-IDF
if [ -z "${IDF_PATH:-}" ]; then
    echo "ERROR: ESP-IDF no encontrado. Ejecuta: . \$HOME/esp/esp-idf/export.sh"
    exit 1
fi

echo "ESP-IDF: ${IDF_PATH}"
echo "Target: esp32s3"

cd "${FIRMWARE_DIR}"

# Limpiar build anterior (opcional)
# rm -rf build

# Configurar con sdkconfig.defaults
idf.py set-target esp32s3
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults" reconfigure

# Compilar
echo "Compilando..."
idf.py build

# Verificar artifacts
if [ -f "${BUILD_DIR}/esp32s3_rwv_client.bin" ] && [ -f "${BUILD_DIR}/esp32s3_rwv_client.elf" ]; then
    echo ""
    echo "��� Build exitoso!"
    echo "  .bin: ${BUILD_DIR}/esp32s3_rwv_client.bin"
    echo "  .elf: ${BUILD_DIR}/esp32s3_rwv_client.elf"
    echo ""
    echo "Para Wokwi (merged bin con bootloader + partition table):"
    echo "  idf.py merge_bin -o ${BUILD_DIR}/esp32s3_rwv_merged.bin"
    echo ""
    echo "Para flashear en Wokwi CLI:"
    echo "  wokwi-cli --elf ${BUILD_DIR}/esp32s3_rwv_client.elf --diagram-file ../diagram.json"
else
    echo "��� Build falló - artifacts no encontrados"
    exit 1
fi