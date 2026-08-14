#!/bin/bash
# Build script para firmware ESP32-S3 Remote WebView
# Licencia: MIT - Uso comercial LIBRE
# Uso: ./scripts/build_firmware.sh [clean|rebuild|flash]

set -e

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="$PROJECT_DIR/build"

echo "=========================================="
echo "  ESP32-S3 Remote WebView Firmware Build"
echo "=========================================="
echo "Project: $PROJECT_DIR"
echo "Build:   $BUILD_DIR"
echo ""

# Verificar ESP-IDF
if [ -z "$IDF_PATH" ]; then
    echo "⚠️  ESP-IDF no cargado. Ejecuta primero:"
    echo "   . \$HOME/esp/esp-idf/export.sh"
    exit 1
fi

echo "✅ ESP-IDF: $IDF_PATH"
echo ""

# Argumentos
ACTION="${1:-build}"

case "$ACTION" in
    clean)
        echo "🧹 Limpiando build anterior..."
        cd "$PROJECT_DIR"
        idf.py fullclean
        echo "✅ Limpieza completa"
        ;;
    rebuild)
        echo "🔄 Recompilando desde cero..."
        cd "$PROJECT_DIR"
        idf.py fullclean build
        echo "✅ Recompilación completa"
        ;;
    flash)
        echo "📥 Flasheando a dispositivo..."
        cd "$PROJECT_DIR"
        idf.py flash
        echo "✅ Flasheo completo"
        ;;
    monitor)
        echo "📟 Iniciando monitor serie..."
        cd "$PROJECT_DIR"
        idf.py monitor
        ;;
    *)
        # Build normal
        echo "🔨 Compilando firmware..."
        cd "$PROJECT_DIR"
        idf.py build

        if [ -f "$BUILD_DIR/esp32s3_rwv_client.bin" ]; then
            SIZE=$(stat -c%s "$BUILD_DIR/esp32s3_rwv_client.bin" 2>/dev/null || stat -f%z "$BUILD_DIR/esp32s3_rwv_client.bin")
            SIZE_KB=$((SIZE / 1024))
            echo ""
            echo "✅ Build exitoso!"
            echo "   App binary:  $BUILD_DIR/esp32s3_rwv_client.bin ($SIZE_KB KB)"
            echo "   ELF:         $BUILD_DIR/esp32s3_rwv_client.elf"
            
            if [ -f "$BUILD_DIR/esp32s3_rwv_merged.bin" ]; then
                MERGED_SIZE=$(stat -c%s "$BUILD_DIR/esp32s3_rwv_merged.bin" 2>/dev/null || stat -f%z "$BUILD_DIR/esp32s3_rwv_merged.bin")
                MERGED_KB=$((MERGED_SIZE / 1024))
                echo "   Merged:      $BUILD_DIR/esp32s3_rwv_merged.bin ($MERGED_KB KB)"
            fi
        fi
        ;;
esac

echo ""
echo "=========================================="
echo "Listo. Para flashear en Wokwi:"
echo "  1. ./scripts/flash_wokwi.sh --screenshot"
echo "=========================================="