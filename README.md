# RimbaNet — Bidirectional ESP-NOW Fire Alert Prototype

[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)
[![Platform: ESP32](https://img.shields.io/badge/Platform-ESP32%20DevKit%20V1-blue.svg)](firmware/)

Firmware, hardware wiring documentation, prototype photos, anonymized experimental datasets, and reproducible offline analysis scripts for **RimbaNet**:

> **RimbaNet: A Bidirectional ESP-NOW Sensor Link with Rule-Based Multi-Sensor Corroboration and Dual-Core Alerting, a Laboratory-Scale Fire Alert Prototype**  
> Firgiawan Listianto, Nurun Nisa Ahmad, Elsa Listiani, Jumaria, Irwan Syah  
> Department of Informatics and Computer Engineering, Universitas Negeri Makassar, Indonesia  
> Repository: [https://github.com/firgiawann/rimbanet](https://github.com/firgiawann/rimbanet)

![RimbaNet Prototype and Dashboard Collage](photos/rimbanet_documentation_collage.png)

---

## Repository Structure

```text
├── firmware/
│   ├── TKD_JSN_Sensor/          # Sensor Node (PCB 2): 5-ch flame, MQ-2 EMA, DHT22, ESP-NOW
│   └── TKD_JSN_Gateway/         # Gateway Node (PCB 1): Dual-core FreeRTOS, corroboration FSM, Telegram, Web UI
├── data/
│   ├── stage1_sensor_and_espnow_log.txt          # Stage 1 serial log (1 m to ~30 m + sensor sessions)
│   ├── stage2_telegram_serial.txt                # Stage 2 Telegram HTTPS/E2E serial log
│   ├── stage2_telegram_telemetry.csv             # Stage 2 concurrent ESP-NOW telemetry (n = 442)
│   ├── stage2_corroboration_serial.txt           # Stage 2 corroboration serial log
│   ├── stage2_corroboration_telemetry.csv        # Stage 2 corroboration telemetry CSV (n = 157)
│   ├── stage2_telegram_client_log.txt            # Archived Telegram client messages (anonymized)
│   ├── stage3_flame_distance_5x_180_260cm.csv    # Stage 3 5-ch flame sweep (45 trials, 519 samples)
│   ├── stage3_flame_distance_summary.csv         # Per-distance mean ± SD summary
│   ├── stage3_dht22_thermal_cycle.csv            # Stage 3 DHT22 thermal-humidity cycle (n = 259)
│   ├── stage3_telegram_5user_broadcast.csv       # Stage 3 5-user broadcast log (9 rounds, 45/45 HTTP 200)
│   ├── stage3_summary_metrics.json               # Aggregated Stage 3 metrics (anonymized)
│   └── offline_replay_results.json               # Paired offline replay & ±20% MQ-2 sensitivity output
├── analysis/
│   ├── replay_corroboration.py  # Reproduces 157/157 firmware match, paired replay, Δt delay, and ±20% sweep
│   └── summarize_experiments.py # Summarizes Stage 2 & Stage 3 CSV metrics
├── photos/
│   ├── prototype_two_node.jpg                    # Assembled Sensor Node (PCB 2) & Gateway Node (PCB 1)
│   ├── sensor_node_pcb2.jpg                      # Close-up of PCB 2 (5-ch flame, MQ-2, DHT22)
│   ├── gateway_node_pcb1.jpg                     # Close-up of PCB 1 (ESP32, OLED, LEDs, buzzer)
│   ├── web_dashboard_desktop_danger.png          # Desktop web UI during corroborated Danger (2938 ADC)
│   ├── web_dashboard_mobile_alert.jpg            # Mobile web UI during Alert hold
│   ├── web_dashboard_mobile_danger.jpg           # Mobile web UI during corroborated Danger (2949 ADC)
│   ├── rimbanet_documentation_collage.png        # Hardware + UI overview collage
│   └── figures/                                  # 9 publication figures (architecture, wiring, results)
└── tests/
    ├── espnow_protocol_test.cpp # Native C++ CRC-16 and packet framing unit tests
    └── flame_logic_test.cpp     # Native C++ 5-channel flame latch and dominant-zone unit tests
```

---

## Hardware & Architecture Overview

| System Architecture | Physical Wiring |
| :---: | :---: |
| ![Architecture](photos/figures/gbr1_v2_wsn_architecture.png) | ![Wiring](photos/figures/gbr2_v2_wiring_diagram.png) |

### Pin Mapping Summary (ESP32 DevKit V1 — 30-Pin)

- **Sensor Node (`PCB 2`):**
  - **5-Ch IR Flame Digital (`D1`–`D5`):** `GPIO 23, 22, 21, 19, 18`
  - **5-Ch IR Flame Analog (`A1`–`A5`, `ADC1`):** `GPIO 36, 39, 35, 32, 33` (`ADC_11db`)
  - **MQ-2 Smoke (`AO` via `10 kΩ / 15 kΩ` `0.6×` divider):** `GPIO 34` (`ADC1`), heater on `5 V` (`VIN`)
  - **DHT22 Temp/RH (`OUT`):** `GPIO 4` (`3.3 V`)
- **Gateway Node (`PCB 1`):**
  - **OLED SH1106G (`I2C 0x3C`):** `SDA = GPIO 21`, `SCL = GPIO 22`
  - **Green / Red LEDs (`330 Ω`):** `GPIO 17` / `GPIO 16`
  - **Buzzer TMB12A05 (`330 Ω`):** `GPIO 18`

---

## Flashing the ESP32 Firmware

1. Open `firmware/TKD_JSN_Sensor/TKD_JSN_Sensor.ino` and `firmware/TKD_JSN_Gateway/TKD_JSN_Gateway.ino` in **Arduino IDE** (`ESP32 Dev Module`, `115200 baud`).
2. Required libraries: `DHT sensor library`, `Adafruit GFX Library`, `Adafruit SH110X`.
3. Configure Wi-Fi router credentials and Telegram Bot Token / Chat IDs at runtime via the Gateway Web Dashboard (`http://192.168.4.1/`, AP SSID: `RimbaNet_Gateway`, default AP password in source) — stored in NVS without hardcoding credentials.

---

## Reproducing Data Analysis & Unit Tests

Install Python dependencies (`requirements.txt` uses standard library + optional plotting packages):

```bash
python analysis/replay_corroboration.py
python analysis/summarize_experiments.py
```

Expected output from `replay_corroboration.py`:
- **Exact firmware status match:** `157/157`
- **Single-Sensor Baseline:** `34` single-cue + `3` multi-cue `Danger` samples (`37` total)
- **Rule-Based Corroboration:** `0` single-cue + `3` multi-cue `Danger` samples (`3` total) across `-20%`, `Nominal`, and `+20%` MQ-2 thresholds
- **Corroboration hold delay (`E5`–`E6`):** `+27.55 s` (`143.85 s` vs. `171.41 s`)

Run native C++ unit tests (with `g++`):

```bash
g++ -std=c++17 -I firmware/TKD_JSN_Gateway tests/espnow_protocol_test.cpp -o espnow_test && ./espnow_test
g++ -std=c++17 -I firmware/TKD_JSN_Gateway tests/flame_logic_test.cpp -o flame_test && ./flame_test
```

---

## Privacy & Security Notice

- All personal Telegram Chat IDs in datasets and logs have been replaced with `USER_1`–`USER_5`.
- No Wi-Fi router passwords or Telegram bot tokens are committed (`DEFAULT_ROUTER_*` and `DEFAULT_TG_*` are empty strings).
- **Prototype Security Caveat:** ESP-NOW peers use `encrypt = false` and Telegram HTTPS uses `WiFiClientSecure::setInsecure()` (TLS encryption without certificate-chain pinning). Enable ESP-NOW encryption, flash encryption, and root-CA pinning before any field deployment.

## License

MIT License — see [LICENSE](LICENSE).
