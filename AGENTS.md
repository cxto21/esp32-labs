# AGENTS.md - Guía para Agentes IA en el labss

> **Licencia del proyecto**: MIT / Apache-2.0 — Uso comercial LIBRE
> **Stack**: ESP32-S3 (ESP-IDF), Docker, Wokwi, ESPHome, Python, C, C++

---

## 1. Propósito del Repositorio!

Laboratorio de virtualización **Remote WebView** para ESP32-S3:
- **Servidor**: Docker (RemoteWebViewServer - headless Chromium + WebSocket)
- **Cliente**: Wokwi Simulator (ESP32-S3 + PSRAM + WiFi + WebSocket client)
- **Firmware**: ESP-IDF nativo (C) con mocks de display/touch/JPEGDEC
- **Configuración hardware real**: ESPHome (Waveshare ESP32-S3-Touch-LCD-4)

---

## 2. Estructura de Directorios

```
esp32-labs/
├── AGENTS.md                    # ESTE ARCHIVO
├── README.md                    # Documentación principal
├── LAB_PLAN.md                  # Planificación detallada
├── docker/
│   ├── docker-compose.yml       # RWV Server + debug-proxy (BASE)
│   ├── docker-compose.ha.yml    # Opcional: + Home Assistant
│   └── .env.example             # Variables de entorno
├── wokwi/
│   ├── diagram.json             # Hardware virtual (ESP32-S3 + PSRAM 8MB octal)
│   ├── wokwi.toml               # Config simulación (firmware, GDB, screenshot)
│   ├── firmware/                # ESP-IDF project (compila para Wokwi)
│   │   ├── CMakeLists.txt
│   │   ├── sdkconfig.defaults
│   │   ├── partitions.csv
│   │   ├── main/                # Código cliente RWV
│   │   │   ├── main.c           # Entry point + WiFi + WS + tasks
│   │   │   ├── rwv_client.h/c   # Cliente Remote WebView
│   │   │   ├── framebuffer.h/c  # Mock display RAM (480x480 RGB565)
│   │   │   ├── jpeg_decode.h/c  # Wrapper JPEGDEC (sin SIMD en sim)
│   │   │   ├── ws_protocol.h/c  # Protocolo RWV (tiles, frames, touch)
│   │   │   └── touch_mock.h/c   # Generador touch sintético
│   │   └── components/jpegdec/  # JPEGDEC portable (opcional)
│   └── scripts/
│       ├── build_firmware.sh    # Compila .bin/.elf para Wokwi
│       ├── flash_wokwi.sh       # Ejecuta en Wokwi CLI
│       └── test_ws.sh           # Test WebSocket básico
├── esphome/
│   ├── esphome.simulation.yaml  # Config ESPHome para Wokwi (mocks)
│   ├── esphome.hardware.yaml    # Config ESPHome hardware real
│   ├── components/              # External components (git submodules)
│   └── secrets.yaml.example     # Plantilla secrets
├── tests/
│   ├── unit/                    # Tests unitarios C (compilan nativo x86_64)
│   │   ├── test_jpeg_decode.c
│   │   ├── test_framebuffer.c
│   │   └── test_ws_protocol.c
│   ├── integration/             # Tests integración Python (WS + CDP)
│   │   ├── test_ws_roundtrip.py
│   │   └── test_touch_injection.py
│   └── fixtures/                # Datos de prueba
├── docs/
│   ├── architecture.md
│   ├── wokwi_setup.md
│   ├── debugging.md
│   └── troubleshooting.md
��── .github/workflows/
    └── ci.yml                   # CI: build + test + wokwi + docker + esphome
```

---

## 3. Convenciones de Código

### C (ESP-IDF / Firmware)
- **Estilo**: Linux kernel coding style (tabs, 8 cols)
- **Nombres**: `snake_case` funciones/vars, `PascalCase` tipos, `UPPER_SNAKE` macros
- **Error handling**: `esp_err_t` siempre, `ESP_ERROR_CHECK()` para asserts
- **Logging**: `ESP_LOGI/ESP_LOGD/ESP_LOGE` con TAG por archivo
- **Memoria**: `heap_caps_malloc()` con `MALLOC_CAP_SPIRAM` para buffers grandes
- **Thread safety**: FreeRTOS primitives (mutex, queue, event groups)

### Python (Tests Integración)
- **Versión**: 3.10+
- **Async**: `asyncio` + `websockets` library
- **Type hints**: Obligatorios en funciones públicas
- **Linting**: `ruff` + `mypy`

### YAML (Docker / ESPHome / Wokwi)
- **Indent**: 2 espacios
- **Anclas**: `&anchor` / `*alias` para reutilización
- **Variables**: `${VAR:-default}` en docker-compose

### Commits (Conventional Commits)
```
<type>(<scope>): <subject>

<body>

<footer>
```
Tipos: `feat`, `fix`, `docs`, `refactor`, `test`, `chore`, `build`, `ci`
Scopes: `fw`, `docker`, `wokwi`, `esphome`, `tests`, `docs`

---

## 4. Flujo de Trabajo Típico

### Agregar nueva funcionalidad al cliente RWV
1. **Diseño**: Actualizar `ws_protocol.h` si cambia protocolo
2. **Implementación**: Modificar `rwv_client.c` + `ws_protocol.c`
3. **Mocks**: Actualizar `framebuffer.c` / `touch_mock.c` / `jpeg_decode.c` si aplica
4. **Tests**: Agregar test unitario en `tests/unit/`
5. **Build**: `./wokwi/scripts/build_firmware.sh`
6. **Simular**: `./wokwi/scripts/flash_wokwi.sh --screenshot`
7. **Validar**: Tests integración `python tests/integration/test_ws_roundtrip.py`

### Cambiar configuración servidor
1. Editar `docker/docker-compose.yml` o `docker/.env.example`
2. `docker compose -f docker/docker-compose.yml config` (validar)
3. `docker compose -f docker/docker-compose.yml up -d --build`
4. Verificar health: `curl localhost:18080`
5. Chrome DevTools: `chrome://inspect` → `localhost:9222`

### Adaptar para hardware real
1. Usar `esphome/esphome.hardware.yaml` como base
2. Copiar `secrets.yaml.example` → `secrets.yaml` y rellenar
3. `esphome run esphome.hardware.yaml` (flash via ESPHome)

---

## 5. Dependencias Clave (Licencias Compatibles)

| Componente | Licencia | Uso Comercial | Repo |
|------------|----------|---------------|------|
| ESP-IDF | Apache-2.0 | �� | espressif/esp-idf |
| RemoteWebViewServer | MIT | �� | strange-v/RemoteWebViewServer |
| RemoteWebViewClient | MIT | �� | strange-v/RemoteWebViewClient |
| JPEGDEC (bitbank2) | MIT | �� | bitbank2/JPEGDEC |
| jpegdec-esphome | MIT | �� | strange-v/jpegdec-esphome |
| ESPHome | Apache-2.0 | �� | esphome/esphome |
| Wokwi CLI | Propietario (free tier) | ������ Personal/edu | wokwi/wokwi-cli |
| Docker/Compose | Apache-2.0 | �� | docker/compose |

> ������ **Wokwi**: Free tier solo para uso personal/educativo. Uso comercial requiere Wokwi Pro.

---

## 6. Comandos de Referencia Rápida

```bash
# ─── Docker ───
cd docker
docker compose up -d                    # Levantar RWV Server
docker compose logs -f rwvserver        # Logs
curl localhost:18080                    # Health check
docker compose down                     # Bajar

# ─── Firmware (requiere ESP-IDF env) ───
cd wokwi/firmware
. $HOME/esp/esp-idf/export.sh           # Cargar ESP-IDF
./scripts/build_firmware.sh             # Compilar
./scripts/flash_wokwi.sh --screenshot   # Simular + screenshot

# ─── Wokwi CLI directo ───
wokwi-cli --elf build/esp32s3_rwv_client.elf --diagram-file ../diagram.json

# ─── Tests Unitarios (nativo) ───
cd tests/unit
gcc -I../../wokwi/firmware/main test_jpeg_decode.c ../../wokwi/firmware/main/jpeg_decode.c ../../wokwi/firmware/main/framebuffer.c -o test_jpeg_decode -lpthread
./test_jpeg_decode

# ─── Tests Integración ───
cd tests/integration
pip install websockets
python test_ws_roundtrip.py
python test_touch_injection.py

# ─── ESPHome ───
cd esphome
cp secrets.yaml.example secrets.yaml
# Editar secrets.yaml
esphome config esphome.simulation.yaml  # Validar
esphome run esphome.simulation.yaml     # Compilar (no flash en sim)

# ─── CI Local (act) ───
act -j build-firmware
act -j unit-tests
```

---

## 7. Debugging

### GDB en Wokwi (VS Code)
1. `F1` → `Wokwi: Start Simulator and Wait for Debugger`
2. `F5` con launch.json configurado (puerto 3333)
3. Breakpoints en `main.c`, `rwv_client.c`, `ws_protocol.c`

### Chrome DevTools (CDP)
1. `chrome://inspect` → Configure → `host.docker.internal:9222`
2. Click "inspect" en el target RWV
3. Console, Network, Performance tabs disponibles

### Logic Analyzer (Wokwi)
- Captura: UART, I2C, SPI, GPIO
- Export: VCD para PulseView / GTKWave

### Logs ESP-IDF
```bash
# En Wokwi serial monitor (USB CDC/JTAG)
idf.py monitor -p /dev/ttyACM0  # Hardware real
# En simulación: logs salen en terminal Wokwi
```

---

## 8. Puntos de Extensión Comunes

| Qué quieres hacer | Dónde tocar |
|-------------------|-------------|
| Cambiar resolución display | `framebuffer.h` (WIDTH/HEIGHT), `diagram.json` (psramSize), `esphome/*.yaml` |
| Agregar nuevo comando RWV | `ws_protocol.h` (enum), `ws_protocol.c` (handler), `rwv_client.c` |
| Cambiar calidad JPEG | `docker/.env.example` (JPEG_QUALITY), `esphome/*.yaml` (jpeg_quality) |
| Nuevo patrón touch | `touch_mock.h` (enum), `touch_mock.c` (switch) |
| Agregar sensor ESPHome | `esphome/*.yaml` (sensor: platform: template) |
| Cambiar particiones flash | `wokwi/firmware/partitions.csv` |

---

## 9. Troubleshooting Rápido

| Síntoma | Causa probable | Solución |
|---------|----------------|----------|
| `host.docker.internal` no resuelve | Docker Desktop no instalado / Linux nativo | Usar IP real: `ip route show | grep docker0 \| awk '{print $9}'` |
| Wokwi WiFi no conecta | SSID incorrecto | Usar `Wokwi-GUEST` (open) en diagram.json |
| JPEGDEC crash | Buffer insuficiente | Aumentar `MAX_BYTES_PER_MESSAGE` (61440) |
| Framebuffer negro | Tile no dibujado | Verificar `framebuffer_draw_tile` coords + stride |
| Touch no llega a Chromium | CDP no habilitado | Verificar debug-proxy en docker-compose |
| ESPHome validation fail | Secrets no definidos | `cp secrets.yaml.example secrets.yaml` y editar |

---

## 10. Licencia y Atribución

```
esp32-labs - Remote WebView Virtualization Lab
Copyright (c) 2025

Licencias:
- Código propio: MIT License
- Configuración Docker/Compose: Apache-2.0
- Documentación: CC-BY-4.0

Dependencias de terceros (ver sección 5) mantienen sus licencias originales.
Uso comercial: LIBRE para componentes MIT/Apache-2.0.
Wokwi: Requiere licencia Pro para uso comercial.
```

---

## 11. Contacto y Recursos

- **RemoteWebViewServer**: https://github.com/strange-v/RemoteWebViewServer
- **RemoteWebViewClient**: https://github.com/strange-v/RemoteWebViewClient
- **Wokwi Docs**: https://docs.wokwi.com/guides/esp32
- **ESPHome**: https://esphome.io/
- **ESP-IDF**: https://docs.espressif.com/projects/esp-idf/
- **Community Thread**: https://community.home-assistant.io/t/remote-webview-shows-ha-web-dashboard-on-esp32-s3-based-screen/929258