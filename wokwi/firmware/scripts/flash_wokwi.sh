#!/bin/bash
# Flash script para Wokwi Simulator
# Licencia: MIT - Uso comercial LIBRE
# Uso: ./scripts/flash_wokwi.sh [--screenshot] [--gdb]

set -e

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="$PROJECT_DIR/build"
MERGED_BIN="$BUILD_DIR/esp32s3_rwv_merged.bin"

SCREENSHOT=false
GDB=false

for arg in "$@"; do
    case $arg in
        --screenshot) SCREENSHOT=true ;;
        --gdb) GDB=true ;;
    esac
done

echo "=========================================="
echo "  Wokwi Flash - ESP32-S3 Remote WebView"
echo "=========================================="
echo ""

# Verificar binario merged
if [ ! -f "$MERGED_BIN" ]; then
    echo "⚠️  No existe $MERGED_BIN"
    echo "   Ejecuta primero: ./scripts/build_firmware.sh"
    exit 1
fi

SIZE=$(stat -c%s "$MERGED_BIN" 2>/dev/null || stat -f%z "$MERGED_BIN")
echo "📦 Binary: $MERGED_BIN ($(($SIZE / 1024)) KB)"
echo ""

# Verificar Wokwi CLI
if ! command -v wokwi-cli &> /dev/null; then
    echo "⚠️  wokwi-cli no encontrado"
    echo "   Instala: npm install -g @wokwi/cli"
    echo "   O descarga: https://github.com/wokwi/wokwi-cli/releases"
    exit 1
fi

WOKWI_CLI=$(command -v wokwi-cli)
echo "🔧 Wokwi CLI: $WOKWI_CLI"
echo ""

# Verificar token
if [ -z "$WOKWI_CLI_TOKEN" ]; then
    echo "⚠️  WOKWI_CLI_TOKEN no configurado"
    echo "   Exporta: export WOKWI_CLI_TOKEN=tu_token"
    echo "   Obtén token en: https://wokwi.com/cli"
    echo ""
    echo "   Nota: Wokwi CLI gratuito requiere token para simulación headless"
    echo "   Alternativa: Usa la UI web en https://wokwi.com/projects/new/esp32"
    exit 1
fi

# Configurar diagrama
DIAGRAM="$PROJECT_DIR/../diagram.json"
if [ ! -f "$DIAGRAM" ]; then
    echo "⚠️  No existe $DIAGRAM"
    exit 1
fi

echo "📋 Diagrama: $DIAGRAM"
echo ""

# Construir comando
CMD=("$WOKWI_CLI" "--elf" "$BUILD_DIR/esp32s3_rwv_client.elf" "--diagram-file" "$DIAGRAM")

if [ "$SCREENSHOT" = true ]; then
    CMD+=("--screenshot" "$BUILD_DIR/wokwi_screenshot.png")
    echo "📸 Modo screenshot activado"
fi

if [ "$GDB" = true ]; then
    CMD+=("--gdb-port" "3333")
    echo "🔍 Modo GDB activado (puerto 3333)"
fi

echo "🚀 Ejecutando: ${CMD[*]}"
echo ""

# Ejecutar
"${CMD[@]}"

echo ""
echo "=========================================="
if [ "$SCREENSHOT" = true ]; then
    echo "📸 Screenshot guardado: $BUILD_DIR/wokwi_screenshot.png"
fi
echo "✅ Simulación completada"
echo "=========================================="