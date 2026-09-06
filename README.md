# Esp32-labs: Remote WebView Virtualization Labz .(Naiam 2026).

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![ESP-IDF: v5.3](https://img.shields.io/badge/ESP--IDF-v5.3-blue.svg)](https://docs.espressif.com/projects/esp-idf/)
[![Docker](https://img.shields.io/badge/Docker-ready-blue.svg)](https://docker.com)
[![Wokwi](https://img.shields.io/badge/Wokwi-simulated-orange.svg)](https://wokwi.com)
[![ESPHome](https://img.shields.io/badge/ESPHome-compatible-green.svg)](https://esphome.io)

> **Laboratorio completo de virtualización Remote WebView para ESP32-S3**
> Sin hardware físico — 100% simulado con Docker + Wokwi

---

## ��� Qué es esto

**Remote WebView** permite mostrar dashboards de Home Assistant (o cualquier web) en displays ESP32-S3 baratos, renderizando en un servidor headless Chromium y streameando tiles JPEG por WebSocket.

Este repo te da **todo el stack virtualizado**:
- ��� **Docker**: RemoteWebViewServer (Chromium headless + WebSocket)
- ��� **Wokwi**: ESP32-S3 simulado con WiFi, PSRAM, WebSocket client
- ��� **ESPHome**: Configuración lista para hardware real (Waveshare ESP32-S3-Touch-LCD-4)
- ��� **Tests**: Unitarios (C nativo) + Integración (Python + CDP) + E2E (Playwright)

---

## Arquitectura

```
��─────────────────────────────────────────────────────────────────────��
│                        DOCKER HOST                                  │
│  ��─────────────────────��    ��──────────────────────────────────��   │
│  │ RemoteWebViewServer │────│  Home Assistant (opcional)       │   │
│  │  strangev/rwv       │    │  http://host.docker.internal:8123│   │
│  │  Puerto 8081 (WS)   │    │                                   │   │
│  │  Puerto 9222 (CDP)  │    │                                   │   │
│  └──────────��──────────��    └──────────────────────────────────��   │
│             │ WebSocket (tiles JPEG + touch events)                 │
│             ��                                                       │
│  ��─────────────────────────────────────────────────────────────��   │
│  │                    WOKWI SIMULATOR                          │   │
│  │  ��─────────────────��    ��──────────────��   ��─────────────��  │   │
│  │  │ ESP32-S3 Core   │    │  PSRAM 8MB   │   │ WiFi Sim    │  │   │
│  │  │ (240 MHz, dual) │────│  (octal)     │────│ (WS Client) │  │   │
│  │  └────────��────────��    └──────────────��   └──────��──────��  │   │
│  │           │                                        │          │   │
│  │           ��                                        │          │   │
│  │  ��─────────────────��    ��──────────────��          │          │   │
│  │  │ Framebuffer RAM │    │ JPEGDEC      │          │          │   │
│  │  │ (480×480 RGB565)│────│ (SIMD soft)  │          │          │   │
│  │  └────────��────────��    └──────────────��          │          │   │
│  │           │                                        │          │   │
│  │           ��                                        │          │   │
│  │  ��─────────────────��    ��──────────────��          │          │   │
│  │  │ Display Mock    │    │ Touch Mock   │──────────��          │   │
│  │  │ (ST7789 SPI)    │    │ (GT911 I2C)  │  (coords virtuales) │   │
│  │  └─────────────────��    └──────────────��                     │   │
│  └─────────────────────────────────────────────────────────────��   │
��─────────────────────────────────────────────────────────────────────��
```

---

## �� Estado Actual (v1 Protocol Implementation)

| Componente | Estado | Detalle |
|------------|--------|---------|
| **RemoteWebViewServer (Docker)** | �� Funcional | Chromium headless + WebSocket 8081 + CDP 9222 (nginx proxy) |
| **Protocolo v1 (Oficial)** | �� Implementado | Frame=1, Touch=2, FrameStats=3, OpenURL=4, Keepalive=5, CurrentURL=6 |
| **ESP32-S3 Firmware** | �� Compila | ESP-IDF v5.3, WebSocket client, Frame decoder, Touch injection |
| **ST7789 Display Driver** | �� Funcional | 240×240 SPI para Wokwi |
| **Visor Web Local** | �� Funcional | `tools/viewer.html` — Protocolo v1 nativo, canvas 240×240 |
| **Playwright E2E** | �� 13/13 passing | UI, config, canvas, validación paquetes binarios v1 |
| **CDP via Tunnel** | �� Funcional | nginx WebSocket proxy → Codespace/Cloudflare tunnels |

### Verificado funcionando contra servidor real:
- �� WebSocket conecta con query params (`id, w, h, ts, fftc, ffat, ffe, mfi, enf, q, mbpm, r`)
- �� `OpenURL: "self-test"` → benchmark animado interno
- �� `OpenURL: "https://example.com"` → navega y streamea tiles JPEG
- �� Tiles (MsgType 1) decodificados y renderizados en canvas
- �� Touch events (MsgType 2) inyectados en Chromium
- �� Keepalive (MsgType 5) mantiene conexión viva
- �� CurrentURL (MsgType 6) muestra URL activa en visor

---

## ��� Quick Start

### Prerrequisitos
- Docker + Docker Compose v2
- ESP-IDF v5.3 (para compilar firmware): `~/.espressif/esp-idf/export.sh`
- Wokwi CLI: `npm install -g @wokwi/cli`
- Python 3.10+ + `pip install websockets`

### 1. Levantar RemoteWebViewServer 
```bash
cd docker
docker compose up -d
# Health check (interno del container):
docker exec remote-webview-server wget -qO- http://127.0.0.1:18080
# Debería responder: ok
```
Server corriendo en `ws://localhost:8081` (puerto 8081 mapeado en host)

### 2. Compilar firmware ESP32-S3
```bash
cd wokwi/firmware
. $HOME/esp/esp-idf/export.sh  # Cargar ESP-IDF
idf.py build
# O usa el script helper:
./scripts/build_firmware.sh
```

### 3. Simular en Wokwi (requiere WOKWI_CLI_TOKEN)
```bash
export WOKWI_CLI_TOKEN=tu_token  # Obtén en https://wokwi.com/cli
./scripts/flash_wokwi.sh --screenshot
```
📸 Screenshot guardado en `build/wokwi_screenshot.png`

> **Nota:** Wokwi CLI gratuito requiere token para simulación headless. 
> Alternativa: Usa la UI web en https://wokwi.com/projects/new/esp32 y sube el `.bin` merged.

### 4. Probar visor web local
```bash
cd tools
python3 -m http.server 8080
# Abrir http://localhost:8080/viewer.html
# WebSocket URL: ws://localhost:8081 (auto-detectado)
# Target URL: self-test → click Conectar → click Cargar URL
```

### 5. Test WebSocket round-trip (protocolo v1 oficial)
```bash
cd tests/integration
pip install websockets
python test_ws_roundtrip.py
# Conecta con query params v1, envía OpenURL self-test, recibe frames animados
```

### 6. (Opcional) Home Assistant + RWV Server
```bash
cd docker
docker compose -f docker-compose.yml -f docker-compose.ha.yml up -d
```
HA disponible en `http://localhost:8123`

---

## ��� Estructura del Proyecto

```
esp32-labs/
├── docker/                      # Docker Compose configs
│   ├── docker-compose.yml       # RWV Server + nginx CDP proxy
│   ├── docker-compose.ha.yml    # + Home Assistant
│   ├── nginx-cdp.conf           # WebSocket proxy para DevTools
│   └── .env.example             # Variables de entorno
├── wokwi/                       # Simulación Wokwi
│   ├── diagram.json             # Hardware virtual (ESP32-S3 + ST7789 240×240)
│   ├── wokwi.toml               # Config simulación (GDB 3333, screenshot)
│   ├── firmware/                # ESP-IDF project
│   │   ├── main/                # Cliente RWV v1 (C)
│   │   │   ├── ws_protocol.h/c  # Protocolo v1 binario
│   │   │   ├── st7789.h/c       # Driver SPI ST7789
│   │   │   ├── rwv_client.h/c   # Cliente WebSocket
│   │   │   ├── framebuffer.h/c  # Framebuffer RGB565
│   │   │   ├── jpeg_decode.h/c  # Wrapper JPEGDEC
│   │   │   └── touch_mock.h/c   # Touch sintético
│   │   └── scripts/             # Build/flash/test scripts
│   └── scripts/
├── esphome/                     # ESPHome configs
│   ├── esphome.simulation.yaml  # Para Wokwi (mocks)
│   ├── esphome.hardware.yaml    # Para hardware real (Waveshare 4")
│   └── secrets.yaml.example     # Plantilla secrets
├── tests/
│   ├── unit/                    # Tests C (nativo x86_64)
│   │   ├── mock_esp_idf/        # Mocks ESP-IDF para tests nativos
│   │   └── *.c                  # Tests jpeg_decode, framebuffer, ws_protocol
│   ├── integration/             # Tests Python (WS + CDP)
│   └── e2e/                     # Tests Playwright (13/13 passing)
│       └── viewer.spec.ts
├── tools/
│   └── viewer.html              # Visor web local (protocolo v1 nativo)
├── docs/                        # Documentación técnica
├── .github/workflows/ci.yml     # CI pipeline
├── AGENTS.md                    # Guía para agentes IA
├── LAB_PLAN.md                  # Planificación detallada
��── .gitignore
```

---

## ������ Configuración

### Variables de entorno (`docker/.env`)
```bash
cp docker/.env.example docker/.env
# Editar valores:
# - RWV_SERVER_HOST=host.docker.internal
# - JPEG_QUALITY=85
# - MAX_BYTES_PER_MESSAGE=61440
```

### ESPHome Secrets (`esphome/secrets.yaml`)
```bash
cp esphome/secrets.yaml.example esphome/secrets.yaml
# Rellenar:
# wifi_ssid, wifi_password, api_encryption_key, ota_password
# rwv_server, rwv_url
```

---

## ��� Tests

### Unit Tests (C, nativo x86_64)
```bash
cd tests/unit
gcc -I../../wokwi/firmware/main test_jpeg_decode.c ../../wokwi/firmware/main/jpeg_decode.c ../../wokwi/firmware/main/framebuffer.c -o test_jpeg_decode -lpthread
./test_jpeg_decode
```

### Integration Tests (Python)
```bash
cd tests/integration
pip install websockets
python test_ws_roundtrip.py           # WS client ↔ RWV Server
python test_touch_injection.py        # Touch → CDP → Chromium
```

### E2E Tests (Playwright)
```bash
npm install
npx playwright install chromium
npx playwright test
```

---

## ��� Debugging

| Herramienta | Qué debuggea | Cómo |
|-------------|--------------|------|
| **GDB + Wokwi** | Firmware C | VS Code: F1 → "Wokwi: Start Simulator and Wait for Debugger" → F5 |
| **Chrome DevTools** | Chromium render | `chrome://inspect` → `host.docker.internal:9222` (o túnel Codespace) |
| **Logic Analyzer** | Señales digitales | Wokwi UI → Logic Analyzer → Export VCD |
| **Logs ESP-IDF** | Runtime firmware | Salen en terminal Wokwi (USB CDC/JTAG) |
| **Playwright UI** | Visor web | `npx playwright test --ui` |

---

## ������ Hardware Real (Opcional)

Para flashear en **Waveshare ESP32-S3-Touch-LCD-4 (Rev 3.0 / 4.0")**:

```bash
cd esphome
cp secrets.yaml.example secrets.yaml
# Editar secrets.yaml con tus credenciales
esphome run esphome.hardware.yaml
```

Configuración hardware incluida:
- Display: ST7701S 480×480 RGB (SPI + 16 data lines)
- Touch: GT911 I2C
- PSRAM: 8MB Octal
- Backlight: PWM GPIO38

---

## ��� Documentación

- [`LAB_PLAN.md`](LAB_PLAN.md) — Planificación detallada del laboratorio
- [`AGENTS.md`](AGENTS.md) — Guía para agentes IA (estructura, convenciones)
- [`docs/architecture.md`](docs/architecture.md) — Arquitectura cliente-servidor
- [`docs/wokwi_setup.md`](docs/wokwi_setup.md) — Setup Wokwi CLI + VS Code
- [`docs/debugging.md`](docs/debugging.md) — GDB, CDP, Logic Analyzer
- [`docs/troubleshooting.md`](docs/troubleshooting.md) — Problemas comunes

---

## ������ Roadmap / Próximos Pasos Recomendados

### ��� Crítico (Bloquea hardware real)
- [ ] **JPEGDEC real en firmware** — Reemplazar `jpeg_decode.c` placeholder con port de `strange-v/jpegdec-esphome` (SIMD, progressive decode)
- [ ] **Unit tests C funcionales** — Completar mocks ESP-IDF en `tests/unit/mock_esp_idf/` y validar `make test`

### ��� Alto valor (Mejora UX/robustez)
- [ ] **Touch real GT911** — Integrar driver I2C GT911 en firmware (reemplazar `touch_mock`)
- [ ] **CDP auto-attach sidecar** — Container ligero que hace `Page.startScreencast` + `Page.navigate(DEFAULT_URL)` al arranque → elimina necesidad de DevTools manual
- [ ] **Reconexión WebSocket robusta** — Backoff exponencial + heartbeats en `rwv_client.c`
- [ ] **Multi-device support** — Server ya soporta múltiples `id`; extender viewer/firmware para multi-pantalla

### ��� Mejoras UX / Calidad
- [ ] **Visor web: HUD overlay** — Mostrar FPS, bitrate, latencia, grid tiles en canvas
- [ ] **Visor web: Grabación** — Botón "Grabar sesión" → descarga .webm / secuencia JPEG
- [ ] **CI/CD GitHub Actions** — Compilar firmware, correr tests unit/integración/E2E en cada PR
- [ ] **ESPHome external component** — Publicar `remote_webview` en registry ESPHome
- [ ] **Métricas Prometheus** — Exporter en server para dashboards Grafana

### ��� Experimental / Investigación
- [ ] **WebRTC transport** — Evaluar reemplazar WebSocket crudo por WebRTC data channels (latencia sub-50ms)
- [ ] **AV1/HEVC tiles** — Evaluar codecs modernos vs JPEG para menor bitrate
- [ ] **Offline cache** — Service Worker en viewer para trabajo offline / cache de tiles

---

## ��� Créditos

Basado en el excelente trabajo de:
- **@strange-v**: [RemoteWebViewServer](https://github.com/strange-v/RemoteWebViewServer) + [RemoteWebViewClient](https://github.com/strange-v/RemoteWebViewClient) + [jpegdec-esphome](https://github.com/strange-v/jpegdec-esphome)
- **@bitbank2**: [JPEGDEC](https://github.com/bitbank2/JPEGDEC) (decoder JPEG con SIMD)
- **Wokwi**: Simulador ESP32 líder
- **ESPHome / ESP-IDF / Home Assistant** comunidades

---

## ��� Licencia

```
Código propio: MIT License
Docker/Compose: Apache-2.0
Documentación: CC-BY-4.0

Dependencias (ver tabla arriba) mantienen sus licencias originales.
Uso comercial: LIBRE para componentes MIT/Apache-2.0.
Wokwi: Requiere licencia Pro para uso comercial.
```

---

## ��� Comunidad

- **Home Assistant Community**: [Remote WebView thread](https://community.home-assistant.io/t/remote-webview-shows-ha-web-dashboard-on-esp32-s3-based-screen/929258)
- **Wokwi Discord**: https://discord.gg/wokwi
- **Issues/PRs**: Bienvenidos en este repo

---

## ��� ¿Te sirvió?

¡Star el repo y comparte!