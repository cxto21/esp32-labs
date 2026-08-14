# Planificación del Laboratorio: Remote WebView en ESP32-S3 Virtualizado.

## Objetivo
Validar la arquitectura **Remote WebView** (servidor headless Chromium + cliente ESP32-S3) sin hardware físico, usando simulación híbrida: Docker para el servidor + Wokwi para el cliente ESP32-S3.

---

## Arquitectura del Sistema

```
��─────────────────────────────────────────────────────────────────────��
│                        DOCKER HOST (tu máquina)                     │
│  ��─────────────────────��    ��──────────────────────────────────��   │
│  │ RemoteWebViewServer │    │         Home Assistant (opcional) │   │
│  │  (strangev/rwv)     │��───│  http://host.docker.internal:8123 │   │
│  │  Puerto 8081 (WS)   │    │                                   │   │
│  │  Puerto 9222 (CDP)  │    │                                   │   │
│  └──────────��──────────��    └──────────────────────────────────��   │
│             │ WebSocket (tiles JPEG + touch events)                 │
│             ��                                                       │
│  ��─────────────────────────────────────────────────────────────��   │
│  │                    WOKWI SIMULATOR (Browser)                  │   │
│  │  ��─────────────────��    ��──────────────��   ��─────────────��  │   │
│  │  │ ESP32-S3 Core   │    │  PSRAM 8MB   │   │ WiFi Sim    │  │   │
│  │  │ (240 MHz, dual) │��───│  (octal)     │��──│ (WS Client) │  │   │
│  │  └────────��────────��    └──────────────��   └──────��──────��  │   │
│  │           │                                        │          │   │
│  │           ��                                        │          │   │
│  │  ��─────────────────��    ��──────────────��          │          │   │
│  │  │ Framebuffer RAM │    │ JPEGDEC      │          │          │   │
│  │  │ (480×480 RGB565)│��───│ (SIMD soft)  │          │          │   │
│  │  └────────��────────��    └──────────────��          │          │   │
│  │           │                                        │          │   │
│  │           ��                                        │          │   │
│  │  ��─────────────────��    ��──────────────��          │          │   │
│  │  │ Display Mock    │    │ Touch Mock   │──────────��          │   │
│  │  │ (ST7701S RGB)   │    │ (GT911 I2C)  │  (coords virtuales) │   │
│  │  └─────────────────��    └──────────────��                     │   │
│  └─────────────────────────────────────────────────────────────��   │
��─────────────────────────────────────────────────────────────────────��
```

---

## Fases del Laboratorio

### Fase 1: Infraestructura Base (Día 1)
- [ ] Docker Compose: RemoteWebViewServer + debug-proxy + healthcheck
- [ ] Verificar server health endpoint (`curl localhost:18080`)
- [ ] Acceso Chrome DevTools (`chrome://inspect` → `localhost:9222`)
- [ ] Self-test page: `url: "self-test"` en cliente → métricas FPS/render

### Fase 2: Cliente ESP32-S3 en Wokwi (Día 1-2)
- [ ] `diagram.json`: ESP32-S3-DevKitC-1 + PSRAM 8MB octal + WiFi
- [ ] `wokwi.toml`: firmware .bin/.elf, GDB port 3333
- [ ] Compilar firmware ESPHome para ESP32-S3 (target `esp32s3`)
- [ ] Cargar .bin en Wokwi → verificar conexión WiFi simulada
- [ ] WebSocket client conectando a `ws://host.docker.internal:8081`

### Fase 3: Adaptación ESPHome para Simulación (Día 2)
- [ ] Display mock: buffer RAM 480×480 RGB565 (sin ST7701S real)
- [ ] Touch mock: generar eventos touch sintéticos (coordenadas X/Y)
- [ ] JPEGDEC: compilar y testear decodificación en host (sin SIMD real)
- [ ] Frame handling: tile assembly, full-frame vs partial, ACK flow

### Fase 4: Integración y Tests (Día 2-3)
- [ ] Test unitario: decodificación JPEG → buffer RGB565
- [ ] Test integración: WebSocket round-trip (frame → decode → display)
- [ ] Test touch: evento sintético → WS → server → Chromium injection
- [ ] Métricas: latency, FPS, memory usage, tile loss rate

### Fase 5: Dashboard HA Real (Opcional, Día 3)
- [ ] Home Assistant en Docker (opcional, o HA Cloud/existente)
- [ ] Configurar dashboard mobile 480×480 optimizado
- [ ] Apuntar RWV Server a dashboard URL
- [ ] Validar interactividad completa: toggles, sliders, navigation

---

## Estructura del Repositorio

```
esp32-labs/
├── AGENTS.md                    # Guía para agentes IA
├── README.md                    # Documentación principal
├── LAB_PLAN.md                  # Este archivo (planificación)
├── docker/
│   ├── docker-compose.yml       # RemoteWebViewServer + debug-proxy
│   ├── docker-compose.ha.yml    # Opcional: HA + RWV server
│   └── .env.example             # Variables de entorno
├── wokwi/
│   ├── diagram.json             # Hardware virtual: ESP32-S3 + PSRAM + WiFi
│   ├── wokwi.toml               # Configuración simulación (firmware, GDB)
│   ├── firmware/
│   │   ├── CMakeLists.txt       # Build ESP-IDF para Wokwi
│   │   ├── main/
│   │   │   ├── main.c           # Entry point + WiFi + WS client
│   │   │   ├── rwv_client.c     # Remote WebView client logic
│   │   │   ├── jpeg_decode.c    # JPEGDEC wrapper (host-compatible)
│   │   │   ├── framebuffer.c    # Mock display buffer 480x480
│   │   │   ├── touch_mock.c     # Touch event generator
│   │   │   └── ws_protocol.c    # WebSocket protocol (tiles, ACK)
│   │   └── components/
│   │       └── jpegdec/         # JPEGDEC portado a host (sin SIMD)
│   └── scripts/
│       ├── build_firmware.sh    # Compila .bin/.elf para Wokwi
│       ├── flash_wokwi.sh       # Sube firmware a Wokwi CLI
│       └── test_ws.sh           # Test WebSocket standalone
├── esphome/
│   ├── esphome.simulation.yaml  # Config ESPHome adaptada a simulación
│   ├── esphome.hardware.yaml    # Config original para hardware real
│   ├── components/
│   │   └── remote_webview/      # External component (git submodule o copy)
│   └── secrets.yaml.example     # Plantilla secrets
├── tests/
│   ├── unit/
│   │   ├── test_jpeg_decode.c   # JPEG → RGB565 correctness
│   │   ├── test_framebuffer.c   # Tile assembly, partial/full frames
│   │   └── test_ws_protocol.c   # Protocol parsing, ACK handling
│   ├── integration/
│   │   ├── test_ws_roundtrip.py # WS client ↔ RWV server
│   │   └── test_touch_injection.py # Touch → server → Chromium
│   └── fixtures/
│       ├── sample_frame.jpg     # Frame JPEG de prueba
│       └── sample_tiles/        # Tiles parciales de prueba
├── docs/
│   ├── architecture.md          # Detalle arquitectura cliente-servidor
│   ├── wokwi_setup.md           # Setup Wokwi CLI + VS Code
│   ├── debugging.md             # GDB + Logic Analyzer + Chrome DevTools
│   └── troubleshooting.md       # Problemas comunes y soluciones
��── .github/
    └── workflows/
        └── ci.yml               # CI: build firmware, unit tests, Wokwi screenshot
```

---

## Decisiones Técnicas Clave

| Decisión | Rationale |
|----------|-----------|
| **Wokwi sobre QEMU** | WiFi/WebSocket nativo, GDB, Logic Analyzer, browser-based, gratis |
| **Firmware ESP-IDF nativo** | Control total, sin overhead ESPHome, compila para Wokwi directo |
| **JPEGDEC sin SIMD en sim** | Funcionalidad correcta > performance; valida lógica, no speed |
| **Display en RAM (mock)** | ST7701S RGB no simulado en Wokwi; buffer RAM permite screenshots |
| **Touch sintético** | GT911 no simulado; generamos coordenadas programáticas |
| **Docker host network** | `host.docker.internal` resuelve a host desde container y Wokwi |

---

## Criterios de Éxito (Definition of Done)

- [ ] `docker-compose up` levanta RWV Server healthy en < 30s
- [ ] Wokwi simula ESP32-S3 conectando por WebSocket al server
- [ ] Frame JPEG recibido → decodificado → buffer RGB565 correcto
- [ ] Tile assembly: partial updates + full-frame fallback funcionan
- [ ] Touch event sintético → inyectado en Chromium via CDP
- [ ] Self-test reporta FPS > 0 (aunque bajo por simulación)
- [ ] Unit tests pasan: JPEG decode, framebuffer, WS protocol
- [ ] CI pipeline verde: build + test + Wokwi screenshot

---

## Riesgos y Mitigaciones

| Riesgo | Probabilidad | Impacto | Mitigación |
|--------|--------------|---------|------------|
| Wokwi WiFi no conecta a `host.docker.internal` | Media | Alto | Usar `host.docker.internal` o IP real del host; testear `nc -zv` |
| JPEGDEC falla sin SIMD | Baja | Medio | Compilar JPEGDEC para host (x86_64), desactivar SIMD flags |
| WebSocket frames > max message size | Media | Medio | Configurar `max_bytes_per_msg: 61440` en server y cliente |
| Touch coordinates no mapean a viewport | Baja | Medio | Normalizar 0-480 → 0-1 en cliente, server escala a viewport |
| PSRAM allocation falla en Wokwi | Baja | Alto | `psramSize: "8"`, `psramType: "octal"` en diagram.json |

---

## Próximos Pasos Inmediatos

1. Crear `docker/docker-compose.yml` con RWV Server + debug-proxy
2. Crear `wokwi/diagram.json` + `wokwi.toml` base
3. Scaffold firmware ESP-IDF con WiFi + WebSocket client
4. Compilar primer `.bin` y probar en Wokwi online
5. Iterar hasta conexión WS exitosa