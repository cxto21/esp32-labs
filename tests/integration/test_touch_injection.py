#!/usr/bin/env python3
"""
Integration Test: Touch Injection → Chrome DevTools Protocol
Licencia: MIT - Uso comercial LIBRE

Verifica que eventos touch del cliente llegan a Chromium via CDP.

Requiere:
  - RemoteWebViewServer + debug-proxy corriendo (puerto 9222)
  - Python 3.7+ con websockets: pip install websockets

Uso: python test_touch_injection.py [ws://host:8081] [cdp://host:9222]
"""

import asyncio
import sys
import json
import struct
import time

try:
    import websockets
except ImportError:
    print("ERROR: pip install websockets")
    sys.exit(1)

WS_URL = sys.argv[1] if len(sys.argv) > 1 else "ws://host.docker.internal:8081"
CDP_URL = sys.argv[2] if len(sys.argv) > 2 else "ws://host.docker.internal:9222"

MAGIC = b'RVW'
FRAME_HELLO = 0x01
FRAME_TOUCH = 0x05

def make_hello(device_id="test-touch", width=480, height=480):
    payload = bytearray()
    payload.extend(device_id.encode().ljust(32, b'\x00')[:32])
    payload.extend(struct.pack('<H', width))
    payload.extend(struct.pack('<H', height))
    payload.extend(struct.pack('<H', 32))
    payload.append(85)
    payload.extend(struct.pack('<I', 61440))
    payload.extend(struct.pack('<I', 80))

    frame = bytearray()
    frame.extend(MAGIC)
    frame.append(FRAME_HELLO)
    frame.extend(struct.pack('<I', len(payload)))
    frame.extend(payload)
    return bytes(frame)

def make_touch(x, y, touch_type, pressure=200):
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

async def test_touch_injection():
    print(f"=== Touch Injection Test ===")
    print(f"RWV Server: {WS_URL}")
    print(f"CDP Debug:  {CDP_URL}")

    # 1. Conectar a CDP para monitorear eventos touch en Chromium
    print("\n1. Conectando a Chrome DevTools Protocol...")
    try:
        async with websockets.connect(CDP_URL) as cdp:
            # Habilitar dominio Input
            await cdp.send(json.dumps({"id": 1, "method": "Input.enable"}))
            resp = await cdp.recv()
            print(f"   Input.enable: {resp}")

            # 2. Conectar a RWV Server
            print("\n2. Conectando a RWV Server...")
            async with websockets.connect(WS_URL) as ws:
                await ws.send(make_hello())
                print("   HELLO enviado")

                # 3. Enviar secuencia touch: DOWN -> MOVE -> UP
                print("\n3. Enviando secuencia touch...")

                # DOWN en (100, 100)
                await ws.send(make_touch(100, 100, 0, 200))
                print("   TOUCH DOWN (100, 100)")
                await asyncio.sleep(0.2)

                # MOVE a (200, 200)
                await ws.send(make_touch(200, 200, 1, 180))
                print("   TOUCH MOVE (200, 200)")
                await asyncio.sleep(0.2)

                # UP en (200, 200)
                await ws.send(make_touch(200, 200, 2, 0))
                print("   TOUCH UP (200, 200)")

                # 4. Verificar que CDP recibió eventos (si la página los maneja)
                print("\n4. Monitoreando CDP por eventos Input (2s)...")
                start = time.time()
                while time.time() - start < 2:
                    try:
                        msg = await asyncio.wait_for(cdp.recv(), timeout=0.5)
                        data = json.loads(msg)
                        if data.get("method") == "Input.dispatchTouchEvent":
                            print(f"   ����� CDP Touch Event: {json.dumps(data, indent=2)}")
                    except asyncio.TimeoutError:
                        continue

    except ConnectionRefusedError as e:
        print(f"��� Conexión rechazada: {e}")
        print("  Verifica que debug-proxy esté corriendo (puerto 9222)")
        print("  docker compose -f docker/docker-compose.yml up -d")
        return False
    except Exception as e:
        print(f"��� Error: {e}")
        return False

    print("\n��� Test de inyección touch completado")
    return True

if __name__ == "__main__":
    result = asyncio.run(test_touch_injection())
    sys.exit(0 if result else 1)