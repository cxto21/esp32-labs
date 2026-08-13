# Esp32-labs: Remote WebView Virtualization Lab (Naiam 2026)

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
- ��� **Tests**: Unitarios (C nativo) + Integración (Python + CDP)

---

## ������ Arquitectura

```
��─────────────────────────────────────────────────────────────────────��
│                        DOCKER HOST                                  │
│  ��─────────────────────��    ��──────────────────────────────────��   │
│  │ RemoteWebViewServer │��───│  Home Assistant (opcional)       │   │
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

## ��� Quick Start

### Prerrequisitos
- Docker + Docker Compose v2
- ESP-IDF v5.3 (para compilar firmware)
- Wokwi CLI: `npm install -g @wokwi/cli`
- Python 3.10+ + `pip install websockets`

### 1. Levantar RemoteWebViewServer
```bash
cd docker
docker compose up -d
curl localhost:18080  # Health check
```
��� Server corriendo en `ws://host.docker.internal:8081`

### 2. Compilar firmware ESP32-S3
```bash
cd wokwi/firmware
. $HOME/esp/esp-idf/export.sh  # Cargar ESP-IDF
./scripts/build_firmware.sh
```

### 3. Simular en Wokwi
```bash
./scripts/flash_wokwi.sh --screenshot
```
���� Screenshot guardado en `build/wokwi_screenshot.png`

### 4. Test WebSocket round-trip
```bash
cd tests/integration
pip install websockets
python test_ws_roundtrip.py
```

### 5. (Opcional) Home Assistant + RWV Server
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
│   ├── docker-compose.yml       # RWV Server + debug-proxy
│   ├── docker-compose.ha.yml    # + Home Assistant
│   └── .env.example             # Variables de entorno
├── wokwi/                       # Simulación Wokwi
│   ├── diagram.json             # Hardware virtual
│   ├── wokwi.toml               # Config simulación
│   ├── firmware/                # ESP-IDF project
│   │   ├── main/                # Cliente RWV (C)
│   │   └── scripts/             # Build/flash/test scripts
│   └── scripts/
├── esphome/                     # ESPHome configs
│   ├── esphome.simulation.yaml  # Para Wokwi (mocks)
│   ├── esphome.hardware.yaml    # Para hardware real
│   └── secrets.yaml.example     # Plantilla secrets
├── tests/
│   ├── unit/                    # Tests C (nativo x86_64)
│   └── integration/             # Tests Python (WS + CDP)
├── docs/                        # Documentación técnica
��── .github/workflows/ci.yml     # CI pipeline
```

---

## ��� Configuración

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

gcc -I../../wokwi/firmware/main test_framebuffer.c ../../wokwi/firmware/main/framebuffer.c -o test_framebuffer
./test_framebuffer

gcc -I../../wokwi/firmware/main test_ws_protocol.c ../../wokwi/firmware/main/ws_protocol.c ../../wokwi/firmware/main/framebuffer.c ../../wokwi/firmware/main/jpeg_decode.c -o test_ws_protocol -lpthread
./test_ws_protocol
```

### Integration Tests (Python)
```bash
cd tests/integration
pip install websockets
python test_ws_roundtrip.py           # WS client ↔ RWV Server
python test_touch_injection.py        # Touch → CDP → Chromium
```

---

## ��� Debugging

| Herramienta | Qué debuggea | Cómo |
|-------------|--------------|------|
| **GDB + Wokwi** | Firmware C | VS Code: F1 → "Wokwi: Start Simulator and Wait for Debugger" → F5 |
| **Chrome DevTools** | Chromium render | `chrome://inspect` → `host.docker.internal:9222` |
| **Logic Analyzer** | Señales digitales | Wokwi UI → Logic Analyzer → Export VCD |
| **Logs ESP-IDF** | Runtime firmware | Salen en terminal Wokwi (USB CDC/JTAG) |

---

## ��� Hardware Real (Opcional)

Para flashear en **Waveshare ESP32-S3-Touch-LCD-4 (Rev 3.0)**:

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

**¿Te sirvió? ��� Star el repo y comparte!**