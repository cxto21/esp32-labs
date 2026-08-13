#!/bin/bash
# Test WebSocket Connection to RemoteWebViewServer
# Licencia: MIT - Uso comercial LIBRE
#
# Requiere: websocat (cargo install websocat) o wscat (npm install -g wscat)
# Uso: ./test_ws.sh [ws://host:port]

set -euo pipefail

WS_URL="${1:-ws://host.docker.internal:8081}"

echo "=== Testing WebSocket to RemoteWebViewServer ==="
echo "URL: ${WS_URL}"

# Verificar herramientas
if command -v websocat &> /dev/null; then
    WS_TOOL="websocat"
    echo "Usando: websocat"
elif command -v wscat &> /dev/null; then
    WS_TOOL="wscat"
    echo "Usando: wscat"
else
    echo "ERROR: Ni websocat ni wscat encontrados."
    echo "  websocat: cargo install websocat"
    echo "  wscat: npm install -g wscat"
    exit 1
fi

# Test 1: Conexión básica
echo ""
echo "--- Test 1: Conexión y Hello ---"
if [ "$WS_TOOL" = "websocat" ]; then
    # websocat permite enviar y recibir
    printf '\x52\x57\x56\x01\x2c\x00\x00\x00' | head -c 8  # Magic + TYPE_HELLO + payload_len=44
    # Enviar hello frame completo via websocat
    echo "Enviando hello frame..."
    python3 -c "
import struct
import sys
# RWV Magic
magic = b'RVW'  # Wait, RWV magic is R W V
magic = b'\x52\x57\x56'
# Type: HELLO = 0x01
# Payload len: 44 bytes (hello frame without common header)
payload_len = struct.pack('<I', 44)
# Hello payload
device_id = b'esp32-test\x00' + b'\x00' * 21  # 32 bytes
width = struct.pack('<H', 480)
height = struct.pack('<H', 480)
tile_size = struct.pack('<H', 32)
jpeg_quality = b'\x55'  # 85
max_bytes = struct.pack('<I', 61440)
min_interval = struct.pack('<I', 80)

frame = magic + b'\x01' + payload_len + device_id + width + height + tile_size + jpeg_quality + max_bytes + min_interval
sys.stdout.buffer.write(frame)
" | websocat "${WS_URL}" -
else
    echo "wscat no soporta envío binario fácil. Usa websocat para tests completos."
fi

# Test 2: Health check via HTTP
echo ""
echo "--- Test 2: Health Check (HTTP) ---"
curl -fsS "http://host.docker.internal:18080" && echo " �� Server healthy" || echo " �� Server no responde"

# Test 3: Chrome DevTools
echo ""
echo "--- Test 3: Chrome DevTools (CDP) ---"
echo "Abre Chrome y ve a: chrome://inspect/"
echo "Configure... → Add: host.docker.internal:9222"
echo "Deberías ver el tab de Chromium renderizando"

echo ""
echo "Tests básicos completados."