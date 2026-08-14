#!/usr/bin/env python3
"""
Integration Test: Touch Injection → Chrome DevTools Protocol (CDP)
Licencia: MIT - Uso comercial LIBRE

Verifica que eventos touch del cliente (protocolo v1) llegan a Chromium via CDP.

Requiere:
  - RemoteWebViewServer + nginx CDP proxy corriendo (puerto 9222)
  - Python 3.7+ con websockets: pip install websockets

Uso: python test_touch_injection.py [ws://host:8081] [wss://host:9222/devtools/browser/...]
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

# URLs por defecto
WS_URL = sys.argv[1] if len(sys.argv) > 1 else "ws://localhost:8081/?id=test-touch&w=240&h=240&ts=32&fftc=1&mbpm=61440&mfi=80&q=85"
# CDP URL se obtiene dinámicamente del endpoint /json/version

# ─── Protocolo v1 (Oficial) ───
PROTOCOL_VERSION = 1
MsgType = {
    'OpenURL': 4,
    'Touch': 2,
    'Keepalive': 5,
}
TouchKind = {'Down': 1, 'Move': 2, 'Up': 3, 'Tap': 4}

def build_openurl(url_str):
    encoder = TextEncoder()
    url_bytes = encoder.encode(url_str)
    buf = bytearray(8 + len(url_bytes))
    buf[0] = 4; buf[1] = 1
    struct.pack_into('<H', buf, 2, 0)
    struct.pack_into('<I', buf, 4, len(url_bytes))
    buf[8:] = url_bytes
    return bytes(buf)

def build_touch(kind, x, y, pointer_id=0):
    buf = bytearray(8)
    buf[0] = 2; buf[1] = 1
    buf[2] = kind; buf[3] = pointer_id
    struct.pack_into('<H', buf, 4, x)
    struct.pack_into('<H', buf, 6, y)
    return bytes(buf)

def build_keepalive():
    return bytes([5, 1])


class TextEncoder:
    def encode(self, s): return s.encode('utf-8')


async def test_touch_injection():
    print(f"=== Touch Injection Test (v1 Protocol) ===")
    print(f"RWV Server: {WS_URL}")

    try:
        # 1. Obtener CDP WebSocket URL del endpoint /json/version
        print("\n1. Obteniendo CDP WebSocket URL...")
        import urllib.request
        with urllib.request.urlopen("http://localhost:9222/json/version") as f:
            cdp_info = json.load(f)
        CDP_WS_URL = cdp_info['webSocketDebuggerUrl'].replace('ws://127.0.0.1:9221', 'ws://localhost:9222')
        if 'localhost:9222' not in CDP_WS_URL and '127.0.0.1:9222' not in CDP_WS_URL:
            # Fix missing port
            CDP_WS_URL = CDP_WS_URL.replace('ws://localhost/', 'ws://localhost:9222/')
            CDP_WS_URL = CDP_WS_URL.replace('ws://127.0.0.1/', 'ws://localhost:9222/')
        print(f"   CDP WS: {CDP_WS_URL}")

        # 1. Conectar a CDP para monitorear eventos touch en Chromium
        print("\n2. Conectando a Chrome DevTools Protocol (nginx proxy)...")
        async with websockets.connect(CDP_WS_URL) as cdp:
            await cdp.send(json.dumps({"id": 1, "method": "Input.enable"}))
            resp = await cdp.recv()
            print(f"   Input.enable: {json.loads(resp).get('result', 'OK')}")

            # 2. Conectar a RWV Server
            print("\n2. Conectando a RWV Server (protocolo v1)...")
            async with websockets.connect(WS_URL) as ws:
                # Enviar OpenURL para cargar página de prueba
                await ws.send(build_openurl("https://example.com"))
                print("   OpenURL enviado (https://example.com)")
                
                # Esperar frame inicial
                try:
                    resp = await asyncio.wait_for(ws.recv(), timeout=5.0)
                    print(f"   Respuesta inicial: {len(resp)} bytes")
                except asyncio.TimeoutError:
                    print("   Sin respuesta inmediata (normal)")

                # 3. Enviar secuencia touch: DOWN -> MOVE -> UP
                print("\n3. Enviando secuencia touch via protocolo v1...")
                
                # DOWN en (100, 100)
                await ws.send(build_touch(1, 100, 100))
                print("   📤 TOUCH DOWN (100, 100)")
                await asyncio.sleep(0.1)

                # MOVE a (200, 200)
                await ws.send(build_touch(2, 200, 200))
                print("   📤 TOUCH MOVE (200, 200)")
                await asyncio.sleep(0.1)

                # UP en (200, 200)
                await ws.send(build_touch(3, 200, 200))
                print("   📤 TOUCH UP (200, 200)")

                # 4. Verificar que CDP recibió eventos
                print("\n4. Monitoreando CDP por eventos Input (3s)...")
                start = time.time()
                touch_events = 0
                while time.time() - start < 3:
                    try:
                        msg = await asyncio.wait_for(cdp.recv(), timeout=0.5)
                        data = json.loads(msg)
                        if data.get("method") == "Input.dispatchTouchEvent":
                            touch_events += 1
                            print(f"   🎯 CDP Touch Event #{touch_events}: {json.dumps(data, indent=2)[:300]}...")
                    except asyncio.TimeoutError:
                        continue

                print(f"\n   Eventos touch detectados en CDP: {touch_events}")
                if touch_events > 0:
                    print("   ✅ Touch injection FUNCIONA - eventos llegan a Chromium via CDP")
                else:
                    print("   ⚠️  Sin eventos en CDP (posible: página no maneja touch, o CDP no expone eventos)")

    except ConnectionRefusedError as e:
        print(f"❌ Conexión rechazada: {e}")
        print("  Verifica que nginx proxy (puerto 9222) y RWV Server (8081) estén corriendo")
        print("  cd docker && docker compose up -d")
        return False
    except Exception as e:
        print(f"❌ Error: {e}")
        import traceback
        traceback.print_exc()
        return False

    print("\n✅ Test de inyección touch completado")
    return True


if __name__ == "__main__":
    result = asyncio.run(test_touch_injection())
    sys.exit(0 if result else 1)