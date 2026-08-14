#!/usr/bin/env python3
"""
Integration Test: WebSocket Round-trip (Client ↔ RemoteWebViewServer)
Licencia: MIT - Uso comercial LIBRE

Testa el protocolo v1 oficial de RemoteWebViewServer (strange-v/RemoteWebViewServer):
- Frame (type=1): tiles JPEG
- Touch (type=2): eventos táctiles
- FrameStats (type=3): medición de rendimiento
- OpenURL (type=4): navegación (self-test, HTTP URLs)
- Keepalive (type=5): heartbeat
- CurrentURL (type=6): URL activa en Chromium

Requiere:
  - RemoteWebViewServer corriendo en localhost:8081 (o host.docker.internal:8081)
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

# URL por defecto - query params requeridos por makeConfigFromParams (v1)
# id, w, h son obligatorios; ts, fftc, ffat, ffe, mfi, enf, q, mbpm, r son opcionales
DEFAULT_WS_URL = "ws://localhost:8081/?id=test-python&w=240&h=240&ts=32&fftc=1&ffat=0.5&ffe=50&mfi=80&enf=1&q=85&mbpm=61440"

WS_URL = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_WS_URL

# ─── Protocolo v1 (Oficial RemoteWebViewServer) ───
PROTOCOL_VERSION = 1
MsgType = {
    'Frame': 1,       # Server -> Client: tiles JPEG
    'Touch': 2,       # Client -> Server: eventos touch
    'FrameStats': 3,  # Bi-directional: medición rendimiento
    'OpenURL': 4,     # Client -> Server: navegación
    'Keepalive': 5,   # Client -> Server: heartbeat
    'CurrentURL': 6,  # Server -> Client: URL activa
}
TouchKind = {
    'Down': 1,
    'Move': 2,
    'Up': 3,
    'Tap': 4,
}

def build_openurl(url_str):
    """OpenURL (type=4): [type=4][ver=1][flags u16LE=0][len u32LE][url utf8...]"""
    encoder = TextEncoder()
    url_bytes = encoder.encode(url_str)
    buf = bytearray(8 + len(url_bytes))
    buf[0] = MsgType['OpenURL']
    buf[1] = PROTOCOL_VERSION
    struct.pack_into('<H', buf, 2, 0)  # flags
    struct.pack_into('<I', buf, 4, len(url_bytes))
    buf[8:] = url_bytes
    return bytes(buf)

def build_touch(kind, x, y, pointer_id=0):
    """Touch (type=2): [type=2][ver=1][kind u8][pointer_id u8][x u16LE][y u16LE]"""
    buf = bytearray(8)
    buf[0] = MsgType['Touch']
    buf[1] = PROTOCOL_VERSION
    buf[2] = kind
    buf[3] = pointer_id
    struct.pack_into('<H', buf, 4, x)
    struct.pack_into('<H', buf, 6, y)
    return bytes(buf)

def build_keepalive():
    """Keepalive (type=5): [type=5][ver=1]"""
    return bytes([MsgType['Keepalive'], PROTOCOL_VERSION])

def build_framestats(render_time_ms):
    """FrameStats (type=3): [type=3][ver=1][renderTimeMs u32LE][padding u32LE]"""
    buf = bytearray(10)
    buf[0] = MsgType['FrameStats']
    buf[1] = PROTOCOL_VERSION
    struct.pack_into('<I', buf, 2, render_time_ms)
    struct.pack_into('<I', buf, 6, 0)
    return bytes(buf)

def parse_frame(data):
    """Parsear frame v1 del servidor"""
    if len(data) < 2:
        return None
    msg_type = data[0]
    version = data[1]
    if version != PROTOCOL_VERSION:
        return None
    
    result = {'type': msg_type, 'version': version}
    
    if msg_type == MsgType['Frame'] and len(data) >= 11:
        # Frame: [type=1][ver=1][frameId u32LE][enc u8][tileCount u16LE][flags u16LE]
        # tiles: [x u16LE][y u16LE][w u16LE][h u16LE][dataLen u32LE][data...]
        fid, enc, tiles, flags = struct.unpack_from('<IBHH', data, 2)
        result.update({
            'frame_id': fid, 'encoding': enc, 'tile_count': tiles, 'flags': flags
        })
        off = 11
        tiles_list = []
        for _ in range(tiles):
            if off + 12 > len(data): break
            x, y, w, h, dlen = struct.unpack_from('<HHHH I', data, off)
            off += 12
            if off + dlen > len(data): break
            tiles_list.append({'x': x, 'y': y, 'w': w, 'h': h, 'len': dlen})
            off += dlen
        result['tiles'] = tiles_list
    
    elif msg_type == MsgType['CurrentURL'] and len(data) >= 6:
        # CurrentURL: [type=6][ver=1][len u32LE][url utf8...]
        url_len = struct.unpack_from('<I', data, 2)[0]
        if 6 + url_len <= len(data):
            result['url'] = data[6:6+url_len].decode('utf-8')
    
    elif msg_type == MsgType['FrameStats']:
        # FrameStats request
        result['request'] = 'measure_render_time'
    
    return result


class TextEncoder:
    def encode(self, s):
        return s.encode('utf-8')


async def test_connection():
    print(f"=== WebSocket Round-trip Test (Protocolo v1) ===")
    print(f"Conectando a: {WS_URL}")
    print(f"Query params requeridos: id, w, h (ts, fftc, ffat, ffe, mfi, enf, q, mbpm, r opcionales)")

    try:
        async with websockets.connect(WS_URL) as ws:
            print("✅ Conexión WebSocket establecida")

            # 1. Enviar OpenURL self-test (benchmark interno)
            print("\n1. Enviando OpenURL: 'self-test' (benchmark animado)...")
            await ws.send(build_openurl("self-test"))
            print("   📤 OpenURL enviado")

            # 2. Recibir frames del benchmark
            print("\n2. Recibiendo frames del self-test (10s)...")
            frame_count = 0
            tile_count = 0
            stats_requests = 0
            start = time.time()
            
            while time.time() - start < 30:
                try:
                    response = await asyncio.wait_for(ws.recv(), timeout=2.0)
                    frame = parse_frame(response)
                    if frame:
                        if frame['type'] == MsgType['Frame']:
                            frame_count += 1
                            tile_count += frame.get('tile_count', 0)
                            if frame_count <= 3:
                                print(f"   📥 Frame #{frame_count}: id={frame['frame_id']}, enc={frame['encoding']}, tiles={frame['tile_count']}, flags={frame['flags']}, bytes={len(response)}")
                        elif frame['type'] == MsgType['CurrentURL']:
                            print(f"   🌐 CurrentURL: {frame['url']}")
                        elif frame['type'] == MsgType['FrameStats']:
                            stats_requests += 1
                            print(f"   📊 FrameStats request #{stats_requests} - respondiendo 25ms...")
                            await ws.send(build_framestats(25))
                except asyncio.TimeoutError:
                    continue

            # 3. Test Keepalive
            print("\n3. Enviando Keepalive...")
            await ws.send(build_keepalive())
            print("   📤 Keepalive enviado")

            # 4. Test Touch events
            print("\n4. Enviando Touch events (Down/Move/Up)...")
            await ws.send(build_touch(TouchKind['Down'], 120, 100))
            await asyncio.sleep(0.1)
            await ws.send(build_touch(TouchKind['Move'], 120, 150))
            await asyncio.sleep(0.1)
            await ws.send(build_touch(TouchKind['Up'], 120, 150))
            print("   📤 Touch Down/Move/Up enviados")

            print(f"\n✅ Test round-trip v1 completado")
            print(f"   Frames recibidos: {frame_count}")
            print(f"   Tiles totales: {tile_count}")
            print(f"   FrameStats requests: {stats_requests}")
            return True

    except ConnectionRefusedError:
        print(f"❌ Conexión rechazada. ¿Servidor corriendo en {WS_URL}?")
        print("  Ejecuta: cd docker && docker compose up -d")
        return False
    except Exception as e:
        print(f"❌ Error: {e}")
        import traceback
        traceback.print_exc()
        return False


if __name__ == "__main__":
    result = asyncio.run(test_connection())
    sys.exit(0 if result else 1)