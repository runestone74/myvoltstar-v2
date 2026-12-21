# Wiring Guide — MyVoltStar v2

![Onboard SW-CAN & Power Wiring](images/myvoltstar-swcan-wiring.svg)

## 1. OBD-II J1962 Connector Pinout (Volt / Ampera Gen 1)

| OBD-II Pin | Signal | Bus / Spec | Used By |
|------------|--------|------------|---------|
| **1** | SW-CAN (GMLAN) | Single-wire CAN, 33.333 kbps, ~12 V HV-Wakeup | NCV7356 / TH8056 `CANH` or STN1170/2120 |
| **4, 5** | Chassis & Signal GND | Ground reference | Common GND for Buck, Transceiver, ESP32, Mesh node |
| **6** | HS-CAN High | 500 kbps differential CAN | Optional MCP2515+TJA1050 or STN1170/2120 |
| **14** | HS-CAN Low | 500 kbps differential CAN | Optional MCP2515+TJA1050 or STN1170/2120 |
| **16** | +12 V Battery | Always-on battery rail (11.5–14.8 V) | Inline fuse -> Buck + Divider + NCV7356 `VBAT` |

## 2. Automotive Power & 12 V Battery Guard

1. **Inline fuse:** Fit a **1 A** fast-blow fuse (Meshtastic builds) or **2 A** fuse (4G LTE builds) directly after OBD-II pin 16.
2. **Transient protection:** Place a unidirectional automotive TVS diode (e.g. `SMBJ18A`) and reverse-polarity Schottky diode ahead of a 12 V -> 5 V automotive buck converter (rated >= 2 A for 4G LTE bursts).
3. **12 V ADC voltage divider:** Connect `R1 = 47 kOhm` (from fused +12 V) and `R2 = 10 kOhm` (to GND); tap the midpoint to the ESP32 ADC pin (`GPIO34` on ESP32, `GPIO5` on ESP32-S3) with an optional `100 nF` filter capacitor and 3.3 V Zener clamp. At `15.0 V`, the divider outputs `2.63 V` (safely below `3.3 V`).
4. **Low-voltage sleep:** The firmware defaults to entering deep sleep below `11.8 V` (`CONFIG_VOLT_12V_SLEEP_MV=11800`) and resuming at `>= 12.2 V` (`CONFIG_VOLT_12V_WAKE_MV=12200`).

## 3. Onboard SW-CAN Transceiver (NCV7356 / TH8056)

A standard high-speed CAN transceiver (SN65HVD230, TJA1050) **cannot** drive GMLAN SW-CAN or generate the ~12 V High-Voltage Wake-Up pulse. Use an **NCV7356** (onsemi) or **TH8056** (Melexis):

| NCV7356 / TH8056 Pin | Connection | ESP32 Profiles (`meshtastic_swcan`, `t_sim_a7670e_swcan`, `wifi_swcan`) | ESP32-S3 Profile (`t_sim7670g_s3_swcan`) |
|----------------------|------------|-------------------------------------------------------------------------|------------------------------------------|
| `VBAT` | Fused +12 V (required for HVWU) | OBD-II Pin 16 (fused) | OBD-II Pin 16 (fused) |
| `CANH` | Single-Wire CAN bus | OBD-II Pin 1 | OBD-II Pin 1 |
| `GND` | Common ground | OBD-II Pin 4/5 | OBD-II Pin 4/5 |
| `TXD` | TWAI TX (3.3 V) | `GPIO21` | `GPIO6` |
| `RXD` | TWAI RX (3.3 V, 4.7 kOhm pull-up to 3.3 V) | `GPIO22` | `GPIO7` |
| `MODE0` | Mode select 0 (3.3 V CMOS) | `GPIO18` | `GPIO15` |
| `MODE1` | Mode select 1 (3.3 V CMOS) | `GPIO19` | `GPIO16` |

### NCV7356 / TH8056 Mode Truth Table (Datasheet)

| `MODE0` | `MODE1` | Mode | Usage in `myvoltstar-v2` |
|---------|---------|------|--------------------------|
| `LOW` | `LOW` | Sleep | Idle state (minimizes quiescent draw) |
| `HIGH` | `LOW` | High-Speed (83.3 kbps) | Not used |
| `LOW` | `HIGH` | High-Voltage Wake-Up | 16-frame wakeup sequence (`0x100`, `0x620`..`0x62D`) |
| `HIGH` | `HIGH` | Normal (33.333 kbps) | Action commands (`0x1024E097`) |

## 4. Alternative: Onboard STN1170 / STN2120 UART (`meshtastic_stn_uart`)

If you prefer an all-in-one OBD IC (the same family used inside OBDLink MX) directly on your board without Bluetooth:

| ESP32 Pin | STN1170 / STN2120 Pin | Notes |
|-----------|-----------------------|-------|
| `GPIO21` (UART2 TX) | `UART_RX` (3.3 V) | 9600 8N1 default (`CONFIG_VOLT_STN_BAUD`) |
| `GPIO22` (UART2 RX) | `UART_TX` (3.3 V) | Receives `OK`, `>`, and `ATRV` voltage |
| `GND` | `GND` | Common ground |

## 5. Meshtastic 3-Wire 3.3 V UART Wiring

Connect the ESP32 (`UART1`, 38400 8N1) to any stock Meshtastic node with **SerialModule** enabled in `TEXTMSG` mode on a private PSK channel:

| ESP32 Pin | Meshtastic Node Pin | T-Beam v1.1 | RAK4631 / RAK19007 | Heltec V3 |
|-----------|---------------------|-------------|--------------------|-----------|
| `GPIO17` (TX) | `RXD` (3.3 V) | `GPIO13` | `RXD1` (P0.15) | `GPIO48` |
| `GPIO16` (RX) | `TXD` (3.3 V) | `GPIO14` | `TXD1` (P0.16) | `GPIO47` |
| `GND` | `GND` | `GND` | `GND` | `GND` |

> **Note:** On ESP32-WROVER boards with PSRAM, `GPIO16`/`GPIO17` are used by PSRAM — remap `CONFIG_VOLT_MESH_TX_GPIO` and `CONFIG_VOLT_MESH_RX_GPIO` in `menuconfig` if using a WROVER module.

## 6. Bench Testing Warnings

- Always test SW-CAN wakeup and action frames on a bench CAN analyzer or oscilloscope before connecting to a vehicle.
- Verify `MODE0`/`MODE1` levels and that the NCV7356 returns to Sleep (`00`) after each command.
- Verify the 12 V ADC divider reading with a multimeter before relying on the low-battery sleep threshold.
