# MyVoltStar v2

ESP-IDF v5.3 firmware for **Chevrolet Volt / Opel Ampera (Gen 1, 2011–2015)** remote control and telemetry with **onboard OBD/CAN hardware** (no Bluetooth OBDLink dongle required) and selectable **4G LTE Cat-1**, **Meshtastic (LoRa)**, or **Wi-Fi** transport.

![Transport Architecture](docs/images/myvoltstar-transports.svg)

## Features

- **Onboard Car Bus Drivers (Kconfig selectable):**
  - **Native SW-CAN (`CONFIG_VOLT_BUS_SWCAN_TWAI`):** ESP32/ESP32-S3 built-in TWAI controller at **33.333 kbps** driving an **NCV7356** or **TH8056** Single-Wire CAN transceiver through Sleep (`00`), High-Voltage Wake-Up (`01`, ~12 V pulse), and Normal (`11`) modes.
  - **Onboard STN1170 / STN2120 UART (`CONFIG_VOLT_BUS_STN_UART`):** Drives an onboard STN chip over 3.3 V UART (`ATZ`, `STP61`, `STCSWM2` HVWU wakeup, `STCSWM3`, `STP62`, `ATSH24E097`, plus `ATRV` 12 V voltage).
  - **Optional HS-CAN hook (`CONFIG_VOLT_HSCAN_MCP2515`):** Disabled by default; placeholder for SPI MCP2515 HS-CAN telemetry (requires bench/vehicle PID verification).
- **Selectable Remote Transports:**
  - **4G LTE Cat-1 (`CONFIG_VOLT_TRANSPORT_LTE_MQTT`):** SIM7670G / A7670E cellular PPP uplink -> TLS MQTT with LWT and **Home Assistant MQTT Auto-Discovery** (7 buttons + 5 sensors).
  - **Meshtastic LoRa Mesh (`CONFIG_VOLT_TRANSPORT_MESHTASTIC_UART`):** 3-wire 3.3 V UART (`TEXTMSG`, 38400 8N1) to a stock Meshtastic node using compact `<80 B` `VOLT S / C / A` messages with constant-time PIN protection. Skips LTE/Wi-Fi/MQTT.
  - **Wi-Fi TLS MQTT (`CONFIG_VOLT_TRANSPORT_WIFI_MQTT`):** Same Home Assistant Auto-Discovery over Wi-Fi for garage or bench testing.
- **12 V Automotive Battery Guard:** Monitors OBD-II pin 16 via a `47 kOhm / 10 kOhm` ADC divider (or STN `ATRV`) with hysteresis (default deep sleep below `11.8 V`, resume at `>= 12.2 V`).
- **Setup Portal:** Hold `GPIO0` low at boot (or boot unconfigured) to launch the `VOLT-REMOTE-SETUP` Wi-Fi AP at `http://192.168.4.1/`.

## Wiring Schematic

![Onboard SW-CAN & Power Wiring](docs/images/myvoltstar-swcan-wiring.svg)

See [docs/wiring.md](docs/wiring.md) for full pin tables (ESP32, ESP32-S3, LilyGO T-SIM7670G-S3, LilyGO T-SIM-A7670E, Meshtastic boards, NCV7356/TH8056, and STN1170/STN2120) and automotive power protection notes.

## Supported Vehicle Commands (GMLAN SW-CAN)

All vehicle control commands perform the 16-frame High-Voltage Wake-Up sequence (`0x100`, `0x620`, `0x621`, `0x622`, `0x627`, `0x62C`, `0x62D`), switch to Normal mode, and transmit on 29-bit extended ID **`0x1024E097`** (`ATSH24E097` in STN mode):

| Command | Payload (Hex) | Notes |
|---------|---------------|-------|
| `lock` | `00 01 FF` | Lock all doors |
| `unlock` | `00 03 FF` | Unlock all doors |
| `driver` | `00 02 FF` | Unlock driver door only |
| `hatch` | `02 00 FF` | Release rear hatch |
| `precond` | `00 01 FF` -> 500 ms -> `80 01 FF` -> 1000 ms -> `00 00 FF` | Start cabin preconditioning |
| `stop` | `40 01 FF` | Stop cabin preconditioning |
| `status` | *(telemetry refresh)* | Refresh 12 V battery & bus status |
| `sleep` | *(Meshtastic only)* | Put transceiver to sleep & ESP32 deep sleep |

> **Verification notice:** The GMLAN SW-CAN wakeup frames and 6 action payloads above match documented Gen 1 Volt/Ampera SW-CAN sequences, while native TWAI 33.333 kbps timing with NCV7356/TH8056, STN2120 UART framing, and optional HS-CAN SoC PIDs (`0x22 0x83 0x34`) **require bench/vehicle verification** before unattended daily use.

## Build Profiles (`boards/`)

| Profile | Target | Car Bus | Transport |
|---------|--------|---------|-----------|
| `t_sim7670g_s3_swcan` | `esp32s3` | SW-CAN TWAI (NCV7356/TH8056) | 4G LTE Cat-1 + TLS MQTT |
| `t_sim_a7670e_swcan` | `esp32` | SW-CAN TWAI (NCV7356/TH8056) | 4G LTE Cat-1 + TLS MQTT |
| `meshtastic_swcan` | `esp32` | SW-CAN TWAI (NCV7356/TH8056) | Meshtastic 3-wire UART |
| `meshtastic_stn_uart` | `esp32` | STN1170 / STN2120 UART | Meshtastic 3-wire UART |
| `wifi_swcan` | `esp32` | SW-CAN TWAI (NCV7356/TH8056) | Wi-Fi + TLS MQTT |

### Building Firmware (ESP-IDF v5.3)

```bash
idf.py -B build_meshtastic_swcan \
  -D SDKCONFIG=build_meshtastic_swcan/sdkconfig \
  -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;boards/sdkconfig.meshtastic_swcan" \
  set-target esp32 build
```

### Running Host Unit Tests

```bash
make test
```

## Documentation

- [docs/wiring.md](docs/wiring.md) — Pinouts, SW-CAN transceiver wiring, STN UART wiring, Meshtastic node pinouts, and 12 V protection.
- [docs/home-assistant.md](docs/home-assistant.md) — Home Assistant MQTT Auto-Discovery (4G / Wi-Fi) and Meshtastic MQTT JSON integration.


## Credits & Acknowledgments

MyVoltStar v2 builds on the original **MyVoltStar** project created by **Brian ([@brianbri6](https://github.com/brianbri6))**. Brian created MyVoltStar and pioneered DIY remote control and telemetry for the Chevrolet Volt / Opel Ampera, including early ports to the LilyGO T-Call SIM800 with MQTT. Many thanks to Brian for the original idea and groundwork that made this project possible.

## Support

If you find this project useful and want to support ongoing development, you can [buy me a coffee on Ko-fi](https://ko-fi.com/runestone74).
