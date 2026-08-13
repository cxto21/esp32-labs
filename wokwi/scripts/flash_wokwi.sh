#!/bin/bash
# Flash Firmware to Wokwi Simulator
# Licencia: MIT - Uso comercial LIBRE
#
# Requiere: wokwi-cli instalado (npm install -g @wokwi/cli)
# Uso: ./flash_wokwi.sh [--elf|--bin] [--diagram diagram.json]

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "${SCRIPT_DIR}")"
FIRMWARE_DIR="${PROJECT_DIR}/firmware"
BUILD_DIR="${FIRMWARE_DIR}/build"

ELF_FILE="${BUILD_DIR}/esp32s3_rwv_client.elf"
BIN_FILE="${BUILD_DIR}/esp32s3_rwv_merged.bin"
DIAGRAM_FILE="${PROJECT_DIR}/diagram.json"
WOKWI_TOML="${PROJECT_DIR}/wokwi.toml"

USE_ELF=true
SCREENSHOT=false
SCREENSHOT_TIME=5000
SCREENSHOT_FILE="${BUILD_DIR}/wokwi_screenshot.png"

# Parse args
while [[ $# -gt 0 ]]; do
    case $1 in
        --bin)
            USE_ELF=false
            shift
            ;;
        --elf)
            USE_ELF=true
            shift
            ;;
        --diagram)
            DIAGRAM_FILE="$2"
            shift 2
            ;;
        --screenshot)
            SCREENSHOT=true
            shift
            ;;
        --screenshot-time)
            SCREENSHOT_TIME="$2"
            shift 2
            ;;
        --screenshot-file)
            SCREENSHOT_FILE="$2"
            shift 2
            ;;
        *)
            echo "Uso: $0 [--elf|--bin] [--diagram file] [--screenshot] [--screenshot-time ms] [--screenshot-file file]"
            exit 1
            ;;
    esac
done

# Verificar wokwi-cli
if ! command -v wokwi-cli &> /dev/null; then
    echo "ERROR: wokwi-cli no encontrado. Instala con: npm install -g @wokwi/cli"
    exit 1
fi

# Verificar firmware
if [ "$USE_ELF" = true ]; then
    if [ ! -f "${ELF_FILE}" ]; then
        echo "ERROR: ELF no encontrado: ${ELF_FILE}"
        echo "Ejecuta primero: ./build_firmware.sh"
        exit 1
    fi
    FIRMWARE_ARG="--elf ${ELF_FILE}"
else
    if [ ! -f "${BIN_FILE}" ]; then
        echo "Generando merged bin..."
        cd "${FIRMWARE_DIR}"
        idf.py merge_bin -o "${BIN_FILE}"
    fi
    FIRMWARE_ARG="--bin ${BIN_FILE}"
fi

# Verificar diagram.json
if [ ! -f "${DIAGRAM_FILE}" ]; then
    echo "ERROR: diagram.json no encontrado: ${DIAGRAM_FILE}"
    exit 1
fi

echo "=== Flashing to Wokwi ==="
echo "Firmware: ${USE_ELF:+ELF}${USE_ELF:-BIN}"
echo "Diagram: ${DIAGRAM_FILE}"
echo "Wokwi CLI: $(wokwi-cli --version)"

cd "${PROJECT_DIR}"

# Construir comando
CMD="wokwi-cli ${FIRMWARE_ARG} --diagram-file ${DIAGRAM_FILE}"

if [ "$SCREENSHOT" = true ]; then
    CMD="${CMD} --screenshot-part esp --screenshot-time ${SCREENSHOT_TIME} --screenshot-file ${SCREENSHOT_FILE}"
    echo "Screenshot: ${SCREENSHOT_FILE} (después de ${SCREENSHOT_TIME}ms)"
fi

echo "Ejecutando: ${CMD}"
eval ${CMD}