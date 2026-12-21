# Home Assistant Integration — MyVoltStar v2

![Transport Architecture](images/myvoltstar-transports.svg)

## Option A: 4G LTE Cat-1 or Wi-Fi (MQTT Auto-Discovery)

When built with `t_sim7670g_s3_swcan`, `t_sim_a7670e_swcan`, or `wifi_swcan`, the firmware connects to your TLS MQTT broker (e.g. `mqtts://mqtt.example.com:8883`) and automatically registers a Home Assistant device **`MyVoltStar (volt-01)`** under `homeassistant/` with:

- **7 Buttons:** Lock Doors, Unlock All Doors, Unlock Driver Door, Open Rear Hatch, Start Precondition, Stop Precondition, Request Status
- **5 Sensors:** 12V Battery (`V`), HV Battery SoC (`%`, `null` until verified HS-CAN telemetry is enabled), Car Bus (`ok`/`err`), Last Command, Transport
- **Availability (LWT):** `myvoltstar/volt-01/availability` (`online` / `offline`)

### MQTT Topics

| Topic | Direction | Example Payload |
|-------|-----------|-----------------|
| `myvoltstar/volt-01/state` | ESP32 -> HA | `{"v12_mv":12650,"v12_v":12.65,"soc_pct":null,"charging":null,"doors":"locked","precond":false,"bus":"ok","last_cmd":"lock","transport":"lte_mqtt","rssi_dbm":-79}` |
| `myvoltstar/volt-01/cmd/<action>` | HA -> ESP32 | `PRESS` (`lock`, `unlock`, `driver`, `hatch`, `precond`, `stop`, `status`) |
| `myvoltstar/volt-01/ack` | ESP32 -> HA | `lock:ok` |
| `myvoltstar/volt-01/availability` | ESP32 -> HA | `online` / `offline` |

---

## Option B: Meshtastic LoRa Mesh (No SIM / Zero Monthly Fee)

Configure your car Meshtastic node with:
- A dedicated **private encrypted channel** (random 256-bit PSK)
- **SerialModule** enabled: Mode = `TEXTMSG`, Baud = `38400`, Override console serial port = disabled
- A home Meshtastic gateway node bridging that private channel to Home Assistant's MQTT broker (`msh/EU_868/2/json/<channel>/!a1b2c3d4`)

### Compact Text Protocol (`<80 B`)

- **Command (HA or phone `N0CALL-9` -> Car):**
  ```text
  VOLT C pin=4821 lock
  VOLT C pin=4821 precond
  VOLT C pin=4821 status
  ```
- **Acknowledgement (Car -> Mesh):**
  ```text
  VOLT A precond ok
  VOLT A lock err=pin
  ```
- **Status (Car -> Mesh):**
  ```text
  VOLT S soc=? v12=12650 chg=? door=L pre=0 bus=ok
  ```

### Example Home Assistant MQTT YAML (Meshtastic Gateway)

```yaml
mqtt:
  button:
    - name: "Volt Lock Doors (Mesh)"
      command_topic: "msh/EU_868/2/json/mqtt/"
      payload_press: '{"from": 123456789, "type": "sendtext", "payload": "VOLT C pin=4821 lock"}'
    - name: "Volt Start Precondition (Mesh)"
      command_topic: "msh/EU_868/2/json/mqtt/"
      payload_press: '{"from": 123456789, "type": "sendtext", "payload": "VOLT C pin=4821 precond"}'
    - name: "Volt Request Status (Mesh)"
      command_topic: "msh/EU_868/2/json/mqtt/"
      payload_press: '{"from": 123456789, "type": "sendtext", "payload": "VOLT C pin=4821 status"}'

  sensor:
    - name: "Volt 12V Battery (Mesh)"
      state_topic: "msh/EU_868/2/json/PrivateCar/!a1b2c3d4"
      unit_of_measurement: "V"
      device_class: voltage
      value_template: >-
        {% set t = value_json.payload.text | default('') %}
        {% if t.startswith('VOLT S ') and 'v12=' in t %}
          {% set mv = t.split('v12=')[1].split(' ')[0] %}
          {{ (mv | int / 1000) | round(2) if mv != '?' else none }}
        {% else %}
          {{ this.state }}
        {% endif %}
```
