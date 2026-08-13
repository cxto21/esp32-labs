#!/usr/bin/env python3
"""
Integration Test: WebSocket Round-trip (Client ↔ RemoteWebViewServer)
Licencia: MIT - Uso comercial LIBRE

Requiere:
  - RemoteWebViewServer corriendo en host.docker.internal:8081
  - Python 3.7+ con websockets: pip install websockets

Uso: python test_ws_roundtrip.py [ws://host:port]
"""

import asyncio
import sys
import struct
import json
import time

try:
    import websockets
except ImportError:
    print("ERROR: pip install websockets")
    sys.exit(1)

WS_URL = sys.argv[1] if len(sys.argv) > 1 else "ws://host.docker.internal:8081"

# RWV Protocol constants
MAGIC = b'RVW'  # 0x52 0x57 0x56
FRAME_HELLO = 0x01
FRAME_TILE = 0x02
FRAME_FULL = 0x03
FRAME_CMD = 0x04
FRAME_TOUCH = 0x05
FRAME_ACK = 0x06

def make_hello(device_id="test-python", width=480, height=480, tile_size=32):
    """Construir frame HELLO"""
    payload = bytearray()
    payload.extend(device_id.encode().ljust(32, b'\x00')[:32])
    payload.extend(struct.pack('<H', width))
    payload.extend(struct.pack('<H', height))
    payload.extend(struct.pack('<H', tile_size))
    payload.append(85)  # jpeg_quality
    payload.extend(struct.pack('<I', 61440))  # max_bytes_per_msg
    payload.extend(struct.pack('<I', 80))   # min_frame_interval_ms

    frame = bytearray()
    frame.extend(MAGIC)
    frame.append(FRAME_HELLO)
    frame.extend(struct.pack('<I', len(payload)))
    frame.extend(payload)
    return bytes(frame)

def make_touch(x, y, touch_type=0, pressure=200):
    """Construir frame TOUCH"""
    payload = bytearray()
    payload.extend(struct.pack('<H', x))
    payload.extend(struct.pack('<H', y))
    payload.append(touch_type)
    payload.append(pressure)
    payload.extend(struct.pack('<I', int(time.time() * 1000)))

    frame = bytearray()
    frame.extend(MAGIC)
    frame.append(FRAME_TOUCH)
    frame.extend(struct.pack('<I', len(payload)))
    frame.extend(payload)
    return bytes(frame)

def make_navigate(url):
    """Construir frame COMMAND navigate"""
    cmd = json.dumps({"cmd": "navigate", "url": url}).encode()
    frame = bytearray()
    frame.extend(MAGIC)
    frame.append(FRAME_CMD)
    frame.extend(struct.pack('<I', len(cmd)))
    frame.extend(cmd)
    return bytes(frame)

def parse_frame(data):
    """Parsear frame RWV básico"""
    if len(data) < 8:
        return None
    if data[:3] != MAGIC:
        return None
    frame_type = data[3]
    payload_len = struct.unpack('<I', data[4:8])[0]
    if len(data) < 8 + payload_len:
        return None
    payload = data[8:8+payload_len]
    return {
        'type': frame_type,
        'payload_len': payload_len,
        'payload': payload
    }

async def test_connection():
    print(f"=== WebSocket Round-trip Test ===")
    print(f"Conectando a: {WS_URL}")

    try:
        async with websockets.connect(WS_URL) as ws:
            print("��� Conexión WebSocket establecida")

            # 1. Enviar HELLO
            print("\n1. Enviando HELLO...")
            await ws.send(make_hello())
            print("   HELLO enviado")

            # 2. Esperar respuesta (config, ack, o frame)
            print("2. Esperando respuesta del servidor...")
            try:
                response = await asyncio.wait_for(ws.recv(), timeout=5.0)
                frame = parse_frame(response)
                if frame:
                    print(f"   Recibido: type=0x{frame['type']:02X}, len={frame['payload_len']}")
                    if frame['type'] == FRAME_CMD:
                        try:
                            cmd = json.loads(frame['payload'])
                            print(f"   Comando: {cmd}")
                        except:
                            pass
                else:
                    print(f"   Respuesta raw: {len(response)} bytes")
            except asyncio.TimeoutError:
                print("   ��� Timeout esperando respuesta (servidor puede no enviar nada hasta haber viewers)")

            # 3. Enviar TOUCH sintético
            print("\n3. Enviando TOUCH sintético (tap centro)...")
            await ws.send(make_touch(240, 240, 0, 200))  # DOWN
            await asyncio.sleep(0.1)
            await ws.send(make_touch(240, 240, 2, 0))    # UP
            print("   TOUCH DOWN + UP enviado")

            # 4. Probar NAVIGATE
            print("\n4. Enviando NAVIGATE a self-test...")
            await ws.send(make_navigate("self-test"))
            print("   NAVIGATE enviado")

            # 5. Escuchar frames por unos segundos
            print("\n5. Escuchando frames del servidor (5s)...")
            start = time.time()
            frame_count = 0
            tile_count = 0
            while time.time() - start < 5:
                try:
                    response = await asyncio.wait_for(ws.recv(), timeout=1.0)
                    frame = parse_frame(response)
                    if frame:
                        frame_count += 1
                        if frame['type'] == FRAME_TILE:
                            tile_count += 1
                        elif frame['type'] == FRAME_FULL:
                            print(f"   Full frame: {frame['payload_len']} bytes")
                        elif frame['type'] == FRAME_ACK:
                            print(f"   ACK recibido")
                except asyncio.TimeoutError:
                    continue

            print(f"\n   Frames totales: {frame_count}")
            print(f"   Tiles: {tile_count}")

            print("\n��� Test round-trip completado exitosamente")
            return True

    except ConnectionRefusedError:
        print(f"��� Conexión rechazada. ¿Está el servidor corriendo en {WS_URL}?")
        print("  Ejecuta: docker compose -f docker/docker-compose.yml up -d")
        return False
    except Exception as e:
        print(f"��� Error: {e}")
        return False

if __name__ == "__main__":
    result = asyncio.run(test_connection())
    sys.exit(0 if result else 1)